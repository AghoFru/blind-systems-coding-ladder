package main

const (
	numCols  = 26
	numRows  = 99
	numCells = numCols * numRows
)

// Ref is a cell reference. An invalid reference (such as A100) still
// parses in a formula and evaluates to #REF!.
type Ref struct {
	Valid bool
	Idx   int
}

// isRefWord reports whether s is one uppercase letter then one or more digits.
func isRefWord(s string) bool {
	if len(s) < 2 || s[0] < 'A' || s[0] > 'Z' {
		return false
	}
	return allDigits(s[1:])
}

// parseRef accepts only a valid reference: no leading zero, row 1 to 99.
func parseRef(s string) (Ref, bool) {
	if !isRefWord(s) || len(s) > 3 || s[1] == '0' {
		return Ref{}, false
	}
	row := 0
	for i := 1; i < len(s); i++ {
		row = row*10 + int(s[i]-'0')
	}
	return Ref{Valid: true, Idx: (row-1)*numCols + int(s[0]-'A')}, true
}

func makeRef(s string) Ref {
	r, _ := parseRef(s)
	return r
}

type cellKind int

const (
	cEmpty cellKind = iota
	cInt
	cText
	cFormula
)

type Cell struct {
	kind cellKind
	num  int64
	text []byte
	f    *Node
}

type Sheet struct {
	cells [numCells]Cell
	dirty bool
	vals  *evaluator
}

func (s *Sheet) set(ref Ref, c Cell) {
	s.cells[ref.Idx] = c
	s.dirty = true
}

func (s *Sheet) clear(ref Ref) { s.set(ref, Cell{}) }

// rect returns the corner bounds of a range, whatever the corner order.
func rect(a, b Ref) (c1, c2, r1, r2 int) {
	c1, c2 = a.Idx%numCols, b.Idx%numCols
	r1, r2 = a.Idx/numCols, b.Idx/numCols
	if c1 > c2 {
		c1, c2 = c2, c1
	}
	if r1 > r2 {
		r1, r2 = r2, r1
	}
	return
}

// rangeCells lists the cell indexes of a range in row-major order.
func rangeCells(a, b Ref) []int {
	c1, c2, r1, r2 := rect(a, b)
	out := make([]int, 0, (c2-c1+1)*(r2-r1+1))
	for r := r1; r <= r2; r++ {
		for c := c1; c <= c2; c++ {
			out = append(out, r*numCols+c)
		}
	}
	return out
}

// values returns an evaluator that is current for the sheet content.
func (s *Sheet) values() *evaluator {
	if s.vals == nil || s.dirty {
		s.vals = newEvaluator(s)
		s.dirty = false
	}
	return s.vals
}
