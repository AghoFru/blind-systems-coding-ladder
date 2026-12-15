package main

import (
	"bytes"
	"math"
)

type valKind int

const (
	vEmpty valKind = iota
	vInt
	vText
	vErr
)

type Value struct {
	kind valKind
	num  int64
	text []byte
}

var (
	errDiv   = Value{kind: vErr, text: []byte("#DIV/0!")}
	errRef   = Value{kind: vErr, text: []byte("#REF!")}
	errCycle = Value{kind: vErr, text: []byte("#CYCLE!")}
	errValue = Value{kind: vErr, text: []byte("#VALUE!")}
	errOvf   = Value{kind: vErr, text: []byte("#OVF!")}
)

func intVal(n int64) Value { return Value{kind: vInt, num: n} }

type evaluator struct {
	sheet *Sheet
	cyc   [numCells]bool
	memo  [numCells]Value
	done  [numCells]bool
}

func newEvaluator(s *Sheet) *evaluator {
	e := &evaluator{sheet: s}
	e.findCycles()
	return e
}

func collectDeps(n *Node, out *[]int) {
	if n == nil {
		return
	}
	switch n.kind {
	case nRef:
		if n.ref.Valid {
			*out = append(*out, n.ref.Idx)
		}
	case nRange:
		if n.ref.Valid && n.ref2.Valid {
			*out = append(*out, rangeCells(n.ref, n.ref2)...)
		}
	}
	collectDeps(n.l, out)
	collectDeps(n.r, out)
	for _, a := range n.args {
		collectDeps(a, out)
	}
}

// findCycles marks cells in a strongly connected component of more than one
// cell, or with an edge to themselves. Tarjan runs in linear time even when
// many formulas name large ranges.
func (e *evaluator) findCycles() {
	var deps [numCells][]int
	for i := range e.sheet.cells {
		if c := &e.sheet.cells[i]; c.kind == cFormula {
			collectDeps(c.f, &deps[i])
		}
	}
	var index, low [numCells]int
	var onStack [numCells]bool
	var stack []int
	counter := 0
	var visit func(v int)
	visit = func(v int) {
		counter++
		index[v], low[v] = counter, counter
		stack = append(stack, v)
		onStack[v] = true
		for _, w := range deps[v] {
			if e.sheet.cells[w].kind != cFormula {
				continue
			}
			if w == v {
				e.cyc[v] = true
			}
			if index[w] == 0 {
				visit(w)
				low[v] = min(low[v], low[w])
			} else if onStack[w] {
				low[v] = min(low[v], index[w])
			}
		}
		if low[v] != index[v] {
			return
		}
		start := len(stack) - 1
		for stack[start] != v {
			start--
		}
		if len(stack)-start > 1 {
			for _, w := range stack[start:] {
				e.cyc[w] = true
			}
		}
		for _, w := range stack[start:] {
			onStack[w] = false
		}
		stack = stack[:start]
	}
	for i := range e.sheet.cells {
		if e.sheet.cells[i].kind == cFormula && index[i] == 0 {
			visit(i)
		}
	}
}

// cell returns the value of a cell, which is vEmpty for an empty cell.
func (e *evaluator) cell(idx int) Value {
	c := &e.sheet.cells[idx]
	switch c.kind {
	case cEmpty:
		return Value{}
	case cInt:
		return intVal(c.num)
	case cText:
		return Value{kind: vText, text: c.text}
	}
	if e.cyc[idx] {
		return errCycle
	}
	if !e.done[idx] {
		e.memo[idx] = e.eval(c.f)
		e.done[idx] = true
	}
	return e.memo[idx]
}

func (e *evaluator) scalar(r Ref) Value {
	if !r.Valid {
		return errRef
	}
	v := e.cell(r.Idx)
	if v.kind == vEmpty {
		return intVal(0)
	}
	return v
}

