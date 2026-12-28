# Plan: port the host tools to Rust, keep whichever is faster (owner request, 2026-12-13)

Goal: port the Python host tools to Rust, measure both, and make the faster one the main tool. The game code doesn't change: the C99 core, the matching `agbcc` C, the asm and ROM build, and the emulator layers stay as they are (see the reasons in Gemini's `decomp/notes/rust-tooling-plan.md`).

## Rules for every port

1. **Same output, byte for byte.** Run the Python tool and the Rust tool on the same input, each writing to its own temporary directory. Then `diff -r` the two outputs: no difference allowed. For the decomp, both ROMs must still compare OK (`make -B compare` for RS and BM).
2. **Measure fairly.** Do at least 3 warm runs of each on the same machine, at the same time, and record the median wall time. If `hyperfine` is installed, use it; if not, a small timing loop is enough. Note the machine load, because other WSL builds skew the numbers.
3. **The winner becomes the main tool.** The pipeline (`regen.sh`, `patch/build.py`, the QA scripts) calls the Rust binary when it is faster *and* identical. The Python tool stays in the repo as the reference and fallback (a `--python` switch or an env var such as `MMBN_PY_TOOLS=1`). If the Rust one isn't faster, Python stays main and the Rust port is kept only if it adds something.
4. **Workspace:** new code goes in `decomp/tools/rust/` (the existing 12-crate pure-`std` workspace). Add crates or binaries there; no new external dependencies unless the measured win needs them.
5. **Don't rewrite the committed tree** while measuring: write to temp dirs. ROM bytes are read from `roms/` at run time and never committed.

## Work packages

| ID | Python today | Rust target | How to check it's identical | Expected win |
|---|---|---|---|---|
| **R-1 regen core** | `decomp/tools/disasm.py` (fast and verified passes), `merge_bm.py` | `mmbn-regen` binary, built on `mmbn-disasm` | Generated `asm/*.s` identical to Python's for every segment, RS and BM | High: this is the slow part of `regen.sh` |
| **R-2 emitters and coverage** | `coverage.py` and the generic emitters `regen.sh` loops over (pointer and descriptor tables, cutscene, map and NPC scripts, `emit_script_gaps`) | `mmbn-emit` subcommands | Applied to the same input tree, output identical | Medium. The one-off `emit_b7_*` / `emit_b8_*` emitters stay Python |
| **R-3 patch build** | `patch/build.py` (`--check`), `patch/tools/release.py` | `mmbn-build` binary using `mmbn-patcher` (armips stays the assembler) | Same `.bps` bytes and SHA-1s, same `--check` verdicts, same zip contents | Low to medium: armips dominates |
| **R-4 QA** | `patch/test/smoke/smoke.py`, the save checks | `mmbn-qa` binary (uses `mmbn-save`, `mmbn-diff`) | Same pass/fail per check on the same builds | Low |
| **R-5 PC host extras** | none: save manager, launcher/settings UI, netplay relay | new crates | n/a | These are new features, not ports. They wait for the owner's go-ahead |

## Order and integration

1. R-1 to R-4 run in parallel, one agent each, each in its own worktree (`C:\proyectos\MMBN-wt\rust-N`).
2. Each package reports its equality proof and timing table in `docs/tests/rust-port-<id>.md`.
3. The main session merges a package only if its output is identical, then switches the pipeline to whichever tool is faster.
4. Finally, rerun a full `regen.sh`. It must reproduce the committed tree, and both ROMs must compare OK.

## Status

