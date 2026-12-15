#include "storage.h"

#include <stdlib.h>
#include <string.h>

#include "errors.h"

static void *xmalloc(size_t n) {
	void *p = malloc(n > 0 ? n : 1);
	if (p == NULL) abort();
	return p;
}

static char *xstrdup(const char *s) { return strcpy(xmalloc(strlen(s) + 1), s); }

Database *db_new(void) {
	Database *db = xmalloc(sizeof *db);
	*db = (Database){0};
	return db;
}

static void free_row(Value *row, int ncols) {
	for (int i = 0; i < ncols; i++)
		if (row[i].kind == VAL_TEXT) free((char *)row[i].s);
	free(row);
}

static Value *copy_row(const Value *row, int ncols) {
	Value *c = xmalloc((size_t)ncols * sizeof *c);
	for (int i = 0; i < ncols; i++) {
		c[i] = row[i];
		if (c[i].kind == VAL_TEXT) c[i].s = xstrdup(row[i].s);
	}
	return c;
}

void db_free(Database *db) {
	for (int i = 0; i < db->n; i++) {
		Table *t = db->tables[i];
		for (int r = 0; r < t->nrows; r++) free_row(t->rows[r], t->schema.ncols);
		for (int c = 0; c < t->schema.ncols; c++) free((char *)t->schema.cols[c].name);
		free(t->rows);
		free(t->schema.cols);
		free(t->schema.table);
		free(t);
	}
	free(db->tables);
	free(db);
}

Table *db_find(Database *db, const char *name) {
	for (int i = 0; i < db->n; i++)
		if (strcmp(db->tables[i]->schema.table, name) == 0) return db->tables[i];
	return NULL;
}

int db_create(Database *db, const char *table, const Column *cols, int ncols) {
	for (int i = 0; i < ncols; i++)
		for (int j = 0; j < i; j++)
			if (strcmp(cols[i].name, cols[j].name) == 0)
				return err_set(ERR_CATALOG, "duplicate column \"%s\"", cols[i].name);
	if (db_find(db, table) != NULL) return err_set(ERR_CATALOG, "table \"%s\" already exists", table);
	Table *t = xmalloc(sizeof *t);
	*t = (Table){0};
	t->schema.table = xstrdup(table);
	t->schema.ncols = ncols;
	t->schema.cols = xmalloc((size_t)ncols * sizeof *cols);
	for (int i = 0; i < ncols; i++) {
		t->schema.cols[i] = cols[i];
		t->schema.cols[i].name = xstrdup(cols[i].name);
	}
	if (db->n == db->cap) {
		db->cap = db->cap == 0 ? 8 : 2 * db->cap;
		db->tables = realloc(db->tables, (size_t)db->cap * sizeof *db->tables);
		if (db->tables == NULL) abort();
	}
	db->tables[db->n++] = t;
	return 0;
}

void table_append(Table *t, const Value *row) {
	if (t->nrows == t->cap) {
		t->cap = t->cap == 0 ? 16 : 2 * t->cap;
		t->rows = realloc(t->rows, (size_t)t->cap * sizeof *t->rows);
		if (t->rows == NULL) abort();
	}
	t->rows[t->nrows++] = copy_row(row, t->schema.ncols);
}

void table_replace(Table *t, int i, const Value *row) {
	Value *fresh = copy_row(row, t->schema.ncols);
	free_row(t->rows[i], t->schema.ncols);
	t->rows[i] = fresh;
}

int table_retain(Table *t, const bool *keep) {
	int kept = 0;
	for (int i = 0; i < t->nrows; i++) {
		if (keep[i]) t->rows[kept++] = t->rows[i];
		else free_row(t->rows[i], t->schema.ncols);
	}
	int removed = t->nrows - kept;
	t->nrows = kept;
	return removed;
}

/* Returns the position of a column, or -1 when the table has no such column. */
int schema_find_column(const Schema *s, const char *name) {
	for (int i = 0; i < s->ncols; i++)
		if (strcmp(s->cols[i].name, name) == 0) return i;
	return -1;
}

/* Reports whether v may be stored in a column of type t. */
bool accepts_value(ColType t, Value v) {
	if (v.kind == VAL_NULL) return true;
	if (v.kind == VAL_INT) return t == COL_INT;
	return t == COL_TEXT;
}
