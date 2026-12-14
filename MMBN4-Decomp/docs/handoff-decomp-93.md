# Handoff: decomp toward 93% (Claude, 2026-12-13, written at 98% context)

## Goal & Current Status

- **2026-12-14: re-baselined to 93.3%** (`b4b73f0`, owner decision). A full `regen.sh` now reproduces the tree exactly; the 0.1% dropped came only from the historical merge order of the batch-7/8 emitters.

- **DONE (2026-12-13): 93.3%.** All 12 batch-8 tools are merged (`a74a76e`, `26b6232`, `a3b3d7b`); RS and BM compare OK. b8-12's OAM blocks were dropped. Duplicate macros were removed from `b8_12.inc` and `b8_07.inc`.
  - **Still to do:** a full `tools/regen.sh` validation; remove the 12 worktrees (junction-safe); unify the camera-VM macros (`cam_`/`bcam_`/`mvs_`); the owner's v1.0.0 decisions (Gemini's handoff). The rest of this file is history.

- Owner's goal: "continue with the decomp until 93%". Measured by `decomp/tools/coverage.py` (TOTAL line). **Verified now: 91.5%** (`main` @ `de87a53`, 46 commits ahead of `origin/main`, not pushed).
- The batch-7 tools, merged and verified, reached 91.0%: a full `regen.sh` reproduces it (`540102a`). Gemini then added 14 tables in `code_00`..`code_02`, reaching 91.5% (`a78bf35`..`a9a4d33`).
- **Batch 8 (in progress):** 12 Claude agents, one per address range (`docs/tasks-claude-agent-2026-12-12.md`, about 3.9 KB each). They were resumed on 2026-12-13 at about 00:40 CST, after their worktrees were fast-forwarded to `aeea85e`.
  - At the last check, every worktree had 2-7 uncommitted files and **no agent had committed or reported**.
  - Several agents said they were "waiting on background work". They may hit the 5-hour usage limit again.
- Done this session: the 207 duplicate uncommitted lines in `decomp/include/modern_api.h` were discarded (owner OK). `make modern-check`, `modern-lib` and `modern-test` all pass. The Markdown status files are updated (`de87a53`).

- **Update (later on 2026-12-13):**
  - All 12 batch-8 agents stopped on the 5-hour usage limit (resets 5:30am America/Mexico_City). Their work is saved: resume each with SendMessage.
  - Gemini then pushed `main` to `origin` through `999bad5`, including my `de87a53` and `82b2ac8`. `main` is now in sync with `origin`.
  - **Read Gemini's `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-13.md` first.** It covers:
    - 5 owner `v1.0.0` decisions for me to apply to `plan/`, `docs/`, `patch/` and the READMEs;
    - modern C now at 73/127 ROM-traced modules;
    - Rust tools R5-R10.
  - The batch-8 worktrees are based on `aeea85e`. `main` has no asm, `regen.sh`, `data_macros.inc` or symbol changes since then (checked), so cherry-picks apply cleanly.
  - `e94b10a` is pushed. All 12 agents were resumed again at 15:07 CST on 2026-12-13, told to finish, commit on their branches and report.
  - The modern-C numbers in the collection `README.md` and `docs/handoff-violet-eclipse.md` (43/97) are now stale.

- **Batch-8 results (2026-12-13 evening):**
  - **Merged:** b8-05 in `a74a76e`. Main is at 91.6%, both compares OK. Its tool runs after `emit_b8_01_tables` in `regen.sh`.
  - **Committed on their branches, not merged yet:**

    | Task | Commit | Bytes (worktree coverage) | Notes |
    |---|---|---|---|
    | b8-01 | `d51ce65` | 1,934 B (91.7%) | Tool `emit_b8_01` |
    | b8-02 | `67e5e26` | 1,084 B | |
    | b8-03 | `2dcb350` | 748 B | Tool only, no include (uses b7_03 macros). Run after `emit_b7_03` |
    | b8-04 | `2a4876e` | about 1,012 B | |
    | b8-10 | `72f76de` | 2,572 B | |
    | b8-11 | `271a645` | 3,439 B | CRLF tool: normalise it |
    | b8-12 | `c96c835` | 3,326 B | Its `oam_arg` blocks (5 blocks, 336 B at 0x0810798C..0x08107B04) are OAM, i.e. graphics: **drop them** before merging |

  - **Also committed (reported later):**

    | Task | Commit | Bytes | Notes |
    |---|---|---|---|
    | b8-07 | `6a98a7c` | about 2,771 B | Camera scripts as `bcam_*`, plus 27 `warp` records. Slow, about 2 minutes |
    | b8-08 | `84cc625` | about 2,668 B | Tool only. Camera scripts as the existing b7_07 `cam_*` macros |
    | b8-09 | `3504b1d` | 2,546 B | Movement scripts as `mvs_*`, plus `tanim_*` lists and script tails |

  - **Watch out:** b8-07, b8-08 and b8-09 decode the **same camera-script VM** (cutscene op 0x50 targets, interpreter `sub_0802BE0C`) under three macro sets: `bcam_`, `cam_` and `mvs_`. Their address ranges don't overlap, so merging all three is safe, but they are worth unifying onto one macro set later (cosmetic, needs a full regen).
  - Merge order: run b8-07, b8-08 and b8-09 after `emit_script_gaps`. Their gains partly re-decode bogus `csc_*` ops, so measure coverage after each merge.
  - **b8-06 (reported last):**
    - Commit `e3e4351`, 1,272 B: `scr_setup_tail` (71 tails), `dma_desc_tail` (8), and 86 camera scripts reusing the b7_07 `cam_*` macros.
    - It overlaps b8-05's families: hblank/vblank record tails and the `0x03002A50, 0x20` palette tails in code_05. Merge b8-05 first (done); b8-06's exact-text asserts should then skip those spans. Check its output before committing.
    - All 12 batch-8 agents are finished.
  - Each committed task needs `.include "include/b8_NN.inc"` at the end of `data_macros.inc` (not b8-03), then its tool, then its `regen.sh` entry.
  - Expected total about 92.5-92.8% before b8-06..09. Reaching 93% likely needs one more family pass.

