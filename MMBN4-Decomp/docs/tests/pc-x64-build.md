# PC port: x64 build (2026-12-14)

Branch `claude-agent/pc-fix`. Closes the "x64 build" item of PC-6 in [plan/10-pc-port.md](../../plan/10-pc-port.md).

## Result

`python ports/pc/build_pc.py --arch x64` already worked unchanged: no source or CMake change was needed, only the toolchain
(the Visual Studio 2022 Build Tools on this ARM64 machine include the x64 cross tools: `VC\Tools\MSVC\14.44.35207\bin\Hostarm64\x64`,
`lib\x64`, and the SDL3 VC package has `lib/x64`). Nothing was installed.

| Item | Result |
|---|---|
| mGBA 0.10.5 (static, GBA only) for x64 | built into `build/mgba-x64` |
| `build/pc-x64/Release/mmbn4.exe` + `SDL3.dll` | built; PE machine 0x8664 (the ARM64 exe is 0xAA64) |
| `python ports/pc/package_pc.py --arch x64` | `build/mmbn4-pc-x64.zip`, 1.46 MB (no ROMs; licences included) |
| `python patch/test/smoke/smoke.py --exe build/pc-x64/Release/mmbn4.exe` (`MMBN_PY_TOOLS=1`) | **all PASS** ("smoke test: ok"), 258 s under Windows-on-ARM x64 emulation |
| First-run, `--setup`, `--refresh`, windowed `--quit-after` with temp dirs | as in [pc-cache-refresh.md](pc-cache-refresh.md): all run with the x64 exe (Direct3D 11 renderer, about 62 fps) |

Not done: running on a real x64 PC (only emulation here), and a gamepad / file-dialog hand test.

## To build on an x64 PC

Same as the ARM64 steps in the [README](../../ports/pc/README.md): VS 2022 Build Tools (the "Desktop development with C++" workload),
CMake, `ext/mgba` at tag 0.10.5, `tools/sdl3` (SDL3 VC package; `build_pc.py` uses its `cmake/` folder, and `SDL3.dll` is copied from the
arch the build selects), then `python ports/pc/build_pc.py --arch x64`. On an x64 host the default (`ARM64`) would need the ARM64
cross tools, so pass `--arch x64` there.
