#pragma once

#include <string_view>

#include "bytes.hpp"

// Decodes a hex string. The token "-" stands for empty data.
Status hex_decode(std::string_view s, Bytes &out);
// Appends lowercase hex of data to out. Empty data becomes "-".
void hex_encode(const uint8_t *data, size_t n, std::string &out);