## Key Decisions & Constraints

- Decode only legitimately: structured tables and scripts. Graphics, text and audio stay `incrom`. No unstructured `.byte` dumps.
- Both ROMs byte-identical, run from PowerShell: `wsl.exe -d Ubuntu-24.04 -- bash -lc "cd /mnt/c/proyectos/MMBN-Decomp/MMBN4-Decomp/decomp && make -B compare VERSION=rs && make -B compare VERSION=bm"`.
- Stage by explicit path. Never push without the owner's OK. Never commit ROM bytes.
- Emitter conventions:
  - Assert the exact `incrom` text replaced, and accept an optional `@ NAME` comment after labels (names.txt adds these; this is the b7-08 lesson).
  - Check RS == BM at the segment delta; pointers become `dat_XXXXXXXX`.
  - Safe to run twice.
  - Macros go in `include/b8_NN.inc`, included at the end of `include/data_macros.inc`.
- `regen.sh` must reproduce the committed tree: add each new tool to its single-table list after `emit_b7_12`.
- In Python, write Windows paths in raw strings. A `\b` in a normal string became a backspace in HANDOFF.md this session.

## Modified & Relevant Files

| What | Where |
|---|---|
| Agent worktrees | `C:\proyectos\MMBN-wt\b8-01` .. `b8-12`, branches `claude-agent/b8-NN` (uncommitted agent work inside) |
| Agent scratch, don't commit | `C:\proyectos\MMBN-wt\b8-06-cam.py`, `b8-06-survey.txt`, `b8-11\.scratch11\` |
| Task sheet | `MMBN4-Decomp/docs/tasks-claude-agent-2026-12-12.md` |
| Gemini's latest handoff | `MMBN4-Decomp/decomp/notes/handoff-2026-12-13-0032.md` |
| My decomp handoff | `MMBN4-Decomp/decomp/notes/handoff-2026-11-28-claude-decomp.md` (update it after the merges) |
| Helper scripts (may be gone after a reboot) | scratchpad `b7merge.py` (include + run tool + regen.sh entry + names) and `rmwt.ps1` (junction-safe worktree removal) |

On `main`, nothing is uncommitted except this file.

Agent IDs, for SendMessage:

| Task | Agent ID |
|---|---|
| b8-01 | `a7f0e8863a51fc72f` |
| b8-02 | `a5f8a98fe6016551b` |
| b8-03 | `a032a57e149bd9b44` |
| b8-04 | `a848dd4074608e880` |
| b8-05 | `ac3a1352b62f090d2` |
| b8-06 | `af7a8a192757116bf` |
| b8-07 | `a90b5e7cf32cd7f60` |
| b8-08 | `ac6c658212171de81` |
| b8-09 | `a804bdd5002ca2e1a` |
| b8-10 | `ae8083392b4764f52` |
| b8-11 | `a9e5a9f3428b90dbb` |
| b8-12 | `aaf581d0c162bc021` |

If an agent no longer exists after `/clear`, start a fresh agent on the same worktree and tell it to read the task sheet and its worktree's uncommitted files.

## Open Issues / Blockers

- **Tentative:** whether the agents survive the context reset or the usage limit. Check each with `git -C C:/proyectos/MMBN-wt/b8-NN log --oneline -1` and `status --short`.
- Reaching 93% needs about 17.7 KB more. The fragments are small (8-64 B), so batch 8 may fall short. If it does, look for more families: more script gaps (`emit_script_gaps.py`), u16/u32 rows, pointer tables.
- Still open with the owner:
  - pushing `main`;
  - the patch licence;
  - the 3DS toolchain, blocked by Cloudflare (Docker is an option);
  - starting BN6.
- `MMBN4-Decomp/TODO.md` (Gemini's) still says 82.6%. Tell Gemini or the owner; don't edit it.

## Immediate Next Steps

1. In `C:\proyectos\MMBN-Decomp`, run `git status --short` and `git log --oneline -3`. Then check all 12 worktrees: committed or not, and how many files changed.
2. Ask any unfinished agents to finish and commit: SendMessage with its ID, "commit your tool + include on your branch, report bytes".
3. For each committed branch, on `main`:
   1. Cherry-pick the tool and include.
   2. Add the `.include` to `data_macros.inc`.
   3. Run the tool from `decomp/`.
   4. Append the tool to `regen.sh` and add any names.
   5. Run both compares (they must print OK).
   6. Commit by explicit path.
4. After all merges, run a full `tools/regen.sh` and check that it reproduces the tree and the coverage. Both compares OK.
5. Remove the worktrees with the junction-safe cleanup (never `rm -rf`: the junctions point at the shared `tools/`, `ext/` and ROMs).
6. Update `HANDOFF.md`, the collection `README.md` coverage line, `decomp/notes/handoff-2026-11-28-claude-decomp.md`, the `docs/README.md` index (batch 8 done) and the memory `mmbn4-decomp-state.md`.
7. If still under 93%, make a batch-9 sheet with new families, or decode directly on `main`. Ask the owner before pushing.
