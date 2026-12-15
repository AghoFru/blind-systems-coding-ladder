#pragma once

#include "critical.h"
#include "graph.h"
#include "simulator.h"

int percent(int busy, int total);
char *format_report(const Graph *g, const Result *r, const CriticalPath *cp, const int *slack);

