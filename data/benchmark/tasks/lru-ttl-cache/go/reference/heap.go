package main

import "fmt"

// item is one scheduled expiry. The sequence number breaks ties so equal
// deadlines pop in insertion order.
type item struct {
	deadline int64
	seq      uint64
	key      string
}

// Heap is a binary min-heap of expiry items.
type Heap struct {
	items   []item
	nextSeq uint64
}

// NewHeap returns an empty heap.
func NewHeap() *Heap {
	return &Heap{}
}

// Len returns the number of queued items.
func (h *Heap) Len() int {
	return len(h.items)
}

func less(a, b item) bool {
	if a.deadline != b.deadline {
		return a.deadline < b.deadline
	}
	return a.seq < b.seq
}

func (h *Heap) swap(i, j int) {
	h.items[i], h.items[j] = h.items[j], h.items[i]
}

// Push schedules a key for the given deadline.
func (h *Heap) Push(deadline int64, key string) {
	h.items = append(h.items, item{deadline: deadline, seq: h.nextSeq, key: key})
	h.nextSeq++
	h.siftUp(len(h.items) - 1)
}

// Peek returns the earliest item without removing it.
func (h *Heap) Peek() (item, bool) {
	if len(h.items) == 0 {
		return item{}, false
	}
	return h.items[0], true
}

// Pop removes and returns the earliest item.
func (h *Heap) Pop() (item, bool) {
	if len(h.items) == 0 {
		return item{}, false
	}
	top := h.items[0]
	last := len(h.items) - 1
	h.items[0] = h.items[last]
	h.items[last] = item{}
	h.items = h.items[:last]
	if last > 0 {
		h.siftDown(0)
	}
	return top, true
}

func (h *Heap) siftUp(i int) {
	for i > 0 {
		parent := (i - 1) / 2
		if !less(h.items[i], h.items[parent]) {
			return
		}
		h.swap(i, parent)
		i = parent
	}
}

func (h *Heap) siftDown(i int) {
	n := len(h.items)
	for {
		left := 2*i + 1
		right := left + 1
		smallest := i
		if left < n && less(h.items[left], h.items[smallest]) {
			smallest = left
		}
		if right < n && less(h.items[right], h.items[smallest]) {
			smallest = right
		}
		if smallest == i {
			return
		}
		h.swap(i, smallest)
		i = smallest
	}
}

// Check verifies the heap order of every parent and child pair.
func (h *Heap) Check() error {
	for i := 1; i < len(h.items); i++ {
		parent := (i - 1) / 2
		if less(h.items[i], h.items[parent]) {
			return fmt.Errorf("heap item %d is ahead of its parent", i)
		}
		if h.items[i].deadline <= 0 {
			return fmt.Errorf("heap item %d has no deadline", i)
		}
	}
	if len(h.items) > 0 && h.items[0].deadline <= 0 {
		return fmt.Errorf("heap root has no deadline")
	}
	return nil
}

// Contains reports whether an item with this deadline and key is queued.
func (h *Heap) Contains(deadline int64, key string) bool {
	for _, it := range h.items {
		if it.deadline == deadline && it.key == key {
			return true
		}
	}
	return false
}
