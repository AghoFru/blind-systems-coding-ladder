package main

import "errors"

// Clock is the logical clock of the cache. It only moves when a tick
// command is executed, so runs are fully deterministic.
type Clock struct {
	now int64
}

// NewClock returns a clock that starts at time zero.
func NewClock() *Clock {
	return &Clock{now: 0}
}

// Now returns the current logical time.
func (c *Clock) Now() int64 {
	return c.now
}

// Advance moves the clock forward by delta units. Negative deltas are
// ignored because logical time never runs backwards.
func (c *Clock) Advance(delta int64) {
	if delta < 0 {
		return
	}
	c.now += delta
}

// DeadlineFor converts a relative ttl into an absolute deadline. A ttl of
// zero means the entry never expires and is stored as deadline zero.
func (c *Clock) DeadlineFor(ttl int64) int64 {
	if ttl <= 0 {
		return 0
	}
	return c.now + ttl
}

// IsExpired reports whether a deadline has been reached.
func (c *Clock) IsExpired(deadline int64) bool {
	if deadline == 0 {
		return false
	}
	return deadline <= c.now
}

// Remaining returns the time left until the deadline and whether the
// deadline exists at all.
func (c *Clock) Remaining(deadline int64) (int64, bool) {
	if deadline == 0 {
		return 0, false
	}
	return deadline - c.now, true
}

// Check makes sure the clock never went below zero.
func (c *Clock) Check() error {
	if c.now < 0 {
		return errors.New("clock is negative")
	}
	return nil
}
