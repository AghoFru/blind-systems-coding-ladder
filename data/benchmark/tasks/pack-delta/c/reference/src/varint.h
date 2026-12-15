#ifndef VARINT_H
#define VARINT_H

#include "bytes.h"

#define VARINT_MAX_BYTES 5

/* LEB128: seven bits per byte, least significant group first, 0x80 continues. */
void varint_encode(Buf *out, uint32_t value);
Status varint_decode(Reader *r, uint32_t *value);

#endif
