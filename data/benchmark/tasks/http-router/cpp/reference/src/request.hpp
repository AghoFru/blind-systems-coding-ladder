#ifndef REQUEST_HPP
#define REQUEST_HPP

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

// Walks over the raw input. Lines end at '\n', and one '\r' before it is dropped.
class LineReader {
public:
    explicit LineReader(std::string data) : data_(std::move(data)) {}
    std::optional<std::string> next_line();
    // Reads one block and skips its body. Returns nothing at the end of the input.
    struct Request;
    std::optional<Request> next_request();

private:
    void skip(std::size_t n);
    std::string data_;
    std::size_t pos_ = 0;
};

// One parsed block. A non-empty reason means the block is rejected with a 400.
struct LineReader::Request {
    std::string method;
    std::string path;
    std::string reason;
};

using Request = LineReader::Request;

#endif
