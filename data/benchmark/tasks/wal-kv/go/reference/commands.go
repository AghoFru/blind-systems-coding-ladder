package main

import (
	"bytes"
	"strconv"
	"strings"
)

type session struct {
	wal   wal
	store *store
	out   bytes.Buffer
}

func newSession() *session {
	return &session{store: newStore()}
}

func (s *session) say(text string) {
	s.out.WriteString(text)
	s.out.WriteByte('\n')
}

// parseNumber parses 1 to 9 ASCII digits.
func parseNumber(t string) (int, bool) {
	if len(t) < 1 || len(t) > 9 {
		return 0, false
	}
	for i := 0; i < len(t); i++ {
		if t[i] < '0' || t[i] > '9' {
			return 0, false
		}
	}
	n, err := strconv.Atoi(t)
	return n, err == nil
}

func (s *session) cmdGet(key string) {
	if v, ok := s.store.get(key); ok {
		s.say(key + "=" + v)
	} else {
		s.say(key + " not found")
	}
}

func (s *session) cmdScan(args []string) {
	prefix := ""
	if len(args) == 1 {
		prefix = args[0]
	}
	m := s.store.visible()
	any := false
	for _, k := range sortedKeys(m) {
		if strings.HasPrefix(k, prefix) {
			s.say(k + "=" + m[k])
			any = true
		}
	}
	if !any {
		s.say("(none)")
	}
}

func (s *session) cmdTxn(t recType) {
	active := s.store.inTxn()
	switch {
	case t == recBegin && active:
		s.say("error: transaction already active")
		return
	case t != recBegin && !active:
		s.say("error: no active transaction")
		return
	case t == recBegin:
		s.store.begin()
	case t == recCommit:
		s.store.commit()
	default:
		s.store.abort()
	}
	s.wal.logMarker(t)
	s.say("ok")
}

func (s *session) cmdCrash(n int) {
	s.wal.truncate(n)
	s.wal.recover(s.store)
	s.say("recovered keys=" + strconv.Itoa(len(s.store.committed)) +
		" size=" + strconv.Itoa(s.wal.size()))
}

func (s *session) cmdCheckpoint() {
	if s.store.inTxn() {
		s.say("error: transaction active")
		return
	}
	s.wal.checkpoint(s.store)
	s.say("ok")
}

// argCounts lists the allowed argument counts for each command: min and max.
var argCounts = map[string][2]int{
	"put": {2, 2}, "del": {1, 1}, "get": {1, 1}, "scan": {0, 1}, "logsize": {0, 0},
	"crash": {1, 1}, "corrupt": {1, 1}, "begin": {0, 0}, "commit": {0, 0}, "abort": {0, 0},
	"checkpoint": {0, 0},
}

// runLine runs one command line (no newline) and appends its output lines to s.out.
func (s *session) runLine(line string) {
	tok := strings.FieldsFunc(line, func(r rune) bool { return r == ' ' })
	if len(tok) == 0 {
		return
	}
	name, args := tok[0], tok[1:]
	limits, known := argCounts[name]
	if !known {
		s.say("error: unknown command")
		return
	}
	if len(args) < limits[0] || len(args) > limits[1] {
		s.say("error: bad arguments")
		return
	}
	s.dispatch(name, args)
}

func (s *session) dispatch(name string, args []string) {
	switch name {
	case "put":
		s.wal.logPut(args[0], args[1])
		s.store.put(args[0], args[1])
		s.say("ok")
	case "del":
		s.wal.logDel(args[0])
		s.store.del(args[0])
		s.say("ok")
	case "get":
		s.cmdGet(args[0])
	case "scan":
		s.cmdScan(args)
	case "logsize":
		s.say("logsize " + strconv.Itoa(s.wal.size()))
	case "begin":
		s.cmdTxn(recBegin)
	case "commit":
		s.cmdTxn(recCommit)
	case "abort":
		s.cmdTxn(recAbort)
	case "checkpoint":
		s.cmdCheckpoint()
	default:
		n, ok := parseNumber(args[0])
		switch {
		case !ok:
			s.say("error: bad arguments")
		case name == "crash":
			s.cmdCrash(n)
		case s.wal.flip(n):
			s.say("ok")
		default:
			s.say("error: offset out of range")
		}
	}
}
