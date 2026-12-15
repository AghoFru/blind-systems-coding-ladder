package main

import "fmt"

// Result is what executing one statement produces. Statements that do not return rows set
// Message. Queries set IsQuery with Columns and Rows.
type Result struct {
	Message string
	IsQuery bool
	Columns []string
	Rows    []Row
}

func execute(db *Database, st *Stmt) (*Result, error) {
	switch st.Kind {
	case StmtCreate:
		schema, err := newSchema(st.Table, st.Columns)
		if err != nil {
			return nil, err
		}
		if err = db.Create(schema); err != nil {
			return nil, err
		}
		return &Result{Message: "OK"}, nil
	case StmtInsert:
		return execInsert(db, st)
	case StmtSelect:
		return execSelect(db, st)
	case StmtDelete:
		return execDelete(db, st)
	}
	return execUpdate(db, st)
}

func lookupTable(db *Database, name string) (*Table, error) {
	t := db.Find(name)
	if t == nil {
		return nil, newError(ErrCatalog, "no such table \"%s\"", name)
	}
	return t, nil
}

// checkStorable verifies that v fits column col of the schema.
func checkStorable(col Column, v Value) error {
	if !acceptsValue(col.Type, v) {
		return newError(ErrType, "type mismatch for column \"%s\"", col.Name)
	}
	return nil
}

func execInsert(db *Database, st *Stmt) (*Result, error) {
	t, err := lookupTable(db, st.Table)
	if err != nil {
		return nil, err
	}
	schema := t.Schema
	targets := make([]int, 0, len(schema.Columns))
	if st.InsertCols == nil {
		for i := range schema.Columns {
			targets = append(targets, i)
		}
	}
	for _, name := range st.InsertCols {
		idx := schema.FindColumn(name)
		if idx < 0 {
			return nil, newError(ErrCatalog, "no such column \"%s\"", name)
		}
		targets = append(targets, idx)
	}
	var built []Row
	for _, exprs := range st.Rows {
		if len(exprs) != len(targets) {
			return nil, newError(ErrSyntax, "expected %d values but got %d", len(targets), len(exprs))
		}
		row := make(Row, len(schema.Columns))
		for i, e := range exprs {
			v, err := evalExpr(e, nil, nil)
			if err != nil {
				return nil, err
			}
			if err = checkStorable(schema.Columns[targets[i]], v); err != nil {
				return nil, err
			}
			row[targets[i]] = v
		}
		built = append(built, row)
	}
	for _, row := range built {
		t.Append(row)
	}
	return &Result{Message: fmt.Sprintf("INSERT %d", len(built))}, nil
}

// matches reports whether a row passes the WHERE clause. A missing clause matches all rows.
func matches(where *Expr, schema *Schema, row Row) (bool, error) {
	if where == nil {
		return true, nil
	}
	v, err := evalExpr(where, schema, row)
	if err != nil {
		return false, err
	}
	truth, known, err := truthOf(v)
	return truth && known, err
}

func execDelete(db *Database, st *Stmt) (*Result, error) {
	t, err := lookupTable(db, st.Table)
	if err != nil {
		return nil, err
	}
	keep := make([]bool, len(t.Rows))
	for i, row := range t.Rows {
		hit, err := matches(st.Where, t.Schema, row)
		if err != nil {
			return nil, err
		}
		keep[i] = !hit
	}
	return &Result{Message: fmt.Sprintf("DELETE %d", t.Retain(keep))}, nil
}

func execUpdate(db *Database, st *Stmt) (*Result, error) {
	t, err := lookupTable(db, st.Table)
	if err != nil {
		return nil, err
	}
	idx := make([]int, len(st.Sets))
	for i, set := range st.Sets {
		if idx[i] = t.Schema.FindColumn(set.Column); idx[i] < 0 {
			return nil, newError(ErrCatalog, "no such column \"%s\"", set.Column)
		}
	}
	// Compute every new row first so a failing row leaves the table untouched.
	updated := make(map[int]Row)
	for i, row := range t.Rows {
		hit, err := matches(st.Where, t.Schema, row)
		if err != nil {
			return nil, err
		}
		if !hit {
			continue
		}
		next := append(Row(nil), row...)
		for j, set := range st.Sets {
			v, err := evalExpr(set.Value, t.Schema, row)
			if err != nil {
				return nil, err
			}
			if err = checkStorable(t.Schema.Columns[idx[j]], v); err != nil {
				return nil, err
			}
			next[idx[j]] = v
		}
		updated[i] = next
	}
	for i, row := range updated {
		t.Rows[i] = row
	}
	return &Result{Message: fmt.Sprintf("UPDATE %d", len(updated))}, nil
}

