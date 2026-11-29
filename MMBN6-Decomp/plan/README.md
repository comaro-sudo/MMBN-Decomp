# BN6 decomp bootstrap plan

Written 2026-11-29, after the owner set the collection order to **BN4 → BN6 → BN5 → BN3 → BN2 → BN1**: easiest first, judged by how much of BN4's tooling and knowledge carries over (collection [README](../../README.md), "Roadmap"). Models: [MMBN1-Decomp/plan/](../../MMBN1-Decomp/plan/README.md) (same layout), `MMBN4-Decomp/plan/decomp/` and `MMBN4-Decomp/decomp/notes/`.

This is a plan only. No ROM is needed to read it, and nothing here creates `roms/` or `tools/` content. Collection rule: the repository carries source, symbols and tools only. Every byte of game data comes from the player's own dump at build time.

## 1. Why BN6 is next

- **Same engine family as BN4.** BN4's decomp already found BN6's code again and again:
  - the m4a sound driver's seven tables are BN6's byte for byte (`BN4_M4A_SOUND_MAIN`, `decomp/symbols/names.txt`);
  - `PlayMusic` and `PlaySoundEffect`, the shop stock and battle records, the charge-time and DS-power tables all have BN6 shapes;
  - many names in `names.txt` carry a `BN6F` source tag.
- **A community disassembly exists:** dism-exe's [bn6f](https://github.com/dism-exe/bn6f), BN6 Falzar, well named. BN4 used it as its naming and structure model.
- **Two versions (Cybeast Gregar / Cybeast Falzar), like BN4's Red Sun / Blue Moon.** The shared-tree method carries over as is: one source, version differences in `.if VERSION_*` blocks, `merge_bm.py`.

## 2. ROM identification

| Version | Name (as commonly listed) | Status |
|---|---|---|
| US Falzar | *Mega Man Battle Network 6: Cybeast Falzar (USA)* | Primary target. bn6f builds **Falzar only** (verified 2026-11-29, [bn6f-survey.md](bn6f-survey.md)); its ROM SHA-1 is `0676ecd4d58a976af3346caebb44b9b6489ad099`, US or JP unconfirmed. **Our dump's SHA-1 and game code: to record** |
| US Gregar | *Mega Man Battle Network 6: Cybeast Gregar (USA)* | Second version, merged into the same tree. **SHA-1, game code: to record** |
| JP | *Rockman EXE 6: Dennoujuu Falzer / Glaga* | Later, only if the owner wants it |
| EU | PAL releases exist for BN4-6 in general; BN6 specifics unconfirmed | Not planned |

How to record: the owner dumps their cartridges and runs `sha1sum`, as for BN4 ([roms/README.md](../../MMBN4-Decomp/roms/README.md)). Write the results into this folder's `roms/README.md`. A ROM that doesn't match the expected hash is not "close enough": stop and tell the owner.

## 3. Prior art and the licence question

