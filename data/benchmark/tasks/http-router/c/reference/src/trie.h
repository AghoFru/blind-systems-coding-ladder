#ifndef TRIE_H
#define TRIE_H

#include <stddef.h>

#include "buf.h"

typedef struct {
    char *method;
    char *handler;
    StrVec names;
} Entry;

typedef struct Node Node;

typedef struct {
    Entry *items;
    size_t len;
    size_t cap;
} EntryList;

struct Node {
    char **static_keys;
    Node **static_nodes;
    size_t static_len;
    size_t static_cap;
    Node *param;
    EntryList exact; /* routes that end at this node */
    EntryList wild;  /* routes with a wildcard as the next segment */
};

typedef struct {
    Node *root;
    StrVec methods; /* distinct registered methods */
} Trie;

/* A successful lookup: the matched route and the captured values in pattern order. */
typedef struct {
    const Entry *entry;
    StrVec values;
} Match;

void trie_init(Trie *t);
void trie_free(Trie *t);
/* Adds a route. Returns 0 when the same method and shape exist already. */
int trie_insert(Trie *t, const char *method, const char *pattern, const char *handler);
/* Returns 1 and fills m on a match. The caller releases m with match_free. */
int trie_lookup(const Trie *t, const char *method, const StrVec *segs, Match *m);
void match_free(Match *m);
/* Fills out with the registered methods that match the segments. */
void trie_matching_methods(const Trie *t, const StrVec *segs, StrVec *out);

#endif
