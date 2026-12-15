#ifndef EVAL_H
#define EVAL_H

#include "parser.h"
#include "store.h"

typedef struct {
    const Store *store;
    Value memo[SHEET_CELLS];
    unsigned char done[SHEET_CELLS];
    unsigned char cyclic[SHEET_CELLS];
} Eval;

/* Finds the cells on dependency cycles and drops every cached value. */
void eval_prepare(Eval *ev, const Store *store);

/* Value of one cell, V_EMPTY for an empty cell. */
Value eval_cell(Eval *ev, int index);

#endif
