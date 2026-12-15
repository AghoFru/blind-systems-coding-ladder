#pragma once

#include "model.h"
#include "symtab.h"
#include "text.h"

typedef struct {
	int res, count;
} Req;

typedef struct {
	int id;
	const char *name;
	int dur, prio;
	IntVec deps, dependents;
	Req *reqs;
	int nreqs;
} Node;

typedef struct {
	int workers;
	Node *nodes;
	int nnodes;
	SymTab jobs, res_names;
	int *capacity, ncap;
} Graph;

int graph_build(const Problem *p, Graph *g, Err *e);
void graph_free(Graph *g);
IntVec graph_roots(const Graph *g);
IntVec graph_leaves(const Graph *g);
char *graph_join_names(const Graph *g, const IntVec *ids);

