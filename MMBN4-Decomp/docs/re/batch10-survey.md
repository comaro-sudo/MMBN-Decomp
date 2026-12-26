# Batch 10 survey: what is left as `incrom` (2026-12-25)

Owner request (2026-12-25): "start the batch 10 survey". Baseline: `main` @ `407f128`, coverage **93.7%** (1,104,697 of 1,179,456 B source, 74,759 B `incrom`). Method and numbers below are **V** (measured on the RS ROM and the committed asm) unless marked **T**.

## 1. Where the bytes are

| Segment | `incrom` B | Note |
|---|---|---|
| `code_10` | 44,596 | m4a song data. Stays `incrom` except its pointers (project rule). **Out of scope.** |
| `code_03` | 7,406 | |
| `code_05` | 6,023 | |
| `code_02` | 3,792 | |
| `code_06` | 3,342 | |
| `code_04d` | 3,302 | |
| `code_04`, `04b`, `04c` | 3,139 | |
| `code_01`, `00`, `07`..`09`, `crt0` | 3,159 | |
| **Outside `code_10`** | **30,163 B in 1,887 spans** | the pool for batch 10 |

By span size (outside `code_10`): 1–7 B: 3,067; 8–31 B: 8,368; 32–127 B: 10,856; 128–511 B: 4,744; 512 B and up: 3,128. 1,651 spans (26,015 B) start at an address the asm already refers to.

## 2. What the bytes are

Each span was classified from its RS bytes, then by the line before it in the asm.

| Class | B | Spans | Verdict |
|---|---|---|---|
| Tilemaps (u16 tile entries, one palette nibble in 80%+ of entries) | 3,770 | | Graphics: **stay `incrom`** |
| Palettes (32-byte multiples, every u16 < 0x8000) | 960 | | Graphics: stay |
| LZ77 blocks (`0x10` header, plausible size) | 728 | 6 | Graphics: stay |
| "ASCII-like" (70%+ printable or zero) | 4,442 | 87 | Mostly **false positives**: zero-filled 20×15 tilemaps (`0x08038B54`, `0x08038DAC`, `0x08039004`, 600 B each) and tilemaps with palette bytes `0x42`. Real text is small: debug-menu records at `0x0804869C` (`{0x14, x, "SIO WAIT\0"}`), which stay `incrom` (text rule) |
| Zero bytes | 1,758 | 702 | **672 spans (1,355 B) are alignment padding**: 1–3 zero bytes ending on a 4-byte boundary right after a variable-length script (npc 302, cutscene 175, camera 82, map 68). The other 30 (403 B) are zero-filled table rows |
| 0xFF bytes | 97 | 16 | Small terminators/fill |
| Tiny (under 8 B, not zero) | 1,585 | 375 | Mostly after pointer tables (233) and scripts (105): table tails and script ends |
| Mostly pointers (aligned words, half or more ROM/EWRAM/IWRAM pointers) | 904 | 85 | Pointer tables the generic emitter skipped |
| Other, after a **cutscene script** | 3,102 | 91 | Script remnants (section 3) |
| Other, after a **map script** | 1,984 | 74 | Script remnants |
| Other, after an **npc script** | 1,271 | 55 | Script remnants |
| Other, after a **camera script** | 296 | 11 | Script remnants |
| Other, after a **pointer table** | 1,646 | 25 | Table tails / the tables the pointers lead to |
| Other, at a **`dat_` label** (code refers to it) | 6,061 | 208 | Mixed: many are tilemaps the 80% test missed (`02 b0`, `1a b0`, `12 cc` rows) and OAM attribute rows (`0x081079E4`, `0x0810798C`, the b8-12 kind: graphics, stay); the rest are real tables |
| Other, after a local label / other | 1,295 | 66 | Unclassified |
| Other small contexts (jack-in rows, warps, tile-anim, map-init) | 264 | 10 | Tails of the b9 families |

So about 9–10 KB of the 30 KB is graphics or text and must stay. **About 15–20 KB is legitimately decodable, at most.**

## 3. Why scripts were left behind (samples)

- **NPC scripts stop too early.** The decoder ends a script at `npc_call dat_080A8EE8`, but the bytes after it continue the script: many remnants start with the same ops, `08 1F 27 18 ..` / `09 1F 27 18 ..` (e.g. `0x08078666`, `0x080780C4`, `0x08080BD9`). **T:** `npc_call` returns, so it is not a terminator.
- **Map scripts use opcodes the decoder lacks.** Remnants start with `1C FF 53 11 ..`, `1D FF 53 11 ..`, `05 FF ..` and `04 xx` pairs (e.g. `0x080701F2`, `0x0806373E`, `0x0806F2F5`).
- **Bogus decodes hide scripts.** In `code_06` around `0x0809E830`, NPC/cutscene bytes were decoded as `anim_frame 0x8A00C414, dat_080000FF` and similar. Replacing those is a correctness fix as well as coverage.
- **Cutscene blocks end mid-stream** after `csc_jump` / `csc_end` with more script after them (`0x0808AFC8` +236, `0x0808339C` +201).

Those three decoders (`emit_npc_scripts`, `emit_map_scripts`, `emit_cutscene_scripts`) exist in Python **and** in Rust (`mmbn-emit`, default in `regen.sh`): an opcode fix must land in both and keep their outputs identical.

