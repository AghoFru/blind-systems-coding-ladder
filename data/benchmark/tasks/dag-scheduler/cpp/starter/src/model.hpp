#pragma once

#include <string>
#include <vector>

constexpr int kMaxWorkers = 64;
constexpr int kMaxJobs = 5000;
constexpr int kMaxResources = 64;
constexpr int kMaxDuration = 1000000;
constexpr int kMaxCount = 1000000;

// ResourceDecl is one "resource name count" line.
struct ResourceDecl {
    std::string name;
    int count = 0;
    int line = 0;
};

// ResourceReq is one entry of a job's res= list.
struct ResourceReq {
    std::string name;
    int count = 0;
};

// JobDecl is one "job" line before names are resolved.
struct JobDecl {
    std::string name;
    int dur = 0;
    int prio = 0;
    std::vector<std::string> after;
    std::vector<ResourceReq> res;
    int line = 0;

    int totalRequested() const;
    bool hasDependency(const std::string& dep) const;
};

// Problem is the parsed input file.
struct Problem {
    int workers = 0;
    std::vector<ResourceDecl> resources;
    std::vector<JobDecl> jobs;
};
