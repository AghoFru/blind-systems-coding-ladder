package main

import (
	"io"
	"os"
	"strings"
)

func main() {
	input, err := io.ReadAll(os.Stdin)
	if err != nil {
		os.Exit(1)
	}
	s := newSession()
	for _, line := range strings.Split(string(input), "\n") {
		s.runLine(line)
	}
	_, _ = os.Stdout.Write(s.out.Bytes())
}
