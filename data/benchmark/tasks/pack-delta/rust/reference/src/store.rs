use crate::bytes::{Res, Status, MAX_BUFFER_BYTES};

pub const MAX_NAMES: usize = 64;
pub const MAX_NAME_LEN: usize = 32;

#[derive(Default)]
pub struct Store {
    slots: Vec<(String, Vec<u8>)>,
}

fn name_ok(name: &str) -> bool {
    if name.is_empty() || name.len() > MAX_NAME_LEN {
        return false;
    }
    name.bytes()
        .all(|c| c.is_ascii_alphanumeric() || c == b'_' || c == b'-')
}

impl Store {
    pub fn new() -> Self {
        Store::default()
    }

    /// Returns the buffer for name.
    pub fn get(&self, name: &str) -> Option<&Vec<u8>> {
        self.slots.iter().find(|s| s.0 == name).map(|s| &s.1)
    }

    /// Creates or replaces the buffer for name.
    pub fn put(&mut self, name: &str, data: &[u8]) -> Res<()> {
        if !name_ok(name) {
            return Err(Status::BadName);
        }
        if data.len() > MAX_BUFFER_BYTES {
            return Err(Status::TooLarge);
        }
        if let Some(slot) = self.slots.iter_mut().find(|s| s.0 == name) {
            slot.1 = data.to_vec();
            return Ok(());
        }
        if self.slots.len() >= MAX_NAMES {
            return Err(Status::TooLarge);
        }
        self.slots.push((name.to_string(), data.to_vec()));
        Ok(())
    }

    /// Fills len bytes from xorshift32 seeded with seed (0 is treated as 1). Each step is
    /// x ^= x << 13; x ^= x >> 17; x ^= x << 5 and the byte is (x >> 8) & 0xff.
    pub fn gen(&mut self, name: &str, len: u32, seed: u32) -> Res<()> {
        if len as usize > MAX_BUFFER_BYTES {
            return Err(Status::TooLarge);
        }
        let mut x = if seed != 0 { seed } else { 1 };
        let mut data = Vec::with_capacity(len as usize);
        for _ in 0..len {
            x ^= x << 13;
            x ^= x >> 17;
            x ^= x << 5;
            data.push(((x >> 8) & 0xff) as u8);
        }
        self.put(name, &data)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn put_get() {
        let mut s = Store::new();
        s.put("a", b"xy").unwrap();
        assert_eq!(s.get("a").map(|v| v.len()), Some(2));
        assert_eq!(s.put("bad name", b""), Err(Status::BadName));
        assert!(s.get("b").is_none());
    }

    #[test]
    fn gen_is_deterministic() {
        let mut s = Store::new();
        s.gen("a", 8, 5).unwrap();
        let first = s.get("a").unwrap().clone();
        s.gen("a", 8, 5).unwrap();
        assert_eq!(&first, s.get("a").unwrap());
        assert_eq!(s.gen("a", 5_000_000, 1), Err(Status::TooLarge));
    }
}
