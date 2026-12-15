package main

import (
	"bytes"
	"fmt"
	"strings"
)

const maxArgs = 12

type Ctx struct {
	store Store
	pack  Pack
	out   Buf
}

type Handler func(ctx *Ctx, argv []string) Status

func parseU32(s string) (uint32, Status) {
	if len(s) == 0 || len(s) > 10 {
		return 0, StBadArgs
	}
	var v uint64
	for i := 0; i < len(s); i++ {
		if s[i] < '0' || s[i] > '9' {
			return 0, StBadArgs
		}
		v = v*10 + uint64(s[i]-'0')
	}
	if v > 0xffffffff {
		return 0, StBadArgs
	}
	return uint32(v), StOK
}

// resolveRef reads a reference: @name for a stored buffer, otherwise hex data ("-" is empty).
func (ctx *Ctx) resolveRef(tok string, out *Buf) Status {
	if strings.HasPrefix(tok, "@") {
		b := ctx.store.get(tok[1:])
		if b == nil {
			return StUnknownBuf
		}
		out.Assign(b.Data)
		return StOK
	}
	return hexDecode(tok, out)
}

func (ctx *Ctx) say(format string, args ...any) {
	ctx.out.AppendStr(fmt.Sprintf(format, args...))
}

func (ctx *Ctx) sayHex(b *Buf) {
	hexEncode(b.Data, &ctx.out)
	ctx.out.Push('\n')
}

func (ctx *Ctx) sayChecksums(data []byte) {
	ctx.say("len=%d adler=%08x crc=%08x\n", len(data), adler32(data), crc32(data))
}

func needArgs(argv []string, n int) Status {
	if len(argv) == n {
		return StOK
	}
	return StBadArgs
}

func cmdGen(ctx *Ctx, argv []string) Status {
	if needArgs(argv, 4) != StOK {
		return StBadArgs
	}
	n, st1 := parseU32(argv[2])
	seed, st2 := parseU32(argv[3])
	if st1 != StOK || st2 != StOK {
		return StBadArgs
	}
	st := ctx.store.gen(argv[1], n, seed)
	if st == StOK {
		ctx.say("ok %s %d\n", argv[1], n)
	}
	return st
}

func cmdCat(ctx *Ctx, argv []string) Status {
	if len(argv) < 3 {
		return StBadArgs
	}
	var all, part Buf
	st := StOK
	for i := 2; i < len(argv) && st == StOK; i++ {
		st = ctx.resolveRef(argv[i], &part)
		if st == StOK {
			all.Append(part.Data)
			if all.Len() > MaxBufferBytes {
				st = StTooLarge
			}
		}
	}
	if st == StOK {
		st = ctx.store.put(argv[1], all.Data)
	}
	if st == StOK {
		ctx.say("ok %s %d\n", argv[1], all.Len())
	}
	return st
}

func cmdSlice(ctx *Ctx, argv []string) Status {
	if needArgs(argv, 5) != StOK {
		return StBadArgs
	}
	off, st1 := parseU32(argv[3])
	n, st2 := parseU32(argv[4])
	if st1 != StOK || st2 != StOK {
		return StBadArgs
	}
	var src Buf
	st := ctx.resolveRef(argv[2], &src)
	if st == StOK && uint64(off)+uint64(n) > uint64(src.Len()) {
		st = StBadArgs
	}
	if st == StOK {
		st = ctx.store.put(argv[1], src.Data[off:off+n])
	}
	if st == StOK {
		ctx.say("ok %s %d\n", argv[1], n)
	}
	return st
}

func cmdFlip(ctx *Ctx, argv []string) Status {
	if needArgs(argv, 5) != StOK {
		return StBadArgs
	}
	pos, st1 := parseU32(argv[3])
	mask, st2 := parseU32(argv[4])
	if st1 != StOK || st2 != StOK || mask > 255 {
		return StBadArgs
	}
	var src Buf
	st := ctx.resolveRef(argv[2], &src)
	if st == StOK && int64(pos) >= int64(src.Len()) {
		st = StBadArgs
	}
	if st == StOK {
		src.Data[pos] ^= byte(mask)
		st = ctx.store.put(argv[1], src.Data)
	}
	if st == StOK {
		ctx.say("ok %s %d\n", argv[1], src.Len())
	}
	return st
}

