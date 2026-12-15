#pragma once

#include "bytes.hpp"

constexpr size_t BLOCK_SIZE = 16;
constexpr size_t HASH_BUCKETS = 4096;
constexpr int MAX_CHAIN = 16;

// Builds a delta that turns src into dst. The output is deterministic.
Status delta_encode(const uint8_t *src, size_t src_len, const uint8_t *dst, size_t dst_len,
                    Bytes &out);
