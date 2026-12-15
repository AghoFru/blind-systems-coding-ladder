#include "pool.hpp"

ResourcePool::ResourcePool(const std::vector<int>& capacity)
    : free_(capacity), cap_(capacity), peak_(capacity.size(), 0) {}

bool ResourcePool::canAcquire(const std::vector<Req>& reqs) const {
    for (const Req& r : reqs) {
        if (free_[static_cast<size_t>(r.res)] < r.count) {
            return false;
        }
    }
    return true;
}

void ResourcePool::acquire(const std::vector<Req>& reqs) {
    for (const Req& r : reqs) {
        size_t i = static_cast<size_t>(r.res);
        free_[i] -= r.count;
        int used = cap_[i] - free_[i];
        if (used > peak_[i]) {
            peak_[i] = used;
        }
    }
}

void ResourcePool::release(const std::vector<Req>& reqs) {
    for (const Req& r : reqs) {
        free_[static_cast<size_t>(r.res)] += r.count;
    }
}

const std::vector<int>& ResourcePool::peaks() const {
    return peak_;
}

WorkerPool::WorkerPool(int n)
    : busy_(static_cast<size_t>(n), false), busyTime_(static_cast<size_t>(n), 0), idle_(n) {}

int WorkerPool::idle() const {
    return idle_;
}

int WorkerPool::acquire() {
    for (size_t i = 0; i < busy_.size(); i++) {
        if (!busy_[i]) {
            busy_[i] = true;
            idle_--;
            return static_cast<int>(i);
        }
    }
    return -1;
}

void WorkerPool::release(int i) {
    busy_[static_cast<size_t>(i)] = false;
    idle_++;
}

void WorkerPool::addBusy(int i, int amount) {
    busyTime_[static_cast<size_t>(i)] += amount;
}

const std::vector<int>& WorkerPool::busyTime() const {
    return busyTime_;
}
