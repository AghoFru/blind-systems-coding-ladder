#pragma once

#include <string>
#include <vector>

#include "bytes.hpp"

constexpr size_t MAX_NAMES = 64;
constexpr size_t MAX_NAME_LEN = 32;

struct Slot {
    std::string name;
    Bytes data;
};

struct Store {
    std::vector<Slot> slots;
};

// Returns the buffer for name, or nullptr.
const Bytes *store_get(const Store &s, const std::string &name);
// Creates or replaces the buffer for name.
Status store_put(Store &s, const std::string &name, const uint8_t *data, size_t len);
// Fills len bytes from xorshift32 seeded with seed (0 is treated as 1). Each step is
// x ^= x << 13; x ^= x >> 17; x ^= x << 5 and the byte is (x >> 8) & 0xff.
Status store_gen(Store &s, const std::string &name, uint32_t len, uint32_t seed);
