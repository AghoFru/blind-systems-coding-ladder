#include "hex.hpp"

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

Status hex_decode(std::string_view s, Bytes &out) {
    out.clear();
    if (s.size() == 1 && s[0] == '-') {
        return Status::Ok;
    }
    if (s.size() % 2 != 0) {
        return Status::OddHex;
    }
    out.reserve(s.size() / 2);
    for (size_t i = 0; i < s.size(); i += 2) {
        int hi = nibble(s[i]);
        int lo = nibble(s[i + 1]);
        if (hi < 0 || lo < 0) {
            out.clear();
            return Status::BadHex;
        }
        out.push_back(static_cast<uint8_t>((hi << 4) | lo));
    }
    return Status::Ok;
}

void hex_encode(const uint8_t *data, size_t n, std::string &out) {
    static const char digits[] = "0123456789abcdef";
    if (n == 0) {
        out.push_back('-');
        return;
    }
    out.reserve(out.size() + n * 2);
    for (size_t i = 0; i < n; i++) {
        out.push_back(digits[data[i] >> 4]);
        out.push_back(digits[data[i] & 15]);
    }
}
