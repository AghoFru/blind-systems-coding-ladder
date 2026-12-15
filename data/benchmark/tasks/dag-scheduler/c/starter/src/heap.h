#pragma once

typedef int (*HeapLess)(void *ctx, int a, int b);

typedef struct {
	int *items, len, cap;
	HeapLess less;
	void *ctx;
} Heap;

void heap_init(Heap *h, HeapLess less, void *ctx);
void heap_free(Heap *h);
int heap_len(const Heap *h);
int heap_peek(const Heap *h);
void heap_push(Heap *h, int v);
int heap_pop(Heap *h);

