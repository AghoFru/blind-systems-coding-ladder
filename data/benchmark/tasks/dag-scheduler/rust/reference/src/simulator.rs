use crate::graph::Graph;
use crate::heap::Heap;
use crate::pool::{ResourcePool, WorkerPool};
use crate::text::compare_strings;
use std::cmp::Ordering;

/// Tells whether a timeline record is a start or a finish.
#[derive(Clone, Copy, PartialEq)]
pub enum RecordKind {
    Start,
    Finish,
}

/// One timeline entry.
pub struct Record {
    pub time: i64,
    pub kind: RecordKind,
    pub job: usize,
    pub worker: usize,
}

/// The outcome of a simulation.
pub struct SimResult {
    pub records: Vec<Record>,
    pub makespan: i64,
    pub busy_time: Vec<i64>,
    pub waits: Vec<i64>,
    pub peaks: Vec<i64>,
}

/// Runs the discrete-event schedule.
struct Simulator<'a> {
    g: &'a Graph,
    workers: WorkerPool,
    res: ResourcePool,
    ready: Heap,
    events: Heap,
    pending: Vec<usize>,
    end_time: Vec<i64>,
    waits: Vec<i64>,
    ready_at: Vec<i64>,
    worker_of: Vec<usize>,
    records: Vec<Record>,
    now: i64,
}

/// Schedules every job and returns the timeline.
pub fn simulate(g: &Graph) -> SimResult {
    let n = g.nodes.len();
    let s = Simulator {
        g,
        workers: WorkerPool::new(g.workers),
        res: ResourcePool::new(&g.capacity),
        ready: Heap::new(),
        events: Heap::new(),
        pending: vec![0; n],
        end_time: vec![0; n],
        waits: vec![0; n],
        ready_at: vec![0; n],
        worker_of: vec![0; n],
        records: Vec::new(),
        now: 0,
    };
    s.run()
}

/// Orders ready jobs by priority descending, then name ascending.
fn ready_less(g: &Graph, a: usize, b: usize) -> bool {
    let (na, nb) = (&g.nodes[a], &g.nodes[b]);
    if na.prio != nb.prio {
        return na.prio > nb.prio;
    }
    compare_strings(&na.name, &nb.name) == Ordering::Less
}

/// Orders completions by end time, then job name.
fn event_less(g: &Graph, end: &[i64], a: usize, b: usize) -> bool {
    if end[a] != end[b] {
        return end[a] < end[b];
    }
    compare_strings(&g.nodes[a].name, &g.nodes[b].name) == Ordering::Less
}

impl Simulator<'_> {
    fn run(mut self) -> SimResult {
        for i in 0..self.g.nodes.len() {
            self.pending[i] = self.g.nodes[i].deps.len();
            if self.pending[i] == 0 {
                self.mark_ready(i);
            }
        }
        self.dispatch();
        while self.events.len() > 0 {
            self.now = self.end_time[self.events.peek()];
            let job = self.pop_event();
            self.complete(job);
            while self.events.len() > 0 && self.end_time[self.events.peek()] == self.now {
                let next = self.pop_event();
                self.complete(next);
            }
            self.dispatch();
        }
        SimResult {
            records: self.records,
            makespan: self.now,
            busy_time: self.workers.busy_time,
            waits: self.waits,
            peaks: self.res.peak,
        }
    }

    fn pop_event(&mut self) -> usize {
        let (g, end) = (self.g, &self.end_time);
        self.events.pop(&|a, b| event_less(g, end, a, b))
    }

    /// Queues a job whose dependencies are all done and notes when it became ready.
    fn mark_ready(&mut self, job: usize) {
        self.ready_at[job] = self.now;
        let g = self.g;
        self.ready.push(job, &|a, b| ready_less(g, a, b));
    }

    /// Releases a finished job's worker and resources and unblocks its dependents.
    fn complete(&mut self, job: usize) {
        let g = self.g;
        let n = &g.nodes[job];
        self.records.push(Record {
            time: self.now,
            kind: RecordKind::Finish,
            job,
            worker: self.worker_of[job],
        });
        self.workers.release(self.worker_of[job]);
        self.res.release(&n.reqs);
        for &d in &n.dependents {
            self.pending[d] -= 1;
            if self.pending[d] == 0 {
                self.mark_ready(d);
            }
        }
    }

    /// Starts ready jobs in priority order while a worker is idle.
    /// A job whose resources are unavailable is skipped and tried again at the next dispatch.
    fn dispatch(&mut self) {
        let g = self.g;
        let mut skipped: Vec<usize> = Vec::new();
        while self.ready.len() > 0 && self.workers.idle() > 0 {
            let job = self.ready.pop(&|a, b| ready_less(g, a, b));
            if !self.res.can_acquire(&g.nodes[job].reqs) {
                skipped.push(job);
                continue;
            }
            self.start(job);
        }
        for job in skipped {
            self.ready.push(job, &|a, b| ready_less(g, a, b));
        }
    }

    fn start(&mut self, job: usize) {
        let g = self.g;
        let n = &g.nodes[job];
        let w = match self.workers.acquire() {
            Some(w) => w,
            None => return,
        };
        self.res.acquire(&n.reqs);
        self.worker_of[job] = w;
        self.waits[job] = self.now - self.ready_at[job];
        self.end_time[job] = self.now + n.dur;
        self.workers.add_busy(w, n.dur);
        let end = &self.end_time;
        self.events.push(job, &|a, b| event_less(g, end, a, b));
        self.records.push(Record {
            time: self.now,
            kind: RecordKind::Start,
            job,
            worker: w,
        });
    }
}
