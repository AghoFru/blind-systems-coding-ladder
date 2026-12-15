#include "wal.h"

void wal_init(Wal *w) {
    buf_init(&w->bytes);
}

void wal_free(Wal *w) {
    buf_free(&w->bytes);
}

size_t wal_size(const Wal *w) {
    return w->bytes.len;
}

void wal_log_put(Wal *w, const unsigned char *k, size_t kl, const unsigned char *v, size_t vl) {
    rec_encode_put(&w->bytes, k, kl, v, vl);
}

void wal_log_del(Wal *w, const unsigned char *k, size_t kl) {
    rec_encode_del(&w->bytes, k, kl);
}

void wal_log_marker(Wal *w, int type) {
    rec_encode_marker(&w->bytes, type);
}

void wal_truncate(Wal *w, size_t n) {
    if (n < w->bytes.len) {
        w->bytes.len = n;
    }
}

int wal_flip(Wal *w, size_t off) {
    if (off >= w->bytes.len) {
        return 0;
    }
    w->bytes.data[off] ^= 0xFFu;
    return 1;
}

void wal_checkpoint(Wal *w, const Db *db) {
    Buf nb;
    buf_init(&nb);
    const Map *m = &db->committed;
    if (m->count > 0) {
        rec_encode_marker(&nb, REC_BEGIN);
        for (size_t i = 0; i < m->count; i++) {
            const Entry *e = &m->items[i];
            rec_encode_put(&nb, e->key, e->klen, e->val, e->vlen);
        }
        rec_encode_marker(&nb, REC_COMMIT);
    }
    buf_free(&w->bytes);
    w->bytes = nb;
}

/* Applies one valid record. Returns 0 if it does not fit the transaction state. */
static int apply(Db *db, const Rec *r) {
    switch (r->type) {
    case REC_PUT:
        db_put(db, r->key, r->klen, r->val, r->vlen);
        return 1;
    case REC_DEL:
        db_del(db, r->key, r->klen);
        return 1;
    case REC_BEGIN:
        if (db->active) {
            return 0;
        }
        db_begin(db);
        return 1;
    case REC_COMMIT:
        if (!db->active) {
            return 0;
        }
        db_commit(db);
        return 1;
    default:
        if (!db->active) {
            return 0;
        }
        db_abort(db);
        return 1;
    }
}

void wal_recover(Wal *w, Db *db) {
    db_free(db);
    db_init(db);
    size_t off = 0;
    size_t good = 0;
    Rec r;
    while (rec_decode(w->bytes.data, w->bytes.len, off, &r)) {
        if (!apply(db, &r)) {
            break;
        }
        off += r.size;
        if (!db->active) {
            good = off;
        }
    }
    if (db->active) {
        db_abort(db);
    }
    w->bytes.len = good;
}
