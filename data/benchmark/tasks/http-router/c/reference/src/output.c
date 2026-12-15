#include "output.h"

#include <stdlib.h>
#include <string.h>

static const char HEX_DIGITS[] = "0123456789abcdef";

/* Writes control bytes, space, DEL and backslash as \xHH. */
static void append_escaped(Buf *out, const char *value) {
    for (const char *p = value; *p != '\0'; p++) {
        unsigned char c = (unsigned char)*p;
        if (c <= 0x20 || c == 0x7f || c == '\\') {
            buf_append_str(out, "\\x");
            buf_push(out, HEX_DIGITS[c >> 4]);
            buf_push(out, HEX_DIGITS[c & 15]);
        } else {
            buf_push(out, (char)c);
        }
    }
}

void output_match(Buf *out, const Match *m) {
    buf_append_str(out, "200 ");
    buf_append_str(out, m->entry->handler);
    for (size_t i = 0; i < m->entry->names.len; i++) {
        buf_push(out, ' ');
        buf_append_str(out, m->entry->names.items[i]);
        buf_push(out, '=');
        append_escaped(out, m->values.items[i]);
    }
}

static int compare_strings(const void *a, const void *b) {
    return strcmp(*(char *const *)a, *(char *const *)b);
}

void output_allow(Buf *out, StrVec *methods) {
    for (size_t i = 0; i < methods->len; i++) {
        if (strcmp(methods->items[i], "GET") == 0) {
            sv_push(methods, "HEAD", 4);
            break;
        }
    }
    qsort(methods->items, methods->len, sizeof(char *), compare_strings);
    buf_append_str(out, "405 Allow: ");
    for (size_t i = 0; i < methods->len; i++) {
        if (i > 0) {
            buf_append_str(out, ", ");
        }
        buf_append_str(out, methods->items[i]);
    }
}
