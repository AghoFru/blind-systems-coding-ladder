#include "hex.h"

static int nibble(char c) {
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

Status hex_decode(const char *s, size_t n, Buf *out) {
    buf_clear(out);
    if (n == 1 && s[0] == '-') {
        return ST_OK;
    }
    if (n % 2 != 0) {
        return ST_ODD_HEX;
    }
    buf_reserve(out, n / 2);
    for (size_t i = 0; i < n; i += 2) {
        int hi = nibble(s[i]);
        int lo = nibble(s[i + 1]);
        if (hi < 0 || lo < 0) {
            buf_clear(out);
            return ST_BAD_HEX;
        }
        buf_push(out, (uint8_t)((hi << 4) | lo));
    }
    return ST_OK;
}

void hex_encode(const uint8_t *data, size_t n, Buf *out) {
    static const char digits[] = "0123456789abcdef";
    if (n == 0) {
        buf_push(out, '-');
        return;
    }
    buf_reserve(out, n * 2);
    for (size_t i = 0; i < n; i++) {
        buf_push(out, (uint8_t)digits[data[i] >> 4]);
        buf_push(out, (uint8_t)digits[data[i] & 15]);
    }
}
