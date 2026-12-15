package main

import (
	"errors"
	"fmt"
)

const (
	defaultMaxEntries = 8
	defaultMaxBytes   = 256
)

// ErrTooLarge is returned when a single entry can never fit the byte budget.
var ErrTooLarge = errors.New("entry larger than byte budget")

// Entry is one cached item. It carries its own list links.
type Entry struct {
	Key      string
	Value    string
	Deadline int64
	prev     *Entry
	next     *Entry
}

// Size returns the number of bytes the entry charges against the budget.
func (e *Entry) Size() int64 {
	return int64(len(e.Key) + len(e.Value))
}

// Cache combines the recency list, the hash index, the deadline heap and
// the two capacity limits.
type Cache struct {
	list       *List
	index      *Map
	heap       *Heap
	clock      *Clock
	stats      *Stats
	maxEntries int64
	maxBytes   int64
	usedBytes  int64
}

// NewCache builds an empty cache with the default limits.
func NewCache() *Cache {
	return &Cache{
		list:       NewList(),
		index:      NewMap(),
		heap:       NewHeap(),
		clock:      NewClock(),
		stats:      &Stats{},
		maxEntries: defaultMaxEntries,
		maxBytes:   defaultMaxBytes,
	}
}

// Len returns the number of stored entries.
func (c *Cache) Len() int {
	return c.list.Len()
}

// UsedBytes returns the bytes charged by all stored entries.
func (c *Cache) UsedBytes() int64 {
	return c.usedBytes
}

// Tick advances the logical clock.
func (c *Cache) Tick(delta int64) {
	c.clock.Advance(delta)
}

// removeEntry detaches an entry from the list and the index and refunds
// its bytes.
func (c *Cache) removeEntry(e *Entry) {
	c.list.Unlink(e)
	c.forget(e)
}

// forget drops an already unlinked entry from the index and the byte count.
func (c *Cache) forget(e *Entry) {
	c.index.Remove(e.Key)
	c.usedBytes -= e.Size()
}

// overLimit reports whether the cache exceeds either capacity limit.
func (c *Cache) overLimit() bool {
	return int64(c.list.Len()) > c.maxEntries || c.usedBytes > c.maxBytes
}

// evict removes least recently used entries until both limits hold.
func (c *Cache) evict() {
	for c.overLimit() {
		victim := c.list.PopBack()
		if victim == nil {
			return
		}
		c.forget(victim)
		c.stats.RecordEviction()
	}
}

// lookupLive returns the entry for key unless it is missing or past its
// deadline. A past-deadline entry is removed on the spot.
func (c *Cache) lookupLive(key string) *Entry {
	e := c.index.Get(key)
	if e == nil {
		return nil
	}
	if c.clock.IsExpired(e.Deadline) {
		c.removeEntry(e)
		c.stats.RecordExpiration()
		return nil
	}
	return e
}

// SetCapacity changes both limits and evicts down to them.
func (c *Cache) SetCapacity(entries int64, bytes int64) {
	Reap(c)
	c.maxEntries = entries
	c.maxBytes = bytes
	c.evict()
}

// Set stores or replaces a value. The entry becomes the most recently used
// one and receives a fresh deadline.
func (c *Cache) Set(key string, value string, ttl int64) error {
	size := int64(len(key) + len(value))
	if size > c.maxBytes {
		return ErrTooLarge
	}
	Reap(c)
	if old := c.index.Get(key); old != nil {
		c.removeEntry(old)
	}
	e := &Entry{Key: key, Value: value, Deadline: c.clock.DeadlineFor(ttl)}
	c.list.PushFront(e)
	c.index.Insert(key, e)
	c.usedBytes += e.Size()
	if e.Deadline != 0 {
		c.heap.Push(e.Deadline, key)
	}
	c.evict()
	return nil
}

// Get returns the value of a live entry and marks it most recently used.
func (c *Cache) Get(key string) (string, bool) {
	e := c.lookupLive(key)
	if e == nil {
		c.stats.RecordMiss()
		return "", false
	}
	c.list.MoveToFront(e)
	c.stats.RecordHit()
	return e.Value, true
}

