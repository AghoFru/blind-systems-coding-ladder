use crate::crc32::crc32;

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum RecType {
    Put = 1,
    Del = 2,
    Begin = 3,
    Commit = 4,
    Abort = 5,
}

pub struct Record {
    pub rtype: RecType,
    pub size: usize,
    pub key: Vec<u8>,
    pub value: Vec<u8>,
}

fn seal(mut body: Vec<u8>) -> Vec<u8> {
    let c = crc32(&body);
    body.extend_from_slice(&c.to_le_bytes());
    body
}

pub fn encode_put(key: &[u8], value: &[u8]) -> Vec<u8> {
    let mut b = vec![RecType::Put as u8];
    b.extend_from_slice(&(key.len() as u32).to_le_bytes());
    b.extend_from_slice(&(value.len() as u32).to_le_bytes());
    b.extend_from_slice(key);
    b.extend_from_slice(value);
    seal(b)
}

pub fn encode_del(key: &[u8]) -> Vec<u8> {
    let mut b = vec![RecType::Del as u8];
    b.extend_from_slice(&(key.len() as u32).to_le_bytes());
    b.extend_from_slice(key);
    seal(b)
}

pub fn encode_marker(t: RecType) -> Vec<u8> {
    seal(vec![t as u8])
}

fn read_u32(s: &[u8], at: usize) -> u32 {
    u32::from_le_bytes([s[at], s[at + 1], s[at + 2], s[at + 3]])
}

/// Decodes the record at `off`. Returns None if it is torn, has an unknown type or a bad crc.
pub fn decode_record(log: &[u8], off: usize) -> Option<Record> {
    if off >= log.len() {
        return None;
    }
    let rest = log.len() - off;
    let (rtype, size, klen, vlen) = match log[off] {
        1 => {
            if rest < 9 {
                return None;
            }
            let k = read_u32(log, off + 1) as usize;
            let v = read_u32(log, off + 5) as usize;
            (RecType::Put, 13 + k + v, k, v)
        }
        2 => {
            if rest < 5 {
                return None;
            }
            let k = read_u32(log, off + 1) as usize;
            (RecType::Del, 9 + k, k, 0)
        }
        3 => (RecType::Begin, 5, 0, 0),
        4 => (RecType::Commit, 5, 0, 0),
        5 => (RecType::Abort, 5, 0, 0),
        _ => return None,
    };
    if size > rest {
        return None;
    }
    if crc32(&log[off..off + size - 4]) != read_u32(log, off + size - 4) {
        return None;
    }
    let (key, value) = match rtype {
        RecType::Put => (
            log[off + 9..off + 9 + klen].to_vec(),
            log[off + 9 + klen..off + 9 + klen + vlen].to_vec(),
        ),
        RecType::Del => (log[off + 5..off + 5 + klen].to_vec(), Vec::new()),
        _ => (Vec::new(), Vec::new()),
    };
    Some(Record { rtype, size, key, value })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn put_size_and_roundtrip() {
        let enc = encode_put(b"a", b"1");
        assert_eq!(enc.len(), 15);
        let r = decode_record(&enc, 0).expect("valid");
        assert_eq!((r.rtype, r.size), (RecType::Put, 15));
        assert_eq!((r.key.as_slice(), r.value.as_slice()), (&b"a"[..], &b"1"[..]));
    }

    #[test]
    fn torn_and_corrupt_are_rejected() {
        let enc = encode_del(b"key");
        assert_eq!(enc.len(), 12);
        assert!(decode_record(&enc[..11], 0).is_none());
        let mut bad = enc.clone();
        bad[6] ^= 0xFF;
        assert!(decode_record(&bad, 0).is_none());
    }

    #[test]
    fn markers_are_five_bytes() {
        for t in [RecType::Begin, RecType::Commit, RecType::Abort] {
            let enc = encode_marker(t);
            assert_eq!(enc.len(), 5);
            assert_eq!(decode_record(&enc, 0).map(|r| r.rtype), Some(t));
        }
    }
}