func cmdSum(ctx *Ctx, argv []string) Status {
	if needArgs(argv, 2) != StOK {
		return StBadArgs
	}
	var b Buf
	st := ctx.resolveRef(argv[1], &b)
	if st == StOK {
		ctx.sayChecksums(b.Data)
	}
	return st
}

func cmdVarintEnc(ctx *Ctx, argv []string) Status {
	if needArgs(argv, 2) != StOK {
		return StBadArgs
	}
	v, st := parseU32(argv[1])
	if st != StOK {
		return StBadArgs
	}
	var b Buf
	varintEncode(&b, v)
	ctx.sayHex(&b)
	return StOK
}

func cmdVarintDec(ctx *Ctx, argv []string) Status {
	if needArgs(argv, 2) != StOK {
		return StBadArgs
	}
	var b Buf
	st := ctx.resolveRef(argv[1], &b)
	if st != StOK {
		return st
	}
	r := NewReader(b.Data)
	v, st := varintDecode(r)
	if st == StOK {
		ctx.say("value=%d used=%d\n", v, r.Pos)
	}
	return st
}

// loadPair reads the two buffers named by argv[a] and argv[b].
func (ctx *Ctx) loadPair(argv []string, a, b int, x, y *Buf) Status {
	if st := ctx.resolveRef(argv[a], x); st != StOK {
		return st
	}
	return ctx.resolveRef(argv[b], y)
}

func cmdDelta(ctx *Ctx, argv []string) Status {
	if needArgs(argv, 3) != StOK {
		return StBadArgs
	}
	var a, b, d Buf
	st := ctx.loadPair(argv, 1, 2, &a, &b)
	if st == StOK {
		st = deltaEncode(a.Data, b.Data, &d)
	}
	if st == StOK {
		ctx.sayHex(&d)
	}
	return st
}

func cmdDeltaTo(ctx *Ctx, argv []string) Status {
	if needArgs(argv, 4) != StOK {
		return StBadArgs
	}
	var a, b, d Buf
	st := ctx.loadPair(argv, 2, 3, &a, &b)
	if st == StOK {
		st = deltaEncode(a.Data, b.Data, &d)
	}
	if st == StOK {
		st = ctx.store.put(argv[1], d.Data)
	}
	if st == StOK {
		ctx.say("ok %s %d\n", argv[1], d.Len())
	}
	return st
}

func (ctx *Ctx) applyCommon(argv []string, summary bool) Status {
	var a, d, out Buf
	st := ctx.loadPair(argv, 1, 2, &a, &d)
	if st == StOK {
		st = deltaApply(a.Data, d.Data, &out)
	}
	if st == StOK && summary {
		ctx.sayChecksums(out.Data)
	} else if st == StOK {
		ctx.sayHex(&out)
	}
	return st
}

func cmdApply(ctx *Ctx, argv []string) Status {
	if needArgs(argv, 3) != StOK {
		return StBadArgs
	}
	return ctx.applyCommon(argv, false)
}

func cmdApplySum(ctx *Ctx, argv []string) Status {
	if needArgs(argv, 3) != StOK {
		return StBadArgs
	}
	return ctx.applyCommon(argv, true)
}

func cmdRoundtrip(ctx *Ctx, argv []string) Status {
	if needArgs(argv, 3) != StOK {
		return StBadArgs
	}
	var a, b, d, out Buf
	st := ctx.loadPair(argv, 1, 2, &a, &b)
	if st == StOK {
		st = deltaEncode(a.Data, b.Data, &d)
	}
	if st == StOK {
		st = deltaApply(a.Data, d.Data, &out)
	}
	if st == StOK {
		if bytes.Equal(out.Data, b.Data) {
			ctx.say("ok delta=%d\n", d.Len())
		} else {
			ctx.say("mismatch delta=%d\n", d.Len())
		}
	}
	return st
}

