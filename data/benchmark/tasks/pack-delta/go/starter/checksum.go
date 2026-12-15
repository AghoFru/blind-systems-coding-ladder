package main

const adlerMod = 65521

func adler32(data []byte) uint32 {
	var a uint32 = 1
	var b uint32
	for _, v := range data {
		a = (a + uint32(v)) % adlerMod
		b = (b + a) % adlerMod
	}
	return b<<16 | a
}

var crcTable [256]uint32
var crcReady bool

func crcBuild() {
	for i := uint32(0); i < 256; i++ {
		c := i
		for k := 0; k < 8; k++ {
			if c&1 != 0 {
				c = 0xedb88320 ^ (c >> 1)
			} else {
				c >>= 1
			}
		}
		crcTable[i] = c
	}
	crcReady = true
}

func crc32(data []byte) uint32 {
	if !crcReady {
		crcBuild()
	}
	c := uint32(0xffffffff)
	for _, v := range data {
		c = crcTable[(c^uint32(v))&0xff] ^ (c >> 8)
	}
	return c ^ 0xffffffff
}

// blockHash indexes fixed-size blocks for the delta encoder.
func blockHash(data []byte) uint32 {
	h := uint32(2166136261)
	for _, v := range data {
		h ^= uint32(v)
		h *= 16777619
	}
	return h
}
