package main

import "fmt"

// Kind identifies the type of a parsed command.
type Kind int

const (
	KindBlank Kind = iota
	KindBad
	KindCap
	KindTick
	KindSet
	KindGet
	KindTouch
	KindDel
	KindStats
	KindDump
)

const (
	maxKeyLen   = 64
	maxValueLen = 256
	maxNumber   = 1000000000
	maxDigits   = 10
)

// Command is one parsed input line.
type Command struct {
	Kind  Kind
	Key   string
	Value string
	Num   int64
	Bytes int64
	TTL   int64
}

// String returns the command name for diagnostics.
func (k Kind) String() string {
	switch k {
	case KindBlank:
		return "blank"
	case KindBad:
		return "bad"
	case KindCap:
		return "cap"
	case KindTick:
		return "tick"
	case KindSet:
		return "set"
	case KindGet:
		return "get"
	case KindTouch:
		return "touch"
	case KindDel:
		return "del"
	case KindStats:
		return "stats"
	case KindDump:
		return "dump"
	}
	return "unknown"
}

func isSpace(b byte) bool {
	switch b {
	case ' ', '\t', '\r', '\n', '\v', '\f':
		return true
	}
	return false
}

// splitFields splits a line on runs of ASCII whitespace.
func splitFields(line string) []string {
	var fields []string
	start := -1
	for i := 0; i < len(line); i++ {
		if isSpace(line[i]) {
			if start >= 0 {
				fields = append(fields, line[start:i])
				start = -1
			}
			continue
		}
		if start < 0 {
			start = i
		}
	}
	if start >= 0 {
		fields = append(fields, line[start:])
	}
	return fields
}

// parseNumber accepts only plain decimal digits with a bounded length and
// value, and rejects anything below min.
func parseNumber(s string, min int64) (int64, bool) {
	if len(s) == 0 || len(s) > maxDigits {
		return 0, false
	}
	var v int64
	for i := 0; i < len(s); i++ {
		ch := s[i]
		if ch < '0' || ch > '9' {
			return 0, false
		}
		v = v*10 + int64(ch-'0')
	}
	if v > maxNumber || v < min {
		return 0, false
	}
	return v, true
}

func badCommand() Command {
	return Command{Kind: KindBad}
}

func validKey(key string) bool {
	return len(key) >= 1 && len(key) <= maxKeyLen
}

func validValue(value string) bool {
	return len(value) >= 1 && len(value) <= maxValueLen
}

func parseCap(args []string) Command {
	if len(args) != 2 {
		return badCommand()
	}
	n, ok := parseNumber(args[0], 1)
	if !ok {
		return badCommand()
	}
	b, ok := parseNumber(args[1], 1)
	if !ok {
		return badCommand()
	}
	return Command{Kind: KindCap, Num: n, Bytes: b}
}

func parseTick(args []string) Command {
	if len(args) != 1 {
		return badCommand()
	}
	t, ok := parseNumber(args[0], 0)
	if !ok {
		return badCommand()
	}
	return Command{Kind: KindTick, Num: t}
}

func parseSet(args []string) Command {
	if len(args) != 3 {
		return badCommand()
	}
	ttl, ok := parseNumber(args[2], 0)
	if !ok {
		return badCommand()
	}
	if !validKey(args[0]) || !validValue(args[1]) {
		return badCommand()
	}
	return Command{Kind: KindSet, Key: args[0], Value: args[1], TTL: ttl}
}

func parseKeyOnly(kind Kind, args []string) Command {
	if len(args) != 1 || !validKey(args[0]) {
		return badCommand()
	}
	return Command{Kind: kind, Key: args[0]}
}

func parseTouch(args []string) Command {
	if len(args) != 2 {
		return badCommand()
	}
	ttl, ok := parseNumber(args[1], 0)
	if !ok || !validKey(args[0]) {
		return badCommand()
	}
	return Command{Kind: KindTouch, Key: args[0], TTL: ttl}
}

func parseBare(kind Kind, args []string) Command {
	if len(args) != 0 {
		return badCommand()
	}
	return Command{Kind: kind}
}

// ParseLine turns one input line into a Command. Blank lines produce
// KindBlank and every malformed line produces KindBad.
func ParseLine(line string) Command {
	fields := splitFields(line)
	if len(fields) == 0 {
		return Command{Kind: KindBlank}
	}
	args := fields[1:]
	switch fields[0] {
	case "cap":
		return parseCap(args)
	case "tick":
		return parseTick(args)
	case "set":
		return parseSet(args)
	case "get":
		return parseKeyOnly(KindGet, args)
	case "touch":
		return parseTouch(args)
	case "del":
		return parseKeyOnly(KindDel, args)
	case "stats":
		return parseBare(KindStats, args)
	case "dump":
		return parseBare(KindDump, args)
	}
	return badCommand()
}

// Validate re-checks a parsed command against the input limits. The parser
// already enforces them, so a failure here means a parser defect.
func (cmd Command) Validate() error {
	switch cmd.Kind {
	case KindCap:
		if cmd.Num < 1 || cmd.Bytes < 1 {
			return fmt.Errorf("%s: limits must be positive", cmd.Kind)
		}
	case KindTick:
		if cmd.Num < 0 || cmd.Num > maxNumber {
			return fmt.Errorf("%s: delta out of range", cmd.Kind)
		}
	case KindSet:
		if !validKey(cmd.Key) || !validValue(cmd.Value) {
			return fmt.Errorf("%s: bad key or value length", cmd.Kind)
		}
		if cmd.TTL < 0 || cmd.TTL > maxNumber {
			return fmt.Errorf("%s: ttl out of range", cmd.Kind)
		}
	case KindTouch:
		if !validKey(cmd.Key) || cmd.TTL < 0 || cmd.TTL > maxNumber {
			return fmt.Errorf("%s: bad key or ttl", cmd.Kind)
		}
	case KindGet, KindDel:
		if !validKey(cmd.Key) {
			return fmt.Errorf("%s: bad key length", cmd.Kind)
		}
	}
	return nil
}
