# MMBN4 Native C Port & Native 3DS Port Plan

*Updated: 2026-12-13 (Gemini). Aligns with [`plan/decomp/03-functional-c.md`](../../plan/decomp/03-functional-c.md) and [`plan/06-phase4-native-ports.md`](../../plan/06-phase4-native-ports.md). Current repo state: **91.5%** decomp (**95.5%** excl. `code_10` audio tail), **63** matching SDK C functions, **97** portable C99 modules in `libmmbn4_modern.a` (**43/97** verified ROM-traced), **Rust R1–R4 tooling complete** (`mmbn-contract`, `mmbn-diff`, `mmbn-net`), and working PC / Wii U / New 3DS mGBA ports.*

---

## Part 1 — Native C Port (Hybrid "Strangler" → Pure Native)

Instead of rewriting ~1 MB of hand-written Thumb assembly before seeing a single frame, we plug ROM-traced C functions straight into the live game via `BKPT` HLE hooks in `ports/common/emu_mgba.c`, prove each function byte-for-byte with frame-level differential RAM testing, and then drop the ARM interpreter once the frame loop is covered.

### Phase C-0 — Provenance Audit & Register Contracts (`decomp/`) — ✅ DONE
*Goal: every C function promoted into the port cites its exact RS/BM ROM address and register/flag contract.*
- ✅ **Audit `src/modern/*.c`:** tracked in [`modern-c-provenance.md`](modern-c-provenance.md) — **43/97** modules verified ROM-traced against `decomp/asm/*.s` + `docs/re/`, **54/97** clearly marked as port scaffolding.
- ✅ **Register & CPSR contract tool:** implemented in Rust as `decomp/tools/rust/mmbn-contract` (`mmbn-contract.exe`, replacing a Python prototype) — outputs register inputs, `sl`/`r10` usage, preserved regs, callees, and callers that branch immediately on CPSR flags after `bl`. Key contracts recorded in [`handoff-2026-12-13-0032.md`](handoff-2026-12-13-0032.md).

### Phase C-1 — HLE Hook Harness & Differential Runner (`ports/common/`, `ports/pc/`) — Ready for Claude
*Goal: run ROM-traced C inside the real game with 0-byte RAM divergence.*
- **Hook table in `emu_mgba.c`:** `{ rom_addr, hle_fn, enabled }` toggleable per function via config/CLI for instant bisecting. Patches a Thumb `BKPT` at `rom_addr` in mGBA's ROM copy; on hit, runs `hle_fn(EmuCpuCtx *)` against live EWRAM/IWRAM and returns via `bx lr`.
- **Differential runner (`--diff`):** replays a recorded savestate + input script twice headlessly (A = all assembly, B = C hooks enabled) and compares EWRAM + IWRAM + VRAM + OAM + PRAM every frame (backed by `decomp/tools/rust/mmbn-diff` / `mmbn-diff.exe`).
- **First 5 proof-of-concept hooks:** `SeedRNG` (`0x08001AF8`), `GetRNG` (`0x08001B00`), `EventFlagTest`/`Set` (`0x080250A0`/`0x0802504C`), `WorldToScreen_Ortho` (`0x08003578`), and `CylinderCol_TestOverlap` (`0x08003728`).
- **Exit gate:** 0-byte RAM diff across boot, overworld walk, and battle; mutation check confirms a deliberately broken C hook is caught immediately.

### Phase C-2 — Core Engine & Object Runtime (`code_00`–`code_02`)
- Utility leaves (`memcpy`/fill, BCD, RNG, LZ77, trig/parabola `0x08001760..0x08001956`, array compaction `0x08000CD6`/`0x08000CFC`).
- Event flags, save load/save/checksum, New Game+ backup/restore (`0x08000EC0..0x080016F0`).
- Camera projection (`WorldToScreen_Ortho`, `WorldToScreen_Iso`), 3D cylinder collision queue (`0x08003650..0x08003728`).
- Doubly-linked object runner (`0x0800312C..0x08003516`), sprite cache & `SpriteObj_*` OAM setters (`0x080028C4..0x0800309C`).
- **Exit gate:** differential corpus (overworld + PET menu + battle) passes 100%.

### Phase C-3 — Battle Engine & Custom Screen (`code_07`–`code_08`)
- Field panels (`BattleLoadFieldLayout` `0x080091BC`, `BN4_PANEL_STEP` `0x08009740`, `BN4_PANEL_FLAGS_OF` `0x0800A3A8`).
- Custom Screen selection & chip-queue state machine (enables direct touch selection on 3DS/Wii U/PC instead of simulated D-pad pulses).
- Damage calculation, elements, status effects, Emotion/FullSynchro, DoubleSoul & DuoSoul rules.
- **Exit gate:** differential corpus across Standard/Mega/Giga/P.A. chips and Soul unisons passes 100%.

