#include "heap.h"

#include <stdlib.h>

#include "text.h"

void heap_init(Heap *h, HeapLess less, void *ctx) {
	h->items = NULL;
	h->len = h->cap = 0;
	h->less = less;
	h->ctx = ctx;
}

void heap_free(Heap *h) {
	free(h->items);
	h->items = NULL;
	h->len = h->cap = 0;
}

int heap_len(const Heap *h) {
	return h->len;
}

int heap_peek(const Heap *h) {
	return h->items[0];
}

static void swap(Heap *h, int a, int b) {
	int t = h->items[a];
	h->items[a] = h->items[b];
	h->items[b] = t;
}

static void sift_up(Heap *h, int i) {
	while (i > 0) {
		int parent = (i - 1) / 2;
		if (!h->less(h->ctx, h->items[i], h->items[parent])) return;
		swap(h, i, parent);
		i = parent;
	}
}

static void sift_down(Heap *h, int i) {
	int n = h->len;
	for (;;) {
		int left = 2 * i + 1;
		if (left >= n) return;
		int small = left;
		int right = left + 1;
		if (right < n && h->less(h->ctx, h->items[right], h->items[left])) small = right;
		if (!h->less(h->ctx, h->items[small], h->items[i])) return;
		swap(h, i, small);
		i = small;
	}
}

void heap_push(Heap *h, int v) {
	if (h->len == h->cap) {
		h->cap = h->cap ? h->cap * 2 : 16;
		h->items = xrealloc(h->items, (size_t)h->cap * sizeof(int));
	}
	h->items[h->len++] = v;
	sift_up(h, h->len - 1);
}

int heap_pop(Heap *h) {
	int top = h->items[0];
	int last = h->len - 1;
	h->items[0] = h->items[last];
	h->len = last;
	if (last > 0) sift_down(h, 0);
	return top;
}
