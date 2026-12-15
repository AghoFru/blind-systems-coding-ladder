#pragma once

#include <vector>

#include "graph.hpp"

// ResourcePool tracks free units of each counted resource.
class ResourcePool {
public:
    explicit ResourcePool(const std::vector<int>& capacity);

    // canAcquire reports whether every request fits in the free units.
    bool canAcquire(const std::vector<Req>& reqs) const;
    // acquire takes the requested units. The caller checks canAcquire first.
    void acquire(const std::vector<Req>& reqs);
    void release(const std::vector<Req>& reqs);
    const std::vector<int>& peaks() const;

private:
    std::vector<int> free_;
    std::vector<int> cap_;
    std::vector<int> peak_;
};

// WorkerPool hands out the lowest-numbered idle worker.
class WorkerPool {
public:
    explicit WorkerPool(int n);

    int idle() const;
    // acquire marks the lowest idle worker busy and returns its index, or -1.
    int acquire();
    void release(int i);
    void addBusy(int i, int amount);
    const std::vector<int>& busyTime() const;

private:
    std::vector<bool> busy_;
    std::vector<int> busyTime_;
    int idle_;
};
