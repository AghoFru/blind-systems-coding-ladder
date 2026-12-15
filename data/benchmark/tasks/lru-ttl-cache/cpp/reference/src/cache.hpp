#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "clock.hpp"
#include "heap.hpp"
#include "list.hpp"
#include "map.hpp"
#include "stats.hpp"

enum class SetResult { Ok, TooLarge };

class Cache {
public:
    Cache();
    ~Cache();
    Cache(const Cache&) = delete;
    Cache& operator=(const Cache&) = delete;

    SetResult set(const std::string& key, const std::string& value, int64_t ttl);
    bool get(const std::string& key, std::string& value_out);
    bool touch(const std::string& key, int64_t ttl);
    bool del(const std::string& key);
    void set_capacity(size_t max_entries, size_t max_bytes);
    void tick(int64_t delta);

    // Removes an entry from the list and the map and frees it.
    void remove_entry(Entry* e);
    bool audit() const;

    Clock& clock();
    const Clock& clock() const;
    Heap& heap();
    HashMap& map();
    const HashMap& map() const;
    const List& list() const;
    Stats& stats();
    const Stats& stats() const;
    size_t used_bytes() const;
    size_t entry_count() const;
    size_t max_bytes() const;
    size_t max_entries() const;

private:
    Entry* live_entry(std::string_view key);
    void evict_to_fit();

    List list_;
    HashMap map_;
    Heap heap_;
    Clock clock_;
    Stats stats_;
    size_t max_entries_;
    size_t max_bytes_;
    size_t used_bytes_;
};
