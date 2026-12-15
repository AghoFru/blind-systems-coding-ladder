#include "sim.h"

#include <stdlib.h>
#include <string.h>

static void *xcalloc(size_t n, size_t size) {
    void *p = calloc(n ? n : 1, size);
    if (!p) abort();
    return p;
}

void sim_init(Sim *sim, const Prog *prog) {
    sim->prog = prog;
    sim->cur.items = xcalloc(prog->count, sizeof(Thread));
    sim->next.items = xcalloc(prog->count, sizeof(Thread));
    sim->cur.n = sim->next.n = 0;
    sim->seen = xcalloc(prog->count, sizeof(uint32_t));
    sim->stamp = 0;
    sim->stack = xcalloc(2 * prog->count + 2, sizeof(int));
}

void sim_free(Sim *sim) {
    free(sim->cur.items);
    free(sim->next.items);
    free(sim->seen);
    free(sim->stack);
    memset(sim, 0, sizeof *sim);
}

/* Starts a new generation of visited marks. */
static void new_stamp(Sim *sim) {
    if (sim->stamp == UINT32_MAX) {
        memset(sim->seen, 0, sim->prog->count * sizeof(uint32_t));
        sim->stamp = 0;
    }
    sim->stamp++;
}

/* Follows empty transitions from pc at text position pos. Threads that reach a state
 * earlier in the list win, which keeps the smallest start for every state. */
static void add_thread(Sim *sim, ThreadList *list, int pc, size_t start, size_t pos, size_t len) {
    int *stack = sim->stack;
    size_t top = 0;
    stack[top++] = pc;
    while (top > 0) {
        int cur = stack[--top];
        if (sim->seen[cur] == sim->stamp) continue;
        sim->seen[cur] = sim->stamp;
        const Inst *in = &sim->prog->insts[cur];
        switch (in->op) {
            case I_JMP:
                stack[top++] = in->x;
                break;
            case I_SPLIT:
                stack[top++] = in->y;
                stack[top++] = in->x;
                break;
            case I_BOL:
                if (pos == 0) stack[top++] = cur + 1;
                break;
            case I_EOL:
                if (pos == len) stack[top++] = cur + 1;
                break;
            case I_SET:
            case I_MATCH:
                list->items[list->n].pc = cur;
                list->items[list->n].start = start;
                list->n++;
                break;
        }
    }
}

static void swap_lists(Sim *sim) {
    ThreadList t = sim->cur;
    sim->cur = sim->next;
    sim->next = t;
    sim->next.n = 0;
}

int sim_full_match(Sim *sim, const char *text, size_t len) {
    sim->cur.n = sim->next.n = 0;
    new_stamp(sim);
    add_thread(sim, &sim->cur, 0, 0, 0, len);
    for (size_t i = 0; i < len; i++) {
        int c = (unsigned char)text[i];
        new_stamp(sim);
        for (size_t t = 0; t < sim->cur.n; t++) {
            const Inst *in = &sim->prog->insts[sim->cur.items[t].pc];
            if (in->op == I_SET && set_has(in->set, c)) {
                add_thread(sim, &sim->next, sim->cur.items[t].pc + 1, 0, i + 1, len);
            }
        }
        swap_lists(sim);
        if (sim->cur.n == 0) return 0;
    }
    for (size_t t = 0; t < sim->cur.n; t++) {
        if (sim->prog->insts[sim->cur.items[t].pc].op == I_MATCH) return 1;
    }
    return 0;
}

int sim_search(Sim *sim, const char *text, size_t len, size_t from, size_t *s, size_t *e) {
    int found = 0;
    size_t best_start = 0;
    size_t best_end = 0;
    sim->cur.n = sim->next.n = 0;
    new_stamp(sim);
    for (size_t i = from; i <= len; i++) {
        /* A new start only matters while no match exists: later starts cannot be leftmost. */
        if (!found) add_thread(sim, &sim->cur, 0, i, i, len);
        new_stamp(sim);
        for (size_t t = 0; t < sim->cur.n; t++) {
            Thread th = sim->cur.items[t];
            if (found && th.start > best_start) break; /* list is ordered by start */
            const Inst *in = &sim->prog->insts[th.pc];
            if (in->op == I_MATCH) {
                if (!found || th.start < best_start) {
                    found = 1;
                    best_start = th.start;
                    best_end = i;
                } else if (th.start == best_start) {
                    best_end = i;
                }
            } else if (i < len && set_has(in->set, (unsigned char)text[i])) {
                add_thread(sim, &sim->next, th.pc + 1, th.start, i + 1, len);
            }
        }
        swap_lists(sim);
        if (found && sim->cur.n == 0) break;
    }
    *s = best_start;
    *e = best_end;
    return found;
}

size_t sim_count(Sim *sim, const char *text, size_t len) {
    size_t count = 0;
    size_t pos = 0;
    while (pos <= len) {
        size_t s, e;
        if (!sim_search(sim, text, len, pos, &s, &e)) break;
        count++;
        pos = e > s ? e : s + 1;
    }
    return count;
}
