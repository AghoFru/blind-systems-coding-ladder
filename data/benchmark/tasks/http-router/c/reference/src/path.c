#include "path.h"

#include <string.h>

static int hex_value(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

int path_valid_percent(const char *path) {
    size_t n = strlen(path);
    for (size_t i = 0; i < n; i++) {
        if (path[i] != '%') {
            continue;
        }
        if (i + 2 >= n) {
            return 0;
        }
        int hi = hex_value(path[i + 1]);
        int lo = hex_value(path[i + 2]);
        if (hi < 0 || lo < 0 || hi * 16 + lo == 0) {
            return 0;
        }
        i += 2;
    }
    return 1;
}

char *path_decode_segment(const char *seg) {
    Buf out;
    buf_init(&out);
    for (size_t i = 0; seg[i] != '\0'; i++) {
        if (seg[i] == '%') {
            buf_push(&out, (char)(hex_value(seg[i + 1]) * 16 + hex_value(seg[i + 2])));
            i += 2;
        } else {
            buf_push(&out, seg[i]);
        }
    }
    char *result = xdup(out.data, out.len);
    buf_free(&out);
    return result;
}

char *path_normalize(const char *path, StrVec *kept) {
    size_t n = strlen(path);
    size_t start = 0;
    while (start <= n) {
        const char *slash = memchr(path + start, '/', n - start);
        size_t end = slash != NULL ? (size_t)(slash - path) : n;
        size_t len = end - start;
        if (len == 2 && path[start] == '.' && path[start + 1] == '.') {
            sv_pop(kept);
        } else if (len > 0 && !(len == 1 && path[start] == '.')) {
            sv_push(kept, path + start, len);
        }
        start = end + 1;
    }
    Buf out;
    buf_init(&out);
    buf_push(&out, '/');
    for (size_t i = 0; i < kept->len; i++) {
        if (i > 0) {
            buf_push(&out, '/');
        }
        buf_append_str(&out, kept->items[i]);
    }
    char *result = xdup(out.data, out.len);
    buf_free(&out);
    return result;
}
