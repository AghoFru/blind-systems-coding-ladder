/// Walks over the raw input. Lines end at `\n`, and one `\r` before it is dropped.
pub struct LineReader {
    data: Vec<u8>,
    pos: usize,
}

/// One parsed block. A non-empty `reason` means the block is rejected with a 400.
#[derive(Debug, Default)]
pub struct Request {
    pub method: Vec<u8>,
    pub path: Vec<u8>,
    pub reason: &'static str,
}

const MAX_CONTENT_LENGTH_DIGITS: usize = 9;

impl LineReader {
    pub fn new(data: Vec<u8>) -> Self {
        LineReader { data, pos: 0 }
    }

    pub fn next_line(&mut self) -> Option<Vec<u8>> {
        if self.pos >= self.data.len() {
            return None;
        }
        let start = self.pos;
        let mut end = start;
        while end < self.data.len() && self.data[end] != b'\n' {
            end += 1;
        }
        self.pos = if end < self.data.len() { end + 1 } else { end };
        let mut line = &self.data[start..end];
        if let Some((&b'\r', rest)) = line.split_last() {
            line = rest;
        }
        Some(line.to_vec())
    }

    /// Drops `n` raw bytes, or everything that is left when fewer remain.
    fn skip(&mut self, n: usize) {
        self.pos = self.pos.saturating_add(n).min(self.data.len());
    }

    /// Reads one block and skips its body. Returns `None` at the end of the input.
    pub fn next_request(&mut self) -> Option<Request> {
        let mut block: Vec<Vec<u8>> = Vec::new();
        while let Some(line) = self.next_line() {
            if line.is_empty() {
                if block.is_empty() {
                    continue;
                }
                break;
            }
            block.push(line);
        }
        if block.is_empty() {
            return None;
        }
        let mut req = Request::default();
        check_request_line(&block[0], &mut req);
        let (header_reason, body_len) = check_headers(&block[1..]);
        if req.reason.is_empty() {
            req.reason = header_reason;
        }
        self.skip(body_len);
        Some(req)
    }
}

fn is_upper_word(s: &[u8]) -> bool {
    !s.is_empty() && s.iter().all(|c| c.is_ascii_uppercase())
}

fn is_header_name(s: &[u8]) -> bool {
    !s.is_empty() && s.iter().all(|&c| c.is_ascii_alphanumeric() || c == b'-')
}

fn parse_length(value: &[u8]) -> Option<usize> {
    let is_pad = |c: &u8| *c == b' ' || *c == b'\t';
    let start = value.iter().position(|c| !is_pad(c))?;
    let end = value.iter().rposition(|c| !is_pad(c))? + 1;
    let digits = &value[start..end];
    if digits.len() > MAX_CONTENT_LENGTH_DIGITS || !digits.iter().all(|c| c.is_ascii_digit()) {
        return None;
    }
    Some(
        digits
            .iter()
            .fold(0usize, |n, &c| n * 10 + usize::from(c - b'0')),
    )
}

fn check_request_line(line: &[u8], req: &mut Request) {
    let parts: Vec<&[u8]> = line.split(|&c| c == b' ').collect();
    if parts.len() != 3 || parts.iter().any(|p| p.is_empty()) {
        req.reason = "bad request line";
    } else if !is_upper_word(parts[0]) {
        req.reason = "bad method";
    } else if parts[2] != b"HTTP/1.1" {
        req.reason = "bad version";
    } else if parts[1][0] != b'/' {
        req.reason = "bad target";
    } else {
        req.method = parts[0].to_vec();
        let target = parts[1];
        let end = target
            .iter()
            .position(|&c| c == b'?')
            .unwrap_or(target.len());
        req.path = target[..end].to_vec();
    }
}

/// Returns the first header failure (or "") and the body length to skip.
fn check_headers(headers: &[Vec<u8>]) -> (&'static str, usize) {
    let mut reason = "";
    let mut body_len = 0;
    let mut seen = 0;
    for h in headers {
        let colon = h.iter().position(|&c| c == b':');
        let name_ok = colon.is_some_and(|i| is_header_name(&h[..i]));
        if !name_ok {
            if reason.is_empty() {
                reason = "bad header";
            }
            continue;
        }
        let colon = colon.unwrap_or(0);
        if !h[..colon].eq_ignore_ascii_case(b"content-length") {
            continue;
        }
        let parsed = parse_length(&h[colon + 1..]);
        if seen == 0 {
            body_len = parsed.unwrap_or(0);
        }
        seen += 1;
        if parsed.is_none() && reason.is_empty() {
            reason = "bad content-length";
        }
    }
    if seen > 1 && reason.is_empty() {
        reason = "bad content-length";
    }
    (reason, body_len)
}
