#include "report.h"

#include <stdlib.h>

#include "text.h"

int percent(int busy, int total) {
	if (total <= 0) return 0;
	return (int)(((long long)busy * 200 + total) / (2LL * total));
}

static void add_record(StrBuf *b, const Graph *g, const Record *rec) {
	sb_add(b, "t=");
	sb_add_int(b, rec->time);
	sb_add(b, rec->kind == KIND_FINISH ? " finish " : " start ");
	sb_add(b, g->nodes[rec->job].name);
	sb_add(b, " w");
	sb_add_int(b, rec->worker + 1);
	sb_add(b, "\n");
}

static void add_critical(StrBuf *b, const Graph *g, const CriticalPath *cp) {
	if (cp->jobs.len == 0) { sb_add(b, "critical path: (none) (length 0)"); return; }
	sb_add(b, "critical path: ");
	for (int i = 0; i < cp->jobs.len; i++) {
		if (i > 0) sb_add(b, " -> ");
		sb_add(b, g->nodes[cp->jobs.data[i]].name);
	}
	sb_add(b, " (length ");
	sb_add_int(b, cp->length);
	sb_add(b, ")");
}

static void add_structure(StrBuf *b, const Graph *g, const Result *r) {
	IntVec roots = graph_roots(g);
	IntVec leaves = graph_leaves(g);
	char *rs = graph_join_names(g, &roots);
	char *ls = graph_join_names(g, &leaves);
	sb_add(b, "roots: ");
	sb_add(b, rs);
	sb_add(b, "\nleaves: ");
	sb_add(b, ls);
	sb_add(b, "\nresources:\n");
	for (int id = 0; id < r->nres; id++) {
		sb_add(b, symtab_name(&g->res_names, id));
		sb_add(b, ": ");
		sb_add_int(b, r->peaks[id]);
		sb_add(b, "/");
		sb_add_int(b, g->capacity[id]);
		sb_add(b, "\n");
	}
	free(rs);
	free(ls);
	intvec_free(&roots);
	intvec_free(&leaves);
}

static void add_per_job(StrBuf *b, const Graph *g, const char *title, const int *vals) {
	sb_add(b, title);
	sb_add(b, "\n");
	for (int id = 0; id < g->nnodes; id++) {
		sb_add(b, g->nodes[id].name);
		sb_add(b, ": ");
		sb_add_int(b, vals[id]);
		sb_add(b, "\n");
	}
}

char *format_report(const Graph *g, const Result *r, const CriticalPath *cp, const int *slack) {
	StrBuf b;
	sb_init(&b);
	sb_add(&b, "timeline:\n");
	for (int i = 0; i < r->nrecords; i++) add_record(&b, g, &r->records[i]);
	sb_add(&b, "makespan: ");
	sb_add_int(&b, r->makespan);
	sb_add(&b, "\nutilization:\n");
	for (int w = 0; w < r->nworkers; w++) {
		sb_add(&b, "w");
		sb_add_int(&b, w + 1);
		sb_add(&b, ": ");
		sb_add_int(&b, percent(r->busy_time[w], r->makespan));
		sb_add(&b, "%\n");
	}
	add_structure(&b, g, r);
	add_per_job(&b, g, "waits:", r->waits);
	add_per_job(&b, g, "slack:", slack);
	add_critical(&b, g, cp);
	sb_add(&b, "\n");
	return b.data;
}
