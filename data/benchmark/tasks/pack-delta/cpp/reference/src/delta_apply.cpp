#include "delta_apply.hpp"

#include "delta_format.hpp"

static Status check_copy(const DeltaOp &op, size_t src_len) {
    if (static_cast<uint64_t>(op.offset) + op.size > src_len) {
        return Status::CopyRange;
    }
    return Status::Ok;
}

Status delta_apply(const uint8_t *src, size_t src_len, const uint8_t *delta, size_t delta_len,
                   Bytes &out) {
    out.clear();
    Reader r(delta, delta_len);
    DeltaHeader hdr;
    Status st = delta_read_header(r, hdr);
    if (st != Status::Ok) {
        return st;
    }
    if (hdr.src_size != src_len) {
        return Status::SrcSize;
    }
    if (hdr.dst_size > MAX_BUFFER_BYTES) {
        return Status::TooLarge;
    }
    out.reserve(hdr.dst_size);
    while (r.remaining() > 0) {
        DeltaOp op;
        st = delta_read_op(r, op);
        if (st != Status::Ok) {
            return st;
        }
        if (out.size() + op.size > hdr.dst_size) {
            return Status::OutOverflow;
        }
        if (op.kind == OpKind::Copy) {
            st = check_copy(op, src_len);
            if (st != Status::Ok) {
                return st;
            }
            bytes_append(out, src + op.offset, op.size);
        } else {
            bytes_append(out, op.literal, op.size);
        }
    }
    if (out.size() != hdr.dst_size) {
        return Status::DstSize;
    }
    return Status::Ok;
}

Status delta_list_ops(const uint8_t *delta, size_t delta_len, std::string &out) {
    Reader r(delta, delta_len);
    DeltaHeader hdr;
    Status st = delta_read_header(r, hdr);
    if (st != Status::Ok) {
        return st;
    }
    out += "header src=" + std::to_string(hdr.src_size) + " dst=" + std::to_string(hdr.dst_size) +
           "\n";
    while (r.remaining() > 0) {
        DeltaOp op;
        st = delta_read_op(r, op);
        if (st != Status::Ok) {
            return st;
        }
        if (op.kind == OpKind::Copy) {
            out += "copy off=" + std::to_string(op.offset) + " size=" + std::to_string(op.size) +
                   "\n";
        } else {
            out += "insert len=" + std::to_string(op.size) + "\n";
        }
    }
    return Status::Ok;
}
