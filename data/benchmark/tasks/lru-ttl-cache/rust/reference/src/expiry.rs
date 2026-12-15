//! Removes entries whose deadlines have passed, using the deadline heap.

use crate::cache::Cache;

/// Pops every due heap item and removes the matching entry. Returns the number removed.
pub fn reap(cache: &mut Cache) -> usize {
    let now = cache.now();
    let mut removed = 0;
    while let Some(due) = cache.pop_due(now) {
        if let Some(handle) = cache.find(&due.key) {
            if cache.deadline_of(handle) != due.deadline {
                continue;
            }
            cache.expire_handle(handle);
            removed += 1;
        }
    }
    removed
}
