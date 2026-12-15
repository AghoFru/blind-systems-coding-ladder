#include "heap.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INITIAL_CAP 16

static int item_less(const HeapItem *a, const HeapItem *b) {
    if (a->deadline != b->deadline) {
        return a->deadline < b->deadline;
    }
    return a->seq < b->seq;
}

static void swap_items(HeapItem *a, HeapItem *b) {
    HeapItem tmp = *a;
    *a = *b;
    *b = tmp;
}

void heap_init(Heap *h) {
    h->items = NULL;
    h->len = 0;
    h->cap = 0;
    h->next_seq = 0;
}

void heap_free(Heap *h) {
    for (size_t i = 0; i < h->len; i++) {
        free(h->items[i].key);
    }
    free(h->items);
    heap_init(h);
}

static void ensure_room(Heap *h) {
    if (h->len < h->cap) {
        return;
    }
    size_t new_cap = h->cap == 0 ? INITIAL_CAP : h->cap * 2;
    HeapItem *fresh = realloc(h->items, new_cap * sizeof(HeapItem));
    if (fresh == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(1);
    }
    h->items = fresh;
    h->cap = new_cap;
}

static void sift_up(Heap *h, size_t i) {
    while (i > 0) {
        size_t parent = (i - 1) / 2;
        if (!item_less(&h->items[i], &h->items[parent])) {
            break;
        }
        swap_items(&h->items[i], &h->items[parent]);
        i = parent;
    }
}

static void sift_down(Heap *h, size_t i) {
    for (;;) {
        size_t left = 2 * i + 1;
        size_t right = left + 1;
        size_t smallest = i;
        if (left < h->len && item_less(&h->items[left], &h->items[smallest])) {
            smallest = left;
        }
        if (right < h->len && item_less(&h->items[right], &h->items[smallest])) {
            smallest = right;
        }
        if (smallest == i) {
            return;
        }
        swap_items(&h->items[i], &h->items[smallest]);
        i = smallest;
    }
}

void heap_push(Heap *h, int64_t deadline, const char *key) {
    ensure_room(h);
    size_t n = strlen(key) + 1;
    char *copy = malloc(n);
    if (copy == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(1);
    }
    memcpy(copy, key, n);
    h->items[h->len].deadline = deadline;
    h->items[h->len].seq = h->next_seq++;
    h->items[h->len].key = copy;
    h->len++;
    sift_up(h, h->len - 1);
}

const HeapItem *heap_peek(const Heap *h) {
    if (h->len == 0) {
        return NULL;
    }
    return &h->items[0];
}

/* The caller owns the key of the returned item and must free it. */
HeapItem heap_pop(Heap *h) {
    HeapItem top = h->items[0];
    h->len--;
    if (h->len > 0) {
        h->items[0] = h->items[h->len];
        sift_down(h, 0);
    }
    return top;
}

int64_t heap_min_deadline(const Heap *h) {
    if (h->len == 0) {
        return 0;
    }
    return h->items[0].deadline;
}

size_t heap_len(const Heap *h) {
    return h->len;
}

int heap_check(const Heap *h) {
    for (size_t i = 1; i < h->len; i++) {
        size_t parent = (i - 1) / 2;
        if (item_less(&h->items[i], &h->items[parent])) {
            return 0;
        }
    }
    return 1;
}
