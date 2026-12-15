package main

// evalExpr evaluates e against one row of schema. A nil schema means a constant context in
// which column references are errors. Aggregates are handled by the executor, not here.
func evalExpr(e *Expr, schema *Schema, row Row) (Value, error) {
	switch e.Kind {
	case ExprInt:
		return intValue(e.Int), nil
	case ExprText:
		return textValue(e.Text), nil
	case ExprNull:
		return nullValue(), nil
	case ExprColumn:
		if schema != nil {
			if idx := schema.FindColumn(e.Text); idx >= 0 {
				return row[idx], nil
			}
		}
		return nullValue(), newError(ErrCatalog, "no such column \"%s\"", e.Text)
	case ExprUnary:
		return evalUnary(e, schema, row)
	case ExprBinary:
		return evalBinary(e, schema, row)
	case ExprIsNull:
		v, err := evalExpr(e.Left, schema, row)
		if err != nil {
			return v, err
		}
		return boolValue(v.IsNull() != e.Negated), nil
	}
	return nullValue(), newError(ErrRuntime, "aggregate not allowed here")
}

func evalUnary(e *Expr, schema *Schema, row Row) (Value, error) {
	v, err := evalExpr(e.Left, schema, row)
	if err != nil || v.IsNull() {
		return v, err
	}
	if e.Op == OpNot {
		truth, _, err := truthOf(v)
		if err != nil {
			return nullValue(), err
		}
		return boolValue(!truth), nil
	}
	if v.Kind != ValInt {
		return nullValue(), newError(ErrType, "type mismatch")
	}
	return intValue(-v.Int), nil
}

func evalBinary(e *Expr, schema *Schema, row Row) (Value, error) {
	l, err := evalExpr(e.Left, schema, row)
	if err != nil {
		return l, err
	}
	r, err := evalExpr(e.Right, schema, row)
	if err != nil {
		return r, err
	}
	switch e.Op {
	case OpAnd, OpOr:
		return evalLogic(e.Op, l, r)
	case OpEq, OpNe, OpLt, OpLe, OpGt, OpGe:
		return evalComparison(e.Op, l, r)
	}
	return evalArithmetic(e.Op, l, r)
}

// evalLogic implements AND and OR with three-valued logic. Both operands are evaluated.
func evalLogic(op Op, l, r Value) (Value, error) {
	lt, lknown, err := truthOf(l)
	if err != nil {
		return nullValue(), err
	}
	rt, rknown, err := truthOf(r)
	if err != nil {
		return nullValue(), err
	}
	if op == OpAnd {
		if (lknown && !lt) || (rknown && !rt) {
			return boolValue(false), nil
		}
		if !lknown || !rknown {
			return nullValue(), nil
		}
		return boolValue(true), nil
	}
	if (lknown && lt) || (rknown && rt) {
		return boolValue(true), nil
	}
	if !lknown || !rknown {
		return nullValue(), nil
	}
	return boolValue(false), nil
}

func evalComparison(op Op, l, r Value) (Value, error) {
	if l.IsNull() || r.IsNull() {
		return nullValue(), nil
	}
	c, err := compareValues(l, r)
	if err != nil {
		return nullValue(), err
	}
	var ok bool
	switch op {
	case OpEq:
		ok = c == 0
	case OpNe:
		ok = c != 0
	case OpLt:
		ok = c < 0
	case OpLe:
		ok = c <= 0
	case OpGt:
		ok = c > 0
	default:
		ok = c >= 0
	}
	return boolValue(ok), nil
}

// evalArithmetic works on integers only. Results wrap around on overflow.
func evalArithmetic(op Op, l, r Value) (Value, error) {
	if l.IsNull() || r.IsNull() {
		return nullValue(), nil
	}
	if l.Kind != ValInt || r.Kind != ValInt {
		return nullValue(), newError(ErrType, "type mismatch")
	}
	a, b := l.Int, r.Int
	switch op {
	case OpAdd:
		return intValue(a + b), nil
	case OpSub:
		return intValue(a - b), nil
	case OpMul:
		return intValue(a * b), nil
	}
	if b == 0 {
		return nullValue(), newError(ErrRuntime, "division by zero")
	}
	if b == -1 {
		if op == OpDiv {
			return intValue(-a), nil
		}
		return intValue(0), nil
	}
	if op == OpDiv {
		return intValue(a / b), nil
	}
	return intValue(a % b), nil
}
