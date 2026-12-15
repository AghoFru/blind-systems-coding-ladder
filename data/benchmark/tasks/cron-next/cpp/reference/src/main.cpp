#include <cstdint>
#include <cstdio>
#include <iostream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

using sv = std::string_view;

struct Field {
    uint64_t mask = 0;
    bool star = false;
};

constexpr sv MON = "janfebmaraprmayjunjulaugsepoctnovdec";
constexpr sv DAY = "sunmontuewedthufrisat";

bool is_ws(char c) { return c == ' ' || c == '\t' || c == '\r'; }
bool is_digit(char c) { return c >= '0' && c <= '9'; }

sv trim(sv s) {
    while (!s.empty() && is_ws(s.front())) s.remove_prefix(1);
    while (!s.empty() && is_ws(s.back())) s.remove_suffix(1);
    return s;
}

bool all_digits(sv s) {
    if (s.empty()) return false;
    for (char c : s)
        if (!is_digit(c)) return false;
    return true;
}

int to_int(sv s) {
    int v = 0;
    for (char c : s) v = v * 10 + (c - '0');
    return v;
}

// kind: 0 number only, 1 month names allowed, 2 day names allowed
std::optional<int> parse_val(sv s, int kind) {
    if (all_digits(s)) {
        if (s.size() > 3) return std::nullopt;
        return to_int(s);
    }
    if (s.size() != 3 || kind == 0) return std::nullopt;
    std::string low(s);
    for (char& c : low)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    sv tab = kind == 1 ? MON : DAY;
    for (size_t i = 0; i * 3 < tab.size(); i++)
        if (tab.substr(i * 3, 3) == low) return static_cast<int>(kind == 1 ? i + 1 : i);
    return std::nullopt;
}

bool parse_item(sv s, int kind, int lo, int hi, uint64_t& mask) {
    int step = 1;
    sv base = s;
    size_t sl = s.find('/');
    if (sl != sv::npos) {
        sv st = s.substr(sl + 1);
        if (st.find('/') != sv::npos || !all_digits(st) || st.size() > 3) return false;
        step = to_int(st);
        if (step < 1) return false;
        base = s.substr(0, sl);
    }
    int a = 0, b = 0;
    if (base == "*") {
        a = lo;
        b = hi;
    } else {
        size_t dash = base.find('-');
        if (dash == sv::npos) {
            auto v = parse_val(base, kind);
            if (sl != sv::npos || !v) return false;
            a = b = *v;
        } else {
            auto x = parse_val(base.substr(0, dash), kind);
            auto y = parse_val(base.substr(dash + 1), kind);
            if (!x || !y) return false;
            a = *x;
            b = *y;
        }
    }
    if (a < lo || b > hi || a > b) return false;
    for (int v = a; v <= b; v += step) mask |= 1ULL << v;
    return true;
}

std::optional<Field> parse_field(sv s, int kind, int lo, int hi) {
    Field f;
    f.star = s.front() == '*';
    size_t start = 0;
    for (size_t i = 0; i <= s.size(); i++) {
        if (i == s.size() || s[i] == ',') {
            sv item = s.substr(start, i - start);
            if (item.empty() || !parse_item(item, kind, lo, hi, f.mask)) return std::nullopt;
            start = i + 1;
        }
    }
    if (kind == 2 && ((f.mask >> 7) & 1)) f.mask = (f.mask & ~(1ULL << 7)) | 1ULL;
    return f;
}

bool is_leap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

