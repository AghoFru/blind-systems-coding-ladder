#include "record.hpp"

#include <cstdint>

#include "crc32.hpp"

namespace {

void append_u32(std::string& out, std::uint32_t v) {
    for (int i = 0; i < 4; i++) {
        out.push_back(static_cast<char>((v >> (8 * i)) & 0xFFu));
    }
}

std::uint32_t read_u32(std::string_view s, std::size_t at) {
    std::uint32_t v = 0;
    for (int i = 0; i < 4; i++) {
        v |= static_cast<std::uint32_t>(static_cast<unsigned char>(s[at + i])) << (8 * i);
    }
    return v;
}

std::string seal(std::string body) {
    append_u32(body, crc32(body));
    return body;
}

}  // namespace

std::string encode_put(std::string_view key, std::string_view value) {
    std::string b(1, static_cast<char>(RecType::Put));
    append_u32(b, static_cast<std::uint32_t>(key.size()));
    append_u32(b, static_cast<std::uint32_t>(value.size()));
    b.append(key);
    b.append(value);
    return seal(std::move(b));
}

std::string encode_del(std::string_view key) {
    std::string b(1, static_cast<char>(RecType::Del));
    append_u32(b, static_cast<std::uint32_t>(key.size()));
    b.append(key);
    return seal(std::move(b));
}

std::string encode_marker(RecType type) {
    return seal(std::string(1, static_cast<char>(type)));
}

std::optional<Record> decode_record(std::string_view log, std::size_t off) {
    if (off >= log.size()) {
        return std::nullopt;
    }
    std::size_t rest = log.size() - off;
    auto type = static_cast<unsigned char>(log[off]);
    std::uint64_t klen = 0;
    std::uint64_t vlen = 0;
    std::uint64_t size = 0;
    switch (type) {
        case 1:
            if (rest < 9) {
                return std::nullopt;
            }
            klen = read_u32(log, off + 1);
            vlen = read_u32(log, off + 5);
            size = 13 + klen + vlen;
            break;
        case 2:
            if (rest < 5) {
                return std::nullopt;
            }
            klen = read_u32(log, off + 1);
            size = 9 + klen;
            break;
        case 3:
        case 4:
        case 5:
            size = 5;
            break;
        default:
            return std::nullopt;
    }
    if (size > rest) {
        return std::nullopt;
    }
    auto n = static_cast<std::size_t>(size);
    if (crc32(log.substr(off, n - 4)) != read_u32(log, off + n - 4)) {
        return std::nullopt;
    }
    Record r{static_cast<RecType>(type), n, {}, {}};
    if (type == 1) {
        r.key = std::string(log.substr(off + 9, klen));
        r.value = std::string(log.substr(off + 9 + klen, vlen));
    } else if (type == 2) {
        r.key = std::string(log.substr(off + 5, klen));
    }
    return r;
}
