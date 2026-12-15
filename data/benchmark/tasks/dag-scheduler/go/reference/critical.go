package main

// CriticalPath is the longest dependency chain by total duration.
type CriticalPath struct {
	Jobs   []int
	Length int
}

// ComputeCriticalPath finds the longest chain. Ties between chains ending at different jobs
// go to the smaller name, and ties between predecessors go to the smaller name.
func ComputeCriticalPath(g *Graph) CriticalPath {
	n := len(g.Nodes)
	if n == 0 {
		return CriticalPath{}
	}
	best := make([]int, n)
	pred := make([]int, n)
	for _, id := range topoOrder(g) {
		node := &g.Nodes[id]
		pred[id] = -1
		base := 0
		for _, d := range node.Deps {
			if pred[id] < 0 || best[d] > base || (best[d] == base && nameLess(g, d, pred[id])) {
				base = best[d]
				pred[id] = d
			}
		}
		best[id] = base + node.Dur
	}
	end := 0
	for id := 1; id < n; id++ {
		if best[id] > best[end] || (best[id] == best[end] && nameLess(g, id, end)) {
			end = id
		}
	}
	var rev []int
	for id := end; id >= 0; id = pred[id] {
		rev = append(rev, id)
	}
	path := make([]int, len(rev))
	for i, id := range rev {
		path[len(rev)-1-i] = id
	}
	return CriticalPath{Jobs: path, Length: best[end]}
}

func nameLess(g *Graph, a, b int) bool {
	return compareStrings(g.Nodes[a].Name, g.Nodes[b].Name) < 0
}

// topoOrder lists jobs so that every job follows its dependencies.
func topoOrder(g *Graph) []int {
	left := make([]int, len(g.Nodes))
	var queue []int
	for i := range g.Nodes {
		left[i] = len(g.Nodes[i].Deps)
		if left[i] == 0 {
			queue = append(queue, i)
		}
	}
	for head := 0; head < len(queue); head++ {
		for _, d := range g.Nodes[queue[head]].Dependents {
			left[d]--
			if left[d] == 0 {
				queue = append(queue, d)
			}
		}
	}
	return queue
}

// ComputeSlack returns, for every job, how long it could be delayed without
// lengthening the project when run with unlimited workers and resources.
func ComputeSlack(g *Graph) []int {
	n := len(g.Nodes)
	order := topoOrder(g)
	earlyFinish := make([]int, n)
	project := 0
	for _, id := range order {
		start := 0
		for _, d := range g.Nodes[id].Deps {
			if earlyFinish[d] > start {
				start = earlyFinish[d]
			}
		}
		earlyFinish[id] = start + g.Nodes[id].Dur
		if earlyFinish[id] > project {
			project = earlyFinish[id]
		}
	}
	lateStart := make([]int, n)
	slack := make([]int, n)
	for i := len(order) - 1; i >= 0; i-- {
		id := order[i]
		lateFinish := project
		for _, d := range g.Nodes[id].Dependents {
			if lateStart[d] < lateFinish {
				lateFinish = lateStart[d]
			}
		}
		lateStart[id] = lateFinish - g.Nodes[id].Dur
		slack[id] = lateStart[id] - (earlyFinish[id] - g.Nodes[id].Dur)
	}
	return slack
}
