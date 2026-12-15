#include "resolver.hpp"

#include <array>
#include <utility>

#include "delta_apply.hpp"

int resolve_depth(const Pack &p, int idx) {
    int depth = 0;
    while (p.objs[static_cast<size_t>(idx)].kind == ObjKind::Delta) {
        depth++;
        idx = p.objs[static_cast<size_t>(idx)].base;
    }
    return depth;
}

Status resolve_object(const Pack &p, int idx, Bytes &out) {
    std::array<int, MAX_CHAIN_DEPTH + 1> chain{};
    int n = 0;
    int cur = idx;
    while (p.objs[static_cast<size_t>(cur)].kind == ObjKind::Delta) {
        if (n >= MAX_CHAIN_DEPTH) {
            return Status::TooDeep;
        }
        chain[static_cast<size_t>(n++)] = cur;
        cur = p.objs[static_cast<size_t>(cur)].base;
    }
    Bytes acc = p.objs[static_cast<size_t>(cur)].payload;
    Bytes next;
    for (int k = n - 1; k >= 0; k--) {
        const Bytes &delta = p.objs[static_cast<size_t>(chain[static_cast<size_t>(k)])].payload;
        Status st = delta_apply(acc.data(), acc.size(), delta.data(), delta.size(), next);
        if (st != Status::Ok) {
            return st;
        }
        std::swap(acc, next);
    }
    out = std::move(acc);
    return Status::Ok;
}

Status resolve_verify(const Pack &p, int &bad_idx) {
    Bytes scratch;
    for (size_t i = 0; i < p.objs.size(); i++) {
        Status st = resolve_object(p, static_cast<int>(i), scratch);
        if (st == Status::Ok && scratch.size() != p.objs[i].size) {
            st = Status::DstSize;
        }
        if (st != Status::Ok) {
            bad_idx = static_cast<int>(i);
            return st;
        }
    }
    return Status::Ok;
}
