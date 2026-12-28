# MMBN4 Overhaul — Project Plan

This folder turns the two source documents into an ordered, executable plan:

- [../docs/design/design-document.md](../docs/design/design-document.md) (what we want)
- [../docs/reference/reference-repositories.md](../docs/reference/reference-repositories.md) (tools we expect to use)
- [../docs/design/wii-u-blueprint.md](../docs/design/wii-u-blueprint.md) (Wii U target: TV + GamePad PET)
- [../docs/hardware/thinkpad-t14s-gen6.md](../docs/hardware/thinkpad-t14s-gen6.md) (dev machine and PC port target: **Windows 11 on ARM64**)

M0 (setup, build pipeline, hello-world patch) is done. Decisions are in [00](00-decisions-and-feasibility.md).

**Status (2026-12-14):** Phase 1 (the ROM patch) is complete and passes its checks; v1.0.0 waits for a full playthrough and the release steps ([release checklist](../docs/release-checklist.md)). The PC port is done through PC-6 except two hand tests, with a save manager and first-run setup (E-1, E-2). The Wii U port is verified in Cemu. The decomp owns 99.1% of the code region outside the m4a audio tail (95.3% counting it; batch 11, 2026-12-26), reproducible with `regen.sh`. The host tools run on Rust by default. Current handoff: [../HANDOFF.md](../HANDOFF.md).

> **Project goal:** *Violet Eclipse*, the definitive version, on every port: every Soul, every chip, every boss in one save. See [DEFINITIVE-EDITION.md](DEFINITIVE-EDITION.md).

## Plan files

| # | File | What it covers |
|---|------|----------------|
| 00 | [00-decisions-and-feasibility.md](00-decisions-and-feasibility.md) | Reality check, key decisions, open questions. **Read first.** |
| 01 | [01-setup-and-toolchain.md](01-setup-and-toolchain.md) | Repo layout, tools, ROM verification, build pipeline |
| 02 | [02-reverse-engineering.md](02-reverse-engineering.md) | What must be located in the ROM before each feature can be built |
| 03 | [03-phase1-rom-overhaul.md](03-phase1-rom-overhaul.md) | Every Part I design feature as a work package |
| 04 | [04-phase2-handheld-deployment.md](04-phase2-handheld-deployment.md) | Running the patched ROM on DS/3DS/Wii U hardware (fast track) |
| 05 | [05-phase3-decompilation.md](05-phase3-decompilation.md) | Decompiling MMBN4 to C, needed before any native port |
| 06 | [06-phase4-native-ports.md](06-phase4-native-ports.md) | Platform layer, then PC, NDS, 3DS and Wii U native ports |
| 07 | [07-testing-and-qa.md](07-testing-and-qa.md) | Regression strategy, test saves, automation |
| 08 | [08-risks.md](08-risks.md) | Risk register |
| 09 | [09-milestones.md](09-milestones.md) | Milestone roadmap and the backlog in order |
| — | [emulation-layer/](emulation-layer/README.md) | **Ports on an emulation layer:** shared director + mGBA (PC, Wii U, 3DS) / GBARunner hypervisor (NDS), per-port plans |
| — | [decomp/](decomp/README.md) | **Decompilation plan:** matching disassembly → names → functional C run inside the PC port |
| 10 | [10-pc-port.md](10-pc-port.md) | **PC port:** embedded mGBA core + SDL3 + PET window, milestones PC-1..PC-7 (PC-1..PC-6 done except two hand tests; PC-7 netplay is E-3, after v1.0.0) |
| — | [pc-extras.md](pc-extras.md) | **PC extras:** E-1 save manager (done), E-2 first-run setup and Setup menu (done), E-3 netplay (after v1.0.0); owner decisions of 2026-12-13 |
| — | [integration-queue.md](integration-queue.md) | **Merge queue:** every branch waiting for main (round 2 with the fuzz fix, S1, round 3, N12-N14, cprep21, relax batches, the C3 gate), its gate, and the branch and worktree cleanup |
| — | [release-v1.0.0.md](release-v1.0.0.md) | **Shipping v1.0.0:** the open scope decision (WP-D6/D7), the remaining steps in order (Wildcard checks, SHA-1s, player docs, the full playthrough, PC hand tests, zip, notes, tag), risks |
| — | [v1.1.0-backlog.md](v1.1.0-backlog.md) | **After v1.0.0:** WP-A5 START skip, WP-A6 ToyRobo, known-issue fixes, port hardware tests, netplay, widescreen and stereo, with sizes and a recommended order |
| — | [widescreen-field.md](widescreen-field.md) | **R6 design (not built):** a 16:9 field in the ports: host-drawn margins from the decompressed map, a wider object cull, per-constant decisions, steps and tests |
| — | [rust-tools-port.md](rust-tools-port.md) | **Rust host tools:** R-1 to R-4 results (Rust is main for regen, emitters and QA; `patch/build.py` stays Python) and the regen re-baseline |
| — | [stat-program.md](stat-program.md) | **WP-D6 (built; in-game tests T1 and T2 PASS, 2026-12-28):** `StatMAX`, a 1x1 NaviCust plus part with Attack, Speed and Charge +4, reusing the unobtainable WeapLV+1 slot; also HP +400, White; given once for beating Duo V1 (the story's final battle); owner decisions made 2026-12-26 |
| — | [text-insertion.md](text-insertion.md) | Inserting text archives into the ROM (verified round trip) |
| — | [custom-ten.md](custom-ten.md) | **WP-D7 (built, in-game test pending):** a NaviCust program for a 10-chip Custom screen: a new "Custom3" (+5, 10 chips on its own, Yellow, 2×2), a bug if placed with Custom1 or Custom2, unlocked by the Standard + Mega Libraries; caps raised 8 → 10. The engine already deals 10 in one emotion state; slot 8/9 drawing still to confirm |
| — | [wildcard-chips.md](wildcard-chips.md) | **WP-D5 (planned):** a `*` version of every chip, sold expensive at Higsby's once the chip is in the Library; all decisions made (D5: a choice in Higsby's chip-order menu); PAs with three `*` (§3.5) |

## The plan in one paragraph

First, ship the gameplay overhaul as a **ROM patch** (armips + TextPet, released as `.bps` files for US Red Sun and Blue Moon). That is achievable and useful on its own. Next, make it **playable on DS, 3DS and Wii U hardware** with existing hypervisors and emulators (GBARunner3, open_agb_firm, Wii U GBA Virtual Console injection) plus a PET bezel. That needs almost no new engineering. Only after that, if the project still has momentum, start a **decompilation** of MMBN4. Native NDS and 3DS ports with touch UI, wireless play and stereoscopic 3D depend on having that C source, and they go through a **PC/SDL port first** so the platform layer can be debugged in comfort. A native **Wii U** port (TV = game, GamePad = PET) follows the PC port, since its two-screen layout is nearly identical. An embedded-mGBA approach (option E, [05](05-phase3-decompilation.md)) may replace the decompilation for all of these.

## Phase map vs. the original roadmap

| Original design doc | This plan |
|---|---|
| Phase 1: Core ROM refactoring | Phase 1 (unchanged in intent; delivered as patches) |
| Phase 2: NDS engine & dual-screen UI | Split: **Phase 2** hypervisor deployment (cheap), **Phase 3** decompilation (huge), **Phase 4** native NDS |
| Phase 3: 3DS widescreen & stereoscopic | **Phase 4** native 3DS (after NDS shares the platform layer) |
| Wii U blueprint (added later): native + VC injection | **Phase 2** VC injection (cheap), **Phase 4** native Wii U (reuses the PC TV/PET layout) |
