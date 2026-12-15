package main

import "fmt"

func checkCopy(op *DeltaOp, srcLen int) Status {
	if uint64(op.Offset)+uint64(op.Size) > uint64(srcLen) {
		return StCopyRange
	}
	return StOK
}

// deltaApply applies a delta to src and leaves the result in out (cleared first).
func deltaApply(src, delta []byte, out *Buf) Status {
	out.Clear()
	r := NewReader(delta)
	hdr, st := deltaReadHeader(r)
	if st != StOK {
		return st
	}
	if int(hdr.SrcSize) != len(src) {
		return StSrcSize
	}
	if hdr.DstSize > MaxBufferBytes {
		return StTooLarge
	}
	out.Reserve(int(hdr.DstSize))
	for r.Remaining() > 0 {
		op, st := deltaReadOp(r)
		if st != StOK {
			return st
		}
		if out.Len()+int(op.Size) > int(hdr.DstSize) {
			return StOutOverflow
		}
		if op.Kind == OpCopy {
			if st := checkCopy(&op, len(src)); st != StOK {
				return st
			}
			out.Append(src[op.Offset : op.Offset+op.Size])
		} else {
			out.Append(op.Literal)
		}
	}
	if out.Len() != int(hdr.DstSize) {
		return StDstSize
	}
	return StOK
}

// deltaListOps writes a text listing of the header and ops, one per line.
func deltaListOps(delta []byte, out *Buf) Status {
	r := NewReader(delta)
	hdr, st := deltaReadHeader(r)
	if st != StOK {
		return st
	}
	out.AppendStr(fmt.Sprintf("header src=%d dst=%d\n", hdr.SrcSize, hdr.DstSize))
	for r.Remaining() > 0 {
		op, st := deltaReadOp(r)
		if st != StOK {
			return st
		}
		if op.Kind == OpCopy {
			out.AppendStr(fmt.Sprintf("copy off=%d size=%d\n", op.Offset, op.Size))
		} else {
			out.AppendStr(fmt.Sprintf("insert len=%d\n", op.Size))
		}
	}
	return StOK
}
