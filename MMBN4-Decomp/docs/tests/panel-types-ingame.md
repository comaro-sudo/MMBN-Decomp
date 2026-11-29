# Panel types 5-10 seen in the running game (task 9, 2026-11-29, Claude)

Closes open question 1 of [`../re/panel-types.md`](../re/panel-types.md). **Verified** = seen in screenshots of the PC port (headless `mmbn4.exe`, Red Sun US, `--public` patched ROM). Screenshots are not committed.

## Result: the names in `panel-types.md` for 7 and 8 are swapped

| Type | Seen as | Layout used | In `panel-types.md` | Verdict |
|---|---|---|---|---|
| 4 | purple bubbling poison | 96 | Poison | confirmed |
| 5 | grey riveted steel plate (lighter bottom row is shading) | 48 (all 5) | "probably Metal" | **Metal** confirmed |
| 6 | green grass | 32 (all 6) | Grass | **Grass** confirmed |
| 7 | pale-blue glass-like striped panels | 80 (all 7) | "Lava or Sea/Sand-like" | **Ice** (not Lava) |
| 8 | dark-red cracked-rock panels | 112, 145 row 1 | "Ice" | **Lava** (not Ice) |
| 9 | white panels with a gold border | 128 (all 9) | Holy | **Holy** confirmed |
| 0xA | orange/yellow concentric quicksand | 64 | "Holding (sticky), acts like Sand" | **Sand** confirmed |
| 0 | no panel, background shows through | 144 (row 1) | None | confirmed |

Layout 145 (row 1 all 8, row 2 normal, row 3 all 7) shows red / normal / ice, which fixes the 7 vs 8 order by itself (row 1 is the top row, as `field_layout` writes it).

Suggested edits to `docs/re/panel-types.md`: rename 5 = Metal, 7 = Ice, 8 = Lava, 0xA = Sand; mark them verified in game; drop open question 1. Layout-family lines: 80-94 "ice", 112-118 "lava with grass/normal", 145 "lava / normal / ice arena". The code observations stay valid, but the old reading of them needs a second look: type 8 turning into 2 after 960 frames and being cleared by element 2 fits Lava, and the panel-changer kind 1 spawning a "frozen region" routine (`BN4_REGION_SPAWN_FROZEN`) is by its name ice-like but is attached to type 8 (Lava) in the table; I did not check that, so the name of that routine is **tentative**. Type 7's extra +0xD bit for non-element-2 hits is plausibly the Ice slide flag (**tentative**).

## Method (and its limit)

1. `python patch/build.py --public`, Red Sun. Save: community `souls` save (22565) edited with `smoke.py`'s `edit_save`, Higsby's `(00,06)`, game-state `+2 = 0`, Lan at (25,112), flag `0x001B`; walk `LEFT`, `A` x3 -> lobby FireMan (500 HP V1) battle, custom screen at frame 1800 (recipe of `c3c4-release.md`). `--save` pointed at a temp file; `%APPDATA%` untouched.
2. **Forcing the layout**: the lobby battle uses layout 0. In a temporary copy of the ROM I overwrote the 12 bytes of layout 0 (`BN4_FIELD_LAYOUTS` `0x0800A424`) with the 12 bytes of the target layout and took a screenshot at the custom screen (the enemy half is partly covered by the chip window, the 3x3 block on the right is enough to see the type). The temp ROMs and BMPs are not committed.
3. Layout 32 was also seen after pressing OK (all 3x3 enemy panels green).

**Limit:** this proves what each layout id *looks like* (layout nibble -> panel type -> sprite). It does not prove that story records 178, 191 and 89 load layouts 32, 128 and 80 in the running game: that part (byte +1 of the record) stays **verified from code only**, as in `panel-types.md`. Not done: layouts 112-118 beyond 112, 96-110 beyond 96, random-encounter records.

## Open questions

- Re-check the `BN4_REGION_SPAWN_FROZEN` name and the panel-changer kind 1 (makes type 8 = Lava): which chip is it (Lava-spawning)? Not matched to a chip here.
- Type 7 Ice: does an occupant slide? Needs a real fight on layout 80 (not tested).
