package main

const maxChainDepth = 50

// resolveDepth counts the delta links between object idx and its raw root.
func (p *Pack) resolveDepth(idx int) int {
	depth := 0
	for p.Objs[idx].Kind == ObjDelta {
		depth++
		idx = p.Objs[idx].Base
	}
	return depth
}

// resolveObject resolves object idx to its content. The result replaces the content of out.
func (p *Pack) resolveObject(idx int, out *Buf) Status {
	var chain []int
	cur := idx
	for p.Objs[cur].Kind == ObjDelta {
		if len(chain) >= maxChainDepth {
			return StTooDeep
		}
		chain = append(chain, cur)
		cur = p.Objs[cur].Base
	}
	var acc, next Buf
	acc.Assign(p.Objs[cur].Payload.Data)
	for k := len(chain) - 1; k >= 0; k-- {
		delta := &p.Objs[chain[k]].Payload
		if st := deltaApply(acc.Data, delta.Data, &next); st != StOK {
			return st
		}
		acc, next = next, acc
	}
	out.Assign(acc.Data)
	return StOK
}

// resolveVerify resolves every object in insertion order. On failure it returns the
// index of the failing object.
func (p *Pack) resolveVerify() (Status, int) {
	var scratch Buf
	for i := range p.Objs {
		st := p.resolveObject(i, &scratch)
		if st == StOK && scratch.Len() != int(p.Objs[i].Size) {
			st = StDstSize
		}
		if st != StOK {
			return st, i
		}
	}
	return StOK, -1
}
