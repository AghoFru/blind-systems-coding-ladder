package main

import (
	"bufio"
	"fmt"
	"io"
	"os"
	"strings"
)

type field struct {
	mask uint64
	star bool
}

const (
	monNames = "janfebmaraprmayjunjulaugsepoctnovdec"
	dayNames = "sunmontuewedthufrisat"
)

func isWS(r rune) bool { return r == ' ' || r == '\t' || r == '\r' }

func allDigits(s string) bool {
	if s == "" {
		return false
	}
	for i := 0; i < len(s); i++ {
		if s[i] < '0' || s[i] > '9' {
			return false
		}
	}
	return true
}

func toInt(s string) int {
	v := 0
	for i := 0; i < len(s); i++ {
		v = v*10 + int(s[i]-'0')
	}
	return v
}

// kind: 0 number only, 1 month names allowed, 2 day names allowed
func parseVal(s string, kind int) (int, bool) {
	if allDigits(s) {
		if len(s) > 3 {
			return 0, false
		}
		return toInt(s), true
	}
	if len(s) != 3 || kind == 0 {
		return 0, false
	}
	low := strings.ToLower(s)
	tab := dayNames
	if kind == 1 {
		tab = monNames
	}
	for i := 0; i*3 < len(tab); i++ {
		if tab[i*3:i*3+3] == low {
			if kind == 1 {
				return i + 1, true
			}
			return i, true
		}
	}
	return 0, false
}

func parseItem(s string, kind, lo, hi int, mask *uint64) bool {
	step := 1
	base := s
	hasStep := strings.Contains(s, "/")
	if hasStep {
		b, st, _ := strings.Cut(s, "/")
		if strings.Contains(st, "/") || !allDigits(st) || len(st) > 3 {
			return false
		}
		step = toInt(st)
		if step < 1 {
			return false
		}
		base = b
	}
	var a, b int
	if base == "*" {
		a, b = lo, hi
	} else if x, y, ok := strings.Cut(base, "-"); ok {
		p, ok1 := parseVal(x, kind)
		q, ok2 := parseVal(y, kind)
		if !ok1 || !ok2 {
			return false
		}
		a, b = p, q
	} else {
		p, ok1 := parseVal(base, kind)
		if !ok1 || hasStep {
			return false
		}
		a, b = p, p
	}
	if a < lo || b > hi || a > b {
		return false
	}
	for v := a; v <= b; v += step {
		*mask |= 1 << uint(v)
	}
	return true
}

func parseField(s string, kind, lo, hi int) (field, bool) {
	f := field{star: strings.HasPrefix(s, "*")}
	for _, item := range strings.Split(s, ",") {
		if item == "" || !parseItem(item, kind, lo, hi, &f.mask) {
			return f, false
		}
	}
	if kind == 2 && (f.mask>>7)&1 == 1 {
		f.mask = (f.mask &^ (1 << 7)) | 1
	}
	return f, true
}

func isLeap(y int) bool { return (y%4 == 0 && y%100 != 0) || y%400 == 0 }

func dim(y, m int) int {
	t := [12]int{31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}
	if m == 2 && isLeap(y) {
		return 29
	}
	return t[m-1]
}

func daysFromCivil(y, m, d int) int {
	yy := y
	if m <= 2 {
		yy--
	}
	era := yy / 400
	yoe := yy - era*400
	mp := m - 3
	if m <= 2 {
		mp = m + 9
	}
	doy := (153*mp+2)/5 + d - 1
	doe := yoe*365 + yoe/4 - yoe/100 + doy
	return era*146097 + doe - 719468
}

func weekday(y, m, d int) int { return ((daysFromCivil(y, m, d)+4)%7 + 7) % 7 }

func parseStart(s string) ([5]int, bool) {
	var v [5]int
	if len(s) != 16 || s[4] != '-' || s[7] != '-' || s[10] != ' ' || s[13] != ':' {
		return v, false
	}
	pos := [5][2]int{{0, 4}, {5, 2}, {8, 2}, {11, 2}, {14, 2}}
	for i, p := range pos {
		part := s[p[0] : p[0]+p[1]]
		if !allDigits(part) {
			return v, false
		}
		v[i] = toInt(part)
	}
	y, mo, d, h, mi := v[0], v[1], v[2], v[3], v[4]
	ok := y >= 1 && mo >= 1 && mo <= 12 && d >= 1 && d <= dim(y, mo) && h < 24 && mi < 60
	return v, ok
}

func runQuery(line string) ([]string, string) {
	parts := strings.Split(line, "|")
	if len(parts) != 3 {
		return nil, "bad query"
	}
	for i := range parts {
		parts[i] = strings.TrimFunc(parts[i], isWS)
	}
	toks := strings.FieldsFunc(parts[0], isWS)
	if len(toks) != 5 {
		return nil, "field count"
	}
	kind := [5]int{0, 0, 0, 1, 2}
	lo := [5]int{0, 0, 1, 1, 0}
	hi := [5]int{59, 23, 31, 12, 7}
	var f [5]field
	for k := 0; k < 5; k++ {
		fk, ok := parseField(toks[k], kind[k], lo[k], hi[k])
		if !ok {
			return nil, fmt.Sprintf("invalid field %d", k+1)
		}
		f[k] = fk
	}
	st, ok := parseStart(parts[1])
	if !ok {
		return nil, "invalid start"
	}
	if !allDigits(parts[2]) || len(parts[2]) > 3 {
		return nil, "invalid count"
	}
	n := toInt(parts[2])
	if n < 1 || n > 100 {
		return nil, "invalid count"
	}

	y, mo, d := st[0], st[1], st[2]
	ylim := min(y+5, 9999)
	first := true
	var out []string
	for y <= ylim && len(out) < n {
		domOK := (f[2].mask>>uint(d))&1 == 1
		dowOK := (f[4].mask>>uint(weekday(y, mo, d)))&1 == 1
		dayOK := domOK || dowOK
		if f[2].star || f[4].star {
			dayOK = domOK && dowOK
		}
		if (f[3].mask>>uint(mo))&1 == 1 && dayOK {
			for hh := 0; hh < 24 && len(out) < n; hh++ {
				if (f[1].mask>>uint(hh))&1 == 0 {
					continue
				}
				for mm := 0; mm < 60 && len(out) < n; mm++ {
					if (f[0].mask>>uint(mm))&1 == 0 || (first && hh*60+mm <= st[3]*60+st[4]) {
						continue
					}
					out = append(out, fmt.Sprintf("%04d-%02d-%02d %02d:%02d", y, mo, d, hh, mm))
				}
			}
		}
		first = false
		d++
		if d > dim(y, mo) {
			d = 1
			mo++
			if mo > 12 {
				mo = 1
				y++
			}
		}
	}
	if len(out) < n {
		return nil, "no match"
	}
	return out, ""
}

func main() {
	raw, _ := io.ReadAll(os.Stdin)
	w := bufio.NewWriter(os.Stdout)
	defer w.Flush()
	queries := 0
	for _, line := range strings.Split(string(raw), "\n") {
		line = strings.TrimFunc(line, isWS)
		if line == "" {
			continue
		}
		if queries > 0 {
			fmt.Fprintln(w, "--")
		}
		queries++
		times, err := runQuery(line)
		if err != "" {
			fmt.Fprintf(w, "error: %s\n", err)
			continue
		}
		for _, t := range times {
			fmt.Fprintln(w, t)
		}
	}
}
