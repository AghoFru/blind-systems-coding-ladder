package main

import (
	"errors"
	"strconv"
)

// Stats holds the counters reported by the stats command.
type Stats struct {
	Hits        int64
	Misses      int64
	Evictions   int64
	Expirations int64
}

// RecordHit counts a successful get.
func (s *Stats) RecordHit() {
	s.Hits++
}

// RecordMiss counts a get that found no live entry.
func (s *Stats) RecordMiss() {
	s.Misses++
}

// RecordEviction counts an entry removed to satisfy a capacity limit.
func (s *Stats) RecordEviction() {
	s.Evictions++
}

// RecordExpiration counts an entry removed because its deadline passed.
func (s *Stats) RecordExpiration() {
	s.Expirations++
}

// Format renders the counters together with the current occupancy.
func (s *Stats) Format(entries int, bytes int64) string {
	return "hits=" + strconv.FormatInt(s.Hits, 10) +
		" misses=" + strconv.FormatInt(s.Misses, 10) +
		" evictions=" + strconv.FormatInt(s.Evictions, 10) +
		" expirations=" + strconv.FormatInt(s.Expirations, 10) +
		" entries=" + strconv.Itoa(entries) +
		" bytes=" + strconv.FormatInt(bytes, 10)
}

// Check makes sure no counter went negative.
func (s *Stats) Check() error {
	if s.Hits < 0 || s.Misses < 0 || s.Evictions < 0 || s.Expirations < 0 {
		return errors.New("negative counter")
	}
	return nil
}
