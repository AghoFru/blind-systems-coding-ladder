#include "eval.hpp"

#include <algorithm>

namespace {

constexpr const char* kErrNames[] = {"#DIV/0!", "#REF!", "#CYCLE!", "#VALUE!", "#OVF!"};

void collect(const Expr& e, std::vector<int>& out) {
    if (e.kind == ExprKind::Ref && e.ref) out.push_back(e.ref->index());
    if (e.kind == ExprKind::Range && e.range) {
        for (int r = e.range->lo.row; r <= e.range->hi.row; ++r) {
            for (int c = e.range->lo.col; c <= e.range->hi.col; ++c) out.push_back(r * kCols + c);
        }
    }
    for (const auto& k : e.kids) collect(*k, out);
}

// Tarjan SCC, iterative so a long dependency chain cannot overflow the stack.
// A cell is on a cycle when its component has two or more cells or it names itself.
std::vector<char> find_cycle_cells(const Store& s) {
    std::vector<int> index(kCellCount, -1), low(kCellCount, 0), stack;
    std::vector<char> on_stack(kCellCount, 0), cyc(kCellCount, 0);
    std::vector<std::pair<int, size_t>> calls;
    int counter = 0;
    auto is_formula = [&](int v) { return s.at(v).kind == CellKind::Formula; };
    auto enter = [&](int v) {
        index[v] = low[v] = counter++;
        stack.push_back(v);
        on_stack[v] = 1;
        calls.push_back({v, 0});
    };
    for (int root = 0; root < kCellCount; ++root) {
        if (!is_formula(root) || index[root] != -1) continue;
        enter(root);
        while (!calls.empty()) {
            int v = calls.back().first;
            const auto& deps = s.at(v).deps;
            if (calls.back().second < deps.size()) {
                int w = deps[calls.back().second++];
                if (w == v) cyc[v] = 1;
                if (!is_formula(w)) continue;
                if (index[w] == -1) {
                    enter(w);
                } else if (on_stack[w]) {
                    low[v] = std::min(low[v], index[w]);
                }
                continue;
            }
            if (low[v] == index[v]) {
                size_t start = stack.size();
                while (stack[start - 1] != v) --start;
                --start;
                if (stack.size() - start > 1) {
                    for (size_t i = start; i < stack.size(); ++i) cyc[stack[i]] = 1;
                }
                for (size_t i = start; i < stack.size(); ++i) on_stack[stack[i]] = 0;
                stack.resize(start);
            }
            calls.pop_back();
            if (!calls.empty()) {
                int u = calls.back().first;
                low[u] = std::min(low[u], low[v]);
            }
        }
    }
    return cyc;
}

Value arithmetic(Op op, const Value& l, const Value& r) {
    if (l.kind == Value::Kind::Error) return l;
    if (r.kind == Value::Kind::Error) return r;
    if (l.kind == Value::Kind::Text || r.kind == Value::Kind::Text) return Value::error(Err::Value);
    int64_t out = 0;
    bool overflow = false;
    switch (op) {
        case Op::Add: overflow = __builtin_add_overflow(l.num, r.num, &out); break;
        case Op::Sub: overflow = __builtin_sub_overflow(l.num, r.num, &out); break;
        case Op::Mul: overflow = __builtin_mul_overflow(l.num, r.num, &out); break;
        default:
            if (r.num == 0) return Value::error(Err::Div0);
            // INT64_MIN / -1 is the only quotient that does not fit, and it traps in C++.
            if (l.num == INT64_MIN && r.num == -1) return Value::error(Err::Ovf);
            out = l.num / r.num;
    }
    return overflow ? Value::error(Err::Ovf) : Value::integer(out);
}

Value compare(Op op, const Value& l, const Value& r) {
    if (l.kind == Value::Kind::Error) return l;
    if (r.kind == Value::Kind::Error) return r;
    if ((l.kind == Value::Kind::Text) != (r.kind == Value::Kind::Text)) {
        return Value::error(Err::Value);
    }
    // std::string compares as unsigned bytes, as the spec requires.
    int c = l.kind == Value::Kind::Text ? l.text.compare(r.text) : (l.num < r.num ? -1 : l.num > r.num);
    bool result = false;
    switch (op) {
        case Op::Eq: result = c == 0; break;
        case Op::Ne: result = c != 0; break;
        case Op::Lt: result = c < 0; break;
        case Op::Le: result = c <= 0; break;
        case Op::Gt: result = c > 0; break;
        default: result = c >= 0; break;
    }
    return Value::integer(result ? 1 : 0);
}

// Folds items in order. The first error or text item decides, so later items are ignored.
class Aggregate {
public:
    explicit Aggregate(Func f) : func_(f) {}
    bool finished() const { return done_.has_value(); }

