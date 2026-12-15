#include "simulator.hpp"

#include "text.hpp"

Simulator::Simulator(const Graph& g)
    : g_(g),
      workers_(g.workers),
      res_(g.capacity),
      pending_(g.nodes.size(), 0),
      endTime_(g.nodes.size(), 0),
      waits_(g.nodes.size(), 0),
      readyAt_(g.nodes.size(), 0),
      workerOf_(g.nodes.size(), 0) {
    ready_ = std::make_unique<Heap>([this](int a, int b) { return readyLess(a, b); });
    events_ = std::make_unique<Heap>([this](int a, int b) { return eventLess(a, b); });
}

Result simulate(const Graph& g) {
    Simulator s(g);
    return s.run();
}

// readyLess orders ready jobs by priority descending, then name ascending.
bool Simulator::readyLess(int a, int b) const {
    const Node& na = g_.nodes[static_cast<size_t>(a)];
    const Node& nb = g_.nodes[static_cast<size_t>(b)];
    if (na.prio != nb.prio) {
        return na.prio > nb.prio;
    }
    return compareStrings(na.name, nb.name) < 0;
}

// eventLess orders completions by end time, then job name.
bool Simulator::eventLess(int a, int b) const {
    size_t ia = static_cast<size_t>(a);
    size_t ib = static_cast<size_t>(b);
    if (endTime_[ia] != endTime_[ib]) {
        return endTime_[ia] < endTime_[ib];
    }
    return compareStrings(g_.nodes[ia].name, g_.nodes[ib].name) < 0;
}

Result Simulator::run() {
    for (size_t i = 0; i < g_.nodes.size(); i++) {
        pending_[i] = static_cast<int>(g_.nodes[i].deps.size());
        if (pending_[i] == 0) {
            markReady(static_cast<int>(i));
        }
    }
    dispatch();
    while (events_->len() > 0) {
        int job = events_->pop();
        now_ = endTime_[static_cast<size_t>(job)];
        complete(job);
        while (events_->len() > 0 && endTime_[static_cast<size_t>(events_->peek())] == now_) {
            complete(events_->pop());
        }
        dispatch();
    }
    Result r;
    r.records = records_;
    r.makespan = now_;
    r.busyTime = workers_.busyTime();
    r.waits = waits_;
    r.peaks = res_.peaks();
    return r;
}

// complete releases a finished job's worker and resources and unblocks its dependents.
void Simulator::complete(int job) {
    const Node& n = g_.nodes[static_cast<size_t>(job)];
    int w = workerOf_[static_cast<size_t>(job)];
    records_.push_back(Record{now_, RecordKind::Finish, job, w});
    workers_.release(w);
    res_.release(n.reqs);
    finished_++;
    for (int d : n.dependents) {
        size_t di = static_cast<size_t>(d);
        pending_[di]--;
        if (pending_[di] == 0) {
            markReady(d);
        }
    }
}

// dispatch starts ready jobs in priority order while a worker is idle.
// A job whose resources are unavailable is skipped and tried again at the next dispatch.
void Simulator::dispatch() {
    std::vector<int> skipped;
    while (ready_->len() > 0 && workers_.idle() > 0) {
        int job = ready_->pop();
        if (!res_.canAcquire(g_.nodes[static_cast<size_t>(job)].reqs)) {
            skipped.push_back(job);
            continue;
        }
        start(job);
    }
    for (int job : skipped) {
        ready_->push(job);
    }
}

void Simulator::start(int job) {
    size_t ji = static_cast<size_t>(job);
    const Node& n = g_.nodes[ji];
    int w = workers_.acquire();
    res_.acquire(n.reqs);
    workerOf_[ji] = w;
    waits_[ji] = now_ - readyAt_[ji];
    endTime_[ji] = now_ + n.dur;
    workers_.addBusy(w, n.dur);
    events_->push(job);
    records_.push_back(Record{now_, RecordKind::Start, job, w});
}

void Simulator::markReady(int job) {
    readyAt_[static_cast<size_t>(job)] = now_;
    ready_->push(job);
}
