#pragma once

#include <string>
#include <vector>

#include "critical.hpp"
#include "graph.hpp"
#include "simulator.hpp"

// percent returns busy*100/total rounded half up.
int percent(int busy, int total);

// formatReport renders the timeline, makespan, utilization and critical path.
std::string formatReport(const Graph& g, const Result& r, const CriticalPath& cp,
                         const std::vector<int>& slack);

std::string formatRecord(const Graph& g, const Record& rec);
std::string formatCritical(const Graph& g, const CriticalPath& cp);
