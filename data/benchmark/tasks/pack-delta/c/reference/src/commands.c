#include "commands.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "checksum.h"
#include "delta_apply.h"
#include "delta_encode.h"
#include "hex.h"
#include "pack.h"
#include "resolver.h"
#include "store.h"
#include "varint.h"

#define MAX_ARGS 12

typedef struct {
    Store store;
    Pack pack;
    Buf out;
} Ctx;

typedef Status (*Handler)(Ctx *ctx, int argc, char **argv);

static Status parse_u32(const char *s, uint32_t *value) {
    size_t n = strlen(s);
    if (n == 0 || n > 10) {
        return ST_BAD_ARGS;
    }
    uint64_t v = 0;
    for (size_t i = 0; i < n; i++) {
        if (s[i] < '0' || s[i] > '9') {
            return ST_BAD_ARGS;
        }
        v = v * 10 + (uint64_t)(s[i] - '0');
    }
    if (v > 0xffffffffu) {
        return ST_BAD_ARGS;
    }
    *value = (uint32_t)v;
    return ST_OK;
}

/* A reference is either @name for a stored buffer or hex data ("-" is empty). */
static Status resolve_ref(const Ctx *ctx, const char *tok, Buf *out) {
    if (tok[0] == '@') {
        const Buf *b = store_get(&ctx->store, tok + 1);
        if (b == NULL) {
            return ST_UNKNOWN_BUF;
        }
        buf_assign(out, b->data, b->len);
        return ST_OK;
    }
    return hex_decode(tok, strlen(tok), out);
}

static void say(Ctx *ctx, const char *fmt, ...) __attribute__((format(printf, 2, 3)));


