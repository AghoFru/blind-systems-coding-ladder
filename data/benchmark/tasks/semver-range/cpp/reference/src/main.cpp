#include <array>
#include <cstdint>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

using u64 = std::uint64_t;
using Tokens = std::vector<std::string>;

struct Ver {
  std::array<u64, 3> n{};
  std::vector<std::string> pre;
};
struct Part {
  int cnt = 0;
  Ver v;
};
struct Cmp {
  char op;  // '<', 'l' (<=), '>', 'g' (>=), '='
  Ver v;
};
using Set = std::vector<Cmp>;

static Tokens split(const std::string& s, char sep) {
  Tokens out;
  std::string cur;
  for (char c : s) {
    if (c == sep) { out.push_back(cur); cur.clear(); }
    else cur += c;
  }
  out.push_back(cur);
  return out;
}

static Tokens words(const std::string& s) {
  Tokens out;
  std::istringstream in(s);
  for (std::string w; in >> w;) out.push_back(w);
  return out;
}

static bool all_digits(const std::string& s) {
  if (s.empty()) return false;
  for (char c : s) if (c < '0' || c > '9') return false;
  return true;
}

static std::optional<u64> to_u64(const std::string& s) {
  if (!all_digits(s) || (s.size() > 1 && s[0] == '0')) return std::nullopt;
  u64 v = 0;
  for (char c : s) {
    u64 d = static_cast<u64>(c - '0');
    if (v > (UINT64_MAX - d) / 10) return std::nullopt;
    v = v * 10 + d;
  }
  return v;
}

static bool ids_ok(const std::string& s, bool is_pre) {
  for (const std::string& id : split(s, '.')) {
    if (id.empty()) return false;
    for (char c : id) {
      bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-';
      if (!ok) return false;
    }
    if (is_pre && all_digits(id) && !to_u64(id)) return false;
  }
  return true;
}

// Parses a full version (rng = false) or a partial version with wildcards (rng = true).
static std::optional<Part> parse_part(std::string text, bool rng) {
  Part p;
  size_t plus = text.find('+');
  if (plus != std::string::npos) {
    if (!ids_ok(text.substr(plus + 1), false)) return std::nullopt;
    text.resize(plus);
  }
  std::string pre;
  size_t dash = text.find('-');
  bool has_pre = dash != std::string::npos;
  if (has_pre) { pre = text.substr(dash + 1); text.resize(dash); }
  Tokens parts = split(text, '.');
  if (parts.size() > 3 || (!rng && parts.size() != 3)) return std::nullopt;
  bool wild = false;
  for (const std::string& s : parts) {
    if (rng && (s == "x" || s == "X" || s == "*")) { wild = true; continue; }
    auto n = to_u64(s);
    if (wild || !n) return std::nullopt;
    p.v.n[static_cast<size_t>(p.cnt++)] = *n;
  }
  if (has_pre) {
    if (p.cnt != 3 || !ids_ok(pre, true)) return std::nullopt;
    p.v.pre = split(pre, '.');
  }
  return p;
}

static int cmp_u64(u64 a, u64 b) { return a < b ? -1 : a > b ? 1 : 0; }

static int cmp_ver(const Ver& a, const Ver& b) {
  for (size_t i = 0; i < 3; i++)
    if (int r = cmp_u64(a.n[i], b.n[i])) return r;
  if (a.pre.empty() || b.pre.empty()) return a.pre.empty() - b.pre.empty();
  for (size_t i = 0; i < a.pre.size() && i < b.pre.size(); i++) {
    auto x = to_u64(a.pre[i]), y = to_u64(b.pre[i]);
    if (x && y) { if (int r = cmp_u64(*x, *y)) return r; }
    else if (x || y) return x ? -1 : 1;
    else if (int r = a.pre[i].compare(b.pre[i])) return r < 0 ? -1 : 1;
  }
  return cmp_u64(a.pre.size(), b.pre.size());
}

static Cmp mk(char op, u64 a, u64 b, u64 c, std::vector<std::string> pre = {}) {
  return Cmp{op, Ver{{a, b, c}, std::move(pre)}};
}

