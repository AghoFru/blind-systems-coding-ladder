#include "delta_encode.h"

#include <stdlib.h>

#include "checksum.h"
#include "delta_format.h"

typedef struct {
    int32_t head[HASH_BUCKETS];
    int32_t *next;
    size_t blocks;
} BlockIndex;

static size_t bucket_of(const uint8_t *p) {
    return block_hash(p, BLOCK_SIZE) % HASH_BUCKETS;
}

/* Blocks sit at multiples of BLOCK_SIZE. Inserting from the last block to the
 * first leaves each chain in ascending offset order. */
static void index_build(BlockIndex *ix, const uint8_t *src, size_t src_len) {
    for (int i = 0; i < HASH_BUCKETS; i++) {
        ix->head[i] = -1;
    }
    ix->blocks = src_len / BLOCK_SIZE;
    ix->next = malloc((ix->blocks + 1) * sizeof(int32_t));
    if (ix->next == NULL) {
        exit(1);
    }
    for (size_t b = ix->blocks; b-- > 0;) {
        size_t bucket = bucket_of(src + b * BLOCK_SIZE);
        ix->next[b] = ix->head[bucket];
        ix->head[bucket] = (int32_t)b;
    }
}

static size_t match_len(const uint8_t *a, size_t a_len, const uint8_t *b, size_t b_len) {
    size_t limit = a_len < b_len ? a_len : b_len;
    if (limit > COPY_MAX_SIZE) {
        limit = COPY_MAX_SIZE;
    }
    size_t n = 0;
    while (n < limit && a[n] == b[n]) {
        n++;
    }
    return n;
}

/* Returns the longest match at dst, preferring the lowest offset on ties. */
static size_t find_match(const BlockIndex *ix, const uint8_t *src, size_t src_len,
                         const uint8_t *dst, size_t dst_left, uint32_t *offset) {
    if (dst_left < BLOCK_SIZE) {
        return 0;
    }
    size_t best = 0;
    int32_t cand = ix->head[bucket_of(dst)];
    for (int tries = 0; cand >= 0 && tries < MAX_CHAIN; tries++) {
        size_t pos = (size_t)cand * BLOCK_SIZE;
        size_t len = match_len(src + pos, src_len - pos, dst, dst_left);
        if (len > best) {
            best = len;
            *offset = (uint32_t)pos;
        }
        cand = ix->next[cand];
    }
    return best >= BLOCK_SIZE ? best : 0;
}

Status delta_encode(const uint8_t *src, size_t src_len, const uint8_t *dst, size_t dst_len,
                    Buf *out) {
    DeltaHeader hdr = {(uint32_t)src_len, (uint32_t)dst_len};
    delta_write_header(out, hdr);
    BlockIndex ix;
    index_build(&ix, src, src_len);
    size_t pos = 0;
    size_t pending = 0;
    while (pos < dst_len) {
        uint32_t offset = 0;
        size_t len = find_match(&ix, src, src_len, dst + pos, dst_len - pos, &offset);
        if (len == 0) {
            pos++;
            continue;
        }
        if (pos > pending) {
            delta_write_insert(out, dst + pending, pos - pending);
        }
        delta_write_copy(out, offset, (uint32_t)len);
        pos += len;
        pending = pos;
    }
    if (pos > pending) {
        delta_write_insert(out, dst + pending, pos - pending);
    }
    free(ix.next);
    return ST_OK;
}
