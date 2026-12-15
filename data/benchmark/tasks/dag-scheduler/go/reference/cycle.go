package main

const (
	colorWhite = iota
	colorGray
	colorBlack
)

type cycleFinder struct {
	g      *Graph
	color  []int
	stack  []int
	order  [][]int
	result []int
}

// FindCycle returns the canonical cycle of the graph or nil when it is acyclic.
// Nodes and their dependencies are visited in name order, and the first back edge
// found closes the reported cycle. The cycle is rotated to its smallest name.
func FindCycle(g *Graph) []int {
	cf := &cycleFinder{g: g, color: make([]int, len(g.Nodes))}
	cf.order = make([][]int, len(g.Nodes))
	for i := range g.Nodes {
		cf.order[i] = cf.sortByName(g.Nodes[i].Deps)
	}
	for _, id := range g.Jobs.SortedIDs() {
		if cf.color[id] == colorWhite && cf.visit(id) {
			return cf.result
		}
	}
	return nil
}

func (cf *cycleFinder) sortByName(ids []int) []int {
	out := append([]int(nil), ids...)
	for i := 1; i < len(out); i++ {
		v := out[i]
		j := i - 1
		for j >= 0 && compareStrings(cf.g.Nodes[out[j]].Name, cf.g.Nodes[v].Name) > 0 {
			out[j+1] = out[j]
			j--
		}
		out[j+1] = v
	}
	return out
}

func (cf *cycleFinder) visit(id int) bool {
	cf.color[id] = colorGray
	cf.stack = append(cf.stack, id)
	for _, dep := range cf.order[id] {
		if cf.color[dep] == colorGray {
			cf.result = cf.canonical(cf.extract(dep))
			return true
		}
		if cf.color[dep] == colorWhite && cf.visit(dep) {
			return true
		}
	}
	cf.stack = cf.stack[:len(cf.stack)-1]
	cf.color[id] = colorBlack
	return false
}

// extract copies the stack from the first occurrence of start to the top.
func (cf *cycleFinder) extract(start int) []int {
	pos := 0
	for i, v := range cf.stack {
		if v == start {
			pos = i
			break
		}
	}
	return append([]int(nil), cf.stack[pos:]...)
}

// canonical returns the lexicographically smallest rotation by job name.
func (cf *cycleFinder) canonical(cyc []int) []int {
	best := 0
	for r := 1; r < len(cyc); r++ {
		if cf.rotationLess(cyc, r, best) {
			best = r
		}
	}
	out := make([]int, len(cyc))
	for i := range cyc {
		out[i] = cyc[(best+i)%len(cyc)]
	}
	return out
}

func (cf *cycleFinder) rotationLess(cyc []int, a, b int) bool {
	n := len(cyc)
	for i := 0; i < n; i++ {
		x := cf.g.Nodes[cyc[(a+i)%n]].Name
		y := cf.g.Nodes[cyc[(b+i)%n]].Name
		if c := compareStrings(x, y); c != 0 {
			return c < 0
		}
	}
	return false
}