- 2026-12-13: plan written; R-1 to R-4 started in worktrees `C:\proyectos\MMBN-wt\rust-1`..`rust-4` (branches `claude-agent/rust-N`). Agent ids (for SendMessage): R-1 a9b1ad1caf90e08aa, R-2 af3cd36284d5510d0, R-3 ac47842f2a34ea5cc, R-4 a148a95ccb5a9ebe1. Worktree helper: create with junctions (`tools`, `ext`, `ref/*`) and ROM hardlinks; remove junctions with `cmd /c rmdir` before `git worktree remove`.
- **R-3 done (merged as `88bf3bc`):** the output is identical (`.bps`, SHA-1s, `--check`, release members), but it is **not faster**, because armips, TextPet, flips and the PIL scripts dominate the run time. Python stays the main tool, and `mmbn-build` is an optional drop-in (`docs/tests/rust-port-r3.md`). The worktree is removed.
- **R-4 done (merged as `1c6db7b`):** identical, and Rust is faster on the ROM-only checks (about 2.5×). `smoke.py` now hands off to `mmbn-qa` (`MMBN_PY_TOOLS=1` keeps Python). E-1, the save manager, is merged as `2d856a0`.
- **R-1 and R-2 were stopped by the usage limit** (resets 20:00 America/Mexico_City, 2026-12-13). Their work is saved, uncommitted, in the worktrees `C:\proyectos\MMBN-wt\rust-1` and `rust-2`. Resume them with SendMessage (ids above): "continue, then commit on your branch and report".
- **Full `regen.sh` result (2026-12-13, 20:00): NOT reproducible yet.**
  - The run reached 93.0%, not 93.4%. Both ROMs compare OK, but 9 asm files differ.
  - Three emitters failed their exact-text asserts:
    - `emit_hp_links.py:33` (`incrom 0x6E790, 0x1E8`)
    - `emit_roam_scripts.py:28` (`incrom 0xA3DCC, 0x190`)
    - `emit_b7_01.py:48` (`('code_01', 'incrom 0x1881D, 0xC3')`)
  - All three passed in the 91.0% regen (`540102a`), so an earlier step now emits different text there. Suspects: new `@ NAME` label comments from names.txt (like the b7-08 fix in `540102a`), or a b8 tool, or Gemini's `emit_b8_01_tables`, changing a span.
  - The log and diff are saved in the scratchpad as `regen93b.log` / `regen93b.diff` (they may be gone after a reboot). The committed tree was restored and is clean.
  - **Next:**
    1. In a temp copy, run `regen.sh` up to the failing tool and look at the text around each address.
    2. Fix each tool to accept the new form, as `emit_b7_08` does.
    3. Rerun `regen.sh` detached: `setsid nohup ... &` in WSL. A plain background job got killed once; it takes about 4 hours on the loaded machine.
- 20:05: R-1 and R-2 resumed. The regen fix was handed to an agent in worktree `regen-fix` (id aed8cda88d79d0498; log and diff copied to `C:/proyectos/MMBN-wt/regen93b.*`).
- **R-2 done (merged as `31a6db7`):** `coverage` and the nine generic emitters are identical and 2.7-7× faster. `regen.sh` uses `mmbn-emit` when it is built.
- **R-1 done (merged as `43aeafe`, `5b3cc60`):** `mmbn-regen` is identical (all segments, RS/BM; Thumb decoder equal to Capstone on all inputs). The core runs 245.7 s → 55.4 s (fast pass 97.5 s → 0.33 s; the rest is `split.py` and `make`). `regen.sh` uses it by default and builds it with cargo if it is missing.
- **Result:** R-1, R-2 and R-4 are now the main tools; R-3 stays Python. `MMBN_PY_TOOLS=1` forces Python everywhere. All rust-N worktrees are removed.
- **Still open:** the regen-fix agent (three emitters). After its merge, run a full `regen.sh` (now fast with the Rust core) as the final proof.
- **Queued (owner, 2026-12-13): "all 4".**
  1. `27326ab` is pushed.
  2. After the regen fix is merged: unify the camera-script macros (`cam_` / `bcam_` / `mvs_`) onto one set, then a full regen.
  3. E-2 has started early (agent ab4e87908412416b0, worktree `pc-e2`).
  4. A v1.0.0 playthrough checklist is being written (agent a903e63e16d1235b5, docs only, on main).
  - Regen-fix agent: aed8cda88d79d0498 (fix commit `9245941` on `claude-agent/regen-fix`).
