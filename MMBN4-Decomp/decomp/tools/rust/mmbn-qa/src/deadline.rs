//! Smoke run timeouts that survive the machine sleeping; the twin of `Deadline` in `patch/test/smoke/smoke.py`.
//!
//! `Instant` counts through sleep on Windows, so a plain timeout has expired as soon as the machine wakes.

use std::time::Duration;

/// A pause longer than this between two checks means the machine slept.
const SLEEP_JUMP: Duration = Duration::from_secs(60);

/// A timeout that restarts after the machine slept. The caller passes both clocks, each from any fixed origin.
pub struct Deadline {
    timeout: Duration,
    start: Duration,
    last_mono: Duration,
    last_wall: Duration,
}

impl Deadline {
    pub fn new(timeout: Duration, mono: Duration, wall: Duration) -> Self {
        Deadline { timeout, start: mono, last_mono: mono, last_wall: wall }
    }

    /// Call often (much more often than `SLEEP_JUMP`).
    pub fn expired(&mut self, mono: Duration, wall: Duration) -> bool {
        // saturating: the wall clock can be set back
        if mono.saturating_sub(self.last_mono) > SLEEP_JUMP || wall.saturating_sub(self.last_wall) > SLEEP_JUMP {
            self.start = mono;
        }
        (self.last_mono, self.last_wall) = (mono, wall);
        mono.saturating_sub(self.start) > self.timeout
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn s(n: u64) -> Duration {
        Duration::from_secs(n)
    }

    /// Feeds (mono, wall) seconds to a 900 s deadline made at (0, 0); returns expired() of each.
    /// Same cases as patch/test/smoke/test_deadline.py.
    fn feed(ticks: &[(u64, u64)]) -> Vec<bool> {
        let mut d = Deadline::new(s(900), s(0), s(1_000_000));
        ticks.iter().map(|&(m, w)| d.expired(s(m), s(1_000_000 + w))).collect()
    }

    fn every_30(from: u64, to: u64) -> Vec<(u64, u64)> {
        (from..=to).step_by(30).map(|t| (t, t)).collect()
    }

    #[test]
    fn expires_after_the_timeout() {
        let r = feed(&every_30(30, 930));
        assert!(!r[r.len() - 2] && r[r.len() - 1]); // 900 s: not yet; 930 s: expired
    }

    #[test]
    fn sleep_restarts_the_timeout() {
        // 6 h asleep after 30 s, both clocks moved (Windows)
        let mut t = vec![(30, 30), (21630, 21630)];
        t.extend((1..=31).map(|i| (21630 + 30 * i, 21630 + 30 * i)));
        let r = feed(&t);
        assert!(r[..r.len() - 1].iter().all(|&x| !x) && r[r.len() - 1]);
    }

    #[test]
    fn sleep_seen_on_the_wall_clock_only() {
        // a monotonic clock that stops in sleep
        assert_eq!(feed(&[(30, 30), (31, 21631)]), [false, false]);
        let mut d = Deadline::new(s(900), s(0), s(0));
        for i in 1..=29 {
            assert!(!d.expired(s(30 * i), s(30 * i)));
        }
        assert!(!d.expired(s(871), s(30000))); // restarts at 871
        assert!(!d.expired(s(901), s(30030)));
    }

    #[test]
    fn wall_clock_set_back() {
        let mut d = Deadline::new(s(50), s(0), s(5000));
        assert!(!d.expired(s(30), s(10)));
        assert!(d.expired(s(60), s(40)));
    }
}
