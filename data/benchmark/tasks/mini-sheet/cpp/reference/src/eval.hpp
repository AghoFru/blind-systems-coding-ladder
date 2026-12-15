#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "parser.hpp"
#include "store.hpp"

enum class Err { Div0, Ref, Cycle, Value, Ovf };

struct Value {
    enum class Kind { Int, Text, Error };
    Kind kind = Kind::Int;
    int64_t num = 0;
    std::string text;
    Err err = Err::Div0;

    static Value integer(int64_t n) {
        Value v;
        v.num = n;
        return v;
    }
    static Value make_text(std::string s) {
        Value v;
        v.kind = Kind::Text;
        v.text = std::move(s);
        return v;
    }
    static Value error(Err e) {
        Value v;
        v.kind = Kind::Error;
        v.err = e;
        return v;
    }
};

// Sorted, unique indexes of every valid cell the expression names (static, both IF branches).
std::vector<int> dependencies(const Expr& e);

// Computes values on demand and recomputes after any change to the store.
class Engine {
public:
    explicit Engine(const Store& store) : store_(store) {}
    std::string display(CellRef ref);

private:
    const Store& store_;
    uint64_t seen_version_ = ~uint64_t{0};
    std::vector<char> on_cycle_;
    std::vector<char> done_;
    std::vector<Value> memo_;

    void refresh();
    const Value& cell(int index);
    Value eval(const Expr& e);
    Value eval_call(const Expr& e);
    Value eval_if(const Expr& e);
};
