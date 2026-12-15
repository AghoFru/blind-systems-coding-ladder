#ifndef STORE_H
#define STORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SHEET_COLS 26
#define SHEET_ROWS 99
#define SHEET_CELLS (SHEET_COLS * SHEET_ROWS)

/* Zero-based position of a valid cell. */
typedef struct {
    int col, row;
} Ref;

/* Inclusive rectangle between two corners given in any order. */
typedef struct {
    int c0, c1, r0, r1;
} Rect;

typedef enum { REF_NONE, REF_INVALID, REF_VALID } RefClass;

typedef enum { V_EMPTY, V_INT, V_TEXT, V_ERR } ValueKind;
typedef enum { E_DIV0, E_REF, E_CYCLE, E_VALUE, E_OVF } ErrKind;

typedef struct {
    ValueKind kind;
    int64_t num;
    const char *text;
    size_t len;
    ErrKind err;
} Value;

typedef enum { C_EMPTY, C_INT, C_TEXT, C_FORMULA } CellKind;

typedef struct Node Node;

typedef struct {
    CellKind kind;
    int64_t num;
    char *text;
    size_t len;
    Node *formula;
} Cell;

typedef struct {
    Cell cells[SHEET_CELLS];
} Store;

typedef enum { INT_NOT, INT_OK, INT_RANGE } IntClass;

/* REF_NONE: not letter+digits. REF_INVALID: right shape, outside A1..Z99. */
RefClass ref_classify(const char *s, size_t n, Ref *out);
int ref_index(Ref r);
Rect rect_of(Ref a, Ref b);
IntClass parse_integer(const char *s, size_t n, int64_t *out);

Value value_empty(void);
Value value_int(int64_t n);
Value value_text(const char *s, size_t n);
Value value_err(ErrKind e);
const char *err_name(ErrKind e);

Store *store_new(void);
void store_clear(Store *st, Ref r);
void store_set_int(Store *st, Ref r, int64_t n);
void store_set_text(Store *st, Ref r, const char *s, size_t n);
void store_set_formula(Store *st, Ref r, Node *f);

#endif