- **State on 2026-12-14 (handoff):**
  - **Owner decision: re-baseline the decomp to 93.3%.** The regen-fix commits are merged (`cc55c7c`, `b1caf11`, `b133e53`).
  - **Re-baseline regen** is running detached in WSL. Its log is `/tmp/regen933.log` and its last line is `EXIT=<code>`.
  - **When it ends:**
    1. Check `EXIT=0`, that `python3 tools/coverage.py` shows 93.3%, and that both compares print OK.
    2. Commit the regenerated asm (`asm/*.s`; remove any untracked `asm/bm/`).
    3. Change 93.4% to 93.3% in the collection `README.md`, `HANDOFF.md`, `docs/handoff-decomp-93.md`, `docs/README.md` (batch 8 row) and memory `mmbn4-decomp-state.md`. Say why: the tree is now reproducible, and the 0.1% came from historical merge order.
    4. Ask the owner before pushing.
  - ~~After the re-baseline: unify the camera-script macros~~ **done 2026-12-25** (`eadfc4d`): `bcam_*` and `mvs_*` became b7-07's `cam_*` in the asm and in `emit_b8_07.py` / `emit_b8_09.py`; `include/b8_07.inc` is gone. Same bytes, 93.7%. Full regen proof on `eadfc4d`: EXIT=0, asm unchanged, both ROMs OK. The `cam-unify` worktree is removed.
  - **Merged and not yet pushed:** `f79ea47`, `f481272` (playthrough checklist), `02f26fa` (E-2), `fe73753`, the regen fixes, `cd2c755` (PC cache refresh + x64).
  - **E-3 netplay** waits until after v1.0.0, unless the owner moves it earlier.
- **Batch 9 (owner, 2026-12-14: "don't stop until 93.5%"):** 3 agents in worktrees `C:\proyectos\MMBN-wt\b9-1..3`.
  - b9-1: tile-anim lists and kv_pair lists in code_04*. Agent id a25296248d019dfd4.
  - b9-2: code_05/06 backdrop arrays and leftover camera targets. Agent id af39fc3816df25931.
  - b9-3: code_02/03/08-10 leftovers. Agent id a596a84280cb80a55.
  - Each one commits its tool, `.inc`, include line, `regen.sh` entry (at the end) and asm on its branch, with both compares OK. There is no full regen per agent.
  - Merge plan: cherry-pick each branch, then run one full regen (detached) as proof. It must show EXIT=0, clean asm, coverage of at least 93.5%, and both ROMs OK. Keep going with more families until 93.5% is reached.
- **Batch 9 progress (2026-12-14):**
  - b9-3 is merged (`f3a4ce3`, +1,060 B) and b9-1 is merged (`fc9d179`, +1,475 B; the regen.sh list conflict was resolved as `emit_b9_01 emit_b9_03`). `coverage.py` on main shows **93.5%** (1,102,426 B). Both worktrees are removed.
  - **b9-2 merged 2026-12-25** (`f966103`, about +2.3 KB): its tool, include, `.include` line and `regen.sh` entry were taken from `bc3859e` and run on main after b9-1/b9-3 (`emit_b9_02` runs last).
  - **Proof done 2026-12-25:** a full `regen.sh` on main: EXIT=0, the asm tree unchanged, both ROMs OK, `coverage.py` **93.7%** (1,104,697 of 1,179,456 B). This also replaces the 93.5% proof that was never confirmed. The b9-2 worktree is removed (junctions unlinked first); the branch `claude-agent/b9-2` is kept.
  - Not pushed: ask the owner.
  - b9-1's note: the `ms_end` at the first byte of the 32-byte rows at 0x0806A3D5 is a wrong decode (they are anim frame data). It is left as is.
