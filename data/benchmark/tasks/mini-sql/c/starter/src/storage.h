#ifndef STORAGE_H
#define STORAGE_H

#include "ast.h"

/* A schema owns its strings. */
typedef struct {
	char *table;
	Column *cols;
	int ncols;
} Schema;

/* A table owns its rows: each row is a malloc'd array with malloc'd text. Tables keep rows in
 * insertion order. */
typedef struct {
	Schema schema;
	Value **rows;
	int nrows, cap;
} Table;

typedef struct {
	Table **tables;
	int n, cap;
} Database;

Database *db_new(void);
void db_free(Database *db);
Table *db_find(Database *db, const char *name);
int db_create(Database *db, const char *table, const Column *cols, int ncols);
/* Copies the row, and its text, into the table. */
void table_append(Table *t, const Value *row);
/* Replaces row i with a copy of row. The old row is freed after the copy is made. */
void table_replace(Table *t, int i, const Value *row);
/* Keeps the rows whose flag is true and returns how many rows it removed. */
int table_retain(Table *t, const bool *keep);
int schema_find_column(const Schema *s, const char *name);
bool accepts_value(ColType t, Value v);

#endif
