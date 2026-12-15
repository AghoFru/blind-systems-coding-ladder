#pragma once

#include <vector>

#include "parser.hpp"

enum class OpCode { Set, Split, Jmp, Bol, Eol, Match };

struct Inst {
    OpCode op = OpCode::Match;
    int x = 0;  // jump target, or first split target
    int y = 0;  // second split target
    const ByteSet *set = nullptr;  // owned by the AST
};

using Prog = std::vector<Inst>;

// Thompson construction. Returns true on success, false if the program would be too large.
bool compile_regex(const Node *root, Prog &prog);
