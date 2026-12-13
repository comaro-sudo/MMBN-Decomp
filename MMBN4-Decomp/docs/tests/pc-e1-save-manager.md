# E-1 save manager: test results (2026-12-13)

All tests ran on COPIES of `ref/saves/*.sps` (15 files, 13 distinct) in temp folders, with `MMBN4_DATA_DIR` / `--dir` pointing at them. The live `%APPDATA%\MMBN4Overhaul\PC` saves were never read or written. Nothing from `ref/saves` is committed.

| Test | Tool | Result |
|---|---|---|
| `.sps` -> live `.sav` -> exported `.sav` equals the first 32 KB of the SharkPort payload | Rust | 15/15 PASS |
| `.sav` -> import -> export `.sav`: byte-identical | Rust | 13/13 PASS (duplicates included: 15) |
| `.sav` -> export `.sps` -> import: byte-identical `.sav` | Rust | PASS |
| Same import/export chain | C app (`mmbn4 --savemgr`) | PASS; its `.sav` equals the Rust one; Rust reads C's `.sps` |
| Corrupt (one flipped byte): refused, "checksum mismatch" | Rust, C | PASS |
| Too small, zeroed (magic missing), truncated `.sps`: refused | Rust, C | PASS |
| Backups: prune keeps newest N (3 in Rust test, 10 in C test), same-second names ordered | Rust, C | PASS |
| Restore puts the backup back and backs up the current save first | Rust, C | PASS |
| Restore of a corrupt backup refused, live save untouched; `../` names refused | Rust, C | PASS |
| App boot backup: first start makes `B4WE_<stamp>.sav`, second start without changes makes none | windowed `mmbn4 --quit-after` on RS ROM | PASS |
| PET Saves menu renders (main and restore list) | `--pet-menu 1/2 --pet-shot`, checked by eye | PASS |
| `cargo test -p mmbn-save` | 3 tests | PASS |
| `python ports/pc/build_pc.py` (ARM64) | | builds |

Not tested: clicking the menu buttons by hand, a restore applied across a real restart in the windowed app (the apply step is exercised by `--savemgr request-restore`), x64 build, 3DS/Wii U saves from hardware (they are the same mGBA `.sav` format, so they take the plain `.sav` path).

Known limits: the `.sps` trailer checksum algorithm is unknown (a CRC-32 is written); Legacy Collection saves are unsupported (`docs/re/legacy-collection-saves.md`).
