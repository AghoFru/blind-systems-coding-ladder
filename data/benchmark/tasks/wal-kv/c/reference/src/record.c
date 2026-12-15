#include "record.h"

#include <stdlib.h>
#include <string.h>

#include "crc32.h"

void buf_init(Buf *b) {
    b->data = NULL;
    b->len = 0;
    b->cap = 0;
}

void buf_free(Buf *b) {
    free(b->data);
    buf_init(b);
}

void buf_append(Buf *b, const unsigned char *p, size_t n) {
    if (b->len + n > b->cap) {
        size_t cap = b->cap ? b->cap : 64;
        while (cap < b->len + n) {
            cap *= 2;
        }
        unsigned char *nd = realloc(b->data, cap);
        if (!nd) {
            abort();
        }
        b->data = nd;
        b->cap = cap;
    }
    if (n > 0) {
        memcpy(b->data + b->len, p, n);
    }
    b->len += n;
}

static void put_u32(Buf *b, uint32_t v) {
    unsigned char x[4] = {(unsigned char)(v & 0xFFu), (unsigned char)((v >> 8) & 0xFFu),
                          (unsigned char)((v >> 16) & 0xFFu), (unsigned char)((v >> 24) & 0xFFu)};
    buf_append(b, x, 4);
}

static uint32_t get_u32(const unsigned char *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* Appends the crc of everything written to out since position start. */
static void seal(Buf *out, size_t start) {
    uint32_t c = crc32_compute(out->data + start, out->len - start);
    put_u32(out, c);
}

void rec_encode_put(Buf *out, const unsigned char *k, size_t kl, const unsigned char *v, size_t vl) {
    size_t start = out->len;
    unsigned char t = REC_PUT;
    buf_append(out, &t, 1);
    put_u32(out, (uint32_t)kl);
    put_u32(out, (uint32_t)vl);
    buf_append(out, k, kl);
    buf_append(out, v, vl);
    seal(out, start);
}

void rec_encode_del(Buf *out, const unsigned char *k, size_t kl) {
    size_t start = out->len;
    unsigned char t = REC_DEL;
    buf_append(out, &t, 1);
    put_u32(out, (uint32_t)kl);
    buf_append(out, k, kl);
    seal(out, start);
}

void rec_encode_marker(Buf *out, int type) {
    size_t start = out->len;
    unsigned char t = (unsigned char)type;
    buf_append(out, &t, 1);
    seal(out, start);
}

int rec_decode(const unsigned char *log, size_t len, size_t off, Rec *out) {
    if (off >= len) {
        return 0;
    }
    size_t rest = len - off;
    const unsigned char *p = log + off;
    int type = p[0];
    uint64_t size = 0;
    uint64_t klen = 0;
    uint64_t vlen = 0;
    if (type == REC_PUT) {
        if (rest < 9) {
            return 0;
        }
        klen = get_u32(p + 1);
        vlen = get_u32(p + 5);
        size = 13 + klen + vlen;
    } else if (type == REC_DEL) {
        if (rest < 5) {
            return 0;
        }
        klen = get_u32(p + 1);
        size = 9 + klen;
    } else if (type == REC_BEGIN || type == REC_COMMIT || type == REC_ABORT) {
        size = 5;
    } else {
        return 0;
    }
    if (size > rest) {
        return 0;
    }
    if (crc32_compute(p, (size_t)size - 4) != get_u32(p + size - 4)) {
        return 0;
    }
    out->type = type;
    out->size = (size_t)size;
    out->klen = (size_t)klen;
    out->vlen = (size_t)vlen;
    out->key = NULL;
    out->val = NULL;
    if (type == REC_PUT) {
        out->key = p + 9;
        out->val = p + 9 + klen;
    } else if (type == REC_DEL) {
        out->key = p + 5;
    }
    return 1;
}
