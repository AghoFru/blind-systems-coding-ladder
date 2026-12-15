#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *p;
    size_t n;
} Str;

typedef struct {
    uint64_t mask;
    int star;
} Field;

static const char *MON = "janfebmaraprmayjunjulaugsepoctnovdec";
static const char *DAY = "sunmontuewedthufrisat";

static int is_ws(char c) { return c == ' ' || c == '\t' || c == '\r'; }

static Str trim(Str s) {
    while (s.n > 0 && is_ws(s.p[0])) { s.p++; s.n--; }
    while (s.n > 0 && is_ws(s.p[s.n - 1])) s.n--;
    return s;
}

static int all_digits(Str s) {
    if (s.n == 0) return 0;
    for (size_t i = 0; i < s.n; i++)
        if (!isdigit((unsigned char)s.p[i])) return 0;
    return 1;
}

static int to_int(Str s) {
    int v = 0;
    for (size_t i = 0; i < s.n; i++) v = v * 10 + (s.p[i] - '0');
    return v;
}

/* kind: 0 number only, 1 month names allowed, 2 day names allowed */
static int parse_val(Str s, int kind, int *out) {
    if (all_digits(s)) {
        if (s.n > 3) return 0;
        *out = to_int(s);
        return 1;
    }
    if (s.n != 3 || kind == 0) return 0;
    char low[3];
    for (int i = 0; i < 3; i++) low[i] = (char)tolower((unsigned char)s.p[i]);
    const char *tab = kind == 1 ? MON : DAY;
    int cnt = kind == 1 ? 12 : 7;
    for (int i = 0; i < cnt; i++) {
        if (memcmp(low, tab + 3 * i, 3) == 0) {
            *out = kind == 1 ? i + 1 : i;
            return 1;
        }
    }
    return 0;
}

static int find_char(Str s, char c) {
    for (size_t i = 0; i < s.n; i++)
        if (s.p[i] == c) return (int)i;
    return -1;
}

static int parse_item(Str s, int kind, int lo, int hi, uint64_t *mask) {
    int step = 1, a, b;
    Str base = s;
    int sl = find_char(s, '/');
    if (sl >= 0) {
        Str st = {s.p + sl + 1, s.n - (size_t)sl - 1};
        if (find_char(st, '/') >= 0 || !all_digits(st) || st.n > 3) return 0;
        step = to_int(st);
        if (step < 1) return 0;
        base.n = (size_t)sl;
    }
    if (base.n == 1 && base.p[0] == '*') {
        a = lo;
        b = hi;
    } else {
        int dash = find_char(base, '-');
        if (dash < 0) {
            if (sl >= 0 || !parse_val(base, kind, &a)) return 0;
            b = a;
        } else {
            Str x = {base.p, (size_t)dash};
            Str y = {base.p + dash + 1, base.n - (size_t)dash - 1};
            if (!parse_val(x, kind, &a) || !parse_val(y, kind, &b)) return 0;
        }
    }
    if (a < lo || b > hi || a > b) return 0;
    for (int v = a; v <= b; v += step) *mask |= 1ULL << v;
    return 1;
}

static int parse_field(Str s, int kind, int lo, int hi, Field *f) {
    f->mask = 0;
    f->star = s.p[0] == '*';
    size_t start = 0;
    for (size_t i = 0; i <= s.n; i++) {
        if (i == s.n || s.p[i] == ',') {
            Str item = {s.p + start, i - start};
            if (item.n == 0 || !parse_item(item, kind, lo, hi, &f->mask)) return 0;
            start = i + 1;
        }
    }
    if (kind == 2 && (f->mask >> 7 & 1)) f->mask = (f->mask & ~(1ULL << 7)) | 1ULL;
    return 1;
}

static int is_leap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

