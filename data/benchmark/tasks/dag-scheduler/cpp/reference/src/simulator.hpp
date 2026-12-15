#pragma once

#include <memory>
#include <vector>

#include "graph.hpp"
#include "heap.hpp"
#include "pool.hpp"

// RecordKind tells whether a timeline record is a start or a finish.
enum class RecordKind { Start, Finish };

// Record is one timeline entry.
struct Record {
    int time = 0;
    RecordKind kind = RecordKind::Start;
    int job = 0;
    int worker = 0;
};

// Result is the outcome of a simulation.
struct Result {
    std::vector<Record> records;
    int makespan = 0;
    std::vector<int> busyTime;
    std::vector<int> waits;
    std::vector<int> peaks;
};

// Simulator runs the discrete-event schedule.
class Simulator {
public:
    explicit Simulator(const Graph& g);

    Result run();

private:
    bool readyLess(int a, int b) const;
    bool eventLess(int a, int b) const;
    void complete(int job);
    void dispatch();
    void start(int job);
    void markReady(int job);

    const Graph& g_;
    WorkerPool workers_;
    ResourcePool res_;
    std::unique_ptr<Heap> ready_;
    std::unique_ptr<Heap> events_;
    std::vector<int> pending_;
    std::vector<int> endTime_;
    std::vector<int> waits_;
    std::vector<int> readyAt_;
    std::vector<int> workerOf_;
    std::vector<Record> records_;
    int now_ = 0;
    int finished_ = 0;
};

// simulate schedules every job and returns the timeline.
Result simulate(const Graph& g);
