# Text patches (TextPet)

Each `.tpl` here holds **only our scripts** for one existing text archive of the game. The archive is named symbolically on its `@archive` line (`CHIP_NAMES_1`, `CHIP_DESCS_1`); `patch/build.py` replaces the name with the version's offset (`VERSIONS[...]["text_archives"]`), builds an index with only those archives, and runs TextPet with `--patch`, so every other script of the archive is kept. Archives that grow move to `FS_TEXT` and are repointed. Recipe verified by Gemini (`decomp/notes/chip-text-design.md`). Save as UTF-8 **without BOM**; no comments in the `.tpl` files.

| File | Archive | Scripts |
|---|---|---|
| `chip_names_1.tpl` | Chip names, bank 1 (chips `0x100`–`0x184`; RS `0x748C14` / BM `0x748708`) | 55 Duo, 56 GP Power (blank e-Reader names in the US ROMs) |
| `higsby_a.tpl`, `higsby_b.tpl` | Higsby's shop, story phases A and B (RS `0x77D944` / `0x77E0B0`, BM `0x77D3D4` / `0x77DB40`) | WP-D5: the order option (script 8 / 45) becomes a submenu, "Normal order" (new script 200, `startShop 16`) or "Wildcard order" (new script 201, `startShop 17`); cancel goes to the original goodbye (9 / 46). Our own lines in Higsby's style |
| `chip_descs_1.tpl` | Chip descriptions, bank 1 (`0x100`–`0x170`; RS `0x74F03C` / BM `0x74EACC`) | 55 Duo ("Fist of Justice: MetKnukl!", owner), 56 GP Power ("Speedy / trio / attack!", Gemini's wording, approved by the owner) |
| `navicust_names.tpl` | NaviCust program names, by group (RS `0x6E7FC8` / BM `0x6E7ABC`) | WP-D6: 40 `StatMAX` (was `WeapLV+1`); WP-D7: 33 `Custom3` (was `Invisibl`) |
| `navicust_descs.tpl` | NaviCust program descriptions, by group (RS `0x6E81A4` / BM `0x6E7C98`; grows, so TextPet moves it to `FS_TEXT`) | WP-D6: 40 "BusterMAX / HP+400!" (was "WeapLV+1!"); WP-D7: 33 "Custom+5 / No Cust1/2" |

Names are at most 8 characters; descriptions are 3 lines of up to 9.
