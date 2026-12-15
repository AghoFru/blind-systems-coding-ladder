package main

type NodeKind int

const (
	nEmpty NodeKind = iota
	nSet
	nCat
	nAlt
	nRepeat
	nBol
	nEol
)

type Node struct {
	kind NodeKind
	set  ByteSet
	a, b *Node
	min  int
	max  int // -1 means unbounded
}

type parser struct {
	lx  Lexer
	tok Token
}

func (p *parser) advance() *ReError {
	t, err := p.lx.Next()
	p.tok = t
	return err
}

func isQuant(k TokKind) bool {
	return k == tStar || k == tPlus || k == tQuest || k == tRepeat
}

// applyQuant applies the current quantifier token to atom and consumes it.
func (p *parser) applyQuant(atom *Node) (*Node, *ReError) {
	r := &Node{kind: nRepeat, a: atom}
	switch p.tok.kind {
	case tStar:
		r.min, r.max = 0, -1
	case tPlus:
		r.min, r.max = 1, -1
	case tQuest:
		r.min, r.max = 0, 1
	default:
		r.min, r.max = p.tok.min, p.tok.max
	}
	if err := p.advance(); err != nil {
		return nil, err
	}
	if isQuant(p.tok.kind) {
		return nil, fail("nothing to repeat", p.tok.pos)
	}
	return r, nil
}

// parseAtom consumes one atom. anchor is true for ^ and $.
func (p *parser) parseAtom() (atom *Node, anchor bool, err *ReError) {
	switch p.tok.kind {
	case tSet:
		atom = &Node{kind: nSet, set: p.tok.set}
		return atom, false, p.advance()
	case tBol, tEol:
		kind := nBol
		if p.tok.kind == tEol {
			kind = nEol
		}
		return &Node{kind: kind}, true, p.advance()
	case tLParen:
		open := p.tok.pos
		if err = p.advance(); err != nil {
			return nil, false, err
		}
		atom, err = p.parseAlt()
		if err != nil {
			return nil, false, err
		}
		if p.tok.kind != tRParen {
			return nil, false, fail("unmatched (", open)
		}
		return atom, false, p.advance()
	}
	return nil, false, fail("nothing to repeat", p.tok.pos)
}

func (p *parser) parseCat() (*Node, *ReError) {
	var left *Node
	for p.tok.kind != tPipe && p.tok.kind != tRParen && p.tok.kind != tEnd {
		atom, anchor, err := p.parseAtom()
		if err != nil {
			return nil, err
		}
		if isQuant(p.tok.kind) {
			if anchor {
				return nil, fail("nothing to repeat", p.tok.pos)
			}
			if atom, err = p.applyQuant(atom); err != nil {
				return nil, err
			}
		}
		if left == nil {
			left = atom
		} else {
			left = &Node{kind: nCat, a: left, b: atom}
		}
	}
	if left == nil {
		left = &Node{kind: nEmpty}
	}
	return left, nil
}

func (p *parser) parseAlt() (*Node, *ReError) {
	left, err := p.parseCat()
	if err != nil {
		return nil, err
	}
	for p.tok.kind == tPipe {
		if err = p.advance(); err != nil {
			return nil, err
		}
		right, err := p.parseCat()
		if err != nil {
			return nil, err
		}
		left = &Node{kind: nAlt, a: left, b: right}
	}
	return left, nil
}

// ParseRegex parses src into an AST.
func ParseRegex(src string) (*Node, *ReError) {
	p := &parser{lx: Lexer{src: src}}
	if err := p.advance(); err != nil {
		return nil, err
	}
	root, err := p.parseAlt()
	if err != nil {
		return nil, err
	}
	if p.tok.kind == tRParen {
		return nil, fail("unmatched )", p.tok.pos)
	}
	return root, nil
}
