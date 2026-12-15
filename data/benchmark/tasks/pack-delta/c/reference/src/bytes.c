#include "bytes.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *status_str(Status st) {
    switch (st) {
    case ST_OK: return "ok";
    case ST_ODD_HEX: return "odd hex length";
    case ST_BAD_HEX: return "invalid hex digit";
    case ST_TRUNC_VARINT: return "truncated varint";
    case ST_VARINT_OVERFLOW: return "varint overflow";
    case ST_EOF: return "unexpected end of data";
    case ST_SRC_SIZE: return "source size mismatch";
    case ST_DST_SIZE: return "target size mismatch";
    case ST_COPY_RANGE: return "copy out of range";
    case ST_BAD_OPCODE: return "reserved opcode";
    case ST_OUT_OVERFLOW: return "output exceeds target size";
    case ST_DUP_ID: return "duplicate id";
    case ST_UNKNOWN_BASE: return "unknown base";
    case ST_UNKNOWN_ID: return "unknown id";
    case ST_TOO_DEEP: return "chain too deep";
    case ST_BASE_SIZE: return "base size mismatch";
    case ST_TOO_LARGE: return "too large";
    case ST_BAD_ARGS: return "bad arguments";
    case ST_UNKNOWN_CMD: return "unknown command";
    case ST_UNKNOWN_BUF: return "unknown buffer";
    case ST_BAD_NAME: return "bad name";
    }
    return "unknown status";
}

void buf_init(Buf *b) {
    b->data = NULL;
    b->len = 0;
    b->cap = 0;
}

void buf_free(Buf *b) {
    free(b->data);
    buf_init(b);
}

void buf_clear(Buf *b) {
    b->len = 0;
}

void buf_reserve(Buf *b, size_t extra) {
    size_t need = b->len + extra;
    if (need <= b->cap) {
        return;
    }
    size_t cap = b->cap ? b->cap : 64;
    while (cap < need) {
        cap *= 2;
    }
    uint8_t *p = realloc(b->data, cap);
    if (p == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(1);
    }
    b->data = p;
    b->cap = cap;
}

void buf_push(Buf *b, uint8_t byte) {
    buf_reserve(b, 1);
    b->data[b->len++] = byte;
}

void buf_append(Buf *b, const uint8_t *src, size_t n) {
    if (n == 0) {
        return;
    }
    buf_reserve(b, n);
    memcpy(b->data + b->len, src, n);
    b->len += n;
}

void buf_append_str(Buf *b, const char *s) {
    buf_append(b, (const uint8_t *)s, strlen(s));
}

void buf_assign(Buf *b, const uint8_t *src, size_t n) {
    buf_clear(b);
    buf_append(b, src, n);
}

void reader_init(Reader *r, const uint8_t *data, size_t len) {
    r->data = data;
    r->len = len;
    r->pos = 0;
}

size_t reader_remaining(const Reader *r) {
    return r->len - r->pos;
}

Status reader_u8(Reader *r, uint8_t *out) {
    if (r->pos >= r->len) {
        return ST_EOF;
    }
    *out = r->data[r->pos++];
    return ST_OK;
}

Status reader_take(Reader *r, size_t n, const uint8_t **out) {
    if (n > reader_remaining(r)) {
        return ST_EOF;
    }
    *out = r->data + r->pos;
    r->pos += n;
    return ST_OK;
}
