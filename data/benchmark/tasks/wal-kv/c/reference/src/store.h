#ifndef STORE_H
#define STORE_H
#include <stddef.h>

typedef struct {
    unsigned char *key;
    size_t klen;
    unsigned char *val;
    size_t vlen;
} Entry;

/* A map from byte strings to byte strings, kept sorted by key. */
typedef struct {
    Entry *items;
    size_t count;
    size_t cap;
} Map;

void map_init(Map *m);
void map_free(Map *m);
void map_set(Map *m, const unsigned char *k, size_t kl, const unsigned char *v, size_t vl);
void map_erase(Map *m, const unsigned char *k, size_t kl);
const Entry *map_find(const Map *m, const unsigned char *k, size_t kl);
void map_clone(Map *dst, const Map *src);

/* Committed state plus an optional transaction view. */
typedef struct {
    Map committed;
    Map view;
    int active;
} Db;

void db_init(Db *db);
void db_free(Db *db);
void db_begin(Db *db);
void db_commit(Db *db);
void db_abort(Db *db);
void db_put(Db *db, const unsigned char *k, size_t kl, const unsigned char *v, size_t vl);
void db_del(Db *db, const unsigned char *k, size_t kl);
/* The map that reads see: the view inside a transaction, else the committed map. */
const Map *db_visible(const Db *db);

#endif
