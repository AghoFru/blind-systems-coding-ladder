#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

// A cache entry. The list and chain hooks live inside the entry so that
// neither the list nor the map allocates nodes of its own.
struct Entry {
    std::string key;
    std::string value;
    int64_t deadline = 0;
    Entry* prev = nullptr;
    Entry* next = nullptr;
    Entry* chain = nullptr;
    bool linked = false;

    size_t size_bytes() const
    {
        return key.size() + value.size();
    }
};

// Intrusive doubly linked list. The head is the most recently used entry.
class List {
public:
    List();
    void push_front(Entry* e);
    void unlink(Entry* e);
    void move_to_front(Entry* e);
    Entry* head() const;
    Entry* tail() const;
    size_t size() const;
    bool contains(const Entry* e) const;
    bool check() const;

private:
    Entry* head_;
    Entry* tail_;
    size_t len_;
};
