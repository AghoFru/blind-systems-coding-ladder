#pragma once
#include <vector>

#include "ast.hpp"
#include "storage.hpp"

// One result row together with the values it is ordered by.
struct OutRow {
  Row values;
  std::vector<Value> keys;
};

// NULL sorts before every other value in ascending order and after every other value in
// descending order.
int compareKeys(const std::vector<Value>& a, const std::vector<Value>& b,
                const std::vector<OrderItem>& order);
// Stable, so equal rows keep scan order.
void sortRows(std::vector<OutRow>& rows, const std::vector<OrderItem>& order);
