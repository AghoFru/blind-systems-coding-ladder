#pragma once
#include <vector>

#include "ast.hpp"
#include "exec.hpp"
#include "sort.hpp"
#include "storage.hpp"

std::vector<OutRow> projectGroups(const Schema& schema, const Stmt& st, const std::vector<Row>& source,
                                  const std::vector<SelectItem>& items,
                                  const std::vector<OrderKey>& keys);
