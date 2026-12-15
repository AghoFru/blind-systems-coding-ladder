#ifndef DELTA_FORMAT_H
#define DELTA_FORMAT_H

#include "bytes.h"

#define OP_COPY_FLAG 0x80
#define COPY_OFFSET_BYTES 4
#define COPY_SIZE_BYTES 3
#define COPY_SIZE_BITS 16
#define COPY_MAX_SIZE 0x10000u
#define COPY_ZERO_SIZE (1u << (COPY_SIZE_BITS - 1))
#define INSERT_MAX 127

typedef enum { OP_COPY, OP_INSERT } OpKind;

typedef struct {
    OpKind kind;
    uint32_t offset;
    uint32_t size;
    const uint8_t *literal;
} DeltaOp;

typedef struct {
    uint32_t src_size;
    uint32_t dst_size;
} DeltaHeader;

void delta_write_header(Buf *out, DeltaHeader hdr);
Status delta_read_header(Reader *r, DeltaHeader *hdr);
/* Appends one copy op. A size of COPY_MAX_SIZE is written with no size bytes. */
void delta_write_copy(Buf *out, uint32_t offset, uint32_t size);
/* Appends insert ops for n literal bytes, in chunks of at most INSERT_MAX. */
void delta_write_insert(Buf *out, const uint8_t *data, size_t n);
Status delta_read_op(Reader *r, DeltaOp *op);

#endif
