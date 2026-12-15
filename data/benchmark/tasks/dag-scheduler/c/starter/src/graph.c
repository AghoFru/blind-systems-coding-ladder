#include "graph.h"

#include <stdlib.h>
#include <string.h>

#include "cycle.h"

static void node_add_req(Node *n, int res, int count) {
	for (int i = 0; i < n->nreqs; i++) {
		if (n->reqs[i].res == res) { n->reqs[i].count += count; return; }
	}
	n->reqs = xrealloc(n->reqs, (size_t)(n->nreqs + 1) * sizeof(Req));
	n->reqs[n->nreqs].res = res;
	n->reqs[n->nreqs].count = count;
	n->nreqs++;
}

static int add_resources(Graph *g, const Problem *p, Err *e) {
	for (int i = 0; i < p->nresources; i++) {
		int fresh;
		symtab_intern(&g->res_names, p->resources[i].name, &fresh);
		if (!fresh) { err_set(e, "duplicate resource '%s'", p->resources[i].name); return -1; }
		g->capacity = xrealloc(g->capacity, (size_t)(g->ncap + 1) * sizeof(int));
		g->capacity[g->ncap++] = p->resources[i].count;
	}
	return 0;
}

static int resolve_deps(Graph *g, Node *n, const JobDecl *jd, Err *e) {
	for (int i = 0; i < jd->after.len; i++) {
		int id = symtab_lookup(&g->jobs, jd->after.items[i]);
		if (id < 0) {
			err_set(e, "job '%s' depends on unknown job '%s'", jd->name, jd->after.items[i]);
			return -1;
		}
		if (!intvec_contains(&n->deps, id)) intvec_push(&n->deps, id);
	}
	return 0;
}

static int resolve_job(Graph *g, int idx, const JobDecl *jd, Err *e) {
	Node *n = &g->nodes[idx];
	n->id = idx;
	n->name = symtab_name(&g->jobs, idx);
	n->dur = jd->dur;
	n->prio = jd->prio;
	if (resolve_deps(g, n, jd, e) != 0) return -1;
	for (int i = 0; i < jd->nres; i++) {
		int rid = symtab_lookup(&g->res_names, jd->res[i].name);
		if (rid < 0) {
			err_set(e, "job '%s' uses unknown resource '%s'", jd->name, jd->res[i].name);
			return -1;
		}
		node_add_req(n, rid, jd->res[i].count);
	}
	for (int i = 0; i < n->nreqs; i++) {
		Req rq = n->reqs[i];
		if (rq.count > g->capacity[rq.res]) {
			err_set(e, "job '%s' needs %d of '%s' but capacity is %d", jd->name, rq.count,
				symtab_name(&g->res_names, rq.res), g->capacity[rq.res]);
			return -1;
		}
	}
	return 0;
}

static void link_dependents(Graph *g) {
	for (int i = 0; i < g->nnodes; i++) {
		for (int k = 0; k < g->nodes[i].deps.len; k++) {
			intvec_push(&g->nodes[g->nodes[i].deps.data[k]].dependents, i);
		}
	}
}

static char *format_cycle(const Graph *g, const IntVec *cyc) {
	StrBuf b;
	sb_init(&b);
	for (int i = 0; i < cyc->len; i++) {
		sb_add(&b, g->nodes[cyc->data[i]].name);
		sb_add(&b, " -> ");
	}
	sb_add(&b, g->nodes[cyc->data[0]].name);
	return b.data;
}

static int check_names(Graph *g, const Problem *p, Err *e) {
	for (int i = 0; i < p->njobs; i++) {
		int fresh;
		symtab_intern(&g->jobs, p->jobs[i].name, &fresh);
		if (!fresh) { err_set(e, "duplicate job '%s'", p->jobs[i].name); return -1; }
	}
	return 0;
}

int graph_build(const Problem *p, Graph *g, Err *e) {
	memset(g, 0, sizeof *g);
	symtab_init(&g->jobs);
	symtab_init(&g->res_names);
	if (p->njobs > MAX_JOBS) { err_set(e, "too many jobs"); return -1; }
	if (p->nresources > MAX_RESOURCES) { err_set(e, "too many resources"); return -1; }
	g->workers = p->workers;
	if (add_resources(g, p, e) != 0 || check_names(g, p, e) != 0) return -1;
	g->nnodes = p->njobs;
	g->nodes = xcalloc((size_t)p->njobs, sizeof(Node));
	for (int i = 0; i < p->njobs; i++) if (resolve_job(g, i, &p->jobs[i], e) != 0) return -1;
	link_dependents(g);
	IntVec cyc = find_cycle(g);
	if (cyc.len > 0) {
		char *text = format_cycle(g, &cyc);
		err_set(e, "cycle: %s", text);
		free(text);
		intvec_free(&cyc);
		return -1;
	}
	intvec_free(&cyc);
	return 0;
}

void graph_free(Graph *g) {
	for (int i = 0; i < g->nnodes; i++) {
		intvec_free(&g->nodes[i].deps);
		intvec_free(&g->nodes[i].dependents);
		free(g->nodes[i].reqs);
	}
	free(g->nodes);
	free(g->capacity);
	symtab_free(&g->jobs);
	symtab_free(&g->res_names);
	memset(g, 0, sizeof *g);
}

IntVec graph_roots(const Graph *g) {
	IntVec out = {0};
	for (int i = 0; i < g->nnodes; i++) if (g->nodes[i].deps.len == 0) intvec_push(&out, i);
	return out;
}

IntVec graph_leaves(const Graph *g) {
	IntVec out = {0};
	for (int i = 0; i < g->nnodes; i++) if (g->nodes[i].dependents.len == 0) intvec_push(&out, i);
	return out;
}

char *graph_join_names(const Graph *g, const IntVec *ids) {
	StrBuf b;
	sb_init(&b);
	for (int i = 0; i < ids->len; i++) {
		if (i > 0) sb_add(&b, ",");
		sb_add(&b, g->nodes[ids->data[i]].name);
	}
	return b.data;
}
