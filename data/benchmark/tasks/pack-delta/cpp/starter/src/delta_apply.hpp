#pragma once

#include "bytes.hpp"

// Applies a delta to src and stores the result in out (cleared first).
Status delta_apply(const uint8_t *src, size_t src_len, const uint8_t *delta, size_t delta_len,
                   Bytes &out);
// Appends a text listing of the header and ops, one per line.
Status delta_list_ops(const uint8_t *delta, size_t delta_len, std::string &out);
