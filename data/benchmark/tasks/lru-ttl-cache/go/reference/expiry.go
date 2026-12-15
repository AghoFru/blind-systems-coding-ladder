package main

// Reap drains the deadline heap. Every item whose deadline has been
// reached removes its entry from the cache.
func Reap(c *Cache) {
	for {
		top, ok := c.heap.Peek()
		if !ok || !c.clock.IsExpired(top.deadline) {
			return
		}
		c.heap.Pop()
		e := c.index.Get(top.key)
		if e == nil || e.Deadline != top.deadline {
			continue
		}
		c.removeEntry(e)
		c.stats.RecordExpiration()
	}
}