    void feed(const Value& v) {
        if (done_) return;
        if (v.kind == Value::Kind::Error) { done_ = v; return; }
        if (func_ == Func::Count) {
            if (v.kind == Value::Kind::Int) ++count_;
            return;
        }
        if (v.kind == Value::Kind::Text) { done_ = Value::error(Err::Value); return; }
        if (func_ == Func::Sum) {
            if (__builtin_add_overflow(acc_, v.num, &acc_)) done_ = Value::error(Err::Ovf);
        } else if (!seen_ || (func_ == Func::Min ? v.num < acc_ : v.num > acc_)) {
            acc_ = v.num;
        }
        seen_ = true;
    }

    Value result() const {
        if (done_) return *done_;
        return Value::integer(func_ == Func::Count ? count_ : acc_);
    }

private:
    Func func_;
    int64_t acc_ = 0;
    int64_t count_ = 0;
    bool seen_ = false;
    std::optional<Value> done_;
};

}  // namespace

std::vector<int> dependencies(const Expr& e) {
    std::vector<int> out;
    collect(e, out);
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

void Engine::refresh() {
    if (seen_version_ == store_.version()) return;
    seen_version_ = store_.version();
    on_cycle_ = find_cycle_cells(store_);
    done_.assign(kCellCount, 0);
    memo_.assign(kCellCount, Value{});
}

std::string Engine::display(CellRef ref) {
    refresh();
    int idx = ref.index();
    if (store_.at(idx).kind == CellKind::Empty) return "";
    const Value& v = cell(idx);
    switch (v.kind) {
        case Value::Kind::Int: return std::to_string(v.num);
        case Value::Kind::Text: return v.text;
        default: return kErrNames[static_cast<int>(v.err)];
    }
}

const Value& Engine::cell(int index) {
    auto i = static_cast<size_t>(index);
    if (done_[i]) return memo_[i];
    const Cell& c = store_.at(index);
    Value v;
    switch (c.kind) {
        case CellKind::Empty: v = Value::integer(0); break;
        case CellKind::Int: v = Value::integer(c.num); break;
        case CellKind::Text: v = Value::make_text(c.text); break;
        // Cycle cells never evaluate their formula, so recursion only walks acyclic paths.
        case CellKind::Formula: v = on_cycle_[i] ? Value::error(Err::Cycle) : eval(*c.formula); break;
    }
    memo_[i] = std::move(v);
    done_[i] = 1;
    return memo_[i];
}

Value Engine::eval(const Expr& e) {
    switch (e.kind) {
        case ExprKind::Num: return Value::integer(e.num);
        case ExprKind::Ref: return e.ref ? cell(e.ref->index()) : Value::error(Err::Ref);
        case ExprKind::Range: return Value::error(Err::Value);  // the parser only builds it inside calls
        case ExprKind::Neg: {
            Value v = eval(*e.kids[0]);
            if (v.kind == Value::Kind::Error) return v;
            if (v.kind == Value::Kind::Text) return Value::error(Err::Value);
            return v.num == INT64_MIN ? Value::error(Err::Ovf) : Value::integer(-v.num);
        }
        case ExprKind::Binary:
        case ExprKind::Compare: {
            // Both sides are evaluated first so the error rules see left before right.
            Value l = eval(*e.kids[0]);
            Value r = eval(*e.kids[1]);
            return e.kind == ExprKind::Binary ? arithmetic(e.op, l, r) : compare(e.op, l, r);
        }
        case ExprKind::Call: return eval_call(e);
    }
    return Value::error(Err::Value);
}

Value Engine::eval_if(const Expr& e) {
    Value c = eval(*e.kids[0]);
    if (c.kind == Value::Kind::Error) return c;
    if (c.kind == Value::Kind::Text) return Value::error(Err::Value);
    return eval(*e.kids[c.num != 0 ? 1 : 2]);
}

Value Engine::eval_call(const Expr& e) {
    if (e.func == Func::If) return eval_if(e);
    Aggregate agg(e.func);
    for (const auto& arg : e.kids) {
        if (agg.finished()) break;
        if (arg->kind != ExprKind::Range) {
            agg.feed(eval(*arg));
        } else if (!arg->range) {
            agg.feed(Value::error(Err::Ref));
        } else {
            const Range& r = *arg->range;
            for (int row = r.lo.row; row <= r.hi.row && !agg.finished(); ++row) {
                for (int col = r.lo.col; col <= r.hi.col; ++col) {
                    int idx = row * kCols + col;
                    if (store_.at(idx).kind != CellKind::Empty) agg.feed(cell(idx));
                }
            }
        }
    }
    return agg.result();
}
