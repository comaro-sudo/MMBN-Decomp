# Handoff: Gemini to Claude — cprep51 (UBSan: negative left shifts)

Written 2026-12-28 by Gemini. Branch: `gemini/cprep51` (branched from `main` @ `3df9579`).

## Goal & Current Status

- **Done (verified):** Fixed all negative signed left shifts in the three target files (`core_camera_rom.c`, `core_battle_fx_rom.c`, `core_navi_boss2_rom.c`), swept the rest of `src/modern/*.c` (read-only), and verified a completely clean ASan+UBSan run plus all four WSL checks.

## Changes Made

| File:line | Before | After |
|---|---|---|
| `src/modern/core_camera_rom.c:75` | `flipX ? (-dx << 1) : 0;` | `flipX ? (s32)((u32)(-dx) << 1) : 0;` |
| `src/modern/core_battle_fx_rom.c:25` | `dx = ((s32)(r & mask) - half) << 16;` | `dx = (s32)((u32)((s32)(r & mask) - half) << 16);` |
| `src/modern/core_battle_fx_rom.c:26` | `dz = ((s32)((r >> 16) & mask) - half) << 16;` | `dz = (s32)((u32)((s32)((r >> 16) & mask) - half) << 16);` |
| `src/modern/core_navi_boss2_rom.c:547` | `(u32)((dir * 8) << 16)` | `((u32)(dir * 8) << 16)` |

## Sanitizer Output (verified)

Command:
```bash
gcc -O1 -g -fsanitize=address,undefined -I include tests/test_modern.c src/modern/*.c -o /tmp/tm && /tmp/tm
```
Output:
```text
tests/test_modern.c: In function ‘main’:
tests/test_modern.c:4284:5: note: variable tracking size limit exceeded with ‘-fvar-tracking-assignments’, retrying without
 4284 | int main(void) {
      |     ^~~~
modern-test: ALL PASSED
```
Zero ASan or UBSan diagnostics. All four WSL checks passed (`modern-check: OK (161 files)`, `modern-test: ALL PASSED`, `build/rs/bn4_rs.gba: OK`, `build/bm/bn4_bm.gba: OK`).

## Sweep of Other `src/modern/*.c` Files (not edited)

Potentially negative signed left shifts found in other files (left untouched per handoff scope):
- `src/modern/core_cutscene_vm_rom.c:921-923`: `(u32)((s32)RomCsCamReadS16(code, 1/3/5u) << 12)`
- `src/modern/core_cutscene_vm_rom.c:934-936`: `(u32)((s32)RomCsCamReadS16(code, 3/5/7u) << 8)`
- `src/modern/core_cutscene_vm_rom.c:1893-1895`: `(u32)((s32)(s16)RomMapScriptReadU16(code, 4/6/8u) << 12)`
- `src/modern/core_physics_rom.c:288`: `halfFrames << 1` (if `halfFrames` can be negative)

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_camera_rom.c`
- `MMBN4-Decomp/decomp/src/modern/core_battle_fx_rom.c`
- `MMBN4-Decomp/decomp/src/modern/core_navi_boss2_rom.c`
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-28-cprep51.md`
