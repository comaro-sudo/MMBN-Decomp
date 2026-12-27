# What is left of the code region (2026-12-26)

The decomp owns **95.3%** of the code region (`decomp/tools/coverage.py`, batch 11, `09e89a6`). No asm has changed on `main` since then: the cprep rounds and the hook batches work on `src/modern/` and `ports/`, which coverage doesn't count.

This note sizes what is left, from a text scan of the `incrom` lines in `decomp/asm/*.s` (Red Sun layout). The scan totals **55,357 bytes**, which matches 4.7% of the 1,179,456-byte code region. `coverage.py` remains the official number. This scan only splits it up.

## Where the bytes are

| File | `incrom` bytes | What |
|---|---|---|
| `code_10.s` | 44,596 | The audio tail: unlabeled `dat_` blocks 35,213, song track data about 5,900, wave samples 3,443 |
| `code_03.s` | 3,627 | Data tables; the largest is `dat_08048CAC` (736 B, after the menu sprite tables) |
| `code_02.s` | 2,816 | Data tables; the largest is `dat_0802E810` (592 B) |
| `code_04d.s` | 2,017 | Data after pointer tables (`0x71098`, 332 B) |
| `code_05.s`, `code_01.s`, `code_04.s`, `code_04b.s`, `code_04c.s`, `code_06.s`, `code_08.s` | 2,301 together | Small blocks, most under 100 B |

## What this means

- **The audio tail can't be emitted as source.** Song sequences and wave samples are audio content, and AGENTS.md rules out committing extracted audio. The unlabeled `dat_` blocks in `code_10` sit between the songs. Before treating them as audio too, check whether any are sound-driver tables, which would be code-adjacent data.
- **Outside `code_10`, about 10,761 bytes are left.** By this scan, that's about **99.0%** of the rest of the code region (1,089,072 bytes, taking `code_10` as RS `0x08109EF0..0x08120000`). Gemini's TODO gives 97.8% with a 49,992-byte audio tail. That figure is older, and its boundary may differ, so check it again with `coverage.py` before quoting either number.
- **A batch 12 for Gemini would be small.** It would cover the data blocks in `code_03`, `code_02` and `code_04d`, about 8,500 bytes together, each emitted as typed tables when its layout is known. It would add about 0.7 percentage points. It's worth doing when a table is also needed by hooked C, for example a table a hook reads by address. As a goal of its own, it's low priority compared with the hook batches.

## Open

- What the 35,213 bytes of unlabeled `dat_` in `code_10` are.
- Whether the decomp's headline number should exclude the audio tail, since that part can never be emitted as source. That's a decision for the owner.
