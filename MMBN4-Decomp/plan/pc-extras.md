# Plan: PC extras (save manager, launcher and settings, netplay) — draft, 2026-12-13

Status: **decided 2026-12-13** (see Owner decisions at the end): E-1 before v1.0.0, E-2 and E-3 after. These are new features for the PC port (`ports/pc/`, see [10-pc-port.md](10-pc-port.md)), not ports of existing tools. They sit after v1.0.0 unless the owner says otherwise.

What already exists:
- **PC port:** an SDL3 app with an embedded mGBA core. It has a config file (`ports/pc/src/config.c`), SRAM saves at `%APPDATA%\MMBN4Overhaul\PC\B4WE.sav` / `B4BE.sav` (named by game code), save states, and a PET window. Milestones PC-6 (settings and polish) and PC-7 (link / NetBattle, stretch) are still open.
- **Rust crates:** `mmbn-save` reads and converts saves (`.sav` raw SRAM, `.sps` SharkPort; a parity port of `savetool.py`). `mmbn-patcher` builds and checks BPS patches. `mmbn-net` is a zero-dependency rollback NetBattle engine with a C99 FFI (`libmmbn_net.a`, `include/mmbn_net.h`).

## Shared rules

- **Never touch a player's save without a backup.** Every write first makes a timestamped copy, and restoring a save is one action. Test agents never use the live saves in `%APPDATA%`, only copies.
- **No ROM bytes are shipped or committed.** The player supplies a clean ROM, and the tools only read it, check it and patch it.
- **No personal data leaves the machine.** Netplay sends only game inputs and a room code: no account, no telemetry.
- Rust code goes in pure `std` where possible. A GUI dependency, if one is chosen, is an owner decision (see the questions below).

## E-1 Save manager (smallest; reuses `mmbn-save`)

| Step | What |
|---|---|
| E-1a | `mmbn-save` subcommands `list`, `backup`, `restore`, `info`. `info` shows the version, play time, Souls, chips and the Violet Eclipse completion flags, decoded per `docs/re/save-and-flags.md`. |
| E-1b | Automatic backup: the PC app calls the backup step at boot, keeping the last N copies (default 10) in `%APPDATA%\MMBN4Overhaul\PC\backups\`. |
| E-1c | Import and export: `.sps` (SharkPort), raw `.sav` from mGBA, VBA and the Switch/Steam Legacy Collection if feasible (needs research: that format differs), and the 3DS and Wii U ports' saves. Each import is checked: checksum and magic number, as done by `VerifySaveChecksum` and `VerifySaveMagic`. |
| E-1d | In-app menu (PET window): back up now, restore a backup, open the saves folder. |

**Done when:** the round-trip tests pass on copies of the saves in `ref/saves` (byte-identical after import then export), and a corrupt file is refused with a clear message.

## E-2 Launcher and settings

| Step | What |
|---|---|
| E-2a | First run: the player picks a clean ROM (Red Sun or Blue Moon). The app checks its SHA-1, applies the Violet Eclipse `.bps` itself through `mmbn-patcher` (or links the C FFI), and caches the patched ROM next to the config. The player never handles patch files. |
| E-2b | Settings screen inside the SDL3 app (finishes PC-6): key and gamepad remapping, scale and filter, LCD colour correction, volume, frame pacing, and window-state memory. Stored in the existing config file. |
| E-2c | A version choice (RS/BM) and a "new game+ / save slot" overview using E-1's `info`. |
| E-2d | Update check: off by default. If the owner wants it, the app opens the GitHub releases page; it doesn't download anything automatically. |

**Done when:** a fresh Windows user goes from a clean ROM to playing without a separate patcher, settings survive a restart, and the `smoke.py` checks still pass.

## E-3 Netplay (largest; finishes PC-7)

| Step | What |
|---|---|
| E-3a | **Local link first:** two mGBA cores in one process with the link-cable (SIO) port connected, so BN4's own NetBattle and trading menus work. This proves the link emulation before any network. |
| E-3b | **Network lockstep:** two PCs over UDP, with inputs exchanged through `mmbn-net`. Both run the same patched ROM; the app checks the SHA-1 and Violet Eclipse version at connect and refuses a mismatch. |
| E-3c | **Rollback:** `mmbn-net`'s rollback with mGBA save states per frame, for playable latency. It needs measurements: state save/load cost per frame on the ThinkPad (ARM64). |
| E-3d | **Relay and room codes:** a small Rust UDP relay (`mmbn-relay`, pure `std`) for players behind NAT. It matches two peers by a short room code, forwards packets and stores nothing. Direct peer-to-peer is tried first. |
| E-3e | **Hosting:** where the relay runs, who pays, and the abuse limits (rate limits, a room time-out). This is entirely the owner's call. Without a hosted relay, players can run `mmbn-relay` themselves or use direct IP. |

**Risks:**
- Link emulation in mGBA for BN4's NetBattle is untested here.
- Rollback cost on ARM64 is unknown.
- The game's own link protocol may drift if the two ROMs differ.
- A public relay is a service someone must keep running.

## Order and size (rough)

1. **E-1** (save manager): small. It builds on existing crates, so it's the safest first step.
2. **E-2** (launcher and settings): medium. It's mostly C in `ports/pc`, plus `mmbn-patcher`.
3. **E-3a and E-3b**: large. E-3c to E-3e only after a lockstep game works end to end.

## Questions for the owner

1. **Scope and timing:** all of this after v1.0.0, i.e. v1.1.0 or later? Or E-1 alone before v1.0.0?
2. **GUI technology:** settings inside the existing SDL3 app (C, no new dependencies, consistent with the console ports; recommended), or a separate Rust GUI launcher (needs a GUI crate such as egui, breaking the pure-`std` rule)?
3. **Imports:** should E-1c try the Legacy Collection save format (needs research first)?
4. **Netplay hosting:** host a public relay (where, and who runs it), or ship only direct IP plus a self-hosted relay?
5. **Update check:** include the opt-in "check for updates" link, or leave it out?

## Owner decisions (2026-12-13)

1. **Scope:** E-1 (save manager) goes in **before v1.0.0**. E-2 and E-3 come after v1.0.0.
2. **Settings:** inside the existing SDL3 app (C, no new dependencies).
3. **Imports:** yes, attempt the Legacy Collection save format (research first).
4. **Netplay hosting:** no public relay. Ship direct IP plus `mmbn-relay` for players to run themselves.
5. **Update check:** yes, as an opt-in link to the GitHub releases page (no automatic download).
