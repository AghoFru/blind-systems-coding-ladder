#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

struct HeapItem {
    int64_t deadline;
    uint64_t seq;
    std::string key;
};

// Binary min-heap ordered by deadline, then by insertion order.
class Heap {
public:
    Heap();
    void push(int64_t deadline, const std::string& key);
    bool empty() const;
    const HeapItem& peek() const;
    HeapItem pop();
    size_t size() const;
    size_t count_for_key(const std::string& key) const;
    bool check() const;

private:
    static bool less(const HeapItem& a, const HeapItem& b);
    void sift_up(size_t i);
    void sift_down(size_t i);

    std::vector<HeapItem> items_;
    uint64_t next_seq_;
};
