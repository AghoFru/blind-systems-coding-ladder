package main

import (
	"bufio"
	"fmt"
	"io"
	"os"
)

func readAll(r io.Reader) (string, error) {
	data, err := io.ReadAll(bufio.NewReader(r))
	return string(data), err
}

func fail(err error) {
	fmt.Printf("error: %s\n", err.Error())
}

func main() {
	text, err := readAll(os.Stdin)
	if err != nil {
		fail(err)
		return
	}
	problem, err := Parse(text)
	if err != nil {
		fail(err)
		return
	}
	graph, err := Build(problem)
	if err != nil {
		fail(err)
		return
	}
	result := Simulate(graph)
	critical := ComputeCriticalPath(graph)
	fmt.Print(FormatReport(graph, result, critical, ComputeSlack(graph)))
}
