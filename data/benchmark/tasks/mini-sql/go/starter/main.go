package main

import (
	"bufio"
	"fmt"
	"io"
	"os"
)

// splitStatements cuts the token stream at semicolons. The second result holds the tokens
// after the last semicolon.
func splitStatements(toks []Token) ([][]Token, []Token) {
	var stmts [][]Token
	start := 0
	for i, t := range toks {
		if t.Kind == TokSemi {
			if i > start {
				stmts = append(stmts, toks[start:i])
			}
			start = i + 1
		}
	}
	return stmts, toks[start:]
}

func runStatement(db *Database, toks []Token, out *bufio.Writer) {
	st, err := parseStatement(toks)
	if err == nil {
		var res *Result
		if res, err = execute(db, st); err == nil {
			fmt.Fprintln(out, formatResult(res))
			return
		}
	}
	fmt.Fprintf(out, "error: %s\n", err.Error())
}

func main() {
	src, err := io.ReadAll(os.Stdin)
	if err != nil {
		fmt.Fprintln(os.Stderr, "cannot read input:", err)
		os.Exit(1)
	}
	out := bufio.NewWriter(os.Stdout)
	defer out.Flush()
	toks, lexErr := tokenize(string(src))
	stmts, rest := splitStatements(toks)
	db := newDatabase()
	for _, s := range stmts {
		runStatement(db, s, out)
	}
	if lexErr != nil {
		fmt.Fprintf(out, "error: %s\n", lexErr.Error())
	} else if len(rest) > 0 {
		fmt.Fprintln(out, "error: incomplete statement")
	}
}
