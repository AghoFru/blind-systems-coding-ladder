#ifndef HEX_H
#define HEX_H

#include "bytes.h"

/* Decodes a hex string. The token "-" stands for empty data. */
Status hex_decode(const char *s, size_t n, Buf *out);
/* Appends lowercase hex of data to out. Empty data becomes "-". */
void hex_encode(const uint8_t *data, size_t n, Buf *out);

#endif
