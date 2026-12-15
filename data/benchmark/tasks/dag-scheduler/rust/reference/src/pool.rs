use crate::graph::Req;

/// Tracks free units of each counted resource.
pub struct ResourcePool {
    free: Vec<i64>,
    cap: Vec<i64>,
    pub peak: Vec<i64>,
}

impl ResourcePool {
    pub fn new(capacity: &[i64]) -> ResourcePool {
        ResourcePool {
            free: capacity.to_vec(),
            cap: capacity.to_vec(),
            peak: vec![0; capacity.len()],
        }
    }

    /// Reports whether every request fits in the free units.
    pub fn can_acquire(&self, reqs: &[Req]) -> bool {
        reqs.iter().all(|r| self.free[r.res] >= r.count)
    }

    /// Takes the requested units. The caller checks can_acquire first.
    pub fn acquire(&mut self, reqs: &[Req]) {
        for r in reqs {
            self.free[r.res] -= r.count;
            let used = self.cap[r.res] - self.free[r.res];
            if used > self.peak[r.res] {
                self.peak[r.res] = used;
            }
        }
    }

    /// Returns the requested units.
    pub fn release(&mut self, reqs: &[Req]) {
        for r in reqs {
            self.free[r.res] += r.count;
        }
    }
}

/// Hands out the lowest-numbered idle worker.
pub struct WorkerPool {
    busy: Vec<bool>,
    pub busy_time: Vec<i64>,
    idle: usize,
}

impl WorkerPool {
    pub fn new(n: usize) -> WorkerPool {
        WorkerPool {
            busy: vec![false; n],
            busy_time: vec![0; n],
            idle: n,
        }
    }

    /// Returns how many workers are free.
    pub fn idle(&self) -> usize {
        self.idle
    }

    /// Marks the lowest idle worker busy and returns its index.
    pub fn acquire(&mut self) -> Option<usize> {
        for (i, b) in self.busy.iter_mut().enumerate() {
            if !*b {
                *b = true;
                self.idle -= 1;
                return Some(i);
            }
        }
        None
    }

    /// Frees a worker.
    pub fn release(&mut self, i: usize) {
        self.busy[i] = false;
        self.idle += 1;
    }

    /// Credits busy time to a worker.
    pub fn add_busy(&mut self, i: usize, amount: i64) {
        self.busy_time[i] += amount;
    }
}
