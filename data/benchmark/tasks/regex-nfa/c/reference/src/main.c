#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "compiler.h"
#include "parser.h"
#include "sim.h"

typedef struct {
    int active;
    Ast ast;
    Prog prog;
    Sim sim;
} Pattern;

static char *read_all(size_t *len_out) {
    size_t cap = 1 << 16;
    size_t len = 0;
    char *buf = malloc(cap);
    if (!buf) abort();
    size_t n;
    while ((n = fread(buf + len, 1, cap - len, stdin)) > 0) {
        len += n;
        if (len == cap) {
            cap *= 2;
            buf = realloc(buf, cap);
            if (!buf) abort();
        }
    }
    *len_out = len;
    return buf;
}

static void pattern_clear(Pattern *p) {
    if (!p->active) return;
    sim_free(&p->sim);
    prog_free(&p->prog);
    ast_free(&p->ast);
    p->active = 0;
}

static void pattern_load(Pattern *p, const char *src, size_t len) {
    pattern_clear(p);
    ReError err;
    if (parse_regex(src, len, &p->ast, &err) != 0) {
        printf("error: %s at %zu\n", err.reason, err.pos);
        ast_free(&p->ast);
        return;
    }
    if (compile_regex(p->ast.root, &p->prog) != 0) {
        printf("error: pattern too large at 0\n");
        ast_free(&p->ast);
        return;
    }
    sim_init(&p->sim, &p->prog);
    p->active = 1;
}

static void run_command(Pattern *p, const char *word, size_t wlen, const char *arg, size_t alen) {
    if (!p->active) return;
    if (wlen == 5 && memcmp(word, "match", 5) == 0) {
        puts(sim_full_match(&p->sim, arg, alen) ? "yes" : "no");
    } else if (wlen == 6 && memcmp(word, "search", 6) == 0) {
        size_t s, e;
        if (sim_search(&p->sim, arg, alen, 0, &s, &e)) {
            printf("found %zu %zu\n", s, e);
        } else {
            puts("none");
        }
    } else if (wlen == 5 && memcmp(word, "count", 5) == 0) {
        printf("%zu\n", sim_count(&p->sim, arg, alen));
    }
}

static void handle_line(Pattern *p, const char *line, size_t len) {
    size_t wlen = 0;
    while (wlen < len && line[wlen] != ' ') wlen++;
    const char *arg = line + wlen;
    size_t alen = len - wlen;
    if (alen > 0) {
        arg++;
        alen--;
    }
    if (wlen == 7 && memcmp(line, "pattern", 7) == 0) {
        pattern_load(p, arg, alen);
    } else {
        run_command(p, line, wlen, arg, alen);
    }
}

int main(void) {
    size_t len;
    char *input = read_all(&len);
    Pattern pat;
    memset(&pat, 0, sizeof pat);
    size_t start = 0;
    while (start < len) {
        size_t end = start;
        while (end < len && input[end] != '\n') end++;
        handle_line(&pat, input + start, end - start);
        start = end + 1;
    }
    pattern_clear(&pat);
    free(input);
    return 0;
}
