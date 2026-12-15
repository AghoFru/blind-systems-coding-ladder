package main

const (
	maxIDLen   = 32
	maxObjects = 1024
)

type ObjKind int

const (
	ObjRaw ObjKind = iota
	ObjDelta
)

// PackObject is one stored object. Base is the index of the base object, -1 for raw
// objects. Payload holds raw bytes, or the delta for delta objects. Size is the size of
// the resolved content.
type PackObject struct {
	ID      string
	Kind    ObjKind
	Base    int
	Payload Buf
	Size    uint32
}

type Pack struct {
	Objs []PackObject
}

// find returns the object index for id, or -1.
func (p *Pack) find(id string) int {
	for i := range p.Objs {
		if p.Objs[i].ID == id {
			return i
		}
	}
	return -1
}

func validID(id string) bool {
	if len(id) == 0 || len(id) > maxIDLen {
		return false
	}
	for i := 0; i < len(id); i++ {
		c := id[i]
		ok := (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
			c == '_' || c == '-'
		if !ok {
			return false
		}
	}
	return true
}

func (p *Pack) checkSlot(id string) Status {
	if !validID(id) {
		return StBadName
	}
	if p.find(id) >= 0 {
		return StDupID
	}
	if len(p.Objs) >= maxObjects {
		return StTooLarge
	}
	return StOK
}

func (p *Pack) addRaw(id string, data []byte) Status {
	if st := p.checkSlot(id); st != StOK {
		return st
	}
	obj := PackObject{ID: id, Kind: ObjRaw, Base: -1, Size: uint32(len(data))}
	obj.Payload.Append(data)
	p.Objs = append(p.Objs, obj)
	return StOK
}

// addDelta needs an existing base whose size matches the delta header. The delta is not
// applied here.
func (p *Pack) addDelta(id, baseID string, delta []byte) Status {
	base := p.find(baseID)
	if base < 0 {
		return StUnknownBase
	}
	hdr, st := deltaReadHeader(NewReader(delta))
	if st != StOK {
		return st
	}
	if hdr.SrcSize != p.Objs[base].Size {
		return StBaseSize
	}
	if st := p.checkSlot(id); st != StOK {
		return st
	}
	obj := PackObject{ID: id, Kind: ObjDelta, Base: base, Size: hdr.DstSize}
	obj.Payload.Append(delta)
	p.Objs = append(p.Objs, obj)
	return StOK
}
