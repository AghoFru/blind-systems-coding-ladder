#ifndef STORE_H
#define STORE_H

#include "bytes.h"

#define MAX_NAMES 64
#define MAX_NAME_LEN 32

typedef struct {
    char name[MAX_NAME_LEN + 1];
    Buf data;
} Slot;

typedef struct {
    Slot slots[MAX_NAMES];
    size_t count;
} Store;

void store_init(Store *s);
void store_free(Store *s);
/* Returns the buffer for name, or NULL. */
const Buf *store_get(const Store *s, const char *name);
/* Creates or replaces the buffer for name. */
Status store_put(Store *s, const char *name, const uint8_t *data, size_t len);
/* Fills len bytes from xorshift32 seeded with seed (0 is treated as 1). Each step is
 * x ^= x << 13; x ^= x >> 17; x ^= x << 5 and the byte is (x >> 8) & 0xff. */
Status store_gen(Store *s, const char *name, uint32_t len, uint32_t seed);

#endif
