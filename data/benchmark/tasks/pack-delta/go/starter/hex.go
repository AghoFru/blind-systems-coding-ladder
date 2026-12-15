package main

func nibble(c byte) int {
	switch {
	case c >= '0' && c <= '9':
		return int(c - '0')
	case c >= 'a' && c <= 'f':
		return int(c-'a') + 10
	case c >= 'A' && c <= 'F':
		return int(c-'A') + 10
	}
	return -1
}

// hexDecode decodes a hex string. The token "-" stands for empty data.
func hexDecode(s string, out *Buf) Status {
	out.Clear()
	if len(s) == 1 && s[0] == '-' {
		return StOK
	}
	if len(s)%2 != 0 {
		return StOddHex
	}
	out.Reserve(len(s) / 2)
	for i := 0; i < len(s); i += 2 {
		hi := nibble(s[i])
		lo := nibble(s[i+1])
		if hi < 0 || lo < 0 {
			out.Clear()
			return StBadHex
		}
		out.Push(byte(hi<<4 | lo))
	}
	return StOK
}

// hexEncode appends lowercase hex of data to out. Empty data becomes "-".
func hexEncode(data []byte, out *Buf) {
	const digits = "0123456789abcdef"
	if len(data) == 0 {
		out.Push('-')
		return
	}
	out.Reserve(len(data) * 2)
	for _, b := range data {
		out.Push(digits[b>>4])
		out.Push(digits[b&15])
	}
}
