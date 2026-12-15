//! Text rendering for the `dump` command.

use crate::cache::{Cache, Entry};

pub const EMPTY_LINE: &str = "(empty)";

fn ttl_text(cache: &Cache, entry: &Entry) -> String {
    match cache.remaining(entry.deadline) {
        Some(left) => left.to_string(),
        None => "-".to_string(),
    }
}

pub fn render(cache: &Cache) -> Vec<String> {
    let entries = cache.entries_mru();
    if entries.is_empty() {
        return vec![EMPTY_LINE.to_string()];
    }
    entries
        .iter()
        .map(|entry| {
            format!(
                "{}={} ttl={}",
                entry.key,
                entry.value,
                ttl_text(cache, entry)
            )
        })
        .collect()
}

pub fn stats_line(cache: &Cache) -> String {
    cache.stats().format_line(cache.len(), cache.used_bytes())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn empty_and_filled() {
        let mut cache = Cache::new();
        assert_eq!(render(&cache), vec!["(empty)"]);
        cache.set("a", "1", 0);
        cache.set("b", "2", 9);
        assert_eq!(render(&cache), vec!["b=2 ttl=9", "a=1 ttl=-"]);
        assert!(stats_line(&cache).ends_with("entries=2 bytes=4"));
    }
}
