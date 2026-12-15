package main

// group is one set of source rows that share the same GROUP BY key values.
type group struct {
	Key  []Value
	Rows []Row
}

// checkGrouped verifies that a non-aggregate select expression only uses GROUP BY columns.
func checkGrouped(e *Expr, groupBy []*Expr) error {
	if e == nil {
		return nil
	}
	for _, g := range groupBy {
		if exprEqual(e, g) {
			return nil
		}
	}
	switch e.Kind {
	case ExprColumn:
		return newError(ErrRuntime, "column \"%s\" must appear in GROUP BY or be used in an aggregate", e.Text)
	case ExprAgg:
		return nil
	}
	if err := checkGrouped(e.Left, groupBy); err != nil {
		return err
	}
	return checkGrouped(e.Right, groupBy)
}

// buildGroups partitions rows by the GROUP BY expressions in order of first appearance.
// Without GROUP BY all rows form one group, even when there are none.
func buildGroups(schema *Schema, groupBy []*Expr, rows []Row) ([]*group, error) {
	if len(groupBy) == 0 {
		return []*group{{Rows: rows}}, nil
	}
	var groups []*group
	for _, row := range rows {
		key := make([]Value, len(groupBy))
		for i, e := range groupBy {
			v, err := evalExpr(e, schema, row)
			if err != nil {
				return nil, err
			}
			key[i] = v
		}
		var found *group
		for _, g := range groups {
			if sameKey(g.Key, key) {
				found = g
				break
			}
		}
		if found == nil {
			found = &group{Key: key}
			groups = append(groups, found)
		}
		found.Rows = append(found.Rows, row)
	}
	return groups, nil
}

func sameKey(a, b []Value) bool {
	for i := range a {
		if !sameValue(a[i], b[i]) {
			return false
		}
	}
	return true
}

func projectGroups(schema *Schema, st *Stmt, source []Row, items []SelectItem, keys []orderKey) ([]outRow, error) {
	for _, it := range items {
		if err := checkGrouped(it.Expr, st.GroupBy); err != nil {
			return nil, err
		}
	}
	groups, err := buildGroups(schema, st.GroupBy, source)
	if err != nil {
		return nil, err
	}
	var out []outRow
	for _, g := range groups {
		vals := make(Row, len(items))
		for i, it := range items {
			if vals[i], err = evalInGroup(it.Expr, schema, g); err != nil {
				return nil, err
			}
		}
		ks, err := sortKeysFor(keys, vals, func(e *Expr) (Value, error) {
			if err := checkGrouped(e, st.GroupBy); err != nil {
				return nullValue(), err
			}
			return evalInGroup(e, schema, g)
		})
		if err != nil {
			return nil, err
		}
		out = append(out, outRow{Values: vals, Keys: ks})
	}
	return out, nil
}

// evalInGroup evaluates an aggregate over the group, or any other expression against the
// first row of the group.
func evalInGroup(e *Expr, schema *Schema, g *group) (Value, error) {
	if e.Kind == ExprAgg {
		return computeAggregate(e, schema, g.Rows)
	}
	if len(g.Rows) == 0 {
		return evalExpr(e, nil, nil)
	}
	return evalExpr(e, schema, g.Rows[0])
}

func computeAggregate(e *Expr, schema *Schema, rows []Row) (Value, error) {
	if e.Star {
		return intValue(int64(len(rows))), nil
	}
	var acc Value
	var count int64
	for _, row := range rows {
		v, err := evalExpr(e.Left, schema, row)
		if err != nil {
			return nullValue(), err
		}
		if v.IsNull() {
			continue
		}
		count++
		if acc, err = foldAggregate(e.Agg, acc, v); err != nil {
			return nullValue(), err
		}
	}
	if e.Agg == AggCount {
		return intValue(count), nil
	}
	return acc, nil
}

// foldAggregate combines the running value acc (NULL before the first input) with v.
func foldAggregate(fn AggFunc, acc, v Value) (Value, error) {
	switch fn {
	case AggSum:
		if v.Kind != ValInt {
			return acc, newError(ErrType, "type mismatch")
		}
		if acc.IsNull() {
			return v, nil
		}
		return intValue(acc.Int + v.Int), nil
	case AggMin, AggMax:
		if acc.IsNull() {
			return v, nil
		}
		c, err := compareValues(v, acc)
		if err != nil {
			return acc, err
		}
		if (fn == AggMin && c < 0) || (fn == AggMax && c > 0) {
			return v, nil
		}
	}
	return acc, nil
}
