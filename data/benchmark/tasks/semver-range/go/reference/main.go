package main

import (
	"bufio"
	"cmp"
	"fmt"
	"math"
	"os"
	"strconv"
	"strings"
)

type Ver struct {
	n   [3]uint64
	pre []string
}

type Part struct {
	cnt int
	v   Ver
}

type Cmp struct {
	op byte // '<', 'l' (<=), '>', 'g' (>=), '='
	v  Ver
}

func toU64(s string) (uint64, bool) {
	if s == "" || (len(s) > 1 && s[0] == '0') {
		return 0, false
	}
	v, err := strconv.ParseUint(s, 10, 64)
	return v, err == nil
}

func idsOK(s string, isPre bool) bool {
	for _, id := range strings.Split(s, ".") {
		if id == "" {
			return false
		}
		digits := true
		for _, c := range id {
			alnum := c >= '0' && c <= '9' || c >= 'a' && c <= 'z' || c >= 'A' && c <= 'Z'
			if !alnum && c != '-' {
				return false
			}
			digits = digits && c >= '0' && c <= '9'
		}
		if _, ok := toU64(id); isPre && digits && !ok {
			return false
		}
	}
	return true
}

// parsePart parses a full version (rng false) or a partial version with wildcards (rng true).
func parsePart(text string, rng bool) (Part, bool) {
	var p Part
	if i := strings.IndexByte(text, '+'); i >= 0 {
		if !idsOK(text[i+1:], false) {
			return p, false
		}
		text = text[:i]
	}
	pre, hasPre := "", false
	if i := strings.IndexByte(text, '-'); i >= 0 {
		pre, hasPre, text = text[i+1:], true, text[:i]
	}
	parts := strings.Split(text, ".")
	if len(parts) > 3 || (!rng && len(parts) != 3) {
		return p, false
	}
	wild := false
	for _, s := range parts {
		if rng && (s == "x" || s == "X" || s == "*") {
			wild = true
			continue
		}
		n, ok := toU64(s)
		if wild || !ok {
			return p, false
		}
		p.v.n[p.cnt] = n
		p.cnt++
	}
	if hasPre {
		if p.cnt != 3 || !idsOK(pre, true) {
			return p, false
		}
		p.v.pre = strings.Split(pre, ".")
	}
	return p, true
}

func cmpVer(a, b Ver) int {
	for i := 0; i < 3; i++ {
		if r := cmp.Compare(a.n[i], b.n[i]); r != 0 {
			return r
		}
	}
	if len(a.pre) == 0 || len(b.pre) == 0 {
		if len(a.pre) == len(b.pre) {
			return 0
		} else if len(a.pre) == 0 {
			return 1
		}
		return -1
	}
	for i := 0; i < len(a.pre) && i < len(b.pre); i++ {
		x, xok := toU64(a.pre[i])
		y, yok := toU64(b.pre[i])
		r := 0
		switch {
		case xok && yok:
			r = cmp.Compare(x, y)
		case xok:
			r = -1
		case yok:
			r = 1
		default:
			r = strings.Compare(a.pre[i], b.pre[i])
		}
		if r != 0 {
			return r
		}
	}
	return cmp.Compare(len(a.pre), len(b.pre))
}

func mk(op byte, a, b, c uint64) Cmp { return Cmp{op, Ver{n: [3]uint64{a, b, c}}} }

func addTerm(out []Cmp, op string, p Part) []Cmp {
	m, n, z := p.v.n[0], p.v.n[1], p.v.n[2]
	o := op[0]
	if len(op) > 1 && o == '<' {
		o = 'l'
	} else if len(op) > 1 && o == '>' {
		o = 'g'
	}
	switch {
	case p.cnt == 0:
		if o == '<' || o == '>' {
			return append(out, mk('<', 0, 0, 0))
		}
		return append(out, mk('g', 0, 0, 0))
	case p.cnt == 3 && (o == '~' || o == '^'):
		out = append(out, Cmp{'g', p.v})
		switch {
		case o == '~':
			return append(out, mk('<', m, n+1, 0))
		case m > 0:
			return append(out, mk('<', m+1, 0, 0))
		case n > 0:
			return append(out, mk('<', 0, n+1, 0))
		}
		return append(out, mk('<', 0, 0, z+1))
	case p.cnt == 3:
		return append(out, Cmp{o, p.v})
	}
	one := p.cnt == 1
	lo, up := mk('g', m, n, 0), mk('<', m, n+1, 0)
	if one {
		lo, up = mk('g', m, 0, 0), mk('<', m+1, 0, 0)
	}
	switch o {
	case '=', '~':
		return append(out, lo, up)
	case '^':
		if !one && m == 0 {
			return append(out, lo, up)
		}
		return append(out, lo, mk('<', m+1, 0, 0))
	case 'g':
		return append(out, lo)
	case 'l':
		return append(out, up)
	case '>':
		return append(out, Cmp{'g', up.v})
	}
	return append(out, Cmp{'<', lo.v})
}

