#include "simulator.h"

#include <stdlib.h>
#include <string.h>

static int ready_less(void *ctx, int a, int b) {
	const Simulator *s = ctx;
	const Node *na = &s->g->nodes[a];
	const Node *nb = &s->g->nodes[b];
	if (na->prio != nb->prio) return na->prio > nb->prio;
	return compare_strings(na->name, nb->name) < 0;
}

static int event_less(void *ctx, int a, int b) {
	const Simulator *s = ctx;
	if (s->end_time[a] != s->end_time[b]) return s->end_time[a] < s->end_time[b];
	return compare_strings(s->g->nodes[a].name, s->g->nodes[b].name) < 0;
}

static void add_record(Simulator *s, RecordKind kind, int job, int worker) {
	if (s->nrecords == s->cap_records) {
		s->cap_records = s->cap_records ? s->cap_records * 2 : 32;
		s->records = xrealloc(s->records, (size_t)s->cap_records * sizeof(Record));
	}
	Record r = {s->now, kind, job, worker};
	s->records[s->nrecords++] = r;
}

static void mark_ready(Simulator *s, int job) {
	s->ready_at[job] = s->now;
	heap_push(&s->ready, job);
}

static void complete(Simulator *s, int job) {
	const Node *n = &s->g->nodes[job];
	add_record(s, KIND_FINISH, job, s->worker_of[job]);
	worker_pool_release(&s->workers, s->worker_of[job]);
	resource_pool_release(&s->res, n->reqs, n->nreqs);
	s->finished++;
	for (int i = 0; i < n->dependents.len; i++) {
		int d = n->dependents.data[i];
		s->pending[d]--;
		if (s->pending[d] == 0) mark_ready(s, d);
	}
}

static void start(Simulator *s, int job) {
	const Node *n = &s->g->nodes[job];
	int w = worker_pool_acquire(&s->workers);
	resource_pool_acquire(&s->res, n->reqs, n->nreqs);
	s->worker_of[job] = w;
	s->waits[job] = s->now - s->ready_at[job];
	s->end_time[job] = s->now + n->dur;
	s->workers.busy_time[w] += n->dur;
	heap_push(&s->events, job);
	add_record(s, KIND_START, job, w);
}

static void dispatch(Simulator *s) {
	IntVec skipped = {0};
	while (heap_len(&s->ready) > 0 && s->workers.idle > 0) {
		int job = heap_pop(&s->ready);
		const Node *n = &s->g->nodes[job];
		if (!resource_pool_can_acquire(&s->res, n->reqs, n->nreqs)) {
			intvec_push(&skipped, job);
			continue;
		}
		start(s, job);
	}
	for (int i = 0; i < skipped.len; i++) heap_push(&s->ready, skipped.data[i]);
	intvec_free(&skipped);
}

static void run(Simulator *s) {
	for (int i = 0; i < s->g->nnodes; i++) {
		s->pending[i] = s->g->nodes[i].deps.len;
		if (s->pending[i] == 0) mark_ready(s, i);
	}
	dispatch(s);
	while (heap_len(&s->events) > 0) {
		int job = heap_pop(&s->events);
		s->now = s->end_time[job];
		complete(s, job);
		while (heap_len(&s->events) > 0 && s->end_time[heap_peek(&s->events)] == s->now) {
			complete(s, heap_pop(&s->events));
		}
		dispatch(s);
	}
}

static int *copy_ints(const int *src, int n) {
	int *out = xcalloc((size_t)n, sizeof(int));
	for (int i = 0; i < n; i++) out[i] = src[i];
	return out;
}

static Result *collect(Simulator *s) {
	Result *r = xcalloc(1, sizeof(Result));
	r->records = s->records;
	r->nrecords = s->nrecords;
	r->makespan = s->now;
	r->nworkers = s->workers.n;
	r->busy_time = copy_ints(s->workers.busy_time, s->workers.n);
	r->njobs = s->g->nnodes;
	r->waits = copy_ints(s->waits, s->g->nnodes);
	r->nres = s->res.n;
	r->peaks = copy_ints(s->res.peak, s->res.n);
	return r;
}

Result *simulate(const Graph *g) {
	Simulator s;
	int n = g->nnodes;
	memset(&s, 0, sizeof s);
	s.g = g;
	worker_pool_init(&s.workers, g->workers);
	resource_pool_init(&s.res, g->capacity, g->ncap);
	s.pending = xcalloc((size_t)n, sizeof(int));
	s.end_time = xcalloc((size_t)n, sizeof(int));
	s.ready_at = xcalloc((size_t)n, sizeof(int));
	s.waits = xcalloc((size_t)n, sizeof(int));
	s.worker_of = xcalloc((size_t)n, sizeof(int));
	heap_init(&s.ready, ready_less, &s);
	heap_init(&s.events, event_less, &s);
	run(&s);
	Result *r = collect(&s);
	heap_free(&s.ready);
	heap_free(&s.events);
	worker_pool_free(&s.workers);
	resource_pool_free(&s.res);
	free(s.pending);
	free(s.end_time);
	free(s.ready_at);
	free(s.waits);
	free(s.worker_of);
	return r;
}

void result_free(Result *r) {
	free(r->records);
	free(r->busy_time);
	free(r->waits);
	free(r->peaks);
	free(r);
}
