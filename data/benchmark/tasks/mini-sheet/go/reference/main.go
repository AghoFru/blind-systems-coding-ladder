package main

import (
	"bufio"
	"bytes"
	"io"
	"os"
	"strconv"
	"strings"
)

type span struct{ start, end int }

// words returns the spans of whitespace-delimited words in a line.
func words(line []byte) []span {
	var out []span
	for i := 0; i < len(line); {
		if isBlank(line[i]) {
			i++
			continue
		}
		j := i
		for j < len(line) && !isBlank(line[j]) {
			j++
		}
		out = append(out, span{i, j})
		i = j
	}
	return out
}

func display(v Value) []byte {
	switch v.kind {
	case vInt:
		return strconv.AppendInt(nil, v.num, 10)
	case vText, vErr:
		return v.text
	}
	return nil
}

func isIntText(s []byte) bool {
	if len(s) > 0 && s[0] == '-' {
		s = s[1:]
	}
	return len(s) > 0 && allDigits(string(s))
}

// parseContent turns the CONTENT of a set command into a cell.
func parseContent(content []byte) (Cell, bool) {
	switch {
	case len(content) == 0:
		return Cell{}, false
	case content[0] == '=':
		f, err := parseFormula(content[1:])
		return Cell{kind: cFormula, f: f}, err == nil
	case isIntText(content):
		n, err := strconv.ParseInt(string(content), 10, 64)
		return Cell{kind: cInt, num: n}, err == nil
	}
	return Cell{kind: cText, text: append([]byte(nil), content...)}, true
}

type runner struct {
	sheet Sheet
	out   *bufio.Writer
}

func (r *runner) line(s string) { r.out.WriteString(s + "\n") }

func (r *runner) runLine(line []byte) {
	ws := words(line)
	if len(ws) == 0 {
		return
	}
	cmd := string(line[ws[0].start:ws[0].end])
	switch cmd {
	case "set":
		r.set(line, ws)
	case "get", "clear", "print":
		if len(ws) != 2 {
			r.line("error: command")
			return
		}
		r.unary(cmd, string(line[ws[1].start:ws[1].end]))
	default:
		r.line("error: command")
	}
}

func (r *runner) set(line []byte, ws []span) {
	if len(ws) < 2 {
		r.line("error: command")
		return
	}
	name := string(line[ws[1].start:ws[1].end])
	ref, ok := parseRef(name)
	if !ok {
		r.line("error: ref")
		return
	}
	// Content keeps inner bytes as written and loses only edge blanks.
	rest := line[ws[1].end:]
	for len(rest) > 0 && isBlank(rest[0]) {
		rest = rest[1:]
	}
	for len(rest) > 0 && isBlank(rest[len(rest)-1]) {
		rest = rest[:len(rest)-1]
	}
	cell, ok := parseContent(rest)
	if !ok {
		r.line("error: parse " + name)
		return
	}
	r.sheet.set(ref, cell)
}

func (r *runner) unary(cmd, arg string) {
	if cmd == "print" {
		r.print(arg)
		return
	}
	ref, ok := parseRef(arg)
	switch {
	case !ok:
		r.line("error: ref")
	case cmd == "clear":
		r.sheet.clear(ref)
	default:
		r.out.Write(display(r.sheet.values().cell(ref.Idx)))
		r.out.WriteByte('\n')
	}
}

func (r *runner) print(arg string) {
	i := strings.IndexByte(arg, ':')
	if i < 0 {
		r.line("error: ref")
		return
	}
	a, okA := parseRef(arg[:i])
	b, okB := parseRef(arg[i+1:])
	if !okA || !okB {
		r.line("error: ref")
		return
	}
	ev := r.sheet.values()
	c1, c2, r1, r2 := rect(a, b)
	for row := r1; row <= r2; row++ {
		for col := c1; col <= c2; col++ {
			if col > c1 {
				r.out.WriteByte('\t')
			}
			r.out.Write(display(ev.cell(row*numCols + col)))
		}
		r.out.WriteByte('\n')
	}
}

func main() {
	input, err := io.ReadAll(bufio.NewReader(os.Stdin))
	if err != nil {
		os.Exit(1)
	}
	r := &runner{out: bufio.NewWriter(os.Stdout)}
	defer r.out.Flush()
	for len(input) > 0 {
		var line []byte
		if i := bytes.IndexByte(input, '\n'); i >= 0 {
			line, input = input[:i], input[i+1:]
		} else {
			line, input = input, nil
		}
		if n := len(line); n > 0 && line[n-1] == '\r' {
			line = line[:n-1]
		}
		r.runLine(line)
	}
}
