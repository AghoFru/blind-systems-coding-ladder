#include "list.h"

void list_init(List *l) {
    l->head = NULL;
    l->tail = NULL;
    l->len = 0;
}

void list_push_front(List *l, Entry *e) {
    e->prev = NULL;
    e->next = l->head;
    if (l->head != NULL) {
        l->head->prev = e;
    } else {
        l->tail = e;
    }
    l->head = e;
    l->len++;
}

void list_unlink(List *l, Entry *e) {
    if (e->prev != NULL) {
        e->prev->next = e->next;
    } else {
        l->head = e->next;
    }
    if (e->next != NULL) {
        e->next->prev = e->prev;
    } else {
        l->tail = e->prev;
    }
    e->prev = NULL;
    e->next = NULL;
    l->len--;
}

void list_move_to_front(List *l, Entry *e) {
    if (l->head == e) {
        return;
    }
    list_unlink(l, e);
    list_push_front(l, e);
}

Entry *list_tail(const List *l) {
    return l->tail;
}

Entry *list_head(const List *l) {
    return l->head;
}

size_t list_len(const List *l) {
    return l->len;
}

int list_contains(const List *l, const Entry *target) {
    for (const Entry *e = l->head; e != NULL; e = e->next) {
        if (e == target) {
            return 1;
        }
    }
    return 0;
}

/* Walk both directions so a broken prev or next link is noticed. */
int list_check(const List *l) {
    size_t forward = 0;
    const Entry *last = NULL;
    for (const Entry *e = l->head; e != NULL; e = e->next) {
        if (e->prev != last) {
            return 0;
        }
        last = e;
        forward++;
        if (forward > l->len) {
            return 0;
        }
    }
    if (last != l->tail || forward != l->len) {
        return 0;
    }
    size_t backward = 0;
    for (const Entry *e = l->tail; e != NULL; e = e->prev) {
        backward++;
        if (backward > l->len) {
            return 0;
        }
    }
    return backward == l->len;
}
