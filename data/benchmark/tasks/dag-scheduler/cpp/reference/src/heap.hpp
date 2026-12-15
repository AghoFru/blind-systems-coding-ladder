#pragma once

#include <functional>
#include <vector>

// Heap is a binary min-heap of ints ordered by a caller-supplied predicate.
class Heap {
public:
    explicit Heap(std::function<bool(int, int)> less) : less_(std::move(less)) {}

    int len() const;
    int peek() const;
    void push(int v);
    int pop();

private:
    void siftUp(size_t i);
    void siftDown(size_t i);
    void swapItems(size_t a, size_t b);

    std::vector<int> items_;
    std::function<bool(int, int)> less_;
};
