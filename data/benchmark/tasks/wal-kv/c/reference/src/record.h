#ifndef RECORD_H
#define RECORD_H
#include <stddef.h>
#include <stdint.h>

enum { REC_PUT = 1, REC_DEL = 2, REC_BEGIN = 3, REC_COMMIT = 4, REC_ABORT = 5 };

typedef struct {
    unsigned char *data;
    size_t len;
    size_t cap;
} Buf;

typedef struct {
    int type;
    size_t size;
    const unsigned char *key;
    size_t klen;
    const unsigned char *val;
    size_t vlen;
} Rec;

void buf_init(Buf *b);
void buf_free(Buf *b);
void buf_append(Buf *b, const unsigned char *p, size_t n);

void rec_encode_put(Buf *out, const unsigned char *k, size_t kl, const unsigned char *v, size_t vl);
void rec_encode_del(Buf *out, const unsigned char *k, size_t kl);
void rec_encode_marker(Buf *out, int type);

/* Decode the record at off. Returns 1 if it is complete, has a known type and a good crc. */
int rec_decode(const unsigned char *log, size_t len, size_t off, Rec *out);

#endif
