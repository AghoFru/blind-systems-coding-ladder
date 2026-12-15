package main

import "sort"

// outRow is one result row together with the values it is ordered by.
type outRow struct {
	Values Row
	Keys   []Value
}

// compareKeys orders two key lists according to the ORDER BY items.
func compareKeys(a, b []Value, order []OrderItem) int {
	for i := range order {
		c := compareNullsFirst(a[i], b[i])
		if order[i].Desc && !a[i].IsNull() && !b[i].IsNull() {
			c = -c
		}
		if c != 0 {
			return c
		}
	}
	return 0
}

// sortRows orders rows by their keys. The sort is stable so equal rows keep scan order.
func sortRows(rows []outRow, order []OrderItem) {
	if len(order) == 0 {
		return
	}
	sort.SliceStable(rows, func(i, j int) bool {
		return compareKeys(rows[i].Keys, rows[j].Keys, order) < 0
	})
}
