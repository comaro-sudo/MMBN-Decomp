# Handoff: Gemini to Claude, C prep round 14 (N8 fixes, 2026-12-26)

## Goal & Current Status

Completed **B6, B7, and B8** of `handoff-claude-to-gemini-2026-12-26-cprep14.md` on branch **`gemini/cprep14`** (branched from `gemini/cprep13` @ `9db2c7e`).

- **No existing function signatures were changed** (N8's `soul_rules.c` and N12's `RomBattleFindPlayer` callers continue to compile and work identically; added `*Ex` variants for B8).
- **Verified checks:** `make modern-check`, `make modern-test`, `make -B compare VERSION=rs` (`bn4_rs.gba: OK`), `make -B compare VERSION=bm` (`bn4_bm.gba: OK`).

---

## Fixes & Edge-Case Tests

| # | Function / Struct (ROM) | Change | Files | Verified Edge-Case Test Values (`test_modern.c`) |
|---|---|---|---|---|
| B6 | `struct RomBattleHandQueueDmg` | Added `u8 pad0E[0x18]` between `chips[6]` (`+0x02..+0x0D`) and `dmg[6]` (`+0x26..+0x31`) so `dmg[0]` sits at `+0x26` (`chip + 0x24`), matching GBA ROM layout. Added compile-time `_Static_assert` (with C99 fallback) in `core_soul_rules_rom.c`. Checked all users (`core_soul_rules_rom.c`, `test_modern.c` — all access by field name). | `modern_api.h`, `core_soul_rules_rom.c` | `offsetof(RomBattleHandQueueDmg, dmg) == 0x26`. |
| B7 | `RomSoulBoostHandNull10` (`0x0800E194`), `NullBreak30` (`0x0800E1CA`), `Wind10` (`0x0800E208`) | Replaced the `idx < 6u` loop cap with an unbounded loop from `(u8 *)hq + 2 + (cursor << 1)` stopping only at `0xFFFF`, reading each `u16` chip at `p` and adding `+0x0A` / `+0x1E` / `+0x0A` to the `u16` at `p + 0x24`. | `core_soul_rules_rom.c` | Queue buffer with no `0xFFFF` until slot 8 (slots 0..5 Break, slot 6 Wind, slot 7 Null, all dmg=100): `Null10` boosts slot 7 (`100 → 110`, ret 1); `Wind10` boosts slot 6 (`100 → 110`, ret 1); `NullBreak30` boosts slots 0..5 & 7 (slot 7 `110 → 140`, ret 7). |
| B8 | `RomBattleFindPlayer` (`0x0800C456`), `RomSoulChipSpecialBonus` (`0x0800C47A`), `RomSoulProtoSwordBonus` (`0x0800C4C4`) | Kept the `u8` versions intact for existing callers (N8/N12) and added `RomBattleFindPlayerEx`, `RomSoulChipSpecialBonusEx`, and `RomSoulProtoSwordBonusEx` taking full 32-bit `u32` `side` / `soulId`. | `core_soul_bonus_rom.c`, `modern_api.h` | `FindPlayerEx(0x100, 0, &p, opps) == &e` (not `&p`); `SpecialBonusEx(0x0B, 0x109) == 0`; `ProtoSwordBonusEx(2, 0x02, 0x106) == 0`, `(2, 0x02, 0x1FF) == 0`. |

---

## Modified & Relevant Files (Committed on `gemini/cprep14`)

- `MMBN4-Decomp/decomp/include/modern_api.h`
- `MMBN4-Decomp/decomp/src/modern/core_soul_rules_rom.c`
- `MMBN4-Decomp/decomp/src/modern/core_soul_bonus_rom.c`
- `MMBN4-Decomp/decomp/tests/test_modern.c`
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-26-cprep14.md`
