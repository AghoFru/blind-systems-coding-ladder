package main

// RecordKind tells whether a timeline record is a start or a finish.
type RecordKind int

const (
	KindStart RecordKind = iota
	KindFinish
)

// Record is one timeline entry.
type Record struct {
	Time   int
	Kind   RecordKind
	Job    int
	Worker int
}

// Result is the outcome of a simulation.
type Result struct {
	Records  []Record
	Makespan int
	BusyTime []int
	Waits    []int
	Peaks    []int
}

// Simulator runs the discrete-event schedule.
type Simulator struct {
	g        *Graph
	workers  *WorkerPool
	res      *ResourcePool
	ready    *Heap
	events   *Heap
	pending  []int
	endTime  []int
	waits    []int
	readyAt  []int
	workerOf []int
	records  []Record
	now      int
	finished int
}

// Simulate schedules every job and returns the timeline.
func Simulate(g *Graph) *Result {
	s := &Simulator{
		g:        g,
		workers:  newWorkerPool(g.Workers),
		res:      newResourcePool(g.Capacity),
		pending:  make([]int, len(g.Nodes)),
		endTime:  make([]int, len(g.Nodes)),
		readyAt:  make([]int, len(g.Nodes)),
		waits:    make([]int, len(g.Nodes)),
		workerOf: make([]int, len(g.Nodes)),
	}
	s.ready = newHeap(s.readyLess)
	s.events = newHeap(s.eventLess)
	return s.run()
}

// readyLess orders ready jobs by priority descending, then name ascending.
func (s *Simulator) readyLess(a, b int) bool {
	na, nb := &s.g.Nodes[a], &s.g.Nodes[b]
	if na.Prio != nb.Prio {
		return na.Prio > nb.Prio
	}
	return compareStrings(na.Name, nb.Name) < 0
}

// eventLess orders completions by end time, then job name.
func (s *Simulator) eventLess(a, b int) bool {
	if s.endTime[a] != s.endTime[b] {
		return s.endTime[a] < s.endTime[b]
	}
	return compareStrings(s.g.Nodes[a].Name, s.g.Nodes[b].Name) < 0
}

func (s *Simulator) run() *Result {
	for i := range s.g.Nodes {
		s.pending[i] = len(s.g.Nodes[i].Deps)
		if s.pending[i] == 0 {
			s.markReady(i)
		}
	}
	s.dispatch()
	for s.events.Len() > 0 {
		job := s.events.Pop()
		s.now = s.endTime[job]
		s.complete(job)
		for s.events.Len() > 0 && s.endTime[s.events.Peek()] == s.now {
			s.complete(s.events.Pop())
		}
		s.dispatch()
	}
	return &Result{Records: s.records, Makespan: s.now, BusyTime: s.workers.busyTime, Waits: s.waits, Peaks: s.res.peak}
}

// complete releases a finished job's worker and resources and unblocks its dependents.
func (s *Simulator) complete(job int) {
	n := &s.g.Nodes[job]
	s.records = append(s.records, Record{s.now, KindFinish, job, s.workerOf[job]})
	s.workers.Release(s.workerOf[job])
	s.res.Release(n.Reqs)
	s.finished++
	for _, d := range n.Dependents {
		s.pending[d]--
		if s.pending[d] == 0 {
			s.markReady(d)
		}
	}
}

// dispatch starts ready jobs in priority order while a worker is idle.
// A job whose resources are unavailable is skipped and tried again at the next dispatch.
func (s *Simulator) dispatch() {
	var skipped []int
	for s.ready.Len() > 0 && s.workers.Idle() > 0 {
		job := s.ready.Pop()
		if !s.res.CanAcquire(s.g.Nodes[job].Reqs) {
			skipped = append(skipped, job)
			continue
		}
		s.start(job)
	}
	for _, job := range skipped {
		s.ready.Push(job)
	}
}

func (s *Simulator) start(job int) {
	n := &s.g.Nodes[job]
	w := s.workers.Acquire()
	s.res.Acquire(n.Reqs)
	s.workerOf[job] = w
	s.waits[job] = s.now - s.readyAt[job]
	s.endTime[job] = s.now + n.Dur
	s.workers.AddBusy(w, n.Dur)
	s.events.Push(job)
	s.records = append(s.records, Record{s.now, KindStart, job, w})
}

// markReady queues a job whose dependencies are all done and notes when it became ready.
func (s *Simulator) markReady(job int) {
	s.readyAt[job] = s.now
	s.ready.Push(job)
}