func cmdOps(ctx *Ctx, argv []string) Status {
	if needArgs(argv, 2) != StOK {
		return StBadArgs
	}
	var d Buf
	st := ctx.resolveRef(argv[1], &d)
	if st == StOK {
		st = deltaListOps(d.Data, &ctx.out)
	}
	return st
}

func cmdPackAdd(ctx *Ctx, argv []string) Status {
	if len(argv) < 4 {
		return StBadArgs
	}
	var data Buf
	st := StBadArgs
	if argv[2] == "raw" && len(argv) == 4 {
		st = ctx.resolveRef(argv[3], &data)
		if st == StOK {
			st = ctx.pack.addRaw(argv[1], data.Data)
		}
	} else if argv[2] == "delta" && len(argv) == 5 {
		st = ctx.resolveRef(argv[4], &data)
		if st == StOK {
			st = ctx.pack.addDelta(argv[1], argv[3], data.Data)
		}
	}
	if st == StOK {
		ctx.say("ok %s\n", argv[1])
	}
	return st
}

func (ctx *Ctx) packLookup(argv []string) (int, Status) {
	if needArgs(argv, 2) != StOK {
		return 0, StBadArgs
	}
	idx := ctx.pack.find(argv[1])
	if idx < 0 {
		return 0, StUnknownID
	}
	return idx, StOK
}

func cmdPackGet(ctx *Ctx, argv []string) Status {
	idx, st := ctx.packLookup(argv)
	if st != StOK {
		return st
	}
	var out Buf
	st = ctx.pack.resolveObject(idx, &out)
	if st == StOK {
		ctx.sayHex(&out)
	}
	return st
}

func cmdPackSum(ctx *Ctx, argv []string) Status {
	idx, st := ctx.packLookup(argv)
	if st != StOK {
		return st
	}
	var out Buf
	st = ctx.pack.resolveObject(idx, &out)
	if st == StOK {
		ctx.sayChecksums(out.Data)
	}
	return st
}

func cmdPackDepth(ctx *Ctx, argv []string) Status {
	idx, st := ctx.packLookup(argv)
	if st == StOK {
		ctx.say("depth=%d\n", ctx.pack.resolveDepth(idx))
	}
	return st
}

func cmdPackVerify(ctx *Ctx, argv []string) Status {
	if needArgs(argv, 1) != StOK {
		return StBadArgs
	}
	st, bad := ctx.pack.resolveVerify()
	if st == StOK {
		ctx.say("ok %d\n", len(ctx.pack.Objs))
		return StOK
	}
	ctx.say("error: %s: %s\n", ctx.pack.Objs[bad].ID, st)
	return StOK
}

var commands = map[string]Handler{
	"gen":         cmdGen,
	"cat":         cmdCat,
	"slice":       cmdSlice,
	"flip":        cmdFlip,
	"sum":         cmdSum,
	"varint-enc":  cmdVarintEnc,
	"varint-dec":  cmdVarintDec,
	"delta":       cmdDelta,
	"delta-to":    cmdDeltaTo,
	"apply":       cmdApply,
	"apply-sum":   cmdApplySum,
	"roundtrip":   cmdRoundtrip,
	"ops":         cmdOps,
	"pack-add":    cmdPackAdd,
	"pack-get":    cmdPackGet,
	"pack-sum":    cmdPackSum,
	"pack-depth":  cmdPackDepth,
	"pack-verify": cmdPackVerify,
}

func isSeparator(r rune) bool {
	return r == ' ' || r == '\t' || r == '\r'
}

func (ctx *Ctx) runLine(line string) {
	argv := strings.FieldsFunc(line, isSeparator)
	if len(argv) == 0 {
		return
	}
	if len(argv) > maxArgs {
		ctx.say("error: %s\n", StBadArgs)
		return
	}
	handler, ok := commands[argv[0]]
	if !ok {
		ctx.say("error: %s\n", StUnknownCmd)
		return
	}
	if st := handler(ctx, argv); st != StOK {
		ctx.say("error: %s\n", st)
	}
}

// runScript runs every line of input and returns the text output.
func runScript(input string) []byte {
	var ctx Ctx
	for _, line := range strings.Split(input, "\n") {
		ctx.runLine(line)
	}
	return ctx.out.Data
}
