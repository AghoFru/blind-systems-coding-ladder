package main

// Heap is a binary min-heap of ints ordered by a caller-supplied predicate.
type Heap struct {
	items []int
	less  func(a, b int) bool
}

func newHeap(less func(a, b int) bool) *Heap {
	return &Heap{less: less}
}

// Len returns the number of queued items.
func (h *Heap) Len() int {
	return len(h.items)
}

// Peek returns the smallest item without removing it.
func (h *Heap) Peek() int {
	return h.items[0]
}

// Push adds an item.
func (h *Heap) Push(v int) {
	h.items = append(h.items, v)
	h.siftUp(len(h.items) - 1)
}

// Pop removes and returns the smallest item.
func (h *Heap) Pop() int {
	top := h.items[0]
	last := len(h.items) - 1
	h.items[0] = h.items[last]
	h.items = h.items[:last]
	if last > 0 {
		h.siftDown(0)
	}
	return top
}

func (h *Heap) siftUp(i int) {
	for i > 0 {
		parent := (i - 1) / 2
		if !h.less(h.items[i], h.items[parent]) {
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
		if left >= n {
			return
		}
		small := left
		right := left + 1
		if right < n && h.less(h.items[right], h.items[left]) {
			small = right
		}
		if !h.less(h.items[small], h.items[i]) {
			return
		}
		h.swap(i, small)
		i = small
	}
}

func (h *Heap) swap(a, b int) {
	h.items[a], h.items[b] = h.items[b], h.items[a]
}
