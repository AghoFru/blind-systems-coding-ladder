//! Cache core: entries, capacity limits, eviction and lazy expiry.

use crate::clock::Clock;
use crate::expiry;
use crate::heap::{Heap, HeapItem};
use crate::list::{Link, Linked, List, Slab};
use crate::map::Map;
use crate::stats::Stats;

pub const DEFAULT_CAP_ENTRIES: usize = 8;
pub const DEFAULT_CAP_BYTES: usize = 256;

#[derive(Debug)]
pub struct Entry {
    pub key: String,
    pub value: String,
    pub deadline: i64,
    link: Link,
}

impl Entry {
    pub fn size(&self) -> usize {
        self.key.len() + self.value.len()
    }
}

impl Linked for Entry {
    fn link(&self) -> &Link {
        &self.link
    }

    fn link_mut(&mut self) -> &mut Link {
        &mut self.link
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum SetOutcome {
    Stored,
    TooLarge,
}

#[derive(Debug)]
pub struct Cache {
    slab: Slab<Entry>,
    list: List,
    map: Map,
    heap: Heap,
    clock: Clock,
    stats: Stats,
    cap_entries: usize,
    cap_bytes: usize,
    used_bytes: usize,
}

impl Cache {
    pub fn new() -> Cache {
        Cache {
            slab: Slab::new(),
            list: List::new(),
            map: Map::new(),
            heap: Heap::new(),
            clock: Clock::new(),
            stats: Stats::new(),
            cap_entries: DEFAULT_CAP_ENTRIES,
            cap_bytes: DEFAULT_CAP_BYTES,
            used_bytes: 0,
        }
    }

    pub fn now(&self) -> i64 {
        self.clock.now()
    }

    pub fn advance(&mut self, delta: i64) {
        self.clock.advance(delta);
    }

    pub fn len(&self) -> usize {
        self.list.len()
    }

    pub fn used_bytes(&self) -> usize {
        self.used_bytes
    }

    pub fn stats(&self) -> &Stats {
        &self.stats
    }

    pub fn remaining(&self, deadline: i64) -> Option<i64> {
        self.clock.remaining(deadline)
    }

    /// Entries from most to least recently used.
    pub fn entries_mru(&self) -> Vec<&Entry> {
        self.list
            .handles(&self.slab)
            .into_iter()
            .filter_map(|h| self.slab.get(h))
            .collect()
    }

    pub fn find(&self, key: &str) -> Option<usize> {
        self.map.get(key)
    }

    pub fn deadline_of(&self, handle: usize) -> i64 {
        match self.slab.get(handle) {
            Some(entry) => entry.deadline,
            None => 0,
        }
    }

    pub fn pop_due(&mut self, now: i64) -> Option<HeapItem> {
        match self.heap.peek_deadline() {
            Some(deadline) if deadline <= now => self.heap.pop(),
            _ => None,
        }
    }

    pub fn expire_handle(&mut self, handle: usize) {
        self.detach(handle);
        self.stats.record_expiration();
    }

    pub fn reap(&mut self) -> usize {
        expiry::reap(self)
    }

    fn detach(&mut self, handle: usize) -> Option<Entry> {
        self.list.unlink(&mut self.slab, handle);
        let entry = self.slab.remove(handle)?;
        self.map.remove(&entry.key);
        self.used_bytes -= entry.size();
        Some(entry)
    }

    /// Looks a key up and removes it first when its deadline has passed.
    fn live_handle(&mut self, key: &str) -> Option<usize> {
        let handle = self.map.get(key)?;
        if self.clock.is_expired(self.deadline_of(handle)) {
            self.expire_handle(handle);
            return None;
        }
        Some(handle)
    }

    fn evict_to_fit(&mut self) {
        while self.list.len() > self.cap_entries || self.used_bytes > self.cap_bytes {
            let victim = match self.list.tail() {
                Some(handle) => handle,
                None => break,
            };
            self.detach(victim);
            self.stats.record_eviction();
        }
    }

    pub fn set_capacity(&mut self, entries: usize, bytes: usize) {
        self.reap();
        self.cap_entries = entries;
        self.cap_bytes = bytes;
        self.evict_to_fit();
    }

    pub fn set(&mut self, key: &str, value: &str, ttl: i64) -> SetOutcome {
        if key.len() + value.len() > self.cap_bytes {
            return SetOutcome::TooLarge;
        }
        self.reap();
        if let Some(old) = self.map.get(key) {
            self.detach(old);
        }
        let deadline = self.clock.deadline_for(ttl);
        let entry = Entry {
            key: key.to_string(),
            value: value.to_string(),
            deadline,
            link: Link::default(),
        };
        self.used_bytes += entry.size();
        let handle = self.slab.insert(entry);
        self.map.insert(key, handle);
        self.list.push_front(&mut self.slab, handle);
        if deadline != 0 {
            self.heap.push(deadline, key);
        }
        self.evict_to_fit();
        SetOutcome::Stored
    }

    pub fn get(&mut self, key: &str) -> Option<String> {
        let handle = match self.live_handle(key) {
            Some(handle) => handle,
            None => {
                self.stats.record_miss();
                return None;
            }
        };
        self.list.move_to_front(&mut self.slab, handle);
        self.stats.record_hit();
        self.slab.get(handle).map(|entry| entry.value.clone())
    }

    pub fn touch(&mut self, key: &str, ttl: i64) -> bool {
        let handle = match self.live_handle(key) {
            Some(handle) => handle,
            None => return false,
        };
        let deadline = self.clock.deadline_for(ttl);
        if let Some(entry) = self.slab.get_mut(handle) {
            entry.deadline = deadline;
        }
        if deadline != 0 {
            self.heap.push(deadline, key);
        }
        self.list.move_to_front(&mut self.slab, handle);
        true
    }

    pub fn del(&mut self, key: &str) -> bool {
        match self.live_handle(key) {
            Some(handle) => {
                self.detach(handle);
                true
            }
            None => false,
        }
    }

    /// Checks every structural invariant. Returns the first one that fails.
    pub fn audit(&self) -> Result<(), &'static str> {
        if !self.list.audit(&self.slab) {
            return Err("list links disagree");
        }
        if self.list.len() != self.map.len() || self.list.len() != self.slab.live() {
            return Err("list, map and slab sizes differ");
        }
        if !self.map.audit() {
            return Err("map layout is invalid");
        }
        if !self.heap.audit() {
            return Err("heap order is invalid");
        }
        let entries = self.entries_mru();
        let sum: usize = entries.iter().map(|e| e.size()).sum();
        if sum != self.used_bytes {
            return Err("byte count is wrong");
        }
        let timed = entries.iter().filter(|e| e.deadline != 0).count();
        if timed > self.heap.len() {
            return Err("timed entry without heap item");
        }
        for entry in entries {
            match self.map.get(&entry.key) {
                Some(handle) if self.slab.get(handle).map(|e| &e.key) == Some(&entry.key) => {}
                _ => return Err("map does not find entry"),
            }
        }
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn evicts_least_recently_used() {
        let mut cache = Cache::new();
        cache.set_capacity(2, 100);
        cache.set("a", "1", 0);
        cache.set("b", "2", 0);
        assert_eq!(cache.get("a"), Some("1".to_string()));
        cache.set("c", "3", 0);
        assert_eq!(cache.get("b"), None);
        assert_eq!(cache.len(), 2);
        assert_eq!(cache.audit(), Ok(()));
    }

    #[test]
    fn rejects_oversized_entry() {
        let mut cache = Cache::new();
        cache.set_capacity(2, 4);
        assert_eq!(cache.set("abc", "def", 0), SetOutcome::TooLarge);
        assert_eq!(cache.len(), 0);
    }

    #[test]
    fn lazy_expiry_on_get() {
        let mut cache = Cache::new();
        cache.set("a", "1", 3);
        cache.advance(3);
        assert_eq!(cache.get("a"), None);
        assert_eq!(cache.used_bytes(), 0);
    }
}
