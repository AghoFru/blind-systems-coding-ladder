#include "cycle.h"

#include <stdlib.h>

enum { COLOR_WHITE = 0, COLOR_GRAY, COLOR_BLACK };

typedef struct {
	const Graph *g;
	int *color;
	IntVec stack;
	IntVec *order;
	IntVec result;
} CycleFinder;

static IntVec sort_by_name(const Graph *g, const IntVec *ids) {
	IntVec out = {0};
	for (int i = 0; i < ids->len; i++) intvec_push(&out, ids->data[i]);
	for (int i = 1; i < out.len; i++) {
		int v = out.data[i];
		int j = i - 1;
		while (j >= 0 &&
		       compare_strings(g->nodes[out.data[j]].name, g->nodes[v].name) > 0) {
			out.data[j + 1] = out.data[j];
			j--;
		}
		out.data[j + 1] = v;
	}
	return out;
}

static IntVec extract(const CycleFinder *cf, int start) {
	int pos = 0;
	IntVec out = {0};
	for (int i = 0; i < cf->stack.len; i++) if (cf->stack.data[i] == start) { pos = i; break; }
	for (int i = pos; i < cf->stack.len; i++) intvec_push(&out, cf->stack.data[i]);
	return out;
}

static int rotation_less(const CycleFinder *cf, const IntVec *cyc, int a, int b) {
	int n = cyc->len;
	for (int i = 0; i < n; i++) {
		const char *x = cf->g->nodes[cyc->data[(a + i) % n]].name;
		const char *y = cf->g->nodes[cyc->data[(b + i) % n]].name;
		int c = compare_strings(x, y);
		if (c != 0) return c < 0;
	}
	return 0;
}

static IntVec canonical(const CycleFinder *cf, IntVec *cyc) {
	int best = 0;
	IntVec out = {0};
	for (int r = 1; r < cyc->len; r++) if (rotation_less(cf, cyc, r, best)) best = r;
	for (int i = 0; i < cyc->len; i++) intvec_push(&out, cyc->data[(best + i) % cyc->len]);
	intvec_free(cyc);
	return out;
}

static int visit(CycleFinder *cf, int id) {
	cf->color[id] = COLOR_GRAY;
	intvec_push(&cf->stack, id);
	for (int i = 0; i < cf->order[id].len; i++) {
		int dep = cf->order[id].data[i];
		if (cf->color[dep] == COLOR_GRAY) {
			IntVec raw = extract(cf, dep);
			cf->result = canonical(cf, &raw);
			return 1;
		}
		if (cf->color[dep] == COLOR_WHITE && visit(cf, dep)) return 1;
	}
	cf->stack.len--;
	cf->color[id] = COLOR_BLACK;
	return 0;
}

IntVec find_cycle(const Graph *g) {
	CycleFinder cf = {0};
	cf.g = g;
	cf.color = xcalloc((size_t)g->nnodes, sizeof(int));
	cf.order = xcalloc((size_t)g->nnodes, sizeof(IntVec));
	for (int i = 0; i < g->nnodes; i++) cf.order[i] = sort_by_name(g, &g->nodes[i].deps);
	int *ids = symtab_sorted_ids(&g->jobs);
	for (int i = 0; i < g->nnodes; i++) {
		if (cf.color[ids[i]] == COLOR_WHITE && visit(&cf, ids[i])) break;
	}
	free(ids);
	for (int i = 0; i < g->nnodes; i++) intvec_free(&cf.order[i]);
	free(cf.order);
	free(cf.color);
	intvec_free(&cf.stack);
	return cf.result;
}
