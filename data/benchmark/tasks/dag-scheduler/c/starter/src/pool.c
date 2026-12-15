#include "pool.h"

#include <stdlib.h>
#include <string.h>

void resource_pool_init(ResourcePool *p, const int *capacity, int n) {
	p->n = n;
	p->free_units = xcalloc((size_t)n, sizeof(int));
	p->cap = xcalloc((size_t)n, sizeof(int));
	p->peak = xcalloc((size_t)n, sizeof(int));
	for (int i = 0; i < n; i++) {
		p->free_units[i] = capacity[i];
		p->cap[i] = capacity[i];
	}
}

void resource_pool_free(ResourcePool *p) {
	free(p->free_units);
	free(p->cap);
	free(p->peak);
	memset(p, 0, sizeof *p);
}

int resource_pool_can_acquire(const ResourcePool *p, const Req *reqs, int n) {
	for (int i = 0; i < n; i++) if (p->free_units[reqs[i].res] < reqs[i].count) return 0;
	return 1;
}

void resource_pool_acquire(ResourcePool *p, const Req *reqs, int n) {
	for (int i = 0; i < n; i++) {
		int r = reqs[i].res;
		p->free_units[r] -= reqs[i].count;
		int used = p->cap[r] - p->free_units[r];
		if (used > p->peak[r]) p->peak[r] = used;
	}
}

void resource_pool_release(ResourcePool *p, const Req *reqs, int n) {
	for (int i = 0; i < n; i++) p->free_units[reqs[i].res] += reqs[i].count;
}

void worker_pool_init(WorkerPool *w, int n) {
	w->n = n;
	w->idle = n;
	w->busy = xcalloc((size_t)n, sizeof(char));
	w->busy_time = xcalloc((size_t)n, sizeof(int));
}

void worker_pool_free(WorkerPool *w) {
	free(w->busy);
	free(w->busy_time);
	memset(w, 0, sizeof *w);
}

int worker_pool_acquire(WorkerPool *w) {
	for (int i = 0; i < w->n; i++) {
		if (!w->busy[i]) {
			w->busy[i] = 1;
			w->idle--;
			return i;
		}
	}
	return -1;
}

void worker_pool_release(WorkerPool *w, int i) {
	w->busy[i] = 0;
	w->idle++;
}
