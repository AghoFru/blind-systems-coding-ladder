#ifndef DELTA_APPLY_H
#define DELTA_APPLY_H

#include "bytes.h"

/* Applies a delta to src and appends the result to out (cleared first). */
Status delta_apply(const uint8_t *src, size_t src_len, const uint8_t *delta, size_t delta_len,
                   Buf *out);
/* Writes a text listing of the header and ops, one per line. */
Status delta_list_ops(const uint8_t *delta, size_t delta_len, Buf *out);

#endif