// expandItems replaces * with one column reference per table column.
func expandItems(schema *Schema, items []SelectItem) []SelectItem {
	var out []SelectItem
	for _, it := range items {
		if !it.Star {
			out = append(out, it)
			continue
		}
		for _, c := range schema.Columns {
			out = append(out, SelectItem{Expr: &Expr{Kind: ExprColumn, Text: c.Name}})
		}
	}
	return out
}

// outputName is the header shown for a select item.
func outputName(it SelectItem) string {
	if it.Alias != "" {
		return it.Alias
	}
	e := it.Expr
	switch e.Kind {
	case ExprColumn:
		return e.Text
	case ExprAgg:
		fn := [...]string{"count", "sum", "min", "max"}[e.Agg]
		if e.Star {
			return fn + "(*)"
		}
		if e.Left.Kind == ExprColumn {
			return fn + "(" + e.Left.Text + ")"
		}
		return fn + "(expr)"
	}
	return "?column?"
}

func execSelect(db *Database, st *Stmt) (*Result, error) {
	t, err := lookupTable(db, st.Table)
	if err != nil {
		return nil, err
	}
	var source []Row
	for _, row := range t.Rows {
		hit, err := matches(st.Where, t.Schema, row)
		if err != nil {
			return nil, err
		}
		if hit {
			source = append(source, row)
		}
	}
	items := expandItems(t.Schema, st.Items)
	names := make([]string, len(items))
	grouped := len(st.GroupBy) > 0
	for i, it := range items {
		names[i] = outputName(it)
		grouped = grouped || containsAggregate(it.Expr)
	}
	keys := resolveOrderKeys(st.OrderBy, items, names)
	var out []outRow
	if grouped {
		out, err = projectGroups(t.Schema, st, source, items, keys)
	} else {
		out, err = projectRows(t.Schema, source, items, keys)
	}
	if err != nil {
		return nil, err
	}
	sortRows(out, st.OrderBy)
	out = applyWindow(out, st.Limit, st.Offset)
	res := &Result{IsQuery: true, Columns: names}
	for _, r := range out {
		res.Rows = append(res.Rows, r.Values)
	}
	return res, nil
}

// orderKey says where the sort value of one ORDER BY item comes from: an output column when
// Out >= 0, otherwise the expression evaluated against the source row.
type orderKey struct {
	Out  int
	Expr *Expr
}

func resolveOrderKeys(order []OrderItem, items []SelectItem, names []string) []orderKey {
	keys := make([]orderKey, len(order))
	for i, o := range order {
		keys[i] = orderKey{Out: -1, Expr: o.Expr}
		if o.Expr.Kind == ExprColumn {
			for j, n := range names {
				if n == o.Expr.Text {
					keys[i].Out = j
					break
				}
			}
		}
		for j := 0; j < len(items) && keys[i].Out < 0; j++ {
			if exprEqual(items[j].Expr, o.Expr) {
				keys[i].Out = j
			}
		}
	}
	return keys
}

func projectRows(schema *Schema, source []Row, items []SelectItem, keys []orderKey) ([]outRow, error) {
	var out []outRow
	for _, row := range source {
		vals := make(Row, len(items))
		for i, it := range items {
			v, err := evalExpr(it.Expr, schema, row)
			if err != nil {
				return nil, err
			}
			vals[i] = v
		}
		ks, err := sortKeysFor(keys, vals, func(e *Expr) (Value, error) {
			return evalExpr(e, schema, row)
		})
		if err != nil {
			return nil, err
		}
		out = append(out, outRow{Values: vals, Keys: ks})
	}
	return out, nil
}

func sortKeysFor(keys []orderKey, vals Row, eval func(*Expr) (Value, error)) ([]Value, error) {
	ks := make([]Value, len(keys))
	for i, k := range keys {
		if k.Out >= 0 {
			ks[i] = vals[k.Out]
			continue
		}
		v, err := eval(k.Expr)
		if err != nil {
			return nil, err
		}
		ks[i] = v
	}
	return ks, nil
}

func applyWindow(rows []outRow, limit, offset int64) []outRow {
	if offset >= int64(len(rows)) {
		return nil
	}
	rows = rows[offset:]
	if limit >= 0 && limit < int64(len(rows)) {
		rows = rows[:limit]
	}
	return rows
}
