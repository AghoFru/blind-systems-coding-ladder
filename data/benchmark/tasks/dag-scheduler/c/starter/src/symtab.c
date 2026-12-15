#include "symtab.h"

#include <stdlib.h>
#include <string.h>

#include "text.h"

static unsigned hash_name(const char *s) {
	unsigned h = 2166136261u;
	for (; *s != '\0'; s++) {
		h ^= (unsigned char)*s;
		h *= 16777619u;
	}
	return h;
}

void symtab_init(SymTab *t) {
	t->names = NULL;
	t->len = 0;
	t->cap = 0;
	t->nslots = 16;
	t->slots = xmalloc((size_t)t->nslots * sizeof(int));
	for (int i = 0; i < t->nslots; i++) t->slots[i] = -1;
}

void symtab_free(SymTab *t) {
	for (int i = 0; i < t->len; i++) free(t->names[i]);
	free(t->names);
	free(t->slots);
	memset(t, 0, sizeof *t);
}

static int find_slot(const SymTab *t, const char *name) {
	int mask = t->nslots - 1;
	int pos = (int)(hash_name(name) & (unsigned)mask);
	while (t->slots[pos] >= 0 && strcmp(t->names[t->slots[pos]], name) != 0) pos = (pos + 1) & mask;
	return pos;
}

static void grow_slots(SymTab *t) {
	free(t->slots);
	t->nslots *= 2;
	t->slots = xmalloc((size_t)t->nslots * sizeof(int));
	for (int i = 0; i < t->nslots; i++) t->slots[i] = -1;
	for (int id = 0; id < t->len; id++) t->slots[find_slot(t, t->names[id])] = id;
}

int symtab_intern(SymTab *t, const char *name, int *fresh) {
	int pos = find_slot(t, name);
	if (t->slots[pos] >= 0) { *fresh = 0; return t->slots[pos]; }
	if (t->len == t->cap) {
		t->cap = t->cap ? t->cap * 2 : 8;
		t->names = xrealloc(t->names, (size_t)t->cap * sizeof(char *));
	}
	int id = t->len++;
	t->names[id] = xstrndup(name, strlen(name));
	t->slots[pos] = id;
	if (t->len * 2 > t->nslots) grow_slots(t);
	*fresh = 1;
	return id;
}

int symtab_lookup(const SymTab *t, const char *name) {
	return t->slots[find_slot(t, name)];
}

const char *symtab_name(const SymTab *t, int id) {
	return t->names[id];
}

int *symtab_sorted_ids(const SymTab *t) {
	int *ids = xmalloc((size_t)(t->len ? t->len : 1) * sizeof(int));
	for (int i = 0; i < t->len; i++) ids[i] = i;
	for (int i = 1; i < t->len; i++) {
		int v = ids[i];
		int j = i - 1;
		while (j >= 0 && compare_strings(t->names[ids[j]], t->names[v]) > 0) {
			ids[j + 1] = ids[j];
			j--;
		}
		ids[j + 1] = v;
	}
	return ids;
}
