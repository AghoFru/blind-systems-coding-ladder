#ifndef CHECKSUM_H
#define CHECKSUM_H

#include <stddef.h>
#include <stdint.h>

uint32_t adler32(const uint8_t *data, size_t n);
uint32_t crc32(const uint8_t *data, size_t n);
/* Hash used by the delta encoder to index fixed-size blocks. */
uint32_t block_hash(const uint8_t *data, size_t n);

#endif
