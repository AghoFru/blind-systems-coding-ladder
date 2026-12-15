#include "eval.h"

#include <stdlib.h>
#include <string.h>

/* ---- dependency graph and cycle detection (Tarjan) ---- */

typedef struct {
    const Store *store;
    int *edges[SHEET_CELLS];
    size_t degree[SHEET_CELLS];
    size_t cap[SHEET_CELLS];
    int seen_by[SHEET_CELLS]; /* last owner that added the target: dedupes edges */
    int owner;
} Graph;

static void add_edge(Graph *g, int to) {
    if (g->store->cells[to].kind != C_FORMULA || g->seen_by[to] == g->owner) return;
    g->seen_by[to] = g->owner;
    int from = g->owner - 1;
    if (g->degree[from] == g->cap[from]) {
        g->cap[from] = g->cap[from] ? g->cap[from] * 2 : 8;
        g->edges[from] = realloc(g->edges[from], g->cap[from] * sizeof(int));
        if (!g->edges[from]) abort();
    }
    g->edges[from][g->degree[from]++] = to;
}

static void collect(Graph *g, const Node *n) {
    if (!n) return;
    if (n->kind == N_REF && n->ok) {
        add_edge(g, ref_index(n->lo));
    } else if (n->kind == N_RANGE && n->ok) {
        Rect q = rect_of(n->lo, n->hi);
        for (int r = q.r0; r <= q.r1; r++) {
            for (int c = q.c0; c <= q.c1; c++) add_edge(g, r * SHEET_COLS + c);
        }
    }
    collect(g, n->lhs);
    collect(g, n->rhs);
    for (size_t i = 0; i < n->nargs; i++) collect(g, n->args[i]);
}

typedef struct {
    const Graph *g;
    Eval *ev;
    int index[SHEET_CELLS], low[SHEET_CELLS];
    unsigned char on_stack[SHEET_CELLS];
    int stack[SHEET_CELLS];
    int top, counter;
} Tarjan;

static void strongconnect(Tarjan *t, int v) {
    t->index[v] = t->low[v] = ++t->counter;
    t->stack[t->top++] = v;
    t->on_stack[v] = 1;
    bool self_loop = false;
    for (size_t i = 0; i < t->g->degree[v]; i++) {
        int w = t->g->edges[v][i];
        if (w == v) self_loop = true;
        if (!t->index[w]) {
            strongconnect(t, w);
            if (t->low[w] < t->low[v]) t->low[v] = t->low[w];
        } else if (t->on_stack[w] && t->index[w] < t->low[v]) {
            t->low[v] = t->index[w];
        }
    }
    if (t->low[v] != t->index[v]) return;
    int size = 0, w;
    int start = t->top;
    do {
        w = t->stack[--start];
        size++;
    } while (w != v);
    for (int i = start; i < t->top; i++) {
        t->on_stack[t->stack[i]] = 0;
        if (size > 1 || self_loop) t->ev->cyclic[t->stack[i]] = 1;
    }
    t->top = start;
}

void eval_prepare(Eval *ev, const Store *store) {
    memset(ev->done, 0, sizeof ev->done);
    memset(ev->cyclic, 0, sizeof ev->cyclic);
    ev->store = store;
    Graph *g = calloc(1, sizeof *g);
    Tarjan *t = calloc(1, sizeof *t);
    if (!g || !t) abort();
    g->store = store;
    for (int i = 0; i < SHEET_CELLS; i++) {
        if (store->cells[i].kind != C_FORMULA) continue;
        g->owner = i + 1;
        collect(g, store->cells[i].formula);
    }
    t->g = g;
    t->ev = ev;
    for (int i = 0; i < SHEET_CELLS; i++) {
        if (store->cells[i].kind == C_FORMULA && !t->index[i]) strongconnect(t, i);
    }
    for (int i = 0; i < SHEET_CELLS; i++) free(g->edges[i]);
    free(g);
    free(t);
}

/* ---- evaluation ---- */

static Value eval_node(Eval *ev, const Node *n);

Value eval_cell(Eval *ev, int idx) {
    const Cell *c = &ev->store->cells[idx];
    switch (c->kind) {
    case C_EMPTY: return value_empty();
    case C_INT: return value_int(c->num);
    case C_TEXT: return value_text(c->text, c->len);
    case C_FORMULA: break;
    }
    if (ev->done[idx]) return ev->memo[idx];
    Value v = ev->cyclic[idx] ? value_err(E_CYCLE) : eval_node(ev, c->formula);
    ev->memo[idx] = v;
    ev->done[idx] = 1;
    return v;
}

static Value scalar_ref(Eval *ev, const Node *n) {
    if (!n->ok) return value_err(E_REF);
    Value v = eval_cell(ev, ref_index(n->lo));
    return v.kind == V_EMPTY ? value_int(0) : v;
}

