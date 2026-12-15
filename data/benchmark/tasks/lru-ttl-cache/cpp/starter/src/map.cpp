#include "map.hpp"

namespace {
const size_t kInitialBuckets = 8;
const uint64_t kFnvOffset = 14695981039346656037ULL;
const uint64_t kFnvPrime = 1099511628211ULL;
}

HashMap::HashMap() : buckets_(kInitialBuckets, nullptr), len_(0)
{
}

uint64_t HashMap::hash_key(std::string_view key)
{
    uint64_t h = kFnvOffset;
    for (char c : key) {
        h ^= static_cast<uint64_t>(static_cast<unsigned char>(c));
        h *= kFnvPrime;
    }
    return h;
}

size_t HashMap::index_for(std::string_view key) const
{
    return static_cast<size_t>(hash_key(key) & (buckets_.size() - 1));
}

Entry* HashMap::get(std::string_view key) const
{
    for (Entry* e = buckets_[index_for(key)]; e != nullptr; e = e->chain) {
        if (e->key == key) {
            return e;
        }
    }
    return nullptr;
}

void HashMap::insert(Entry* e)
{
    if ((len_ + 1) * 4 > buckets_.size() * 3) {
        grow();
    }
    size_t idx = index_for(e->key);
    e->chain = buckets_[idx];
    buckets_[idx] = e;
    len_++;
}

Entry* HashMap::remove(std::string_view key)
{
    size_t idx = index_for(key);
    Entry* prev = nullptr;
    for (Entry* e = buckets_[idx]; e != nullptr; e = e->chain) {
        if (e->key == key) {
            if (prev == nullptr) {
                buckets_[idx] = e->chain;
            } else {
                prev->chain = e->chain;
            }
            e->chain = nullptr;
            len_--;
            return e;
        }
        prev = e;
    }
    return nullptr;
}

void HashMap::grow()
{
    std::vector<Entry*> old;
    old.swap(buckets_);
    buckets_.assign(old.size() * 2, nullptr);
    for (Entry* head : old) {
        Entry* e = head;
        while (e != nullptr) {
            Entry* next = e->chain;
            size_t idx = index_for(e->key);
            e->chain = buckets_[idx];
            buckets_[idx] = e;
            e = next;
        }
    }
}

size_t HashMap::size() const
{
    return len_;
}

size_t HashMap::bucket_count() const
{
    return buckets_.size();
}

size_t HashMap::longest_chain() const
{
    size_t longest = 0;
    for (const Entry* head : buckets_) {
        size_t run = 0;
        for (const Entry* e = head; e != nullptr; e = e->chain) {
            run++;
        }
        if (run > longest) {
            longest = run;
        }
    }
    return longest;
}

bool HashMap::check() const
{
    size_t count = 0;
    if ((buckets_.size() & (buckets_.size() - 1)) != 0) {
        return false;
    }
    for (size_t i = 0; i < buckets_.size(); i++) {
        for (const Entry* e = buckets_[i]; e != nullptr; e = e->chain) {
            if (index_for(e->key) != i) {
                return false;
            }
            count++;
            if (count > len_) {
                return false;
            }
        }
    }
    return count == len_;
}
