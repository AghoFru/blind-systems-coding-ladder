#include "store.h"

#include <stdlib.h>
#include <string.h>

static unsigned char *dup_bytes(const unsigned char *p, size_t n) {
    unsigned char *r = malloc(n ? n : 1);
    if (!r) {
        abort();
    }
    if (n > 0) {
        memcpy(r, p, n);
    }
    return r;
}

static int cmp_bytes(const unsigned char *a, size_t al, const unsigned char *b, size_t bl) {
    size_t n = al < bl ? al : bl;
    int c = n ? memcmp(a, b, n) : 0;
    if (c != 0) {
        return c;
    }
    return (al > bl) - (al < bl);
}

void map_init(Map *m) {
    m->items = NULL;
    m->count = 0;
    m->cap = 0;
}

static void entry_free(Entry *e) {
    free(e->key);
    free(e->val);
}

void map_free(Map *m) {
    for (size_t i = 0; i < m->count; i++) {
        entry_free(&m->items[i]);
    }
    free(m->items);
    map_init(m);
}

/* Returns the index of the first entry whose key is not less than k. */
static size_t lower_bound(const Map *m, const unsigned char *k, size_t kl) {
    size_t lo = 0;
    size_t hi = m->count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (cmp_bytes(m->items[mid].key, m->items[mid].klen, k, kl) < 0) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

const Entry *map_find(const Map *m, const unsigned char *k, size_t kl) {
    size_t i = lower_bound(m, k, kl);
    if (i < m->count && cmp_bytes(m->items[i].key, m->items[i].klen, k, kl) == 0) {
        return &m->items[i];
    }
    return NULL;
}

void map_set(Map *m, const unsigned char *k, size_t kl, const unsigned char *v, size_t vl) {
    size_t i = lower_bound(m, k, kl);
    if (i < m->count && cmp_bytes(m->items[i].key, m->items[i].klen, k, kl) == 0) {
        free(m->items[i].val);
        m->items[i].val = dup_bytes(v, vl);
        m->items[i].vlen = vl;
        return;
    }
    if (m->count == m->cap) {
        size_t cap = m->cap ? m->cap * 2 : 8;
        Entry *ni = realloc(m->items, cap * sizeof(Entry));
        if (!ni) {
            abort();
        }
        m->items = ni;
        m->cap = cap;
    }
    memmove(m->items + i + 1, m->items + i, (m->count - i) * sizeof(Entry));
    m->items[i].key = dup_bytes(k, kl);
    m->items[i].klen = kl;
    m->items[i].val = dup_bytes(v, vl);
    m->items[i].vlen = vl;
    m->count++;
}

void map_erase(Map *m, const unsigned char *k, size_t kl) {
    size_t i = lower_bound(m, k, kl);
    if (i < m->count && cmp_bytes(m->items[i].key, m->items[i].klen, k, kl) == 0) {
        entry_free(&m->items[i]);
        memmove(m->items + i, m->items + i + 1, (m->count - i - 1) * sizeof(Entry));
        m->count--;
    }
}

void map_clone(Map *dst, const Map *src) {
    map_init(dst);
    for (size_t i = 0; i < src->count; i++) {
        const Entry *e = &src->items[i];
        map_set(dst, e->key, e->klen, e->val, e->vlen);
    }
}

void db_init(Db *db) {
    map_init(&db->committed);
    map_init(&db->view);
    db->active = 0;
}

void db_free(Db *db) {
    map_free(&db->committed);
    map_free(&db->view);
    db->active = 0;
}

void db_begin(Db *db) {
    map_clone(&db->view, &db->committed);
    db->active = 1;
}

void db_commit(Db *db) {
    map_free(&db->committed);
    db->committed = db->view;
    map_init(&db->view);
    db->active = 0;
}

void db_abort(Db *db) {
    map_free(&db->view);
    db->active = 0;
}

const Map *db_visible(const Db *db) {
    return db->active ? &db->view : &db->committed;
}

void db_put(Db *db, const unsigned char *k, size_t kl, const unsigned char *v, size_t vl) {
    map_set(db->active ? &db->view : &db->committed, k, kl, v, vl);
}

void db_del(Db *db, const unsigned char *k, size_t kl) {
    map_erase(db->active ? &db->view : &db->committed, k, kl);
}
