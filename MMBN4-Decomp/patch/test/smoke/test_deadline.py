#!/usr/bin/env python3
"""Unit tests of smoke.py's sleep-proof timeouts, with a fake clock and no real process.

  python patch/test/smoke/test_deadline.py

The Deadline cases are the same as in decomp/tools/rust/mmbn-qa/src/deadline.rs.
"""
import subprocess
import unittest

import smoke


class Clock:
    def __init__(self):
        self.mono_now, self.wall_now = 0.0, 1_000_000.0

    def mono(self):
        return self.mono_now

    def wall(self):
        return self.wall_now

    def tick(self, mono, wall=None):
        self.mono_now += mono
        self.wall_now += mono if wall is None else wall


class DeadlineTest(unittest.TestCase):
    def setUp(self):
        self.c = Clock()
        self.d = smoke.Deadline(900, self.c.mono, self.c.wall)

    def feed(self, mono, wall=None):
        self.c.tick(mono, wall)
        return self.d.expired()

    def test_expires_after_the_timeout(self):
        self.assertEqual([self.feed(30) for _ in range(31)], [False] * 30 + [True])

    def test_sleep_restarts_the_timeout(self):
        self.assertFalse(self.feed(30))
        self.assertFalse(self.feed(21600))  # 6 h asleep, both clocks moved (Windows)
        self.assertEqual([self.feed(30) for _ in range(31)], [False] * 30 + [True])

    def test_sleep_seen_on_the_wall_clock_only(self):
        for _ in range(29):
            self.assertFalse(self.feed(30))
        self.assertFalse(self.feed(1, 29000))  # a monotonic clock that stops in sleep
        self.assertFalse(self.feed(30))

    def test_wall_clock_set_back(self):
        d = smoke.Deadline(50, self.c.mono, self.c.wall)
        self.c.tick(30, -4990)
        self.assertFalse(d.expired())
        self.c.tick(30)
        self.assertTrue(d.expired())


class FakeProcess:
    """A Popen stand-in: each communicate() moves the clock by the next step and times out; the last one returns."""

    def __init__(self, clock, steps):
        self.clock, self.steps = clock, list(steps)
        self.returncode, self.killed = None, False

    def __call__(self, cmd, **kw):
        return self

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        return False

    def communicate(self, timeout=None):
        if not self.steps:
            self.returncode = 0
            return "out", "err"
        step = self.steps.pop(0)
        self.clock.tick(step)
        # what CPython raises when the machine slept inside communicate(): the time left, negative
        raise subprocess.TimeoutExpired("x", timeout - step)

    def kill(self):
        self.killed = True


class RunExeTest(unittest.TestCase):
    def run_fake(self, steps, timeout):
        c = Clock()
        p = FakeProcess(c, steps)
        return p, lambda: smoke.run_exe(["x"], timeout, popen=p, mono=c.mono, wall=c.wall)

    def test_run_survives_a_sleep(self):
        p, run = self.run_fake([1, 21262, 1], 900)
        r = run()
        self.assertEqual((r.returncode, r.stdout, r.stderr, p.killed), (0, "out", "err", False))

    def test_hung_run_is_killed(self):
        p, run = self.run_fake([30] * 10, 100)
        with self.assertRaisesRegex(RuntimeError, r"^timeout after 100 s$"):
            run()
        self.assertTrue(p.killed)
        self.assertEqual(len(p.steps), 6)  # 4 polls of 30 s


if __name__ == "__main__":
    unittest.main()