static void say(Ctx *ctx, const char *fmt, ...) {
    char line[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    buf_append_str(&ctx->out, line);
}

static void say_hex(Ctx *ctx, const Buf *b) {
    hex_encode(b->data, b->len, &ctx->out);
    buf_push(&ctx->out, '\n');
}

static Status need_args(int argc, int n) {
    return argc == n ? ST_OK : ST_BAD_ARGS;
}

static Status cmd_gen(Ctx *ctx, int argc, char **argv) {
    uint32_t len;
    uint32_t seed;
    if (need_args(argc, 4) != ST_OK || parse_u32(argv[2], &len) != ST_OK ||
        parse_u32(argv[3], &seed) != ST_OK) {
        return ST_BAD_ARGS;
    }
    Status st = store_gen(&ctx->store, argv[1], len, seed);
    if (st == ST_OK) {
        say(ctx, "ok %s %u\n", argv[1], len);
    }
    return st;
}

static Status cmd_cat(Ctx *ctx, int argc, char **argv) {
    if (argc < 3) {
        return ST_BAD_ARGS;
    }
    Buf all;
    Buf part;
    buf_init(&all);
    buf_init(&part);
    Status st = ST_OK;
    for (int i = 2; i < argc && st == ST_OK; i++) {
        st = resolve_ref(ctx, argv[i], &part);
        if (st == ST_OK) {
            buf_append(&all, part.data, part.len);
            if (all.len > MAX_BUFFER_BYTES) {
                st = ST_TOO_LARGE;
            }
        }
    }
    if (st == ST_OK) {
        st = store_put(&ctx->store, argv[1], all.data, all.len);
    }
    if (st == ST_OK) {
        say(ctx, "ok %s %zu\n", argv[1], all.len);
    }
    buf_free(&all);
    buf_free(&part);
    return st;
}

static Status cmd_slice(Ctx *ctx, int argc, char **argv) {
    uint32_t off;
    uint32_t len;
    if (need_args(argc, 5) != ST_OK || parse_u32(argv[3], &off) != ST_OK ||
        parse_u32(argv[4], &len) != ST_OK) {
        return ST_BAD_ARGS;
    }
    Buf src;
    buf_init(&src);
    Status st = resolve_ref(ctx, argv[2], &src);
    if (st == ST_OK && (uint64_t)off + len > src.len) {
        st = ST_BAD_ARGS;
    }
    if (st == ST_OK) {
        st = store_put(&ctx->store, argv[1], src.data + off, len);
    }
    if (st == ST_OK) {
        say(ctx, "ok %s %u\n", argv[1], len);
    }
    buf_free(&src);
    return st;
}

static Status cmd_flip(Ctx *ctx, int argc, char **argv) {
    uint32_t pos;
    uint32_t mask;
    if (need_args(argc, 5) != ST_OK || parse_u32(argv[3], &pos) != ST_OK ||
        parse_u32(argv[4], &mask) != ST_OK || mask > 255) {
        return ST_BAD_ARGS;
    }
    Buf src;
    buf_init(&src);
    Status st = resolve_ref(ctx, argv[2], &src);
    if (st == ST_OK && pos >= src.len) {
        st = ST_BAD_ARGS;
    }
    if (st == ST_OK) {
        src.data[pos] ^= (uint8_t)mask;
        st = store_put(&ctx->store, argv[1], src.data, src.len);
    }
    if (st == ST_OK) {
        say(ctx, "ok %s %zu\n", argv[1], src.len);
    }
    buf_free(&src);
    return st;
}

static Status cmd_sum(Ctx *ctx, int argc, char **argv) {
    if (need_args(argc, 2) != ST_OK) {
        return ST_BAD_ARGS;
    }
    Buf b;
    buf_init(&b);
    Status st = resolve_ref(ctx, argv[1], &b);
    if (st == ST_OK) {
        say(ctx, "len=%zu adler=%08x crc=%08x\n", b.len, adler32(b.data, b.len),
            crc32(b.data, b.len));
    }
    buf_free(&b);
    return st;
}

static Status cmd_varint_enc(Ctx *ctx, int argc, char **argv) {
    uint32_t v;
    if (need_args(argc, 2) != ST_OK || parse_u32(argv[1], &v) != ST_OK) {
        return ST_BAD_ARGS;
    }
    Buf b;
    buf_init(&b);
    varint_encode(&b, v);
    say_hex(ctx, &b);
    buf_free(&b);
    return ST_OK;
}

static Status cmd_varint_dec(Ctx *ctx, int argc, char **argv) {
    if (need_args(argc, 2) != ST_OK) {
        return ST_BAD_ARGS;
    }
    Buf b;
    buf_init(&b);
    Status st = resolve_ref(ctx, argv[1], &b);
    if (st == ST_OK) {
        Reader r;
        reader_init(&r, b.data, b.len);
        uint32_t v = 0;
        st = varint_decode(&r, &v);
        if (st == ST_OK) {
            say(ctx, "value=%u used=%zu\n", v, r.pos);
        }
    }
    buf_free(&b);
    return st;
}

/* Reads the two buffers named by argv[a] and argv[b]. */
static Status load_pair(const Ctx *ctx, char **argv, int a, int b, Buf *x, Buf *y) {
    Status st = resolve_ref(ctx, argv[a], x);
    if (st != ST_OK) {
        return st;
    }
    return resolve_ref(ctx, argv[b], y);
}

static Status cmd_delta(Ctx *ctx, int argc, char **argv) {
    if (need_args(argc, 3) != ST_OK) {
        return ST_BAD_ARGS;
    }
    Buf a, b, d;
    buf_init(&a);
    buf_init(&b);
    buf_init(&d);
    Status st = load_pair(ctx, argv, 1, 2, &a, &b);
    if (st == ST_OK) {
        st = delta_encode(a.data, a.len, b.data, b.len, &d);
    }
    if (st == ST_OK) {
        say_hex(ctx, &d);
    }
    buf_free(&a);
    buf_free(&b);
    buf_free(&d);
    return st;
}

static Status cmd_delta_to(Ctx *ctx, int argc, char **argv) {
    if (need_args(argc, 4) != ST_OK) {
        return ST_BAD_ARGS;
    }
    Buf a, b, d;
    buf_init(&a);
    buf_init(&b);
    buf_init(&d);
    Status st = load_pair(ctx, argv, 2, 3, &a, &b);
    if (st == ST_OK) {
        st = delta_encode(a.data, a.len, b.data, b.len, &d);
    }
    if (st == ST_OK) {
        st = store_put(&ctx->store, argv[1], d.data, d.len);
    }
    if (st == ST_OK) {
        say(ctx, "ok %s %zu\n", argv[1], d.len);
    }
    buf_free(&a);
    buf_free(&b);
    buf_free(&d);
    return st;
}

static Status apply_common(Ctx *ctx, char **argv, int summary) {
    Buf a, d, out;
    buf_init(&a);
    buf_init(&d);
    buf_init(&out);
    Status st = load_pair(ctx, argv, 1, 2, &a, &d);
    if (st == ST_OK) {
        st = delta_apply(a.data, a.len, d.data, d.len, &out);
    }
    if (st == ST_OK && summary) {
        say(ctx, "len=%zu adler=%08x crc=%08x\n", out.len, adler32(out.data, out.len),
            crc32(out.data, out.len));
    } else if (st == ST_OK) {
        say_hex(ctx, &out);
    }
    buf_free(&a);
    buf_free(&d);
    buf_free(&out);
    return st;
}

static Status cmd_apply(Ctx *ctx, int argc, char **argv) {
    return need_args(argc, 3) == ST_OK ? apply_common(ctx, argv, 0) : ST_BAD_ARGS;
}

static Status cmd_apply_sum(Ctx *ctx, int argc, char **argv) {
    return need_args(argc, 3) == ST_OK ? apply_common(ctx, argv, 1) : ST_BAD_ARGS;
}

static Status cmd_roundtrip(Ctx *ctx, int argc, char **argv) {
    if (need_args(argc, 3) != ST_OK) {
        return ST_BAD_ARGS;
    }
    Buf a, b, d, out;
    buf_init(&a);
    buf_init(&b);
    buf_init(&d);
    buf_init(&out);
    Status st = load_pair(ctx, argv, 1, 2, &a, &b);
    if (st == ST_OK) {
        st = delta_encode(a.data, a.len, b.data, b.len, &d);
    }
    if (st == ST_OK) {
        st = delta_apply(a.data, a.len, d.data, d.len, &out);
    }
    if (st == ST_OK) {
        int same = out.len == b.len && (b.len == 0 || memcmp(out.data, b.data, b.len) == 0);
        say(ctx, same ? "ok delta=%zu\n" : "mismatch delta=%zu\n", d.len);
    }
    buf_free(&a);
    buf_free(&b);
    buf_free(&d);
    buf_free(&out);
    return st;
}

static Status cmd_ops(Ctx *ctx, int argc, char **argv) {
    if (need_args(argc, 2) != ST_OK) {
        return ST_BAD_ARGS;
    }
    Buf d;
    buf_init(&d);
    Status st = resolve_ref(ctx, argv[1], &d);
    if (st == ST_OK) {
        st = delta_list_ops(d.data, d.len, &ctx->out);
    }
    buf_free(&d);
    return st;
}

static Status cmd_pack_add(Ctx *ctx, int argc, char **argv) {
    if (argc < 4) {
        return ST_BAD_ARGS;
    }
    Buf data;
    buf_init(&data);
    Status st = ST_BAD_ARGS;
    if (strcmp(argv[2], "raw") == 0 && argc == 4) {
        st = resolve_ref(ctx, argv[3], &data);
        if (st == ST_OK) {
            st = pack_add_raw(&ctx->pack, argv[1], data.data, data.len);
        }
    } else if (strcmp(argv[2], "delta") == 0 && argc == 5) {
        st = resolve_ref(ctx, argv[4], &data);
        if (st == ST_OK) {
            st = pack_add_delta(&ctx->pack, argv[1], argv[3], data.data, data.len);
        }
    }
    if (st == ST_OK) {
        say(ctx, "ok %s\n", argv[1]);
    }
    buf_free(&data);
    return st;
}

static Status pack_lookup(const Ctx *ctx, int argc, char **argv, int *idx) {
    if (need_args(argc, 2) != ST_OK) {
        return ST_BAD_ARGS;
    }
    *idx = pack_find(&ctx->pack, argv[1]);
    return *idx < 0 ? ST_UNKNOWN_ID : ST_OK;
}

static Status cmd_pack_get(Ctx *ctx, int argc, char **argv) {
    int idx;
    Status st = pack_lookup(ctx, argc, argv, &idx);
    if (st != ST_OK) {
        return st;
    }
    Buf out;
    buf_init(&out);
    st = resolve_object(&ctx->pack, idx, &out);
    if (st == ST_OK) {
        say_hex(ctx, &out);
    }
    buf_free(&out);
    return st;
}

static Status cmd_pack_sum(Ctx *ctx, int argc, char **argv) {
    int idx;
    Status st = pack_lookup(ctx, argc, argv, &idx);
    if (st != ST_OK) {
        return st;
    }
    Buf out;
    buf_init(&out);
    st = resolve_object(&ctx->pack, idx, &out);
    if (st == ST_OK) {
        say(ctx, "len=%zu adler=%08x crc=%08x\n", out.len, adler32(out.data, out.len),
            crc32(out.data, out.len));
    }
    buf_free(&out);
    return st;
}

static Status cmd_pack_depth(Ctx *ctx, int argc, char **argv) {
    int idx;
    Status st = pack_lookup(ctx, argc, argv, &idx);
    if (st == ST_OK) {
        say(ctx, "depth=%d\n", resolve_depth(&ctx->pack, idx));
    }
    return st;
}

static Status cmd_pack_verify(Ctx *ctx, int argc, char **argv) {
    (void)argv;
    if (need_args(argc, 1) != ST_OK) {
        return ST_BAD_ARGS;
    }
    int bad = -1;
    Status st = resolve_verify(&ctx->pack, &bad);
    if (st == ST_OK) {
        say(ctx, "ok %zu\n", ctx->pack.count);
        return ST_OK;
    }
    say(ctx, "error: %s: %s\n", ctx->pack.objs[bad].id, status_str(st));
    return ST_OK;
}

static const struct {
    const char *name;
    Handler fn;
} COMMANDS[] = {
    {"gen", cmd_gen},           {"cat", cmd_cat},
    {"slice", cmd_slice},       {"flip", cmd_flip},
    {"sum", cmd_sum},           {"varint-enc", cmd_varint_enc},
    {"varint-dec", cmd_varint_dec}, {"delta", cmd_delta},
    {"delta-to", cmd_delta_to}, {"apply", cmd_apply},
    {"apply-sum", cmd_apply_sum}, {"roundtrip", cmd_roundtrip},
    {"ops", cmd_ops},           {"pack-add", cmd_pack_add},
    {"pack-get", cmd_pack_get}, {"pack-sum", cmd_pack_sum},
    {"pack-depth", cmd_pack_depth}, {"pack-verify", cmd_pack_verify},
};

static void run_line(Ctx *ctx, char *line) {
    char *argv[MAX_ARGS];
    int argc = 0;
    char *save = NULL;
    for (char *tok = strtok_r(line, " \t\r", &save); tok != NULL;
         tok = strtok_r(NULL, " \t\r", &save)) {
        if (argc == MAX_ARGS) {
            say(ctx, "error: %s\n", status_str(ST_BAD_ARGS));
            return;
        }
        argv[argc++] = tok;
    }
    if (argc == 0) {
        return;
    }
    for (size_t i = 0; i < sizeof COMMANDS / sizeof COMMANDS[0]; i++) {
        if (strcmp(argv[0], COMMANDS[i].name) == 0) {
            Status st = COMMANDS[i].fn(ctx, argc, argv);
            if (st != ST_OK) {
                say(ctx, "error: %s\n", status_str(st));
            }
            return;
        }
    }
    say(ctx, "error: %s\n", status_str(ST_UNKNOWN_CMD));
}

void run_script(const char *input, size_t len, Buf *out) {
    Ctx ctx;
    store_init(&ctx.store);
    pack_init(&ctx.pack);
    buf_init(&ctx.out);
    char *text = malloc(len + 1);
    if (text == NULL) {
        exit(1);
    }
    memcpy(text, input, len);
    text[len] = '\0';
    char *save = NULL;
    for (char *line = strtok_r(text, "\n", &save); line != NULL;
         line = strtok_r(NULL, "\n", &save)) {
        run_line(&ctx, line);
    }
    buf_append(out, ctx.out.data, ctx.out.len);
    free(text);
    buf_free(&ctx.out);
    pack_free(&ctx.pack);
    store_free(&ctx.store);
}
