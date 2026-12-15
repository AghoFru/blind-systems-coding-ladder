package main

const varintMaxBytes = 5

// varintEncode writes LEB128: seven bits per byte, low group first, 0x80 continues.
func varintEncode(out *Buf, value uint32) {
	for value >= 0x80 {
		out.Push(byte(value&0x7f) | 0x80)
		value >>= 7
	}
	out.Push(byte(value))
}

func varintDecode(r *Reader) (uint32, Status) {
	var result uint32
	for i := 0; i < varintMaxBytes; i++ {
		b, st := r.U8()
		if st != StOK {
			return 0, StTruncVarint
		}
		group := uint32(b & 0x7f)
		if i == varintMaxBytes-1 && group > 0x0f {
			return 0, StVarintOverflow
		}
		result |= group << (7 * uint(i))
		if b&0x80 == 0 {
			return result, StOK
		}
	}
	return 0, StVarintOverflow
}