func (e *evaluator) eval(n *Node) Value {
	switch n.kind {
	case nNum:
		return intVal(n.num)
	case nRef:
		return e.scalar(n.ref)
	case nNeg:
		v := e.eval(n.l)
		if v.kind == vErr {
			return v
		}
		if v.kind == vText {
			return errValue
		}
		if v.num == math.MinInt64 {
			return errOvf
		}
		return intVal(-v.num)
	case nBin, nCmp:
		l := e.eval(n.l)
		r := e.eval(n.r)
		if l.kind == vErr {
			return l
		}
		if r.kind == vErr {
			return r
		}
		if n.kind == nCmp {
			return compare(n.op, l, r)
		}
		return arith(n.op[0], l, r)
	}
	if n.op == "IF" {
		c := e.eval(n.args[0])
		if c.kind == vErr {
			return c
		}
		if c.kind == vText {
			return errValue
		}
		if c.num != 0 {
			return e.eval(n.args[1])
		}
		return e.eval(n.args[2])
	}
	return e.aggregate(n)
}

func compare(op string, l, r Value) Value {
	if (l.kind == vText) != (r.kind == vText) {
		return errValue
	}
	c := bytes.Compare(l.text, r.text)
	if l.kind != vText {
		c = cmpInt(l.num, r.num)
	}
	res := map[string]bool{"=": c == 0, "<>": c != 0, "<": c < 0, "<=": c <= 0, ">": c > 0, ">=": c >= 0}
	if res[op] {
		return intVal(1)
	}
	return intVal(0)
}

func arith(op byte, l, r Value) Value {
	if l.kind == vText || r.kind == vText {
		return errValue
	}
	a, b := l.num, r.num
	var res int64
	ok := true
	switch op {
	case '+':
		res = a + b
		ok = !(a > 0 && b > 0 && res < 0 || a < 0 && b < 0 && res >= 0)
	case '-':
		res = a - b
		ok = !(b > 0 && a < math.MinInt64+b || b < 0 && a > math.MaxInt64+b)
	case '*':
		res = a * b
		ok = mulFits(a, b, res)
	case '/':
		if b == 0 {
			return errDiv
		}
		if a == math.MinInt64 && b == -1 {
			return errOvf
		}
		res = a / b
	}
	if !ok {
		return errOvf
	}
	return intVal(res)
}

func mulFits(a, b, p int64) bool {
	if a == 0 || b == 0 {
		return true
	}
	if a == -1 && b == math.MinInt64 || b == -1 && a == math.MinInt64 {
		return false
	}
	return p/b == a
}

// aggregate runs SUM, MIN, MAX and COUNT. Items are visited in order and the
// first error or text item decides the result.
func (e *evaluator) aggregate(n *Node) Value {
	var items []Value
	for _, a := range n.args {
		if a.kind != nRange {
			items = append(items, e.eval(a))
			continue
		}
		if !a.ref.Valid || !a.ref2.Valid {
			items = append(items, errRef)
			continue
		}
		for _, idx := range rangeCells(a.ref, a.ref2) {
			if v := e.cell(idx); v.kind != vEmpty {
				items = append(items, v)
			}
		}
	}
	var total, best int64
	seen := false
	for _, v := range items {
		if v.kind == vErr {
			return v
		}
		if v.kind == vText && n.op != "COUNT" {
			return errValue
		}
		switch n.op {
		case "COUNT":
			if v.kind == vInt {
				total++
			}
			continue
		case "SUM":
			t := arith('+', intVal(total), v)
			if t.kind == vErr {
				return t
			}
			total = t.num
		case "MIN":
			if !seen || v.num < best {
				best = v.num
			}
		case "MAX":
			if !seen || v.num > best {
				best = v.num
			}
		}
		seen = true
	}
	if n.op == "SUM" || n.op == "COUNT" {
		return intVal(total)
	}
	return intVal(best)
}

func cmpInt(a, b int64) int {
	if a < b {
		return -1
	}
	if a > b {
		return 1
	}
	return 0
}