int dim(int y, int m) {
    static const int t[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return m == 2 && is_leap(y) ? 29 : t[m - 1];
}

long days_from_civil(int y, int m, int d) {
    long yy = m <= 2 ? y - 1 : y;
    long era = yy / 400;
    long yoe = yy - era * 400;
    long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

int weekday(int y, int m, int d) {
    return static_cast<int>(((days_from_civil(y, m, d) + 4) % 7 + 7) % 7);
}

struct Stamp {
    int y, mo, d, h, mi;
};

std::optional<Stamp> parse_start(sv s) {
    if (s.size() != 16 || s[4] != '-' || s[7] != '-' || s[10] != ' ' || s[13] != ':')
        return std::nullopt;
    const size_t pos[5][2] = {{0, 4}, {5, 2}, {8, 2}, {11, 2}, {14, 2}};
    int v[5];
    for (int i = 0; i < 5; i++) {
        sv part = s.substr(pos[i][0], pos[i][1]);
        if (!all_digits(part)) return std::nullopt;
        v[i] = to_int(part);
    }
    Stamp t{v[0], v[1], v[2], v[3], v[4]};
    if (t.y < 1 || t.mo < 1 || t.mo > 12 || t.d < 1 || t.d > dim(t.y, t.mo)) return std::nullopt;
    if (t.h >= 24 || t.mi >= 60) return std::nullopt;
    return t;
}

// Returns an error reason, or an empty string with the times in `out`.
std::string run_query(sv line, std::vector<std::string>& out) {
    std::vector<sv> parts;
    size_t start = 0;
    for (size_t i = 0; i <= line.size(); i++) {
        if (i == line.size() || line[i] == '|') {
            parts.push_back(trim(line.substr(start, i - start)));
            start = i + 1;
        }
    }
    if (parts.size() != 3) return "bad query";
    std::vector<sv> toks;
    sv expr = parts[0];
    size_t i = 0;
    while (i < expr.size()) {
        while (i < expr.size() && is_ws(expr[i])) i++;
        size_t b = i;
        while (i < expr.size() && !is_ws(expr[i])) i++;
        if (i > b) toks.push_back(expr.substr(b, i - b));
    }
    if (toks.size() != 5) return "field count";
    const int kind[5] = {0, 0, 0, 1, 2};
    const int lo[5] = {0, 0, 1, 1, 0};
    const int hi[5] = {59, 23, 31, 12, 7};
    Field f[5];
    for (int k = 0; k < 5; k++) {
        auto r = parse_field(toks[k], kind[k], lo[k], hi[k]);
        if (!r) return "invalid field " + std::to_string(k + 1);
        f[k] = *r;
    }
    auto st = parse_start(parts[1]);
    if (!st) return "invalid start";
    if (!all_digits(parts[2]) || parts[2].size() > 3) return "invalid count";
    int n = to_int(parts[2]);
    if (n < 1 || n > 100) return "invalid count";

    int y = st->y, mo = st->mo, d = st->d;
    int ylim = y + 5 > 9999 ? 9999 : y + 5;
    bool first = true;
    while (y <= ylim && static_cast<int>(out.size()) < n) {
        bool dom_ok = (f[2].mask >> d) & 1;
        bool dow_ok = (f[4].mask >> weekday(y, mo, d)) & 1;
        bool day_ok = (f[2].star || f[4].star) ? (dom_ok && dow_ok) : (dom_ok || dow_ok);
        if (((f[3].mask >> mo) & 1) && day_ok) {
            for (int hh = 0; hh < 24 && static_cast<int>(out.size()) < n; hh++) {
                if (!((f[1].mask >> hh) & 1)) continue;
                for (int mm = 0; mm < 60 && static_cast<int>(out.size()) < n; mm++) {
                    if (!((f[0].mask >> mm) & 1)) continue;
                    if (first && hh * 60 + mm <= st->h * 60 + st->mi) continue;
                    char buf[32];
                    std::snprintf(buf, sizeof buf, "%04d-%02d-%02d %02d:%02d", y, mo, d, hh, mm);
                    out.emplace_back(buf);
                }
            }
        }
        first = false;
        if (++d > dim(y, mo)) {
            d = 1;
            if (++mo > 12) {
                mo = 1;
                y++;
            }
        }
    }
    if (static_cast<int>(out.size()) < n) return "no match";
    return "";
}

}  // namespace

int main() {
    std::string text((std::istreambuf_iterator<char>(std::cin)), std::istreambuf_iterator<char>());
    int queries = 0;
    size_t start = 0;
    for (size_t i = 0; i <= text.size(); i++) {
        if (i < text.size() && text[i] != '\n') continue;
        sv line = trim(sv(text).substr(start, i - start));
        start = i + 1;
        if (line.empty()) continue;
        if (queries++ > 0) std::cout << "--\n";
        std::vector<std::string> out;
        std::string err = run_query(line, out);
        if (!err.empty()) {
            std::cout << "error: " << err << "\n";
        } else {
            for (const auto& s : out) std::cout << s << "\n";
        }
    }
    return 0;
}
