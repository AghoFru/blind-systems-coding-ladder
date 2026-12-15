package main

// SymTab interns names into dense integer ids in first-seen order.
type SymTab struct {
	names []string
	index map[string]int
}

func newSymTab() *SymTab {
	return &SymTab{index: make(map[string]int)}
}

// Intern returns the id for name and whether it was newly added.
func (t *SymTab) Intern(name string) (int, bool) {
	if id, ok := t.index[name]; ok {
		return id, false
	}
	id := len(t.names)
	t.names = append(t.names, name)
	t.index[name] = id
	return id, true
}

// Lookup returns the id for name without adding it.
func (t *SymTab) Lookup(name string) (int, bool) {
	id, ok := t.index[name]
	return id, ok
}

// Name returns the string for an id.
func (t *SymTab) Name(id int) string {
	return t.names[id]
}

// Len returns the number of interned names.
func (t *SymTab) Len() int {
	return len(t.names)
}

// SortedIDs returns all ids ordered by name ascending.
func (t *SymTab) SortedIDs() []int {
	ids := make([]int, len(t.names))
	for i := range ids {
		ids[i] = i
	}
	for i := 1; i < len(ids); i++ {
		v := ids[i]
		j := i - 1
		for j >= 0 && compareStrings(t.names[ids[j]], t.names[v]) > 0 {
			ids[j+1] = ids[j]
			j--
		}
		ids[j+1] = v
	}
	return ids
}
