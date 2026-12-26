# Plan C-2 batch 5: save checksum and LZ77 (2026-12-26)

Batch 5 of plan step C-2. The harness, per-call proof and diff are those of [hle-c1.md](hle-c1.md) and [hle-c2.md](hle-c2.md).

**Result:** 4 more functions (48 with batch 3). All match the asm in Red Sun and Blue Moon, in the game and on random inputs. No bugs found in the decomp C. The harness needed two fixes and two extensions.

## Functions (Red Sun addresses)

| Function | Address | Blue Moon | C (`decomp/src/modern/`) | Contract the wrapper keeps |
|---|---|---|---|---|
| `ComputeSaveChecksum` | `0x08048960` | +8 | `RomSramComputeSaveChecksum` | r0 = sum, r1 = `0x02000000`, r2 = -1, r3 = byte 0, r7 = progress (not saved by the asm); flags of the `adds` of the key |
| `VerifySaveChecksum` | `0x0804898E` | +8 | `RomSramVerifySaveChecksum` | push {r4-r7, lr}; `+0x34` left zeroed; r0 = 0/1, r1-r3 as above; C and V of `cmp r0, r6`, N and Z of the `movs` |
| `LZ77UnCompVram` | `0x08111890` | +0x14 | `Lz77Decompress` | `svc 0x12; bx lr`: r0 = end of the source read, r1 = dst + size, r3 = 0; written in halfwords, so an odd last byte is not stored |
| `LZ77UnCompWram` | `0x08111894` | +0x14 | `Lz77Decompress` | `svc 0x11; bx lr`: as above, every byte stored |

- Both checksum wrappers decline if `progress + 0x34` is not inside the save image (`0x73D2` bytes).
- The LZ77 wrappers decline a bad type byte, a size over 256 KiB, a match that reaches before dst or past the size, overlapping source and destination, an ARM caller, a WRAM unpack outside EWRAM/IWRAM, and for VRAM an odd dst or a distance of 1 (the BIOS would read the halfword it is still building).
- Size 0 is a real input (one Blue Moon call) and is modelled.
- The behaviour is that of **mGBA's HLE BIOS**, which the ports use. A real GBA BIOS was not compared.
- `decomp/symbols/names.txt` has the two LZ77 names swapped: `0x08111890` is named `SWI_LZ77UnCompWram` but runs SWI `0x12` (VRAM), and `0x08111894` the reverse. The hook names follow the SWI number. The file is Gemini's, so it is not edited here.

### Not hooked: New Game+ (`0x08000EC0..0x080016F0`)

`decomp/src/modern/` has no C for any of the `NgPlus_*` routines, so none is hooked: Backup/Restore EventFlags, TournamentFlags, LibraryBits, PaLibraryBits, NaviCustAndRecords, LinkAndVsData, ShopAndMailData, SoulIcons, SoulPool, MysteryData, FoldersAndPack, ItemsAndSubChips, KeyItems, ExtraSaveSlots and CoreStats.

## Harness changes

1. **A hooked `svc` crashed when it ran as asm** (check mode, or a declined call). mGBA's HLE BIOS reads the SWI number back from the code (`ldrb r12, [lr, #-2]`), and found the BKPT there. `emu_mgba.c` now puts the `svc` back, runs it until the BIOS has read it, and patches it again.
2. **Long calls are charged in slices** (`emu_mgba.c`). A hook costing over 20,000 cycles runs its BKPT again every 64 cycles until the cost is paid, and only then returns. Before, two VBlanks that fell inside a call raised one IRQ, the game's frame counters drifted, and `--diff` never converged again. This applies to every hook with such a cost, not only these four.
3. **`bx lr`** is accepted as a return (`def_locate`, `check_exit`).
4. **Check mode covers unpacking:** the write log is allocated per function (1,024 entries; `0x40000` for LZ77), VRAM is snapshot and compared for LZ77, and the whole output range is logged, so a call split by an IRQ still has every output byte compared. The snapshot loop now skips unchanged 64-byte blocks.

`ports/pc/CMakeLists.txt` adds `core_lz77.c`, `core_sram_save_rom.c` and `core_number_trader_rom.c` (the event flag functions the second one links to).

## Results

| Check | Result |
|---|---|
| Fuzz, 300 calls per function, Red Sun and Blue Moon | **0 mismatches**, 0 declined |
| Mutation, each of the 4, 20 fuzz calls | all caught on call 1 |
| Smoke `hle` (Python runner) | `PASS hle: 197690 calls of 48 functions match the asm` |
| GCC `-std=c11 -Wall -Wextra -fsyntax-only` on `hle_hooks.c` | clean |

In-game calls, all matching:

| Run | Compute | Verify | LZ77 VRAM | LZ77 WRAM |
|---|---|---|---|---|
| Red Sun walk (3,300) | 0 | 1 | 0 | 16 |
| Blue Moon battle (5,500) | 0 | 1 | 1 | 20 |
| Red Sun forced battle (4,000) | 0 | 1 | 1 | 22 |
| Scripted save, RS and BM (2,400) | 1 | 1 | 0 | 25 |

The scripted save is the "souls" save with this input, and it is the only run that reaches `ComputeSaveChecksum`:

```
600=START,606=,700=A,706=,800=A,806=,900=A,906=,1000=A,1006=,1500=START,1506=,1600=UP,1606=,1700=A,1706=,1800=A,1806=,1900=A,1906=,2000=A,2006=,2100=A,2106=
```

### Per-frame diff

| Run | All 48 hooks |
|---|---|
| Red Sun walk, 3,300 | converged: identical from frame 762 |
| Blue Moon battle, 5,500 | converged: identical from frame 850 |
| Red Sun forced battle, 4,000 | converged: identical from frame 803 |
| Blue Moon scripted save, 2,400 | converged: identical from frame 2,030 |
| Red Sun scripted save, 2,400 | **diverged**, from a hook that predates this batch (below) |

A mutated `VerifySaveChecksum`, `LZ77UnCompWram` or `LZ77UnCompVram` diverges in the forced battle.

*Superseded 2026-12-26 by [hle-c2-lz77.md](hle-c2-lz77.md): the charges are now mGBA's exact per-access cost, with no fit.* The LZ77 cycle charges were a fit to the in-game calls (38 per literal, 56 per match, 8.5 per matched byte, VRAM one eighth more). The diff is sensitive to them: VRAM at 448k cycles for the panel tiles diverged, at 504k it converges.

## Open

- **Red Sun scripted save diverges** with the 44 earlier hooks alone, also without the sliced charging (693 divergent frames from frame 6, both ways). The 4 new hooks alone converge there.
- **Hook ids:** check mode now uses 109 of the 192 BKPT ids.
- `CopyWords` still overflows the 1,024-entry log on one call of the Blue Moon battle (declined, as before).
