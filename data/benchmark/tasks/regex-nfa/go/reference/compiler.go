package main

import "errors"

type OpCode int

const (
	iSet OpCode = iota
	iSplit
	iJmp
	iBol
	iEol
	iMatch
)

const maxInsts = 2000000

var errTooLarge = errors.New("pattern too large")

type Inst struct {
	op   OpCode
	x, y int
	set  *ByteSet
}

type Prog struct {
	insts []Inst
}

func (p *Prog) emit(op OpCode, set *ByteSet) (int, error) {
	if len(p.insts) >= maxInsts {
		return 0, errTooLarge
	}
	p.insts = append(p.insts, Inst{op: op, set: set})
	return len(p.insts) - 1, nil
}

func (p *Prog) here() int { return len(p.insts) }

func (p *Prog) genStar(body *Node) error {
	split, err := p.emit(iSplit, nil)
	if err != nil {
		return err
	}
	p.insts[split].x = p.here()
	if err = p.gen(body); err != nil {
		return err
	}
	j, err := p.emit(iJmp, nil)
	if err != nil {
		return err
	}
	p.insts[j].x = split
	p.insts[split].y = p.here()
	return nil
}

func (p *Prog) genPlus(body *Node) error {
	top := p.here()
	if err := p.gen(body); err != nil {
		return err
	}
	split, err := p.emit(iSplit, nil)
	if err != nil {
		return err
	}
	p.insts[split].x = top
	p.insts[split].y = p.here()
	return nil
}

// genOptionalChain emits body{0,k}: k nested optional copies sharing one exit.
func (p *Prog) genOptionalChain(body *Node, k int) error {
	var splits []int
	var rc error
	for i := 0; i < k && rc == nil; i++ {
		s, err := p.emit(iSplit, nil)
		if err != nil {
			rc = err
			break
		}
		splits = append(splits, s)
		p.insts[s].x = p.here()
		rc = p.gen(body)
	}
	for _, s := range splits {
		p.insts[s].y = p.here()
	}
	return rc
}

func (p *Prog) genRepeat(n *Node) error {
	if n.max < 0 {
		if n.min == 0 {
			return p.genStar(n.a)
		}
		for i := 0; i < n.min-1; i++ {
			if err := p.gen(n.a); err != nil {
				return err
			}
		}
		return p.genPlus(n.a)
	}
	for i := 0; i < n.min; i++ {
		if err := p.gen(n.a); err != nil {
			return err
		}
	}
	return p.genOptionalChain(n.a, n.max-n.min)
}

func (p *Prog) genAlt(n *Node) error {
	split, err := p.emit(iSplit, nil)
	if err != nil {
		return err
	}
	p.insts[split].x = p.here()
	if err = p.gen(n.a); err != nil {
		return err
	}
	j, err := p.emit(iJmp, nil)
	if err != nil {
		return err
	}
	p.insts[split].y = p.here()
	if err = p.gen(n.b); err != nil {
		return err
	}
	p.insts[j].x = p.here()
	return nil
}

func (p *Prog) gen(n *Node) error {
	var err error
	switch n.kind {
	case nEmpty:
		return nil
	case nSet:
		_, err = p.emit(iSet, &n.set)
	case nBol:
		_, err = p.emit(iBol, nil)
	case nEol:
		_, err = p.emit(iEol, nil)
	case nCat:
		if err = p.gen(n.a); err == nil {
			err = p.gen(n.b)
		}
	case nAlt:
		err = p.genAlt(n)
	case nRepeat:
		err = p.genRepeat(n)
	}
	return err
}

// CompileRegex builds a Thompson NFA program.
func CompileRegex(root *Node) (*Prog, error) {
	p := &Prog{}
	if err := p.gen(root); err != nil {
		return nil, err
	}
	if _, err := p.emit(iMatch, nil); err != nil {
		return nil, err
	}
	return p, nil
}
