#include "dump.h"

#include <inttypes.h>

void dump_cache(const Cache *c, FILE *out) {
    if (list_len(&c->list) == 0) {
        fputs("(empty)\n", out);
        return;
    }
    for (const Entry *e = list_head(&c->list); e != NULL; e = e->next) {
        int64_t left = clock_remaining(&c->clock, e->deadline);
        if (left < 0) {
            fprintf(out, "%s=%s ttl=-\n", e->key, e->value);
        } else {
            fprintf(out, "%s=%s ttl=%" PRId64 "\n", e->key, e->value, left);
        }
    }
}
