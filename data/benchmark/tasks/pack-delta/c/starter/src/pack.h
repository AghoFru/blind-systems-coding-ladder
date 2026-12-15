#ifndef PACK_H
#define PACK_H

#include "bytes.h"

#define MAX_ID_LEN 32
#define MAX_OBJECTS 1024

typedef enum { OBJ_RAW, OBJ_DELTA } ObjKind;

typedef struct {
    char id[MAX_ID_LEN + 1];
    ObjKind kind;
    int base; /* index of the base object, -1 for raw objects */
    Buf payload; /* raw bytes, or the delta for delta objects */
    uint32_t size; /* size of the resolved content */
} PackObject;

typedef struct {
    PackObject *objs;
    size_t count;
    size_t cap;
} Pack;

void pack_init(Pack *p);
void pack_free(Pack *p);
/* Returns the object index for id, or -1. */
int pack_find(const Pack *p, const char *id);
int pack_valid_id(const char *id);
Status pack_add_raw(Pack *p, const char *id, const uint8_t *data, size_t len);
/* The base must exist and its size must match the delta header. The delta is not applied. */
Status pack_add_delta(Pack *p, const char *id, const char *base_id, const uint8_t *delta,
                      size_t len);

#endif
