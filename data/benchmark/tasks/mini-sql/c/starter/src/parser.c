#include "parser.h"

#include <string.h>

#include "errors.h"

typedef struct {
	Arena *a;
	const Token *toks;
	int n, pos;
} Parser;

static const char *const reserved_words[] = {
	"select", "from", "where", "group", "by", "order", "limit", "offset", "asc", "desc",
	"insert", "into", "values", "update", "set", "delete", "create", "table", "and", "or",
	"not", "is", "null", "as"};

static const char *const agg_names[] = {"count", "sum", "min", "max"};

static int syntax_error(Parser *p) {
	if (p->pos < p->n) return err_set(ERR_SYNTAX, "syntax error near '%s'", p->toks[p->pos].text);
	return err_set(ERR_SYNTAX, "syntax error at end of statement");
}

static bool peek_kw(Parser *p, const char *kw) {
	return p->pos < p->n && p->toks[p->pos].kind == TOK_IDENT && strcmp(p->toks[p->pos].text, kw) == 0;
}

static bool accept_kw(Parser *p, const char *kw) {
	if (!peek_kw(p, kw)) return false;
	p->pos++;
	return true;
}

static int expect_kw(Parser *p, const char *kw) { return accept_kw(p, kw) ? 0 : syntax_error(p); }

static bool accept_sym(Parser *p, const char *sym) {
	if (p->pos < p->n && p->toks[p->pos].kind == TOK_SYMBOL && strcmp(p->toks[p->pos].text, sym) == 0) {
		p->pos++;
		return true;
	}
	return false;
}

static int expect_sym(Parser *p, const char *sym) { return accept_sym(p, sym) ? 0 : syntax_error(p); }

static int expect_ident(Parser *p, const char **name) {
	if (p->pos < p->n && p->toks[p->pos].kind == TOK_IDENT) {
		const char *text = p->toks[p->pos].text;
		bool reserved = false;
		for (size_t i = 0; i < sizeof reserved_words / sizeof *reserved_words; i++)
			reserved = reserved || strcmp(text, reserved_words[i]) == 0;
		if (!reserved) {
			p->pos++;
			*name = text;
			return 0;
		}
	}
	return syntax_error(p);
}

static int expect_int(Parser *p, int64_t *v) {
	if (p->pos < p->n && p->toks[p->pos].kind == TOK_INT) {
		*v = p->toks[p->pos++].i;
		return 0;
	}
	return syntax_error(p);
}

static Expr *new_expr(Parser *p, ExprKind kind) {
	Expr *e = arena_alloc(p->a, sizeof *e);
	e->kind = kind;
	return e;
}

typedef struct {
	const char *text;
	Op op;
	bool word;
} OpSpec;

/* Binary operator levels from the loosest to the tightest binding. Level NOT_LEVEL holds the
 * prefix NOT and level CMP_LEVEL also takes IS [NOT] NULL. */
enum { NOT_LEVEL = 2, CMP_LEVEL = 3, NUM_LEVELS = 6 };

static const OpSpec lv_or[] = {{"or", OP_OR, true}, {NULL, 0, false}};
static const OpSpec lv_and[] = {{"and", OP_AND, true}, {NULL, 0, false}};
static const OpSpec lv_not[] = {{NULL, 0, false}};
static const OpSpec lv_cmp[] = {{"=", OP_EQ, false}, {"<>", OP_NE, false}, {"<=", OP_LE, false},
	{">=", OP_GE, false}, {"<", OP_LT, false}, {">", OP_GT, false}, {NULL, 0, false}};
static const OpSpec lv_add[] = {{"+", OP_ADD, false}, {"-", OP_SUB, false}, {NULL, 0, false}};
static const OpSpec lv_mul[] = {
	{"*", OP_MUL, false}, {"/", OP_DIV, false}, {"%", OP_MOD, false}, {NULL, 0, false}};
static const OpSpec *const levels[NUM_LEVELS] = {lv_or, lv_and, lv_not, lv_cmp, lv_add, lv_mul};

static Expr *parse_level(Parser *p, int level);

static Expr *parse_expr(Parser *p) { return parse_level(p, 0); }

static const OpSpec *match_op(Parser *p, const OpSpec *specs) {
	for (; specs->text != NULL; specs++)
		if (specs->word ? accept_kw(p, specs->text) : accept_sym(p, specs->text)) return specs;
	return NULL;
}

