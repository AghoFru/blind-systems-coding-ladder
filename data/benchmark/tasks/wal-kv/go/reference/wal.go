package main

type wal struct {
	bytes []byte
}

func (w *wal) size() int { return len(w.bytes) }

func (w *wal) logPut(key, value string) {
	w.bytes = append(w.bytes, encodePut([]byte(key), []byte(value))...)
}

func (w *wal) logDel(key string) {
	w.bytes = append(w.bytes, encodeDel([]byte(key))...)
}

func (w *wal) logMarker(t recType) {
	w.bytes = append(w.bytes, encodeMarker(t)...)
}

func (w *wal) truncate(n int) {
	if n < len(w.bytes) {
		w.bytes = w.bytes[:n]
	}
}

// flip complements the byte at off. It reports false if off is out of range.
func (w *wal) flip(off int) bool {
	if off >= len(w.bytes) {
		return false
	}
	w.bytes[off] = ^w.bytes[off]
	return true
}

// checkpoint replaces the log with a compact log of the committed map.
func (w *wal) checkpoint(s *store) {
	w.bytes = nil
	if len(s.committed) == 0 {
		return
	}
	w.logMarker(recBegin)
	for _, k := range sortedKeys(s.committed) {
		w.logPut(k, s.committed[k])
	}
	w.logMarker(recCommit)
}

// apply applies one valid record. It reports false if the record does not fit the
// transaction state.
func apply(s *store, r record) bool {
	switch r.rtype {
	case recPut:
		s.put(string(r.key), string(r.value))
	case recDel:
		s.del(string(r.key))
	case recBegin:
		if s.inTxn() {
			return false
		}
		s.begin()
	case recCommit:
		if !s.inTxn() {
			return false
		}
		s.commit()
	case recAbort:
		if !s.inTxn() {
			return false
		}
		s.abort()
	}
	return true
}

// recover replays the log into an empty store and truncates the log to the last
// boundary at which no transaction was open.
func (w *wal) recover(s *store) {
	s.reset()
	off, good := 0, 0
	for {
		r, ok := decodeRecord(w.bytes, off)
		if !ok || !apply(s, r) {
			break
		}
		off += r.size
		if !s.inTxn() {
			good = off
		}
	}
	s.abort()
	w.bytes = w.bytes[:good]
}
