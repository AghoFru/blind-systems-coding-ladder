package main

import "fmt"

const (
	initialBuckets = 8
	fnvOffset32    = 2166136261
	fnvPrime32     = 16777619
)

// node is one link of a bucket chain.
type node struct {
	key   string
	entry *Entry
	next  *node
}

// Map is a hand-written chained hash map from key to entry.
type Map struct {
	buckets []*node
	size    int
}

// NewMap returns an empty map with the initial bucket count.
func NewMap() *Map {
	return &Map{buckets: make([]*node, initialBuckets)}
}

// hashKey computes the 32 bit FNV-1a hash of a key.
func hashKey(key string) uint32 {
	h := uint32(fnvOffset32)
	for i := 0; i < len(key); i++ {
		h ^= uint32(key[i])
		h *= fnvPrime32
	}
	return h
}

func (m *Map) indexFor(key string) int {
	return int(hashKey(key) & uint32(len(m.buckets)-1))
}

// Len returns the number of stored keys.
func (m *Map) Len() int {
	return m.size
}

// Buckets returns the current bucket count.
func (m *Map) Buckets() int {
	return len(m.buckets)
}

// Get returns the entry for key, or nil.
func (m *Map) Get(key string) *Entry {
	for n := m.buckets[m.indexFor(key)]; n != nil; n = n.next {
		if n.key == key {
			return n.entry
		}
	}
	return nil
}

// Insert stores an entry under key. An existing mapping is replaced.
func (m *Map) Insert(key string, e *Entry) {
	idx := m.indexFor(key)
	for n := m.buckets[idx]; n != nil; n = n.next {
		if n.key == key {
			n.entry = e
			return
		}
	}
	m.buckets[idx] = &node{key: key, entry: e, next: m.buckets[idx]}
	m.size++
	if m.needsGrow() {
		m.grow()
	}
}

func (m *Map) needsGrow() bool {
	return m.size*4 > len(m.buckets)*3
}

// Remove deletes key and reports whether it was present.
func (m *Map) Remove(key string) bool {
	idx := m.indexFor(key)
	var prev *node
	for n := m.buckets[idx]; n != nil; n = n.next {
		if n.key == key {
			if prev == nil {
				m.buckets[idx] = n.next
			} else {
				prev.next = n.next
			}
			m.size--
			return true
		}
		prev = n
	}
	return false
}

// grow doubles the bucket array and rehashes every node.
func (m *Map) grow() {
	old := m.buckets
	m.buckets = make([]*node, len(old)*2)
	for _, head := range old {
		n := head
		for n != nil {
			next := n.next
			idx := m.indexFor(n.key)
			n.next = m.buckets[idx]
			m.buckets[idx] = n
			n = next
		}
	}
}

// Each calls fn for every stored entry in bucket order.
func (m *Map) Each(fn func(key string, e *Entry)) {
	for _, head := range m.buckets {
		for n := head; n != nil; n = n.next {
			fn(n.key, n.entry)
		}
	}
}

// LongestChain returns the length of the longest bucket chain.
func (m *Map) LongestChain() int {
	longest := 0
	for _, head := range m.buckets {
		length := 0
		for n := head; n != nil; n = n.next {
			length++
		}
		if length > longest {
			longest = length
		}
	}
	return longest
}

// Check verifies bucket placement, key identity and the stored size.
func (m *Map) Check() error {
	count := 0
	if len(m.buckets)&(len(m.buckets)-1) != 0 {
		return fmt.Errorf("bucket count %d is not a power of two", len(m.buckets))
	}
	for i, head := range m.buckets {
		for n := head; n != nil; n = n.next {
			count++
			if m.indexFor(n.key) != i {
				return fmt.Errorf("key %q sits in the wrong bucket", n.key)
			}
			if n.entry == nil {
				return fmt.Errorf("key %q has no entry", n.key)
			}
			if n.entry.Key != n.key {
				return fmt.Errorf("key %q points at entry %q", n.key, n.entry.Key)
			}
			if count > m.size {
				return fmt.Errorf("map holds more nodes than its size")
			}
		}
	}
	if count != m.size {
		return fmt.Errorf("map size %d but %d nodes", m.size, count)
	}
	return nil
}
