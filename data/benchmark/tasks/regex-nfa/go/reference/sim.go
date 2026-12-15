package main

type Thread struct {
	pc    int
	start int
}

// Sim runs a program over text. Thread lists are ordered by start, so the first thread
// to reach a state carries the smallest start.
type Sim struct {
	prog  *Prog
	cur   []Thread
	next  []Thread
	seen  []uint32
	stamp uint32
	stack []int
}

func NewSim(p *Prog) *Sim {
	n := len(p.insts)
	return &Sim{prog: p, seen: make([]uint32, n), stack: make([]int, 0, 2*n+2)}
}

func (s *Sim) newStamp() {
	if s.stamp == ^uint32(0) {
		for i := range s.seen {
			s.seen[i] = 0
		}
		s.stamp = 0
	}
	s.stamp++
}

// addThread follows empty transitions from pc at text position pos.
func (s *Sim) addThread(list []Thread, pc, start, pos, length int) []Thread {
	stack := append(s.stack[:0], pc)
	for len(stack) > 0 {
		cur := stack[len(stack)-1]
		stack = stack[:len(stack)-1]
		if s.seen[cur] == s.stamp {
			continue
		}
		s.seen[cur] = s.stamp
		in := &s.prog.insts[cur]
		switch in.op {
		case iJmp:
			stack = append(stack, in.x)
		case iSplit:
			stack = append(stack, in.y, in.x)
		case iBol:
			if pos == 0 {
				stack = append(stack, cur+1)
			}
		case iEol:
			if pos == length {
				stack = append(stack, cur+1)
			}
		case iSet, iMatch:
			list = append(list, Thread{cur, start})
		}
	}
	s.stack = stack
	return list
}

func (s *Sim) swap() {
	s.cur, s.next = s.next, s.cur[:0]
}

// FullMatch reports whether the whole text matches.
func (s *Sim) FullMatch(text string) bool {
	n := len(text)
	s.cur, s.next = s.cur[:0], s.next[:0]
	s.newStamp()
	s.cur = s.addThread(s.cur, 0, 0, 0, n)
	for i := 0; i < n; i++ {
		c := int(text[i])
		s.newStamp()
		for _, th := range s.cur {
			in := &s.prog.insts[th.pc]
			if in.op == iSet && in.set.has(c) {
				s.next = s.addThread(s.next, th.pc+1, 0, i+1, n)
			}
		}
		s.swap()
		if len(s.cur) == 0 {
			return false
		}
	}
	for _, th := range s.cur {
		if s.prog.insts[th.pc].op == iMatch {
			return true
		}
	}
	return false
}

// Search finds the leftmost-longest match starting at or after from.
func (s *Sim) Search(text string, from int) (int, int, bool) {
	n := len(text)
	found := false
	bestStart, bestEnd := 0, 0
	s.cur, s.next = s.cur[:0], s.next[:0]
	s.newStamp()
	for i := from; i <= n; i++ {
		// A new start only matters while no match exists: later starts cannot be leftmost.
		if !found {
			s.cur = s.addThread(s.cur, 0, i, i, n)
		}
		s.newStamp()
		for _, th := range s.cur {
			if found && th.start > bestStart {
				break // list is ordered by start
			}
			in := &s.prog.insts[th.pc]
			if in.op == iMatch {
				if !found || th.start < bestStart {
					found = true
					bestStart, bestEnd = th.start, i
				} else if th.start == bestStart {
					bestEnd = i
				}
			} else if i < n && in.set.has(int(text[i])) {
				s.next = s.addThread(s.next, th.pc+1, th.start, i+1, n)
			}
		}
		s.swap()
		if found && len(s.cur) == 0 {
			break
		}
	}
	return bestStart, bestEnd, found
}

// Count returns the number of non-overlapping leftmost-longest matches.
func (s *Sim) Count(text string) int {
	count := 0
	pos := 0
	for pos <= len(text) {
		st, e, ok := s.Search(text, pos)
		if !ok {
			break
		}
		count++
		if e > st {
			pos = e
		} else {
			pos = st + 1
		}
	}
	return count
}
