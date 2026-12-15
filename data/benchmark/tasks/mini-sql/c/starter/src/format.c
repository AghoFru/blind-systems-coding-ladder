#include "format.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
	char *data;
	size_t len, cap;
} Buf;

static void buf_add(Buf *b, const char *s, size_t n) {
	if (b->len + n > b->cap) {
		b->cap = 2 * (b->len + n) + 64;
		b->data = realloc(b->data, b->cap);
		if (b->data == NULL) abort();
	}
	memcpy(b->data + b->len, s, n);
	b->len += n;
}

static void buf_fill(Buf *b, char c, size_t n) {
	for (size_t i = 0; i < n; i++) buf_add(b, &c, 1);
}

/* Pads each cell to its column width and joins them with " | ". Trailing spaces are dropped. */
static void write_line(FILE *out, Buf *b, const char *const *cells, const size_t *widths, int n) {
	b->len = 0;
	for (int i = 0; i < n; i++) {
		size_t len = strlen(cells[i]);
		if (i > 0) buf_add(b, " | ", 3);
		buf_add(b, cells[i], len);
		buf_fill(b, ' ', widths[i] - len);
	}
	while (b->len > 0 && b->data[b->len - 1] == ' ') b->len--;
	fwrite(b->data, 1, b->len, out);
	fputc('\n', out);
}

void format_result(const Result *res, Arena *a, FILE *out) {
	if (!res->is_query) {
		fprintf(out, "%s\n", res->message);
		return;
	}
	int nc = res->ncolumns;
	size_t *widths = arena_alloc(a, (size_t)nc * sizeof *widths);
	const char ***cells = arena_alloc(a, (size_t)(res->nrows > 0 ? res->nrows : 1) * sizeof *cells);
	for (int c = 0; c < nc; c++) widths[c] = strlen(res->columns[c]);
	for (int r = 0; r < res->nrows; r++) {
		cells[r] = arena_alloc(a, (size_t)nc * sizeof **cells);
		for (int c = 0; c < nc; c++) {
			cells[r][c] = value_str(a, res->rows[r][c]);
			if (strlen(cells[r][c]) > widths[c]) widths[c] = strlen(cells[r][c]);
		}
	}
	Buf b = {0};
	write_line(out, &b, res->columns, widths, nc);
	for (int c = 0; c < nc; c++) {
		if (c > 0) fputs("-+-", out);
		for (size_t i = 0; i < widths[c]; i++) fputc('-', out);
	}
	fputc('\n', out);
	for (int r = 0; r < res->nrows; r++) write_line(out, &b, cells[r], widths, nc);
	fprintf(out, "(%d %s)\n", res->nrows, res->nrows == 1 ? "row" : "rows");
	free(b.data);
}
