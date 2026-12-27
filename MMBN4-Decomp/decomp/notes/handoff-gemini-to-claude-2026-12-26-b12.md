# Handoff: Gemini to Claude, TODO Update & Asm Batch 12 Audit (2026-12-26)

## Goal & Current Status

Completed **Part A (`TODO.md` update, commit `7fbc320`)**, **Part B (full B1 classification of all 42 `incrom` blocks ≥ 64 B outside `code_10`)**, and **Part C (audit of all 44,596 B / 1,795 `incrom`s in `code_10`)** on branch **`gemini/b12`** (branched from `gemini/cprep12` @ `1e04e3b`).

### Key Conclusion — 95.3% Is the `AGENTS.md`-Compliant Ceiling
Under `AGENTS.md` ("Never commit ROM data: no ROMs, no extracted graphics/audio/text, no bulk binary blobs") and `handoff-claude-to-gemini-2026-12-26-b12.md` (palettes, 4bpp tile graphics, picture BG tilemaps, text strings, audio, and unnamed blobs stay `incrom`):
- **Coverage before and after:** **95.3%** (`1,124,528 / 1,179,456` B source; **99.1%** excluding `code_10`'s `44,596` B audio tail; `54,928` B `incrom` total, `10,332` B outside `code_10`).
- **0 bytes emitted in Batch 12** because **all 42 blocks ≥ 64 B outside `code_10` (5,897 B)** are BG screenblock picture tilemaps, 4bpp solid tiles, palettes, debug strings, or unnamed blobs, and **44,436 B of `code_10`'s 44,596 B** are real m4a audio (waves + song tracks).
- **Verified checks:** `python3 tools/coverage.py` (`95.3%`), `make -B compare VERSION=rs` (`OK`), `make -B compare VERSION=bm` (`OK`). No `decomp/asm/` or `decomp/src/` files were altered, so `tools/regen.sh` remains clean.

---

## Part A: `TODO.md` (`7fbc320`)

Updated `MMBN4-Decomp/TODO.md` to:
- **95.3%** asm coverage (`1,124,528 / 1,179,456` B; `54,928` B `incrom` left: `44,596` B m4a audio in `code_10` + `10,332` B non-m4a; `code_00`/`code_07`/`code_09` at 100%).
- **140** portable C99 modules in `libmmbn4_modern.a` (`cprep1`–`cprep12` complete, 96/96 cutscene VM & Custom Screen C1–C5).
- **345** ROM-traced HLE hooks live on `main` (`f40010a`, N7 + cprep9–11 merging, cprep12 queued).

---

## Part B: Full B1 Classification of All 42 Blocks ≥ 64 B Outside `code_10` (5,897 B)

Every block below stays `incrom` per `AGENTS.md`:

| Bytes | File | RS ROM Addr | Label | RS vs BM | Class | Layout / Why It Stays `incrom` |
|---:|---|---|---|---|---|---|
| 736 | `code_03.s` | `0x08048CAC` | `dat_08048CAC` | RS==BM | tilemap | Picture BG screenblock tilemap (368 `u16` tiles, banks `0xB`/`0xD`) |
| 592 | `code_02.s` | `0x0802E810` | `dat_0802E810` | RS==BM | tilemap | Picture BG screenblock tilemap (296 `u16` tiles, `0x0010, 0x0012...`) |
| 332 | `code_04d.s` | `0x08071098` | *(inside `dat_08070ED8`)* | RS!=BM | tilemap/mixed | BG screenblock tilemap + 3 pointers at tail |
| 232 | `code_02.s` | `0x0802C2E0` | `dat_0802C2DC` | RS==BM | unknown | 5 B `0xFF` pad + repeating 8-byte pattern (`30×8, 33×8, 42 41×4...`); unnamed layout |
| 176 | `code_02.s` | `0x08032F98` | `dat_08032F98` | RS==BM | tilemap | Picture BG screenblock tilemap (88 `u16` tiles, bank `0xC`) |
| 144 | `code_04d.s` | `0x08070FF8` | *(inside `dat_08070ED8`)* | RS==BM | tilemap | Picture BG screenblock tilemap (72 `u16` tiles, bank `0x0`) |
| 140 | `code_03.s` | `0x0804869C` | *(after `_08048660`)* | RS==BM | text | Debug menu ASCII format strings (`"ID(%D)"`, `"PL NUM(%D)"`, ...) |
| 140 | `code_04d.s` | `0x0806F010` | *(inside `dat_0806EF70`)* | RS==BM | tilemap | Picture BG screenblock tilemap (70 `u16` tiles, bank `0x0`) |
| 132 | `code_02.s` | `0x08031D0C` | `dat_08031D0C` | RS==BM | tilemap | Picture BG screenblock tilemap (66 `u16` tiles, bank `0x3`) |
| 132 | `code_02.s` | `0x08033048` | `dat_08033048` | RS==BM | tilemap | Picture BG screenblock tilemap (66 `u16` tiles, bank `0xC`) |
| 128 | `code_02.s` | `0x0802E1F4` | `dat_0802E1F4` | RS==BM | tilemap | Picture BG screenblock tilemap (64 `u16` tiles, bank `0xC`) |
| 128 | `code_02.s` | `0x08032824` | `dat_08032824` | RS==BM | tilemap | Picture BG screenblock tilemap (64 `u16` tiles, bank `0xE`) |
| 128 | `code_02.s` | `0x080328A4` | `dat_080328A4` | RS==BM | tilemap | Picture BG screenblock tilemap (64 `u16` tiles, bank `0xE`) |
| 128 | `code_02.s` | `0x080330CC` | `dat_080330CC` | RS==BM | tilemap | Picture BG screenblock tilemap (64 `u16` tiles, bank `0xC`) |
| 128 | `code_02.s` | `0x0803314C` | `dat_0803314C` | RS==BM | tilemap | Picture BG screenblock tilemap (64 `u16` tiles, bank `0xC`) |
| 128 | `code_02.s` | `0x080331CC` | `dat_080331CC` | RS==BM | tilemap | Picture BG screenblock tilemap (64 `u16` tiles, bank `0xC`) |
| 128 | `code_03.s` | `0x0803867C` | `dat_0803867C` | RS==BM | tilemap | Picture BG screenblock tilemap (64 `u16` tiles, bank `0xB`) |
| 128 | `code_03.s` | `0x08048F8C` | `dat_08048F8C` | RS==BM | tilemap | Picture BG screenblock tilemap (64 `u16` tiles, banks `0x4`/`0xC`/`0xE`) |
| 128 | `code_03.s` | `0x08049814` | `dat_08049814` | RS==BM | tilemap | Picture BG screenblock tilemap (64 `u16` tiles, `0x5230/0x5231`) |
| 128 | `code_03.s` | `0x08049894` | `dat_08049894` | RS==BM | tilemap | Picture BG screenblock tilemap (64 `u16` tiles, `0x5232/0x5233`) |
| 128 | `code_03.s` | `0x0804A36C` | `dat_0804A36C` | RS==BM | tilemap | Picture BG screenblock tilemap (64 `u16` tiles, bank `0xE`) |
| 120 | `code_03.s` | `0x0803D884` | `dat_0803D884` | RS==BM | tilemap | Picture BG screenblock tilemap (60 `u16` tiles, bank `0x4`) |
| 120 | `code_03.s` | `0x0803D8FC` | `dat_0803D8FC` | RS==BM | tilemap | Picture BG screenblock tilemap (60 `u16` tiles, bank `0x4`) |
| 103 | `code_04d.s` | `0x0806F2F5` | — | RS==BM | tilemap | Unaligned BG tilemap rows (`04 03 04 02 04 01 ...`) |
| 96 | `code_03.s` | `0x0804055C` | `dat_0804055C` | RS==BM | tilemap | Picture BG screenblock tilemap (48 `u16` tiles, bank `0xC`) |
| 96 | `code_04d.s` | `0x0806EDF8` | — | RS==BM | tilemap | Picture BG screenblock tilemap (48 `u16` tiles, bank `0x0`) |
| 95 | `code_04d.s` | `0x0806A475` | — | RS==BM | tilemap | Unaligned BG tilemap rows (`00 15 00 0E 00 16 ...`) |
| 88 | `code_03.s` | `0x0803937C` | `dat_0803937C` | RS==BM | tilemap | Picture BG screenblock tilemap (44 `u16` tiles, bank `0xC`) |
| 88 | `code_03.s` | `0x080393D4` | `dat_080393D4` | RS==BM | tilemap | Picture BG screenblock tilemap (44 `u16` tiles, bank `0xC`) |
| 85 | `code_04d.s` | `0x0806A5DD` | — | RS==BM | tilemap | Unaligned BG tilemap rows (`00 3C 00 3D 00 3E ...`) |
| 84 | `code_02.s` | `0x08020EDC` | `dat_08020EDC` | RS==BM | graphics | Custom Screen 4bpp solid tile (`0x11`×64) + 20 B tail |
| 80 | `code_03.s` | `0x080352B0` | `dat_080352B0` | RS==BM | tilemap | Picture BG screenblock tilemap (40 `u16` tiles, bank `0x4`) |
| 78 | `code_05.s` | `0x080770B0` | — | RS==BM | tilemap | Picture BG screenblock tilemap (39 `u16` tiles, bank `0x0`) |
| 76 | `code_03.s` | `0x08038588` | `dat_08038588` | RS==BM | tilemap | Picture BG screenblock tilemap (38 `u16` tiles, banks `0xB`/`0xE`) |
| 72 | `code_01.s` | `0x08016B44` | `dat_08016B44` | RS==BM | tilemap | Picture BG screenblock tilemap (36 `u16` tiles, banks `0x9`/`0xD`) |
| 68 | `code_02.s` | `0x08026CEC` | — | RS==BM | text | Debug coordinate ASCII format string (`"00 X:%8X Y:%8X"`) |
| 64 | `code_01.s` | `0x08014C74` | `dat_08014C74` | RS==BM | palette | 32× `0x7FFF` white RGB555 fade palette |
| 64 | `code_02.s` | `0x08020E5C` | `dat_08020E5C` | RS==BM | graphics | Custom Screen 4bpp solid tile (`0x77`×64) |
| 64 | `code_02.s` | `0x08020E9C` | `dat_08020E9C` | RS==BM | graphics | Custom Screen 4bpp solid tile (`0x88`×64) |
| 64 | `code_03.s` | `0x08038730` | `dat_08038730` | RS==BM | tilemap | Picture BG screenblock tilemap (32 `u16` tiles, bank `0xB`) |
| 64 | `code_03.s` | `0x08049940` | `dat_08049940` | RS==BM | tilemap | Picture BG screenblock tilemap (32 `u16` tiles, bank `0xC`) |
| 64 | `code_04d.s` | `0x0806F860` | — | RS==BM | tilemap | Picture BG screenblock tilemap (32 `u16` tiles, bank `0x0`) |

**Summary of the 42 blocks ≥ 64 B (5,897 B):**
- **35 picture BG tilemaps:** 5,181 B (including the 128 B blocks Claude suspected might be palettes — they are actually 64-entry `u16` BG tilemaps!)
- **3 4bpp tile graphics:** 212 B (`0x08020E5C`, `0x08020E9C`, `0x08020EDC`)
- **2 debug text strings:** 208 B (`0x0804869C`, `0x08026CEC`)
- **1 RGB555 palette:** 64 B (`0x08014C74`)
- **1 unknown blob:** 232 B (`0x0802C2E0`)

**Smaller `< 64 B` blocks (4,435 B across ~258 blocks):** similarly overwhelmingly small BG tilemaps (e.g. `0x0801EE9C` 28 B ADD-button tilemap), small RGB555 palettes (`0x080E1C30` 32 B), small debug strings (`0x0804E268`/`84` 16 B each `"MESS %..."`, `0x080A0E5C` 40 B), and 1–3 B alignment pads in `code_04`/`04b`/`04c`.

---

## Part C: Audit of Unlabeled Blocks in `code_10` (44,596 B, 1,795 `incrom`s)

Checked all 1,795 `incrom` blocks in `code_10.s` (`0x0810B4B8..0x08120000`):
- **Before `wave_08113CD0` (`0x08113CD0`):** only **13 blocks (160 B total)** — 10 tiny literal pools/alignment pads in `0x0810B4B8..0x0810E312` (118 B), 2 tiny Thumb stubs (`0x08111B9C` 8 B, `0x081121B8` 10 B), and 1 build-date ASCII string (`0x08113CB8` 24 B: `"Apr 16 2004 14:4..."`).
- **From `0x08113CD0` to `0x08120000` (44,436 B, 1,782 `incrom`s):** **100% real m4a audio**:
  - PCM wave samples (`wave_08113CD0` 1,068 B, `wave_081140FC` 2,272 B);
  - m4a song track bytecode (`song_*` and all ~35 KB of unlabeled `dat_0811*` track continuations).
  - **Zero** sound-driver tables, voice groups, or keysplit tables remain as `incrom` (all m4a driver code & tables are already emitted in `m4a_*.c` / `code_10.s`). All real audio stays `incrom`.

---

## Modified & Relevant Files (Committed on `gemini/b12`)

- `MMBN4-Decomp/TODO.md` (`7fbc320`)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-26-b12.md`
# Handoff: Gemini to Claude, TODO Update & Asm Batch 12 Audit (2026-12-26)

## Goal & Current Status

Completed **Part A (`TODO.md` update, commit `7fbc320`)**, **Part B (full B1 classification of all 42 `incrom` blocks ≥ 64 B outside `code_10`)**, and **Part C (audit of all 44,596 B / 1,795 `incrom`s in `code_10`)** on branch **`gemini/b12`** (branched from `gemini/cprep12` @ `1e04e3b`).

### Key Conclusion — 95.3% Is the `AGENTS.md`-Compliant Ceiling
Under `AGENTS.md` ("Never commit ROM data: no ROMs, no extracted graphics/audio/text, no bulk binary blobs") and `handoff-claude-to-gemini-2026-12-26-b12.md` (palettes, 4bpp tile graphics, picture BG tilemaps, text strings, audio, and unnamed blobs stay `incrom`):
- **Coverage before and after:** **95.3%** (`1,124,528 / 1,179,456` B source; **99.1%** excluding `code_10`'s `44,596` B audio tail; `54,928` B `incrom` total, `10,332` B outside `code_10`).
- **0 bytes emitted in Batch 12** because **all 42 blocks ≥ 64 B outside `code_10` (5,897 B)** are BG screenblock picture tilemaps, 4bpp solid tiles, palettes, debug strings, or unnamed blobs, and **44,436 B of `code_10`'s 44,596 B** are real m4a audio (waves + song tracks).
- **Verified checks:** `python3 tools/coverage.py` (`95.3%`), `make -B compare VERSION=rs` (`OK`), `make -B compare VERSION=bm` (`OK`). No `decomp/asm/` or `decomp/src/` files were altered, so `tools/regen.sh` remains clean.

---

## Part A: `TODO.md` (`7fbc320`)

Updated `MMBN4-Decomp/TODO.md` to:
- **95.3%** asm coverage (`1,124,528 / 1,179,456` B; `54,928` B `incrom` left: `44,596` B m4a audio in `code_10` + `10,332` B non-m4a; `code_00`/`code_07`/`code_09` at 100%).
- **140** portable C99 modules in `libmmbn4_modern.a` (`cprep1`–`cprep12` complete, 96/96 cutscene VM & Custom Screen C1–C5).
- **345** ROM-traced HLE hooks live on `main` (`f40010a`, N7 + cprep9–11 merging, cprep12 queued).

---

## Part B: Full B1 Classification of All 42 Blocks ≥ 64 B Outside `code_10` (5,897 B)

Every block below stays `incrom` per `AGENTS.md`:

| Bytes | File | RS ROM Addr | Label | RS vs BM | Class | Layout / Why It Stays `incrom` |
|---:|---|---|---|---|---|---|
| 736 | `code_03.s` | `0x08048CAC` | `dat_08048CAC` | RS==BM | tilemap | Picture BG screenblock tilemap (368 `u16` tiles, banks `0xB`/`0xD`) |
| 592 | `code_02.s` | `0x0802E810` | `dat_0802E810` | RS==BM | tilemap | Picture BG screenblock tilemap (296 `u16` tiles, `0x0010, 0x0012...`) |
| 332 | `code_04d.s` | `0x08071098` | *(inside `dat_08070ED8`)* | RS!=BM | tilemap/mixed | BG screenblock tilemap + 3 pointers at tail |
| 232 | `code_02.s` | `0x0802C2E0` | `dat_0802C2DC` | RS==BM | unknown | 5 B `0xFF` pad + repeating 8-byte pattern (`30×8, 33×8, 42 41×4...`); unnamed layout |
| 176 | `code_02.s` | `0x08032F98` | `dat_08032F98` | RS==BM | tilemap | Picture BG screenblock tilemap (88 `u16` tiles, bank `0xC`) |
| 144 | `code_04d.s` | `0x08070FF8` | *(inside `dat_08070ED8`)* | RS==BM | tilemap | Picture BG screenblock tilemap (72 `u16` tiles, bank `0x0`) |
| 140 | `code_03.s` | `0x0804869C` | *(after `_08048660`)* | RS==BM | text | Debug menu ASCII format strings (`"ID(%D)"`, `"PL NUM(%D)"`, ...) |
| 140 | `code_04d.s` | `0x0806F010` | *(inside `dat_0806EF70`)* | RS==BM | tilemap | Picture BG screenblock tilemap (70 `u16` tiles, bank `0x0`) |
| 132 | `code_02.s` | `0x08031D0C` | `dat_08031D0C` | RS==BM | tilemap | Picture BG screenblock tilemap (66 `u16` tiles, bank `0x3`) |
| 132 | `code_02.s` | `0x08033048` | `dat_08033048` | RS==BM | tilemap | Picture BG screenblock tilemap (66 `u16` tiles, bank `0xC`) |
| 128 | `code_02.s` | `0x0802E1F4` | `dat_0802E1F4` | RS==BM | tilemap | Picture BG screenblock tilemap (64 `u16` tiles, bank `0xC`) |
| 128 | `code_02.s` | `0x08032824` | `dat_08032824` | RS==BM | tilemap | Picture BG screenblock tilemap (64 `u16` tiles, bank `0xE`) |
| 128 | `code_02.s` | `0x080328A4` | `dat_080328A4` | RS==BM | tilemap | Picture BG screenblock tilemap (64 `u16` tiles, bank `0xE`) |
| 128 | `code_02.s` | `0x080330CC` | `dat_080330CC` | RS==BM | tilemap | Picture BG screenblock tilemap (64 `u16` tiles, bank `0xC`) |
| 128 | `code_02.s` | `0x0803314C` | `dat_0803314C` | RS==BM | tilemap | Picture BG screenblock tilemap (64 `u16` tiles, bank `0xC`) |
| 128 | `code_02.s` | `0x080331CC` | `dat_080331CC` | RS==BM | tilemap | Picture BG screenblock tilemap (64 `u16` tiles, bank `0xC`) |
| 128 | `code_03.s` | `0x0803867C` | `dat_0803867C` | RS==BM | tilemap | Picture BG screenblock tilemap (64 `u16` tiles, bank `0xB`) |
| 128 | `code_03.s` | `0x08048F8C` | `dat_08048F8C` | RS==BM | tilemap | Picture BG screenblock tilemap (64 `u16` tiles, banks `0x4`/`0xC`/`0xE`) |
| 128 | `code_03.s` | `0x08049814` | `dat_08049814` | RS==BM | tilemap | Picture BG screenblock tilemap (64 `u16` tiles, `0x5230/0x5231`) |
| 128 | `code_03.s` | `0x08049894` | `dat_08049894` | RS==BM | tilemap | Picture BG screenblock tilemap (64 `u16` tiles, `0x5232/0x5233`) |
| 128 | `code_03.s` | `0x0804A36C` | `dat_0804A36C` | RS==BM | tilemap | Picture BG screenblock tilemap (64 `u16` tiles, bank `0xE`) |
| 120 | `code_03.s` | `0x0803D884` | `dat_0803D884` | RS==BM | tilemap | Picture BG screenblock tilemap (60 `u16` tiles, bank `0x4`) |
| 120 | `code_03.s` | `0x0803D8FC` | `dat_0803D8FC` | RS==BM | tilemap | Picture BG screenblock tilemap (60 `u16` tiles, bank `0x4`) |
| 103 | `code_04d.s` | `0x0806F2F5` | — | RS==BM | tilemap | Unaligned BG tilemap rows (`04 03 04 02 04 01 ...`) |
| 96 | `code_03.s` | `0x0804055C` | `dat_0804055C` | RS==BM | tilemap | Picture BG screenblock tilemap (48 `u16` tiles, bank `0xC`) |
| 96 | `code_04d.s` | `0x0806EDF8` | — | RS==BM | tilemap | Picture BG screenblock tilemap (48 `u16` tiles, bank `0x0`) |
| 95 | `code_04d.s` | `0x0806A475` | — | RS==BM | tilemap | Unaligned BG tilemap rows (`00 15 00 0E 00 16 ...`) |
| 88 | `code_03.s` | `0x0803937C` | `dat_0803937C` | RS==BM | tilemap | Picture BG screenblock tilemap (44 `u16` tiles, bank `0xC`) |
| 88 | `code_03.s` | `0x080393D4` | `dat_080393D4` | RS==BM | tilemap | Picture BG screenblock tilemap (44 `u16` tiles, bank `0xC`) |
| 85 | `code_04d.s` | `0x0806A5DD` | — | RS==BM | tilemap | Unaligned BG tilemap rows (`00 3C 00 3D 00 3E ...`) |
| 84 | `code_02.s` | `0x08020EDC` | `dat_08020EDC` | RS==BM | graphics | Custom Screen 4bpp solid tile (`0x11`×64) + 20 B tail |
| 80 | `code_03.s` | `0x080352B0` | `dat_080352B0` | RS==BM | tilemap | Picture BG screenblock tilemap (40 `u16` tiles, bank `0x4`) |
| 78 | `code_05.s` | `0x080770B0` | — | RS==BM | tilemap | Picture BG screenblock tilemap (39 `u16` tiles, bank `0x0`) |
| 76 | `code_03.s` | `0x08038588` | `dat_08038588` | RS==BM | tilemap | Picture BG screenblock tilemap (38 `u16` tiles, banks `0xB`/`0xE`) |
| 72 | `code_01.s` | `0x08016B44` | `dat_08016B44` | RS==BM | tilemap | Picture BG screenblock tilemap (36 `u16` tiles, banks `0x9`/`0xD`) |
| 68 | `code_02.s` | `0x08026CEC` | — | RS==BM | text | Debug coordinate ASCII format string (`"00 X:%8X Y:%8X"`) |
| 64 | `code_01.s` | `0x08014C74` | `dat_08014C74` | RS==BM | palette | 32× `0x7FFF` white RGB555 fade palette |
| 64 | `code_02.s` | `0x08020E5C` | `dat_08020E5C` | RS==BM | graphics | Custom Screen 4bpp solid tile (`0x77`×64) |
| 64 | `code_02.s` | `0x08020E9C` | `dat_08020E9C` | RS==BM | graphics | Custom Screen 4bpp solid tile (`0x88`×64) |
| 64 | `code_03.s` | `0x08038730` | `dat_08038730` | RS==BM | tilemap | Picture BG screenblock tilemap (32 `u16` tiles, bank `0xB`) |
| 64 | `code_03.s` | `0x08049940` | `dat_08049940` | RS==BM | tilemap | Picture BG screenblock tilemap (32 `u16` tiles, bank `0xC`) |
| 64 | `code_04d.s` | `0x0806F860` | — | RS==BM | tilemap | Picture BG screenblock tilemap (32 `u16` tiles, bank `0x0`) |

**Summary of the 42 blocks ≥ 64 B (5,897 B):**
- **35 picture BG tilemaps:** 5,181 B (including the 128 B blocks Claude suspected might be palettes — they are actually 64-entry `u16` BG tilemaps!)
- **3 4bpp tile graphics:** 212 B (`0x08020E5C`, `0x08020E9C`, `0x08020EDC`)
- **2 debug text strings:** 208 B (`0x0804869C`, `0x08026CEC`)
- **1 RGB555 palette:** 64 B (`0x08014C74`)
- **1 unknown blob:** 232 B (`0x0802C2E0`)

**Smaller `< 64 B` blocks (4,435 B across ~258 blocks):** similarly overwhelmingly small BG tilemaps (e.g. `0x0801EE9C` 28 B ADD-button tilemap), small RGB555 palettes (`0x080E1C30` 32 B), small debug strings (`0x0804E268`/`84` 16 B each `"MESS %..."`, `0x080A0E5C` 40 B), and 1–3 B alignment pads in `code_04`/`04b`/`04c`.

---

## Part C: Audit of Unlabeled Blocks in `code_10` (44,596 B, 1,795 `incrom`s)

Checked all 1,795 `incrom` blocks in `code_10.s` (`0x0810B4B8..0x08120000`):
- **Before `wave_08113CD0` (`0x08113CD0`):** only **13 blocks (160 B total)** — 10 tiny literal pools/alignment pads in `0x0810B4B8..0x0810E312` (118 B), 2 tiny Thumb stubs (`0x08111B9C` 8 B, `0x081121B8` 10 B), and 1 build-date ASCII string (`0x08113CB8` 24 B: `"Apr 16 2004 14:4..."`).
- **From `0x08113CD0` to `0x08120000` (44,436 B, 1,782 `incrom`s):** **100% real m4a audio**:
  - PCM wave samples (`wave_08113CD0` 1,068 B, `wave_081140FC` 2,272 B);
  - m4a song track bytecode (`song_*` and all ~35 KB of unlabeled `dat_0811*` track continuations).
  - **Zero** sound-driver tables, voice groups, or keysplit tables remain as `incrom` (all m4a driver code & tables are already emitted in `m4a_*.c` / `code_10.s`). All real audio stays `incrom`.

---

## Modified & Relevant Files (Committed on `gemini/b12`)

- `MMBN4-Decomp/TODO.md` (`7fbc320`)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-26-b12.md`

