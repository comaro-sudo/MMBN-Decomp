# Handoff: New 3DS Docker Build Fixes (Gemini → Claude, 2026-12-12)

## Goal & Current Status
- **Goal:** Compile the New 3DS port (`MMBN4-Decomp/ports/3ds/`) for the first time using Docker (`devkitpro/devkitarm:latest`, native `aarch64`), with owner approval to apply the 3 build fixes in `ports/3ds/` while Claude's 5-hour limit resets.
- **Verified Status:**
  - Clean from-scratch build via `docker run --rm -v "C:/proyectos/MMBN-Decomp/MMBN4-Decomp:/work" -w /work devkitpro/devkitarm:latest python3 ports/3ds/build_3ds.py` **PASSED** with zero warnings in `ports/3ds/` and `ports/common/`.
  - Outputs (gitignored `build/`):
    - `build/mgba-3ds/libmgba.a` (4.6 MB)
    - `build/3ds/mmbn4.smdh` (14 KB)
    - `build/3ds/mmbn4.3dsx` (724 KB, SHA-1 `6b4d7ed825f9a8b8e2a0e4040f0913664f9a1c68`)
- **Not verified:** Real New 3DS hardware runtime (Gate G-3DS, ndsp audio, sleep/HOME resume, SD card save flush).

## Key Decisions & Constraints
- Owner explicitly approved editing `ports/3ds/` while Claude was rate-limited.
- Did not touch `decomp/`, `docs/`, `ports/common/`, or any batch-8 agent worktrees.

## Modified & Relevant Files
- `MMBN4-Decomp/ports/3ds/build_3ds.py` — moved `-D_GNU_SOURCE -D_DEFAULT_SOURCE -DMINIMAL_CORE=1 -DDISABLE_THREADING` out of `-DCMAKE_C_FLAGS=...` into `CFLAGS` env for the `libmgba` configure step so `3DS.cmake`'s `CMAKE_C_FLAGS_INIT` (`-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft`) is not overwritten (fixes `cannot find 3dsx_crt0.o` and `mVideoThreadProxyCreate`).
- `MMBN4-Decomp/ports/3ds/CMakeLists.txt` — added `DISABLE_THREADING` to `target_compile_definitions(mmbn4 PRIVATE ...)`.
- `MMBN4-Decomp/ports/3ds/src/main.c` — added `FS_Archive sdmcArchive = 0;` (referenced by `ext/mgba/src/core/config.c:258` on `__3DS__`; `3dsxtool` requires a real `.bss` symbol rather than `--defsym=0`).

## Open Issues / Blockers
- None for building. Real New 3DS hardware testing remains open (Gate G-3DS: `< 14 ms` mean over 600 frames via `L+R` / `bench.txt`).

## Immediate Next Steps
1. Test `MMBN4-Decomp/build/3ds/mmbn4.3dsx` on a real New 3DS (`sdmc:/3ds/mmbn4/mmbn4.3dsx` + patched ROM) and collect `bench.log`.
2. Update `docs/ports-3ds-review.md` and `ports/3ds/README.md` with the Docker build command (`devkitpro/devkitarm:latest`).
