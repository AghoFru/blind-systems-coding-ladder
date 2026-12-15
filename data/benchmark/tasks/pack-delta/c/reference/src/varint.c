#include "varint.h"

void varint_encode(Buf *out, uint32_t value) {
    while (value >= 0x80) {
        buf_push(out, (uint8_t)((value & 0x7f) | 0x80));
        value >>= 7;
    }
    buf_push(out, (uint8_t)value);
}

Status varint_decode(Reader *r, uint32_t *value) {
    uint32_t result = 0;
    for (int i = 0; i < VARINT_MAX_BYTES; i++) {
        uint8_t b;
        if (reader_u8(r, &b) != ST_OK) {
            return ST_TRUNC_VARINT;
        }
        uint32_t group = b & 0x7f;
        if (i == VARINT_MAX_BYTES - 1 && group > 0x0f) {
            return ST_VARINT_OVERFLOW;
        }
        result |= group << (7 * i);
        if ((b & 0x80) == 0) {
            *value = result;
            return ST_OK;
        }
    }
    return ST_VARINT_OVERFLOW;
}
