package main

import "strings"

// lineReader walks over the raw input. Lines end at '\n'; one '\r' before it is dropped.
type lineReader struct {
	data []byte
	pos  int
}

func newLineReader(data []byte) *lineReader {
	return &lineReader{data: data}
}

func (r *lineReader) atEnd() bool {
	return r.pos >= len(r.data)
}

// nextLine returns the next line without its terminator.
func (r *lineReader) nextLine() (string, bool) {
	if r.atEnd() {
		return "", false
	}
	start := r.pos
	end := start
	for end < len(r.data) && r.data[end] != '\n' {
		end++
	}
	if end < len(r.data) {
		r.pos = end + 1
	} else {
		r.pos = end
	}
	line := r.data[start:end]
	if len(line) > 0 && line[len(line)-1] == '\r' {
		line = line[:len(line)-1]
	}
	return string(line), true
}

// skip drops n raw bytes, or everything that is left when fewer remain.
func (r *lineReader) skip(n int) {
	if n > len(r.data)-r.pos {
		n = len(r.data) - r.pos
	}
	r.pos += n
}

// request is one parsed block. When reason is not empty the block is rejected with a 400.
type request struct {
	method string
	path   string
	reason string
}

const maxContentLengthDigits = 9

func isUpperWord(s string) bool {
	if s == "" {
		return false
	}
	for i := 0; i < len(s); i++ {
		if s[i] < 'A' || s[i] > 'Z' {
			return false
		}
	}
	return true
}

func isHeaderName(s string) bool {
	if s == "" {
		return false
	}
	for i := 0; i < len(s); i++ {
		c := s[i]
		ok := c >= 'A' && c <= 'Z' || c >= 'a' && c <= 'z' || c >= '0' && c <= '9' || c == '-'
		if !ok {
			return false
		}
	}
	return true
}

// parseLength returns the value of a Content-Length header text, or false when it is invalid.
func parseLength(value string) (int, bool) {
	v := strings.Trim(value, " \t")
	if len(v) == 0 || len(v) > maxContentLengthDigits {
		return 0, false
	}
	n := 0
	for i := 0; i < len(v); i++ {
		if v[i] < '0' || v[i] > '9' {
			return 0, false
		}
		n = n*10 + int(v[i]-'0')
	}
	return n, true
}

// checkRequestLine validates the request line and fills method and path.
func checkRequestLine(line string, req *request) {
	parts := strings.Split(line, " ")
	if len(parts) != 3 || parts[0] == "" || parts[1] == "" || parts[2] == "" {
		req.reason = "bad request line"
		return
	}
	if !isUpperWord(parts[0]) {
		req.reason = "bad method"
		return
	}
	if parts[2] != "HTTP/1.1" {
		req.reason = "bad version"
		return
	}
	if parts[1][0] != '/' {
		req.reason = "bad target"
		return
	}
	req.method = parts[0]
	req.path = parts[1]
	if q := strings.IndexByte(req.path, '?'); q >= 0 {
		req.path = req.path[:q]
	}
}

// checkHeaders validates header lines and returns the body length to skip.
func checkHeaders(headers []string, req *request) int {
	bodyLen := 0
	seen := 0
	for _, h := range headers {
		colon := strings.IndexByte(h, ':')
		if colon < 0 || !isHeaderName(h[:colon]) {
			if req.reason == "" {
				req.reason = "bad header"
			}
			continue
		}
		if !strings.EqualFold(h[:colon], "content-length") {
			continue
		}
		n, ok := parseLength(h[colon+1:])
		if seen == 0 && ok {
			bodyLen = n
		}
		seen++
		if !ok && req.reason == "" {
			req.reason = "bad content-length"
		}
	}
	if seen > 1 && req.reason == "" {
		req.reason = "bad content-length"
	}
	return bodyLen
}

// nextRequest reads one block and its body. It returns false at end of input.
func (r *lineReader) nextRequest() (request, bool) {
	var block []string
	for {
		line, ok := r.nextLine()
		if !ok {
			break
		}
		if line == "" {
			if len(block) == 0 {
				continue
			}
			break
		}
		block = append(block, line)
	}
	if len(block) == 0 {
		return request{}, false
	}
	var req request
	headerReq := request{}
	bodyLen := checkHeaders(block[1:], &headerReq)
	checkRequestLine(block[0], &req)
	if req.reason == "" {
		req.reason = headerReq.reason
	}
	r.skip(bodyLen)
	return req, true
}
