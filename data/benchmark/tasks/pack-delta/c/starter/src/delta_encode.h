#ifndef DELTA_ENCODE_H
#define DELTA_ENCODE_H

#include "bytes.h"

#define BLOCK_SIZE 16
#define HASH_BUCKETS 4096
#define MAX_CHAIN 16

/* Builds a delta that turns src into dst. The output is deterministic. */
Status delta_encode(const uint8_t *src, size_t src_len, const uint8_t *dst, size_t dst_len,
                    Buf *out);

#endif
