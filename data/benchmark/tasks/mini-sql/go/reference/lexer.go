package main

import "strings"

type TokKind int

const (
	TokIdent TokKind = iota
	TokInt
	TokString
	TokSymbol
	TokSemi
)

// Token is one lexical unit. Identifiers and keywords are lower-cased. String tokens hold
// the unescaped contents without the quotes.
type Token struct {
	Kind TokKind
	Text string
	Int  int64
}

const maxIntDigits = 18

func isLetter(c byte) bool {
	return c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
}

func isDigit(c byte) bool {
	return c >= '0' && c <= '9'
}

func isSpace(c byte) bool {
	return c == ' ' || c == '\t' || c == '\n' || c == '\r'
}

// tokenize converts the whole input into tokens. On a lexical error it returns the tokens
// read so far together with the error.
func tokenize(src string) ([]Token, error) {
	var toks []Token
	i := 0
	for i < len(src) {
		c := src[i]
		switch {
		case isSpace(c):
			i++
		case c == '-' && i+1 < len(src) && src[i+1] == '-':
			for i < len(src) && src[i] != '\n' {
				i++
			}
		case isLetter(c):
			start := i
			for i < len(src) && (isLetter(src[i]) || isDigit(src[i])) {
				i++
			}
			toks = append(toks, Token{Kind: TokIdent, Text: strings.ToLower(src[start:i])})
		case isDigit(c):
			start := i
			var n int64
			for i < len(src) && isDigit(src[i]) {
				n = n*10 + int64(src[i]-'0')
				i++
				if i-start > maxIntDigits {
					return toks, newError(ErrSyntax, "integer literal too large")
				}
			}
			toks = append(toks, Token{Kind: TokInt, Text: src[start:i], Int: n})
		case c == '\'':
			text, next, err := lexString(src, i)
			if err != nil {
				return toks, err
			}
			toks = append(toks, Token{Kind: TokString, Text: text})
			i = next
		case c == ';':
			toks = append(toks, Token{Kind: TokSemi, Text: ";"})
			i++
		default:
			sym, width := lexSymbol(src, i)
			if width == 0 {
				return toks, newError(ErrSyntax, "unexpected character '%c'", c)
			}
			toks = append(toks, Token{Kind: TokSymbol, Text: sym})
			i += width
		}
	}
	return toks, nil
}

// lexString reads a quoted string starting at src[start]. A doubled quote stands for one
// quote character. It returns the contents and the index after the closing quote.
func lexString(src string, start int) (string, int, error) {
	var sb strings.Builder
	i := start + 1
	for i < len(src) {
		if src[i] == '\'' {
			if i+1 < len(src) && src[i+1] == '\'' {
				sb.WriteByte('\'')
				i += 2
				continue
			}
			return sb.String(), i + 1, nil
		}
		sb.WriteByte(src[i])
		i++
	}
	return "", i, newError(ErrSyntax, "unterminated string literal")
}

// lexSymbol recognizes operators and punctuation. It returns the normalized symbol and its
// width in bytes, or width 0 when the byte starts no symbol.
func lexSymbol(src string, i int) (string, int) {
	if i+1 < len(src) {
		two := src[i : i+2]
		switch two {
		case "<=", ">=", "<>":
			return two, 2
		case "!=":
			return "<>", 2
		}
	}
	if strings.IndexByte("(),*+-/%=<>", src[i]) >= 0 {
		return src[i : i+1], 1
	}
	return "", 0
}
