#include "compiler.hpp"

namespace {

constexpr std::size_t kMaxInsts = 2000000;

class Gen {
public:
    explicit Gen(Prog &p) : p_(p) {}

    bool run(const Node *root) {
        return gen(root) && emit(OpCode::Match, 0, 0, nullptr) >= 0;
    }

private:
    int emit(OpCode op, int x, int y, const ByteSet *set) {
        if (p_.size() >= kMaxInsts) return -1;
        Inst in;
        in.op = op;
        in.x = x;
        in.y = y;
        in.set = set;
        p_.push_back(in);
        return static_cast<int>(p_.size() - 1);
    }

    int here() const { return static_cast<int>(p_.size()); }

    bool gen_star(const Node *body) {
        int split = emit(OpCode::Split, 0, 0, nullptr);
        if (split < 0) return false;
        p_[static_cast<std::size_t>(split)].x = here();
        if (!gen(body)) return false;
        if (emit(OpCode::Jmp, split, 0, nullptr) < 0) return false;
        p_[static_cast<std::size_t>(split)].y = here();
        return true;
    }

    bool gen_plus(const Node *body) {
        int top = here();
        if (!gen(body)) return false;
        int split = emit(OpCode::Split, top, 0, nullptr);
        if (split < 0) return false;
        p_[static_cast<std::size_t>(split)].y = here();
        return true;
    }

    // body{0,k}: k nested optional copies that all leave through the same exit.
    bool gen_optional_chain(const Node *body, int k) {
        std::vector<int> splits;
        bool ok = true;
        for (int i = 0; i < k && ok; i++) {
            int s = emit(OpCode::Split, 0, 0, nullptr);
            if (s < 0) {
                ok = false;
                break;
            }
            splits.push_back(s);
            p_[static_cast<std::size_t>(s)].x = here();
            ok = gen(body);
        }
        for (int s : splits) p_[static_cast<std::size_t>(s)].y = here();
        return ok;
    }

    bool gen_repeat(const Node *n) {
        const Node *body = n->a;
        int min = n->min;
        if (n->max < 0) {
            if (min == 0) return gen_star(body);
            for (int i = 0; i < min - 1; i++) {
                if (!gen(body)) return false;
            }
            return gen_plus(body);
        }
        for (int i = 0; i < min; i++) {
            if (!gen(body)) return false;
        }
        return gen_optional_chain(body, n->max - min);
    }

    bool gen_alt(const Node *n) {
        int split = emit(OpCode::Split, 0, 0, nullptr);
        if (split < 0) return false;
        p_[static_cast<std::size_t>(split)].x = here();
        if (!gen(n->a)) return false;
        int jmp = emit(OpCode::Jmp, 0, 0, nullptr);
        if (jmp < 0) return false;
        p_[static_cast<std::size_t>(split)].y = here();
        if (!gen(n->b)) return false;
        p_[static_cast<std::size_t>(jmp)].x = here();
        return true;
    }

    bool gen(const Node *n) {
        switch (n->kind) {
            case NodeKind::Empty: return true;
            case NodeKind::Set: return emit(OpCode::Set, 0, 0, &n->set) >= 0;
            case NodeKind::Bol: return emit(OpCode::Bol, 0, 0, nullptr) >= 0;
            case NodeKind::Eol: return emit(OpCode::Eol, 0, 0, nullptr) >= 0;
            case NodeKind::Cat: return gen(n->a) && gen(n->b);
            case NodeKind::Alt: return gen_alt(n);
            case NodeKind::Repeat: return gen_repeat(n);
        }
        return false;
    }

    Prog &p_;
};

}  // namespace

bool compile_regex(const Node *root, Prog &prog) {
    prog.clear();
    Gen g(prog);
    if (!g.run(root)) {
        prog.clear();
        return false;
    }
    return true;
}
