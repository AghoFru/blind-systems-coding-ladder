#include "pack.h"

#include <stdlib.h>
#include <string.h>

#include "delta_format.h"

void pack_init(Pack *p) {
    p->objs = NULL;
    p->count = 0;
    p->cap = 0;
}

void pack_free(Pack *p) {
    for (size_t i = 0; i < p->count; i++) {
        buf_free(&p->objs[i].payload);
    }
    free(p->objs);
    pack_init(p);
}

int pack_find(const Pack *p, const char *id) {
    for (size_t i = 0; i < p->count; i++) {
        if (strcmp(p->objs[i].id, id) == 0) {
            return (int)i;
        }
    }
    return -1;
}

int pack_valid_id(const char *id) {
    size_t n = strlen(id);
    if (n == 0 || n > MAX_ID_LEN) {
        return 0;
    }
    for (size_t i = 0; i < n; i++) {
        char c = id[i];
        int ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                 c == '_' || c == '-';
        if (!ok) {
            return 0;
        }
    }
    return 1;
}

static Status pack_slot(Pack *p, const char *id, PackObject **out) {
    if (!pack_valid_id(id)) {
        return ST_BAD_NAME;
    }
    if (pack_find(p, id) >= 0) {
        return ST_DUP_ID;
    }
    if (p->count >= MAX_OBJECTS) {
        return ST_TOO_LARGE;
    }
    if (p->count == p->cap) {
        size_t cap = p->cap ? p->cap * 2 : 8;
        PackObject *objs = realloc(p->objs, cap * sizeof(PackObject));
        if (objs == NULL) {
            exit(1);
        }
        p->objs = objs;
        p->cap = cap;
    }
    PackObject *obj = &p->objs[p->count];
    memset(obj, 0, sizeof *obj);
    strcpy(obj->id, id);
    buf_init(&obj->payload);
    *out = obj;
    return ST_OK;
}

Status pack_add_raw(Pack *p, const char *id, const uint8_t *data, size_t len) {
    PackObject *obj;
    Status st = pack_slot(p, id, &obj);
    if (st != ST_OK) {
        return st;
    }
    obj->kind = OBJ_RAW;
    obj->base = -1;
    obj->size = (uint32_t)len;
    buf_append(&obj->payload, data, len);
    p->count++;
    return ST_OK;
}

Status pack_add_delta(Pack *p, const char *id, const char *base_id, const uint8_t *delta,
                      size_t len) {
    int base = pack_find(p, base_id);
    if (base < 0) {
        return ST_UNKNOWN_BASE;
    }
    Reader r;
    reader_init(&r, delta, len);
    DeltaHeader hdr;
    Status st = delta_read_header(&r, &hdr);
    if (st != ST_OK) {
        return st;
    }
    if (hdr.src_size != p->objs[base].size) {
        return ST_BASE_SIZE;
    }
    PackObject *obj;
    st = pack_slot(p, id, &obj);
    if (st != ST_OK) {
        return st;
    }
    obj->kind = OBJ_DELTA;
    obj->base = base;
    obj->size = hdr.dst_size;
    buf_append(&obj->payload, delta, len);
    p->count++;
    return ST_OK;
}
