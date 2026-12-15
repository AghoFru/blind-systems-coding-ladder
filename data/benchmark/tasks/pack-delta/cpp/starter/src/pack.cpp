#include "pack.hpp"

#include "delta_format.hpp"

int pack_find(const Pack &p, const std::string &id) {
    for (size_t i = 0; i < p.objs.size(); i++) {
        if (p.objs[i].id == id) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool pack_valid_id(const std::string &id) {
    if (id.empty() || id.size() > MAX_ID_LEN) {
        return false;
    }
    for (char c : id) {
        bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                  c == '_' || c == '-';
        if (!ok) {
            return false;
        }
    }
    return true;
}

static Status pack_check_new(const Pack &p, const std::string &id) {
    if (!pack_valid_id(id)) {
        return Status::BadName;
    }
    if (pack_find(p, id) >= 0) {
        return Status::DupId;
    }
    if (p.objs.size() >= MAX_OBJECTS) {
        return Status::TooLarge;
    }
    return Status::Ok;
}

Status pack_add_raw(Pack &p, const std::string &id, const uint8_t *data, size_t len) {
    Status st = pack_check_new(p, id);
    if (st != Status::Ok) {
        return st;
    }
    PackObject obj;
    obj.id = id;
    obj.kind = ObjKind::Raw;
    obj.base = -1;
    obj.size = static_cast<uint32_t>(len);
    bytes_append(obj.payload, data, len);
    p.objs.push_back(std::move(obj));
    return Status::Ok;
}

Status pack_add_delta(Pack &p, const std::string &id, const std::string &base_id,
                      const uint8_t *delta, size_t len) {
    int base = pack_find(p, base_id);
    if (base < 0) {
        return Status::UnknownBase;
    }
    Reader r(delta, len);
    DeltaHeader hdr;
    Status st = delta_read_header(r, hdr);
    if (st != Status::Ok) {
        return st;
    }
    if (hdr.src_size != p.objs[static_cast<size_t>(base)].size) {
        return Status::BaseSize;
    }
    st = pack_check_new(p, id);
    if (st != Status::Ok) {
        return st;
    }
    PackObject obj;
    obj.id = id;
    obj.kind = ObjKind::Delta;
    obj.base = base;
    obj.size = hdr.dst_size;
    bytes_append(obj.payload, delta, len);
    p.objs.push_back(std::move(obj));
    return Status::Ok;
}
