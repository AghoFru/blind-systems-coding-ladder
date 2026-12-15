//! Counters reported by the `stats` command.

#[derive(Debug, Default, Clone, Copy)]
pub struct Stats {
    hits: u64,
    misses: u64,
    evictions: u64,
    expirations: u64,
}

impl Stats {
    pub fn new() -> Stats {
        Stats::default()
    }

    pub fn record_hit(&mut self) {
        self.hits += 1;
    }

    pub fn record_miss(&mut self) {
        self.misses += 1;
    }

    pub fn record_eviction(&mut self) {
        self.evictions += 1;
    }

    pub fn record_expiration(&mut self) {
        self.expirations += 1;
    }

    pub fn format_line(&self, entries: usize, bytes: usize) -> String {
        format!(
            "hits={} misses={} evictions={} expirations={} entries={} bytes={}",
            self.hits, self.misses, self.evictions, self.expirations, entries, bytes
        )
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn formats_counters() {
        let mut stats = Stats::new();
        stats.record_hit();
        stats.record_miss();
        stats.record_miss();
        stats.record_eviction();
        stats.record_expiration();
        assert_eq!(
            stats.format_line(3, 12),
            "hits=1 misses=2 evictions=1 expirations=1 entries=3 bytes=12"
        );
    }
}