- ~~The full `regen.sh` run of 2026-12-13~~: superseded by the 2026-12-25 proof above.
- **Batch 10 (owner, 2026-12-25: "start the batch 10 survey"):** survey done, [`docs/re/batch10-survey.md`](../docs/re/batch10-survey.md). 30.2 KB left outside `code_10`, of which about 9-10 KB is graphics or text that stays. Six proposed tasks (b10-1 alignment padding +1.36 KB; b10-2 npc scripts past `npc_call`; b10-3 map-script opcodes; b10-4 cutscene/camera tails and bogus `anim_frame` decodes; b10-5 pointer tables and tails; b10-6 referenced tables), about +7-11 KB, so 94.3-94.6%. Script-decoder fixes must land in both the Python and the Rust emitters. **Owner go (2026-12-25): "start b10-1 and use agents for the rest".** b10-1 done on main (`f3053f4`, +1,266 B, **93.8%**; `emit_b10_01` runs last in `regen.sh`). b10-2..6: five agents in `C:\proyectos\MMBN-wt\b10-2..6` (branches `claude-agent/b10-N`, base `ac297ab`), task sheet `docs/tasks-claude-agent-2026-12-25.md`; agents write one-off `emit_b10_0N.py` tools and leave the shared Python/Rust decoders alone. Merge plan: take each tool and include, run it on main before `emit_b10_01` in `regen.sh`, compare both ROMs, then one full regen as proof.
  - **Batch 10 done 2026-12-25:** b10-2/b10-3 `86fe80d` (94.1%), b10-5 `c71b9a9` (94.4%), b10-6 `8fff0a0` (94.7%), b10-4 `efa50a3` (**95.0%**, 1,120,955 of 1,179,456 B). Order: `... emit_b9_02 emit_b10_02 emit_b10_03 emit_b10_05 emit_b10_06 emit_b10_01 emit_b10_04` (b10-4 last: it hashes the old lines). **Proof:** full `regen.sh` on main, EXIT=0, asm tree unchanged, both ROMs OK, 95.0%. Worktrees removed; branches `claude-agent/b10-2..6` kept. Results and leftovers: [`docs/re/batch10-survey.md`](../docs/re/batch10-survey.md). All one-off tools are Python; the shared NPC decoders (Python and Rust) still treat `npc_call` as a terminator.

## Round 2 (2026-12-26): what is still Python

Owner request (2026-12-26): "plan a python to rust port". Round 1 (R-1 to R-4) ported the regen core, coverage and the nine generic emitters, the patch build (kept as an optional drop-in, since armips dominates) and QA. Later rounds added `mmbn-split`, `mmbn-contract`, `mmbn-bps-audit`, `mmbn-save`, `mmbn-diff`, `mmbn-analyze`, `mmbn-text`, `mmbn-assets` and `mmbn-net`. This round covers the rest.

### Inventory

`main` (`f40010a`) holds **114 Python files** under `MMBN4-Decomp/`.

