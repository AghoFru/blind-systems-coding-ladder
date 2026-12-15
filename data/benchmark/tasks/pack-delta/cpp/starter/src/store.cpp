#include "store.hpp"

static bool name_ok(const std::string &name) {
    if (name.empty() || name.size() > MAX_NAME_LEN) {
        return false;
    }
    for (char c : name) {
        bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                  c == '_' || c == '-';
        if (!ok) {
            return false;
        }
    }
    return true;
}

const Bytes *store_get(const Store &s, const std::string &name) {
    for (const Slot &slot : s.slots) {
        if (slot.name == name) {
            return &slot.data;
        }
    }
    return nullptr;
}

static Slot *slot_for(Store &s, const std::string &name) {
    for (Slot &slot : s.slots) {
        if (slot.name == name) {
            return &slot;
        }
    }
    if (s.slots.size() >= MAX_NAMES) {
        return nullptr;
    }
    s.slots.push_back(Slot{name, {}});
    return &s.slots.back();
}

Status store_put(Store &s, const std::string &name, const uint8_t *data, size_t len) {
    if (!name_ok(name)) {
        return Status::BadName;
    }
    if (len > MAX_BUFFER_BYTES) {
        return Status::TooLarge;
    }
    Slot *slot = slot_for(s, name);
    if (slot == nullptr) {
        return Status::TooLarge;
    }
    slot->data.clear();
    bytes_append(slot->data, data, len);
    return Status::Ok;
}

Status store_gen(Store &s, const std::string &name, uint32_t len, uint32_t seed) {
    if (len > MAX_BUFFER_BYTES) {
        return Status::TooLarge;
    }
    Bytes tmp(len);
    uint32_t x = seed ? seed : 1;
    for (uint32_t i = 0; i < len; i++) {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        tmp[i] = static_cast<uint8_t>((x >> 8) & 0xff);
    }
    return store_put(s, name, tmp.data(), tmp.size());
}
