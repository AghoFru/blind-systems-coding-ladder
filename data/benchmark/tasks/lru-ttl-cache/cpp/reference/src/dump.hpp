#pragma once
#include <string>

#include "cache.hpp"

// One line per entry from most to least recently used, or "(empty)".
std::string format_dump(const Cache& cache);
