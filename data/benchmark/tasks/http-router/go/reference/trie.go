package main

import "strings"

type segKind int

const (
	kindStatic segKind = iota
	kindParam
	kindWild
)

type patSeg struct {
	kind segKind
	text string // literal for static segments, name otherwise
}

// entry is a route stored at a node.
type entry struct {
	method  string
	handler string
	names   []string
}

type node struct {
	statics map[string]*node
	param   *node
	exact   []entry // routes that end at this node
	wild    []entry // routes with a wildcard as the next segment
}

type trie struct {
	root    *node
	methods []string // distinct registered methods
}

func newNode() *node {
	return &node{statics: map[string]*node{}}
}

func newTrie() *trie {
	return &trie{root: newNode()}
}

func findEntry(list []entry, method string) *entry {
	for i := range list {
		if list[i].method == method {
			return &list[i]
		}
	}
	return nil
}

func parsePattern(pattern string) []patSeg {
	var segs []patSeg
	for _, part := range strings.Split(pattern, "/") {
		switch {
		case part == "":
		case part[0] == ':':
			segs = append(segs, patSeg{kindParam, part[1:]})
		case part[0] == '*':
			segs = append(segs, patSeg{kindWild, part[1:]})
		default:
			segs = append(segs, patSeg{kindStatic, part})
		}
	}
	return segs
}

func (t *trie) noteMethod(method string) {
	for _, m := range t.methods {
		if m == method {
			return
		}
	}
	t.methods = append(t.methods, method)
}

// insert adds a route. It returns false when the same method and shape exist.
func (t *trie) insert(method, pattern, handler string) bool {
	cur := t.root
	var names []string
	segs := parsePattern(pattern)
	for i, s := range segs {
		if s.kind == kindWild {
			names = append(names, s.text)
			if i != len(segs)-1 {
				return false
			}
			break
		}
		if s.kind == kindParam {
			names = append(names, s.text)
			if cur.param == nil {
				cur.param = newNode()
			}
			cur = cur.param
		} else {
			child, ok := cur.statics[s.text]
			if !ok {
				child = newNode()
				cur.statics[s.text] = child
			}
			cur = child
		}
	}
	target := &cur.exact
	if len(segs) > 0 && segs[len(segs)-1].kind == kindWild {
		target = &cur.wild
	}
	if findEntry(*target, method) != nil {
		return false
	}
	*target = append(*target, entry{method, handler, names})
	t.noteMethod(method)
	return true
}

// match is the result of a successful lookup.
type match struct {
	handler string
	names   []string
	values  []string
}

func (n *node) find(method string, segs []string, i int, caps []string) *match {
	if i == len(segs) {
		if e := findEntry(n.exact, method); e != nil {
			return &match{e.handler, e.names, append([]string(nil), caps...)}
		}
		return nil
	}
	if child, ok := n.statics[segs[i]]; ok {
		if m := child.find(method, segs, i+1, caps); m != nil {
			return m
		}
	}
	if n.param != nil {
		if m := n.param.find(method, segs, i+1, append(caps, segs[i])); m != nil {
			return m
		}
	}
	if e := findEntry(n.wild, method); e != nil {
		rest := strings.Join(segs[i:], "/")
		return &match{e.handler, e.names, append(append([]string(nil), caps...), rest)}
	}
	return nil
}

// lookup matches decoded segments for one method.
func (t *trie) lookup(method string, segs []string) *match {
	return t.root.find(method, segs, 0, nil)
}

// matchingMethods lists the registered methods that match the segments.
func (t *trie) matchingMethods(segs []string) []string {
	var out []string
	for _, m := range t.methods {
		if t.lookup(m, segs) != nil {
			out = append(out, m)
		}
	}
	return out
}
