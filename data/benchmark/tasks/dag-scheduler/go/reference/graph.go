package main

import "fmt"

// Req is a resolved resource request.
type Req struct {
	Res   int
	Count int
}

// Node is one job in the dependency graph.
type Node struct {
	ID         int
	Name       string
	Dur        int
	Prio       int
	Deps       []int
	Dependents []int
	Reqs       []Req
}

// Graph holds validated jobs and resource capacities.
type Graph struct {
	Workers  int
	Nodes    []Node
	Jobs     *SymTab
	ResNames *SymTab
	Capacity []int
}

// Build resolves names and validates the problem. The first problem found is returned.
func Build(p *Problem) (*Graph, error) {
	if len(p.Jobs) > maxJobs {
		return nil, fmt.Errorf("too many jobs")
	}
	if len(p.Resources) > maxResources {
		return nil, fmt.Errorf("too many resources")
	}
	g := &Graph{Workers: p.Workers, Jobs: newSymTab(), ResNames: newSymTab()}
	if err := g.addResources(p); err != nil {
		return nil, err
	}
	for _, jd := range p.Jobs {
		if _, fresh := g.Jobs.Intern(jd.Name); !fresh {
			return nil, fmt.Errorf("duplicate job '%s'", jd.Name)
		}
	}
	g.Nodes = make([]Node, len(p.Jobs))
	for i := range p.Jobs {
		if err := g.resolveJob(i, &p.Jobs[i]); err != nil {
			return nil, err
		}
	}
	g.linkDependents()
	if cyc := FindCycle(g); cyc != nil {
		return nil, fmt.Errorf("cycle: %s", g.formatCycle(cyc))
	}
	return g, nil
}

func (g *Graph) addResources(p *Problem) error {
	for _, rd := range p.Resources {
		_, fresh := g.ResNames.Intern(rd.Name)
		if !fresh {
			return fmt.Errorf("duplicate resource '%s'", rd.Name)
		}
		g.Capacity = append(g.Capacity, rd.Count)
	}
	return nil
}

func (g *Graph) resolveJob(idx int, jd *JobDecl) error {
	n := &g.Nodes[idx]
	n.ID = idx
	n.Name = jd.Name
	n.Dur = jd.Dur
	n.Prio = jd.Prio
	for _, dep := range jd.After {
		id, ok := g.Jobs.Lookup(dep)
		if !ok {
			return fmt.Errorf("job '%s' depends on unknown job '%s'", jd.Name, dep)
		}
		if !containsInt(n.Deps, id) {
			n.Deps = append(n.Deps, id)
		}
	}
	for _, rq := range jd.Res {
		rid, ok := g.ResNames.Lookup(rq.Name)
		if !ok {
			return fmt.Errorf("job '%s' uses unknown resource '%s'", jd.Name, rq.Name)
		}
		n.addReq(rid, rq.Count)
	}
	for _, rq := range n.Reqs {
		if rq.Count > g.Capacity[rq.Res] {
			return fmt.Errorf("job '%s' needs %d of '%s' but capacity is %d",
				jd.Name, rq.Count, g.ResNames.Name(rq.Res), g.Capacity[rq.Res])
		}
	}
	return nil
}

// addReq merges repeated requests for one resource into a single entry.
func (n *Node) addReq(res, count int) {
	for i := range n.Reqs {
		if n.Reqs[i].Res == res {
			n.Reqs[i].Count += count
			return
		}
	}
	n.Reqs = append(n.Reqs, Req{Res: res, Count: count})
}

func (g *Graph) linkDependents() {
	for i := range g.Nodes {
		for _, d := range g.Nodes[i].Deps {
			g.Nodes[d].Dependents = append(g.Nodes[d].Dependents, i)
		}
	}
}

func (g *Graph) formatCycle(cyc []int) string {
	out := ""
	for _, id := range cyc {
		out += g.Nodes[id].Name + " -> "
	}
	return out + g.Nodes[cyc[0]].Name
}

func containsInt(xs []int, v int) bool {
	for _, x := range xs {
		if x == v {
			return true
		}
	}
	return false
}

// Roots lists jobs that depend on nothing, in job-file order.
func (g *Graph) Roots() []int {
	var out []int
	for i := range g.Nodes {
		if len(g.Nodes[i].Deps) == 0 {
			out = append(out, i)
		}
	}
	return out
}

// Leaves lists jobs that no other job depends on, in job-file order.
func (g *Graph) Leaves() []int {
	var out []int
	for i := range g.Nodes {
		if len(g.Nodes[i].Dependents) == 0 {
			out = append(out, i)
		}
	}
	return out
}

// joinNames renders job ids as a comma separated list.
func (g *Graph) joinNames(ids []int) string {
	out := ""
	for i, id := range ids {
		if i > 0 {
			out += ","
		}
		out += g.Nodes[id].Name
	}
	return out
}
