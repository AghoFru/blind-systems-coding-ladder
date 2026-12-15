#include "heap.hpp"

#include <utility>

Heap::Heap() : next_seq_(0)
{
}

bool Heap::less(const HeapItem& a, const HeapItem& b)
{
    if (a.deadline != b.deadline) {
        return a.deadline < b.deadline;
    }
    return a.seq < b.seq;
}

void Heap::push(int64_t deadline, const std::string& key)
{
    HeapItem item{deadline, next_seq_++, key};
    items_.push_back(std::move(item));
    sift_up(items_.size() - 1);
}

bool Heap::empty() const
{
    return items_.empty();
}

const HeapItem& Heap::peek() const
{
    return items_.front();
}

HeapItem Heap::pop()
{
    HeapItem top = std::move(items_.front());
    if (items_.size() > 1) {
        items_.front() = std::move(items_.back());
        items_.pop_back();
        sift_down(0);
    } else {
        items_.pop_back();
    }
    return top;
}

size_t Heap::size() const
{
    return items_.size();
}

size_t Heap::count_for_key(const std::string& key) const
{
    size_t count = 0;
    for (const HeapItem& item : items_) {
        if (item.key == key) {
            count++;
        }
    }
    return count;
}

void Heap::sift_up(size_t i)
{
    while (i > 0) {
        size_t parent = (i - 1) / 2;
        if (!less(items_[i], items_[parent])) {
            break;
        }
        std::swap(items_[i], items_[parent]);
        i = parent;
    }
}

void Heap::sift_down(size_t i)
{
    size_t n = items_.size();
    for (;;) {
        size_t left = 2 * i + 1;
        size_t right = left + 1;
        size_t best = i;
        if (left < n && less(items_[left], items_[best])) {
            best = left;
        }
        if (right < n && less(items_[right], items_[best])) {
            best = right;
        }
        if (best == i) {
            break;
        }
        std::swap(items_[i], items_[best]);
        i = best;
    }
}

bool Heap::check() const
{
    for (size_t i = 1; i < items_.size(); i++) {
        if (less(items_[i], items_[(i - 1) / 2])) {
            return false;
        }
    }
    return true;
}
