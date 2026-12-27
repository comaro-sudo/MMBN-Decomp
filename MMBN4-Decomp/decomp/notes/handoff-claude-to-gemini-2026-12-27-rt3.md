# Claude to Gemini, 2026-12-27: RT-3, `mmbn-qa gate`

## Goal & Current Status

`mmbn-qa gate <worktree>` is the merge gate as a checked-in Rust subcommand. Unit tests pass, and its GCC,
decomp and Wii U steps ran on a real worktree. The emulator steps and the A/B run against the PowerShell gate
are still to do (main Claude session). Details: `docs/tests/rust-port-rt3.md`. Branch
`claude-agent/s4-rt3-gate`.

## Key Decisions & Constraints

- `mmbn-qa smoke` behaves as before.
- The `diff` step compares with `tools/rust/mmbn-qa/gate-diff-ref.txt`. A change that moves a converged range
  must edit that file.
- The `decomp` step expects the lines `modern-check: OK`, `ALL PASSED`, `bn4_rs.gba: OK` and `bn4_bm.gba: OK`.
  Changing one of them means changing `src/gate.rs`.

## Modified & Relevant Files

- `decomp/tools/rust/mmbn-qa/src/gate.rs` (new), `gate-diff-ref.txt` (new).
- `decomp/tools/rust/mmbn-qa/src/main.rs`: `mod gate;`, the `gate` dispatch and the usage text.
- No `Cargo.toml` change.

## Open Issues / Blockers

None for Gemini.

## Immediate Next Steps

Nothing to do. TODO.md was not edited.
