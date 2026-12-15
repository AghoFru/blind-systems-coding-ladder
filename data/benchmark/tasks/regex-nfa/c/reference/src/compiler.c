#include "compiler.h"

#include <stdlib.h>
#include <string.h>

#define MAX_INSTS 2000000

static int emit(Prog *p, OpCode op, int x, int y, const ByteSet *set) {
    if (p->count >= MAX_INSTS) return -1;
    if (p->count == p->cap) {
        size_t ncap = p->cap ? p->cap * 2 : 32;
        Inst *n = realloc(p->insts, ncap * sizeof *n);
        if (!n) abort();
        p->insts = n;
        p->cap = ncap;
    }
    Inst in = {op, x, y, set};
    p->insts[p->count] = in;
    return (int)p->count++;
}

static int gen(Prog *p, const Node *n);

static int here(const Prog *p) { return (int)p->count; }

static int gen_star(Prog *p, const Node *body) {
    int split = emit(p, I_SPLIT, 0, 0, NULL);
    if (split < 0) return -1;
    p->insts[split].x = here(p);
    if (gen(p, body) != 0) return -1;
    if (emit(p, I_JMP, split, 0, NULL) < 0) return -1;
    p->insts[split].y = here(p);
    return 0;
}

static int gen_plus(Prog *p, const Node *body) {
    int top = here(p);
    if (gen(p, body) != 0) return -1;
    int split = emit(p, I_SPLIT, top, 0, NULL);
    if (split < 0) return -1;
    p->insts[split].y = here(p);
    return 0;
}

/* body{0,k}: k nested optional copies that all leave through the same exit. */
static int gen_optional_chain(Prog *p, const Node *body, int k) {
    if (k == 0) return 0;
    int *splits = malloc((size_t)k * sizeof *splits);
    if (!splits) abort();
    int rc = 0;
    int used = 0;
    for (int i = 0; i < k && rc == 0; i++) {
        int s = emit(p, I_SPLIT, 0, 0, NULL);
        if (s < 0) {
            rc = -1;
            break;
        }
        splits[used++] = s;
        p->insts[s].x = here(p);
        rc = gen(p, body);
    }
    for (int i = 0; i < used; i++) p->insts[splits[i]].y = here(p);
    free(splits);
    return rc;
}

static int gen_repeat(Prog *p, const Node *n) {
    const Node *body = n->a;
    int min = n->min;
    if (n->max < 0) {
        if (min == 0) return gen_star(p, body);
        for (int i = 0; i < min - 1; i++) {
            if (gen(p, body) != 0) return -1;
        }
        return gen_plus(p, body);
    }
    for (int i = 0; i < min; i++) {
        if (gen(p, body) != 0) return -1;
    }
    return gen_optional_chain(p, body, n->max - min);
}

static int gen_alt(Prog *p, const Node *n) {
    int split = emit(p, I_SPLIT, 0, 0, NULL);
    if (split < 0) return -1;
    p->insts[split].x = here(p);
    if (gen(p, n->a) != 0) return -1;
    int jmp = emit(p, I_JMP, 0, 0, NULL);
    if (jmp < 0) return -1;
    p->insts[split].y = here(p);
    if (gen(p, n->b) != 0) return -1;
    p->insts[jmp].x = here(p);
    return 0;
}

static int gen(Prog *p, const Node *n) {
    switch (n->kind) {
        case N_EMPTY: return 0;
        case N_SET: return emit(p, I_SET, 0, 0, &n->set) < 0 ? -1 : 0;
        case N_BOL: return emit(p, I_BOL, 0, 0, NULL) < 0 ? -1 : 0;
        case N_EOL: return emit(p, I_EOL, 0, 0, NULL) < 0 ? -1 : 0;
        case N_CAT: return gen(p, n->a) != 0 ? -1 : gen(p, n->b);
        case N_ALT: return gen_alt(p, n);
        case N_REPEAT: return gen_repeat(p, n);
    }
    return -1;
}

int compile_regex(const Node *root, Prog *prog) {
    memset(prog, 0, sizeof *prog);
    if (gen(prog, root) != 0 || emit(prog, I_MATCH, 0, 0, NULL) < 0) {
        prog_free(prog);
        return -1;
    }
    return 0;
}

void prog_free(Prog *prog) {
    free(prog->insts);
    memset(prog, 0, sizeof *prog);
}
