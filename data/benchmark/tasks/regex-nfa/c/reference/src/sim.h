#ifndef SIM_H
#define SIM_H

#include <stddef.h>
#include <stdint.h>

#include "compiler.h"

typedef struct {
    int pc;
    size_t start;
} Thread;

typedef struct {
    Thread *items;
    size_t n;
} ThreadList;

typedef struct {
    const Prog *prog;
    ThreadList cur;
    ThreadList next;
    uint32_t *seen;
    uint32_t stamp;
    int *stack;
} Sim;

void sim_init(Sim *sim, const Prog *prog);
void sim_free(Sim *sim);

/* Whole-string match. */
int sim_full_match(Sim *sim, const char *text, size_t len);
/* Leftmost-longest match that starts at or after from. Returns 1 and sets *s, *e if found. */
int sim_search(Sim *sim, const char *text, size_t len, size_t from, size_t *s, size_t *e);
/* Number of non-overlapping leftmost-longest matches. */
size_t sim_count(Sim *sim, const char *text, size_t len);

#endif
