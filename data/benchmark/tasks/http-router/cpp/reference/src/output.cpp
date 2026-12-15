#include "output.hpp"

#include <algorithm>

namespace {

const char kHexDigits[] = "0123456789abcdef";

// Writes control bytes, space, DEL and backslash as \xHH.
std::string escape_value(const std::string& value) {
    std::string out;
    for (char ch : value) {
        unsigned char c = static_cast<unsigned char>(ch);
        if (c <= 0x20 || c == 0x7f || c == '\\') {
            out += "\\x";
            out += kHexDigits[c >> 4];
            out += kHexDigits[c & 15];
        } else {
            out += ch;
        }
    }
    return out;
}

}  // namespace

std::string format_match(const Match& m) {
    std::string out = "200 " + m.handler;
    for (const auto& param : m.params) {
        out += " " + param.first + "=" + escape_value(param.second);
    }
    return out;
}

std::string format_allow(std::vector<std::string> methods) {
    if (std::find(methods.begin(), methods.end(), "GET") != methods.end()) {
        methods.push_back("HEAD");
    }
    std::sort(methods.begin(), methods.end());
    std::string out = "405 Allow: ";
    for (std::size_t i = 0; i < methods.size(); i++) {
        out += (i > 0 ? ", " : "") + methods[i];
    }
    return out;
}
