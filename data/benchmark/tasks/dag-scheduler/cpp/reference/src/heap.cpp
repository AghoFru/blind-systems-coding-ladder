#include "heap.hpp"

#include <utility>

int Heap::len() const {
    return static_cast<int>(items_.size());
}

int Heap::peek() const {
    return items_[0];
}

void Heap::push(int v) {
    items_.push_back(v);
    siftUp(items_.size() - 1);
}

int Heap::pop() {
    int top = items_[0];
    size_t last = items_.size() - 1;
    items_[0] = items_[last];
    items_.pop_back();
    if (last > 0) {
        siftDown(0);
    }
    return top;
}

void Heap::siftUp(size_t i) {
    while (i > 0) {
        size_t parent = (i - 1) / 2;
        if (!less_(items_[i], items_[parent])) {
            return;
        }
        swapItems(i, parent);
        i = parent;
    }
}

void Heap::siftDown(size_t i) {
    size_t n = items_.size();
    for (;;) {
        size_t left = 2 * i + 1;
        if (left >= n) {
            return;
        }
        size_t small = left;
        size_t right = left + 1;
        if (right < n && less_(items_[right], items_[left])) {
            small = right;
        }
        if (!less_(items_[small], items_[i])) {
            return;
        }
        swapItems(i, small);
        i = small;
    }
}

void Heap::swapItems(size_t a, size_t b) {
    std::swap(items_[a], items_[b]);
}