static Value arith(TokKind op, int64_t l, int64_t r) {
    int64_t out;
    bool ovf = false;
    switch (op) {
    case TOK_PLUS: ovf = __builtin_add_overflow(l, r, &out); break;
    case TOK_MINUS: ovf = __builtin_sub_overflow(l, r, &out); break;
    case TOK_STAR: ovf = __builtin_mul_overflow(l, r, &out); break;
    default:
        if (r == 0) return value_err(E_DIV0);
        if (l == INT64_MIN && r == -1) return value_err(E_OVF);
        out = l / r;
        break;
    }
    return ovf ? value_err(E_OVF) : value_int(out);
}

static int compare_text(const Value *l, const Value *r) {
    size_t m = l->len < r->len ? l->len : r->len;
    int c = m ? memcmp(l->text, r->text, m) : 0;
    if (c) return c;
    return l->len < r->len ? -1 : l->len > r->len;
}

static Value compare(TokKind op, const Value *l, const Value *r) {
    int c;
    if (l->kind != r->kind) return value_err(E_VALUE);
    if (l->kind == V_TEXT) c = compare_text(l, r);
    else c = l->num < r->num ? -1 : l->num > r->num;
    /* Bits: 1 less, 2 equal, 4 greater. Rows follow TOK_EQ..TOK_GE. */
    static const int accept[] = {2, 5, 1, 3, 4, 6};
    return value_int((accept[op - TOK_EQ] & (c < 0 ? 1 : c == 0 ? 2 : 4)) != 0);
}

/* Running state of SUM, MIN, MAX, COUNT over items taken in order. */
typedef struct {
    Func fn;
    int64_t acc, count;
    bool have, stop;
    Value out;
} Acc;

static void acc_item(Acc *a, Value v) {
    if (a->stop) return;
    if (v.kind == V_ERR) {
        a->out = v;
        a->stop = true;
    } else if (v.kind == V_TEXT) {
        if (a->fn != F_COUNT) {
            a->out = value_err(E_VALUE);
            a->stop = true;
        }
    } else if (v.kind == V_INT) {
        a->count++;
        if (a->fn == F_SUM) {
            if (__builtin_add_overflow(a->acc, v.num, &a->acc)) {
                a->out = value_err(E_OVF);
                a->stop = true;
            }
        } else if (a->fn == F_MIN && (!a->have || v.num < a->acc)) {
            a->acc = v.num;
        } else if (a->fn == F_MAX && (!a->have || v.num > a->acc)) {
            a->acc = v.num;
        }
        a->have = true;
    }
}

static void acc_range(Eval *ev, Acc *a, const Node *n) {
    if (!n->ok) {
        acc_item(a, value_err(E_REF));
        return;
    }
    Rect q = rect_of(n->lo, n->hi);
    for (int r = q.r0; r <= q.r1 && !a->stop; r++) {
        for (int c = q.c0; c <= q.c1 && !a->stop; c++) {
            Value v = eval_cell(ev, r * SHEET_COLS + c);
            if (v.kind != V_EMPTY) acc_item(a, v);
        }
    }
}

static Value eval_aggregate(Eval *ev, const Node *n) {
    Acc a = {.fn = n->fn};
    for (size_t i = 0; i < n->nargs && !a.stop; i++) {
        if (n->args[i]->kind == N_RANGE) acc_range(ev, &a, n->args[i]);
        else acc_item(&a, eval_node(ev, n->args[i]));
    }
    if (a.stop) return a.out;
    return value_int(n->fn == F_COUNT ? a.count : a.acc);
}

static Value eval_call(Eval *ev, const Node *n) {
    if (n->fn != F_IF) return eval_aggregate(ev, n);
    Value c = eval_node(ev, n->args[0]);
    if (c.kind == V_ERR) return c;
    if (c.kind == V_TEXT) return value_err(E_VALUE);
    return eval_node(ev, n->args[c.num != 0 ? 1 : 2]);
}

static Value eval_node(Eval *ev, const Node *n) {
    switch (n->kind) {
    case N_NUM: return value_int(n->num);
    case N_REF: return scalar_ref(ev, n);
    case N_RANGE: return value_err(E_VALUE); /* ranges are handled by the aggregate */
    case N_CALL: return eval_call(ev, n);
    case N_NEG: {
        Value v = eval_node(ev, n->lhs);
        if (v.kind == V_ERR) return v;
        if (v.kind == V_TEXT) return value_err(E_VALUE);
        return v.num == INT64_MIN ? value_err(E_OVF) : value_int(-v.num);
    }
    case N_BIN:
    case N_CMP: break;
    }
    Value l = eval_node(ev, n->lhs);
    Value r = eval_node(ev, n->rhs);
    if (l.kind == V_ERR) return l;
    if (r.kind == V_ERR) return r;
    if (n->kind == N_CMP) return compare(n->op, &l, &r);
    if (l.kind == V_TEXT || r.kind == V_TEXT) return value_err(E_VALUE);
    return arith(n->op, l.num, r.num);
}
