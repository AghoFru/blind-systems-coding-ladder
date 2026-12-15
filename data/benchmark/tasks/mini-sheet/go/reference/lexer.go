package main

type tokKind int

const (
	tkWord tokKind = iota
	tkOp
	tkEOF
)

type token struct {
	kind tokKind
	text string
}

func isAlnum(c byte) bool {
	return c >= '0' && c <= '9' || c >= 'A' && c <= 'Z' || c >= 'a' && c <= 'z'
}

func isDigit(c byte) bool { return c >= '0' && c <= '9' }

func isBlank(c byte) bool { return c == ' ' || c == '\t' }

// lex splits a formula into tokens. It reports false for any byte that
// cannot start a token, which includes every byte of 0x80 or more.
func lex(src []byte) ([]token, bool) {
	var toks []token
	for i := 0; i < len(src); {
		c := src[i]
		switch {
		case isBlank(c):
			i++
		case isAlnum(c):
			j := i
			for j < len(src) && isAlnum(src[j]) {
				j++
			}
			toks = append(toks, token{tkWord, string(src[i:j])})
			i = j
		case i+1 < len(src) && (c == '<' && (src[i+1] == '>' || src[i+1] == '=') ||
			c == '>' && src[i+1] == '='):
			toks = append(toks, token{tkOp, string(src[i : i+2])})
			i += 2
		case c == '+' || c == '-' || c == '*' || c == '/' || c == '(' || c == ')' ||
			c == ',' || c == ':' || c == '=' || c == '<' || c == '>':
			toks = append(toks, token{tkOp, string(c)})
			i++
		default:
			return nil, false
		}
	}
	return toks, true
}
