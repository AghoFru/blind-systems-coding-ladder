#ifndef EXEC_H
#define EXEC_H

#include "ast.h"
#include "storage.h"

/* What executing one statement produces. Statements that do not return rows set message.
 * Queries set is_query with columns and rows. Everything lives in the statement arena. */
typedef struct {
	const char *message;
	bool is_query;
	const char **columns;
	int ncolumns;
	Value **rows;
	int nrows;
} Result;

int execute(Database *db, const Stmt *st, Arena *a, Result *res);

#endif
