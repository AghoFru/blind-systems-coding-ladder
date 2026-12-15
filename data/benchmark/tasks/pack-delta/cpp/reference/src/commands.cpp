#include "commands.hpp"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "checksum.hpp"
#include "delta_apply.hpp"
#include "delta_encode.hpp"
#include "hex.hpp"
#include "pack.hpp"
#include "resolver.hpp"
#include "store.hpp"
#include "varint.hpp"

namespace {

constexpr size_t MAX_ARGS = 12;

struct Ctx {
    Store store;
    Pack pack;
    std::string out;
};

using Args = std::vector<std::string>;
using Handler = Status (*)(Ctx &ctx, const Args &argv);

Status parse_u32(const std::string &s, uint32_t &value) {
    if (s.empty() || s.size() > 10) {
        return Status::BadArgs;
    }
    uint64_t v = 0;
    for (char c : s) {
        if (c < '0' || c > '9') {
            return Status::BadArgs;
        }
        v = v * 10 + static_cast<uint64_t>(c - '0');
    }
    if (v > 0xffffffffu) {
        return Status::BadArgs;
    }
    value = static_cast<uint32_t>(v);
    return Status::Ok;
}

// A reference is either @name for a stored buffer or hex data ("-" is empty).
Status resolve_ref(const Ctx &ctx, const std::string &tok, Bytes &out) {
    if (!tok.empty() && tok[0] == '@') {
        const Bytes *b = store_get(ctx.store, tok.substr(1));
        if (b == nullptr) {
            return Status::UnknownBuf;
        }
        out = *b;
        return Status::Ok;
    }
    return hex_decode(tok, out);
}

void say(Ctx &ctx, const char *fmt, ...) __attribute__((format(printf, 2, 3)));

void say(Ctx &ctx, const char *fmt, ...) {
    char line[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    ctx.out += line;
}

void say_hex(Ctx &ctx, const Bytes &b) {
    hex_encode(b.data(), b.size(), ctx.out);
    ctx.out.push_back('\n');
}

void say_sum(Ctx &ctx, const Bytes &b) {
    say(ctx, "len=%zu adler=%08x crc=%08x\n", b.size(), adler32(b.data(), b.size()),
        crc32(b.data(), b.size()));
}

Status need_args(const Args &argv, size_t n) {
    return argv.size() == n ? Status::Ok : Status::BadArgs;
}

Status cmd_gen(Ctx &ctx, const Args &argv) {
    uint32_t len;
    uint32_t seed;
    if (need_args(argv, 4) != Status::Ok || parse_u32(argv[2], len) != Status::Ok ||
        parse_u32(argv[3], seed) != Status::Ok) {
        return Status::BadArgs;
    }
    Status st = store_gen(ctx.store, argv[1], len, seed);
    if (st == Status::Ok) {
        say(ctx, "ok %s %u\n", argv[1].c_str(), len);
    }
    return st;
}

Status cmd_cat(Ctx &ctx, const Args &argv) {
    if (argv.size() < 3) {
        return Status::BadArgs;
    }
    Bytes all;
    Bytes part;
    Status st = Status::Ok;
    for (size_t i = 2; i < argv.size() && st == Status::Ok; i++) {
        st = resolve_ref(ctx, argv[i], part);
        if (st == Status::Ok) {
            bytes_append(all, part.data(), part.size());
            if (all.size() > MAX_BUFFER_BYTES) {
                st = Status::TooLarge;
            }
        }
    }
    if (st == Status::Ok) {
        st = store_put(ctx.store, argv[1], all.data(), all.size());
    }
    if (st == Status::Ok) {
        say(ctx, "ok %s %zu\n", argv[1].c_str(), all.size());
    }
    return st;
}

Status cmd_slice(Ctx &ctx, const Args &argv) {
    uint32_t off;
    uint32_t len;
    if (need_args(argv, 5) != Status::Ok || parse_u32(argv[3], off) != Status::Ok ||
        parse_u32(argv[4], len) != Status::Ok) {
        return Status::BadArgs;
    }
    Bytes src;
    Status st = resolve_ref(ctx, argv[2], src);
    if (st == Status::Ok && static_cast<uint64_t>(off) + len > src.size()) {
        st = Status::BadArgs;
    }
    if (st == Status::Ok) {
        st = store_put(ctx.store, argv[1], src.data() + off, len);
    }
    if (st == Status::Ok) {
        say(ctx, "ok %s %u\n", argv[1].c_str(), len);
    }
    return st;
}

Status cmd_flip(Ctx &ctx, const Args &argv) {
    uint32_t pos;
    uint32_t mask;
    if (need_args(argv, 5) != Status::Ok || parse_u32(argv[3], pos) != Status::Ok ||
        parse_u32(argv[4], mask) != Status::Ok || mask > 255) {
        return Status::BadArgs;
    }
    Bytes src;
    Status st = resolve_ref(ctx, argv[2], src);
    if (st == Status::Ok && pos >= src.size()) {
        st = Status::BadArgs;
    }
    if (st == Status::Ok) {
        src[pos] ^= static_cast<uint8_t>(mask);
        st = store_put(ctx.store, argv[1], src.data(), src.size());
    }
    if (st == Status::Ok) {
        say(ctx, "ok %s %zu\n", argv[1].c_str(), src.size());
    }
    return st;
}

Status cmd_sum(Ctx &ctx, const Args &argv) {
    if (need_args(argv, 2) != Status::Ok) {
        return Status::BadArgs;
    }
    Bytes b;
    Status st = resolve_ref(ctx, argv[1], b);
    if (st == Status::Ok) {
        say_sum(ctx, b);
    }
    return st;
}

Status cmd_varint_enc(Ctx &ctx, const Args &argv) {
    uint32_t v;
    if (need_args(argv, 2) != Status::Ok || parse_u32(argv[1], v) != Status::Ok) {
        return Status::BadArgs;
    }
    Bytes b;
    varint_encode(b, v);
    say_hex(ctx, b);
    return Status::Ok;
}

Status cmd_varint_dec(Ctx &ctx, const Args &argv) {
    if (need_args(argv, 2) != Status::Ok) {
        return Status::BadArgs;
    }
    Bytes b;
    Status st = resolve_ref(ctx, argv[1], b);
    if (st == Status::Ok) {
        Reader r(b.data(), b.size());
        uint32_t v = 0;
        st = varint_decode(r, v);
        if (st == Status::Ok) {
            say(ctx, "value=%u used=%zu\n", v, r.pos());
        }
    }
    return st;
}

// Reads the two buffers named by argv[a] and argv[b].
Status load_pair(const Ctx &ctx, const Args &argv, size_t a, size_t b, Bytes &x, Bytes &y) {
    Status st = resolve_ref(ctx, argv[a], x);
    if (st != Status::Ok) {
        return st;
    }
    return resolve_ref(ctx, argv[b], y);
}

Status cmd_delta(Ctx &ctx, const Args &argv) {
    if (need_args(argv, 3) != Status::Ok) {
        return Status::BadArgs;
    }
    Bytes a, b, d;
    Status st = load_pair(ctx, argv, 1, 2, a, b);
    if (st == Status::Ok) {
        st = delta_encode(a.data(), a.size(), b.data(), b.size(), d);
    }
    if (st == Status::Ok) {
        say_hex(ctx, d);
    }
    return st;
}

Status cmd_delta_to(Ctx &ctx, const Args &argv) {
    if (need_args(argv, 4) != Status::Ok) {
        return Status::BadArgs;
    }
    Bytes a, b, d;
    Status st = load_pair(ctx, argv, 2, 3, a, b);
    if (st == Status::Ok) {
        st = delta_encode(a.data(), a.size(), b.data(), b.size(), d);
    }
    if (st == Status::Ok) {
        st = store_put(ctx.store, argv[1], d.data(), d.size());
    }
    if (st == Status::Ok) {
        say(ctx, "ok %s %zu\n", argv[1].c_str(), d.size());
    }
    return st;
}

Status apply_common(Ctx &ctx, const Args &argv, bool summary) {
    Bytes a, d, out;
    Status st = load_pair(ctx, argv, 1, 2, a, d);
    if (st == Status::Ok) {
        st = delta_apply(a.data(), a.size(), d.data(), d.size(), out);
    }
    if (st == Status::Ok && summary) {
        say_sum(ctx, out);
    } else if (st == Status::Ok) {
        say_hex(ctx, out);
    }
    return st;
}

Status cmd_apply(Ctx &ctx, const Args &argv) {
    return need_args(argv, 3) == Status::Ok ? apply_common(ctx, argv, false) : Status::BadArgs;
}

Status cmd_apply_sum(Ctx &ctx, const Args &argv) {
    return need_args(argv, 3) == Status::Ok ? apply_common(ctx, argv, true) : Status::BadArgs;
}

Status cmd_roundtrip(Ctx &ctx, const Args &argv) {
    if (need_args(argv, 3) != Status::Ok) {
        return Status::BadArgs;
    }
    Bytes a, b, d, out;
    Status st = load_pair(ctx, argv, 1, 2, a, b);
    if (st == Status::Ok) {
        st = delta_encode(a.data(), a.size(), b.data(), b.size(), d);
    }
    if (st == Status::Ok) {
        st = delta_apply(a.data(), a.size(), d.data(), d.size(), out);
    }
    if (st == Status::Ok) {
        bool same = out == b;
        say(ctx, same ? "ok delta=%zu\n" : "mismatch delta=%zu\n", d.size());
    }
    return st;
}

Status cmd_ops(Ctx &ctx, const Args &argv) {
    if (need_args(argv, 2) != Status::Ok) {
        return Status::BadArgs;
    }
    Bytes d;
    Status st = resolve_ref(ctx, argv[1], d);
    if (st == Status::Ok) {
        st = delta_list_ops(d.data(), d.size(), ctx.out);
    }
    return st;
}

Status cmd_pack_add(Ctx &ctx, const Args &argv) {
    if (argv.size() < 4) {
        return Status::BadArgs;
    }
    Bytes data;
    Status st = Status::BadArgs;
    if (argv[2] == "raw" && argv.size() == 4) {
        st = resolve_ref(ctx, argv[3], data);
        if (st == Status::Ok) {
            st = pack_add_raw(ctx.pack, argv[1], data.data(), data.size());
        }
    } else if (argv[2] == "delta" && argv.size() == 5) {
        st = resolve_ref(ctx, argv[4], data);
        if (st == Status::Ok) {
            st = pack_add_delta(ctx.pack, argv[1], argv[3], data.data(), data.size());
        }
    }
    if (st == Status::Ok) {
        say(ctx, "ok %s\n", argv[1].c_str());
    }
    return st;
}

Status pack_lookup(const Ctx &ctx, const Args &argv, int &idx) {
    if (need_args(argv, 2) != Status::Ok) {
        return Status::BadArgs;
    }
    idx = pack_find(ctx.pack, argv[1]);
    return idx < 0 ? Status::UnknownId : Status::Ok;
}

Status cmd_pack_get(Ctx &ctx, const Args &argv) {
    int idx;
    Status st = pack_lookup(ctx, argv, idx);
    if (st != Status::Ok) {
        return st;
    }
    Bytes out;
    st = resolve_object(ctx.pack, idx, out);
    if (st == Status::Ok) {
        say_hex(ctx, out);
    }
    return st;
}

Status cmd_pack_sum(Ctx &ctx, const Args &argv) {
    int idx;
    Status st = pack_lookup(ctx, argv, idx);
    if (st != Status::Ok) {
        return st;
    }
    Bytes out;
    st = resolve_object(ctx.pack, idx, out);
    if (st == Status::Ok) {
        say_sum(ctx, out);
    }
    return st;
}

Status cmd_pack_depth(Ctx &ctx, const Args &argv) {
    int idx;
    Status st = pack_lookup(ctx, argv, idx);
    if (st == Status::Ok) {
        say(ctx, "depth=%d\n", resolve_depth(ctx.pack, idx));
    }
    return st;
}

Status cmd_pack_verify(Ctx &ctx, const Args &argv) {
    if (need_args(argv, 1) != Status::Ok) {
        return Status::BadArgs;
    }
    int bad = -1;
    Status st = resolve_verify(ctx.pack, bad);
    if (st == Status::Ok) {
        say(ctx, "ok %zu\n", ctx.pack.objs.size());
        return Status::Ok;
    }
    say(ctx, "error: %s: %s\n", ctx.pack.objs[static_cast<size_t>(bad)].id.c_str(),
        status_str(st));
    return Status::Ok;
}

struct CommandEntry {
    const char *name;
    Handler fn;
};

const CommandEntry COMMANDS[] = {
    {"gen", cmd_gen},
    {"cat", cmd_cat},
    {"slice", cmd_slice},
    {"flip", cmd_flip},
    {"sum", cmd_sum},
    {"varint-enc", cmd_varint_enc},
    {"varint-dec", cmd_varint_dec},
    {"delta", cmd_delta},
    {"delta-to", cmd_delta_to},
    {"apply", cmd_apply},
    {"apply-sum", cmd_apply_sum},
    {"roundtrip", cmd_roundtrip},
    {"ops", cmd_ops},
    {"pack-add", cmd_pack_add},
    {"pack-get", cmd_pack_get},
    {"pack-sum", cmd_pack_sum},
    {"pack-depth", cmd_pack_depth},
    {"pack-verify", cmd_pack_verify},
};

// Splits on spaces, tabs and carriage returns. Returns false past MAX_ARGS tokens.
bool tokenize(std::string_view line, Args &argv) {
    size_t i = 0;
    while (i < line.size()) {
        while (i < line.size() && (line[i] == ' ' || line[i] == '\t' || line[i] == '\r')) {
            i++;
        }
        if (i >= line.size()) {
            break;
        }
        size_t start = i;
        while (i < line.size() && line[i] != ' ' && line[i] != '\t' && line[i] != '\r') {
            i++;
        }
        if (argv.size() == MAX_ARGS) {
            return false;
        }
        argv.emplace_back(line.substr(start, i - start));
    }
    return true;
}

void run_line(Ctx &ctx, std::string_view line) {
    Args argv;
    if (!tokenize(line, argv)) {
        say(ctx, "error: %s\n", status_str(Status::BadArgs));
        return;
    }
    if (argv.empty()) {
        return;
    }
    for (const CommandEntry &entry : COMMANDS) {
        if (argv[0] == entry.name) {
            Status st = entry.fn(ctx, argv);
            if (st != Status::Ok) {
                say(ctx, "error: %s\n", status_str(st));
            }
            return;
        }
    }
    say(ctx, "error: %s\n", status_str(Status::UnknownCmd));
}

}  // namespace

std::string run_script(std::string_view input) {
    Ctx ctx;
    size_t pos = 0;
    while (pos < input.size()) {
        size_t end = input.find('\n', pos);
        if (end == std::string_view::npos) {
            end = input.size();
        }
        if (end > pos) {
            run_line(ctx, input.substr(pos, end - pos));
        }
        pos = end + 1;
    }
    return ctx.out;
}
