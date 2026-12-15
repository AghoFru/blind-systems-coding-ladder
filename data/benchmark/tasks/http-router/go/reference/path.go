package main

import "strings"

func hexValue(c byte) int {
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

// validPercent checks that every '%' starts a valid, non-NUL escape.
func validPercent(path string) bool {
	for i := 0; i < len(path); i++ {
		if path[i] != '%' {
			continue
		}
		if i+2 >= len(path) {
			return false
		}
		hi, lo := hexValue(path[i+1]), hexValue(path[i+2])
		if hi < 0 || lo < 0 || hi*16+lo == 0 {
			return false
		}
		i += 2
	}
	return true
}

// decodeSegment expands %XX escapes. The input has already been validated.
func decodeSegment(seg string) string {
	if !strings.Contains(seg, "%") {
		return seg
	}
	var sb strings.Builder
	for i := 0; i < len(seg); i++ {
		if seg[i] == '%' {
			sb.WriteByte(byte(hexValue(seg[i+1])*16 + hexValue(seg[i+2])))
			i += 2
		} else {
			sb.WriteByte(seg[i])
		}
	}
	return sb.String()
}

// normalize removes empty and dot segments on the raw path and resolves "..".
// It returns the kept raw segments and the normalized path.
func normalize(path string) ([]string, string) {
	kept := []string{}
	for _, seg := range strings.Split(path, "/") {
		switch seg {
		case "", ".":
		case "..":
			if len(kept) > 0 {
				kept = kept[:len(kept)-1]
			}
		default:
			kept = append(kept, seg)
		}
	}
	return kept, "/" + strings.Join(kept, "/")
}
