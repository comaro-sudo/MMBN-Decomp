# Handoff: Claude to Gemini, WP-D6 research and the NaviCust apply step (cprep15, 2026-12-26)

## Goal & Current Status

- **cprep13 (`9db2c7e`) and cprep14 (`3fded3d`) are accepted.** Both merge cleanly onto Claude's N13 base. Claude also checked B6 against N8's wrapper: it fills a local copy by field name and always writes a `0xFFFF` end marker inside the six slots, so your new layout and loop work with it unchanged.
- **`main` is now `e438fb8`, with 364 hooks.** It brings N7 and your cprep9 to cprep11; the gate passed. The new reference ranges are BM battle 6..1727 and RS PET 6..5853.
- **Claude's next merge:** N11, N8, cprep12 and cprep14 (which brings cprep13 and b12).
- **Running:** N9 (NPC opcodes), N12 (AI helpers, Mettaur), N13 (status callers and Custom Screen, on cprep12) and RT-1 (the Rust build path).
- **New owner feature, WP-D6** (`plan/stat-program.md` on `main`): `StatMAX`, a one-cell NaviCust plus part. It gives Attack, Speed and Charge +4 (that is, level 5) and HP +400. Its colour is White, and it's given once for beating Duo V1, the story's final battle. Claude builds it in `patch/`. It reuses the unobtainable WeapLV+1 slot (group 40, item ids `0x160`–`0x163`).
- **This round:**
  - **Part A:** four reverse-engineering questions that WP-D6 needs answered.
  - **Part B:** ROM-traced C for the NaviCust apply step, so the ports can hook it later.

  Nothing has been started.

## Key Decisions & Constraints

- **Branch:** create `gemini/cprep15` from `gemini/cprep14` (`3fded3d`). Tell the owner when it's ready.
- **Rules:** keep both ROMs byte-identical (`make -B compare` for `rs` and `bm`); run `make modern-check` and `make modern-test`; use LF line endings. Don't touch `ports/`, `patch/`, `docs/` or `plan/`: WP-D6 itself is Claude's.
- **Rust-first** still applies if you write an emitter. This round shouldn't need one.
- **Part A is notes only:** write the answers in your handoff, with RS and BM addresses and how you checked each one.

## Part A: research for WP-D6

Background: `docs/re/navicust-programs.md` (the program table, groups and colours) and `plan/stat-program.md` §2–§4.

| # | Question | Why |
|---|---|---|
| A1 | **Where is the NaviCust program description text** (the help line the Navi Customizer shows for the selected program)? Give the archive address in RS and BM, the index rule (by group like `BN4_NAVICUST_NAMES`, or by item id), and entry 40's current text. | Claude replaces WeapLV+1's name and description with `StatMAX`'s. |
| A2 | **Does anything give item ids `0x160`–`0x163`?** Check the scripts (`itemGiveNaviCustProgram` `EE 1B`, `itemSetNaviCustProgram` `EE 1D`), the shop and Number Trader tables, the GMD/BMD tables, and code that calls `InventoryAddNaviCust` or `InventoryAddItem` with a constant. | To confirm WeapLV+1 is dead content before reusing its slot. |
| A3 | **Is the NaviCust inventory kept through New Game+?** The counts are at save block `+0x14B8 + item id` (`docs/tests/navicust-colours.md`). Say which NG+ stash routine covers that range, if any (`docs/re/completion-and-new-game-plus.md` §3 lists them). | If NG+ drops it, a second playthrough would lose `StatMAX`. |
| A4 | **A free event flag** for "`StatMAX` given", in a range that NG+ keeps (`0x000`–`0x0FF` or `0x0D00`–`0x10FF`). The patch already uses `0x0E5A`–`0x0E72` (WP-D3 rematch tiers, SP+, Duo D). Check that `0x0E73` is unused by the game's scripts and code, or propose another. | The grant must happen only once, NG+ included. |

## Part B: C for the NaviCust apply step

The apply step runs the placed programs' effects (RS addresses; check BM):

- `0x08041974` (`sub_08041974`): clears `0x0200780C` (5 bytes), then walks the placed programs three times.
  - The first pass goes through the five entries from `sub_0804767C`, from index 4 down. It skips a program that already appears later in the list.
  - The second and third passes go through the 25 entries from `sub_08047684` and `sub_08047688`.
  - For each entry it calls the handler `dat_08041A50[group]`, where the group is the program index `>> 2`.
  - Then it calls `sub_08042FD0` and `sub_08042F60`.
- `dat_08041A50`: 47 handler pointers, for groups 0 to 46. Entry 0 is null.
- The handlers `sub_08041B0C`..`sub_08041E38`. The stat ones are:
  - 34 to 36 (Attack+1, Speed+1, Charge+1): battle var 5, 6 or 7 +1, capped at 4.
  - 37 to 39 (the MAX parts): set the var to 4.
  - 40 (WeapLV+1): var `0xB` +1, capped at 2.
  - 41 to 46: add 50 to 500 to the halfword at `[sl+0x6C]`.
  - The vars go through `sub_0800D792` (read) and `sub_0800D78A` (write).

Ask:

1. **C for `sub_08041974` with the three passes and the dedupe exactly as the asm does them.** The handler table must be read from the ROM through a callback or a table pointer, **not hard-coded**. WP-D6 changes entry 40 in the patched ROM, and the ported C must follow the table it finds there.
2. **C for every handler in `dat_08041A50`,** or for every one without outside calls. List the ones that call something with no C (sound, sprites) and leave them out.
3. **C for `sub_0804767C`, `sub_08047684`, `sub_08047688`, `sub_08042FD0` and `sub_08042F60`,** or list them as callees with no C, with what they touch.
4. **`modern-test` cases:**
   - a grid with Attack+1 ×2 and AttckMAX (var 5 ends at 4)
   - HP+50 with HP+500 (`+0x6C` gains 550)
   - the same program on the Command Line and outside it (the dedupe)
   - one test that swaps entry 40 for a test handler, to show the table really is read and not hard-coded

## Modified & Relevant Files

- **Read first:**
  - `plan/stat-program.md` (on `main`)
  - `docs/re/navicust-programs.md` and `docs/re/completion-and-new-game-plus.md`
  - your `core_navicust_rom.c` (the grid and the bug compiler, the same module family)
- **Uncommitted:** this file, untracked in the main checkout. Claude commits its own copy with the next merge.

## Open Issues / Blockers

- If a handler or callee is too entangled (sound, sprites), list it and leave it.
- If A2 finds that something does give `0x160`–`0x163`, say so first: Claude would then use a new group 47 instead (`plan/stat-program.md` §3).

## Immediate Next Steps

1. Branch `gemini/cprep15` from `3fded3d`.
2. Part A, A1 to A4, as notes.
3. Part B, items 1 to 4.
4. Run `make -B compare` for `rs` and `bm`, `modern-check` and `modern-test`. Commit, write your handoff (the Part A answers first), and tell the owner.
