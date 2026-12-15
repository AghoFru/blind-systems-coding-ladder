#ifndef LIST_H
#define LIST_H

#include <stddef.h>
#include <stdint.h>

/* The list links live inside the entry, so one allocation serves list and map. */
typedef struct Entry {
    char *key;
    char *value;
    int64_t deadline;
    struct Entry *prev;
    struct Entry *next;
    struct Entry *chain;
} Entry;

typedef struct {
    Entry *head;
    Entry *tail;
    size_t len;
} List;

void list_init(List *l);
void list_push_front(List *l, Entry *e);
void list_unlink(List *l, Entry *e);
void list_move_to_front(List *l, Entry *e);
Entry *list_tail(const List *l);
Entry *list_head(const List *l);
size_t list_len(const List *l);
int list_contains(const List *l, const Entry *target);
int list_check(const List *l);

#endif
