package main

import "strings"

const (
	maxRepeat = 100
	saturate  = 1000
)

// ByteSet is a set of byte values.
type ByteSet [32]byte

func (s *ByteSet) add(c int)      { s[c>>3] |= 1 << uint(c&7) }
func (s *ByteSet) has(c int) bool { return (s[c>>3]>>uint(c&7))&1 == 1 }

func (s *ByteSet) addRange(lo, hi int) {
	for c := lo; c <= hi; c++ {
		s.add(c)
	}
}

func (s *ByteSet) invert() {
	for i := range s {
		s[i] = ^s[i]
	}
}

// ReError is a pattern error with a byte position.
type ReError struct {
	reason string
	pos    int
}

type TokKind int

const (
	tSet TokKind = iota
	tStar
	tPlus
	tQuest
	tRepeat
	tPipe
	tLParen
	tRParen
	tBol
	tEol
	tEnd
)

type Token struct {
	kind TokKind
	pos  int
	set  ByteSet
	min  int
	max  int // -1 means unbounded
}

type Lexer struct {
	src string
	pos int
}

func isClassEscape(c byte) bool { return c == 'd' || c == 'w' || c == 's' }

func addClassEscape(s *ByteSet, e byte) {
	switch e {
	case 'd':
		s.addRange('0', '9')
	case 'w':
		s.addRange('0', '9')
		s.addRange('a', 'z')
		s.addRange('A', 'Z')
		s.add('_')
	default:
		for _, c := range []byte(" \t\n\r\f\v") {
			s.add(int(c))
		}
	}
}

// escapeByte returns the byte named by a single-byte escape, or -1.
func escapeByte(e byte) int {
	if e == 't' {
		return '\t'
	}
	if e == 'n' {
		return '\n'
	}
	if e != 0 && strings.IndexByte("\\.*+?()[]{}|^$-", e) >= 0 {
		return int(e)
	}
	return -1
}

func fail(reason string, pos int) *ReError { return &ReError{reason, pos} }

func (lx *Lexer) lexEscape(t *Token) *ReError {
	at := lx.pos
	if at+1 >= len(lx.src) {
		return fail("trailing backslash", at)
	}
	e := lx.src[at+1]
	t.kind = tSet
	if isClassEscape(e) {
		addClassEscape(&t.set, e)
	} else {
		b := escapeByte(e)
		if b < 0 {
			return fail("bad escape", at)
		}
		t.set.add(b)
	}
	lx.pos = at + 2
	return nil
}

func (lx *Lexer) readNumber(i *int) int {
	if *i >= len(lx.src) || lx.src[*i] < '0' || lx.src[*i] > '9' {
		return -1
	}
	v := 0
	for *i < len(lx.src) && lx.src[*i] >= '0' && lx.src[*i] <= '9' {
		v = v*10 + int(lx.src[*i]-'0')
		if v > saturate {
			v = saturate
		}
		*i++
	}
	return v
}

func (lx *Lexer) lexRepeat(t *Token) *ReError {
	at := lx.pos
	i := at + 1
	lo := lx.readNumber(&i)
	if lo < 0 {
		return fail("bad repeat", at)
	}
	hi := lo
	if i < len(lx.src) && lx.src[i] == ',' {
		i++
		hi = lx.readNumber(&i)
	}
	if i >= len(lx.src) || lx.src[i] != '}' {
		return fail("bad repeat", at)
	}
	i++
	if lo > maxRepeat || hi > maxRepeat {
		return fail("repeat too large", at)
	}
	if hi >= 0 && lo > hi {
		return fail("bad repeat", at)
	}
	t.kind = tRepeat
	t.min = lo
	t.max = hi
	lx.pos = i
	return nil
}

func (lx *Lexer) classEndpoint(i *int, op int) (int, *ReError) {
	if lx.src[*i] != '\\' {
		b := int(lx.src[*i])
		*i++
		return b, nil
	}
	if *i+1 >= len(lx.src) {
		return 0, fail("trailing backslash", *i)
	}
	e := lx.src[*i+1]
	if isClassEscape(e) {
		return 0, fail("bad range", op)
	}
	b := escapeByte(e)
	if b < 0 {
		return 0, fail("bad escape", *i)
	}
	*i += 2
	return b, nil
}

func (lx *Lexer) lexClass(t *Token) *ReError {
	start := lx.pos
	i := start + 1
	negate := false
	if i < len(lx.src) && lx.src[i] == '^' {
		negate = true
		i++
	}
	if i < len(lx.src) && lx.src[i] == ']' {
		return fail("empty class", start)
	}
	first := true
	prev := -1 // previous item when it is a single byte
	for {
		if i >= len(lx.src) {
			return fail("unterminated class", start)
		}
		c := lx.src[i]
		if c == ']' {
			i++
			break
		}
		last := i+1 < len(lx.src) && lx.src[i+1] == ']'
		if c == '-' && !first && !last {
			op := i
			if prev < 0 {
				return fail("bad range", op)
			}
			i++
			if i >= len(lx.src) {
				return fail("unterminated class", start)
			}
			hi, err := lx.classEndpoint(&i, op)
			if err != nil {
				return err
			}
			if prev > hi {
				return fail("bad range", op)
			}
			t.set.addRange(prev, hi)
			prev = -1
			continue
		}
		first = false
		if c != '\\' {
			t.set.add(int(c))
			prev = int(c)
			i++
			continue
		}
		if i+1 >= len(lx.src) {
			return fail("trailing backslash", i)
		}
		e := lx.src[i+1]
		if isClassEscape(e) {
			addClassEscape(&t.set, e)
			prev = -1
		} else {
			b := escapeByte(e)
			if b < 0 {
				return fail("bad escape", i)
			}
			t.set.add(b)
			prev = b
		}
		i += 2
	}
	if negate {
		t.set.invert()
	}
	t.kind = tSet
	lx.pos = i
	return nil
}

func (lx *Lexer) simple(t *Token, kind TokKind) *ReError {
	t.kind = kind
	lx.pos++
	return nil
}

// Next reads one token.
func (lx *Lexer) Next() (Token, *ReError) {
	t := Token{pos: lx.pos}
	if lx.pos >= len(lx.src) {
		t.kind = tEnd
		return t, nil
	}
	c := lx.src[lx.pos]
	var err *ReError
	switch c {
	case '*':
		err = lx.simple(&t, tStar)
	case '+':
		err = lx.simple(&t, tPlus)
	case '?':
		err = lx.simple(&t, tQuest)
	case '|':
		err = lx.simple(&t, tPipe)
	case '(':
		err = lx.simple(&t, tLParen)
	case ')':
		err = lx.simple(&t, tRParen)
	case '^':
		err = lx.simple(&t, tBol)
	case '$':
		err = lx.simple(&t, tEol)
	case '{':
		err = lx.lexRepeat(&t)
	case '[':
		err = lx.lexClass(&t)
	case '\\':
		err = lx.lexEscape(&t)
	case '.':
		t.set.addRange(0, 255)
		t.set['\n'>>3] &^= 1 << ('\n' & 7)
		err = lx.simple(&t, tSet)
	default:
		t.set.add(int(c))
		err = lx.simple(&t, tSet)
	}
	return t, err
}
