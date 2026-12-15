#pragma once
#include <cstdint>
#include <string>

enum class ValKind { Null, Int, Text };

// A SQL scalar. Booleans are the integers 1 and 0, and an unknown truth value is NULL.
struct Value {
  ValKind kind = ValKind::Null;
  int64_t intv = 0;
  std::string text;
  bool isNull() const { return kind == ValKind::Null; }
  std::string str() const;
};

Value nullValue();
Value intValue(int64_t n);
Value textValue(const std::string& s);
Value boolValue(bool b);

// Compares two non-NULL values of the same kind and throws on mixed kinds.
int compareValues(const Value& a, const Value& b);
// The total order used for sorting: NULL is smaller than every other value.
int compareNullsFirst(const Value& a, const Value& b);
// Identity for grouping. NULL equals NULL here.
bool sameValue(const Value& a, const Value& b);

struct Truth {
  bool truth;
  bool known;
};
// Three-valued truth of a value. Text is a type error.
Truth truthOf(const Value& v);
