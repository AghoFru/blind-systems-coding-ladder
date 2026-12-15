#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define MAXTOK 128
#define MAXCMP 4096
#define MAXSET 1024

typedef uint64_t u64;
typedef struct { u64 n[3]; char pre[MAXTOK]; } Ver;
typedef struct { char op; Ver v; } Cmp;       /* op: < l(<=) > g(>=) = */
typedef struct { int cnt; u64 n[3]; char pre[MAXTOK]; } Part;

static Cmp cmps[MAXCMP];
static int ncmp;
static int set_end[MAXSET];                    /* index one past the last comparator */
static int nsets;

static int parse_u64(const char *s, size_t len, u64 *out) {
  if (len == 0 || (len > 1 && s[0] == '0')) return 0;
  u64 v = 0;
  for (size_t i = 0; i < len; i++) {
    if (s[i] < '0' || s[i] > '9') return 0;
    u64 d = (u64)(s[i] - '0');
    if (v > (UINT64_MAX - d) / 10) return 0;
    v = v * 10 + d;
  }
  *out = v;
  return 1;
}

static int ids_ok(const char *s, size_t len, int is_pre) {
  size_t start = 0;
  if (len == 0) return 0;
  for (size_t i = 0; i <= len; i++) {
    if (i < len && s[i] != '.') {
      if (!isalnum((unsigned char)s[i]) && s[i] != '-') return 0;
      continue;
    }
    if (i == start) return 0;
    int digits = 1;
    for (size_t j = start; j < i; j++) if (!isdigit((unsigned char)s[j])) digits = 0;
    u64 tmp;
    if (is_pre && digits && !parse_u64(s + start, i - start, &tmp)) return 0;
    start = i + 1;
  }
  return 1;
}

static int is_wild(const char *s, size_t len) {
  return len == 1 && (s[0] == 'x' || s[0] == 'X' || s[0] == '*');
}

/* Parses a full version (rng = 0) or a partial one with wildcards (rng = 1). */
static int parse_part(const char *text, int rng, Part *p) {
  size_t len = strlen(text);
  if (len >= MAXTOK) return 0;
  const char *plus = strchr(text, '+');
  if (plus) {
    if (!ids_ok(plus + 1, strlen(plus + 1), 0)) return 0;
    len = (size_t)(plus - text);
  }
  const char *dash = memchr(text, '-', len);
  size_t core = dash ? (size_t)(dash - text) : len;
  p->cnt = 0;
  p->pre[0] = 0;
  int parts = 0, wild = 0;
  size_t start = 0;
  for (size_t i = 0; i <= core; i++) {
    if (i < core && text[i] != '.') continue;
    if (parts == 3) return 0;
    parts++;
    if (rng && is_wild(text + start, i - start)) wild = 1;
    else if (wild || !parse_u64(text + start, i - start, &p->n[p->cnt++])) return 0;
    start = i + 1;
  }
  if (!rng && parts != 3) return 0;
  if (dash) {
    if (p->cnt != 3 || !ids_ok(dash + 1, len - core - 1, 1)) return 0;
    memcpy(p->pre, dash + 1, len - core - 1);
    p->pre[len - core - 1] = 0;
  }
  return 1;
}

static int cmp_u64(u64 a, u64 b) { return a < b ? -1 : a > b; }

static int cmp_pre(const char *a, const char *b) {
  if (!*a || !*b) return (*a == 0) == (*b == 0) ? 0 : (*a ? -1 : 1);
  for (;;) {
    size_t la = strcspn(a, "."), lb = strcspn(b, ".");
    u64 x = 0, y = 0;
    int na = parse_u64(a, la, &x), nb = parse_u64(b, lb, &y);
    int r;
    if (na && nb) r = cmp_u64(x, y);
    else if (na != nb) r = na ? -1 : 1;
    else {
      size_t m = la < lb ? la : lb;
      r = memcmp(a, b, m);
      if (!r) r = cmp_u64(la, lb);
      r = r < 0 ? -1 : r > 0;
    }
    if (r) return r;
    a += la; b += lb;
    if (!*a || !*b) return (*a != 0) - (*b != 0);
    a++; b++;
  }
}

static int cmp_ver(const Ver *a, const Ver *b) {
  for (int i = 0; i < 3; i++) {
    int r = cmp_u64(a->n[i], b->n[i]);
    if (r) return r;
  }
  return cmp_pre(a->pre, b->pre);
}

static void add(char op, u64 a, u64 b, u64 c, const char *pre) {
  Cmp *k = &cmps[ncmp++];
  k->op = op;
  k->v.n[0] = a; k->v.n[1] = b; k->v.n[2] = c;
  strcpy(k->v.pre, pre);
}

