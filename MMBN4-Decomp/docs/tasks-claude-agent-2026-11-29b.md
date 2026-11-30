# Tasks for parallel Claude agents, batch 7: decode opaque tables (written by the main Claude session, 2026-11-29)

Goal: raise decomp coverage (now 89.0%) by turning `incrom` blocks that are real **tables** into structured source. Each task is a list of opaque blocks (all `incrom` of 64 B or more outside the audio data and known tilemaps).

## Rules for you

- **Your worktree:** `C:\proyectos\MMBN-wt\<task>` on branch `claude-agent/<task>`. Commit there, staged by explicit path. Don't push or merge.
- **Read first:**
  - `AGENTS.md`;
  - `MMBN4-Decomp/decomp/notes/handoff-2026-11-28-claude-decomp.md` (emitter conventions and the regeneration pipeline);
  - `MMBN4-Decomp/decomp/include/data_macros.inc`;
  - two existing emitters as models: `tools/emit_prop_sprites.py` (a plain incrom table) and `tools/emit_spawn_spots.py` (a table behind a bogus script decode);
  - the `docs/re/*.md` reports.
- **For each block:**
  1. Find its readers (`git grep` the label or address in `decomp/asm`) and work out its layout.
  2. If it is a table with a clear structure, write an emitter.
     - One tool file, `MMBN4-Decomp/decomp/tools/emit_b7_<task>.py`, may cover several blocks.
     - It must assert the exact `incrom` line(s) it replaces and check that the bytes are equal in Red Sun and Blue Moon at the segment delta (`.set SEG_BM_DELTA` at the top of each segment).
     - Pointers must become labels: `dat_XXXXXXXX` with the RS address, as the other emitters do.
     - It must be a no-op when run again.
  3. Put any macros in a new file, `MMBN4-Decomp/decomp/include/b7_<task>.inc`.
     - For testing, add `.include "include/b7_<task>.inc"` at the end of `include/data_macros.inc`, but don't commit that line.
- **Skip what isn't a table:**
  - graphics: tilemaps, tiles, palettes, OAM frames;
  - text and audio;
  - opaque blobs whose structure you can't establish.

  Never dump bytes as plain `.byte` lines without a structure: list the skipped blocks with the reason in your report.
- **Test in your worktree:** run your tool, then
  `wsl.exe -d Ubuntu-24.04 -- bash -lc "cd /mnt/c/proyectos/MMBN-wt/<task>/MMBN4-Decomp/decomp && make -B compare VERSION=rs && make -B compare VERSION=bm"`.
  Both must print `OK`. Then `python tools/coverage.py | grep TOTAL` to see your gain.
- **Commit only:** your tool file(s) and your `include/b7_<task>.inc`. **Never commit `asm/`, `data_macros.inc`, `names.txt` or `regen.sh`.** The main session runs your tool on `main`.
- **Never commit ROM bytes**, saves or build outputs. Don't touch `%APPDATA%\MMBN4Overhaul`.
- **Final message:**
  - the commit id;
  - for each block: decoded (with its layout and meaning, verified or tentative) or skipped (with the reason);
  - the bytes gained;
  - the `names.txt` lines to add (format: `RSADDR BMADDR kind CLAUDE NAME description`);
  - your tool's name for `regen.sh`.

## The tasks