/* Parses a column reference or an aggregate call. */
static Expr *parse_name_or_call(Parser *p) {
	const char *name;
	if (expect_ident(p, &name)) return NULL;
	if (!accept_sym(p, "(")) {
		Expr *c = new_expr(p, EXPR_COLUMN);
		c->text = name;
		return c;
	}
	int fn = -1;
	for (int i = 0; i < 4; i++)
		if (strcmp(name, agg_names[i]) == 0) fn = i;
	if (fn < 0) {
		err_set(ERR_SYNTAX, "unknown function \"%s\"", name);
		return NULL;
	}
	Expr *e = new_expr(p, EXPR_AGG);
	e->agg = (AggFunc)fn;
	if (accept_sym(p, "*")) {
		if (e->agg != AGG_COUNT) {
			syntax_error(p);
			return NULL;
		}
		e->star = true;
	} else if ((e->left = parse_expr(p)) == NULL) {
		return NULL;
	}
	return expect_sym(p, ")") ? NULL : e;
}

static Expr *parse_primary(Parser *p) {
	if (p->pos >= p->n) {
		syntax_error(p);
		return NULL;
	}
	Token tok = p->toks[p->pos];
	Expr *e;
	if (tok.kind == TOK_INT) {
		p->pos++;
		e = new_expr(p, EXPR_INT);
		e->i = tok.i;
		return e;
	}
	if (tok.kind == TOK_STRING) {
		p->pos++;
		e = new_expr(p, EXPR_TEXT);
		e->text = tok.text;
		return e;
	}
	if (accept_kw(p, "null")) return new_expr(p, EXPR_NULL);
	if (accept_sym(p, "(")) {
		e = parse_expr(p);
		return e == NULL || expect_sym(p, ")") ? NULL : e;
	}
	if (tok.kind == TOK_IDENT) return parse_name_or_call(p);
	syntax_error(p);
	return NULL;
}

static Expr *parse_unary(Parser *p) {
	if (!accept_sym(p, "-")) return parse_primary(p);
	Expr *operand = parse_unary(p);
	if (operand == NULL) return NULL;
	Expr *e = new_expr(p, EXPR_UNARY);
	e->op = OP_NEG;
	e->left = operand;
	return e;
}

static Expr *parse_is_null(Parser *p, Expr *left) {
	bool negated = accept_kw(p, "not");
	if (expect_kw(p, "null")) return NULL;
	Expr *e = new_expr(p, EXPR_ISNULL);
	e->left = left;
	e->negated = negated;
	return e;
}

static Expr *parse_level(Parser *p, int level) {
	if (level == NUM_LEVELS) return parse_unary(p);
	if (level == NOT_LEVEL && accept_kw(p, "not")) {
		Expr *operand = parse_level(p, level);
		if (operand == NULL) return NULL;
		Expr *e = new_expr(p, EXPR_UNARY);
		e->op = OP_NOT;
		e->left = operand;
		return e;
	}
	Expr *left = parse_level(p, level + 1);
	if (left == NULL) return NULL;
	for (const OpSpec *spec; (spec = match_op(p, levels[level])) != NULL;) {
		Expr *right = parse_level(p, level + 1);
		if (right == NULL) return NULL;
		Expr *e = new_expr(p, EXPR_BINARY);
		e->op = spec->op;
		e->left = left;
		e->right = right;
		left = e;
		if (level == CMP_LEVEL) return left; /* comparisons do not chain */
	}
	if (level == CMP_LEVEL && accept_kw(p, "is")) return parse_is_null(p, left);
	return left;
}

/* Parses WHERE <expr> when the keyword is present. */
static int parse_optional_where(Parser *p, Expr **where) {
	*where = NULL;
	if (!accept_kw(p, "where")) return 0;
	return (*where = parse_expr(p)) == NULL;
}

static int parse_create(Parser *p, Stmt *st) {
	if (expect_kw(p, "table") || expect_ident(p, &st->table) || expect_sym(p, "(")) return 1;
	do {
		Column col = {0};
		if (expect_ident(p, &col.name)) return 1;
		if (accept_kw(p, "int") || accept_kw(p, "integer")) col.type = COL_INT;
		else if (accept_kw(p, "text")) col.type = COL_TEXT;
		else return syntax_error(p);
		VPUSH(p->a, st->columns, st->ncolumns, col);
	} while (accept_sym(p, ","));
	return expect_sym(p, ")");
}