static void add_term(const char *op, const Part *p) {
  u64 M = p->n[0], N = p->n[1], P = p->n[2];
  int c = p->cnt;
  char o = op[0] == '<' ? (op[1] ? 'l' : '<') : op[0] == '>' ? (op[1] ? 'g' : '>') : op[0];
  if (c == 0) { if (o == '<' || o == '>') add('<', 0, 0, 0, ""); else add('g', 0, 0, 0, ""); return; }
  if (c == 3) {
    if (o == '=' || o == '<' || o == '>' || o == 'l' || o == 'g') { add(o, M, N, P, p->pre); return; }
    add('g', M, N, P, p->pre);
    if (o == '~') add('<', M, N + 1, 0, "");
    else if (M > 0) add('<', M + 1, 0, 0, "");
    else if (N > 0) add('<', 0, N + 1, 0, "");
    else add('<', 0, 0, P + 1, "");
    return;
  }
  u64 lo1 = M, lo2 = c == 2 ? N : 0, up1 = c == 1 ? M + 1 : M, up2 = c == 1 ? 0 : N + 1;
  if (o == '=' || o == '~') { add('g', lo1, lo2, 0, ""); add('<', up1, up2, 0, ""); }
  else if (o == '^') {
    add('g', lo1, lo2, 0, "");
    if (c == 2 && M == 0) add('<', up1, up2, 0, ""); else add('<', M + 1, 0, 0, "");
  }
  else if (o == 'g') add('g', lo1, lo2, 0, "");
  else if (o == 'l') add('<', up1, up2, 0, "");
  else if (o == '>') add('g', up1, up2, 0, "");
  else add('<', lo1, lo2, 0, "");
}

static int parse_set(char *text) {
  char *toks[MAXTOK * 4];
  int nt = 0;
  for (char *t = strtok(text, " \t"); t; t = strtok(NULL, " \t")) {
    if (nt >= MAXTOK * 4) return 0;
    toks[nt++] = t;
  }
  int start = ncmp;
  for (int i = 0; i < nt; i++) {
    Part a, b;
    if (i + 1 < nt && strcmp(toks[i + 1], "-") == 0) {
      if (i + 2 >= nt || !parse_part(toks[i], 1, &a) || !parse_part(toks[i + 2], 1, &b)) return 0;
      add_term(">=", &a);
      if (b.cnt) add_term("<=", &b);
      i += 2;
      continue;
    }
    const char *t = toks[i];
    const char *ops[] = {">=", "<=", ">", "<", "=", "^", "~"};
    const char *op = "=";
    for (int k = 0; k < 7; k++)
      if (strncmp(t, ops[k], strlen(ops[k])) == 0) { op = ops[k]; t += strlen(op); break; }
    if (!parse_part(t, 1, &a)) return 0;
    add_term(op, &a);
  }
  if (ncmp == start) add('g', 0, 0, 0, "");
  return 1;
}

static int parse_range(char *text) {
  ncmp = nsets = 0;
  for (;;) {
    char *bar = strstr(text, "||");
    if (bar) *bar = 0;
    if (nsets >= MAXSET || ncmp + MAXTOK * 8 > MAXCMP || !parse_set(text)) return 0;
    set_end[nsets++] = ncmp;
    if (!bar) return 1;
    text = bar + 2;
  }
}

static int sat_one(const Ver *v, int lo, int hi) {
  int pre_ok = v->pre[0] == 0;
  for (int i = lo; i < hi; i++) {
    int r = cmp_ver(v, &cmps[i].v);
    char o = cmps[i].op;
    int ok = o == '<' ? r < 0 : o == 'l' ? r <= 0 : o == '>' ? r > 0 : o == 'g' ? r >= 0 : r == 0;
    if (!ok) return 0;
    if (cmps[i].v.pre[0] && memcmp(cmps[i].v.n, v->n, sizeof v->n) == 0) pre_ok = 1;
  }
  return pre_ok;
}

static int satisfies(const Ver *v) {
  for (int s = 0, lo = 0; s < nsets; lo = set_end[s++])
    if (sat_one(v, lo, set_end[s])) return 1;
  return 0;
}

static int get_ver(const char *text, Ver *v) {
  Part p;
  if (!parse_part(text, 0, &p)) return 0;
  memcpy(v->n, p.n, sizeof v->n);
  strcpy(v->pre, p.pre);
  return 1;
}

static void run_cmp(char *rest) {
  char *a = strtok(rest, " \t"), *b = strtok(NULL, " \t");
  Ver x, y;
  if (!a || !b) return;
  if (!get_ver(a, &x)) { printf("error: invalid version %s\n", a); return; }
  if (!get_ver(b, &y)) { printf("error: invalid version %s\n", b); return; }
  printf("%d\n", cmp_ver(&x, &y));
}

static void run_query(char *rest, int want_max) {
  char *sep = strstr(rest, " | ");
  if (!sep) return;
  *sep = 0;
  char *list = sep + 3;
  if (!parse_range(rest)) { puts("error: invalid range"); return; }
  static char out[70000];
  char *best = NULL;
  Ver bv;
  size_t len = 0;
  out[0] = 0;
  for (char *t = strtok(list, " \t"); t; t = strtok(NULL, " \t")) {
    Ver v;
    if (!get_ver(t, &v)) { printf("error: invalid version %s\n", t); return; }
    if (!satisfies(&v)) continue;
    if (want_max) {
      if (!best || cmp_ver(&v, &bv) > 0) { best = t; bv = v; }
    } else {
      len += (size_t)snprintf(out + len, sizeof out - len, "%s%s", len ? " " : "", t);
    }
  }
  if (want_max) puts(best ? best : "none");
  else puts(len ? out : "none");
}

int main(void) {
  static char line[65536];
  while (fgets(line, sizeof line, stdin)) {
    char *s = line;
    while (*s == ' ' || *s == '\t') s++;
    size_t n = strlen(s);
    while (n && isspace((unsigned char)s[n - 1])) s[--n] = 0;
    if (!n) continue;
    if (strncmp(s, "cmp ", 4) == 0) run_cmp(s + 3);
    else if (strncmp(s, "sat ", 4) == 0) run_query(s + 3, 0);
    else if (strncmp(s, "max ", 4) == 0) run_query(s + 3, 1);
  }
  return 0;
}
