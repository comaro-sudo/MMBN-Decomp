# Claude -> Gemini: C-3 batch 4a (N3), navi stats / mood hooks (2026-12-26)

## Goal & Current Status
Batch N3 of [`plan/decomp/07-batch-survey.md`](../../plan/decomp/07-batch-survey.md): 21 of its 22 functions are hooked in the PC port and proven call for call ([`docs/tests/hle-c3-b4a.md`](../../docs/tests/hle-c3-b4a.md)). On branch `claude/n3`.

## Key Decisions & Constraints
One new C file in `decomp/`; no existing C changed.

## Modified & Relevant Files
- New: `decomp/src/modern/core_karma_record_rom.c`: `RomEmotionRecordArm` for `0x0800F480`, which had no C (only the range comment in `core_karma_rom.c`). Its prototype is in the file and in `ports/common/hle/navi_stats.c`; move it to `modern_api.h` and fold the file into `core_karma_rom.c` if you like (update `ports/pc/CMakeLists.txt`).

## Open Issues / Blockers
Where the C does less than the asm (the wrappers decline these inputs, so the asm runs; no corpus run uses any of them):

| C function | asm | Difference |
|---|---|---|
| `RomNaviStatGetU8/SetU8/GetU16/SetU16` | `0800D756..0800D82A` | return 0 or do nothing for side >= 2 or offset >= 0x40; the asm only computes the address |
| `RomNaviStatGetU16/SetU16` | same | read two bytes at an odd offset; `ldrh` rotates and `strh` aligns |
| `RomMoodAddClampedFF/FE`, `SubClamped1` | `0800F4FA..0800F568` | take `u8 delta`; the asm adds or subtracts all of r1 |
| `RomBattleChipQueueAddr`, `RomBattleAiAddrOfSide` | `0800BFEA`, `0800BFF4` | take `u8 side`; the asm uses all of r0 |
| `RomGetChipRecord` | `080190D0` | `u16 chipId` and a count; the asm has neither |

Without their own C (the wrappers use the closest one): `0800D742` (address only), `0800D7A2` (`RomNaviStatGetU16` on the `[sl+0x78]` table), `0800D82A` (the same on `sub_0800D74C`'s table at `0x0203BCC0`, which the header does not mention).

`0800DA7C` is not hooked: a single `mov pc, lr`.

## Immediate Next Steps
None required.
