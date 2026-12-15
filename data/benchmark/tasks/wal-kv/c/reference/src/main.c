#include <stdio.h>
#include <stdlib.h>

#include "commands.h"

static unsigned char *read_all(size_t *len) {
    size_t cap = 4096;
    size_t n = 0;
    unsigned char *buf = malloc(cap);
    if (!buf) {
        abort();
    }
    size_t got;
    while ((got = fread(buf + n, 1, cap - n, stdin)) > 0) {
        n += got;
        if (n == cap) {
            cap *= 2;
            unsigned char *nb = realloc(buf, cap);
            if (!nb) {
                abort();
            }
            buf = nb;
        }
    }
    *len = n;
    return buf;
}

int main(void) {
    size_t len = 0;
    unsigned char *in = read_all(&len);
    Session s;
    session_init(&s);
    size_t start = 0;
    for (size_t i = 0; i <= len; i++) {
        if (i == len || in[i] == '\n') {
            if (i > start || i < len) {
                session_run_line(&s, in + start, i - start, stdout);
            }
            start = i + 1;
        }
    }
    session_free(&s);
    free(in);
    return 0;
}
