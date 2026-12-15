package main

const (
	maxWorkers   = 64
	maxJobs      = 5000
	maxResources = 64
	maxDuration  = 1000000
	maxCount     = 1000000
)

// ResourceDecl is one "resource name count" line.
type ResourceDecl struct {
	Name  string
	Count int
	Line  int
}

// ResourceReq is one entry of a job's res= list.
type ResourceReq struct {
	Name  string
	Count int
}

// JobDecl is one "job" line before names are resolved.
type JobDecl struct {
	Name  string
	Dur   int
	Prio  int
	After []string
	Res   []ResourceReq
	Line  int
}

// Problem is the parsed input file.
type Problem struct {
	Workers   int
	Resources []ResourceDecl
	Jobs      []JobDecl
}

// totalRequested sums the units a job asks for across all resources.
func (j *JobDecl) totalRequested() int {
	sum := 0
	for _, r := range j.Res {
		sum += r.Count
	}
	return sum
}

// hasDependency reports whether the job lists name in after=.
func (j *JobDecl) hasDependency(name string) bool {
	for _, a := range j.After {
		if a == name {
			return true
		}
	}
	return false
}
