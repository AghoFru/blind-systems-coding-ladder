package main

import "sort"

// store holds the committed map plus an optional transaction view.
type store struct {
	committed map[string]string
	view      map[string]string
	active    bool
}

func newStore() *store {
	return &store{committed: map[string]string{}}
}

func (s *store) inTxn() bool { return s.active }

func (s *store) begin() {
	s.view = make(map[string]string, len(s.committed))
	for k, v := range s.committed {
		s.view[k] = v
	}
	s.active = true
}

func (s *store) commit() {
	s.committed = s.view
	s.view = nil
	s.active = false
}

func (s *store) abort() {
	s.view = nil
	s.active = false
}

// visible is the map that reads see: the view inside a transaction, else the committed map.
func (s *store) visible() map[string]string {
	if s.active {
		return s.view
	}
	return s.committed
}

func (s *store) put(key, value string) { s.visible()[key] = value }

func (s *store) del(key string) { delete(s.visible(), key) }

func (s *store) get(key string) (string, bool) {
	v, ok := s.visible()[key]
	return v, ok
}

func (s *store) reset() {
	s.committed = map[string]string{}
	s.abort()
}

// sortedKeys returns the keys of m in unsigned byte order.
func sortedKeys(m map[string]string) []string {
	keys := make([]string, 0, len(m))
	for k := range m {
		keys = append(keys, k)
	}
	sort.Strings(keys)
	return keys
}
