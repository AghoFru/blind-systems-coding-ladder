#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

constexpr uint32_t MAX_BUFFER_BYTES = 4u << 20;

enum class Status {
    Ok = 0,
    OddHex,
    BadHex,
    TruncVarint,
    VarintOverflow,
    Eof,
    SrcSize,
    DstSize,
    CopyRange,
    BadOpcode,
    OutOverflow,
    DupId,
    UnknownBase,
    UnknownId,
    TooDeep,
    BaseSize,
    TooLarge,
    BadArgs,
    UnknownCmd,
    UnknownBuf,
    BadName
};

const char *status_str(Status st);

using Bytes = std::vector<uint8_t>;

void bytes_append(Bytes &b, const uint8_t *src, size_t n);
void bytes_append_str(Bytes &b, const std::string &s);

class Reader {
public:
    Reader(const uint8_t *data, size_t len) : data_(data), len_(len) {}
    size_t remaining() const { return len_ - pos_; }
    size_t pos() const { return pos_; }
    Status u8(uint8_t &out);
    Status take(size_t n, const uint8_t *&out);

private:
    const uint8_t *data_;
    size_t len_;
    size_t pos_ = 0;
};
