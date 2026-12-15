#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "errors.h"
#include "exec.h"
#include "format.h"
#include "lexer.h"
#include "parser.h"

static void print_error_msg(const char *msg, size_t len) {
	fputs("error: ", stdout);
	fwrite(msg, 1, len, stdout);
	fputc('\n', stdout);
}

static void print_error(void) {
	size_t len;
	const char *msg = err_msg(&len);
	print_error_msg(msg, len);
}

static void run_statement(Database *db, Arena *a, const Token *toks, int n) {
	Stmt *st;
	Result res;
	if (parse_statement(a, toks, n, &st) || execute(db, st, a, &res)) print_error();
	else format_result(&res, a, stdout);
	arena_reset(a);
}

static char *read_all(size_t *len) {
	size_t cap = 4096;
	char *buf = malloc(cap);
	if (buf == NULL) abort();
	*len = 0;
	size_t got;
	while ((got = fread(buf + *len, 1, cap - *len, stdin)) > 0) {
		*len += got;
		if (*len == cap) {
			cap *= 2;
			buf = realloc(buf, cap);
			if (buf == NULL) abort();
		}
	}
	return buf;
}

int main(void) {
	size_t len;
	char *src = read_all(&len);
	Arena *tok_arena = arena_new(), *stmt_arena = arena_new();
	Token *toks;
	int ntoks;
	int lex_failed = tokenize(tok_arena, src, len, &toks, &ntoks);
	/* Later statement errors reuse the error slot, so keep the lexer error aside. */
	size_t lex_len = 0;
	char *lex_msg = NULL;
	if (lex_failed) {
		const char *m = err_msg(&lex_len);
		lex_msg = malloc(lex_len + 1);
		if (lex_msg == NULL) abort();
		memcpy(lex_msg, m, lex_len);
	}
	Database *db = db_new();
	/* Statements are cut at semicolons. Tokens after the last semicolon are left over. */
	int start = 0;
	for (int i = 0; i < ntoks; i++) {
		if (toks[i].kind != TOK_SEMI) continue;
		if (i > start) run_statement(db, stmt_arena, toks + start, i - start);
		start = i + 1;
	}
	if (lex_failed) print_error_msg(lex_msg, lex_len);
	else if (start < ntoks) fputs("error: incomplete statement\n", stdout);
	db_free(db);
	arena_free(stmt_arena);
	arena_free(tok_arena);
	free(toks);
	free(lex_msg);
	free(src);
	err_free();
	return 0;
}