## 4. Proposed batch 10 tasks

| Task | Scope | Estimate | Notes |
|---|---|---|---|
| **b10-1 Alignment padding** | The 672 zero spans of 1–3 B ending 4-aligned after a script | **+1.36 KB**. **Done 2026-12-25** (`f3053f4`, `tools/emit_b10_01.py`): 620 lines, **+1,266 B, 93.8%**; the other 52 are inside version blocks or not zero in both ROMs | One small emitter: `.fill n, 1, 0   @ align 4` (the convention the camera-script blocks use). Assert zero bytes, 4-aligned end, a script header right before |
| **b10-2 NPC scripts past `npc_call`** | npc remnants (1.3 KB) plus the npc share of the tiny spans | +1–2 KB **T** | **Done 2026-12-25** (`86fe80d`): **+1,333 B** RS (+410 B BM copies). `npc_call`/`npc_call_ex` return (address saved at obj+0x8C, `npc_ret` op 0x3A); swallowed call targets moved back out of the next ptr table. One-off tool, shared decoders unchanged; 137 B skipped (not NPC script) |
| **b10-3 Map-script opcodes** | Ops `0x1C`, `0x1D`, `0x53`?, `0x05`, `0x04` (from the remnants); 2.0 KB | +1–2 KB **T** | **Done 2026-12-25** (`86fe80d`): **+2,267 B**. **Correction:** no ops were missing; the remnants were map-init heads nothing seeded (map op 0x3F, WriteChipKey, differs RS/BM), plus jack-in rows 0x90-0x94, map music bytes, story-data tables, tile-anim descriptors and lists, warps. 923 B of tile-composition lists left as tilemaps |
| **b10-4 Cutscene/camera tails and bogus `anim_frame` decodes** | 3.4 KB after cutscene/camera scripts; the `code_06` anim_frame block | +1.5–3 KB **T** | **Done 2026-12-25** (`efa50a3`): **+3,871 B**, 130 regions. Much of the "cutscene" remnant was data: warp records, camera chains, pal/tile anims, 11 Thumb callbacks (op 0x47), small tables; NPC scripts with `npc_switch_facing`. Runs **last** in `regen.sh` (it hashes b10-1/b10-5 output). Tilemaps left |
| **b10-5 Pointer tables and table tails** | 0.9 KB "mostly pointers" + 1.6 KB after pointer tables + the 233 tiny tails | +1.5–2 KB **T** | **Done 2026-12-25** (`c71b9a9`): **+3,635 B**, 345 spans. List ends, NPC scripts behind tables (new NPC op 0x3F `npc_switch_facing`), map BG preset bytes, rows behind ptr tables, roam sets. 332 B skipped (debug text, palettes, no reader) |
| **b10-6 Referenced tables** | The non-graphics part of the 6 KB `dat_` group | +1–2 KB **T** | **Done 2026-12-25** (`8fff0a0`): **+3,923 B**, 250 of 369 spans. Panel offset lists, map-object flag records, number tables, menu sprite lists, Chip Trader data, unreached Thumb code. 119 spans left (graphics, text, no reader) |

**Expected:** about +7–11 KB, so **94.3–94.6%**. A ceiling with every decodable byte done is about 95%.

**Result (2026-12-25):** +16,295 B in six tasks, **95.0%** (1,120,955 of 1,179,456 B; 58,501 B `incrom`). The estimate was low because b10-4..6 found much of the "script remnant" and `dat_` groups to be small structured tables. Merge order in `regen.sh`: `... emit_b9_02 emit_b10_02 emit_b10_03 emit_b10_05 emit_b10_06 emit_b10_01 emit_b10_04`.

Left for a later pass (from the agents' reports): bogus `anim_frame`/`anim_hdr` lines over tile-anim descriptors in `code_04d` (correctness, ~0 B); bogus "cutscene script" lines over tilemaps near `0x080770xx`, `0x0807F5xx`, `0x0808242C` (correctness; fixing lowers coverage); bogus `anim_frame` NPC script at `0x08058A34..0x08058A5C`; `0x0805E98C` swallowed call (32 B); `0x08080C10` (2 B); possible `dma_desc` tails at `0x08015AAC`, `0x080166A8`, `0x0802196C`; 3 u32 at `0x0808EC04`. The shared NPC decoders (Python + Rust) still treat `npc_call` as a terminator.

## 5. Rules to keep

- Graphics (tiles, tilemaps, palettes, OAM, LZ77), text and audio stay `incrom`; no unstructured `.byte` dumps.
- Both ROMs byte-identical after each task; a full `regen.sh` reproduces the tree.
- Python and Rust emitters stay identical (`docs/tests/rust-port-r2.md` method).
- Agents in worktrees commit only tools and includes; the main session runs them and commits the asm (the batch-8/9 method, `plan/rust-tools-port.md`).

## 6. How the survey was made

A one-off script (not committed) read every `incrom off, size` line in `decomp/asm/*.s` outside `.if VERSION_BM` blocks, took the bytes from the RS ROM, classified them as in section 2, counted references to each span from `dat_`/`sub_`/`0x08…` tokens in the asm, and grouped the rest by the comment or label before them. Re-run after each task to see what is left.
