use std::fmt;

pub const MAX_BUFFER_BYTES: usize = 4 << 20;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Status {
    OddHex,
    BadHex,
    TruncVarint,
    VarintOverflow,
    Eof,
    SrcSize,
    DstSize,
    CopyRange,
    BadOpcode,
    OutOverflow,
    DupId,
    UnknownBase,
    UnknownId,
    TooDeep,
    BaseSize,
    TooLarge,
    BadArgs,
    UnknownCmd,
    UnknownBuf,
    BadName,
}

impl Status {
    pub fn as_str(self) -> &'static str {
        match self {
            Status::OddHex => "odd hex length",
            Status::BadHex => "invalid hex digit",
            Status::TruncVarint => "truncated varint",
            Status::VarintOverflow => "varint overflow",
            Status::Eof => "unexpected end of data",
            Status::SrcSize => "source size mismatch",
            Status::DstSize => "target size mismatch",
            Status::CopyRange => "copy out of range",
            Status::BadOpcode => "reserved opcode",
            Status::OutOverflow => "output exceeds target size",
            Status::DupId => "duplicate id",
            Status::UnknownBase => "unknown base",
            Status::UnknownId => "unknown id",
            Status::TooDeep => "chain too deep",
            Status::BaseSize => "base size mismatch",
            Status::TooLarge => "too large",
            Status::BadArgs => "bad arguments",
            Status::UnknownCmd => "unknown command",
            Status::UnknownBuf => "unknown buffer",
            Status::BadName => "bad name",
        }
    }
}

impl fmt::Display for Status {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str(self.as_str())
    }
}

pub type Res<T> = Result<T, Status>;

/// Sequential reader over a byte slice with bounds checks.
pub struct Reader<'a> {
    data: &'a [u8],
    pos: usize,
}

impl<'a> Reader<'a> {
    pub fn new(data: &'a [u8]) -> Self {
        Reader { data, pos: 0 }
    }

    pub fn remaining(&self) -> usize {
        self.data.len() - self.pos
    }

    pub fn position(&self) -> usize {
        self.pos
    }

    pub fn u8(&mut self) -> Res<u8> {
        match self.data.get(self.pos) {
            Some(&b) => {
                self.pos += 1;
                Ok(b)
            }
            None => Err(Status::Eof),
        }
    }

    pub fn take(&mut self, n: usize) -> Res<&'a [u8]> {
        if n > self.remaining() {
            return Err(Status::Eof);
        }
        let slice = &self.data[self.pos..self.pos + n];
        self.pos += n;
        Ok(slice)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn reader_bounds() {
        let mut r = Reader::new(&[1, 2, 3]);
        assert_eq!(r.u8(), Ok(1));
        assert_eq!(r.take(2), Ok(&[2u8, 3][..]));
        assert_eq!(r.u8(), Err(Status::Eof));
        assert_eq!(r.take(1), Err(Status::Eof));
        assert_eq!(r.position(), 3);
    }

    #[test]
    fn status_text() {
        assert_eq!(Status::Eof.to_string(), "unexpected end of data");
    }
}
