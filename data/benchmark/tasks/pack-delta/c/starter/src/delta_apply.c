#include "delta_apply.h"

#include <stdio.h>

#include "delta_format.h"

static Status check_copy(const DeltaOp *op, size_t src_len) {
    if ((uint64_t)op->offset + op->size > src_len) {
        return ST_COPY_RANGE;
    }
    return ST_OK;
}

Status delta_apply(const uint8_t *src, size_t src_len, const uint8_t *delta, size_t delta_len,
                   Buf *out) {
    buf_clear(out);
    Reader r;
    reader_init(&r, delta, delta_len);
    DeltaHeader hdr;
    Status st = delta_read_header(&r, &hdr);
    if (st != ST_OK) {
        return st;
    }
    if (hdr.src_size != src_len) {
        return ST_SRC_SIZE;
    }
    if (hdr.dst_size > MAX_BUFFER_BYTES) {
        return ST_TOO_LARGE;
    }
    buf_reserve(out, hdr.dst_size);
    while (reader_remaining(&r) > 0) {
        DeltaOp op;
        st = delta_read_op(&r, &op);
        if (st != ST_OK) {
            return st;
        }
        if (out->len + op.size > hdr.dst_size) {
            return ST_OUT_OVERFLOW;
        }
        if (op.kind == OP_COPY) {
            st = check_copy(&op, src_len);
            if (st != ST_OK) {
                return st;
            }
            buf_append(out, src + op.offset, op.size);
        } else {
            buf_append(out, op.literal, op.size);
        }
    }
    if (out->len != hdr.dst_size) {
        return ST_DST_SIZE;
    }
    return ST_OK;
}

Status delta_list_ops(const uint8_t *delta, size_t delta_len, Buf *out) {
    Reader r;
    reader_init(&r, delta, delta_len);
    DeltaHeader hdr;
    Status st = delta_read_header(&r, &hdr);
    if (st != ST_OK) {
        return st;
    }
    char line[96];
    snprintf(line, sizeof line, "header src=%u dst=%u\n", hdr.src_size, hdr.dst_size);
    buf_append_str(out, line);
    while (reader_remaining(&r) > 0) {
        DeltaOp op;
        st = delta_read_op(&r, &op);
        if (st != ST_OK) {
            return st;
        }
        if (op.kind == OP_COPY) {
            snprintf(line, sizeof line, "copy off=%u size=%u\n", op.offset, op.size);
        } else {
            snprintf(line, sizeof line, "insert len=%u\n", op.size);
        }
        buf_append_str(out, line);
    }
    return ST_OK;
}
