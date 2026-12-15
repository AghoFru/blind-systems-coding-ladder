#pragma once

#include <stdexcept>
#include <string>
#include <vector>

constexpr int kMaxIntValue = 1000000000;

// InputError carries the text printed after "error: ".
class InputError : public std::runtime_error {
public:
    explicit InputError(const std::string& msg) : std::runtime_error(msg) {}
};

bool isSpace(char c);
std::string stripComment(const std::string& line);
std::vector<std::string> splitFields(const std::string& line);
std::vector<std::string> splitList(const std::string& s);
bool splitPair(const std::string& s, char sep, std::string& key, std::string& value);
bool parseInt(const std::string& s, int& out);
bool isNameChar(char c);
bool validName(const std::string& s);
int compareStrings(const std::string& a, const std::string& b);
InputError lineError(int line, const std::string& msg);
std::vector<std::string> splitLines(const std::string& text);
std::string joinStrings(const std::vector<std::string>& parts, const std::string& sep);
