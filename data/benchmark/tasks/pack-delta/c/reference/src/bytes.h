#ifndef BYTES_H
#define BYTES_H

#include <stddef.h>
#include <stdint.h>

#define MAX_BUFFER_BYTES (4u << 20)

typedef enum {
    ST_OK = 0,
    ST_ODD_HEX,
    ST_BAD_HEX,
    ST_TRUNC_VARINT,
    ST_VARINT_OVERFLOW,
    ST_EOF,
    ST_SRC_SIZE,
    ST_DST_SIZE,
    ST_COPY_RANGE,
    ST_BAD_OPCODE,
    ST_OUT_OVERFLOW,
    ST_DUP_ID,
    ST_UNKNOWN_BASE,
    ST_UNKNOWN_ID,
    ST_TOO_DEEP,
    ST_BASE_SIZE,
    ST_TOO_LARGE,
    ST_BAD_ARGS,
    ST_UNKNOWN_CMD,
    ST_UNKNOWN_BUF,
    ST_BAD_NAME
} Status;

const char *status_str(Status st);

typedef struct {
    uint8_t *data;
    size_t len;
    size_t cap;
} Buf;

void buf_init(Buf *b);
void buf_free(Buf *b);
void buf_clear(Buf *b);
void buf_reserve(Buf *b, size_t extra);
void buf_push(Buf *b, uint8_t byte);
void buf_append(Buf *b, const uint8_t *src, size_t n);
void buf_append_str(Buf *b, const char *s);
void buf_assign(Buf *b, const uint8_t *src, size_t n);

typedef struct {
    const uint8_t *data;
    size_t len;
    size_t pos;
} Reader;

void reader_init(Reader *r, const uint8_t *data, size_t len);
size_t reader_remaining(const Reader *r);
Status reader_u8(Reader *r, uint8_t *out);
Status reader_take(Reader *r, size_t n, const uint8_t **out);

#endif