func parseSet(text string) ([]Cmp, bool) {
	toks := strings.Fields(text)
	var out []Cmp
	for i := 0; i < len(toks); i++ {
		if i+1 < len(toks) && toks[i+1] == "-" {
			if i+2 >= len(toks) {
				return nil, false
			}
			a, aok := parsePart(toks[i], true)
			b, bok := parsePart(toks[i+2], true)
			if !aok || !bok {
				return nil, false
			}
			out = addTerm(out, ">=", a)
			if b.cnt > 0 {
				out = addTerm(out, "<=", b)
			}
			i += 2
			continue
		}
		op, t := "=", toks[i]
		for _, o := range []string{">=", "<=", ">", "<", "=", "^", "~"} {
			if strings.HasPrefix(t, o) {
				op, t = o, t[len(o):]
				break
			}
		}
		p, ok := parsePart(t, true)
		if !ok {
			return nil, false
		}
		out = addTerm(out, op, p)
	}
	if len(out) == 0 {
		out = append(out, mk('g', 0, 0, 0))
	}
	return out, true
}

func satSet(set []Cmp, v Ver) bool {
	preOK := len(v.pre) == 0
	for _, c := range set {
		r := cmpVer(v, c.v)
		ok := map[byte]bool{'<': r < 0, 'l': r <= 0, '>': r > 0, 'g': r >= 0, '=': r == 0}[c.op]
		if !ok {
			return false
		}
		if len(c.v.pre) > 0 && c.v.n == v.n {
			preOK = true
		}
	}
	return preOK
}

func query(rest string, wantMax bool) (string, bool) {
	rtext, list, found := strings.Cut(rest, " | ")
	if !found {
		return "", false
	}
	var sets [][]Cmp
	for _, s := range strings.Split(rtext, "||") {
		set, ok := parseSet(s)
		if !ok {
			return "error: invalid range", true
		}
		sets = append(sets, set)
	}
	var texts []string
	var best *Ver
	bestText := ""
	match := func(v Ver) bool {
		for _, s := range sets {
			if satSet(s, v) {
				return true
			}
		}
		return false
	}
	for _, t := range strings.Fields(list) {
		p, ok := parsePart(t, false)
		if !ok {
			return "error: invalid version " + t, true
		}
		if !match(p.v) {
			continue
		}
		texts = append(texts, t)
		if best == nil || cmpVer(p.v, *best) > 0 {
			v := p.v
			best, bestText = &v, t
		}
	}
	switch {
	case best == nil:
		return "none", true
	case wantMax:
		return bestText, true
	}
	return strings.Join(texts, " "), true
}

func runLine(line string) (string, bool) {
	line = strings.TrimSpace(line)
	cmd, rest, _ := strings.Cut(line, " ")
	switch cmd {
	case "cmp":
		w := strings.Fields(rest)
		if len(w) < 2 {
			return "", false
		}
		a, aok := parsePart(w[0], false)
		b, bok := parsePart(w[1], false)
		if !aok {
			return "error: invalid version " + w[0], true
		}
		if !bok {
			return "error: invalid version " + w[1], true
		}
		return strconv.Itoa(cmpVer(a.v, b.v)), true
	case "sat", "max":
		return query(" "+rest, cmd == "max")
	}
	return "", false
}

func main() {
	sc := bufio.NewScanner(os.Stdin)
	sc.Buffer(make([]byte, 1<<20), math.MaxInt32)
	w := bufio.NewWriter(os.Stdout)
	defer w.Flush()
	for sc.Scan() {
		if out, ok := runLine(sc.Text()); ok {
			fmt.Fprintln(w, out)
		}
	}
}