### Phase C-4 — Overworld Camera, Scripts & Boss AI (`code_01`, `code_04`–`code_06`, `code_08`–`code_09`)
- Overworld camera & BG tilemap streaming (`code_01`/`code_02`).
- Map, NPC, and cutscene bytecode VMs (already decoded in `decomp/asm/code_04`–`code_06`).
- Boss/Navi AI state machines (Duo, Bass, Soul Navis).

### Phase C-5 — Native-Only Game Features (Enabled by C)
- Widescreen overworld camera & culling (`400×240` on 3DS, `16:9` on PC/Wii U; battles keep 3:2 with optional side art).
- Native rollback NetBattle protocol (replacing GBA SIO register polling with sockets on PC/Wii U and UDS on 3DS).
- Dual-version (Red Sun + Blue Moon) support in a single runtime loading assets from the player's own ROMs.

### Phase C-6 — Pure-Native Cutover (Gate G-C: Drop ARM Interpreter)
- Replace mGBA's ARM7TDMI CPU with native compiled `MainSubsystemJumpTable` (`0x0800032C`) calling all C subsystems directly.
- Implement the **Platform Abstraction Layer (PAL)** for Video (software GBA PPU or native SDL3/GX2/citro3d tile+sprite quads), Audio (the already-decompiled `m4a` C mixer), Input, Save, and Netplay.
- Legal model unchanged: zero Capcom assets committed or shipped; graphics/audio/text are loaded at runtime from the player's legally dumped US ROM(s).

---

## Part 2 — Native New 3DS Port (Planned After the C Port)

Builds on the working Docker 3DS toolchain (`devkitpro/devkitarm:latest` → `build/3ds/mmbn4.3dsx`, verified in Azahar 2127.1 Vulkan) and upgrades it from the mGBA emulation layer to the native C engine.

### Phase 3DS-N1 — GPU Top Screen (`360×240` Fit / `400×240` Full / `240×160` 1:1)
*(Can also land early on the mGBA 3DS port for immediate speed & screen-fill wins.)*
- Replace CPU `blit_top_fb()` + manual `gfxScreenSwapBuffers(GFX_TOP, false)` with a top-screen `C3D_RenderTarget` (`C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT)`).
- Upload the framebuffer via `linearAlloc` + `GSPGPU_FlushDataCache` + hardware GX Morton-tiling DMA (`C3D_SyncDisplayTransfer` with `GX_TRANSFER_OUT_TILED(1)` and `GX_TRANSFER_FLIP_VERT(1)`).
- Switchable view modes (`Fit 360×240`, `Full 400×240`, `1:1 240×160`) and `GPU_LINEAR` / `GPU_NEAREST` filter toggle.

### Phase 3DS-N2 — True `400×240` Native Widescreen Overworld (Requires Phase C-4)
- Widen the native C overworld camera (`WorldToScreen_Iso` culling bounds `[-32..272)` → `[-32..432)`) and BG tilemap column streaming to fill all `400×240` pixels natively with zero stretching.
- Keep battle arenas at exact 3:2 (`360×240`) with crisp side borders/HUD so combat timing and grid visibility stay faithful.

### Phase 3DS-N3 — Native citro3d Layer Rendering & Stereoscopic 3D
- Map GBA BG0–BG3 and OAM sprite priority layers directly to `citro3d` textured quads on the top screen.
- Apply configurable per-layer stereoscopic 3D depth (`osGet3DSliderState()` scaled across background, field/actors, HUD, and dialogue layers) using `GFX_LEFT` + `GFX_RIGHT` targets.

### Phase 3DS-N4 — Direct Touch PET, Custom Screen & Native `m4a` Audio
- Connect the bottom `320×240` `citro2d` PET directly to native C state (zero RAM polling; direct tap/drag chip selection on the Custom Screen, NaviCust grid, and Folder editor).
- Run the decompiled `m4a` C mixer directly into `ndsp` (`audio_ndsp.c`) with zero GBA APU emulation overhead.
- Add explicit SD card save flush on `APTHOOK_ONSUSPEND` / `APTHOOK_ONSLEEP` so closing from the HOME menu never loses progress.

### Phase 3DS-N5 — UDS Local Wireless NetBattle & Hardware Verification
- Replace GBA SIO link cable with 3DS `uds` local wireless using the shared rollback NetBattle protocol from Phase C-5.
- **Hardware exit gate (Gate G-3DS):** locked 60 fps (`< 14 ms` mean frame time) on New 3DS hardware (and playable on Old 3DS once mGBA CPU emulation is dropped), verified across a full playthrough, sleep/HOME resume, and stereo 3D.
