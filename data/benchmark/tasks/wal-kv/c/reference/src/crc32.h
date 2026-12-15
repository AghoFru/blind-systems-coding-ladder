#ifndef CRC32_H
#define CRC32_H
#include <stddef.h>
#include <stdint.h>

/* CRC-32 (IEEE 802.3, reflected) of a byte range. */
uint32_t crc32_compute(const unsigned char *data, size_t len);

#endif
