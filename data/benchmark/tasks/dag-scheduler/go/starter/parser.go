package main

import "strings"

// Parse reads the job file text into a Problem.
func Parse(text string) (*Problem, error) {
	p := &Problem{}
	seenWorkers := false
	seenRun := false
	lines := strings.Split(text, "\n")
	for i, raw := range lines {
		lineNo := i + 1
		fields := splitFields(stripComment(raw))
		if len(fields) == 0 {
			continue
		}
		var err error
		switch fields[0] {
		case "workers":
			if seenWorkers {
				return nil, lineError(lineNo, "workers declared twice")
			}
			seenWorkers = true
			err = parseWorkers(p, fields, lineNo)
		case "resource":
			err = parseResource(p, fields, lineNo)
		case "job":
			err = parseJob(p, fields, lineNo)
		case "run":
			if len(fields) != 1 {
				return nil, lineError(lineNo, "run takes no arguments")
			}
			seenRun = true
		default:
			return nil, lineError(lineNo, "unknown directive '%s'", fields[0])
		}
		if err != nil {
			return nil, err
		}
		if seenRun {
			break
		}
	}
	if !seenWorkers {
		return nil, errMissing("workers")
	}
	if !seenRun {
		return nil, errMissing("run")
	}
	return p, nil
}

type missingError struct{ what string }

func (e *missingError) Error() string { return "missing " + e.what }

func errMissing(what string) error { return &missingError{what} }

func parseWorkers(p *Problem, f []string, line int) error {
	if len(f) != 2 {
		return lineError(line, "workers needs one integer")
	}
	n, ok := parseInt(f[1])
	if !ok || n < 1 || n > maxWorkers {
		return lineError(line, "bad worker count '%s'", f[1])
	}
	p.Workers = n
	return nil
}

func parseResource(p *Problem, f []string, line int) error {
	if len(f) != 3 {
		return lineError(line, "resource needs a name and a count")
	}
	if !validName(f[1]) {
		return lineError(line, "bad resource name '%s'", f[1])
	}
	n, ok := parseInt(f[2])
	if !ok || n < 1 || n > maxCount {
		return lineError(line, "bad resource count '%s'", f[2])
	}
	p.Resources = append(p.Resources, ResourceDecl{Name: f[1], Count: n, Line: line})
	return nil
}

func parseJob(p *Problem, f []string, line int) error {
	if len(f) < 2 {
		return lineError(line, "job needs a name")
	}
	if !validName(f[1]) {
		return lineError(line, "bad job name '%s'", f[1])
	}
	job := JobDecl{Name: f[1], Line: line}
	seen := map[string]bool{}
	for _, tok := range f[2:] {
		key, val, ok := splitPair(tok, '=')
		if !ok {
			return lineError(line, "expected key=value, got '%s'", tok)
		}
		if seen[key] {
			return lineError(line, "attribute '%s' given twice", key)
		}
		seen[key] = true
		if err := applyAttr(&job, key, val, line); err != nil {
			return err
		}
	}
	if !seen["dur"] {
		return lineError(line, "job '%s' has no dur", job.Name)
	}
	p.Jobs = append(p.Jobs, job)
	return nil
}

func applyAttr(job *JobDecl, key, val string, line int) error {
	switch key {
	case "dur":
		n, ok := parseInt(val)
		if !ok || n < 1 || n > maxDuration {
			return lineError(line, "bad duration '%s'", val)
		}
		job.Dur = n
	case "prio":
		n, ok := parseInt(val)
		if !ok {
			return lineError(line, "bad priority '%s'", val)
		}
		job.Prio = n
	case "after":
		for _, name := range splitList(val) {
			if !validName(name) {
				return lineError(line, "bad dependency name '%s'", name)
			}
			job.After = append(job.After, name)
		}
	case "res":
		return parseResList(job, val, line)
	default:
		return lineError(line, "unknown attribute '%s'", key)
	}
	return nil
}

func parseResList(job *JobDecl, val string, line int) error {
	for _, item := range splitList(val) {
		name, cnt, ok := splitPair(item, ':')
		if !ok || !validName(name) {
			return lineError(line, "bad resource request '%s'", item)
		}
		n, ok := parseInt(cnt)
		if !ok || n < 1 || n > maxCount {
			return lineError(line, "bad resource amount '%s'", cnt)
		}
		job.Res = append(job.Res, ResourceReq{Name: name, Count: n})
	}
	return nil
}