| Group | Files | Rust today | Runs how often |
|---|---|---|---|
| Build path: `decomp/tools/split.py`, `c_to_inc.py` | 2 | `mmbn-split` is a parity port of `split.py`, but the `Makefile` still calls `python3 tools/split.py` | **Every `make`**, so every `make -B compare` in every gate, by both agents. `c_to_inc.py` runs once per matching C file. |
| One-off table emitters in `regen.sh`'s second loop (`emit_enemy_held_chips` ... `emit_b11_03`) | about 66 | none (only the 9 generic emitters are in `mmbn-emit`) | Every full `regen.sh` |
| Other emitters not in `regen.sh` | about 10 | none | Once, when their batch ran |
| Reference tools already ported: `disasm.py`, `merge_bm.py`, `coverage.py`, the 9 generic emitters, `contract.py`, `bps_audit.py`, `savetool.py`, `smoke.py`, `build.py`, `release.py` | 16 | yes, identical (round 1) | They stay as the Python references behind `MMBN_PY_TOOLS=1` |
| RE and survey tools: `survey.py`, `gaps.py`, `datamap.py`, `datashift.py`, `drift.py`, `dispatch.py`, `disasm_cutscene.py`, `encounters.py`, `fingerprint.py`, `mysterydata.py`, `peek.py`, `script_cmds.py`, `symbol_map.py`, `vdiff.py` | 14 | partly: `mmbn-analyze` has `vdiff`/`datashift`-style helpers, and `mmbn-disasm` can stand in for `survey.py`'s decoder | By hand, during surveys |
| Patch tools: `inventory.py`, `chipart.py`, `chipart_emblem.py` | 3 | partly: `mmbn-assets` (SHA-1, BGR555, 4bpp tiles) | `chipart*` run inside `patch/build.py`; `inventory.py` by hand |
| WP-D5 test models: `patch/test/wildcard/pa_model.py`, `pa_emu.py`, `pa_battle.py` | 3 | none | By hand (not in smoke) |
| Port build glue: `ports/pc/build_pc.py`, `package_pc.py`, `ports/wiiu/build_wiiu.py`, `package_wiiu.py`, `gen_assets.py`, `ports/3ds/build_3ds.py` | 6 | none | Every port build; CMake and the compilers dominate |
| Test helper: `mmbn-regen/tests/cmp_capstone.py` | 1 | n/a | It is the Capstone reference for a Rust test; it stays |

Also outside the repo: the PowerShell gate scripts in the session scratchpad (`gate-*.ps1`, `s0-ref.ps1`, `s0-corpus.ps1`, `pet-diff.ps1`), which run the merge gate.

### Work packages

Same rules as round 1:
- **Identical output first.** Run both versions on the same inputs, edge cases included, and keep the comparison as an automated test.
- **Then timing,** with `hyperfine` or `criterion`, with warm-up and several runs, on a quiet machine. No timing runs while hook agents or gates are running.
- **Then decide:** keep the faster one. If the timings are within noise, keep Rust.
- **Record** the result in `docs/tests/rust-port-<id>.md`. This project uses those pages instead of a single `docs/ab-results.md`.

| ID | Scope | Identity proof | Expected win | Order |
|---|---|---|---|---|
| **RT-1 build path** | Switch the `Makefile` to `mmbn-split` (Python fallback under `MMBN_PY_TOOLS=1`, or when the binary is missing), and port `c_to_inc.py` as a `mmbn-split` subcommand | `rom.s`, `externs.inc`, `symbols.inc` and the `c/*.s` outputs byte-identical for `rs` and `bm`; both ROMs compare OK | **Highest:** it's on every `make`, which both agents run many times a day. Time `split` alone and a whole `make -B compare` | 1 |
| **RT-2 regen one-off emitters** | First measure the loop. If it's a real share of a full `regen.sh`, port the emitters in groups to `mmbn-emit` subcommands. Many are the same shape (u16 rows, pointer tables, fixed-stride records), so a shared table-emitter module can replace several at once | For each emitter, the same asm text after running on the same tree, plus a full `regen.sh` reproducing the committed tree with Rust, and again with `MMBN_PY_TOOLS=1` | Medium. It depends on the measurement; a full regen runs rarely | 2 |
| **RT-3 gate runner** | A `mmbn-qa gate` subcommand that replaces the scratchpad PowerShell gate: fuzz and corpus checks (bad-row counts), `--diff` on the three runs, the PET menu runs, GCC syntax check, the decomp checks, smoke in both languages, and the Python = Rust comparison | Same verdicts and numbers as the PowerShell scripts on the same build (row counts, bad rows, diff ranges, smoke line) | Medium: the run time is the emulator's, but it would make the gate a checked-in, repeatable tool. **Status 2026-12-27:** built (`f5f3690`, `c28b97b`, merged): `mmbn-qa gate <worktree>`; `cargo test` 6 passed; `--steps gcc,decomp,wiiu` passes on a real tree; with a stand-in emulator both gates made the same 12 calls. **A/B done 2026-12-27:** 0 differences in 6 of 6 runs on a real build; median wall time PowerShell 1,580.0 s, Rust 1,583.3 s (tie within noise), so `mmbn-qa gate` is the gate of record ([rust-port-rt3.md](../docs/tests/rust-port-rt3.md)) | 3 |
| **RT-4 patch tools** | `chipart.py` and `chipart_emblem.py` (on `mmbn-assets`), `inventory.py` | Same PNG/BIN bytes as the PIL scripts, same inventory text | Low: armips, TextPet and flips dominate `patch/build.py` | 4 |
| **RT-5 RE and survey tools** | `survey.py` and `gaps.py` first (they rerun the whole survey in memory, which is slow), on `mmbn-disasm`; then the rest as they're needed | Same reports for `rs` and `bm` | Low to medium: they're run by hand | 5 |
| **RT-6 port build glue** | `build_pc.py`, `package_pc.py`, `build_wiiu.py`, `package_wiiu.py`, `gen_assets.py`, `build_3ds.py` as one `mmbn-port` binary | Same CMake and compiler command lines (a dry-run mode on both sides), same package member lists and hashes, same generated assets | Probably within noise, since CMake and the compilers dominate. The rule then keeps Rust | 6 |
| **RT-7 WP-D5 models** | `pa_model.py`, `pa_emu.py`, `pa_battle.py` | Same outputs on the WP-D5 test inputs | Low: run by hand | 7 |

