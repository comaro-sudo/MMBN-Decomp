# bn6f survey (B6-0 prior art)

Written 2026-11-29. Facts only. Subject: [dism-exe/bn6f](https://github.com/dism-exe/bn6f), the BN6 disassembly named in [README.md](README.md) §3. Sources, all read 2026-11-29:
- the GitHub page https://github.com/dism-exe/bn6f and the GitHub REST API (`api.github.com/repos/dism-exe/bn6f`, `/contributors`, `/languages`, `/license`, `/commits`, `/issues`);
- a shallow clone (`--depth 1`, master at `d57c196`) in a scratch folder, read for counts. Nothing from it is copied into this repository.

Marks: **verified** = read directly from the repo or API; **tentative** = inferred.

## 1. What it builds (verified)

- One ROM: `bn6f.gba`, SHA-1 `0676ecd4d58a976af3346caebb44b9b6489ad099` (`bn6f.sha1`). README: "a disassembly of MegaMan Battle Network 6: Cybeast Falzar".
- **Falzar only.** There is no Gregar build, no `VERSION` switch and no `.if` version blocks. The word "gregar" appears only as the Gregar *form* in game logic (`TF_GREGARBEAST` in `constants/constants.inc`, a `cmp` in `asm/asm00_2.s`) and in text-script data, not as a second ROM target.
- The README doesn't say which region. The region (USA vs. JP) of the SHA-1 is **not confirmed**: check by hashing a dump.
- Byte-identical: `make` runs `sha1sum -c bn6f.sha1`. `bin/tail.bin` is 0 bytes (`make tail` regenerates it, "only has content if the rom has not been completely disassembled"), so the whole ROM is covered by source (tentative). The code is disassembly, not C.

## 2. Build method (verified)

- Needs the user's own `baserom.gba` (`compare.sh`; 1,275 `incbin` lines in the `.s` files; the exact use of the base ROM was not traced).
- `INSTALL.md`:
  - clone `luckytyphlosion/agbcc` (branch `new_layout_with_libs`), `make`, `make install prefix=../bn6f`;
  - build `tools/gbagfx`;
  - `make assets` (LZ-compressed assets and text-script archives, `lz_assets.mk`), then `make -j$(nproc)`.
- The Makefile assembles `rom.s data.s ewram.s iwram.s vram.s` (they include the `asm/`, `data/`, `maps/`, `bin/` files), links with `ld_script.ld`, then `objcopy -O binary`.
- The assembler is a **custom GNU as fork** (`--agbasm-colonless-labels`, `--agbasm-multiline-macros`, `--agbasm-charmap`, ... flags), expected at `tools/binutils/bin/arm-none-eabi-as`. Stock GNU as does not accept these flags, while our BN4 pipeline uses stock binutils. **Unconfirmed:** where the repo gets this binutils (it is not in the clone).
- Linux/WSL, macOS and Cygwin are documented. The Makefile has `PY = py` (Windows Python launcher).
- Other make targets: `compare`, `clean`, `tail`, `fdiff`.

## 3. Size and layout (verified)

- Repo size 76,455 KB (API); 67 MB checked out. Languages (API, bytes): Assembly 45.9 M, Python 845 K, C 95 K, Shell 15 K, Makefile 3 K, Jupyter 10 K.
- `asm/`: 39 files (`asm00_0.s` ... `asm38.s`, plus `main.s`, `npc.s`, `object.s`, `sprite.s`, `map_script_cutscene.s`, `libs.s`, `start.s`, ...). `data/` has `dat00.s` ... `dat38_*.s`, `ChipDataArr.s`, `BattleSettings.s`, `SpritePointersList.s`, `textscript/`. Also `maps/`, `constants/` (with `enums/`), `include/` (per-file headers, `structs/`), `docs/` (`decomp/*.c`, `documenting/`, `structs/`).
- `docs/decomp/*.c` is pseudocode ("take it with a grain of salt", CONTRIBUTE.md), **not** matching C.

## 4. How much is named (tentative: regex counts on labels)

- 74,234 labels in the `.s` files.
- Labels still IDA-style: `sub_` 11,209; `loc_` 17,054; `off_` 12,145; `byte_` 12,910; `dword_` 4,885; `locret_` 4,502; `unk_` 694; `word_` 230. That is about 63,600 labels (about 86 %), but most `loc_`, `byte_` and `off_` are local labels and data inside functions, so this is not a function-naming rate.
- Function markers (`thumb_func_start`, `thumb_local_start`, `arm_func_start`): 13,222. Those still named `sub_*`: 1,521. On this count about 11,700 function entries (about 88 %) carry real names. It disagrees with the 11,209 `sub_` labels above (many are probably not function starts, or use another macro), so the rate is **tentative**.
- BN4's `names.txt` already carries many `BN6F` tags taken from this naming ([README.md](README.md) §1).

## 5. Licence status (verified)

- **No licence.** The GitHub API `/license` returns 404 and repo metadata has `license: null`. The checkout has no `LICENSE`, `COPYING` or `NOTICE` at the root, and README and CONTRIBUTE don't mention terms. The only licence file is `tools/gbagfx/LICENSE` (the bundled gbagfx tool).
- No issue or PR mentions a licence (issue search for "license": 0 results).
- Related repos: [LanHikari22/bn6f-modding](https://github.com/LanHikari22/bn6f-modding) has licence null on GitHub (the README links a Codeberg copy, https://codeberg.org/lan22h/bn6f-modding, not read, so its licence is unchecked). [dism-exe/dism-exe-notes](https://github.com/dism-exe/dism-exe-notes): licence null. [luckytyphlosion/agbcc](https://github.com/luckytyphlosion/agbcc): GPL-3.0 (the compiler, not the disassembly).
- Consequence (our reading, not legal advice): with no licence all rights stay with the authors. Route A (import) needs written permission. Keep bn6f as reference only until then ([README.md](README.md) §3).

## 6. Activity (verified)

- Created 2018-07-28. Default branch `master`. Not archived. 631 commits (page).
- Last commit 2026-08-10 ("update README", LanHikari22). `updated_at` is 2026-11-26 (metadata, not necessarily code). About 11 commits since 2026-01-01 (API paging).
- 46 stars, 13 forks, 7 open issues/PRs by the API (page: 5 issues, 2 PRs). Open: #35 macOS build failure (2021), #12 integrate preproc/scaninc/gbagfx, #11 mark struct offsets, #10 remove +1 from thumb func data (the last three from 2018), PRs #36 (battle object/collision, 2022) and #34 (OAM/sprite, 2020). Latest PR #37 "Optimizations", closed, 2026-05-25.
- Reading: slow but alive, mostly one maintainer now.

## 7. Contributors (verified, API)

| Account | Commits | Contact |
|---|---|---|
| luckytyphlosion | 327 | https://github.com/luckytyphlosion; also maintains the agbcc fork the build uses |
| LanHikari22 (commits as "Lan") | 293 | https://github.com/LanHikari22; Codeberg `lan22h`; the most recent committer |
| strager | 11 | https://github.com/strager |

The README names the pret Discord (https://discord.gg/vdTW48Q) and the org `dism-exe`. Commit data shows e-mail addresses; this note doesn't copy them. A licence request could go as a public issue on the repo plus a direct note to Lan. Who sends it is the owner's decision ([README.md](README.md) §7, question 2).

## 8. What this means for the plan

- Falzar only: Gregar is **new work** for us (BN4's two-version method, `merge_bm.py`).
- The custom assembler differs from our stock-binutils pipeline: route A would also mean taking their binutils and agbcc. Route B (own pipeline, bn6f as a name reference) avoids that.
- Naming is largely done in bn6f, so its value to us is names and struct knowledge, which the missing licence blocks us from copying.

## 9. Open questions

1. Is `0676ecd4...` the USA or the JP Falzar? (hash the owner's dump)
2. Where does bn6f's `tools/binutils` come from?
3. Does the Codeberg `bn6f-modding` copy carry a licence?
4. The real function-naming rate needs a proper parse of the macros, not a regex.
5. Will the authors grant a licence, or permission to reuse names with credit?
