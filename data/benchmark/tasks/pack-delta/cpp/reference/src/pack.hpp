#pragma once

#include <string>
#include <vector>

#include "bytes.hpp"

constexpr size_t MAX_ID_LEN = 32;
constexpr size_t MAX_OBJECTS = 1024;

enum class ObjKind { Raw, Delta };

struct PackObject {
    std::string id;
    ObjKind kind = ObjKind::Raw;
    int base = -1;  // index of the base object, -1 for raw objects
    Bytes payload;  // raw bytes, or the delta for delta objects
    uint32_t size = 0;  // size of the resolved content
};

struct Pack {
    std::vector<PackObject> objs;
};

// Returns the object index for id, or -1.
int pack_find(const Pack &p, const std::string &id);
bool pack_valid_id(const std::string &id);
Status pack_add_raw(Pack &p, const std::string &id, const uint8_t *data, size_t len);
// The base must exist and its size must match the delta header. The delta is not applied.
Status pack_add_delta(Pack &p, const std::string &id, const std::string &base_id,
                      const uint8_t *delta, size_t len);
