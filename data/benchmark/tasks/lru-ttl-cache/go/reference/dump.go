package main

import "strconv"

// ttlText renders the remaining time of an entry, or a dash when the
// entry never expires.
func ttlText(c *Cache, e *Entry) string {
	left, ok := c.clock.Remaining(e.Deadline)
	if !ok {
		return "-"
	}
	return strconv.FormatInt(left, 10)
}

// FormatEntry renders one entry as key=value ttl=remaining.
func FormatEntry(c *Cache, e *Entry) string {
	return e.Key + "=" + e.Value + " ttl=" + ttlText(c, e)
}

// DumpLines returns the dump output from most to least recently used.
func DumpLines(c *Cache) []string {
	if c.Len() == 0 {
		return []string{"(empty)"}
	}
	lines := make([]string, 0, c.Len())
	c.list.Each(func(e *Entry) {
		lines = append(lines, FormatEntry(c, e))
	})
	return lines
}
