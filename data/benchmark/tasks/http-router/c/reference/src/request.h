#ifndef REQUEST_H
#define REQUEST_H

#include <stddef.h>

#include "buf.h"

/* Walks over the raw input. Lines end at '\n', and one '\r' before it is dropped. */
typedef struct {
    const char *data;
    size_t len;
    size_t pos;
} Reader;

/* One parsed block. A non-NULL reason means the block is rejected with a 400. */
typedef struct {
    char *method;
    char *path;
    const char *reason;
} Request;

void reader_init(Reader *r, const char *data, size_t len);
/* Copies the next line into line. Returns 0 at the end of the input. */
int reader_next_line(Reader *r, Buf *line);
/* Reads one block and skips its body. Returns 0 at the end of the input. */
int reader_next_request(Reader *r, Request *req);
void request_free(Request *req);

#endif
