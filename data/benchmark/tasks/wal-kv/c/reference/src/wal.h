#ifndef WAL_H
#define WAL_H
#include <stddef.h>

#include "record.h"
#include "store.h"

typedef struct {
    Buf bytes;
} Wal;

void wal_init(Wal *w);
void wal_free(Wal *w);
size_t wal_size(const Wal *w);
void wal_log_put(Wal *w, const unsigned char *k, size_t kl, const unsigned char *v, size_t vl);
void wal_log_del(Wal *w, const unsigned char *k, size_t kl);
void wal_log_marker(Wal *w, int type);
void wal_truncate(Wal *w, size_t n);
/* Complements the byte at off. Returns 0 if off is out of range. */
int wal_flip(Wal *w, size_t off);
/* Replaces the log with a compact log of the committed map of db. */
void wal_checkpoint(Wal *w, const Db *db);
/* Replays the log into an empty db and truncates the log to the last closed boundary. */
void wal_recover(Wal *w, Db *db);

#endif
