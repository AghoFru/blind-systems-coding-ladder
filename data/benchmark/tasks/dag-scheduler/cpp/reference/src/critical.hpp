#pragma once

#include <vector>

#include "graph.hpp"

// CriticalPath is the longest dependency chain by total duration.
struct CriticalPath {
    std::vector<int> jobs;
    int length = 0;
};

// computeCriticalPath finds the longest chain. Ties between chains ending at different jobs
// go to the smaller name, and ties between predecessors go to the smaller name.
CriticalPath computeCriticalPath(const Graph& g);

// computeSlack returns, for every job, how long it could be delayed without
// lengthening the project when run with unlimited workers and resources.
std::vector<int> computeSlack(const Graph& g);

bool nameLess(const Graph& g, int a, int b);
std::vector<int> topoOrder(const Graph& g);
