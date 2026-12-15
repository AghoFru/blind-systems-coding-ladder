#pragma once

#include "graph.h"

typedef struct {
	int *free_units, *cap, *peak, n;
} ResourcePool;

typedef struct {
	char *busy;
	int *busy_time, n, idle;
} WorkerPool;

void resource_pool_init(ResourcePool *p, const int *capacity, int n);
void resource_pool_free(ResourcePool *p);
int resource_pool_can_acquire(const ResourcePool *p, const Req *reqs, int n);
void resource_pool_acquire(ResourcePool *p, const Req *reqs, int n);
void resource_pool_release(ResourcePool *p, const Req *reqs, int n);

void worker_pool_init(WorkerPool *w, int n);
void worker_pool_free(WorkerPool *w);
int worker_pool_acquire(WorkerPool *w);
void worker_pool_release(WorkerPool *w, int i);

