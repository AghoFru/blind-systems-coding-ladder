#include "text.hpp"

bool isSpace(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

// stripComment removes everything from the first '#' onward.
std::string stripComment(const std::string& line) {
    for (size_t i = 0; i < line.size(); i++) {
        if (line[i] == '#') {
            return line.substr(0, i);
        }
    }
    return line;
}

// splitFields splits a line on runs of whitespace.
std::vector<std::string> splitFields(const std::string& line) {
    std::vector<std::string> out;
    long start = -1;
    for (size_t i = 0; i < line.size(); i++) {
        if (isSpace(line[i])) {
            if (start >= 0) {
                out.push_back(line.substr(static_cast<size_t>(start), i - static_cast<size_t>(start)));
                start = -1;
            }
        } else if (start < 0) {
            start = static_cast<long>(i);
        }
    }
    if (start >= 0) {
        out.push_back(line.substr(static_cast<size_t>(start)));
    }
    return out;
}

// splitList splits on commas and keeps empty items so callers can reject them.
std::vector<std::string> splitList(const std::string& s) {
    std::vector<std::string> out;
    size_t start = 0;
    for (size_t i = 0; i <= s.size(); i++) {
        if (i == s.size() || s[i] == ',') {
            out.push_back(s.substr(start, i - start));
            start = i + 1;
        }
    }
    return out;
}

// splitLines splits text on newline characters and keeps empty lines.
std::vector<std::string> splitLines(const std::string& text) {
    std::vector<std::string> out;
    size_t start = 0;
    for (size_t i = 0; i <= text.size(); i++) {
        if (i == text.size() || text[i] == '\n') {
            out.push_back(text.substr(start, i - start));
            start = i + 1;
        }
    }
    return out;
}

// splitPair splits "key<sep>value" at the first separator.
bool splitPair(const std::string& s, char sep, std::string& key, std::string& value) {
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == sep) {
            key = s.substr(0, i);
            value = s.substr(i + 1);
            return true;
        }
    }
    key = s;
    value.clear();
    return false;
}

// parseInt parses an optionally signed decimal integer with a bounded magnitude.
bool parseInt(const std::string& s, int& out) {
    if (s.empty()) {
        return false;
    }
    bool neg = false;
    size_t i = 0;
    if (s[0] == '-') {
        neg = true;
        i = 1;
    }
    if (i >= s.size()) {
        return false;
    }
    long v = 0;
    for (; i < s.size(); i++) {
        if (s[i] < '0' || s[i] > '9') {
            return false;
        }
        v = v * 10 + (s[i] - '0');
        if (v > kMaxIntValue) {
            return false;
        }
    }
    out = static_cast<int>(neg ? -v : v);
    return true;
}

// isNameChar reports whether c may appear in a job or resource name.
bool isNameChar(char c) {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
        return true;
    }
    return c == '_' || c == '-' || c == '.';
}

// validName reports whether s is a non-empty identifier.
bool validName(const std::string& s) {
    if (s.empty()) {
        return false;
    }
    for (char c : s) {
        if (!isNameChar(c)) {
            return false;
        }
    }
    return true;
}

// compareStrings orders strings bytewise.
int compareStrings(const std::string& a, const std::string& b) {
    size_t n = a.size() < b.size() ? a.size() : b.size();
    for (size_t i = 0; i < n; i++) {
        unsigned char x = static_cast<unsigned char>(a[i]);
        unsigned char y = static_cast<unsigned char>(b[i]);
        if (x != y) {
            return x < y ? -1 : 1;
        }
    }
    if (a.size() < b.size()) {
        return -1;
    }
    if (a.size() > b.size()) {
        return 1;
    }
    return 0;
}

// lineError builds a parse error that carries the 1-based input line.
InputError lineError(int line, const std::string& msg) {
    return InputError("line " + std::to_string(line) + ": " + msg);
}

std::string joinStrings(const std::vector<std::string>& parts, const std::string& sep) {
    std::string out;
    for (size_t i = 0; i < parts.size(); i++) {
        if (i > 0) {
            out += sep;
        }
        out += parts[i];
    }
    return out;
}
