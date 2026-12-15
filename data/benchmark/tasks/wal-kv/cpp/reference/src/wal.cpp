#include "wal.hpp"

namespace {

// Applies one valid record. Returns false if it does not fit the transaction state.
bool apply(Store& store, const Record& r) {
    switch (r.type) {
        case RecType::Put:
            store.put(r.key, r.value);
            return true;
        case RecType::Del:
            store.del(r.key);
            return true;
        case RecType::Begin:
            if (store.in_txn()) {
                return false;
            }
            store.begin();
            return true;
        case RecType::Commit:
            if (!store.in_txn()) {
                return false;
            }
            store.commit();
            return true;
        case RecType::Abort:
            if (!store.in_txn()) {
                return false;
            }
            store.abort();
            return true;
    }
    return false;
}

}  // namespace

void Wal::truncate(std::size_t n) {
    if (n < bytes_.size()) {
        bytes_.resize(n);
    }
}

bool Wal::flip(std::size_t off) {
    if (off >= bytes_.size()) {
        return false;
    }
    bytes_[off] = static_cast<char>(~static_cast<unsigned char>(bytes_[off]));
    return true;
}

void Wal::checkpoint(const Store& store) {
    bytes_.clear();
    const auto& m = store.committed();
    if (m.empty()) {
        return;
    }
    bytes_ += encode_marker(RecType::Begin);
    for (const auto& [k, v] : m) {
        bytes_ += encode_put(k, v);
    }
    bytes_ += encode_marker(RecType::Commit);
}

void Wal::recover(Store& store) {
    store.clear();
    std::size_t off = 0;
    std::size_t good = 0;
    while (auto r = decode_record(bytes_, off)) {
        if (!apply(store, *r)) {
            break;
        }
        off += r->size;
        if (!store.in_txn()) {
            good = off;
        }
    }
    store.abort();
    bytes_.resize(good);
}
