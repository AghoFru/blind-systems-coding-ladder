#include "sort.hpp"

#include <algorithm>

int compareKeys(const std::vector<Value>& a, const std::vector<Value>& b,
                const std::vector<OrderItem>& order) {
  for (size_t i = 0; i < order.size(); i++) {
    int c = compareNullsFirst(a[i], b[i]);
    if (order[i].desc && !a[i].isNull() && !b[i].isNull()) c = -c;
    if (c != 0) return c;
  }
  return 0;
}

void sortRows(std::vector<OutRow>& rows, const std::vector<OrderItem>& order) {
  if (order.empty()) return;
  std::stable_sort(rows.begin(), rows.end(), [&](const OutRow& x, const OutRow& y) {
    return compareKeys(x.keys, y.keys, order) < 0;
  });
}
