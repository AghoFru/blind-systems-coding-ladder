#pragma once
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "store.hpp"

enum class ExprKind { Num, Ref, Range, Neg, Binary, Compare, Call };
enum class Op { Add, Sub, Mul, Div, Eq, Ne, Lt, Le, Gt, Ge };
enum class Func { Sum, Min, Max, Count, If };

struct Expr {
    ExprKind kind = ExprKind::Num;
    int64_t num = 0;
    // nullopt for Ref and Range means a corner outside A1..Z99, which evaluates to #REF!.
    std::optional<CellRef> ref;
    std::optional<Range> range;
    Op op = Op::Add;
    Func func = Func::Sum;
    std::vector<std::unique_ptr<Expr>> kids;
};

// Returns nullptr when the formula text (without the leading '=') does not parse.
std::unique_ptr<Expr> parse_formula(std::string_view src);
