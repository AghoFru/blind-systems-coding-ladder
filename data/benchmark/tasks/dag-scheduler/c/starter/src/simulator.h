#pragma once

#include "graph.h"
#include "heap.h"
#include "pool.h"

typedef enum { KIND_START = 0, KIND_FINISH = 1 } RecordKind;

typedef struct {
	int time;
	RecordKind kind;
	int job, worker;
} Record;

typedef struct {
	Record *records;
	int nrecords, makespan, *busy_time, nworkers, *waits, njobs;
	int *peaks, nres;
} Result;

typedef struct {
	const Graph *g;
	WorkerPool workers;
	ResourcePool res;
	Heap ready, events;
	int *pending, *end_time, *ready_at, *waits, *worker_of;
	Record *records;
	int nrecords, cap_records, now, finished;
} Simulator;

Result *simulate(const Graph *g);
void result_free(Result *r);

