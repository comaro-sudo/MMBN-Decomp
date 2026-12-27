# Handoff: Gemini to Claude — cprep21 (2026-12-27): emotions, mood callers, Full Synchro

Marks: **V** = verified in `decomp/asm` and `modern-test`; **T** = tentative.

## Goal & Current Status

Completed **cprep21** on branch **`gemini/cprep21`** (branched from `gemini/cprep20` @ `0a65a75`):
- **14 new EWRAM-only ROM-traced C functions** added to `decomp/src/modern/core_karma_rom.c` (no new `.c` file; zero new cross-file C dependencies), prototypes in `decomp/include/modern_api.h`, 13 new names in `decomp/symbols/names.txt`, and edge tests in `decomp/tests/test_modern.c`.
- **Full Synchro counter-hit trigger located (V):** `sub_080131E4` (`BattleApplyHitMoodDelta`, RS == BM) is the **only caller of `0x0800F4FA` (`MoodAddClampedFF`) in the entire ROM**. It reads `[coll+0x38]` (set to `0xFF` on counter hit) and applies `MoodAddClampedFF(side ^ 1, gain)` to the attacker, plus `MoodSubClamped1(side, [coll+0x36])` to the victim.
- **Open issues resolved (V):**
  1. **BM addresses:** `code_00.s` has zero BM address shift (`RS == BM` for every `0x0800*` function). `code_01.s` (`0x080131E4`, `0x08013318`) is also `RS == BM`. `code_07.s` Full Synchro aura is `+0x0C` (`0x080CD180`/`0x080CD18C`, `0x080CD1E8`/`0x080CD1F4`, `0x080CD276`/`0x080CD282`).
  2. **`0x0800F56A` (`KarmaToInitialMood`) threshold order:** Confirmed **V** — `cmp r2, #470; blt` runs BEFORE `cmp r2, #250; blt`, so the `0x40` return branch is genuine dead code in the vanilla ROM. Existing `RomKarmaToInitialMood` matches verbatim.
  3. **Existing `0x0800F5B0` (`RomBattleSetSideKarma`) & `0x0800F5BC` (`RomKarmaPostBattleUpdate`):** Both verified **V** to match the asm (note `0x0800F5BC` returns the clamped `0..1000` karma in `r0` without writing EWRAM itself).
  4. **Patch interactions (V):** None of the 14 functions in this round writes `[navi+0x24]` (Soul form) or `[custom+0x0F]`, so there is zero overlap with WP-D4 (Duo Soul) or WP-D7 (Custom3).

---

## Implemented Functions (14 total, all in `core_karma_rom.c`)

