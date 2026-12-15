#pragma once

#include <string>
#include <vector>

#include "model.hpp"
#include "symtab.hpp"

// Req is a resolved resource request.
struct Req {
    int res = 0;
    int count = 0;
};

// Node is one job in the dependency graph.
struct Node {
    int id = 0;
    std::string name;
    int dur = 0;
    int prio = 0;
    std::vector<int> deps;
    std::vector<int> dependents;
    std::vector<Req> reqs;

    void addReq(int res, int count);
};

// Graph holds validated jobs and resource capacities.
struct Graph {
    int workers = 0;
    std::vector<Node> nodes;
    SymTab jobs;
    SymTab resNames;
    std::vector<int> capacity;

    std::vector<int> roots() const;
    std::vector<int> leaves() const;
    std::string joinNames(const std::vector<int>& ids) const;
    std::string formatCycle(const std::vector<int>& cyc) const;
    void addResources(const Problem& p);
    void resolveJob(size_t idx, const JobDecl& jd);
    void linkDependents();
};

// buildGraph resolves names and validates the problem. It throws InputError on the first problem.
Graph buildGraph(const Problem& p);

bool containsInt(const std::vector<int>& xs, int v);
