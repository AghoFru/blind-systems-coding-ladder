#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include "lexer.hpp"

enum class NodeKind { Empty, Set, Cat, Alt, Repeat, Bol, Eol };

struct Node {
    NodeKind kind = NodeKind::Empty;
    ByteSet set;
    Node *a = nullptr;
    Node *b = nullptr;
    int min = 0;
    int max = 0;  // -1 means unbounded
};

// Owns every node, so error paths cannot leak.
struct Ast {
    std::vector<std::unique_ptr<Node>> nodes;
    Node *root = nullptr;
};

// Returns true on success. On error returns false and fills err.
bool parse_regex(std::string_view src, Ast &ast, ReError &err);