static int dim(int y, int m) {
    static const int t[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return m == 2 && is_leap(y) ? 29 : t[m - 1];
}

static long days_from_civil(int y, int m, int d) {
    long yy = m <= 2 ? y - 1 : y;
    long era = yy / 400;
    long yoe = yy - era * 400;
    long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

static int weekday(int y, int m, int d) {
    return (int)(((days_from_civil(y, m, d) + 4) % 7 + 7) % 7);
}

static int parse_start(Str s, int *y, int *mo, int *d, int *h, int *mi) {
    if (s.n != 16 || s.p[4] != '-' || s.p[7] != '-' || s.p[10] != ' ' || s.p[13] != ':')
        return 0;
    int pos[5][2] = {{0, 4}, {5, 2}, {8, 2}, {11, 2}, {14, 2}};
    int v[5];
    for (int i = 0; i < 5; i++) {
        Str part = {s.p + pos[i][0], (size_t)pos[i][1]};
        if (!all_digits(part)) return 0;
        v[i] = to_int(part);
    }
    *y = v[0]; *mo = v[1]; *d = v[2]; *h = v[3]; *mi = v[4];
    if (*y < 1 || *mo < 1 || *mo > 12 || *d < 1 || *d > dim(*y, *mo)) return 0;
    return *h < 24 && *mi < 60;
}

static const char *run_query(Str line, char out[][17], int *nout) {
    Str parts[3];
    int np = 0;
    size_t start = 0;
    for (size_t i = 0; i <= line.n; i++) {
        if (i == line.n || line.p[i] == '|') {
            if (np == 3) return "bad query";
            parts[np++] = trim((Str){line.p + start, i - start});
            start = i + 1;
        }
    }
    if (np != 3) return "bad query";
    Str toks[8];
    int nt = 0;
    size_t i = 0;
    while (i < parts[0].n) {
        while (i < parts[0].n && is_ws(parts[0].p[i])) i++;
        size_t b = i;
        while (i < parts[0].n && !is_ws(parts[0].p[i])) i++;
        if (i > b) {
            if (nt == 5) return "field count";
            toks[nt++] = (Str){parts[0].p + b, i - b};
        }
    }
    if (nt != 5) return "field count";
    static const int kind[5] = {0, 0, 0, 1, 2};
    static const int lo[5] = {0, 0, 1, 1, 0};
    static const int hi[5] = {59, 23, 31, 12, 7};
    Field f[5];
    static char msg[32];
    for (int k = 0; k < 5; k++) {
        if (!parse_field(toks[k], kind[k], lo[k], hi[k], &f[k])) {
            snprintf(msg, sizeof msg, "invalid field %d", k + 1);
            return msg;
        }
    }
    int y, mo, d, h, mi;
    if (!parse_start(parts[1], &y, &mo, &d, &h, &mi)) return "invalid start";
    if (!all_digits(parts[2]) || parts[2].n > 3) return "invalid count";
    int n = to_int(parts[2]);
    if (n < 1 || n > 100) return "invalid count";

    int ylim = y + 5 > 9999 ? 9999 : y + 5;
    int first = 1, cnt = 0;
    while (y <= ylim && cnt < n) {
        int dom_ok = (int)(f[2].mask >> d & 1);
        int dow_ok = (int)(f[4].mask >> weekday(y, mo, d) & 1);
        int day_ok = (f[2].star || f[4].star) ? (dom_ok && dow_ok) : (dom_ok || dow_ok);
        if ((f[3].mask >> mo & 1) && day_ok) {
            for (int hh = 0; hh < 24 && cnt < n; hh++) {
                if (!(f[1].mask >> hh & 1)) continue;
                for (int mm = 0; mm < 60 && cnt < n; mm++) {
                    if (!(f[0].mask >> mm & 1)) continue;
                    if (first && hh * 60 + mm <= h * 60 + mi) continue;
                    snprintf(out[cnt++], 17, "%04d-%02d-%02d %02d:%02d", y, mo, d, hh, mm);
                }
            }
        }
        first = 0;
        if (++d > dim(y, mo)) {
            d = 1;
            if (++mo > 12) { mo = 1; y++; }
        }
    }
    if (cnt < n) return "no match";
    *nout = cnt;
    return NULL;
}

int main(void) {
    size_t cap = 4096, len = 0;
    char *buf = malloc(cap);
    if (!buf) return 1;
    size_t got;
    while ((got = fread(buf + len, 1, cap - len, stdin)) > 0) {
        len += got;
        if (len == cap) {
            cap *= 2;
            char *nb = realloc(buf, cap);
            if (!nb) { free(buf); return 1; }
            buf = nb;
        }
    }
    static char out[100][17];
    int queries = 0;
    size_t start = 0;
    for (size_t i = 0; i <= len; i++) {
        if (i < len && buf[i] != '\n') continue;
        Str line = trim((Str){buf + start, i - start});
        start = i + 1;
        if (line.n == 0) continue;
        if (queries++ > 0) puts("--");
        int nout = 0;
        const char *err = run_query(line, out, &nout);
        if (err) printf("error: %s\n", err);
        else for (int k = 0; k < nout; k++) puts(out[k]);
    }
    free(buf);
    return 0;
}