| # | Name | Bytes | Blocks |
|---|---|---|---|
| 1 | `b7-01` | 2960 | `code_00` 0x08001C04 (176 B), `code_00` 0x08002778 (64 B), `code_00` 0x08003444 (96 B), `code_00` 0x0800377C (128 B), `code_00` 0x080061AC (92 B), `code_01` 0x080124E0 (208 B), `code_01` 0x08012618 (72 B), `code_01` 0x08014C74 (64 B), `code_01` 0x08016B44 (72 B), `code_01` 0x08017A84 (64 B), `code_01` 0x08017CC8 (88 B), `code_01` 0x08017D3C (144 B), `code_01` 0x08017DDC (444 B), `code_01` 0x08018560 (128 B), `code_01` 0x08018610 (256 B), `code_01` 0x0801873C (75 B), `code_01` 0x08018787 (150 B), `code_01` 0x0801881D (195 B), `code_01` 0x080188E0 (128 B), `code_01` 0x0801DB1C (164 B), `code_01` 0x0801DD90 (152 B) |
| 2 | `b7-02` | 2898 | `code_01` 0x0801F508 (64 B), `code_01` 0x08020088 (108 B), `code_01` 0x08020B40 (216 B), `code_01` 0x08020CE0 (144 B), `code_01` 0x08020CE0 (140 B), `code_02` 0x08020E5C (64 B), `code_02` 0x08020E9C (64 B), `code_02` 0x08020EDC (84 B), `code_02` 0x080211B0 (256 B), `code_02` 0x08022404 (96 B), `code_02` 0x08022ECA (66 B), `code_02` 0x0802526C (80 B), `code_02` 0x08025B20 (168 B), `code_02` 0x08025BCC (64 B), `code_02` 0x08026CEC (68 B), `code_02` 0x08027378 (68 B), `code_02` 0x0802929C (120 B), `code_02` 0x0802A470 (88 B), `code_02` 0x0802A4EC (84 B), `code_02` 0x0802A5AC (120 B), `code_02` 0x0802A628 (76 B), `code_02` 0x0802A678 (76 B), `code_02` 0x0802A714 (72 B), `code_02` 0x0802C2E0 (232 B), `code_02` 0x0802D35C (88 B), `code_02` 0x0802D3B8 (80 B), `code_02` 0x0802D94C (112 B) |
| 3 | `b7-03` | 2824 | `code_02` 0x0802E1F4 (128 B), `code_02` 0x0802FAC0 (128 B), `code_02` 0x08031D0C (132 B), `code_02` 0x08032824 (128 B), `code_02` 0x080328A4 (128 B), `code_02` 0x08032CDC (152 B), `code_02` 0x08032F98 (176 B), `code_02` 0x08033048 (132 B), `code_02` 0x080330CC (128 B), `code_02` 0x0803314C (128 B), `code_02` 0x080331CC (128 B), `code_02` 0x080349E0 (80 B), `code_03` 0x080352B0 (80 B), `code_03` 0x08036D10 (84 B), `code_03` 0x08036F1C (64 B), `code_03` 0x08038588 (76 B), `code_03` 0x0803867C (128 B), `code_03` 0x08038730 (64 B), `code_03` 0x0803937C (88 B), `code_03` 0x080393D4 (88 B), `code_03` 0x0803BF50 (80 B), `code_03` 0x0803C2F4 (88 B), `code_03` 0x0803D884 (120 B), `code_03` 0x0803D8FC (120 B), `code_03` 0x0804055C (96 B), `code_03` 0x08043834 (80 B) |
| 4 | `b7-04` | 3309 | `code_03` 0x08043884 (64 B), `code_03` 0x0804869C (140 B), `code_03` 0x08048F8C (128 B), `code_03` 0x08049814 (128 B), `code_03` 0x08049894 (128 B), `code_03` 0x08049940 (64 B), `code_03` 0x0804A36C (128 B), `code_04` 0x08053AA0 (92 B), `code_04` 0x08056999 (75 B), `code_04` 0x08056A8D (75 B), `code_04` 0x08058A1F (70 B), `code_04` 0x0805A77C (92 B), `code_04` 0x0805AFC6 (94 B), `code_04` 0x0805AFC6 (94 B), `code_04b` 0x0805CF95 (191 B), `code_04b` 0x0805D07C (104 B), `code_04b` 0x0805D530 (66 B), `code_04b` 0x0805D98D (65 B), `code_04b` 0x0805FFB1 (71 B), `code_04b` 0x08060489 (75 B), `code_04b` 0x08060489 (75 B), `code_04b` 0x08060551 (71 B), `code_04b` 0x08060551 (71 B), `code_04c` 0x0806256C (96 B), `code_04c` 0x08062C50 (124 B), `code_04c` 0x0806373E (93 B), `code_04c` 0x080647B8 (76 B), `code_04d` 0x08067A2C (88 B), `code_04d` 0x0806A475 (95 B), `code_04d` 0x0806A5DD (85 B), `code_04d` 0x0806A645 (491 B) |
| 5 | `b7-05` | 2966 | `code_04d` 0x0806C465 (299 B), `code_04d` 0x0806CE2C (405 B), `code_04d` 0x0806EDF0 (104 B), `code_04d` 0x0806EE59 (279 B), `code_04d` 0x0806F008 (156 B), `code_04d` 0x0806F2F5 (247 B), `code_04d` 0x0806F64A (258 B), `code_04d` 0x0806F860 (64 B), `code_04d` 0x0806F942 (122 B), `code_04d` 0x080701F2 (80 B), `code_04d` 0x08070E88 (80 B), `code_04d` 0x08070FF0 (152 B), `code_04d` 0x08071098 (332 B), `code_05` 0x08072E50 (388 B) |
| 6 | `b7-06` | 2857 | `code_05` 0x08073298 (84 B), `code_05` 0x080732F4 (84 B), `code_05` 0x08073350 (84 B), `code_05` 0x08073D4F (181 B), `code_05` 0x08074385 (81 B), `code_05` 0x080744F3 (71 B), `code_05` 0x080758FC (96 B), `code_05` 0x080770B0 (78 B), `code_05` 0x08079908 (222 B), `code_05` 0x08080E60 (68 B), `code_05` 0x0808329E (94 B), `code_05` 0x0808339C (201 B), `code_05` 0x08085C5B (97 B), `code_05` 0x0808654A (94 B), `code_05` 0x0808812A (86 B), `code_05` 0x080892DE (289 B), `code_05` 0x0808959F (133 B), `code_05` 0x080898E5 (71 B), `code_05` 0x08089CAF (93 B), `code_05` 0x08089F10 (112 B), `code_05` 0x08089F10 (140 B), `code_05` 0x0808AFC8 (244 B), `code_05` 0x0808BCE3 (77 B), `code_05` 0x0808BD33 (77 B) |
| 7 | `b7-07` | 2895 | `code_05` 0x0808C21F (77 B), `code_05` 0x0808C287 (85 B), `code_05` 0x0808D1CC (104 B), `code_05` 0x0808D25D (171 B), `code_05` 0x0808D781 (71 B), `code_05` 0x0809105D (127 B), `code_05` 0x080911E4 (336 B), `code_05` 0x08092EBF (265 B), `code_05` 0x0809337B (65 B), `code_05` 0x080944AC (206 B), `code_06` 0x08094898 (152 B), `code_06` 0x080960E3 (277 B), `code_06` 0x080964DB (89 B), `code_06` 0x08096757 (69 B), `code_06` 0x0809784B (77 B), `code_06` 0x0809789B (85 B), `code_06` 0x080994E1 (109 B), `code_06` 0x08099591 (77 B), `code_06` 0x08099621 (77 B), `code_06` 0x080996E4 (92 B), `code_06` 0x08099758 (64 B), `code_06` 0x080997EA (66 B), `code_06` 0x0809BFBB (77 B), `code_06` 0x0809C00B (77 B) |
| 8 | `b7-08` | 2908 | `code_06` 0x0809C7DF (69 B), `code_06` 0x0809CD0B (121 B), `code_06` 0x0809D2C0 (81 B), `code_06` 0x0809D4CC (80 B), `code_06` 0x0809D6DC (736 B), `code_06` 0x0809E47F (337 B), `code_06` 0x0809E5F8 (256 B), `code_06` 0x0809E718 (203 B), `code_06` 0x0809E830 (216 B), `code_06` 0x0809E9FC (232 B), `code_06` 0x0809EB14 (79 B), `code_06` 0x0809EEB6 (250 B), `code_06` 0x0809EFB0 (248 B) |
| 9 | `b7-09` | 2858 | `code_06` 0x0809F7BC (128 B), `code_06` 0x0809FB9C (192 B), `code_06` 0x080A000C (100 B), `code_06` 0x080A007B (373 B), `code_06` 0x080A01F8 (88 B), `code_06` 0x080A0824 (148 B), `code_06` 0x080A0B04 (72 B), `code_06` 0x080A0E3C (72 B), `code_06` 0x080A19FB (81 B), `code_06` 0x080A20F4 (64 B), `code_06` 0x080A217B (177 B), `code_06` 0x080A2233 (217 B), `code_06` 0x080A2313 (201 B), `code_06` 0x080A2430 (160 B), `code_06` 0x080A2E59 (171 B), `code_06` 0x080A34A0 (72 B), `code_06` 0x080A3A40 (68 B), `code_06` 0x080A58A6 (94 B), `code_06` 0x080A5906 (286 B), `code_06` 0x080A5A26 (94 B) |
| 10 | `b7-10` | 2915 | `code_06` 0x080A5A86 (286 B), `code_06` 0x080A5BA6 (190 B), `code_06` 0x080A69B1 (135 B), `code_06` 0x080A6A63 (181 B), `code_06` 0x080A6BC2 (66 B), `code_06` 0x080A7F99 (75 B), `code_06` 0x080A805F (101 B), `code_06` 0x080A8F4D (99 B), `code_06` 0x080A8FBD (75 B), `code_06` 0x080AE634 (80 B), `code_06` 0x080AE760 (216 B), `code_06` 0x080AF318 (80 B), `code_06` 0x080AF368 (78 B), `code_06` 0x080AF5BC (84 B), `code_06` 0x080AF612 (154 B), `code_06` 0x080AF6CC (84 B), `code_06` 0x080AF727 (265 B), `code_06` 0x080AF832 (212 B), `code_06` 0x080AF939 (145 B), `code_06` 0x080AF9D1 (69 B), `code_06` 0x080AFA32 (132 B), `code_06` 0x080B0172 (108 B) |
| 11 | `b7-11` | 2834 | `code_07` 0x080B0380 (168 B), `code_07` 0x080B0494 (272 B), `code_07` 0x080B84A0 (64 B), `code_07` 0x080CD2A8 (136 B), `code_07` 0x080CD524 (212 B), `code_07` 0x080CE5B0 (304 B), `code_07` 0x080CF3DC (68 B), `code_08` 0x080D31EC (72 B), `code_08` 0x080E0F64 (100 B), `code_08` 0x080E1698 (444 B), `code_08` 0x080E23D8 (64 B), `code_08` 0x080E409C (72 B), `code_08` 0x080E423C (280 B), `code_09` 0x080F3550 (72 B), `code_09` 0x080F5D20 (64 B), `code_09` 0x08103150 (176 B), `code_09` 0x081032DE (96 B), `code_09` 0x0810337A (170 B) |
| 12 | `b7-12` | 1608 | `code_09` 0x081038FC (100 B), `code_09` 0x08104590 (128 B), `code_09` 0x08106718 (104 B), `code_09` 0x081079E4 (72 B), `code_09` 0x08107A94 (64 B), `code_09` 0x08107B04 (104 B), `code_10` 0x0810A838 (92 B), `code_10` 0x0810C10C (128 B), `code_10` 0x0810D084 (288 B), `code_10` 0x0810EB48 (80 B), `code_10` 0x0810ED94 (72 B), `code_10` 0x0810F130 (96 B), `code_10` 0x0810F2C0 (280 B) |
