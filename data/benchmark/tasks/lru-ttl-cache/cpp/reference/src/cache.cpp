#include "cache.hpp"

#include "expiry.hpp"

namespace {
const size_t kDefaultEntries = 8;
const size_t kDefaultBytes = 256;
}

Cache::Cache()
    : max_entries_(kDefaultEntries), max_bytes_(kDefaultBytes), used_bytes_(0)
{
}

Cache::~Cache()
{
    Entry* e = list_.head();
    while (e != nullptr) {
        Entry* next = e->next;
        delete e;
        e = next;
    }
}

Clock& Cache::clock()
{
    return clock_;
}

const Clock& Cache::clock() const
{
    return clock_;
}

Heap& Cache::heap()
{
    return heap_;
}

HashMap& Cache::map()
{
    return map_;
}

const HashMap& Cache::map() const
{
    return map_;
}

const List& Cache::list() const
{
    return list_;
}

Stats& Cache::stats()
{
    return stats_;
}

const Stats& Cache::stats() const
{
    return stats_;
}

size_t Cache::used_bytes() const
{
    return used_bytes_;
}

size_t Cache::entry_count() const
{
    return map_.size();
}

size_t Cache::max_bytes() const
{
    return max_bytes_;
}

size_t Cache::max_entries() const
{
    return max_entries_;
}

void Cache::tick(int64_t delta)
{
    clock_.advance(delta);
}

void Cache::remove_entry(Entry* e)
{
    list_.unlink(e);
    map_.remove(e->key);
    used_bytes_ -= e->size_bytes();
    delete e;
}

Entry* Cache::live_entry(std::string_view key)
{
    Entry* e = map_.get(key);
    if (e == nullptr) {
        return nullptr;
    }
    if (clock_.is_expired(e->deadline)) {
        remove_entry(e);
        stats_.record_expiration();
        return nullptr;
    }
    return e;
}

void Cache::evict_to_fit()
{
    while (map_.size() > max_entries_ || used_bytes_ > max_bytes_) {
        Entry* victim = list_.tail();
        if (victim == nullptr) {
            break;
        }
        remove_entry(victim);
        stats_.record_eviction();
    }
}

SetResult Cache::set(const std::string& key, const std::string& value, int64_t ttl)
{
    if (key.size() + value.size() > max_bytes_) {
        return SetResult::TooLarge;
    }
    reap(*this);
    Entry* old = map_.get(key);
    if (old != nullptr) {
        remove_entry(old);
    }
    Entry* e = new Entry();
    e->key = key;
    e->value = value;
    e->deadline = clock_.deadline_for(ttl);
    map_.insert(e);
    list_.push_front(e);
    used_bytes_ += e->size_bytes();
    if (e->deadline != 0) {
        heap_.push(e->deadline, e->key);
    }
    evict_to_fit();
    return SetResult::Ok;
}

bool Cache::get(const std::string& key, std::string& value_out)
{
    Entry* e = live_entry(key);
    if (e == nullptr) {
        stats_.record_miss();
        return false;
    }
    list_.move_to_front(e);
    stats_.record_hit();
    value_out = e->value;
    return true;
}

bool Cache::touch(const std::string& key, int64_t ttl)
{
    Entry* e = live_entry(key);
    if (e == nullptr) {
        return false;
    }
    e->deadline = clock_.deadline_for(ttl);
    if (e->deadline != 0) {
        heap_.push(e->deadline, e->key);
    }
    list_.move_to_front(e);
    return true;
}

bool Cache::del(const std::string& key)
{
    Entry* e = live_entry(key);
    if (e == nullptr) {
        return false;
    }
    remove_entry(e);
    return true;
}

void Cache::set_capacity(size_t max_entries, size_t max_bytes)
{
    reap(*this);
    max_entries_ = max_entries;
    max_bytes_ = max_bytes;
    evict_to_fit();
}

bool Cache::audit() const
{
    if (!list_.check() || !map_.check() || !heap_.check()) {
        return false;
    }
    if (list_.size() != map_.size() || !clock_.is_sane()) {
        return false;
    }
    if (map_.longest_chain() > map_.size()) {
        return false;
    }
    if (stats_.lookups() != stats_.hits() + stats_.misses()) {
        return false;
    }
    size_t total = 0;
    for (const Entry* e = list_.head(); e != nullptr; e = e->next) {
        total += e->size_bytes();
        if (map_.get(e->key) != e || !list_.contains(e)) {
            return false;
        }
        if (e->deadline != 0 && heap_.count_for_key(e->key) == 0) {
            return false;
        }
    }
    return total == used_bytes_ && map_.size() <= max_entries_ && used_bytes_ <= max_bytes_;
}
