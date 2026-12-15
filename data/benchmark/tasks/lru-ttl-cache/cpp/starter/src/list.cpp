#include "list.hpp"

List::List() : head_(nullptr), tail_(nullptr), len_(0)
{
}

void List::push_front(Entry* e)
{
    e->prev = nullptr;
    e->next = head_;
    if (head_ != nullptr) {
        head_->prev = e;
    }
    head_ = e;
    if (tail_ == nullptr) {
        tail_ = e;
    }
    e->linked = true;
    len_++;
}

void List::unlink(Entry* e)
{
    if (!e->linked) {
        return;
    }
    if (e->prev != nullptr) {
        e->prev->next = e->next;
    } else {
        head_ = e->next;
    }
    if (e->next != nullptr) {
        e->next->prev = e->prev;
    } else {
        tail_ = e->prev;
    }
    e->prev = nullptr;
    e->next = nullptr;
    e->linked = false;
    len_--;
}

void List::move_to_front(Entry* e)
{
    if (head_ == e) {
        return;
    }
    unlink(e);
    push_front(e);
}

Entry* List::head() const
{
    return head_;
}

Entry* List::tail() const
{
    return tail_;
}

size_t List::size() const
{
    return len_;
}

bool List::contains(const Entry* e) const
{
    for (const Entry* cur = head_; cur != nullptr; cur = cur->next) {
        if (cur == e) {
            return true;
        }
    }
    return false;
}

bool List::check() const
{
    size_t count = 0;
    const Entry* prev = nullptr;
    for (const Entry* e = head_; e != nullptr; e = e->next) {
        if (e->prev != prev) {
            return false;
        }
        prev = e;
        count++;
        if (count > len_) {
            return false;
        }
    }
    return prev == tail_ && count == len_;
}
