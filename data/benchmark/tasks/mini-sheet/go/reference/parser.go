package main

import (
	"errors"
	"strconv"
)

type nodeKind int

const (
	nNum nodeKind = iota
	nRef
	nRange
	nNeg
	nBin
	nCmp
	nFn
)

// Node is one AST node. For nRange, ref and ref2 are the two corners.
type Node struct {
	kind nodeKind
	op   string
	num  int64
	ref  Ref
	ref2 Ref
	l, r *Node
	args []*Node
}

var errParse = errors.New("parse")

type parser struct {
	toks []token
	pos  int
}

func parseFormula(src []byte) (*Node, error) {
	toks, ok := lex(src)
	if !ok || len(toks) == 0 {
		return nil, errParse
	}
	p := &parser{toks: toks}
	n, err := p.cmp()
	if err != nil {
		return nil, err
	}
	if p.pos != len(toks) {
		return nil, errParse
	}
	return n, nil
}

func (p *parser) peek(k int) token {
	if p.pos+k < len(p.toks) {
		return p.toks[p.pos+k]
	}
	return token{kind: tkEOF}
}

func (p *parser) isOp(k int, text string) bool {
	t := p.peek(k)
	return t.kind == tkOp && t.text == text
}

func (p *parser) cmp() (*Node, error) {
	l, err := p.sum()
	if err != nil {
		return nil, err
	}
	t := p.peek(0)
	if t.kind == tkOp {
		switch t.text {
		case "=", "<>", "<", "<=", ">", ">=":
			p.pos++
			r, err := p.sum()
			if err != nil {
				return nil, err
			}
			return &Node{kind: nCmp, op: t.text, l: l, r: r}, nil
		}
	}
	return l, nil
}

func (p *parser) sum() (*Node, error) {
	return p.binary(p.prod, "+", "-")
}

func (p *parser) prod() (*Node, error) {
	return p.binary(p.unary, "*", "/")
}

func (p *parser) binary(next func() (*Node, error), o1, o2 string) (*Node, error) {
	l, err := next()
	if err != nil {
		return nil, err
	}
	for p.isOp(0, o1) || p.isOp(0, o2) {
		op := p.toks[p.pos].text
		p.pos++
		r, err := next()
		if err != nil {
			return nil, err
		}
		l = &Node{kind: nBin, op: op, l: l, r: r}
	}
	return l, nil
}

func (p *parser) unary() (*Node, error) {
	if p.isOp(0, "-") {
		p.pos++
		x, err := p.unary()
		if err != nil {
			return nil, err
		}
		return &Node{kind: nNeg, l: x}, nil
	}
	return p.primary()
}

func (p *parser) primary() (*Node, error) {
	t := p.peek(0)
	if t.kind == tkEOF {
		return nil, errParse
	}
	if t.kind == tkOp {
		if t.text != "(" {
			return nil, errParse
		}
		p.pos++
		e, err := p.cmp()
		if err != nil || !p.isOp(0, ")") {
			return nil, errParse
		}
		p.pos++
		return e, nil
	}
	p.pos++
	switch {
	case isDigit(t.text[0]) && allDigits(t.text):
		n, err := strconv.ParseInt(t.text, 10, 64)
		if err != nil {
			return nil, errParse
		}
		return &Node{kind: nNum, num: n}, nil
	case isFuncName(t.text):
		return p.call(t.text)
	case isRefWord(t.text):
		return &Node{kind: nRef, ref: makeRef(t.text)}, nil
	}
	return nil, errParse
}

func allDigits(s string) bool {
	for i := 0; i < len(s); i++ {
		if !isDigit(s[i]) {
			return false
		}
	}
	return true
}

func isFuncName(s string) bool {
	switch s {
	case "SUM", "MIN", "MAX", "COUNT", "IF":
		return true
	}
	return false
}

func (p *parser) call(name string) (*Node, error) {
	if !p.isOp(0, "(") {
		return nil, errParse
	}
	p.pos++
	n := &Node{kind: nFn, op: name}
	for {
		a, err := p.arg(name != "IF")
		if err != nil {
			return nil, err
		}
		n.args = append(n.args, a)
		if p.isOp(0, ",") {
			p.pos++
			continue
		}
		if p.isOp(0, ")") {
			p.pos++
			break
		}
		return nil, errParse
	}
	if name == "IF" && len(n.args) != 3 {
		return nil, errParse
	}
	return n, nil
}

func (p *parser) endsArg(k int) bool { return p.isOp(k, ",") || p.isOp(k, ")") }

// arg parses one function argument. A lone reference, or REF:REF, is a range
// when the function accepts ranges.
func (p *parser) arg(allowRange bool) (*Node, error) {
	t := p.peek(0)
	if allowRange && t.kind == tkWord && isRefWord(t.text) {
		if p.isOp(1, ":") {
			t2 := p.peek(2)
			if t2.kind == tkWord && isRefWord(t2.text) && p.endsArg(3) {
				p.pos += 3
				return &Node{kind: nRange, ref: makeRef(t.text), ref2: makeRef(t2.text)}, nil
			}
			return nil, errParse
		}
		if p.endsArg(1) {
			p.pos++
			r := makeRef(t.text)
			return &Node{kind: nRange, ref: r, ref2: r}, nil
		}
	}
	return p.cmp()
}