### RT-1 result (2026-12-26)

Done on `claude/rt1` (`c9cd774`); details in [`docs/tests/rust-port-rt1.md`](../docs/tests/rust-port-rt1.md).

- **What:** `make` runs `mmbn-split` for the split and for `c_to_inc` (new `c-to-inc` subcommand). `MMBN_PY_TOOLS=1`, or no usable binary and no cargo, falls back to Python.
- **Identity:** outputs identical for `rs` and `bm` (split outputs, and 61 `c_to_inc` outputs; the other 19 mode combinations are rejected by the compiler with both tools), and both ROMs compare OK with either tool.
- **Speed (means; hyperfine 2.0):** `split` about 4× faster (4.0× RS, 4.2× BM), `c_to_inc` 1.6-3.6× faster.
- **Whole build (2026-12-27, quiet machine):** `make -B compare` RS+BM, median 12.45 s with Rust vs 14.48 s with Python (5 runs each, no overlap): about 14% faster. Details in `docs/tests/rust-port-rt1.md`.
- **Decision:** Rust is the default.

### Constraints

- **`decomp/tools/` is Gemini's area.** Claude may edit it, with a `decomp/notes/` handoff (AGENTS.md §1). RT-1, RT-2 and RT-5 need that handoff.
  - Asm batch 12 added no emitter: everything left outside the audio tail is graphics or text, which stays `incrom` (`plan/decomp/08-coverage-remainder.md`). So RT-2's list is the emitters already in `regen.sh`, and it doesn't need to wait.
- **The Python references stay.**
  - Round 1's rule holds: `MMBN_PY_TOOLS=1` forces Python everywhere, and a missing binary falls back to Python.
  - "Delete the slower one" applies to the code path that runs by default, not the reference. The reference is needed for future identity tests, and Gemini's emitters are written in Python first.
- **`patch/build.py` stays Python** (round 1, R-3: not faster). RT-4 only ports the scripts it calls.
- **Agents:** one agent per package, in its own worktree, like round 1. They share the 4-agent limit with the hook batches, so RT-1 starts when a hook slot frees.

### Open

- ~~Whether new emitters should be written in Rust first.~~ **Owner, 2026-12-26: yes.** New emitters are written in Rust first, as `mmbn-emit` subcommands. A Python reference is optional, and only needed where an identity test wants one. Gemini is told in its next handoff.
- RT-2's scope depends on the loop measurement, which needs a quiet machine.
