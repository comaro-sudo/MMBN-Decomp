# Handoff: Gemini to Claude — `cov100-a` (Phases 1–3, 2026-12-28)

## Goal & Current Status
Completed **Phases 1–3** of the coverage-to-100% plan (`plan/decomp/10-coverage-100.md`) on branch **`gemini/cov100-a`** (branched from `origin/main` @ `82dfa08`).

- **Phase 1 (Inventory):** Classified all **2,037 RS `incrom` blocks (54,928 B)** and **2,033 BM `incrom` blocks (54,918 B)** into `decomp/assets/manifest.toml` (2,078 entries: names, addresses, `bm_offset`, sizes, kinds, optional `version` — **zero ROM bytes**). Full breakdown and complete `unknown` list in `decomp/notes/cov100-inventory.md`.
- **Phase 2 (Plain data):** **0 bytes** emitted as `table`. Consistent with Batch 12 (`gemini/b12`) and the strict no-unstructured-`.byte`-dump rule, all remaining non-audio blocks >= 64 B are graphics/tilemaps/palettes/text or the 232 B unknown blob at `0x0802C2E0`, and the `< 64 B` unknowns are small pads/fragments.
- **Phase 3 (Extract pipeline + 3-column coverage):**
  - Extended **`mmbn-assets`** (`tools/rust/mmbn-assets/src/main.rs`) with `extract <baserom.gba> <manifest.toml> <out_dir> --version rs|bm` and synthetic `cargo test` round-trip unit tests for all 4 implemented kinds: **`bg_tilemap`**, **`tiles_4bpp`**, **`palette`**, and **`text`** (plus raw/deferred handling for `m4a_*` and `unknown`, not counted as covered). Every implemented asset decodes to a typed `.src` file under `build/<ver>/assets/`, re-encodes to `.bin`, and **fails the build if `encode(decode(x)) != x`**.
  - Wired **`decomp/Makefile`**: builds `mmbn-assets` on demand, extracts into `build/<ver>/assets/` before `as`, and adds `-I $(BUILD)/assets` to `ASFLAGS`.
  - Added **`mmbn-emit emit_assets`** (and Python fallback `tools/emit_assets.py`) and wired it into **`tools/regen.sh`** so regenerating from the ROMs reproduces all `.incbin` asset lines.
  - Converted all **125 shared typed assets (8,563 B)** across `code_01`, `code_02`, `code_03`, `code_04d`, `code_05`, `code_06`, `code_08`, and `code_10` from `incrom` to `.incbin "<name>.bin"   @ asset <kind> 0x<size>`.
  - Updated both **`mmbn-emit coverage`** and **`tools/coverage.py`** to report three columns (`source` / `extracted` / `opaque`) with byte-identical output.

## Inventory Summary (RS Layout, 54,928 B)
| Kind | Blocks | Bytes | Round-Trip in `cov100-a`? |
|---|---:|---:|---|
| `m4a_song` | 149 | 5,792 | Deferred (Phase 4) |
| `m4a_track` | 1,619 | 35,201 | Deferred (Phase 4) |
| `m4a_wave` | 14 | 3,443 | Deferred (Phase 4) |
| `bg_tilemap` | 110 | 7,270 | **Yes (110/110 extracted)** |
| `tiles_4bpp` | 3 | 212 | **Yes (3/3 extracted)** |
| `palette` | 2 | 96 | **Yes (2/2 extracted)** |
| `text` | 10 | 985 | **Yes (10/10 extracted)** |
| `unknown` | 130 | 1,929 | Deferred (Phase 6; listed in `cov100-inventory.md`) |
| **TOTAL** | **2,037** | **54,928** | **125 blocks / 8,563 B extracted** |

## Coverage Numbers (Verified: `mmbn-emit coverage` == `tools/coverage.py`)
| Version | Total | Source | Extracted | Opaque | Covered % |
|---|---:|---:|---:|---:|---:|
| **RS** | 1,179,456 | 1,124,528 | 8,563 | 46,365 | **96.1%** (`99.8%` excl. `code_10` audio) |
| **BM** | 1,179,476 | 1,124,558 | 8,563 | 46,355 | **96.1%** (`99.8%` excl. `code_10` audio) |

- `code_08` is now **100.0% (0 opaque)** in both RS and BM; `code_01` is **100.0% (0 opaque)** in BM (8 B version-specific unknown in RS).

## Verification (All Passing)
- `make clean && make -B compare VERSION=rs` -> `mmbn-assets extract (rs): 125 typed assets (8563 B) round-trip OK; 1912 raw/deferred` -> `build/rs/bn4_rs.gba: OK`
- `make -B compare VERSION=bm` -> `mmbn-assets extract (bm): 125 typed assets (8563 B) round-trip OK; 1908 raw/deferred` -> `build/bm/bn4_bm.gba: OK`
- `make modern-check` -> `OK (165 files)`
- `make modern-test` -> `ALL PASSED`
- `cargo test -p mmbn-assets` -> `6 passed; 0 failed` (synthetic inputs only, no ROM bytes)
- `diff -u <(mmbn-emit coverage rs) <(python3 tools/coverage.py rs)` and BM -> 0 diff
- `tools/regen.sh code_08` -> regenerated `code_08.s`, ran `emit_assets`, both `bn4_rs.gba: OK` and `bn4_bm.gba: OK`
- `git status --short` after clean build: zero untracked extracted files outside `build/`.

## Immediate Next Steps (Phase 4)
- Implement `m4a_wave`, `m4a_song`, and `m4a_track` decode/encode round-trips in `mmbn-assets` (`44,436 B` in `code_10.s`) and convert `code_10.s`'s audio tail to extracted assets.
