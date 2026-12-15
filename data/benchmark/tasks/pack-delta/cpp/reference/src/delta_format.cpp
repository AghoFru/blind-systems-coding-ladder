#include "delta_format.hpp"

#include "varint.hpp"

void delta_write_header(Bytes &out, DeltaHeader hdr) {
    varint_encode(out, hdr.src_size);
    varint_encode(out, hdr.dst_size);
}

Status delta_read_header(Reader &r, DeltaHeader &hdr) {
    Status st = varint_decode(r, hdr.src_size);
    if (st != Status::Ok) {
        return st;
    }
    return varint_decode(r, hdr.dst_size);
}

void delta_write_copy(Bytes &out, uint32_t offset, uint32_t size) {
    size_t cmd_pos = out.size();
    uint8_t cmd = OP_COPY_FLAG;
    out.push_back(0);
    for (int i = 0; i < COPY_OFFSET_BYTES; i++) {
        uint8_t byte = static_cast<uint8_t>(offset >> (8 * i));
        if (byte != 0) {
            cmd |= static_cast<uint8_t>(1u << i);
            out.push_back(byte);
        }
    }
    if (size != COPY_MAX_SIZE) {
        for (int i = 0; i < COPY_SIZE_BYTES; i++) {
            uint8_t byte = static_cast<uint8_t>(size >> (8 * i));
            if (byte != 0) {
                cmd |= static_cast<uint8_t>(0x10u << i);
                out.push_back(byte);
            }
        }
    }
    out[cmd_pos] = cmd;
}

void delta_write_insert(Bytes &out, const uint8_t *data, size_t n) {
    while (n > 0) {
        size_t chunk = n > INSERT_MAX ? INSERT_MAX : n;
        out.push_back(static_cast<uint8_t>(chunk));
        bytes_append(out, data, chunk);
        data += chunk;
        n -= chunk;
    }
}

static Status read_field(Reader &r, uint8_t cmd, unsigned flag0, int count, uint32_t &value) {
    value = 0;
    for (int i = 0; i < count; i++) {
        if (cmd & (flag0 << i)) {
            uint8_t byte;
            Status st = r.u8(byte);
            if (st != Status::Ok) {
                return st;
            }
            value |= static_cast<uint32_t>(byte) << (8 * i);
        }
    }
    return Status::Ok;
}

static Status read_copy(Reader &r, uint8_t cmd, DeltaOp &op) {
    uint32_t offset = 0;
    uint32_t size = 0;
    Status st = read_field(r, cmd, 0x01u, COPY_OFFSET_BYTES, offset);
    if (st != Status::Ok) {
        return st;
    }
    st = read_field(r, cmd, 0x10u, COPY_SIZE_BYTES, size);
    if (st != Status::Ok) {
        return st;
    }
    if (size == 0) {
        size = COPY_ZERO_SIZE;
    }
    op.kind = OpKind::Copy;
    op.offset = offset;
    op.size = size;
    op.literal = nullptr;
    return Status::Ok;
}

Status delta_read_op(Reader &r, DeltaOp &op) {
    uint8_t cmd;
    Status st = r.u8(cmd);
    if (st != Status::Ok) {
        return st;
    }
    if (cmd & OP_COPY_FLAG) {
        return read_copy(r, cmd, op);
    }
    if (cmd == 0) {
        return Status::BadOpcode;
    }
    st = r.take(cmd, op.literal);
    if (st != Status::Ok) {
        return st;
    }
    op.kind = OpKind::Insert;
    op.offset = 0;
    op.size = cmd;
    return Status::Ok;
}