static void add_term(Set& out, const std::string& op, const Part& p) {
  u64 M = p.v.n[0], N = p.v.n[1], P = p.v.n[2];
  char o = op[0] == '<' && op.size() > 1 ? 'l' : op[0] == '>' && op.size() > 1 ? 'g' : op[0];
  if (p.cnt == 0) {
    out.push_back(o == '<' || o == '>' ? mk('<', 0, 0, 0) : mk('g', 0, 0, 0));
  } else if (p.cnt == 3) {
    if (o == '~' || o == '^') {
      out.push_back(Cmp{'g', p.v});
      if (o == '~') out.push_back(mk('<', M, N + 1, 0));
      else if (M > 0) out.push_back(mk('<', M + 1, 0, 0));
      else if (N > 0) out.push_back(mk('<', 0, N + 1, 0));
      else out.push_back(mk('<', 0, 0, P + 1));
    } else {
      out.push_back(Cmp{o, p.v});
    }
  } else {
    bool one = p.cnt == 1;
    Cmp lo = mk('g', M, one ? 0 : N, 0), up = mk('<', one ? M + 1 : M, one ? 0 : N + 1, 0);
    if (o == '=' || o == '~') { out.push_back(lo); out.push_back(up); }
    else if (o == '^') {
      out.push_back(lo);
      out.push_back(!one && M == 0 ? up : mk('<', M + 1, 0, 0));
    }
    else if (o == 'g') out.push_back(lo);
    else if (o == 'l') out.push_back(up);
    else if (o == '>') out.push_back(Cmp{'g', up.v});
    else out.push_back(Cmp{'<', lo.v});
  }
}

static std::optional<Set> parse_set(const std::string& text) {
  Tokens toks = words(text);
  Set out;
  for (size_t i = 0; i < toks.size(); i++) {
    if (i + 1 < toks.size() && toks[i + 1] == "-") {
      if (i + 2 >= toks.size()) return std::nullopt;
      auto a = parse_part(toks[i], true), b = parse_part(toks[i + 2], true);
      if (!a || !b) return std::nullopt;
      add_term(out, ">=", *a);
      if (b->cnt) add_term(out, "<=", *b);
      i += 2;
      continue;
    }
    std::string t = toks[i], op = "=";
    for (const char* o : {">=", "<=", ">", "<", "=", "^", "~"})
      if (t.rfind(o, 0) == 0) { op = o; t = t.substr(op.size()); break; }
    auto p = parse_part(t, true);
    if (!p) return std::nullopt;
    add_term(out, op, *p);
  }
  if (out.empty()) out.push_back(mk('g', 0, 0, 0));
  return out;
}

static std::optional<std::vector<Set>> parse_range(const std::string& text) {
  std::vector<Set> sets;
  size_t start = 0;
  for (;;) {
    size_t bar = text.find("||", start);
    auto s = parse_set(text.substr(start, bar == std::string::npos ? bar : bar - start));
    if (!s) return std::nullopt;
    sets.push_back(*s);
    if (bar == std::string::npos) return sets;
    start = bar + 2;
  }
}

static bool sat_set(const Set& set, const Ver& v) {
  bool pre_ok = v.pre.empty();
  for (const Cmp& c : set) {
    int r = cmp_ver(v, c.v);
    bool ok = c.op == '<' ? r < 0 : c.op == 'l' ? r <= 0 : c.op == '>' ? r > 0 : c.op == 'g' ? r >= 0 : r == 0;
    if (!ok) return false;
    if (!c.v.pre.empty() && c.v.n == v.n) pre_ok = true;
  }
  return pre_ok;
}

static void query(const std::string& rest, bool want_max) {
  size_t sep = rest.find(" | ");
  if (sep == std::string::npos) return;
  auto range = parse_range(rest.substr(0, sep));
  if (!range) { std::cout << "error: invalid range\n"; return; }
  std::string joined, best;
  Ver best_v;
  bool have = false;
  for (const std::string& t : words(rest.substr(sep + 3))) {
    auto p = parse_part(t, false);
    if (!p) { std::cout << "error: invalid version " << t << "\n"; return; }
    bool ok = false;
    for (const Set& s : *range) ok = ok || sat_set(s, p->v);
    if (!ok) continue;
    if (!have || cmp_ver(p->v, best_v) > 0) { best = t; best_v = p->v; have = true; }
    joined += (joined.empty() ? "" : " ") + t;
  }
  std::cout << (!have ? "none" : want_max ? best : joined) << "\n";
}

int main() {
  std::string line;
  while (std::getline(std::cin, line)) {
    Tokens w = words(line);
    if (w.empty()) continue;
    size_t at = line.find(w[0]) + w[0].size();
    if (w[0] == "cmp" && w.size() >= 3) {
      auto a = parse_part(w[1], false), b = parse_part(w[2], false);
      if (!a) std::cout << "error: invalid version " << w[1] << "\n";
      else if (!b) std::cout << "error: invalid version " << w[2] << "\n";
      else std::cout << cmp_ver(a->v, b->v) << "\n";
    } else if (w[0] == "sat" || w[0] == "max") {
      size_t end = line.find_last_not_of(" \t\r");
      query(line.substr(at, end + 1 - at), w[0] == "max");
    }
  }
  return 0;
}
