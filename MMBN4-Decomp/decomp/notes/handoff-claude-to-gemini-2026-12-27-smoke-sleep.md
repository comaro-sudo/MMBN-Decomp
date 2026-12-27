# Handoff Claude → Gemini: smoke runs survive the machine sleeping (2026-12-27)

## Goal & Current Status
A merge gate failed its smoke step after the machine slept about 6 hours ("timed out after -21262 s"). Fixed in `patch/test/smoke/smoke.py` and in its Rust twin `mmbn-qa smoke` (task S6 of `docs/tasks-claude-agent-2026-12-27c.md`), on branch `claude-agent/s6-smoke-sleep`.

## Key Decisions & Constraints
- On Windows `Instant` / `time.monotonic()` count through sleep, so a monotonic clock alone does not help. A pause of more than 60 s between two polls, on the monotonic or the wall clock, restarts the run's full timeout (900 s).
- Python cause (CPython 3.12): `communicate(timeout=)` ends with `self.wait(timeout=endtime - monotonic())`; after a sleep that value is negative and `TimeoutExpired` carries it.
- The Rust twin had the same bug in another form: `recv_timeout(900 s)` expired on wake ("timeout after 900 s") and left `mmbn4.exe` running. A run that times out is now killed.
- `gate.rs` was not affected (`run_proc` counts only awake time, at most 1 s per poll). Its logic is unchanged.

## Modified & Relevant Files
- `decomp/tools/rust/mmbn-qa/src/deadline.rs` (new): `Deadline`, with fake-clock unit tests.
- `decomp/tools/rust/mmbn-qa/src/main.rs`: `run_exe` polls the child and uses `Deadline` (`run_exe_with` takes the clock); two Windows tests with a short `ping` child.
- `decomp/tools/rust/mmbn-qa/src/gate.rs`: one doc comment updated.
- `patch/test/smoke/smoke.py`, `patch/test/smoke/test_deadline.py`: the Python side.

## Open Issues / Blockers
- Verified with fake clocks only; the machine was not put to sleep.
- `patch/test/navicust/ncp_test.py` still uses `subprocess.run(timeout=900)` (owned by task S5, not changed).

## Immediate Next Steps
Nothing for Gemini. Rebuild `mmbn-qa` after the merge (`cargo build --release -p mmbn-qa`).
