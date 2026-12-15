package main

import "fmt"

// ErrKind classifies a SQLError. The kind is not printed, but callers use it to tell
// user mistakes apart from internal failures.
type ErrKind int

const (
	ErrSyntax ErrKind = iota
	ErrCatalog
	ErrType
	ErrRuntime
)

// SQLError is the only error type the engine returns.
type SQLError struct {
	Kind ErrKind
	Msg  string
}

func (e *SQLError) Error() string {
	return e.Msg
}

func newError(kind ErrKind, format string, args ...any) error {
	return &SQLError{Kind: kind, Msg: fmt.Sprintf(format, args...)}
}
