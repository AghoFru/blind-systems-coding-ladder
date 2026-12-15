#ifndef AST_H
#define AST_H

#include <stdint.h>

#include "value.h"

typedef enum {
	EXPR_INT, EXPR_TEXT, EXPR_NULL, EXPR_COLUMN, EXPR_UNARY, EXPR_BINARY, EXPR_ISNULL, EXPR_AGG
} ExprKind;

typedef enum {
	OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_MOD, OP_EQ, OP_NE, OP_LT, OP_LE, OP_GT, OP_GE,
	OP_AND, OP_OR, OP_NOT, OP_NEG
} Op;

typedef enum { AGG_COUNT, AGG_SUM, AGG_MIN, AGG_MAX } AggFunc;

typedef enum { COL_INT, COL_TEXT } ColType;

typedef struct {
	const char *name;
	ColType type;
} Column;

/* A tagged expression node. Which fields are used depends on kind. */
typedef struct Expr {
	ExprKind kind;
	int64_t i;
	const char *text; /* text literal or column name */
	Op op;
	AggFunc agg;
	struct Expr *left; /* operand of unary operators, IS NULL and aggregates */
	struct Expr *right;
	bool negated; /* IS NOT NULL */
	bool star;    /* COUNT(*) */
} Expr;

typedef enum { STMT_CREATE, STMT_INSERT, STMT_SELECT, STMT_DELETE, STMT_UPDATE } StmtKind;

typedef struct {
	Expr *expr;
	bool star;
	const char *alias;
} SelectItem;

typedef struct {
	Expr *expr;
	bool desc;
} OrderItem;

typedef struct {
	const char *column;
	Expr *value;
} Assignment;

typedef struct {
	Expr **v;
	int n;
} ExprList;

/* A parsed statement. limit is -1 when absent. */
typedef struct {
	StmtKind kind;
	const char *table;
	Column *columns;
	int ncolumns;
	const char **insert_cols;
	int ninsert_cols;
	ExprList *rows;
	int nrows;
	SelectItem *items;
	int nitems;
	Expr *where;
	Expr **group_by;
	int ngroup_by;
	OrderItem *order_by;
	int norder_by;
	int64_t limit;
	int64_t offset;
	Assignment *sets;
	int nsets;
} Stmt;

bool expr_equal(const Expr *a, const Expr *b);
bool contains_aggregate(const Expr *e);

#endif
