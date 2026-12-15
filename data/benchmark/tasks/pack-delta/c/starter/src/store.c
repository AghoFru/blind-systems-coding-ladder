#include "store.h"

#include <stdlib.h>
#include <string.h>

void store_init(Store *s) {
    s->count = 0;
}

void store_free(Store *s) {
    for (size_t i = 0; i < s->count; i++) {
        buf_free(&s->slots[i].data);
    }
    s->count = 0;
}

static int name_ok(const char *name) {
    size_t n = strlen(name);
    if (n == 0 || n > MAX_NAME_LEN) {
        return 0;
    }
    for (size_t i = 0; i < n; i++) {
        char c = name[i];
        int ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                 c == '_' || c == '-';
        if (!ok) {
            return 0;
        }
    }
    return 1;
}

const Buf *store_get(const Store *s, const char *name) {
    for (size_t i = 0; i < s->count; i++) {
        if (strcmp(s->slots[i].name, name) == 0) {
            return &s->slots[i].data;
        }
    }
    return NULL;
}

static Slot *slot_for(Store *s, const char *name) {
    for (size_t i = 0; i < s->count; i++) {
        if (strcmp(s->slots[i].name, name) == 0) {
            return &s->slots[i];
        }
    }
    if (s->count >= MAX_NAMES) {
        return NULL;
    }
    Slot *slot = &s->slots[s->count++];
    strcpy(slot->name, name);
    buf_init(&slot->data);
    return slot;
}

Status store_put(Store *s, const char *name, const uint8_t *data, size_t len) {
    if (!name_ok(name)) {
        return ST_BAD_NAME;
    }
    if (len > MAX_BUFFER_BYTES) {
        return ST_TOO_LARGE;
    }
    Slot *slot = slot_for(s, name);
    if (slot == NULL) {
        return ST_TOO_LARGE;
    }
    buf_assign(&slot->data, data, len);
    return ST_OK;
}

Status store_gen(Store *s, const char *name, uint32_t len, uint32_t seed) {
    if (len > MAX_BUFFER_BYTES) {
        return ST_TOO_LARGE;
    }
    uint8_t *tmp = malloc(len ? len : 1);
    if (tmp == NULL) {
        exit(1);
    }
    uint32_t x = seed ? seed : 1;
    for (uint32_t i = 0; i < len; i++) {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        tmp[i] = (uint8_t)((x >> 8) & 0xff);
    }
    Status st = store_put(s, name, tmp, len);
    free(tmp);
    return st;
}
