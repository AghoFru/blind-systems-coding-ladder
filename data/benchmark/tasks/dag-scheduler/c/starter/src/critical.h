#pragma once

#include "graph.h"
#include "text.h"

typedef struct {
	IntVec jobs;
	int length;
} CriticalPath;

CriticalPath compute_critical_path(const Graph *g);
int *compute_slack(const Graph *g);

