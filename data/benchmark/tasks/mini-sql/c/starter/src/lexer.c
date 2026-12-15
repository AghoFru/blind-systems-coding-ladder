#include "lexer.h"

#include <stdlib.h>
#include <string.h>

#include "errors.h"

#define MAX_INT_DIGITS 18

static bool is_letter(char c) { return c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
static bool is_digit(char c) { return c >= '0' && c <= '9'; }
static bool is_space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

static void push_token(Token **toks, int *n, Token t) {
	if (*n == 0 || (*n >= 16 && (*n & (*n - 1)) == 0)) {
		*toks = realloc(*toks, (*n == 0 ? 16 : 2 * (size_t)*n) * sizeof **toks);
		if (*toks == NULL) abort();
	}
	(*toks)[(*n)++] = t;
}

/* Reads a quoted string starting at src[*pos]. A doubled quote stands for one quote. */
static int lex_string(Arena *a, const char *src, size_t n, size_t *pos, const char **text) {
	char *buf = arena_alloc(a, n - *pos + 1);
	size_t len = 0, i = *pos + 1;
	while (i < n) {
		if (src[i] == '\'') {
			if (i + 1 < n && src[i + 1] == '\'') {
				buf[len++] = '\'';
				i += 2;
				continue;
			}
			*text = buf;
			*pos = i + 1;
			return 0;
		}
		buf[len++] = src[i++];
	}
	return err_set(ERR_SYNTAX, "unterminated string literal");
}

/* Recognizes operators and punctuation. Returns the symbol width in bytes, or 0. */
static size_t lex_symbol(Arena *a, const char *src, size_t n, size_t i, const char **sym) {
	if (i + 1 < n) {
		if (src[i] == '<' && (src[i + 1] == '=' || src[i + 1] == '>')) {
			*sym = arena_strn(a, src + i, 2);
			return 2;
		}
		if (src[i] == '>' && src[i + 1] == '=') {
			*sym = arena_strn(a, src + i, 2);
			return 2;
		}
		if (src[i] == '!' && src[i + 1] == '=') {
			*sym = "<>";
			return 2;
		}
	}
	if (src[i] != '\0' && strchr("(),*+-/%=<>", src[i]) != NULL) {
		*sym = arena_strn(a, src + i, 1);
		return 1;
	}
	return 0;
}

/* The message quotes the byte as a Unicode code point, so high bytes become two UTF-8 bytes. */
static int bad_char(unsigned char c) {
	if (c < 0x80) return err_set(ERR_SYNTAX, "unexpected character '%c'", c);
	return err_set(ERR_SYNTAX, "unexpected character '%c%c'", 0xC0 | (c >> 6), 0x80 | (c & 0x3F));
}

static int lex_number(const char *src, size_t n, size_t *pos, Token *t) {
	size_t start = *pos, i = start;
	int64_t v = 0;
	while (i < n && is_digit(src[i])) {
		v = i64_add(i64_mul(v, 10), src[i] - '0');
		i++;
		if (i - start > MAX_INT_DIGITS) return err_set(ERR_SYNTAX, "integer literal too large");
	}
	*t = (Token){TOK_INT, NULL, v};
	*pos = i;
	return 0;
}

int tokenize(Arena *a, const char *src, size_t n, Token **toks, int *ntoks) {
	size_t i = 0;
	*toks = NULL;
	*ntoks = 0;
	while (i < n) {
		char c = src[i];
		Token t = {0};
		if (is_space(c)) {
			i++;
		} else if (c == '-' && i + 1 < n && src[i + 1] == '-') {
			while (i < n && src[i] != '\n') i++;
		} else if (is_letter(c)) {
			size_t start = i;
			while (i < n && (is_letter(src[i]) || is_digit(src[i]))) i++;
			char *s = arena_strn(a, src + start, i - start);
			for (char *q = s; *q; q++)
				if (*q >= 'A' && *q <= 'Z') *q = (char)(*q + 32);
			push_token(toks, ntoks, (Token){TOK_IDENT, s, 0});
		} else if (is_digit(c)) {
			size_t start = i;
			if (lex_number(src, n, &i, &t)) return 1;
			t.text = arena_strn(a, src + start, i - start);
			push_token(toks, ntoks, t);
		} else if (c == '\'') {
			if (lex_string(a, src, n, &i, &t.text)) return 1;
			t.kind = TOK_STRING;
			push_token(toks, ntoks, t);
		} else if (c == ';') {
			push_token(toks, ntoks, (Token){TOK_SEMI, ";", 0});
			i++;
		} else {
			size_t w = lex_symbol(a, src, n, i, &t.text);
			if (w == 0) return bad_char((unsigned char)c);
			t.kind = TOK_SYMBOL;
			push_token(toks, ntoks, t);
			i += w;
		}
	}
	return 0;
}
