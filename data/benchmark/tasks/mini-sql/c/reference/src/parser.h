#ifndef PARSER_H
#define PARSER_H

#include "ast.h"
#include "lexer.h"

/* Parses the tokens of one statement (without the trailing semicolon). Nodes live in arena a. */
int parse_statement(Arena *a, const Token *toks, int ntoks, Stmt **out);

#endif
