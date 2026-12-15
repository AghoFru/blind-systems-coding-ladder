package main

const (
	opCopyFlag      = 0x80
	copyOffsetBytes = 4
	copySizeBytes   = 3
	copySizeBits    = 16
	copyMaxSize     = 0x10000
	copyZeroSize    = 1 << (copySizeBits - 1)
	insertMax       = 127
)

type OpKind int

const (
	OpCopy OpKind = iota
	OpInsert
)

type DeltaOp struct {
	Kind    OpKind
	Offset  uint32
	Size    uint32
	Literal []byte
}

type DeltaHeader struct {
	SrcSize uint32
	DstSize uint32
}

func deltaWriteHeader(out *Buf, hdr DeltaHeader) {
	varintEncode(out, hdr.SrcSize)
	varintEncode(out, hdr.DstSize)
}

func deltaReadHeader(r *Reader) (DeltaHeader, Status) {
	var hdr DeltaHeader
	var st Status
	hdr.SrcSize, st = varintDecode(r)
	if st != StOK {
		return hdr, st
	}
	hdr.DstSize, st = varintDecode(r)
	return hdr, st
}

// deltaWriteCopy appends one copy op. A size of copyMaxSize is written with no size bytes.
func deltaWriteCopy(out *Buf, offset, size uint32) {
	cmdPos := out.Len()
	cmd := byte(opCopyFlag)
	out.Push(0)
	for i := 0; i < copyOffsetBytes; i++ {
		b := byte(offset >> (8 * uint(i)))
		if b != 0 {
			cmd |= byte(1 << uint(i))
			out.Push(b)
		}
	}
	if size != copyMaxSize {
		for i := 0; i < copySizeBytes; i++ {
			b := byte(size >> (8 * uint(i)))
			if b != 0 {
				cmd |= byte(0x10 << uint(i))
				out.Push(b)
			}
		}
	}
	out.Data[cmdPos] = cmd
}

// deltaWriteInsert appends insert ops for the literal bytes, in chunks of at most insertMax.
func deltaWriteInsert(out *Buf, data []byte) {
	for len(data) > 0 {
		chunk := len(data)
		if chunk > insertMax {
			chunk = insertMax
		}
		out.Push(byte(chunk))
		out.Append(data[:chunk])
		data = data[chunk:]
	}
}

func readCopy(r *Reader, cmd byte) (DeltaOp, Status) {
	var offset, size uint32
	for i := 0; i < copyOffsetBytes; i++ {
		if cmd&(1<<uint(i)) != 0 {
			b, st := r.U8()
			if st != StOK {
				return DeltaOp{}, st
			}
			offset |= uint32(b) << (8 * uint(i))
		}
	}
	for i := 0; i < copySizeBytes; i++ {
		if cmd&(0x10<<uint(i)) != 0 {
			b, st := r.U8()
			if st != StOK {
				return DeltaOp{}, st
			}
			size |= uint32(b) << (8 * uint(i))
		}
	}
	if size == 0 {
		size = copyZeroSize
	}
	return DeltaOp{Kind: OpCopy, Offset: offset, Size: size}, StOK
}

func deltaReadOp(r *Reader) (DeltaOp, Status) {
	cmd, st := r.U8()
	if st != StOK {
		return DeltaOp{}, st
	}
	if cmd&opCopyFlag != 0 {
		return readCopy(r, cmd)
	}
	if cmd == 0 {
		return DeltaOp{}, StBadOpcode
	}
	lit, st := r.Take(int(cmd))
	if st != StOK {
		return DeltaOp{}, st
	}
	return DeltaOp{Kind: OpInsert, Size: uint32(cmd), Literal: lit}, StOK
}