static int parse_insert(Parser *p, Stmt *st) {
	if (expect_kw(p, "into") || expect_ident(p, &st->table)) return 1;
	if (accept_sym(p, "(")) {
		do {
			const char *name;
			if (expect_ident(p, &name)) return 1;
			VPUSH(p->a, st->insert_cols, st->ninsert_cols, name);
		} while (accept_sym(p, ","));
		if (expect_sym(p, ")")) return 1;
	}
	if (expect_kw(p, "values")) return 1;
	do {
		ExprList row = {0};
		if (expect_sym(p, "(")) return 1;
		do {
			Expr *e = parse_expr(p);
			if (e == NULL) return 1;
			VPUSH(p->a, row.v, row.n, e);
		} while (accept_sym(p, ","));
		VPUSH(p->a, st->rows, st->nrows, row);
		if (expect_sym(p, ")")) return 1;
	} while (accept_sym(p, ","));
	return 0;
}

static int parse_select_items(Parser *p, Stmt *st) {
	do {
		SelectItem item = {0};
		item.star = accept_sym(p, "*");
		if (!item.star) {
			if ((item.expr = parse_expr(p)) == NULL) return 1;
			if (accept_kw(p, "as") && expect_ident(p, &item.alias)) return 1;
		}
		VPUSH(p->a, st->items, st->nitems, item);
	} while (accept_sym(p, ","));
	return 0;
}

static int parse_order_list(Parser *p, Stmt *st) {
	bool desc = false;
	do {
		Expr *e = parse_expr(p);
		if (e == NULL) return 1;
		if (accept_kw(p, "desc")) desc = true;
		else if (accept_kw(p, "asc")) desc = false;
		VPUSH(p->a, st->order_by, st->norder_by, (OrderItem){e, desc});
	} while (accept_sym(p, ","));
	return 0;
}

static int parse_group_list(Parser *p, Stmt *st) {
	do {
		Expr *e = parse_expr(p);
		if (e == NULL) return 1;
		VPUSH(p->a, st->group_by, st->ngroup_by, e);
	} while (accept_sym(p, ","));
	return 0;
}

static int parse_select(Parser *p, Stmt *st) {
	st->limit = -1;
	if (parse_select_items(p, st) || expect_kw(p, "from") || expect_ident(p, &st->table) ||
	    parse_optional_where(p, &st->where))
		return 1;
	if (accept_kw(p, "group") && (expect_kw(p, "by") || parse_group_list(p, st))) return 1;
	if (accept_kw(p, "order") && (expect_kw(p, "by") || parse_order_list(p, st))) return 1;
	if (accept_kw(p, "limit")) {
		if (expect_int(p, &st->limit)) return 1;
		if (accept_kw(p, "offset") && expect_int(p, &st->offset)) return 1;
	}
	return 0;
}

static int parse_delete(Parser *p, Stmt *st) {
	if (expect_kw(p, "from") || expect_ident(p, &st->table)) return 1;
	return parse_optional_where(p, &st->where);
}

static int parse_update(Parser *p, Stmt *st) {
	if (expect_ident(p, &st->table) || expect_kw(p, "set")) return 1;
	do {
		Assignment set = {0};
		if (expect_ident(p, &set.column) || expect_sym(p, "=")) return 1;
		if ((set.value = parse_expr(p)) == NULL) return 1;
		VPUSH(p->a, st->sets, st->nsets, set);
	} while (accept_sym(p, ","));
	return parse_optional_where(p, &st->where);
}

int parse_statement(Arena *a, const Token *toks, int ntoks, Stmt **out) {
	Parser p = {a, toks, ntoks, 0};
	Stmt *st = arena_alloc(a, sizeof *st);
	int err;
	if (accept_kw(&p, "create")) { st->kind = STMT_CREATE; err = parse_create(&p, st); }
	else if (accept_kw(&p, "insert")) { st->kind = STMT_INSERT; err = parse_insert(&p, st); }
	else if (accept_kw(&p, "select")) { st->kind = STMT_SELECT; err = parse_select(&p, st); }
	else if (accept_kw(&p, "delete")) { st->kind = STMT_DELETE; err = parse_delete(&p, st); }
	else if (accept_kw(&p, "update")) { st->kind = STMT_UPDATE; err = parse_update(&p, st); }
	else return syntax_error(&p);
	if (err) return 1;
	if (p.pos < p.n) return syntax_error(&p);
	*out = st;
	return 0;
}
