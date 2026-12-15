package main

const (
	maxNames   = 64
	maxNameLen = 32
)

type Slot struct {
	Name string
	Data Buf
}

type Store struct {
	Slots []Slot
}

func nameOK(name string) bool {
	return validID(name) && len(name) <= maxNameLen
}

// get returns the buffer for name, or nil.
func (s *Store) get(name string) *Buf {
	for i := range s.Slots {
		if s.Slots[i].Name == name {
			return &s.Slots[i].Data
		}
	}
	return nil
}

func (s *Store) slotFor(name string) *Slot {
	for i := range s.Slots {
		if s.Slots[i].Name == name {
			return &s.Slots[i]
		}
	}
	if len(s.Slots) >= maxNames {
		return nil
	}
	s.Slots = append(s.Slots, Slot{Name: name})
	return &s.Slots[len(s.Slots)-1]
}

// put creates or replaces the buffer for name.
func (s *Store) put(name string, data []byte) Status {
	if !nameOK(name) {
		return StBadName
	}
	if len(data) > MaxBufferBytes {
		return StTooLarge
	}
	slot := s.slotFor(name)
	if slot == nil {
		return StTooLarge
	}
	slot.Data.Assign(data)
	return StOK
}

// gen fills n bytes from xorshift32 seeded with seed (0 is treated as 1). Each step is
// x ^= x << 13; x ^= x >> 17; x ^= x << 5 and the byte is (x >> 8) & 0xff.
func (s *Store) gen(name string, n, seed uint32) Status {
	if n > MaxBufferBytes {
		return StTooLarge
	}
	tmp := make([]byte, n)
	x := seed
	if x == 0 {
		x = 1
	}
	for i := range tmp {
		x ^= x << 13
		x ^= x >> 17
		x ^= x << 5
		tmp[i] = byte((x >> 8) & 0xff)
	}
	return s.put(name, tmp)
}
