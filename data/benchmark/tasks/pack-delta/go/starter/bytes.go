package main

// MaxBufferBytes bounds every buffer the program builds from input.
const MaxBufferBytes = 4 << 20

// Status is the result code shared by all modules.
type Status int

const (
	StOK Status = iota
	StOddHex
	StBadHex
	StTruncVarint
	StVarintOverflow
	StEOF
	StSrcSize
	StDstSize
	StCopyRange
	StBadOpcode
	StOutOverflow
	StDupID
	StUnknownBase
	StUnknownID
	StTooDeep
	StBaseSize
	StTooLarge
	StBadArgs
	StUnknownCmd
	StUnknownBuf
	StBadName
)

func (s Status) String() string {
	switch s {
	case StOK:
		return "ok"
	case StOddHex:
		return "odd hex length"
	case StBadHex:
		return "invalid hex digit"
	case StTruncVarint:
		return "truncated varint"
	case StVarintOverflow:
		return "varint overflow"
	case StEOF:
		return "unexpected end of data"
	case StSrcSize:
		return "source size mismatch"
	case StDstSize:
		return "target size mismatch"
	case StCopyRange:
		return "copy out of range"
	case StBadOpcode:
		return "reserved opcode"
	case StOutOverflow:
		return "output exceeds target size"
	case StDupID:
		return "duplicate id"
	case StUnknownBase:
		return "unknown base"
	case StUnknownID:
		return "unknown id"
	case StTooDeep:
		return "chain too deep"
	case StBaseSize:
		return "base size mismatch"
	case StTooLarge:
		return "too large"
	case StBadArgs:
		return "bad arguments"
	case StUnknownCmd:
		return "unknown command"
	case StUnknownBuf:
		return "unknown buffer"
	case StBadName:
		return "bad name"
	}
	return "unknown status"
}

// Buf is a growable byte buffer.
type Buf struct {
	Data []byte
}

func (b *Buf) Len() int {
	return len(b.Data)
}

func (b *Buf) Clear() {
	b.Data = b.Data[:0]
}

func (b *Buf) Reserve(extra int) {
	need := len(b.Data) + extra
	if need <= cap(b.Data) {
		return
	}
	grown := make([]byte, len(b.Data), need)
	copy(grown, b.Data)
	b.Data = grown
}

func (b *Buf) Push(v byte) {
	b.Data = append(b.Data, v)
}

func (b *Buf) Append(src []byte) {
	b.Data = append(b.Data, src...)
}

func (b *Buf) AppendStr(s string) {
	b.Data = append(b.Data, s...)
}

func (b *Buf) Assign(src []byte) {
	b.Clear()
	b.Append(src)
}

// Reader walks a byte slice with bounds checks.
type Reader struct {
	Data []byte
	Pos  int
}

func NewReader(data []byte) *Reader {
	return &Reader{Data: data}
}

func (r *Reader) Remaining() int {
	return len(r.Data) - r.Pos
}

func (r *Reader) U8() (byte, Status) {
	if r.Pos >= len(r.Data) {
		return 0, StEOF
	}
	v := r.Data[r.Pos]
	r.Pos++
	return v, StOK
}

func (r *Reader) Take(n int) ([]byte, Status) {
	if n > r.Remaining() {
		return nil, StEOF
	}
	out := r.Data[r.Pos : r.Pos+n]
	r.Pos += n
	return out, StOK
}
