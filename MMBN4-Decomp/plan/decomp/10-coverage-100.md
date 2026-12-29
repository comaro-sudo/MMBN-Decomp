# Getting the code region to 100% (plan, 2026-12-28)

The decomp stands at **99.1% excluding the m4a audio tail, 95.3% counting it** ([08-coverage-remainder.md](08-coverage-remainder.md)). The last 54,928 bytes are `incrom`: opaque ranges copied from the player's ROM at build time. They are audio, graphics, text and a few unknown tables. AGENTS.md forbids committing them, so emitting them as source in the usual way is not an option.

This plan reaches 100% without committing ROM content. It uses the method the N64 decomps use (`sm64`'s `extract_assets.py`): **a committed extractor decodes each range from the player's ROM into a typed file under `build/` (gitignored), and the asm assembles that file**. The repo holds the decoder, the encoder and a manifest of names, addresses and kinds. It holds no bytes. The build still needs the player's ROM, as it does today.

## The new definition of 100% (owner decision D-100a)

A byte of the code region (RS `0x08000000..0x08120000`, 1,179,456 B) counts as covered when it is one of these:

1. **Source:** asm or data emitted into `decomp/asm/` (the 95.3% today).
2. **Extracted:** decoded at build time from the player's ROM by a committed tool into a typed file (song `.s`, tilemap `.bin`, palette, text) and re-encoded byte-identically.

**100% = zero opaque `incrom` bytes.** The coverage report gets three columns (source / extracted / opaque). The headline becomes "100% (0 opaque)", and the source share keeps being quoted.

## Decisions for the owner

**Settled 2026-12-28: the owner took all four recommendations** (D-100a yes, D-100b code region first, D-100c Gemini plus Rust `mmbn-assets`, D-100d alongside the hooks). The 2026-12-26 headline (99.1% excluding audio) stays in use until phase 7 lands.

| # | Decision | Recommendation |
|---|---|---|
| D-100a | Count build-time extracted bytes as covered (the definition above) | **Yes.** It is how the sm64/oot decomps reach 100%, and it fits AGENTS.md: the bytes still come from the player's ROM at build time and never enter git |
| D-100b | Scope: the code region only, or the whole 8 MB ROM | **Code region first** (55 KB). The rest of the ROM (graphics, maps, text, about 7 MB) uses the same machinery later, as a separate goal |
| D-100c | Who does it | **Gemini** for the asm in `decomp/` (its area), in rounds like the emitter batches. The extractors are Rust-first `mmbn-assets` subcommands (owner rule 2026-12-26) |
| D-100d | Priority against the port hooks | Run it alongside: it touches `decomp/asm` and `tools/rust/mmbn-assets`, and the hook work touches `ports/` and `src/modern` |

## Phases

| # | Phase | What | Size | Done when |
|---|---|---|---|---|
| 1 | **Inventory** | Classify every `incrom` range (about 2,100 lines in 11 files), including the blocks under 64 B that batch 12 never classified. Write `decomp/assets/manifest.txt`: RS and BM address, size, kind, name. No bytes | 55 KB | Every range has a kind; the unknowns are listed |
| 2 | **Plain data first** | Ranges that turn out to be ordinary tables (structs, pointers, numbers) are emitted as source with the existing emitters. That is allowed today | a few KB (guess) | They leave the opaque column |
| 3 | **Extract stage** | Extend `mmbn-assets` (it already has a TOML manifest and `unpack`): `mmbn-assets extract --manifest … baserom.gba` writes `build/<ver>/assets/`. A Makefile rule runs it before `as`, and the asm swaps `incrom` for `.include` / `.incbin` of the typed files. Each kind has a decoder and an encoder, and a self-check, `encode(decode(x)) == x` for every block, fails the build on any mismatch | — | The pipeline works on one block of each kind |
| 4 | **m4a audio tail** | 44,596 B in `code_10` (`wave_08113CD0..0x08120000` plus 160 B before it). Song headers and voicegroups get labels in the committed asm (pointers only). Track streams are decoded into our own sound-macro `.s` (notes, waits, `GOTO`/`PATT`/`PEND`, running status kept so the bytes match). Wave samples become raw sample files with their header fields | 44.6 KB | `code_10` has 0 opaque bytes; RS and BM match |
| 5 | **Graphics** | 35 BG tilemaps (5,181 B), three 4bpp tile blocks (212 B), one palette (64 B): decoded to `.bin` / `.png` / `.pal` and re-encoded | 5.5 KB | — |
| 6 | **Text and the unknown blob** | The two debug strings (208 B) go through `mmbn-text`. Identify the 232-byte blob at `0x0802C2E0`, plus whatever phase 1 leaves unknown | < 1 KB + unknowns | — |
| 7 | **Metric and docs** | `mmbn-emit coverage` (and `coverage.py` behind `MMBN_PY_TOOLS=1`) reports source / extracted / opaque. Update TODO.md, the READMEs and [08](08-coverage-remainder.md) | — | The headline reads "100% (0 opaque)" |

## Checks, every round

- `make -B compare VERSION=rs` and `VERSION=bm`: both OK (as always).
- `tools/regen.sh` reproduces the tree from the two ROMs, the extract stage included.
- `git status` after a build shows no file under `decomp/` beyond source: extracted files only ever land in `build/`.
- The manifest and the macros hold names, addresses and kinds, never data bytes.

## Risks

- **Byte-exact round trips.** Track data has encoder choices (running status, tie and wait forms). The decoder must record the form it found, not normalise it, or the re-encode won't match. Graphics and text are simpler.
- **BM layout.** `code_10` and the data ranges shift between RS and BM; the manifest carries both addresses, checked against `symbols/map_rs_bm.txt` and `datashift_rs_bm.txt`.
- **Scope creep.** Whole-ROM extraction (D-100b) is a much bigger job. Keep it out of this plan's "done".

## Not part of this number

The **ports** reaching "no ROM code at all" (every function in C) is a different 100%: Stage C, tracked by the hook count in TODO.md and [09-cprep-queue.md](09-cprep-queue.md).
