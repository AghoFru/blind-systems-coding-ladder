package main

import "fmt"

// List is an intrusive doubly linked list. The links live inside Entry, so
// moving an entry never allocates. The head is the most recently used
// entry and the tail is the least recently used one.
type List struct {
	head *Entry
	tail *Entry
	size int
}

// NewList returns an empty list.
func NewList() *List {
	return &List{}
}

// Len returns the number of linked entries.
func (l *List) Len() int {
	return l.size
}

// Head returns the most recently used entry, or nil.
func (l *List) Head() *Entry {
	return l.head
}

// Tail returns the least recently used entry, or nil.
func (l *List) Tail() *Entry {
	return l.tail
}

// PushFront links a detached entry at the head of the list.
func (l *List) PushFront(e *Entry) {
	e.prev = nil
	e.next = l.head
	if l.head != nil {
		l.head.prev = e
	}
	l.head = e
	if l.tail == nil {
		l.tail = e
	}
	l.size++
}

// Unlink removes an entry from the list and clears its links.
func (l *List) Unlink(e *Entry) {
	if e.prev != nil {
		e.prev.next = e.next
	} else {
		l.head = e.next
	}
	if e.next != nil {
		e.next.prev = e.prev
	} else {
		l.tail = e.prev
	}
	e.prev = nil
	e.next = nil
	l.size--
}

// MoveToFront marks an entry as most recently used.
func (l *List) MoveToFront(e *Entry) {
	if l.head == e {
		return
	}
	l.Unlink(e)
	l.PushFront(e)
}

// PopBack unlinks and returns the least recently used entry.
func (l *List) PopBack() *Entry {
	e := l.tail
	if e == nil {
		return nil
	}
	l.Unlink(e)
	return e
}

// Each calls fn for every entry from the most to the least recently used.
// The callback must not change the list.
func (l *List) Each(fn func(e *Entry)) {
	for e := l.head; e != nil; e = e.next {
		fn(e)
	}
}

// Check verifies the link structure in both directions.
func (l *List) Check() error {
	if l.size == 0 {
		if l.head != nil || l.tail != nil {
			return fmt.Errorf("empty list has dangling ends")
		}
		return nil
	}
	if l.head == nil || l.tail == nil {
		return fmt.Errorf("non-empty list lacks an end")
	}
	if l.head.prev != nil || l.tail.next != nil {
		return fmt.Errorf("list end has an outward link")
	}
	forward := 0
	var last *Entry
	for e := l.head; e != nil; e = e.next {
		if e.prev != last {
			return fmt.Errorf("broken back link at %q", e.Key)
		}
		last = e
		forward++
		if forward > l.size {
			return fmt.Errorf("list is longer than its size")
		}
	}
	if last != l.tail {
		return fmt.Errorf("tail does not end the chain")
	}
	if forward != l.size {
		return fmt.Errorf("list size %d but %d linked", l.size, forward)
	}
	backward := 0
	for e := l.tail; e != nil; e = e.prev {
		backward++
		if backward > l.size {
			return fmt.Errorf("backward walk is too long")
		}
	}
	if backward != l.size {
		return fmt.Errorf("backward walk saw %d of %d", backward, l.size)
	}
	return nil
}
