package main

import (
	"fmt"
	"strings"
)

// formatResult renders a result the way the REPL prints it, without a trailing newline.
func formatResult(res *Result) string {
	if !res.IsQuery {
		return res.Message
	}
	widths := make([]int, len(res.Columns))
	cells := make([][]string, len(res.Rows))
	for i, name := range res.Columns {
		widths[i] = len(name)
	}
	for r, row := range res.Rows {
		cells[r] = make([]string, len(row))
		for c, v := range row {
			cells[r][c] = v.String()
			if len(cells[r][c]) > widths[c] {
				widths[c] = len(cells[r][c])
			}
		}
	}
	var lines []string
	lines = append(lines, formatLine(res.Columns, widths))
	dashes := make([]string, len(widths))
	for i, w := range widths {
		dashes[i] = strings.Repeat("-", w)
	}
	lines = append(lines, strings.Join(dashes, "-+-"))
	for _, row := range cells {
		lines = append(lines, formatLine(row, widths))
	}
	noun := "rows"
	if len(res.Rows) == 1 {
		noun = "row"
	}
	lines = append(lines, fmt.Sprintf("(%d %s)", len(res.Rows), noun))
	return strings.Join(lines, "\n")
}

// formatLine pads each cell to its column width and joins them with " | ".
func formatLine(cells []string, widths []int) string {
	padded := make([]string, len(cells))
	for i, c := range cells {
		padded[i] = c + strings.Repeat(" ", widths[i]-len(c))
	}
	return strings.TrimRight(strings.Join(padded, " | "), " ")
}
