package main

import "strconv"

type ValKind int

const (
	ValNull ValKind = iota
	ValInt
	ValText
)

// Value is a SQL scalar. Booleans are represented as the integers 1 and 0, and an unknown
// truth value is NULL.
type Value struct {
	Kind ValKind
	Int  int64
	Text string
}

func nullValue() Value         { return Value{Kind: ValNull} }
func intValue(n int64) Value   { return Value{Kind: ValInt, Int: n} }
func textValue(s string) Value { return Value{Kind: ValText, Text: s} }
func (v Value) IsNull() bool   { return v.Kind == ValNull }

func boolValue(b bool) Value {
	if b {
		return intValue(1)
	}
	return intValue(0)
}

// String renders a value the way result sets print it.
func (v Value) String() string {
	switch v.Kind {
	case ValInt:
		return strconv.FormatInt(v.Int, 10)
	case ValText:
		return v.Text
	}
	return "NULL"
}

// compareValues compares two non-NULL values of the same kind.
func compareValues(a, b Value) (int, error) {
	if a.Kind != b.Kind {
		return 0, newError(ErrType, "type mismatch")
	}
	if a.Kind == ValInt {
		switch {
		case a.Int < b.Int:
			return -1, nil
		case a.Int > b.Int:
			return 1, nil
		}
		return 0, nil
	}
	switch {
	case a.Text < b.Text:
		return -1, nil
	case a.Text > b.Text:
		return 1, nil
	}
	return 0, nil
}

// compareNullsFirst is the total order used for sorting: NULL is smaller than every other
// value, and two NULLs are equal.
func compareNullsFirst(a, b Value) int {
	if a.IsNull() || b.IsNull() {
		switch {
		case a.IsNull() && b.IsNull():
			return 0
		case a.IsNull():
			return -1
		}
		return 1
	}
	c, err := compareValues(a, b)
	if err != nil {
		// Mixed kinds never share a sort key position, but keep the order total.
		if a.Kind < b.Kind {
			return -1
		}
		return 1
	}
	return c
}

// sameValue reports whether two values are identical for grouping. NULL equals NULL here.
func sameValue(a, b Value) bool {
	return a.Kind == b.Kind && a.Int == b.Int && a.Text == b.Text
}

// truthOf converts a value to a three-valued truth: known reports whether it is not NULL.
func truthOf(v Value) (truth bool, known bool, err error) {
	switch v.Kind {
	case ValNull:
		return false, false, nil
	case ValInt:
		return v.Int != 0, true, nil
	}
	return false, false, newError(ErrType, "type mismatch")
}
