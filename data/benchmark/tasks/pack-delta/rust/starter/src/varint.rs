use crate::bytes::{Reader, Res, Status};

pub const VARINT_MAX_BYTES: usize = 5;

/// LEB128: seven bits per byte, least significant group first, 0x80 continues.
pub fn varint_encode(out: &mut Vec<u8>, mut value: u32) {
    while value >= 0x80 {
        out.push(((value & 0x7f) | 0x80) as u8);
        value >>= 7;
    }
    out.push(value as u8);
}

pub fn varint_decode(r: &mut Reader) -> Res<u32> {
    let mut result: u32 = 0;
    for i in 0..VARINT_MAX_BYTES {
        let b = r.u8().map_err(|_| Status::TruncVarint)?;
        let group = u32::from(b & 0x7f);
        if i == VARINT_MAX_BYTES - 1 && group > 0x0f {
            return Err(Status::VarintOverflow);
        }
        result |= group << (7 * i);
        if b & 0x80 == 0 {
            return Ok(result);
        }
    }
    Err(Status::VarintOverflow)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn known_values() {
        let mut out = Vec::new();
        varint_encode(&mut out, 300);
        assert_eq!(out, vec![0xac, 0x02]);
        let mut r = Reader::new(&out);
        assert_eq!(varint_decode(&mut r), Ok(300));
    }

    #[test]
    fn limits() {
        let mut r = Reader::new(&[0xff, 0xff, 0xff, 0xff, 0x0f]);
        assert_eq!(varint_decode(&mut r), Ok(u32::MAX));
        let mut r = Reader::new(&[0xff, 0xff, 0xff, 0xff, 0x1f]);
        assert_eq!(varint_decode(&mut r), Err(Status::VarintOverflow));
        let mut r = Reader::new(&[0x80]);
        assert_eq!(varint_decode(&mut r), Err(Status::TruncVarint));
    }
}
