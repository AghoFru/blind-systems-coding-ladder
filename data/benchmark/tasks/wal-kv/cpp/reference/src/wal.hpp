#pragma once
#include <cstddef>
#include <string>
#include <string_view>

#include "record.hpp"
#include "store.hpp"

class Wal {
public:
    std::size_t size() const { return bytes_.size(); }
    void log_put(std::string_view key, std::string_view value) { bytes_ += encode_put(key, value); }
    void log_del(std::string_view key) { bytes_ += encode_del(key); }
    void log_marker(RecType type) { bytes_ += encode_marker(type); }
    void truncate(std::size_t n);
    // Complements the byte at off. Returns false if off is out of range.
    bool flip(std::size_t off);
    // Replaces the log with a compact log of the committed map.
    void checkpoint(const Store& store);
    // Replays the log into an empty store and truncates the log to the last closed boundary.
    void recover(Store& store);

private:
    std::string bytes_;
};
