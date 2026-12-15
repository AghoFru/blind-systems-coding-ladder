#include "delta_format.h"

#include "varint.h"

void delta_write_header(Buf *out, DeltaHeader hdr) {
    varint_encode(out, hdr.src_size);
    varint_encode(out, hdr.dst_size);
}

Status delta_read_header(Reader *r, DeltaHeader *hdr) {
    Status st = varint_decode(r, &hdr->src_size);
    if (st != ST_OK) {
        return st;
    }
    return varint_decode(r, &hdr->dst_size);
}

void delta_write_copy(Buf *out, uint32_t offset, uint32_t size) {
    size_t cmd_pos = out->len;
    uint8_t cmd = OP_COPY_FLAG;
    buf_push(out, 0);
    for (int i = 0; i < COPY_OFFSET_BYTES; i++) {
        uint8_t byte = (uint8_t)(offset >> (8 * i));
        if (byte != 0) {
            cmd |= (uint8_t)(1u << i);
            buf_push(out, byte);
        }
    }
    if (size != COPY_MAX_SIZE) {
        for (int i = 0; i < COPY_SIZE_BYTES; i++) {
            uint8_t byte = (uint8_t)(size >> (8 * i));
            if (byte != 0) {
                cmd |= (uint8_t)(0x10u << i);
                buf_push(out, byte);
            }
        }
    }
    out->data[cmd_pos] = cmd;
}

void delta_write_insert(Buf *out, const uint8_t *data, size_t n) {
    while (n > 0) {
        size_t chunk = n > INSERT_MAX ? INSERT_MAX : n;
        buf_push(out, (uint8_t)chunk);
        buf_append(out, data, chunk);
        data += chunk;
        n -= chunk;
    }
}

static Status read_copy(Reader *r, uint8_t cmd, DeltaOp *op) {
    uint32_t offset = 0;
    uint32_t size = 0;
    for (int i = 0; i < COPY_OFFSET_BYTES; i++) {
        if (cmd & (1u << i)) {
            uint8_t byte;
            Status st = reader_u8(r, &byte);
            if (st != ST_OK) {
                return st;
            }
            offset |= (uint32_t)byte << (8 * i);
        }
    }
    for (int i = 0; i < COPY_SIZE_BYTES; i++) {
        if (cmd & (0x10u << i)) {
            uint8_t byte;
            Status st = reader_u8(r, &byte);
            if (st != ST_OK) {
                return st;
            }
            size |= (uint32_t)byte << (8 * i);
        }
    }
    if (size == 0) {
        size = COPY_ZERO_SIZE;
    }
    op->kind = OP_COPY;
    op->offset = offset;
    op->size = size;
    op->literal = NULL;
    return ST_OK;
}

Status delta_read_op(Reader *r, DeltaOp *op) {
    uint8_t cmd;
    Status st = reader_u8(r, &cmd);
    if (st != ST_OK) {
        return st;
    }
    if (cmd & OP_COPY_FLAG) {
        return read_copy(r, cmd, op);
    }
    if (cmd == 0) {
        return ST_BAD_OPCODE;
    }
    st = reader_take(r, cmd, &op->literal);
    if (st != ST_OK) {
        return st;
    }
    op->kind = OP_INSERT;
    op->offset = 0;
    op->size = cmd;
    return ST_OK;
}
