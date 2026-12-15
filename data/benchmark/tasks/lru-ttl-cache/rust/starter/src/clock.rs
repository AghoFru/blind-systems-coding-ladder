//! Logical clock. Time only moves when a `tick` command is processed.

pub const NO_DEADLINE: i64 = 0;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Clock {
    now: i64,
}

impl Clock {
    pub fn new() -> Clock {
        Clock { now: 0 }
    }

    pub fn now(&self) -> i64 {
        self.now
    }

    pub fn advance(&mut self, delta: i64) {
        self.now += delta;
    }

    /// A ttl of zero means the entry never expires.
    pub fn deadline_for(&self, ttl: i64) -> i64 {
        if ttl == 0 {
            NO_DEADLINE
        } else {
            self.now + ttl
        }
    }

    pub fn is_expired(&self, deadline: i64) -> bool {
        deadline != NO_DEADLINE && deadline <= self.now
    }

    pub fn remaining(&self, deadline: i64) -> Option<i64> {
        if deadline == NO_DEADLINE {
            None
        } else {
            Some(deadline - self.now)
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn zero_ttl_never_expires() {
        let mut clock = Clock::new();
        let deadline = clock.deadline_for(0);
        clock.advance(1_000_000);
        assert!(!clock.is_expired(deadline));
        assert_eq!(clock.remaining(deadline), None);
    }

    #[test]
    fn deadline_expires_at_boundary() {
        let mut clock = Clock::new();
        let deadline = clock.deadline_for(5);
        clock.advance(4);
        assert!(!clock.is_expired(deadline));
        assert_eq!(clock.remaining(deadline), Some(1));
        clock.advance(1);
        assert!(clock.is_expired(deadline));
    }
}
