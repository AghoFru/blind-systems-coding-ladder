package main

import (
	"bufio"
	"fmt"
	"io"
	"os"
	"strings"
)

func loadPattern(src string, out *bufio.Writer) *Sim {
	root, err := ParseRegex(src)
	if err != nil {
		fmt.Fprintf(out, "error: %s at %d\n", err.reason, err.pos)
		return nil
	}
	prog, cerr := CompileRegex(root)
	if cerr != nil {
		fmt.Fprintf(out, "error: pattern too large at 0\n")
		return nil
	}
	return NewSim(prog)
}

func runCommand(sim *Sim, word, arg string, out *bufio.Writer) {
	if sim == nil {
		return
	}
	switch word {
	case "match":
		if sim.FullMatch(arg) {
			fmt.Fprintln(out, "yes")
		} else {
			fmt.Fprintln(out, "no")
		}
	case "search":
		if s, e, ok := sim.Search(arg, 0); ok {
			fmt.Fprintf(out, "found %d %d\n", s, e)
		} else {
			fmt.Fprintln(out, "none")
		}
	case "count":
		fmt.Fprintf(out, "%d\n", sim.Count(arg))
	}
}

func main() {
	data, _ := io.ReadAll(os.Stdin)
	out := bufio.NewWriter(os.Stdout)
	defer out.Flush()
	var sim *Sim
	input := string(data)
	for len(input) > 0 {
		line := input
		if i := strings.IndexByte(input, '\n'); i >= 0 {
			line, input = input[:i], input[i+1:]
		} else {
			input = ""
		}
		word, arg := line, ""
		if i := strings.IndexByte(line, ' '); i >= 0 {
			word, arg = line[:i], line[i+1:]
		}
		if word == "pattern" {
			sim = loadPattern(arg, out)
		} else {
			runCommand(sim, word, arg, out)
		}
	}
}
