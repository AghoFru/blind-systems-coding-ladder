package main

import (
	"strconv"
	"strings"
)

// percent returns busy*100/total rounded half up.
func percent(busy, total int) int {
	if total <= 0 {
		return 0
	}
	return (busy*200 + total) / (2 * total)
}

// FormatReport renders the timeline, makespan, utilization and critical path.
func FormatReport(g *Graph, r *Result, cp CriticalPath, slack []int) string {
	var b strings.Builder
	b.WriteString("timeline:\n")
	for _, rec := range r.Records {
		b.WriteString(formatRecord(g, rec))
		b.WriteString("\n")
	}
	b.WriteString("makespan: " + strconv.Itoa(r.Makespan) + "\n")
	b.WriteString("utilization:\n")
	for w, busy := range r.BusyTime {
		b.WriteString("w" + strconv.Itoa(w+1) + ": ")
		b.WriteString(strconv.Itoa(percent(busy, r.Makespan)) + "%\n")
	}
	b.WriteString("roots: " + g.joinNames(g.Roots()) + "\n")
	b.WriteString("leaves: " + g.joinNames(g.Leaves()) + "\n")
	b.WriteString("resources:\n")
	for id, peak := range r.Peaks {
		b.WriteString(g.ResNames.Name(id) + ": " + strconv.Itoa(peak) + "/" +
			strconv.Itoa(g.Capacity[id]) + "\n")
	}
	b.WriteString("waits:\n")
	for id := range g.Nodes {
		b.WriteString(g.Nodes[id].Name + ": " + strconv.Itoa(r.Waits[id]) + "\n")
	}
	b.WriteString("slack:\n")
	for id := range g.Nodes {
		b.WriteString(g.Nodes[id].Name + ": " + strconv.Itoa(slack[id]) + "\n")
	}
	b.WriteString(formatCritical(g, cp))
	b.WriteString("\n")
	return b.String()
}

func formatRecord(g *Graph, rec Record) string {
	kind := "start"
	if rec.Kind == KindFinish {
		kind = "finish"
	}
	return "t=" + strconv.Itoa(rec.Time) + " " + kind + " " + g.Nodes[rec.Job].Name +
		" w" + strconv.Itoa(rec.Worker+1)
}

func formatCritical(g *Graph, cp CriticalPath) string {
	if len(cp.Jobs) == 0 {
		return "critical path: (none) (length 0)"
	}
	names := make([]string, len(cp.Jobs))
	for i, id := range cp.Jobs {
		names[i] = g.Nodes[id].Name
	}
	return "critical path: " + strings.Join(names, " -> ") + " (length " +
		strconv.Itoa(cp.Length) + ")"
}
