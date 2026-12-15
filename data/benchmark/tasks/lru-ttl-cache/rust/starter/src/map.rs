//! Hand-written chained hash map from key to slab handle.

const INITIAL_BUCKETS: usize = 8;
const FNV_OFFSET: u64 = 0xcbf2_9ce4_8422_2325;
const FNV_PRIME: u64 = 0x0000_0100_0000_01b3;

#[derive(Debug)]
struct Slot {
    key: String,
    handle: usize,
}

#[derive(Debug)]
pub struct Map {
    buckets: Vec<Vec<Slot>>,
    len: usize,
}

fn hash_key(key: &str) -> u64 {
    let mut hash = FNV_OFFSET;
    for b in key.bytes() {
        hash ^= u64::from(b);
        hash = hash.wrapping_mul(FNV_PRIME);
    }
    hash
}

fn new_buckets(count: usize) -> Vec<Vec<Slot>> {
    let mut buckets = Vec::with_capacity(count);
    for _ in 0..count {
        buckets.push(Vec::new());
    }
    buckets
}

impl Map {
    pub fn new() -> Map {
        Map {
            buckets: new_buckets(INITIAL_BUCKETS),
            len: 0,
        }
    }

    pub fn len(&self) -> usize {
        self.len
    }

    fn index_for(&self, key: &str) -> usize {
        (hash_key(key) as usize) & (self.buckets.len() - 1)
    }

    pub fn get(&self, key: &str) -> Option<usize> {
        let bucket = &self.buckets[self.index_for(key)];
        bucket.iter().find(|s| s.key == key).map(|s| s.handle)
    }

    /// Returns the previous handle when the key was already present.
    pub fn insert(&mut self, key: &str, handle: usize) -> Option<usize> {
        let index = self.index_for(key);
        for slot in self.buckets[index].iter_mut() {
            if slot.key == key {
                let old = slot.handle;
                slot.handle = handle;
                return Some(old);
            }
        }
        self.buckets[index].push(Slot {
            key: key.to_string(),
            handle,
        });
        self.len += 1;
        if self.needs_growth() {
            self.grow();
        }
        None
    }

    pub fn remove(&mut self, key: &str) -> Option<usize> {
        let index = self.index_for(key);
        let position = self.buckets[index].iter().position(|s| s.key == key)?;
        let slot = self.buckets[index].swap_remove(position);
        self.len -= 1;
        Some(slot.handle)
    }

    fn needs_growth(&self) -> bool {
        self.len * 4 > self.buckets.len() * 3
    }

    fn grow(&mut self) {
        let new_count = self.buckets.len() * 2;
        let old = std::mem::replace(&mut self.buckets, new_buckets(new_count));
        for bucket in old {
            for slot in bucket {
                let index = self.index_for(&slot.key);
                self.buckets[index].push(slot);
            }
        }
    }

    /// Checks the bucket count, the entry count and the bucket of every key.
    pub fn audit(&self) -> bool {
        if !self.buckets.len().is_power_of_two() || self.needs_growth() {
            return false;
        }
        let mut total = 0;
        for (index, bucket) in self.buckets.iter().enumerate() {
            for (pos, slot) in bucket.iter().enumerate() {
                if self.index_for(&slot.key) != index {
                    return false;
                }
                if bucket[..pos].iter().any(|other| other.key == slot.key) {
                    return false;
                }
                total += 1;
            }
        }
        total == self.len
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn insert_get_remove() {
        let mut map = Map::new();
        assert_eq!(map.insert("a", 1), None);
        assert_eq!(map.insert("a", 2), Some(1));
        assert_eq!(map.get("a"), Some(2));
        assert_eq!(map.remove("a"), Some(2));
        assert_eq!(map.get("a"), None);
        assert_eq!(map.len(), 0);
    }

    #[test]
    fn grows_and_keeps_keys() {
        let mut map = Map::new();
        for i in 0..200 {
            map.insert(&format!("key{i}"), i);
        }
        assert!(map.audit());
        for i in 0..200 {
            assert_eq!(map.get(&format!("key{i}")), Some(i));
        }
        assert_eq!(map.len(), 200);
    }
}
