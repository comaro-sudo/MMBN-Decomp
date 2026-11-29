# Mega Man Battle Network 1: decomp (planned)

Status: **plan only** (2026-11-27). No code, no ROM, no tools. The collection's order is now BN4, BN6, BN5, BN3, BN2, then BN1 (owner, 2026-11-29; [AGENTS.md](../AGENTS.md) §0), so BN1 is last. Its plan stays valid; BN3's older-engine tooling will be built first. Nothing here starts until the owner says so.

This folder will hold the BN1 (*Battle Network* / *Rockman EXE*, GBA, 2001) byte-matching disassembly, notes and plans, built from the player's own ROM, with the same rules as BN4: no ROM bytes in git, everything opaque is `.incbin`'d from `roms/` at build time, and `roms/`, `tools/`, `ext/` and `build/` are gitignored.

| File | Contents |
|---|---|
| [plan/README.md](plan/README.md) | The plan: ROM identification, community resources, what BN4's toolchain reuses, milestones, risks, owner questions |

BN1 is also the first of the three games the [Principia Trilogy](../MMBN-Principia-Trilogy/README.md) would merge, and its engine is the oldest and least like BN3's.
