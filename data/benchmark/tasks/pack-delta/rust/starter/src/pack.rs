use crate::bytes::{Reader, Res, Status};
use crate::delta_format::delta_read_header;

pub const MAX_ID_LEN: usize = 32;
pub const MAX_OBJECTS: usize = 1024;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum ObjKind {
    Raw,
    Delta,
}

pub struct PackObject {
    pub id: String,
    pub kind: ObjKind,
    /// Index of the base object, None for raw objects.
    pub base: Option<usize>,
    /// Raw bytes, or the delta for delta objects.
    pub payload: Vec<u8>,
    /// Size of the resolved content.
    pub size: u32,
}

#[derive(Default)]
pub struct Pack {
    pub objs: Vec<PackObject>,
}

pub fn pack_valid_id(id: &str) -> bool {
    if id.is_empty() || id.len() > MAX_ID_LEN {
        return false;
    }
    id.bytes()
        .all(|c| c.is_ascii_alphanumeric() || c == b'_' || c == b'-')
}

impl Pack {
    pub fn new() -> Self {
        Pack::default()
    }

    /// Returns the object index for id.
    pub fn find(&self, id: &str) -> Option<usize> {
        self.objs.iter().position(|o| o.id == id)
    }

    fn check_slot(&self, id: &str) -> Res<()> {
        if !pack_valid_id(id) {
            return Err(Status::BadName);
        }
        if self.find(id).is_some() {
            return Err(Status::DupId);
        }
        if self.objs.len() >= MAX_OBJECTS {
            return Err(Status::TooLarge);
        }
        Ok(())
    }

    pub fn add_raw(&mut self, id: &str, data: &[u8]) -> Res<()> {
        self.check_slot(id)?;
        self.objs.push(PackObject {
            id: id.to_string(),
            kind: ObjKind::Raw,
            base: None,
            payload: data.to_vec(),
            size: data.len() as u32,
        });
        Ok(())
    }

    /// The base must exist and its size must match the delta header. The delta is not applied.
    pub fn add_delta(&mut self, id: &str, base_id: &str, delta: &[u8]) -> Res<()> {
        let base = self.find(base_id).ok_or(Status::UnknownBase)?;
        let mut r = Reader::new(delta);
        let hdr = delta_read_header(&mut r)?;
        if hdr.src_size != self.objs[base].size {
            return Err(Status::BaseSize);
        }
        self.check_slot(id)?;
        self.objs.push(PackObject {
            id: id.to_string(),
            kind: ObjKind::Delta,
            base: Some(base),
            payload: delta.to_vec(),
            size: hdr.dst_size,
        });
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn ids() {
        assert!(pack_valid_id("a_b-1"));
        assert!(!pack_valid_id(""));
        assert!(!pack_valid_id("a b"));
        assert!(!pack_valid_id(&"x".repeat(33)));
    }

    #[test]
    fn add_and_find() {
        let mut p = Pack::new();
        p.add_raw("one", b"abc").unwrap();
        assert_eq!(p.add_raw("one", b"x"), Err(Status::DupId));
        assert_eq!(
            p.add_delta("two", "none", &[0, 0]),
            Err(Status::UnknownBase)
        );
        assert_eq!(p.add_delta("two", "one", &[1, 0]), Err(Status::BaseSize));
        assert_eq!(p.find("one"), Some(0));
    }
}
