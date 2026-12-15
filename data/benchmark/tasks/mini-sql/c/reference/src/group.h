#ifndef GROUP_H
#define GROUP_H

#include "sort.h"
#include "storage.h"

/* Projects the source rows through a grouped SELECT. Aggregates and GROUP BY produce one output
 * row per group. */
int project_groups(Arena *a, const Schema *schema, const Stmt *st, const Value *const *source,
	int nsource, const SelectItem *items, int nitems, const OrderKey *keys, OutRow **out,
	int *nout);

#endif
