#pragma once
#include <vector>

#include "ast.hpp"
#include "lexer.hpp"

// Parses the tokens of one statement (without the trailing semicolon). Throws SqlError.
Stmt parseStatement(const std::vector<Token>& toks);
