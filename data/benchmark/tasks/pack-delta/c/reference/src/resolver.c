#include "resolver.h"

#include "delta_apply.h"

int resolve_depth(const Pack *p, int idx) {
    int depth = 0;
    while (p->objs[idx].kind == OBJ_DELTA) {
        depth++;
        idx = p->objs[idx].base;
    }
    return depth;
}

Status resolve_object(const Pack *p, int idx, Buf *out) {
    int chain[MAX_CHAIN_DEPTH + 1];
    int n = 0;
    int cur = idx;
    while (p->objs[cur].kind == OBJ_DELTA) {
        if (n >= MAX_CHAIN_DEPTH) {
            return ST_TOO_DEEP;
        }
        chain[n++] = cur;
        cur = p->objs[cur].base;
    }
    Buf acc;
    Buf next;
    buf_init(&acc);
    buf_init(&next);
    buf_assign(&acc, p->objs[cur].payload.data, p->objs[cur].payload.len);
    Status st = ST_OK;
    for (int k = n - 1; k >= 0; k--) {
        const Buf *delta = &p->objs[chain[k]].payload;
        st = delta_apply(acc.data, acc.len, delta->data, delta->len, &next);
        if (st != ST_OK) {
            break;
        }
        Buf tmp = acc;
        acc = next;
        next = tmp;
    }
    if (st == ST_OK) {
        buf_assign(out, acc.data, acc.len);
    }
    buf_free(&acc);
    buf_free(&next);
    return st;
}

Status resolve_verify(const Pack *p, int *bad_idx) {
    Buf scratch;
    buf_init(&scratch);
    for (size_t i = 0; i < p->count; i++) {
        Status st = resolve_object(p, (int)i, &scratch);
        if (st == ST_OK && scratch.len != p->objs[i].size) {
            st = ST_DST_SIZE;
        }
        if (st != ST_OK) {
            *bad_idx = (int)i;
            buf_free(&scratch);
            return st;
        }
    }
    buf_free(&scratch);
    return ST_OK;
}