| Resource | Use | Status |
|---|---|---|
| [dism-exe/bn6f](https://github.com/dism-exe/bn6f) | Names, structure, engine knowledge | **No licence file** (`MMBN4-Decomp/docs/credits.md` row 8, §5 item 2). Until the authors answer: reference only; names we take need an owner decision (credit them, or re-derive) |
| [LanHikari22/bn6f-modding](https://github.com/LanHikari22/bn6f-modding) | Modding notes on top of bn6f | Licence not checked |
| [StraDaMa/mmbn-chip-tables](https://github.com/StraDaMa/mmbn-chip-tables) | BN6 chip tables (armips) | No licence (credits §5 item 1); identity tests only, as in BN4 |
| [Prof9/TextPet](https://github.com/Prof9/TextPet) | Text archives | BN6 `.tpi` index: unconfirmed |
| [nettaisen/nettai](https://github.com/nettaisen/nettai) | Engine docs, BN4-6 | MPL-2.0 |
| BN4's own work | Tools, macros, emitters, `names.txt` with `BN6F` tags | Ours |

**bn6f survey done (2026-11-29, [bn6f-survey.md](bn6f-survey.md)):**
- it builds Falzar only, so Gregar is new work;
- it needs agbcc and a custom GNU as fork, not stock binutils, which weighs against route A;
- it has no licence;
- Lan (LanHikari22) is the active maintainer and the likely contact.

**First action of B6-0 (remaining):** read bn6f fully: what it builds (Falzar only? Gregar?), how many symbols it names, how its build works. Then ask its authors about a licence. The owner then chooses one of three routes:
- **A.** Import bn6f (needs a licence).
- **B.** Start from our own pipeline and use bn6f as a reference.
- **C.** Contribute upstream and track it.

B is the default if no licence comes.

## 4. What BN4's toolchain gives us

| BN4 piece | Reuse for BN6 | Notes |
|---|---|---|
| WSL Ubuntu-24.04 binutils, `make`, `sha1sum`, the venv | As is | |
| `tools/disasm.py` + segment config, verify loop | Yes | New segment boundaries; expect BN4-like literal-pool and jump-table patterns |
| `tools/regen.sh` pipeline (fast pass, verified pass, merge, emitters, compares) | Yes, copied and re-pointed | The order and the "emitters until nothing changes" loop stay |
| `merge_bm.py` | Yes | Gregar/Falzar instead of RS/BM; per-segment deltas |
| Emitters | Most of them, after a format check | Each checks its format against BN6's bytes before it runs:<br>- map scripts and cutscene bytecode;<br>- NPC and spawn lists;<br>- pointer, descriptor and flag-prop tables;<br>- m4a song pointers;<br>- sine table;<br>- chip, formation and encounter tables |
| `include/data_macros.inc`, `cutscene_macros.inc` | Largely | Opcode sets may have grown since BN4: verify per opcode |
| `coverage.py`, `fingerprint.py`, `symsync.py` | Yes | `fingerprint.py` against BN4 should find many shared routines and give names for free |
| `names.txt` | Format yes; content as a lead | BN4 names with a `BN6F` tag can be looked up in bn6f |
| The m4a C (`src/m4a_*.c`, matching) | Very likely | The driver tables are identical; check the code by fingerprint |
| Patch pipeline, ports | Later | Not part of this plan |

Doesn't carry over unchecked: offsets, struct layouts, flag numbers, save format, script opcode numbering.

## 5. Milestones

Same shape as BN4's DC-0…DC-5 and BN1's plan.

| Id | Milestone | Done when |
|---|---|---|
| B6-0 | **Setup and prior art.** Folder skeleton, `roms/README.md` with hashes, bn6f read, licence asked, route A/B/C chosen. Move the shared tools to the repo root (`AGENTS.md` §4, "Shared tools": this is the trigger) and re-run BN4's checks | Owner decision recorded; BN4 still builds byte-identical from the root tools |
| B6-1 | **Skeleton build.** Whole-ROM `.incbin` per version, byte-identical | `make compare` OK for both versions |
| B6-2 | **Survey + fingerprint.** Code region, SDK/m4a, BN4 routines found by fingerprint | A survey note; a list of shared routines with BN4 names |
| B6-3 | **Code carved, both versions, one tree.** `disasm.py` + `merge_bm.py` + `regen.sh` | Coverage measured and reproducible from the ROMs alone |
| B6-4 | **Names and data.** BN4 emitters adapted; chip, enemy, map and script tables as data macros | Coverage at or above BN4's at the same stage |
| B6-5 | **Matching C**: m4a and SDK libraries first, then the engine | Matching C counted separately |

Reporting rule inherited from BN4: only byte-matching C counts as decompilation; disassembly ownership is a different number and is labelled as such.

## 6. Risks

| Risk | Mitigation |
|---|---|
| bn6f has no licence | Reference only until its authors answer; re-derive what we can't credit |
| BN6 changed a format BN4's emitters assume | Every emitter asserts its format on the real bytes (they already do); adapt it per format, never force it |
| Shared tools move breaks BN4 | Do the move as its own step in B6-0, re-run BN4's `make compare`, patch `--check` and smoke test before any BN6 work |
| BN4 work still open (release, decomp) | BN6 starts when the owner says so; BN4's handoffs stay current |

## 7. Questions for the owner

1. Are BN6 dumps (US Falzar, US Gregar) available?
2. Should we contact bn6f's authors about a licence, and who sends the message?
3. Route A, B or C (§3)?
4. When does BN6 start relative to the first Violet Eclipse release?
