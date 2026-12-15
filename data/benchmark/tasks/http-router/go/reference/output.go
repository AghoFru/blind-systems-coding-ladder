package main

import (
	"sort"
	"strings"
)

const hexDigits = "0123456789abcdef"

// escapeValue writes control bytes, space, DEL and backslash as \xHH.
func escapeValue(v string) string {
	var sb strings.Builder
	for i := 0; i < len(v); i++ {
		c := v[i]
		if c <= 0x20 || c == 0x7f || c == '\\' {
			sb.WriteString("\\x")
			sb.WriteByte(hexDigits[c>>4])
			sb.WriteByte(hexDigits[c&15])
		} else {
			sb.WriteByte(c)
		}
	}
	return sb.String()
}

func formatMatch(m *match) string {
	var sb strings.Builder
	sb.WriteString("200 " + m.handler)
	for i, name := range m.names {
		sb.WriteString(" " + name + "=" + escapeValue(m.values[i]))
	}
	return sb.String()
}

func formatAllow(methods []string) string {
	has := false
	for _, m := range methods {
		if m == "GET" {
			has = true
		}
	}
	if has {
		methods = append(methods, "HEAD")
	}
	sort.Strings(methods)
	return "405 Allow: " + strings.Join(methods, ", ")
}
