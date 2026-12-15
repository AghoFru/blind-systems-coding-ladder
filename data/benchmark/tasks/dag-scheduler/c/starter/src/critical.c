#include "critical.h"

#include <stdlib.h>

static int name_less(const Graph *g, int a, int b) {
	return compare_strings(g->nodes[a].name, g->nodes[b].name) < 0;
}

static IntVec topo_order(const Graph *g) {
	IntVec queue = {0};
	int *left = xcalloc((size_t)g->nnodes, sizeof(int));
	for (int i = 0; i < g->nnodes; i++) {
		left[i] = g->nodes[i].deps.len;
		if (left[i] == 0) intvec_push(&queue, i);
	}
	for (int head = 0; head < queue.len; head++) {
		const IntVec *deps = &g->nodes[queue.data[head]].dependents;
		for (int k = 0; k < deps->len; k++) {
			int d = deps->data[k];
			left[d]--;
			if (left[d] == 0) intvec_push(&queue, d);
		}
	}
	free(left);
	return queue;
}

static void fill_best(const Graph *g, const IntVec *order, int *best, int *pred) {
	for (int i = 0; i < order->len; i++) {
		int id = order->data[i];
		const Node *node = &g->nodes[id];
		int base = 0;
		pred[id] = -1;
		for (int k = 0; k < node->deps.len; k++) {
			int d = node->deps.data[k];
			if (pred[id] < 0 || best[d] > base ||
			    (best[d] == base && name_less(g, d, pred[id]))) {
				base = best[d];
				pred[id] = d;
			}
		}
		best[id] = base + node->dur;
	}
}

CriticalPath compute_critical_path(const Graph *g) {
	CriticalPath cp = {{0}, 0};
	int n = g->nnodes;
	if (n == 0) return cp;
	int *best = xcalloc((size_t)n, sizeof(int));
	int *pred = xcalloc((size_t)n, sizeof(int));
	IntVec order = topo_order(g);
	fill_best(g, &order, best, pred);
	int end = 0;
	for (int id = 1; id < n; id++) {
		if (best[id] > best[end] || (best[id] == best[end] && name_less(g, id, end))) end = id;
	}
	IntVec rev = {0};
	for (int id = end; id >= 0; id = pred[id]) intvec_push(&rev, id);
	for (int i = rev.len - 1; i >= 0; i--) intvec_push(&cp.jobs, rev.data[i]);
	cp.length = best[end];
	intvec_free(&rev);
	intvec_free(&order);
	free(best);
	free(pred);
	return cp;
}

int *compute_slack(const Graph *g) {
	int n = g->nnodes;
	IntVec order = topo_order(g);
	int *early_finish = xcalloc((size_t)n, sizeof(int));
	int *late_start = xcalloc((size_t)n, sizeof(int));
	int *slack = xcalloc((size_t)n, sizeof(int));
	int project = 0;
	for (int i = 0; i < order.len; i++) {
		int id = order.data[i];
		int start = 0;
		for (int k = 0; k < g->nodes[id].deps.len; k++) {
			int d = g->nodes[id].deps.data[k];
			if (early_finish[d] > start) start = early_finish[d];
		}
		early_finish[id] = start + g->nodes[id].dur;
		if (early_finish[id] > project) project = early_finish[id];
	}
	for (int i = order.len - 1; i >= 0; i--) {
		int id = order.data[i];
		int late_finish = project;
		for (int k = 0; k < g->nodes[id].dependents.len; k++) {
			int d = g->nodes[id].dependents.data[k];
			if (late_start[d] < late_finish) late_finish = late_start[d];
		}
		late_start[id] = late_finish - g->nodes[id].dur;
		slack[id] = late_start[id] - (early_finish[id] - g->nodes[id].dur);
	}
	intvec_free(&order);
	free(early_finish);
	free(late_start);
	return slack;
}
