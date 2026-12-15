#pragma once

#include <vector>

#include "graph.hpp"

// findCycle returns the canonical cycle of the graph or an empty vector when it is acyclic.
std::vector<int> findCycle(const Graph& g);
