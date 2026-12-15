package main

import (
	"bufio"
	"io"
	"os"
)

func respond(t *trie, req request) string {
	if req.reason != "" {
		return "400 " + req.reason
	}
	if !validPercent(req.path) {
		return "400 bad percent-encoding"
	}
	segs, norm := normalize(req.path)
	if norm != req.path {
		return "301 Location: " + norm
	}
	decoded := make([]string, len(segs))
	for i, s := range segs {
		decoded[i] = decodeSegment(s)
	}
	method := req.method
	if method == "HEAD" {
		method = "GET"
	}
	if m := t.lookup(method, decoded); m != nil {
		return formatMatch(m)
	}
	if allowed := t.matchingMethods(decoded); len(allowed) > 0 {
		return formatAllow(allowed)
	}
	return "404"
}

func main() {
	data, err := io.ReadAll(os.Stdin)
	if err != nil {
		os.Exit(1)
	}
	reader := newLineReader(data)
	routes := newTrie()
	out := bufio.NewWriter(os.Stdout)
	defer out.Flush()
	for _, line := range loadTable(reader, routes) {
		out.WriteString(line + "\n")
	}
	for {
		req, ok := reader.nextRequest()
		if !ok {
			break
		}
		out.WriteString(respond(routes, req) + "\n")
	}
}
