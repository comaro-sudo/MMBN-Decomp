# MMBN4 disassembly

A byte-matching, buildable disassembly of *Mega Man Battle Network 4* (USA): Red Sun (B4WE) and Blue Moon (B4BE). The plan is in [../plan/decomp/](../plan/decomp/README.md).

**No ROM data lives in this tree.** Everything that isn't disassembled yet is `.incbin`'d at build time from your own dump in `../roms/`.

## Build (WSL)

Run from PowerShell (Git Bash rewrites `/mnt/c` paths):

```powershell
wsl.exe -d Ubuntu-24.04 -- make -C /mnt/c/proyectos/MMBN-Decomp/MMBN4-Decomp/decomp compare
wsl.exe -d Ubuntu-24.04 -- make -C /mnt/c/proyectos/MMBN-Decomp/MMBN4-Decomp/decomp compare VERSION=bm
```

Needs `binutils-arm-none-eabi`, `make`, `sha1sum`. Tools under `tools/` use the venv `~/.venvs/mmbn4-decomp` (Capstone 5.0.6).

## Status

| Milestone | State |
|---|---|
| DC-0 skeleton | ✅ RS matches from a whole-ROM incbin (2026-11-22) |
| DC-1 survey | ✅ Complete: [notes/dc1-survey.md](notes/dc1-survey.md). Code region `0x08000000`–`0x0811FFFF`, stock `m4a` present, RS↔BM = 5 shift regions |
| DC-2 code carved | In progress (**93.7%** total: `1,104,697 / 1,179,456` B, **97.8%** excl. `code_10`'s 50 KB audio tail; `1,612` verified symbols). Batch 8 & 9 merged; all 11 code regions + `crt0`/`intr_table` build from shared asm (`tools/regen.sh` verified clean on `main` @ `f966103`); run `python3 tools/coverage.py rs` or `bm` for exact per-segment coverage. |
| DC-4 Blue Moon variant | ✅ Both ROMs build byte-identical from **one shared tree** (`asm/`). Symbols are named after RS addresses; data-region pointers map through `symbols/datashift_rs_bm.txt`, and version constants (`VERSION_INDEX`, `SAVE_CHECKSUM_KEY`, `SAVE_XOR_KEY_0..3`, `FIRST_SOUL_FLAG`, `NGPLUS_POOL_SOUL_FLAG`) live in `include/macros.inc`. Remaining genuine version differences are `.if VERSION_BM` / `.if VERSION_RS` blocks written by `tools/merge_bm.py`. |
| DC-5 SDK C & Modern C | ✅ **63 matching SDK C functions** (`src/`: `bios_swi`, `agb_sram`, `m4a_*`) + **127 portable C99 modules** in `src/modern/` → `build/modern/libmmbn4_modern.a` (**`73/127` (`57.5%`) verified ROM-traced**; see [notes/modern-c-provenance.md](notes/modern-c-provenance.md)). Verify with `make modern-check && make modern-lib && make modern-test`. |
| Rust tooling (`tools/rust/`) | ✅ Pure-`std` workspace complete (R1–R10 + R-3/R-4/E-1): `mmbn-save`, `mmbn-qa` (main smoke test), `mmbn-build`, `mmbn-bps-audit`, `mmbn-contract`, `mmbn-split`, `mmbn-diff`, `mmbn-net` + `mmbn_net.h`, `mmbn-analyze`, `mmbn-disasm`, `mmbn-patcher`, `mmbn-text`, `mmbn-assets`, `mmbn-emit` ([notes/rust-tooling-plan.md](notes/rust-tooling-plan.md)). |

## Layout

| Path | Contents |
|---|---|
| `build/<version>/rom.s` | Generated top-level layout for the selected version (`rom.s` mirrors the default RS layout) |
| `ld_script.ld` | ROM at `0x08000000` |
| `config/` | Segment split per version |
| `symbols/` | Symbol tables (name, address, kind, source) |
| `asm/`, `data/`, `include/` | Shared RS/BM code (`.if VERSION_BM` blocks where they differ), owned data, macros & C headers |
| `src/`, `src/modern/` | Matching SDK C (`agbcc`/`old_agbcc`) and portable C99 port modules (`libmmbn4_modern.a`) |
| `tests/` | Host unit tests (`test_modern.c` via `make modern-test`) |
| `tools/rust/` | Rust CLI tools & rollback NetBattle library (`mmbn-save`, `mmbn-bps-audit`, `mmbn-contract`, `mmbn-split`, `mmbn-diff`, `mmbn-net`) |
| `tools/` | Disassembler, table/script emitters, `regen.sh`, coverage, symbol import |
| `notes/` | Survey results, plans, provenance audit, and handoffs |

## Regenerating a segment (DC-4 workflow)

`disasm.py` writes one version at a time: `asm/<seg>.s` for RS and `asm/bm/<seg>.s` for BM. Fold them back into one shared file (or run `bash tools/regen.sh` for a full tree rebuild):

```powershell
wsl.exe -d Ubuntu-24.04 -- bash -lc 'cd /mnt/c/proyectos/MMBN-Decomp/MMBN4-Decomp/decomp && ~/.venvs/mmbn4-decomp/bin/python tools/disasm.py rs code_05 && ~/.venvs/mmbn4-decomp/bin/python tools/disasm.py bm code_05 && ~/.venvs/mmbn4-decomp/bin/python tools/merge_bm.py code_05 && make -B compare VERSION=rs && make -B compare VERSION=bm'
```

(Don't shorten the venv path into a shell variable: PowerShell 5.1 expands `$P` before WSL sees it, even inside single quotes, and plain `python3` has no Capstone.)

Symbols follow RS addresses everywhere. Code-region pointers move by the per-segment deltas in `config/segments_*.toml`; data-region pointers (`0x08120000`–`0x087FFFFF`, also with bit 31 set for compressed assets) move by Gemini's map `symbols/datashift_rs_bm.txt`.

Always regenerate RS first. `merge_bm.py` refuses to run on a file that's already shared. Until the merge runs, `split.py` assembles the BM view under RS names (`build/bm/norm/`), so `disasm.py bm`'s self-check still works.
