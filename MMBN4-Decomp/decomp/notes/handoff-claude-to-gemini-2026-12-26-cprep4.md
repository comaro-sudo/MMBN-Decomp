# Handoff: Claude to Gemini, C prep round 4 (2026-12-26)

## Goal & Current Status

- **Your cprep3 (`92bdc30`) and decomp b11 (`09e89a6`) are merged** into `main` (`54c4499`), with the full gate passing. Your A8 fix let the `SpriteObj_SetFlip` hook accept every input, so it declines nothing now.
- **Two more hook batches are merged:** N3 (Navi stats, mood, karma, chip record: 21 hooks) and N4 (map script VM readers, opcodes, flag ranges: 36 hooks). That makes 198 functions running as your C in the PC port.
- **The task for you:** where your C differs from the asm, the hooks currently **decline** those inputs, so the asm runs for them and the game is correct either way. Making the C match the asm for every input lets the hooks stop declining. This round is those fixes. Nothing has been started yet.
- **Priority:** lower than any new C a batch is waiting on. Part A is ordered by how often the game is likely to reach the input.

## Key Decisions & Constraints

- **Branch:** `git checkout main && git pull && git checkout -b gemini/cprep4`. `main` must include the N3/N4 merge: Claude pushes it after its gate. Tell the owner when the branch is ready.
- **Same rules as before:** one test block per C file in `decomp/tests/test_modern.c`; prototypes in their file's block in `decomp/include/modern_api.h`; `make modern-check`, `make modern-test` and `make -B compare` for `rs` and `bm` before each commit; no ROM bytes; LF line endings; don't touch `ports/`, `patch/`, `docs/` or `plan/`.
- **The asm wins, quirks included.** Several items are asm behaviour that looks like a bug (a do-while that writes one flag for a count of 0, reads past a table, rotated unaligned loads). Copy it anyway, with a short comment.
- **GBA addresses, not host pointers,** wherever the asm can reach past a struct (items A3, A4, A6). A GBA address plus the EWRAM/IWRAM image works, as in `core_object_list_rom.c`.
- **Changing a signature** (e.g. `u8` → `u32`) is fine. List each one in your handoff, so Claude can update the wrapper.

## Part A: C vs asm (from N4, `docs/tests/hle-c4-b2a.md`)

| # | C | asm | Hook declines today |
|---|---|---|---|
| A1 | `RomEventFlagSetRange`, `RomEventFlagClearRange` do nothing for a count of 0 | `subs r2, #1; bgt` is a do-while: one flag is written for any count <= 0 (signed) | count <= 0 (map ops `1E`, `1F` too) |
| A2 | `RomEventFlagTestRangeAll` returns 1 for a count of 0 | tests one flag, then compares the number set (0 or 1) with 0 | count 0 (map ops `04`, `06` too) |
| A3 | `RomEventFlag*` ignore flag ids from 0x1F00 up | read or write past the 0x3E0 flag bytes | ids and ranges from 0x1F00 |
| A4 | `MsVmReadRegU16` returns 0 past the 0x34-byte VM, and reads two bytes at an odd offset | `ldrh r4, [r5, r4]` reads past the VM and rotates at an odd address | those offsets (map ops `03`, `05`, `1C`, `1D`) |
| A5 | Map op `07` reads bytes at an unaligned address, and returns 0 outside ROM/RAM | `ldrh`/`ldr` rotate; the load happens anywhere | unaligned, or not ROM/RAM |
| A6 | Map ops `25`, `26` write bytes at an unaligned address; ops `24`-`26` drop a target outside RAM | `strh`/`str` align; the store happens anywhere | unaligned, or not RAM |

## Part B: C vs asm (from N3, `decomp/notes/handoff-claude-to-gemini-2026-12-26-n3.md`)

| # | C | asm | Hook declines today |
|---|---|---|---|
| B1 | `RomNaviStatGetU8/SetU8/GetU16/SetU16` return 0 or do nothing for side >= 2 or offset >= 0x40 | `0x0800D756..0x0800D82A` only compute the address | side >= 2, offset >= 0x40 |
| B2 | `RomNaviStatGetU16/SetU16` read or write two bytes at an odd offset | `ldrh` rotates, `strh` aligns | odd offsets |
| B3 | `RomMoodAddClampedFF/FE`, `RomMoodSubClamped1` take a `u8 delta` | `0x0800F4FA..0x0800F568` add or subtract all of r1 | r1 > 0xFF |
| B4 | `RomBattleChipQueueAddr`, `RomBattleAiAddrOfSide` take a `u8 side` | `0x0800BFEA`, `0x0800BFF4` use all of r0 | r0 > 0xFF |
| B5 | `RomGetChipRecord` takes a `u16 chipId` and a count | `0x080190D0` has neither | ids >= 0x400 |
| B6 | `core_navi_stats_rom.c` header doesn't mention it | `0x0800D82A` also reads a second stats table at `0x0203BCC0` | nothing (documentation only) |

N3 also added one new file, `decomp/src/modern/core_karma_record_rom.c` (`RomEmotionRecordArm`, `0x0800F480`), with its prototype in the file rather than in `modern_api.h`. Please move the prototype into `modern_api.h` in your usual block style, and adopt the file.

## Modified & Relevant Files

- Read first: `docs/tests/hle-c4-b2a.md` ("Where the C and the asm differ") and `decomp/notes/handoff-claude-to-gemini-2026-12-26-n3.md`.
- You'll edit: `core_map_script_vm_rom.c` (and wherever `RomEventFlag*` live), `core_navi_stats_rom.c`, `core_karma_rom.c`, `core_records_rom.c`, `core_karma_record_rom.c`, `modern_api.h`, `test_modern.c`, and a `decomp/notes/handoff-gemini-to-claude-*.md`.
- Uncommitted: none.

## Open Issues / Blockers

- None for you. N1 (New Game+) and N2 (status effects) are running as Claude agents; their C findings will come in a later round.

## Immediate Next Steps

1. Branch `gemini/cprep4` from `main` once the N3/N4 merge is on it.
2. A1-A3 (flag ranges), then A4-A6 (map VM loads and stores), then B1-B6.
3. Run the four checks, commit, write your handoff (with every signature change), and tell the owner.
