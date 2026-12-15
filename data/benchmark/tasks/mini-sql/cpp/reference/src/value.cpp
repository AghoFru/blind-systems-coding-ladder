#include "value.hpp"

#include "errors.hpp"

Value nullValue() { return Value{}; }
Value intValue(int64_t n) { return Value{ValKind::Int, n, ""}; }
Value textValue(const std::string& s) { return Value{ValKind::Text, 0, s}; }
Value boolValue(bool b) { return intValue(b ? 1 : 0); }

// Renders a value the way result sets print it.
std::string Value::str() const {
  if (kind == ValKind::Int) return std::to_string(intv);
  if (kind == ValKind::Text) return text;
  return "NULL";
}

namespace {
int compareSameKind(const Value& a, const Value& b) {
  if (a.kind == ValKind::Int) return a.intv < b.intv ? -1 : (a.intv > b.intv ? 1 : 0);
  return a.text < b.text ? -1 : (a.text > b.text ? 1 : 0);
}
}  // namespace

int compareValues(const Value& a, const Value& b) {
  if (a.kind != b.kind) raise(ErrKind::Type, "type mismatch");
  return compareSameKind(a, b);
}

int compareNullsFirst(const Value& a, const Value& b) {
  if (a.isNull() || b.isNull()) {
    if (a.isNull() && b.isNull()) return 0;
    return a.isNull() ? -1 : 1;
  }
  // Mixed kinds never share a sort key position, but keep the order total.
  if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
  return compareSameKind(a, b);
}

bool sameValue(const Value& a, const Value& b) {
  return a.kind == b.kind && a.intv == b.intv && a.text == b.text;
}

Truth truthOf(const Value& v) {
  if (v.kind == ValKind::Null) return {false, false};
  if (v.kind == ValKind::Int) return {v.intv != 0, true};
  raise(ErrKind::Type, "type mismatch");
}
