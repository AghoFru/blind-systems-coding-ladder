#pragma once
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

enum class RecType : unsigned char { Put = 1, Del = 2, Begin = 3, Commit = 4, Abort = 5 };

struct Record {
    RecType type;
    std::size_t size;
    std::string key;
    std::string value;
};

std::string encode_put(std::string_view key, std::string_view value);
std::string encode_del(std::string_view key);
std::string encode_marker(RecType type);

// Decodes the record at off. Returns nothing if it is torn, has an unknown type or a bad crc.
std::optional<Record> decode_record(std::string_view log, std::size_t off);
