# MMBN Rust Tooling Plan — Phase 2 (R5–R10)

*Created: 2026-12-13 (Gemini). Extends the completed R1–R4 Cargo workspace in [`decomp/tools/rust/`](../tools/rust/Cargo.toml) (`mmbn-save`, `mmbn-bps-audit`, `mmbn-contract`, `mmbn-split`, `mmbn-diff`, `mmbn-net` + `mmbn_net.h`) with reusable host tooling for **MMBN4** and the upcoming **BN6 → BN5 → BN3 → BN2 → BN1** decomps.*

---

## Guiding Principles

1. **Game core stays C99 (`libmmbn4_modern.a`, `ports/common/`):** All target console SDKs (New 3DS `devkitARM`, Wii U `devkitPPC`, DSi, GameCube, PSP, Vita) are C/C++-first. Rust is for **host tooling, build/decomp pipelines, patch/asset utilities, and optional PC/modern-platform networking (`mmbn-net`)**.
2. **Byte-identical verification against existing tools:** Every replacement CLI must match the exact output of the Python or third-party tool it replaces before retiring the old script.
3. **Zero ROM data committed:** No ROM bytes, extracted graphics/audio/text, or Capcom assets in any crate or test fixture. Tests use synthetic fixtures or local gitignored ROMs in `roms/`.
4. **Multi-game by design:** Game-specific addresses, shift maps, and charmaps live in TOML/JSON config files (never hardcoded) so the same binaries drive BN4, BN6, BN5, BN3, BN2, and BN1.
5. **Workspace location:** Add R5–R10 crates to `MMBN4-Decomp/decomp/tools/rust/` now; when BN6 work starts, promote the workspace to a shared root `tools/rust/` per [`AGENTS.md`](../../../AGENTS.md) §4.

---

## Completed Baseline (R1–R10)

| Phase | Crate(s) | Role | Status |
|---|---|---|---|
| **R1** | `mmbn-save`, `mmbn-bps-audit` | Save parser/XOR/checksum; BPS copyright/ROM-literal audit | ✅ Done (`d1aa614`) |
| **R2** | `mmbn-contract`, `mmbn-split` | Thumb register & CPSR Z-flag contract extractor; ROM segment splitter (byte-identical to `split.py`) | ✅ Done (`b71d6ec`) |
| **R3** | `mmbn-diff` | Frame-level EWRAM/IWRAM/VRAM/OAM/PRAM diff engine for Phase C-1 HLE testing | ✅ Done (`ad6d021`) |
| **R4** | `mmbn-net` (`mmbn_net.h`) | Rollback NetBattle C-ABI staticlib (`staticlib` + `rlib`) | ✅ Done (`ad6d021`) |
| **R5** | `mmbn-analyze` | Unified `coverage`, `gaps`, `vdiff`, `survey` CLI (`coverage` exact match with `coverage.py`) | ✅ Done (`2c7c6a5`) |
| **R6** | `mmbn-disasm` | Pure-Rust ARMv4T Thumb-1 decoder (all 19 formats) & RS/BM `.if VERSION_BM` merger | ✅ Done (`4a47e97`) |
| **R7** | `mmbn-patcher` | Pure-Rust BPS1 `create`/`apply`/`verify`/`info` with IEEE CRC32 verification | ✅ Done (`b24d8a6`) |
| **R8** | `mmbn-text` | GBA LZ77 (`0x10`) codec + u16 pointer-table MMBN text archive `extract`/`compile` | ✅ Done (`853e4d6`) |
| **R9** | `mmbn-assets` | FIPS SHA-1 ROM verifier + GBA BGR555/4bpp BMP + LZ77 manifest unpacker | ✅ Done (`15a4de8`) |
| **R10** | `mmbn-emit` | Schema-driven TOML → GNU `as` table emitter (macros, sentinels, `ptr` symbols) | ✅ Done (this commit) |

---

## Phase 2 Roadmap (R5–R10)

### R5 — `mmbn-analyze` (Unified Decomp Analysis CLI)
*Replaces: `coverage.py`, `gaps.py`, `vdiff.py`, `drift.py`, `datashift.py`, `survey.py`.*
- **Subcommands:**
  - `mmbn-analyze coverage <rs|bm>` — exact per-segment and total source-vs-`incrom` ownership table (matching `coverage.py` to the byte).
  - `mmbn-analyze gaps <seg> [--min-size N]` — ranks remaining `incrom` gaps with surrounding symbol/caller context for batch planning.
  - `mmbn-analyze vdiff <rom_a> <rom_b> --config ...` — dual-version binary diff, shift-region detection, and `datashift` map generation (reusable for BN6 Gregar↔Falzar, BN5 ProtoMan↔Colonel, BN3 White↔Blue).
  - `mmbn-analyze survey <rom>` — function prologue scan, `m4a`/SDK fingerprinting, and initial segment discovery for new games.
- **Exit gate:** `mmbn-analyze coverage rs` and `gaps` match `coverage.py` / `gaps.py` 100% on `MMBN4-Decomp/decomp/asm/`; unit tests on synthetic `.s` + binary fixtures pass (`cargo test`).

