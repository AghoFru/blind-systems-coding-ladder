#include <stdio.h>
#include <stdlib.h>

int main(void) {
    size_t cap = 4096, len = 0;
    char *buf = malloc(cap);
    if (!buf) return 1;
    for (;;) {
        size_t got = fread(buf + len, 1, cap - len, stdin);
        len += got;
        if (len < cap) break;
        cap *= 2;
        char *grown = realloc(buf, cap);
        if (!grown) return 1;
        buf = grown;
    }
    free(buf);
    return 0;
}
