package main

import "encoding/binary"

type recType byte

const (
	recPut    recType = 1
	recDel    recType = 2
	recBegin  recType = 3
	recCommit recType = 4
	recAbort  recType = 5
)

type record struct {
	rtype recType
	size  int
	key   []byte
	value []byte
}

func appendU32(b []byte, v uint32) []byte {
	return binary.LittleEndian.AppendUint32(b, v)
}

func seal(body []byte) []byte {
	return appendU32(body, crc32Of(body))
}

func encodePut(key, value []byte) []byte {
	b := []byte{byte(recPut)}
	b = appendU32(b, uint32(len(key)))
	b = appendU32(b, uint32(len(value)))
	b = append(b, key...)
	b = append(b, value...)
	return seal(b)
}

func encodeDel(key []byte) []byte {
	b := []byte{byte(recDel)}
	b = appendU32(b, uint32(len(key)))
	b = append(b, key...)
	return seal(b)
}

func encodeMarker(t recType) []byte {
	return seal([]byte{byte(t)})
}

// decodeRecord decodes the record at off. It reports false if the record is torn,
// has an unknown type or a bad crc.
func decodeRecord(log []byte, off int) (record, bool) {
	if off >= len(log) {
		return record{}, false
	}
	rest := len(log) - off
	le := binary.LittleEndian
	var klen, vlen uint64
	var size uint64
	t := recType(log[off])
	switch t {
	case recPut:
		if rest < 9 {
			return record{}, false
		}
		klen = uint64(le.Uint32(log[off+1:]))
		vlen = uint64(le.Uint32(log[off+5:]))
		size = 13 + klen + vlen
	case recDel:
		if rest < 5 {
			return record{}, false
		}
		klen = uint64(le.Uint32(log[off+1:]))
		size = 9 + klen
	case recBegin, recCommit, recAbort:
		size = 5
	default:
		return record{}, false
	}
	if size > uint64(rest) {
		return record{}, false
	}
	n := int(size)
	if crc32Of(log[off:off+n-4]) != le.Uint32(log[off+n-4:]) {
		return record{}, false
	}
	r := record{rtype: t, size: n}
	k, v := int(klen), int(vlen)
	switch t {
	case recPut:
		r.key = append([]byte(nil), log[off+9:off+9+k]...)
		r.value = append([]byte(nil), log[off+9+k:off+9+k+v]...)
	case recDel:
		r.key = append([]byte(nil), log[off+5:off+5+k]...)
	}
	return r, true
}
