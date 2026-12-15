package main

import (
	"fmt"
	"strings"
)

// loadTable reads route lines up to the "---" line and returns the error lines.
func loadTable(r *lineReader, t *trie) []string {
	var errs []string
	lineNo := 0
	for {
		line, ok := r.nextLine()
		if !ok || line == "---" {
			break
		}
		lineNo++
		if strings.HasPrefix(line, "#") {
			continue
		}
		fields := strings.FieldsFunc(line, func(c rune) bool { return c == ' ' })
		if len(fields) != 4 || fields[0] != "route" {
			continue
		}
		if !t.insert(fields[1], fields[2], fields[3]) {
			errs = append(errs, fmt.Sprintf("error: duplicate route %d", lineNo))
		}
	}
	return errs
}
