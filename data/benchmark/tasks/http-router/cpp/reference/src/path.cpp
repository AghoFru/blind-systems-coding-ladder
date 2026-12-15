#include "path.hpp"

namespace {

int hex_value(char c) {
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

}  // namespace

bool valid_percent(const std::string& path) {
    for (std::size_t i = 0; i < path.size(); i++) {
        if (path[i] != '%') {
            continue;
        }
        if (i + 2 >= path.size()) {
            return false;
        }
        int hi = hex_value(path[i + 1]);
        int lo = hex_value(path[i + 2]);
        if (hi < 0 || lo < 0 || hi * 16 + lo == 0) {
            return false;
        }
        i += 2;
    }
    return true;
}

std::string decode_segment(const std::string& seg) {
    std::string out;
    for (std::size_t i = 0; i < seg.size(); i++) {
        if (seg[i] == '%') {
            out.push_back(static_cast<char>(hex_value(seg[i + 1]) * 16 + hex_value(seg[i + 2])));
            i += 2;
        } else {
            out.push_back(seg[i]);
        }
    }
    return out;
}

std::string normalize(const std::string& path, std::vector<std::string>& kept) {
    kept.clear();
    std::size_t start = 0;
    while (start <= path.size()) {
        std::size_t at = path.find('/', start);
        if (at == std::string::npos) {
            at = path.size();
        }
        std::string seg = path.substr(start, at - start);
        if (seg == "..") {
            if (!kept.empty()) {
                kept.pop_back();
            }
        } else if (!seg.empty() && seg != ".") {
            kept.push_back(seg);
        }
        start = at + 1;
    }
    std::string norm = "/";
    for (std::size_t i = 0; i < kept.size(); i++) {
        if (i > 0) {
            norm += '/';
        }
        norm += kept[i];
    }
    return norm;
}
