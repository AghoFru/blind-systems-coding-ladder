#include "sort.h"

#include <string.h>

/* Orders two key lists according to the ORDER BY items. */
static int compare_keys(const Value *a, const Value *b, const OrderItem *order, int norder) {
	for (int i = 0; i < norder; i++) {
		int c = compare_nulls_first(a[i], b[i]);
		if (order[i].desc && a[i].kind != VAL_NULL && b[i].kind != VAL_NULL) c = -c;
		if (c != 0) return c;
	}
	return 0;
}

/* qsort is not stable, so equal rows are kept in scan order by a merge that prefers the left. */
static void merge_sort(OutRow *rows, OutRow *tmp, int n, const OrderItem *order, int norder) {
	if (n < 2) return;
	int mid = n / 2;
	merge_sort(rows, tmp, mid, order, norder);
	merge_sort(rows + mid, tmp, n - mid, order, norder);
	int i = 0, j = mid, k = 0;
	while (i < mid && j < n) {
		if (compare_keys(rows[j].keys, rows[i].keys, order, norder) < 0) tmp[k++] = rows[j++];
		else tmp[k++] = rows[i++];
	}
	while (i < mid) tmp[k++] = rows[i++];
	while (j < n) tmp[k++] = rows[j++];
	memcpy(rows, tmp, (size_t)n * sizeof *rows);
}

void sort_rows(Arena *a, OutRow *rows, int n, const OrderItem *order, int norder) {
	if (norder == 0 || n < 2) return;
	OutRow *tmp = arena_alloc(a, (size_t)n * sizeof *tmp);
	merge_sort(rows, tmp, n, order, norder);
}

int sort_keys_for(Arena *a, const OrderKey *keys, int nkeys, const Value *vals, EvalFn eval,
	void *ctx, Value **out) {
	Value *ks = arena_alloc(a, (size_t)(nkeys > 0 ? nkeys : 1) * sizeof *ks);
	for (int i = 0; i < nkeys; i++) {
		if (keys[i].out >= 0) ks[i] = vals[keys[i].out];
		else if (eval(ctx, keys[i].expr, &ks[i])) return 1;
	}
	*out = ks;
	return 0;
}
