package main

const (
	blockSize   = 16
	hashBuckets = 4096
	maxChain    = 16
)

type blockIndex struct {
	head   [hashBuckets]int32
	next   []int32
	blocks int
}

func bucketOf(p []byte) int {
	return int(blockHash(p[:blockSize]) % hashBuckets)
}

// indexBuild places blocks at multiples of blockSize. Inserting from the last block to
// the first leaves each chain in ascending offset order.
func indexBuild(src []byte) *blockIndex {
	ix := &blockIndex{}
	for i := range ix.head {
		ix.head[i] = -1
	}
	ix.blocks = len(src) / blockSize
	ix.next = make([]int32, ix.blocks+1)
	for b := ix.blocks - 1; b >= 0; b-- {
		bucket := bucketOf(src[b*blockSize:])
		ix.next[b] = ix.head[bucket]
		ix.head[bucket] = int32(b)
	}
	return ix
}

func matchLen(a, b []byte) int {
	limit := len(a)
	if len(b) < limit {
		limit = len(b)
	}
	if limit > copyMaxSize {
		limit = copyMaxSize
	}
	n := 0
	for n < limit && a[n] == b[n] {
		n++
	}
	return n
}

// findMatch returns the longest match at dst, preferring the lowest offset on ties.
func findMatch(ix *blockIndex, src, dst []byte) (int, uint32) {
	if len(dst) < blockSize {
		return 0, 0
	}
	best := 0
	var offset uint32
	cand := ix.head[bucketOf(dst)]
	for tries := 0; cand >= 0 && tries < maxChain; tries++ {
		pos := int(cand) * blockSize
		n := matchLen(src[pos:], dst)
		if n > best {
			best = n
			offset = uint32(pos)
		}
		cand = ix.next[cand]
	}
	if best >= blockSize {
		return best, offset
	}
	return 0, 0
}

// deltaEncode builds a delta that turns src into dst. The output is deterministic.
func deltaEncode(src, dst []byte, out *Buf) Status {
	deltaWriteHeader(out, DeltaHeader{SrcSize: uint32(len(src)), DstSize: uint32(len(dst))})
	ix := indexBuild(src)
	pos := 0
	pending := 0
	for pos < len(dst) {
		n, offset := findMatch(ix, src, dst[pos:])
		if n == 0 {
			pos++
			continue
		}
		if pos > pending {
			deltaWriteInsert(out, dst[pending:pos])
		}
		deltaWriteCopy(out, offset, uint32(n))
		pos += n
		pending = pos
	}
	if pos > pending {
		deltaWriteInsert(out, dst[pending:pos])
	}
	return StOK
}