| RS | BM | Symbol (`names.txt`) | C Function | Callees (all C/EWRAM or callback) | Edge test in `test_modern.c` |
|---|---|---|---|---|---|
| `0x0800F59C` | same | `NaviCustClearMoodVar0` | `RomGbaNaviCustClearMoodVar0` | leaf (`[[sl+0x78]+0]=0`) | `cprep21`: clears `0x99 -> 0` |
| `0x08007A12` | same | `BattleIsNotActive` | `RomGbaBattleIsNotActive` | leaf (`bState+0x12/+0x13/+0x0B`) | `cprep21`: inactive (`1`) vs active (`0`) |
| `0x08007A8C` | same | `BattleGetState32` | `RomGbaBattleGetState32` | leaf (`u16 [bState+0x32]`) | `cprep21`: reads `0x05` |
| `0x08007CE6` | same | `BattleCountEnemiesInIdRange` | `RomGbaBattleCountEnemiesInIdRange` | leaf (`bState+0x48..+0x57`) | `cprep21`: `0xE1` in `[0xE0,0xE3]` -> 1; `0x10` -> 0 |
| `0x08008020` | same | `BattleSetSideFlag` | `RomGbaBattleSetSideFlag` | leaf (`0x0203DC80 + side*8 + idx`) | `cprep21`: verified via `0x0800EBC8` |
| `0x0800C67E` | same | `ClearAngerActionBuf` | `RomGbaClearAngerActionBuf` | leaf (`ZeroFill 0x02039600`, `0xB3` at `+0/+0x180`) | `cprep21`: verified via `CalmAnger` |
| `0x0800C5EA` | same | `BattleCalmAnger` | `RomGbaBattleCalmAnger` | `0x08012F8C`, `0x0800C67E`, `BN4_MOOD_SET` | `cprep21`: anger expiry -> buf `0xB3`, mood `0x80` |
| `0x0800C560` | same | `BattleStepAngerMode` | `RomGbaBattleStepAngerMode` | `BN4_NAVI_BYTE`, `BN4_EMOTION`, `BN4_MOOD_SET`, `0x0800C5EA`, status bits | `cprep21`: trigger (600f), tick 1->0 calm, form!=0 clears |
| `0x0800EBC8` | same | `BattleCheckDarkSoulAutoFlag` | `RomGbaBattleCheckDarkSoulAutoFlag` | `BN4_EMOTION`, `BN4_NAVI_BYTE`, `0x08007CE6`, `0x08008020` | `cprep21`: Evil arms flag 1 & `ai+0x1B=1`, idempotent |
| `0x080131E4` | same | `BattleApplyHitMoodDelta` | `RomGbaBattleApplyHitMoodDelta` | `0x08007A12`, `0x080406A4`, `0x0800F4FA`, `0x0800F546` | `cprep21`: sides 0 & 1 counter hit -> `0xFF`, victim -> `1`, dark `0` stays `0` |
| `0x08013318` | same | `BattleCheckDarkHoleCleanse` | `RomGbaBattleCheckDarkHoleCleanse` | `BN4_TIME_STOP`, `BN4_NAVI_BYTE`, `BN4_EMOTION` (ROM quirk `movs r0,#5; beq`), `0x0800F5A6`, panel grid | `cprep21`: karma 499 no-op, karma 500 cleanses `0x0B -> 2` |
| `0x0800D836` | same | `BattleInitActorMoodAndFlags` | `RomGbaBattleInitActorMoodAndFlags` | `0x0800F56A`; callbacks for `0x0800DA1C` & `0x08012DCE`/`0x080E2622` | `cprep21`: karma 500 -> `0x99`, FstBarr cb, `coll+0x12=0x2D0` |
| `0x080CD276` | `0x080CD282` | `BN4_SYNCHRO_AURA` | `RomGbaSynchroAuraSpawn` | callback for `BN4_SPAWN_1(0x5E)` | `cprep21`: links parent, side, `ai+0x60` |
| `0x080CD1E8` | `0x080CD1F4` | `FullSynchroAura_Step` | `RomGbaSynchroAuraStep` | `0x08007A8C`, `BN4_EMOTION`, `0x08012F96`; callback for `Object_Delete` | `cprep21`: stays at `0xFF`, deletes & clears slot at `0x80` |

---

## Deferred Callers (for later rounds; callees without C listed)

| RS | BM | Why deferred | Unhooked / missing-C callees |
|---|---|---|---|
| `0x0800D4B4` | same | 169 lines; battle chip-use & dark-mood orchestrator | `0x0800EC68`, `0x0800ECFE`, `0x0800DA88`, `0x0800D608` (has C), `0x08019348` |
| `0x0800E7D8` | same | 35 lines; battle action/record dispatcher | `0x0800E85C`, `0x0800E9B4`, `0x0800EB1E`, `0x0800F394` |
| `0x080CD180` / `0x080CD1A8` | `+0x0C` | Aura state-0 init calls sprite/anim update & flip | `0x0800285C` (`BN4_SPRITE_UPDATE`), `0x0800ACA6`, `0x080144BC` |
| `0x08006E1E` (`BattleExitCleanup`) | same | Multi-system battle teardown | `0x080006D4`, sound/DMA/save cleanup |
| `0x08015078` | same | Battle HUD chip-name & damage tilemap renderer | `0x0805397C` (HUD text glyph renderer) |
| `0x08012CC0` (`EmotionDamageScale`) | same | **Already has C & hook** (`core_damage_rom.c` / `actor_status.c`) | — |

## Modified & Relevant Files

- `MMBN4-Decomp/decomp/src/modern/core_karma_rom.c` (+14 functions)
- `MMBN4-Decomp/decomp/include/modern_api.h` (+14 prototypes)
- `MMBN4-Decomp/decomp/symbols/names.txt` (+13 new names)
- `MMBN4-Decomp/decomp/tests/test_modern.c` (+`cprep21` test block)
- `MMBN4-Decomp/decomp/notes/handoff-gemini-to-claude-2026-12-27-cprep21.md` (this file)

## Verification

- `make modern-check` — OK (`140 files`)
- `make modern-test` — `-Wall -Wextra -Werror` clean, `ALL PASSED`
- `make -B compare VERSION=rs` — `build/rs/bn4_rs.gba: OK`
- `make -B compare VERSION=bm` — `build/bm/bn4_bm.gba: OK`
