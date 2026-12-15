use crate::record::{decode_record, encode_del, encode_marker, encode_put, RecType, Record};
use crate::store::Store;

#[derive(Default)]
pub struct Wal {
    bytes: Vec<u8>,
}

/// Applies one valid record. Returns false if it does not fit the transaction state.
fn apply(store: &mut Store, r: &Record) -> bool {
    match r.rtype {
        RecType::Put => store.put(&r.key, &r.value),
        RecType::Del => store.del(&r.key),
        RecType::Begin => {
            if store.in_txn() {
                return false;
            }
            store.begin();
        }
        RecType::Commit => {
            if !store.in_txn() {
                return false;
            }
            store.commit();
        }
        RecType::Abort => {
            if !store.in_txn() {
                return false;
            }
            store.abort();
        }
    }
    true
}

impl Wal {
    pub fn size(&self) -> usize {
        self.bytes.len()
    }

    pub fn log_put(&mut self, key: &[u8], value: &[u8]) {
        self.bytes.extend(encode_put(key, value));
    }

    pub fn log_del(&mut self, key: &[u8]) {
        self.bytes.extend(encode_del(key));
    }

    pub fn log_marker(&mut self, t: RecType) {
        self.bytes.extend(encode_marker(t));
    }

    pub fn truncate(&mut self, n: usize) {
        self.bytes.truncate(n);
    }

    /// Complements the byte at `off`. Returns false if `off` is out of range.
    pub fn flip(&mut self, off: usize) -> bool {
        match self.bytes.get_mut(off) {
            Some(b) => {
                *b = !*b;
                true
            }
            None => false,
        }
    }

    /// Replaces the log with a compact log of the committed map.
    pub fn checkpoint(&mut self, store: &Store) {
        self.bytes.clear();
        if store.committed().is_empty() {
            return;
        }
        self.log_marker(RecType::Begin);
        for (k, v) in store.committed() {
            self.bytes.extend(encode_put(k, v));
        }
        self.log_marker(RecType::Commit);
    }

    /// Replays the log into an empty store and truncates the log to the last closed boundary.
    pub fn recover(&mut self, store: &mut Store) {
        store.clear();
        let mut off = 0;
        let mut good = 0;
        while let Some(r) = decode_record(&self.bytes, off) {
            if !apply(store, &r) {
                break;
            }
            off += r.size;
            if !store.in_txn() {
                good = off;
            }
        }
        store.abort();
        self.bytes.truncate(good);
    }
}
