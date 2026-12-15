#pragma once

typedef struct {
	char **names;
	int len, cap, *slots, nslots;
} SymTab;

void symtab_init(SymTab *t);
void symtab_free(SymTab *t);
int symtab_intern(SymTab *t, const char *name, int *fresh);
int symtab_lookup(const SymTab *t, const char *name);
const char *symtab_name(const SymTab *t, int id);
int *symtab_sorted_ids(const SymTab *t);

