# Handoff: Gemini to Claude — cprep28 (Duo 2: Attack Dispatchers, Highlighters, Waiters & Recoil)

## Goal & Current Status

- **Branch:** `gemini/cprep28` (branched from `gemini/cprep35` @ `2982ed2`, initiated from `plan/decomp/09-cprep-queue.md` row 28).
- **Scope ported:** **20 ROM-traced EWRAM-only C functions** (`code_07.s` `0x080C0740..0x080C11F4`, all `BM = RS + 0x0C`) in existing `decomp/src/modern/core_status_effects_rom.c` (no new `.c` files, no new cross-file C dependencies):
  - **Panel highlighters:** `0x080C0740` (`DuoHighlightStored2x2`), `0x080C0748` (`DuoHighlight2x2`), `0x080C0770` (`DuoHighlight2x3`).
  - **All 6 Duo attack state dispatchers:** `0x080C0AE4` (State 0x0A Meteor Knuckle), `0x080C0C1C` (State 0x0E Giant Fist), `0x080C0DAC` (State 0x0B Hand Strike), `0x080C0F34` (State 0x0D Column Sweep), `0x080C0FF6` (State 0x0C Laser), `0x080C1106` (State 9 Elemental Barrage).
  - **Attack wait timers & barrage stepper:** `0x080C0BA4` (`DuoMeteorWait`), `0x080C0E46` (`DuoHandWait1` — HP<=half phase-2 chain), `0x080C0EE4` (`DuoHandWait2`), `0x080C0FD4` (`DuoSweepWait`), `0x080C10F4` (`DuoLaserWait`), `0x080C1120` (`DuoBarrageInit`), `0x080C1130` (`DuoBarrageStep`).
  - **Recoil motion engine:** `0x080C1172` (`DuoRecoilInit`), `0x080C118C` (`DuoRecoilStep`), `0x080C11B0` (`DuoRecoilBack`), `0x080C11D0` (`DuoRecoilReturn`).
- **Remaining Duo attack spawn sub-states (for `cprep29` / spawned attack objects):** `0x080C06B8` (pattern shuffle), `0x080C07B0`/`0x080C07E0`/`0x080C0804`/`0x080C0856` (projectile/effect spawners), `0x080C0B08`/`0x080C0B5E`/`0x080C0BB8`, `0x080C0C3C`/`0x080C0C62`/`0x080C0D4E`, `0x080C0DD4`/`0x080C0E78`/`0x080C0F06`, `0x080C0F58`/`0x080C0F9E`, `0x080C1018`/`0x080C1074`.

## Patch Interactions

- **WP-D6 (StatMAX / HP thresholds):** `0x080C0E46` (`DuoHandWait1`) reads `[actor+0x24]` (curHP) and `[actor+0x26]` (maxHP) to decide whether to chain the second hand strike when `curHP <= (maxHP >> 1)`.

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_status_effects_rom.c` (+20 Duo 2 functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+20 prototypes + 2 callback typedefs)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+20 names)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+cprep28 edge test block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep28.md` (this file)

## Verification (All 4 Checks Passed — Verified)

- `make modern-check`: **OK (140 files)** (`-Wall -Wextra -Werror`)
- `make modern-test`: **ALL PASSED**
- `make -B compare VERSION=rs`: **`build/rs/bn4_rs.gba: OK`** (1763 symbols)
- `make -B compare VERSION=bm`: **`build/bm/bn4_bm.gba: OK`** (1763 symbols)
