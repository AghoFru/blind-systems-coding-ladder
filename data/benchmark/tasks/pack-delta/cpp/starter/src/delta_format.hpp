#pragma once

#include "bytes.hpp"

constexpr uint8_t OP_COPY_FLAG = 0x80;
constexpr int COPY_OFFSET_BYTES = 4;
constexpr int COPY_SIZE_BYTES = 3;
constexpr int COPY_SIZE_BITS = 16;
constexpr uint32_t COPY_MAX_SIZE = 0x10000u;
constexpr uint32_t COPY_ZERO_SIZE = 1u << (COPY_SIZE_BITS - 1);
constexpr size_t INSERT_MAX = 127;

enum class OpKind { Copy, Insert };

struct DeltaOp {
    OpKind kind = OpKind::Copy;
    uint32_t offset = 0;
    uint32_t size = 0;
    const uint8_t *literal = nullptr;
};

struct DeltaHeader {
    uint32_t src_size = 0;
    uint32_t dst_size = 0;
};

void delta_write_header(Bytes &out, DeltaHeader hdr);
Status delta_read_header(Reader &r, DeltaHeader &hdr);
// Appends one copy op. A size of COPY_MAX_SIZE is written with no size bytes.
void delta_write_copy(Bytes &out, uint32_t offset, uint32_t size);
// Appends insert ops for n literal bytes, in chunks of at most INSERT_MAX.
void delta_write_insert(Bytes &out, const uint8_t *data, size_t n);
Status delta_read_op(Reader &r, DeltaOp &op);
