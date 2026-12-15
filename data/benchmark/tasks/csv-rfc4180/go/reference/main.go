package main

import (
	"fmt"
	"io"
	"os"
	"strconv"
	"strings"
)

type parser struct {
	d         []byte
	i         int
	line, col int
}

type failure string

func (p *parser) fail(msg string) {
	panic(failure(fmt.Sprintf("error: line %d col %d: %s", p.line, p.col, msg)))
}

func (p *parser) at(off int) int {
	if p.i+off < len(p.d) {
		return int(p.d[p.i+off])
	}
	return -1
}

func escaped(v []byte) string {
	var sb strings.Builder
	for _, c := range v {
		switch c {
		case '\\':
			sb.WriteString("\\\\")
		case '\n':
			sb.WriteString("\\n")
		case '\r':
			sb.WriteString("\\r")
		case '\t':
			sb.WriteString("\\t")
		default:
			sb.WriteByte(c)
		}
	}
	return sb.String()
}

func (p *parser) quoted() []byte {
	var v []byte
	p.i++
	p.col++
	for {
		c := p.at(0)
		if c < 0 {
			p.fail("unterminated quoted field")
		}
		if c == '"' {
			if p.at(1) == '"' {
				v = append(v, '"')
				p.i += 2
				p.col += 2
				continue
			}
			p.i++
			p.col++
			break
		}
		v = append(v, byte(c))
		p.i++
		if c == '\n' {
			p.line++
			p.col = 1
		} else {
			p.col++
		}
	}
	c := p.at(0)
	if c >= 0 && c != ',' && c != '\n' && !(c == '\r' && p.at(1) == '\n') {
		p.fail("characters after closing quote")
	}
	return v
}

func (p *parser) unquoted() []byte {
	var v []byte
	for c := p.at(0); c >= 0 && c != ',' && c != '\n' && c != '\r'; c = p.at(0) {
		if c == '"' {
			p.fail("quote in unquoted field")
		}
		v = append(v, byte(c))
		p.i++
		p.col++
	}
	if p.at(0) == '\r' && p.at(1) != '\n' {
		p.fail("bare carriage return")
	}
	return v
}

func (p *parser) record(body *strings.Builder) int {
	nf := 0
	for {
		var v []byte
		if p.at(0) == '"' {
			v = p.quoted()
		} else {
			v = p.unquoted()
		}
		nf++
		body.WriteString("  [" + strconv.Itoa(nf) + "] " + strconv.Itoa(len(v)) + ":" + escaped(v) + "\n")
		c := p.at(0)
		if c == ',' {
			p.i++
			p.col++
			continue
		}
		if c >= 0 {
			if c == '\r' {
				p.i += 2
			} else {
				p.i++
			}
			p.line++
			p.col = 1
		}
		return nf
	}
}

func (p *parser) run() string {
	var out strings.Builder
	rec, total, first := 0, 0, -1
	for p.i < len(p.d) {
		rec++
		var body strings.Builder
		nf := p.record(&body)
		if first < 0 {
			first = nf
		}
		if nf != first {
			panic(failure(fmt.Sprintf("error: record %d has %d fields, expected %d", rec, nf, first)))
		}
		total += nf
		fmt.Fprintf(&out, "record %d (%d fields)\n", rec, nf)
		out.WriteString(body.String())
	}
	fmt.Fprintf(&out, "summary: %d records, %d fields", rec, total)
	return out.String()
}

func parse(d []byte) (result string) {
	defer func() {
		if r := recover(); r != nil {
			f, ok := r.(failure)
			if !ok {
				panic(r)
			}
			result = string(f)
		}
	}()
	p := &parser{d: d, line: 1, col: 1}
	return p.run()
}

func main() {
	input, _ := io.ReadAll(os.Stdin)
	os.Stdout.WriteString(parse(input) + "\n")
}
