#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cache.h"
#include "dump.h"
#include "expiry.h"
#include "parser.h"
#include "stats.h"

#define LINE_LIMIT 4096

static void run_set(Cache *c, const Command *cmd) {
    if (cache_set(c, cmd->key, cmd->value, cmd->num_a) == SET_TOO_LARGE) {
        puts("ERR too large");
    } else {
        puts("OK");
    }
}

static void run_get(Cache *c, const Command *cmd) {
    const char *v = cache_get(c, cmd->key);
    if (v == NULL) {
        puts("MISS");
    } else {
        printf("VALUE %s\n", v);
    }
}

static void run_stats(Cache *c) {
    char buf[256];
    expiry_reap(c);
    stats_format(&c->stats, list_len(&c->list), c->used_bytes, buf, sizeof(buf));
    puts(buf);
}

static void run_dump(Cache *c) {
    expiry_reap(c);
    dump_cache(c, stdout);
}

static void execute(Cache *c, const Command *cmd) {
    switch (cmd->kind) {
    case CMD_BLANK:
        break;
    case CMD_BAD:
        puts("ERR bad command");
        break;
    case CMD_CAP:
        cache_set_capacity(c, (size_t)cmd->num_a, cmd->num_b);
        puts("OK");
        break;
    case CMD_TICK:
        cache_tick(c, cmd->num_a);
        puts("OK");
        break;
    case CMD_SET:
        run_set(c, cmd);
        break;
    case CMD_GET:
        run_get(c, cmd);
        break;
    case CMD_TOUCH:
        puts(cache_touch(c, cmd->key, cmd->num_a) ? "OK" : "NOTFOUND");
        break;
    case CMD_DEL:
        puts(cache_del(c, cmd->key) ? "OK" : "NOTFOUND");
        break;
    case CMD_STATS:
        run_stats(c);
        break;
    case CMD_DUMP:
        run_dump(c);
        break;
    }
}

/* Lines longer than the limit are rejected as one bad command, not split. */
static int read_line(FILE *in, char *buf, size_t cap, int *too_long) {
    *too_long = 0;
    if (fgets(buf, (int)cap, in) == NULL) {
        return 0;
    }
    size_t n = strlen(buf);
    if (n == cap - 1 && buf[n - 1] != '\n') {
        int ch;
        *too_long = 1;
        while ((ch = fgetc(in)) != EOF && ch != '\n') {
        }
    }
    return 1;
}

int main(void) {
    Cache cache;
    char line[LINE_LIMIT];
    int too_long = 0;
    cache_init(&cache);
    while (read_line(stdin, line, sizeof(line), &too_long)) {
        Command cmd;
        if (too_long) {
            puts("ERR bad command");
            continue;
        }
        parse_line(line, &cmd);
        execute(&cache, &cmd);
    }
    if (!cache_audit(&cache)) {
        fputs("ERR invariant\n", stderr);
    }
    cache_free(&cache);
    return 0;
}
