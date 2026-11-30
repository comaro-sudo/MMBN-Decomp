# 3DS port build attempt (2026-11-28)

Task `3ds-build`. Result: **not built, toolchain missing** (verified). Nothing installed.

## What is in WSL Ubuntu-24.04 (verified)

| Piece | State |
|---|---|
| `/opt/devkitpro` | exists, but holds only `cmake/` (GameCube, Wii, WiiU, devkitPPC), `devkitPPC`, `libogc`, `portlibs/{gamecube,ppc,wii,wiiu}`, `wut`, `tools`, `licenses` |
| `devkitARM` | **missing** (`/opt/devkitpro/devkitARM` does not exist) |
| `libctru`, `citro2d`, `citro3d` | **missing** (no `/opt/devkitpro/libctru`, no `portlibs/3ds`) |
| `/opt/devkitpro/cmake/3DS.cmake` | **missing** (`build_3ds.py` exits at its toolchain check) |
| 3DS tools (`3dsxtool`, `smdhtool`, `tex3ds`, `picasso`) | **missing** from `/opt/devkitpro/tools/bin` |
| `dkp-pacman` / `pacman` | not installed (Wii U's devkitPro was unpacked without it) |
| cmake | only in the venv `~/.venvs/mmbn4-decomp/bin` (`build_3ds.py` adds it to PATH) |
| `arm-none-eabi-gcc` 13.2.1 | present in `/usr/bin` (Ubuntu package). **Not usable**: it has no libctru, and `3DS.cmake` requires devkitARM |
| `ext/mgba` (main checkout) | present; `vfs-fd.c` and `vfs-dirent.c` exist |

## Exact commands to install (not run)

devkitPro's pacman is needed. In WSL Ubuntu:

```bash
wget https://apt.devkitpro.org/install-devkitpro-pacman
chmod +x install-devkitpro-pacman
sudo ./install-devkitpro-pacman       # installs dkp-pacman, sets up /opt/devkitpro
sudo dkp-pacman -S --needed 3ds-dev   # devkitARM, libctru, citro2d, citro3d, 3dstools (3dsxtool, smdhtool, tex3ds, picasso), 3ds-cmake (3DS.cmake)
export DEVKITPRO=/opt/devkitpro DEVKITARM=/opt/devkitpro/devkitARM
```

(If `/opt/devkitpro` is a hand-unpacked tree as it is now, the installer's pacman keeps the existing `wut`/`devkitPPC` files; `3ds-dev` is a package group, ~1 GB. Tentative: I did not run it, so conflicts with the hand-unpacked tree are untested.)

Then, from WSL:

```bash
cd /mnt/c/proyectos/MMBN-Decomp/MMBN4-Decomp
python3 ports/3ds/build_3ds.py        # builds build/mgba-3ds/libmgba.a, then build/3ds/mmbn4.3dsx
```

## Best-effort substitute check (verified, but not authoritative)

With throw-away stub headers for `<3ds.h>` and `<citro2d.h>` (declaring only the ~60 symbols the port uses, written by hand from memory of libctru/citro2d; kept outside the repo) and the real mGBA headers/`flags.h` from `build/mgba-wiiu`:

`gcc -std=gnu11 -fsyntax-only -O2 -Wall -Wno-unused-function -D__3DS__ -DBUILD_STATIC -DMINIMAL_CORE=1 -D_GNU_SOURCE -D_DEFAULT_SOURCE` over `src/audio_ndsp.c`, `src/main.c`, `src/ui_draw_c2d.c` and `ports/common/{bench,emu_mgba,game,pet_model,pet_ui}.c`: **no errors, no warnings**.

This proves only that the port's own code is self-consistent against the common headers and the mGBA API. It does **not** check the real libctru/citro2d signatures (the stubs could be wrong), the link step, or the `3DS.cmake` calls `ctr_generate_smdh` / `ctr_create_3dsx` in `CMakeLists.txt`.

## Things to watch when the real build runs (tentative, from reading, not compiling)

- `CMakeLists.txt` passes `-include ${MGBA_BUILD}/include/mgba/flags.h` and links `libmgba.a` before `citro2d citro3d ctru m`: the order is right for static linking.
- `aptHook`/`APT_HookType`/`APTHOOK_*` and `DSP_FlushDataCache` need `<3ds.h>`; in current libctru `ndspWaveBuf.data_pcm16` is `s16*` and `status` is `u8`: matches what `audio_ndsp.c` uses.
- `gfxGetFramebuffer(GFX_TOP, GFX_LEFT, NULL, NULL)` and `C2D_DrawLine(...)` (8 args) match the current citro2d API as I remember it.
- `ndspChnSetMix` takes `float[12]`: matches.

## Source changes

None (`ports/3ds/` unchanged, `ports/common/` unchanged). No common change needed so far.

## Suggested text for `ports/3ds/README.md` (main session applies)

> Build attempt 2026-11-28: WSL has no devkitARM/libctru/citro2d (only devkitPPC/wut), so it was still not compiled. A syntax-only check against stub `3ds.h`/`citro2d.h` was clean. Install with `dkp-pacman -S 3ds-dev` (see `docs/tests/3ds-build.md`).

## Install attempt, 2026-11-29 (owner approved installing the 3DS toolchain)

**Blocked: devkitPro's servers refuse automated downloads.**
- `apt.devkitpro.org/install-devkitpro-pacman` and `pkg.devkitpro.org/packages/` both return HTTP 403 behind a Cloudflare check, from WSL with curl or wget. So `dkp-pacman` can't be installed, and even if it were, it couldn't fetch `3ds-dev`. This was not worked around.
- GitHub (`devkitPro/pacman` releases) is reachable.
- Nothing was changed. `/opt/devkitpro` is untouched, and a backup of it is at `/tmp/devkitpro-backup-20261129.tgz` in WSL.

**Options for the owner:**
1. **Docker:** start Docker Desktop (installed but not running) and build with the official image: `docker run --rm -v <repo>:/src devkitpro/devkitarm` (Docker Hub, not behind the Cloudflare check). This adds no files to `/opt/devkitpro`.
2. **Browser:** download the installer in a browser (the check is meant for browsers), run `sudo ./install-devkitpro-pacman`, then `sudo dkp-pacman -S 3ds-dev`. The package downloads may meet the same 403 from WSL.
3. Build on another machine or in CI with devkitPro's GitHub Actions images.
