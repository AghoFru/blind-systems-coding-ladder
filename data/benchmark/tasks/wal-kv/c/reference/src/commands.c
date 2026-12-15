#include "commands.h"

#include <string.h>

#define MAX_TOKENS 16

typedef struct {
    const unsigned char *p;
    size_t n;
} Token;

void session_init(Session *s) {
    wal_init(&s->wal);
    db_init(&s->db);
}

void session_free(Session *s) {
    wal_free(&s->wal);
    db_free(&s->db);
}

static void say(FILE *out, const char *text) {
    fputs(text, out);
    fputc('\n', out);
}

/* Splits at runs of spaces. Returns the token count, which may exceed MAX_TOKENS. */
static size_t tokenize(const unsigned char *line, size_t len, Token *tok) {
    size_t count = 0;
    size_t i = 0;
    while (i < len) {
        while (i < len && line[i] == ' ') {
            i++;
        }
        if (i >= len) {
            break;
        }
        size_t start = i;
        while (i < len && line[i] != ' ') {
            i++;
        }
        if (count < MAX_TOKENS) {
            tok[count].p = line + start;
            tok[count].n = i - start;
        }
        count++;
    }
    return count;
}

static int is_cmd(const Token *t, const char *name) {
    return t->n == strlen(name) && memcmp(t->p, name, t->n) == 0;
}

/* Parses 1 to 9 ASCII digits. */
static int parse_number(const Token *t, size_t *out) {
    if (t->n < 1 || t->n > 9) {
        return 0;
    }
    size_t v = 0;
    for (size_t i = 0; i < t->n; i++) {
        if (t->p[i] < '0' || t->p[i] > '9') {
            return 0;
        }
        v = v * 10 + (size_t)(t->p[i] - '0');
    }
    *out = v;
    return 1;
}

static void print_entry(FILE *out, const Entry *e) {
    fwrite(e->key, 1, e->klen, out);
    fputc('=', out);
    fwrite(e->val, 1, e->vlen, out);
    fputc('\n', out);
}

static void cmd_get(Session *s, const Token *a, FILE *out) {
    const Entry *e = map_find(db_visible(&s->db), a[0].p, a[0].n);
    if (e) {
        print_entry(out, e);
    } else {
        fwrite(a[0].p, 1, a[0].n, out);
        say(out, " not found");
    }
}

static void cmd_scan(Session *s, const Token *a, size_t argc, FILE *out) {
    const Map *m = db_visible(&s->db);
    size_t shown = 0;
    for (size_t i = 0; i < m->count; i++) {
        const Entry *e = &m->items[i];
        if (argc == 1 && (e->klen < a[0].n || memcmp(e->key, a[0].p, a[0].n) != 0)) {
            continue;
        }
        print_entry(out, e);
        shown++;
    }
    if (shown == 0) {
        say(out, "(none)");
    }
}

static void cmd_txn(Session *s, int type, FILE *out) {
    if (type == REC_BEGIN) {
        if (s->db.active) {
            say(out, "error: transaction already active");
            return;
        }
        db_begin(&s->db);
    } else {
        if (!s->db.active) {
            say(out, "error: no active transaction");
            return;
        }
        if (type == REC_COMMIT) {
            db_commit(&s->db);
        } else {
            db_abort(&s->db);
        }
    }
    wal_log_marker(&s->wal, type);
    say(out, "ok");
}

static void cmd_crash(Session *s, size_t n, FILE *out) {
    wal_truncate(&s->wal, n);
    wal_recover(&s->wal, &s->db);
    fprintf(out, "recovered keys=%zu size=%zu\n", s->db.committed.count, wal_size(&s->wal));
}

static void cmd_simple(Session *s, const Token *name, const Token *a, size_t argc, FILE *out) {
    size_t num = 0;
    if (is_cmd(name, "put") && argc == 2) {
        wal_log_put(&s->wal, a[0].p, a[0].n, a[1].p, a[1].n);
        db_put(&s->db, a[0].p, a[0].n, a[1].p, a[1].n);
        say(out, "ok");
    } else if (is_cmd(name, "del") && argc == 1) {
        wal_log_del(&s->wal, a[0].p, a[0].n);
        db_del(&s->db, a[0].p, a[0].n);
        say(out, "ok");
    } else if (is_cmd(name, "get") && argc == 1) {
        cmd_get(s, a, out);
    } else if (is_cmd(name, "scan") && argc <= 1) {
        cmd_scan(s, a, argc, out);
    } else if (is_cmd(name, "logsize") && argc == 0) {
        fprintf(out, "logsize %zu\n", wal_size(&s->wal));
    } else if (is_cmd(name, "checkpoint") && argc == 0) {
        if (s->db.active) {
            say(out, "error: transaction active");
        } else {
            wal_checkpoint(&s->wal, &s->db);
            say(out, "ok");
        }
    } else if ((is_cmd(name, "corrupt") || is_cmd(name, "crash")) && argc == 1 &&
               parse_number(&a[0], &num)) {
        if (is_cmd(name, "crash")) {
            cmd_crash(s, num, out);
        } else if (wal_flip(&s->wal, num)) {
            say(out, "ok");
        } else {
            say(out, "error: offset out of range");
        }
    } else {
        say(out, "error: bad arguments");
    }
}

static int known_command(const Token *t) {
    static const char *const names[] = {"put",   "del",   "get",        "scan",    "logsize",
                                        "crash", "begin", "commit",     "abort",   "checkpoint",
                                        "corrupt"};
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        if (is_cmd(t, names[i])) {
            return 1;
        }
    }
    return 0;
}

void session_run_line(Session *s, const unsigned char *line, size_t len, FILE *out) {
    Token tok[MAX_TOKENS];
    size_t count = tokenize(line, len, tok);
    if (count == 0) {
        return;
    }
    if (!known_command(&tok[0])) {
        say(out, "error: unknown command");
        return;
    }
    size_t argc = count - 1;
    if (argc >= MAX_TOKENS) {
        say(out, "error: bad arguments");
        return;
    }
    int txn = is_cmd(&tok[0], "begin") ? REC_BEGIN
              : is_cmd(&tok[0], "commit") ? REC_COMMIT
              : is_cmd(&tok[0], "abort") ? REC_ABORT : 0;
    if (txn != 0 && argc == 0) {
        cmd_txn(s, txn, out);
    } else if (txn != 0) {
        say(out, "error: bad arguments");
    } else {
        cmd_simple(s, &tok[0], &tok[1], argc, out);
    }
}
