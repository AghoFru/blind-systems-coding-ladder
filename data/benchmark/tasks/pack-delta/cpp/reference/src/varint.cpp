#include "varint.hpp"

void varint_encode(Bytes &out, uint32_t value) {
    while (value >= 0x80) {
        out.push_back(static_cast<uint8_t>((value & 0x7f) | 0x80));
        value >>= 7;
    }
    out.push_back(static_cast<uint8_t>(value));
}

Status varint_decode(Reader &r, uint32_t &value) {
    uint32_t result = 0;
    for (int i = 0; i < VARINT_MAX_BYTES; i++) {
        uint8_t b;
        if (r.u8(b) != Status::Ok) {
            return Status::TruncVarint;
        }
        uint32_t group = b & 0x7f;
        if (i == VARINT_MAX_BYTES - 1 && group > 0x0f) {
            return Status::VarintOverflow;
        }
        result |= group << (7 * i);
        if ((b & 0x80) == 0) {
            value = result;
            return Status::Ok;
        }
    }
    return Status::VarintOverflow;
}
