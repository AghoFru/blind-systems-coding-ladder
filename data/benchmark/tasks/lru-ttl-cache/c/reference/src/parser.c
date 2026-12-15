#include "parser.h"

#include <ctype.h>
#include <string.h>

#define MAX_TOKENS 5
#define MAX_DIGITS 10

typedef struct {
    const char *start;
    size_t len;
} Token;

static int split_tokens(const char *line, Token *tokens, int max_tokens) {
    int count = 0;
    const char *p = line;
    while (*p != '\0') {
        while (*p != '\0' && isspace((unsigned char)*p)) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        const char *begin = p;
        while (*p != '\0' && !isspace((unsigned char)*p)) {
            p++;
        }
        if (count >= max_tokens) {
            return max_tokens + 1;
        }
        tokens[count].start = begin;
        tokens[count].len = (size_t)(p - begin);
        count++;
    }
    return count;
}

static int token_is(const Token *t, const char *word) {
    size_t n = strlen(word);
    return t->len == n && memcmp(t->start, word, n) == 0;
}

static int parse_number(const Token *t, int64_t *out) {
    if (t->len == 0 || t->len > MAX_DIGITS) {
        return 0;
    }
    int64_t v = 0;
    for (size_t i = 0; i < t->len; i++) {
        char ch = t->start[i];
        if (ch < '0' || ch > '9') {
            return 0;
        }
        v = v * 10 + (ch - '0');
    }
    if (v > MAX_NUMBER) {
        return 0;
    }
    *out = v;
    return 1;
}

static int copy_token(const Token *t, char *dst, size_t max_len) {
    if (t->len == 0 || t->len > max_len) {
        return 0;
    }
    memcpy(dst, t->start, t->len);
    dst[t->len] = '\0';
    return 1;
}

static void mark_bad(Command *out) {
    out->kind = CMD_BAD;
}

static void parse_cap(const Token *tk, Command *out) {
    if (!parse_number(&tk[1], &out->num_a) || !parse_number(&tk[2], &out->num_b)) {
        mark_bad(out);
        return;
    }
    if (out->num_a < 1 || out->num_b < 1) {
        mark_bad(out);
        return;
    }
    out->kind = CMD_CAP;
}

static void parse_set(const Token *tk, Command *out) {
    if (!copy_token(&tk[1], out->key, MAX_KEY_LEN) ||
        !copy_token(&tk[2], out->value, MAX_VALUE_LEN) ||
        !parse_number(&tk[3], &out->num_a)) {
        mark_bad(out);
        return;
    }
    out->kind = CMD_SET;
}

static void parse_touch(const Token *tk, Command *out) {
    if (!copy_token(&tk[1], out->key, MAX_KEY_LEN) || !parse_number(&tk[2], &out->num_a)) {
        mark_bad(out);
        return;
    }
    out->kind = CMD_TOUCH;
}

static void parse_keyed(const Token *tk, CommandKind kind, Command *out) {
    if (!copy_token(&tk[1], out->key, MAX_KEY_LEN)) {
        mark_bad(out);
        return;
    }
    out->kind = kind;
}

static void parse_tick(const Token *tk, Command *out) {
    if (!parse_number(&tk[1], &out->num_a)) {
        mark_bad(out);
        return;
    }
    out->kind = CMD_TICK;
}

void parse_line(const char *line, Command *out) {
    Token tk[MAX_TOKENS + 1];
    memset(out, 0, sizeof(*out));
    int n = split_tokens(line, tk, MAX_TOKENS);
    if (n == 0) {
        out->kind = CMD_BLANK;
        return;
    }
    mark_bad(out);
    if (n > MAX_TOKENS) {
        return;
    }
    if (token_is(&tk[0], "cap") && n == 3) {
        parse_cap(tk, out);
    } else if (token_is(&tk[0], "tick") && n == 2) {
        parse_tick(tk, out);
    } else if (token_is(&tk[0], "set") && n == 4) {
        parse_set(tk, out);
    } else if (token_is(&tk[0], "get") && n == 2) {
        parse_keyed(tk, CMD_GET, out);
    } else if (token_is(&tk[0], "touch") && n == 3) {
        parse_touch(tk, out);
    } else if (token_is(&tk[0], "del") && n == 2) {
        parse_keyed(tk, CMD_DEL, out);
    } else if (token_is(&tk[0], "stats") && n == 1) {
        out->kind = CMD_STATS;
    } else if (token_is(&tk[0], "dump") && n == 1) {
        out->kind = CMD_DUMP;
    }
}
