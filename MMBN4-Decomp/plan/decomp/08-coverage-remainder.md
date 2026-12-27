# What is left of the code region (2026-12-26)

The decomp owns **95.3%** of the code region (`decomp/tools/coverage.py`, batch 11, `09e89a6`). No asm has changed on `main` since then: the cprep rounds and the hook batches work on `src/modern/` and `ports/`, which coverage doesn't count.

This note sizes what is left, from a text scan of the `incrom` lines in `decomp/asm/*.s` (Red Sun layout). The scan totals **55,357 bytes**, which matches 4.7% of the 1,179,456-byte code region. Gemini's count (2026-12-26) is a little lower: **54,928 bytes**, of which 44,596 are m4a audio in `code_10` and about 10,332 are outside it. Its count is probably the more exact one. The cause of the difference isn't checked; a guess is lines the scan counts that coverage doesn't, such as version-specific blocks. `coverage.py` remains the official number. This scan only splits it up.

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
- **Outside `code_10`, about 10,300 to 10,800 bytes are left** (Gemini 10,332, this scan 10,761). That's about **99.0%** of the rest of the code region (1,089,072 bytes, taking `code_10` as RS `0x08109EF0..0x08120000`). Gemini's TODO gives 97.8% with a 49,992-byte audio tail. That figure is older, and its boundary may differ, so check it again with `coverage.py` before quoting either number.
- **Batch 12 found nothing that may be emitted** (Gemini, `gemini/b12` `99fac89`, 2026-12-26). Gemini classified all 42 blocks of 64 bytes or more outside `code_10` (5,897 B):
  - 35 picture BG tilemaps (5,181 B; the 128-byte blocks are 64-entry tilemaps, not palettes)
  - three 4bpp tiles (212 B)
  - two debug strings (208 B)
  - one palette (64 B)
  - one unknown blob (`0x0802C2E0`, 232 B)

  All of it stays `incrom` under AGENTS.md. A first pass had emitted 8,170 B of these as source (96.0%); Gemini reset it before committing or pushing. So **95.3% is the ceiling under the ROM-data rule**, short of the 232-byte unknown blob and the small blocks under 64 B.

## Open

- ~~What the 35,213 bytes of unlabeled `dat_` in `code_10` are.~~ Answered by batch 12: everything from `wave_08113CD0` (`0x08113CD0..0x08120000`, 44,436 B) is m4a audio (PCM waves and song track data), with no sound-driver tables. The 160 B before it are literal pools, padding, two small stubs and the 24-byte build date string.
- ~~Whether the decomp's headline number should exclude the audio tail.~~ **Owner, 2026-12-26: yes.** The headline is **99.1% excluding the m4a audio tail** (44,596 B in `code_10`, which stays `incrom` under AGENTS.md); 95.3% counting it. Docs quote both, headline first.
