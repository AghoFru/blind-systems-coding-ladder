use std::collections::BTreeMap;

pub type Map = BTreeMap<Vec<u8>, Vec<u8>>;

/// Committed state plus an optional transaction view. Vec<u8> orders as unsigned bytes.
#[derive(Default)]
pub struct Store {
    committed: Map,
    view: Option<Map>,
}

impl Store {
    pub fn in_txn(&self) -> bool {
        self.view.is_some()
    }

    pub fn begin(&mut self) {
        self.view = Some(self.committed.clone());
    }

    pub fn commit(&mut self) {
        if let Some(v) = self.view.take() {
            self.committed = v;
        }
    }

    pub fn abort(&mut self) {
        self.view = None;
    }

    fn writable(&mut self) -> &mut Map {
        match self.view.as_mut() {
            Some(v) => v,
            None => &mut self.committed,
        }
    }

    pub fn put(&mut self, key: &[u8], value: &[u8]) {
        self.writable().insert(key.to_vec(), value.to_vec());
    }

    pub fn del(&mut self, key: &[u8]) {
        self.writable().remove(key);
    }

    /// The map that reads see: the view inside a transaction, else the committed map.
    pub fn visible(&self) -> &Map {
        self.view.as_ref().unwrap_or(&self.committed)
    }

    pub fn committed(&self) -> &Map {
        &self.committed
    }

    pub fn get(&self, key: &[u8]) -> Option<&Vec<u8>> {
        self.visible().get(key)
    }

    pub fn clear(&mut self) {
        self.committed.clear();
        self.view = None;
    }
}

#[cfg(test)]
mod tests {
    use super::Store;

    #[test]
    fn abort_discards_view() {
        let mut s = Store::default();
        s.put(b"a", b"1");
        s.begin();
        s.put(b"a", b"2");
        assert_eq!(s.get(b"a").map(|v| v.as_slice()), Some(&b"2"[..]));
        s.abort();
        assert_eq!(s.get(b"a").map(|v| v.as_slice()), Some(&b"1"[..]));
    }

    #[test]
    fn commit_publishes_view() {
        let mut s = Store::default();
        s.begin();
        s.put(b"k", b"v");
        s.del(b"missing");
        s.commit();
        assert!(!s.in_txn());
        assert_eq!(s.committed().len(), 1);
    }
}
