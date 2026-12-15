#include "parser.hpp"

namespace {

class Parser {
public:
    Parser(std::string_view src, Ast &ast, ReError &err) : lx_(src), ast_(ast), err_(err) {}

    bool run() {
        if (!advance()) return false;
        Node *root = parse_alt();
        if (!root) return false;
        if (tok_.kind == TokKind::RParen) {
            fail("unmatched )", tok_.pos);
            return false;
        }
        ast_.root = root;
        return true;
    }

private:
    Node *new_node(NodeKind kind) {
        ast_.nodes.push_back(std::make_unique<Node>());
        Node *n = ast_.nodes.back().get();
        n->kind = kind;
        return n;
    }

    Node *fail(const char *reason, std::size_t pos) {
        err_.failed = true;
        err_.reason = reason;
        err_.pos = pos;
        return nullptr;
    }

    bool advance() { return lx_.next(tok_, err_); }

    static bool is_quant(TokKind k) {
        return k == TokKind::Star || k == TokKind::Plus || k == TokKind::Quest ||
               k == TokKind::Repeat;
    }

    Node *binary(NodeKind kind, Node *a, Node *b) {
        Node *n = new_node(kind);
        n->a = a;
        n->b = b;
        return n;
    }

    // The current token is a quantifier that applies to atom.
    Node *apply_quant(Node *atom) {
        Node *r = binary(NodeKind::Repeat, atom, nullptr);
        switch (tok_.kind) {
            case TokKind::Star:
                r->min = 0;
                r->max = -1;
                break;
            case TokKind::Plus:
                r->min = 1;
                r->max = -1;
                break;
            case TokKind::Quest:
                r->min = 0;
                r->max = 1;
                break;
            default:
                r->min = tok_.min;
                r->max = tok_.max;
                break;
        }
        if (!advance()) return nullptr;
        if (is_quant(tok_.kind)) return fail("nothing to repeat", tok_.pos);
        return r;
    }

    // Parses one atom and consumes it. Sets anchor for ^ and $.
    Node *parse_atom(bool &anchor) {
        anchor = false;
        Node *atom = nullptr;
        switch (tok_.kind) {
            case TokKind::Set:
                atom = new_node(NodeKind::Set);
                atom->set = tok_.set;
                return advance() ? atom : nullptr;
            case TokKind::Bol:
            case TokKind::Eol:
                anchor = true;
                atom = new_node(tok_.kind == TokKind::Bol ? NodeKind::Bol : NodeKind::Eol);
                return advance() ? atom : nullptr;
            case TokKind::LParen: {
                std::size_t open = tok_.pos;
                if (!advance()) return nullptr;
                atom = parse_alt();
                if (!atom) return nullptr;
                if (tok_.kind != TokKind::RParen) return fail("unmatched (", open);
                return advance() ? atom : nullptr;
            }
            default:
                return fail("nothing to repeat", tok_.pos);
        }
    }

    Node *parse_cat() {
        Node *left = nullptr;
        while (tok_.kind != TokKind::Pipe && tok_.kind != TokKind::RParen &&
               tok_.kind != TokKind::End) {
            bool anchor = false;
            Node *atom = parse_atom(anchor);
            if (!atom) return nullptr;
            if (is_quant(tok_.kind)) {
                if (anchor) return fail("nothing to repeat", tok_.pos);
                atom = apply_quant(atom);
                if (!atom) return nullptr;
            }
            left = left ? binary(NodeKind::Cat, left, atom) : atom;
        }
        return left ? left : new_node(NodeKind::Empty);
    }

    Node *parse_alt() {
        Node *left = parse_cat();
        while (left && tok_.kind == TokKind::Pipe) {
            if (!advance()) return nullptr;
            Node *right = parse_cat();
            if (!right) return nullptr;
            left = binary(NodeKind::Alt, left, right);
        }
        return left;
    }

    Lexer lx_;
    Token tok_;
    Ast &ast_;
    ReError &err_;
};

}  // namespace

bool parse_regex(std::string_view src, Ast &ast, ReError &err) {
    ast = Ast{};
    err = ReError{};
    Parser p(src, ast, err);
    return p.run();
}
