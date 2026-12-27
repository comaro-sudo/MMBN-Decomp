# Plan C-2: batch 7 (N1), New Game+ backup and restore

Batch N1 of [`plan/decomp/07-batch-survey.md`](../../plan/decomp/07-batch-survey.md). The hook harness, the per-call proof, the fuzz and the diff are those of [hle-c1.md](hle-c1.md) and [hle-c2.md](hle-c2.md).

## Batch 7 (2026-12-26)

**Result:** 32 more functions: the 30 New Game+ backup/restore functions (`0x08000EC0`..`0x080016F0`) and `SetEventFlagHL` / `TestEventFlagHL`. All match the asm on random inputs. The corpus reaches only the two flag-pair entries; **the 30 NG+ functions are proven by the fuzz alone**. No change to the decomp C: no disagreement with the asm was found on the accepted inputs.

The C is `decomp/src/modern/core_ngplus_rom.c` (added to `ports/pc/CMakeLists.txt`), the hooks `ports/common/hle/ngplus.c`. The NG+ addresses are the same in Blue Moon; the two flag-pair entries are +4.

| Functions | Contract the wrapper keeps |
|---|---|
| All 30 NG+ | push {r4, r5, r6, lr}; `r7` = the buffer, advanced past what was copied |
| The 13 plain pairs | each block is one `CopyBytes`: r0, r1 = the last copy's source and destination, r2 = 0, r3 = its first byte, lr = the last `bl`'s return, Z = C = 1 |
| `...EventFlags` | as above, but NZCV is that of the final `adds r7, #0xBD` |
| `...SoulPool` | flag `0x18` (RS) or `0x21` (BM). Set: one 0x30-byte copy. Clear: r0, r1, r3 and flags as `TestEventFlagHL` leaves them, `r7` unchanged |
| `...TournamentFlags` | 14 flag bytes. Restore: registers depend on which bytes are set (last `SetEventFlag`, or the caller's r1, r3 and lr when none is) |
| `...CoreStats` | GameState and ProgressState fields widened into 0x68 buffer bytes, last 0x20 copied by `CopyBytes` |
| `SetEventFlagHL`, `TestEventFlagHL` | r0 = r0 << 8 \| r1, then `SetEventFlag` / `TestEventFlag`, whose return they share |

### Declined (the asm runs)

- A buffer or a game-side block not wholly in EWRAM, or `sl` not there. The C leaves such memory alone, the asm does not.
- A buffer that overlaps a block, the flag bytes or the toolkit pointers: the C copies upwards, `CopyBytes` downwards.
- `CoreStats`: a misaligned buffer or struct pointer.
- The flag pairs: an id above `0xFFFF`.

### Fuzz inputs

Buffers are in `0x02020800`..`0x02021FFF`; the game side is the run's own save blocks. Check mode logs at most 1,024 changed bytes per call and the longest copy is 4,954 bytes, so both sides of a copy start with equal random data and differ in about one byte in 8, plus the first and last byte of every block. One call in eight is an input the wrapper must decline.

A wrong C copy would change more than 1,024 bytes and count as declined, not bad, so one extra run was made with temporary, uncommitted changes: the limit raised to `0x4000` and every byte of both sides differing. 60 calls per function, **0 mismatches**, declines again about one in eight.

### Results

| Check | Result |
|---|---|
| Fuzz, 300 calls per function (RS, BM) | **0 mismatches** (all 173 hooks). Declined per NG+ function: 12 to 48 of 300, the inputs the fuzz aims outside the contract |
| Mutation, each of the 32 | all caught (20 fuzz calls each) |
| Game corpus, all hooks | 0 mismatches in all three runs (table below) |
| `--diff --hle all` | converged in all three runs: RS walk 6..2185, BM battle 6..848, RS forced 6..802 (the same frames as with 141 hooks) |
| `smoke.py -k hle`, `mmbn-qa smoke -k hle` | identical line from both: 1,838,336 calls of 173 functions match, 66 required reached, broken `GetRNG` caught |
| GCC `-Wall -Wextra` | clean |

| Function | RS walk (3,300) | BM battle (5,500) | RS forced (4,000) |
|---|---|---|---|
| `TestEventFlagHL` | 58,948 | 22,721 | 4,203 |
| `SetEventFlagHL` | 13 | 10 | 10 |

The 30 NG+ functions are not reached. Only `SetEventFlagHL` and `TestEventFlagHL` are `required`.

### Cycle charges

The corpus makes no NG+ call, so `--hle probe` has no samples for those. Their charges come from the asm's entry-to-return time on fuzz inputs, printed by a temporary `emu_cycles()` line in check mode:

| Function | Cycles |
|---|---|
| Plain pairs and `EventFlags` | 14 + 32 per block + 14 per byte (within 0.5 %) |
| `SoulPool` | 779 with the flag, 57 without |
| `BackupTournamentFlags` | 931 |
| `RestoreTournamentFlags` | 364 + 30 per flag set |
| `CoreStats` | 648 |
| Flag pairs | `SetEventFlag` / `TestEventFlag` + 4: 27 and 25, from `--hle probe` on the RS walk (13 and 58,948 calls) |

### Open

- No test run plays New Game+. A scripted New Game+ save would give in-game calls.
- Check mode cannot prove an NG+ call with real data if it changes more than 1,024 bytes: it counts as declined. Raising `CHECK_MAX_WRITES` (harness, `hle_core.c`) would remove that limit.
