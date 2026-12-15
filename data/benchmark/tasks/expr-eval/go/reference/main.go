package main

import (
	"bufio"
	"fmt"
	"io"
	"math"
	"os"
	"strconv"
	"strings"
)

type evKind int

const (
	evOK evKind = iota
	evDivZero
	evOverflow
)

type parser struct {
	s      string
	pos    int
	synCol int // 0 means no syntax error
	ev     evKind
}

func (p *parser) syntaxError() {
	if p.synCol == 0 {
		p.synCol = p.pos + 1
	}
}

func (p *parser) evalError(k evKind) {
	if p.ev == evOK {
		p.ev = k
	}
}

// peek skips blanks and returns the next byte, or -1 at the end of the line.
func (p *parser) peek() int {
	for p.pos < len(p.s) && (p.s[p.pos] == ' ' || p.s[p.pos] == '\t') {
		p.pos++
	}
	if p.pos >= len(p.s) {
		return -1
	}
	return int(p.s[p.pos])
}

func (p *parser) number() int64 {
	var v int64
	tooBig := false
	for p.pos < len(p.s) && p.s[p.pos] >= '0' && p.s[p.pos] <= '9' {
		d := int64(p.s[p.pos] - '0')
		p.pos++
		if tooBig {
			continue
		}
		if v > (math.MaxInt64-d)/10 {
			tooBig = true
		} else {
			v = v*10 + d
		}
	}
	if tooBig {
		p.evalError(evOverflow)
	}
	return v
}

func (p *parser) unary() int64 {
	c := p.peek()
	switch {
	case c == '-' || c == '+':
		p.pos++
		v := p.unary()
		if c == '-' && p.synCol == 0 && p.ev == evOK {
			if v == math.MinInt64 {
				p.evalError(evOverflow)
				return 0
			}
			return -v
		}
		return v
	case c == '(':
		p.pos++
		v := p.expr()
		if p.synCol == 0 {
			if p.peek() == ')' {
				p.pos++
			} else {
				p.syntaxError()
			}
		}
		return v
	case c >= '0' && c <= '9':
		return p.number()
	}
	p.syntaxError()
	return 0
}

func (p *parser) apply(op int, a, b int64) int64 {
	if p.ev != evOK {
		return 0
	}
	switch op {
	case '+':
		r := a + b
		if (a >= 0) == (b >= 0) && (r >= 0) != (a >= 0) {
			p.evalError(evOverflow)
		}
		return r
	case '-':
		r := a - b
		if (a >= 0) != (b >= 0) && (r >= 0) != (a >= 0) {
			p.evalError(evOverflow)
		}
		return r
	case '*':
		r := a * b
		if a != 0 && (r/a != b || (a == -1 && b == math.MinInt64)) {
			p.evalError(evOverflow)
		}
		return r
	}
	if b == 0 {
		p.evalError(evDivZero)
		return 0
	}
	if b == -1 {
		if op == '%' {
			return 0
		}
		if a == math.MinInt64 {
			p.evalError(evOverflow)
			return 0
		}
		return -a
	}
	if op == '/' {
		return a / b
	}
	return a % b
}

func (p *parser) binary(ops string, next func() int64) int64 {
	v := next()
	for {
		c := p.peek()
		if p.synCol != 0 || c < 0 || !strings.ContainsRune(ops, rune(c)) {
			return v
		}
		p.pos++
		rhs := next()
		v = p.apply(c, v, rhs)
	}
}

func (p *parser) term() int64 { return p.binary("*/%", p.unary) }
func (p *parser) expr() int64 { return p.binary("+-", p.term) }

func evalLine(line string) (string, bool) {
	p := &parser{s: line}
	if p.peek() < 0 {
		return "", false
	}
	v := p.expr()
	if p.synCol == 0 && p.peek() >= 0 {
		p.syntaxError()
	}
	switch {
	case p.synCol != 0:
		return fmt.Sprintf("error: syntax at column %d", p.synCol), true
	case p.ev == evDivZero:
		return "error: division by zero", true
	case p.ev == evOverflow:
		return "error: overflow", true
	}
	return strconv.FormatInt(v, 10), true
}

func main() {
	data, err := io.ReadAll(os.Stdin)
	if err != nil {
		os.Exit(1)
	}
	w := bufio.NewWriter(os.Stdout)
	defer w.Flush()
	for _, line := range strings.Split(string(data), "\n") {
		if out, ok := evalLine(line); ok {
			fmt.Fprintln(w, out)
		}
	}
}
