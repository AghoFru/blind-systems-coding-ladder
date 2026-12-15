#include "request.hpp"

#include <algorithm>
#include <cctype>

namespace {

constexpr std::size_t kMaxContentLengthDigits = 9;

bool is_upper_word(const std::string& s) {
    return !s.empty() && std::all_of(s.begin(), s.end(), [](char c) { return c >= 'A' && c <= 'Z'; });
}

bool is_header_name(const std::string& s) {
    if (s.empty()) {
        return false;
    }
    for (char c : s) {
        bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
                  c == '-';
        if (!ok) {
            return false;
        }
    }
    return true;
}

bool iequals(const std::string& a, const char* b) {
    std::size_t n = std::char_traits<char>::length(b);
    if (a.size() != n) {
        return false;
    }
    for (std::size_t i = 0; i < n; i++) {
        if (std::tolower(static_cast<unsigned char>(a[i])) != b[i]) {
            return false;
        }
    }
    return true;
}

// Returns the Content-Length value, or nothing when the text is invalid.
std::optional<std::size_t> parse_length(const std::string& value) {
    std::size_t start = value.find_first_not_of(" \t");
    if (start == std::string::npos) {
        return std::nullopt;
    }
    std::size_t end = value.find_last_not_of(" \t") + 1;
    std::string digits = value.substr(start, end - start);
    if (digits.size() > kMaxContentLengthDigits) {
        return std::nullopt;
    }
    std::size_t n = 0;
    for (char c : digits) {
        if (c < '0' || c > '9') {
            return std::nullopt;
        }
        n = n * 10 + static_cast<std::size_t>(c - '0');
    }
    return n;
}

std::vector<std::string> split_spaces(const std::string& line) {
    std::vector<std::string> parts;
    std::size_t start = 0;
    while (true) {
        std::size_t at = line.find(' ', start);
        if (at == std::string::npos) {
            parts.push_back(line.substr(start));
            return parts;
        }
        parts.push_back(line.substr(start, at - start));
        start = at + 1;
    }
}

void check_request_line(const std::string& line, Request& req) {
    std::vector<std::string> parts = split_spaces(line);
    bool any_empty = std::any_of(parts.begin(), parts.end(),
                                 [](const std::string& p) { return p.empty(); });
    if (parts.size() != 3 || any_empty) {
        req.reason = "bad request line";
    } else if (!is_upper_word(parts[0])) {
        req.reason = "bad method";
    } else if (parts[2] != "HTTP/1.1") {
        req.reason = "bad version";
    } else if (parts[1][0] != '/') {
        req.reason = "bad target";
    } else {
        req.method = parts[0];
        req.path = parts[1].substr(0, parts[1].find('?'));
    }
}

// Sets the first header failure in reason and returns the body length to skip.
std::size_t check_headers(const std::vector<std::string>& block, std::string& reason) {
    std::size_t body_len = 0;
    int seen = 0;
    for (std::size_t i = 1; i < block.size(); i++) {
        const std::string& h = block[i];
        std::size_t colon = h.find(':');
        if (colon == std::string::npos || !is_header_name(h.substr(0, colon))) {
            if (reason.empty()) {
                reason = "bad header";
            }
            continue;
        }
        if (!iequals(h.substr(0, colon), "content-length")) {
            continue;
        }
        std::optional<std::size_t> parsed = parse_length(h.substr(colon + 1));
        if (seen == 0 && parsed) {
            body_len = *parsed;
        }
        seen++;
        if (!parsed && reason.empty()) {
            reason = "bad content-length";
        }
    }
    if (seen > 1 && reason.empty()) {
        reason = "bad content-length";
    }
    return body_len;
}

}  // namespace

std::optional<std::string> LineReader::next_line() {
    if (pos_ >= data_.size()) {
        return std::nullopt;
    }
    std::size_t end = data_.find('\n', pos_);
    if (end == std::string::npos) {
        end = data_.size();
    }
    std::string line = data_.substr(pos_, end - pos_);
    pos_ = end < data_.size() ? end + 1 : end;
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
    return line;
}

void LineReader::skip(std::size_t n) {
    pos_ += std::min(n, data_.size() - pos_);
}

std::optional<Request> LineReader::next_request() {
    std::vector<std::string> block;
    while (std::optional<std::string> line = next_line()) {
        if (line->empty()) {
            if (block.empty()) {
                continue;
            }
            break;
        }
        block.push_back(*line);
    }
    if (block.empty()) {
        return std::nullopt;
    }
    Request req;
    check_request_line(block[0], req);
    std::string header_reason;
    std::size_t body_len = check_headers(block, header_reason);
    if (req.reason.empty()) {
        req.reason = header_reason;
    }
    skip(body_len);
    return req;
}
