#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "list.hpp"

// Chained hash map from key to Entry. Chains run through Entry::chain.
class HashMap {
public:
    HashMap();
    Entry* get(std::string_view key) const;
    void insert(Entry* e);
    Entry* remove(std::string_view key);
    size_t size() const;
    size_t bucket_count() const;
    size_t longest_chain() const;
    bool check() const;

    static uint64_t hash_key(std::string_view key);

private:
    size_t index_for(std::string_view key) const;
    void grow();

    std::vector<Entry*> buckets_;
    size_t len_;
};
