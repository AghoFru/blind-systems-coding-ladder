#include "bytes.hpp"

const char *status_str(Status st) {
    switch (st) {
    case Status::Ok: return "ok";
    case Status::OddHex: return "odd hex length";
    case Status::BadHex: return "invalid hex digit";
    case Status::TruncVarint: return "truncated varint";
    case Status::VarintOverflow: return "varint overflow";
    case Status::Eof: return "unexpected end of data";
    case Status::SrcSize: return "source size mismatch";
    case Status::DstSize: return "target size mismatch";
    case Status::CopyRange: return "copy out of range";
    case Status::BadOpcode: return "reserved opcode";
    case Status::OutOverflow: return "output exceeds target size";
    case Status::DupId: return "duplicate id";
    case Status::UnknownBase: return "unknown base";
    case Status::UnknownId: return "unknown id";
    case Status::TooDeep: return "chain too deep";
    case Status::BaseSize: return "base size mismatch";
    case Status::TooLarge: return "too large";
    case Status::BadArgs: return "bad arguments";
    case Status::UnknownCmd: return "unknown command";
    case Status::UnknownBuf: return "unknown buffer";
    case Status::BadName: return "bad name";
    }
    return "unknown status";
}

void bytes_append(Bytes &b, const uint8_t *src, size_t n) {
    if (n == 0) {
        return;
    }
    b.insert(b.end(), src, src + n);
}

void bytes_append_str(Bytes &b, const std::string &s) {
    bytes_append(b, reinterpret_cast<const uint8_t *>(s.data()), s.size());
}

Status Reader::u8(uint8_t &out) {
    if (pos_ >= len_) {
        return Status::Eof;
    }
    out = data_[pos_++];
    return Status::Ok;
}

Status Reader::take(size_t n, const uint8_t *&out) {
    if (n > remaining()) {
        return Status::Eof;
    }
    out = data_ + pos_;
    pos_ += n;
    return Status::Ok;
}
