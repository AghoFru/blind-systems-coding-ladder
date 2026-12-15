package main

// ResourcePool tracks free units of each counted resource.
type ResourcePool struct {
	free []int
	cap  []int
	peak []int
}

func newResourcePool(capacity []int) *ResourcePool {
	return &ResourcePool{
		free: append([]int(nil), capacity...),
		cap:  append([]int(nil), capacity...),
		peak: make([]int, len(capacity)),
	}
}

// CanAcquire reports whether every request fits in the free units.
func (p *ResourcePool) CanAcquire(reqs []Req) bool {
	for _, r := range reqs {
		if p.free[r.Res] < r.Count {
			return false
		}
	}
	return true
}

// Acquire takes the requested units. The caller checks CanAcquire first.
func (p *ResourcePool) Acquire(reqs []Req) {
	for _, r := range reqs {
		p.free[r.Res] -= r.Count
		if used := p.cap[r.Res] - p.free[r.Res]; used > p.peak[r.Res] {
			p.peak[r.Res] = used
		}
	}
}

// Release returns the requested units.
func (p *ResourcePool) Release(reqs []Req) {
	for _, r := range reqs {
		p.free[r.Res] += r.Count
	}
}

// WorkerPool hands out the lowest-numbered idle worker.
type WorkerPool struct {
	busy     []bool
	busyTime []int
	idle     int
}

func newWorkerPool(n int) *WorkerPool {
	return &WorkerPool{busy: make([]bool, n), busyTime: make([]int, n), idle: n}
}

// Idle returns how many workers are free.
func (w *WorkerPool) Idle() int {
	return w.idle
}

// Acquire marks the lowest idle worker busy and returns its index, or -1.
func (w *WorkerPool) Acquire() int {
	for i, b := range w.busy {
		if !b {
			w.busy[i] = true
			w.idle--
			return i
		}
	}
	return -1
}

// Release frees a worker.
func (w *WorkerPool) Release(i int) {
	w.busy[i] = false
	w.idle++
}

// AddBusy credits busy time to a worker.
func (w *WorkerPool) AddBusy(i, amount int) {
	w.busyTime[i] += amount
}