### R6 — `mmbn-disasm` + `mmbn-merge` (Native Disassembler & Dual-Version Merger)
*Replaces: `disasm.py` + `merge_bm.py` (removes the WSL Python Capstone 5.0.6 venv dependency and speeds up `tools/regen.sh` by 10–50×).*
- **Scope:**
  - Native ARM7TDMI Thumb-1 + ARM32 decoder (pure Rust or `capstone` crate; pure-Rust Thumb-1 is ~19 instruction formats and guarantees deterministic formatting with zero C-library drift).
  - Reads `config/segments_*.toml`, `symbols/names.txt`, and `symbols/datashift_rs_bm.txt`.
  - Emits GNU `as`-compatible `.s` with literal pool resolution, branch target labels, and `incrom` spans.
  - `mmbn-merge` folds RS and BM `.s` views into one shared file with `.if VERSION_BM` / `.if VERSION_RS` blocks only on genuine diffs.
- **Exit gate:** Full `regen` of all 16 MMBN4 segments using `mmbn-disasm` + `mmbn-merge` produces byte-identical RS & BM ROMs (`make -B compare VERSION=rs && make -B compare VERSION=bm` both `OK`), and runs natively on both Windows and Linux.

### R7 — `mmbn-patcher` (Zero-Dependency BPS Create / Apply / Verify + Audit)
*Replaces: external `flips` binary + integrates `mmbn-bps-audit`.*
- **Scope:**
  - Pure-Rust BPS encoder (delta/linear modes) and decoder with full CRC32 verification (source, target, patch).
  - Built-in `--audit` mode invoking `mmbn-bps-audit` logic directly so every generated `.bps` is guaranteed free of literal ROM runs.
  - Subcommands: `create`, `apply`, `verify`, `audit`, `info`.
- **Exit gate:** Patches created by `mmbn-patcher create` apply cleanly with both `mmbn-patcher apply` and stock `flips` to identical SHA-1 output; existing Violet Eclipse RS/BM `.bps` files verify and apply bit-for-bit identically.

### R8 — `mmbn-text` (MMBN Text Archive Compiler / Decompiler)
*Replaces: external .NET `TextPet` binary for BN1–BN6 text scripts.*
- **Scope:**
  - LZ77 (`0x10`) decompressor/compressor + GBA pointer-table archive reader/writer.
  - Data-driven charmap & script-opcode definitions (`*.toml` per game: BN4 first, then BN6/BN5/BN3/BN2/BN1).
  - Round-trip `extract` ↔ `insert` preserving exact byte layout when unmodified, and clean patch-mode insertion for Violet Eclipse text edits.
- **Exit gate:** Extracting and re-inserting unmodified BN4 RS & BM text archives produces byte-identical binaries; Violet Eclipse chip/dialogue text scripts assemble identically to TextPet's output.

### R9 — `mmbn-assets` (Legal-ROM Asset Extractor for Phase C-6 Pure-Native Ports)
*Supports: `native-c-and-3ds-port-plan.md` Phase C-6 (dropping mGBA).*
- **Scope:**
  - Validates player-supplied US RS/BM ROMs by SHA-1.
  - Unpacks LZ77 compressed blobs, 4bpp/8bpp GBA tiles & palettes (into RGBA/PNG or fast native atlas packs), text archives (via `mmbn-text`), and `m4a` song/voicegroup/sample tables.
  - Exposes both a CLI (`mmbn-assets unpack`) and an optional C-ABI library (`mmbn_assets.h`) so PC/modern ports can extract directly at first launch.
- **Exit gate:** Deterministic manifest + checksums for unpacked BN4 RS/BM assets; zero Capcom data stored in repo; round-trip verification against live mGBA VRAM/PRAM dumps.

### R10 — Optional / Nice-to-Have
- **`mmbn-emit` (schema-driven table emitter):** A single TOML-driven Rust emitter for standard pointer tables, fixed-size record arrays, and null/sentinel-terminated lists — avoids writing 40+ one-off `emit_*.py` scripts when BN6/BN5 decomp starts.
- **Violet Eclipse Desktop Launcher / Save Editor GUI (`egui` or `iced`):** Cross-platform Windows/Linux/macOS desktop app wrapping `mmbn-patcher`, `mmbn-save`, and `mmbn-net` (one-click ROM patching, save slot inspection/backup, and NetBattle peer/lobby setup).

---

## Recommended Execution Order

| Order | Phase | Why Now | Effort |
|---:|---|---|---|
| 1 | **R5 (`mmbn-analyze`)** | Immediate daily speedup for Batch 8+ and directly reusable on BN6 day 1 | Small |
| 2 | **R6 (`mmbn-disasm` + `mmbn-merge`)** | Eliminates WSL Capstone venv + speeds up full-tree `regen.sh` 10–50× for all 6 games | Medium |
| 3 | **R7 (`mmbn-patcher`)** | Drops `flips` dependency and unifies Violet Eclipse release/CI auditing | Small |
| 4 | **R8 (`mmbn-text`)** | Drops .NET `TextPet` dependency before BN6/BN5 text work starts | Medium |
| 5 | **R9 (`mmbn-assets`)** | Aligns with Native C Port Phase C-5/C-6 cutover | Medium |
| 6 | **R10 (`mmbn-emit` / GUI)** | Optional polish when BN6 starts or before public 1.0 release | Medium |