// Touch gives a live entry a new deadline and marks it most recently used.
func (c *Cache) Touch(key string, ttl int64) bool {
	e := c.lookupLive(key)
	if e == nil {
		return false
	}
	e.Deadline = c.clock.DeadlineFor(ttl)
	if e.Deadline != 0 {
		c.heap.Push(e.Deadline, key)
	}
	c.list.MoveToFront(e)
	return true
}

// Delete removes a live entry. It does not touch the counters.
func (c *Cache) Delete(key string) bool {
	e := c.lookupLive(key)
	if e == nil {
		return false
	}
	c.removeEntry(e)
	return true
}

// StatsLine reaps first so the occupancy excludes dead entries.
func (c *Cache) StatsLine() string {
	Reap(c)
	return c.stats.Format(c.Len(), c.usedBytes)
}

// Snapshot reaps first and then returns the dump lines.
func (c *Cache) Snapshot() []string {
	Reap(c)
	return DumpLines(c)
}

// Audit checks that the three structures agree with each other.
func (c *Cache) Audit() error {
	if err := c.list.Check(); err != nil {
		return err
	}
	if err := c.index.Check(); err != nil {
		return err
	}
	if err := c.heap.Check(); err != nil {
		return err
	}
	if c.list.Len() != c.index.Len() {
		return fmt.Errorf("list holds %d but index holds %d", c.list.Len(), c.index.Len())
	}
	var sum int64
	var failure error
	c.list.Each(func(e *Entry) {
		sum += e.Size()
		if c.index.Get(e.Key) != e && failure == nil {
			failure = fmt.Errorf("entry %q is not indexed", e.Key)
		}
	})
	if failure != nil {
		return failure
	}
	if sum != c.usedBytes {
		return fmt.Errorf("bytes %d but entries sum to %d", c.usedBytes, sum)
	}
	if c.maxEntries < 1 || c.maxBytes < 1 {
		return fmt.Errorf("limits must be positive")
	}
	if err := c.clock.Check(); err != nil {
		return err
	}
	if err := c.stats.Check(); err != nil {
		return err
	}
	if err := c.checkEntries(); err != nil {
		return err
	}
	if err := c.checkIndexShape(); err != nil {
		return err
	}
	if err := c.checkSchedule(); err != nil {
		return err
	}
	if c.overLimit() {
		return fmt.Errorf("cache exceeds its limits")
	}
	return nil
}

// checkEntries validates the fields of every stored entry.
func (c *Cache) checkEntries() error {
	var failure error
	c.list.Each(func(e *Entry) {
		if failure != nil {
			return
		}
		if err := e.Valid(); err != nil {
			failure = err
		}
	})
	return failure
}

// checkIndexShape makes sure chains stay short and the load factor holds.
func (c *Cache) checkIndexShape() error {
	if c.index.Buckets() < initialBuckets {
		return fmt.Errorf("index shrank below its initial size")
	}
	if c.index.Len()*4 > c.index.Buckets()*3 {
		return fmt.Errorf("index load factor exceeded")
	}
	if c.index.LongestChain() > c.index.Len() {
		return fmt.Errorf("index chain longer than the index")
	}
	seen := 0
	c.index.Each(func(key string, e *Entry) {
		seen++
	})
	if seen != c.index.Len() {
		return fmt.Errorf("index iteration saw %d of %d", seen, c.index.Len())
	}
	return nil
}

// Valid checks the entry fields against the input limits.
func (e *Entry) Valid() error {
	if !validKey(e.Key) {
		return fmt.Errorf("entry key %q has a bad length", e.Key)
	}
	if !validValue(e.Value) {
		return fmt.Errorf("entry %q has a bad value length", e.Key)
	}
	if e.Deadline < 0 {
		return fmt.Errorf("entry %q has a negative deadline", e.Key)
	}
	return nil
}

const auditScanLimit = 4096

// checkSchedule makes sure every expiring entry has a queued deadline. The
// scan is quadratic, so large caches skip it.
func (c *Cache) checkSchedule() error {
	if c.heap.Len() > auditScanLimit || c.Len() > auditScanLimit {
		return nil
	}
	var failure error
	c.list.Each(func(e *Entry) {
		if failure == nil && e.Deadline != 0 && !c.heap.Contains(e.Deadline, e.Key) {
			failure = fmt.Errorf("entry %q has no queued deadline", e.Key)
		}
	})
	return failure
}
