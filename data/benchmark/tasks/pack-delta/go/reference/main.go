package main

import (
	"bufio"
	"io"
	"os"
)

func main() {
	input, err := io.ReadAll(os.Stdin)
	if err != nil {
		os.Exit(1)
	}
	w := bufio.NewWriter(os.Stdout)
	w.Write(runScript(string(input)))
	if err := w.Flush(); err != nil {
		os.Exit(1)
	}
}
