# BN3 public resources

Written 2026-11-29 from web pages read that day. Same format as [../../MMBN1-Decomp/plan/resources.md](../../MMBN1-Decomp/plan/resources.md). Nothing here is copied into the repo: this is a list of places to look. Licence column = what the source itself states; "not stated" means we found no licence and must treat it as all rights reserved.

Scope of the search: about ten web searches and page fetches. It is **not exhaustive**; a negative result means "not found", not "does not exist". All pages were read through a summarising fetcher, not as raw files, so every fact is **tentative** until re-read. Nothing was checked against a ROM.

Games covered: Mega Man Battle Network 3, White and Blue (US); JP Battle Network Rockman EXE 3 / EXE 3 Black.

## 1. Disassembly / code

| Resource | URL | Licence | Use for BN3 | Not confirmed |
|---|---|---|---|---|
| (none found) | n/a | n/a | No BN3 disassembly or decomp was found. A web search for "Mega Man Battle Network 3 disassembly github decomp" returned only BN1 (Silenthal/bn1) and BN6 (bn6f) | A private or unindexed project may exist |

Closest code references from sibling games (engine structure, not BN3 addresses): Silenthal/bn1 (https://github.com/Silenthal/bn1, no licence), bn6f (https://github.com/dism-exe/bn6f, see the MMBN6 plan) and our own BN4 decomp. BN3 sits between BN2 and BN4, so BN4 structures (chip table, folder, battle objects) are the best guess for BN3 layout. **Tentative.**

## 2. RAM maps, ROM maps

| Resource | URL | Licence | What it has | Not confirmed |
|---|---|---|---|---|
| Data Crystal, BN3 page | https://datacrystal.tcrf.net/wiki/Mega_Man_Battle_Network_3 | GNU FDL 1.2 (site footer, as on the BN1 page) | Fetch returned HTTP 404 | No BN3 page under this title; search results showed Data Crystal pages only for BN1 |
| Archipelago `worlds/mmbn3` | https://github.com/ArchipelagoMW/Archipelago/tree/main/worlds/mmbn3 | Repo licence not read (believed MIT; verify) | Files `BN3RomUtils.py`, `Rom.py`, `Items.py`, `Locations.py`, `Regions.py`, `lz10.py`, `data/`, plus a Lua connector `data/lua/connector_mmbn3.lua` that reads game RAM. Likely the only public place with BN3 RAM addresses (flags, items) and ROM patch offsets | Only the folder listing was read; contents (addresses, offsets) not opened. Which ROM versions it supports. Licence. **Priority lead** |
| TCRF, Mega Man Battle Network 3 | https://www.tcrf.net/Mega_Man_Battle_Network_3 | Not read | Unused/prototype content page; search snippet says it needs work | Fetch failed (HTTP 526); content not read |

No public BN3 RAM map document was found.

## 3. Text and script formats

| Resource | URL | Licence | What it has | Not confirmed |
|---|---|---|---|---|
| Prof9/TextPet plugins | https://github.com/Prof9/TextPet/tree/master/TextPet/plugins | MIT (repo, LICENSE.txt, per its page) | Char tables `bn3-utf8.tbl`, `exe3-utf8.tbl`, `bnlc-bn3-utf8.tbl`, `exeac-exe3-utf8.tbl`; game configs `mmbn3.ini`, `mmbn3s.ini` | What the `s` variant is; whether `mmbn3.ini` is a full definition (script commands, archive indexes); control-code coverage; listing may be truncated |
| Prof9/TextPet | https://github.com/Prof9/TextPet | MIT | CLI tool: extract/insert text archives, pointer updates, TPL export. README: "primarily written for the Mega Man Battle Network series", "still very much a work in progress" | BN3 is not named on the README page |
| RockmanEXEZone/MMBN-Table-Files | https://github.com/RockmanEXEZone | Not listed | "Character table files for text modding the Battle Network games" | Whether BN3 is included |
| vgperson BN3 translation revision | via https://www.therockmanexezone.com (search result, exact URL not recorded) | Not checked | Patch improving the English script; shows what text edits are possible | Exact page; licence. A binary patch: never copy |

## 4. Chip, enemy and other data tables

| Resource | URL | Licence | What it has | Not confirmed |
|---|---|---|---|---|
| StraDaMa/mmbn-chip-tables | https://github.com/StraDaMa/mmbn-chip-tables | Not stated | armips `bn3_chip_macros.asm`, `bn3_chip_table.asm` (US, 7,315 lines), `exe3_chip_table.asm` (JP). Per-chip block: six chip codes (0x00-0x05), then element, attack family/subfamily, rarity, MB cost, flags, damage, sort keys, chip type, library flags (0x06-0x13), then 0x0C bytes of icon/image/palette skipped. README offsets: US White `0x08011510`, US Blue `0x08011510`, JP White `0x08011474`, JP Blue `0x08011474` | Offsets not checked against a ROM; exact field widths; licence |
| The Rockman EXE Zone wiki | https://therockmanexezone.com/wiki/Mega_Man_Battle_Network_3 | Not checked | Fan wiki: chips, enemies, NaviCust, Style Change (URL guessed from the BN1 pattern, not opened) | Page existence; licence; numeric accuracy. Cross-check only |
| Nekomancer master chip database (2003), hosted by video-games-museum.com | https://www.video-games-museum.com/en/faqs/GameBoy%20Advance/23961-Mega-Man-Battle-Network-3-Blue-Version.pdf | Not stated; copyrighted FAQ | JP chip list: memory size, codes | Hosted copy only. Cross-check, never copy |

No enemy table, map table or battle-script documentation specific to BN3 was found.

## 5. Save format

Nothing found. Searches for a BN3 save format or editor returned only the EXE6 editor (Prof9/exe6edit-mod, https://github.com/Prof9/exe6edit-mod, BN6 JP only) and generic results. The Archipelago MMBN3 connector (see §2) reads RAM flags and may show item and flag locations; not opened. The mGBA forum thread https://forums.mgba.io/showthread.php?tid=16 mentions a save editor and e-Reader codes; not opened, game unknown. Save type and layout must come from the ROM.

## 6. Existing tools (editors, randomizers, patchers)

| Resource | URL | Licence | Relevance | Not confirmed |
|---|---|---|---|---|
| Archipelago MMBN3 world | https://github.com/ArchipelagoMW/Archipelago/tree/main/worlds/mmbn3 | See §2 | BN3 multiworld randomizer: patches the ROM and talks to an emulator through a Lua connector. Shows what has been reverse engineered | Contents not read |
| Prof9/TextPet | https://github.com/Prof9/TextPet | MIT | Text, see §3 | BN3 script support depth |
| RockmanEXEZone/Battle-Network-Sprite-Unpacker | https://github.com/RockmanEXEZone | Not listed | Unpacks and repacks BN sprite archives (C#) | Whether BN3 archives are supported |
| RockmanEXEZone/MMBN-Mod-Card-Kit | https://github.com/RockmanEXEZone | Unlicense | Custom e-Reader card transmission programs (assembly) | Games supported |
| RockmanEXEZone/chaudloader, MMBNLC-Scripts | https://github.com/RockmanEXEZone | MIT, Unlicense | Legacy Collection tools (the Collection includes BN3) | Not GBA ROM tools; BN3 specifics not checked |
| nettai | https://github.com/nettaisen/nettai | MPL-2.0 | Rollback netplay | **BN4, BN5, BN6 only** per its README; no BN3 |
| Prof9/exe6edit-mod | https://github.com/Prof9/exe6edit-mod | Not checked | BN6 save editor | BN6 only |

No BN3 save editor was found beyond the Archipelago connector.

## 7. Hazards and notes

- Anything with an unstated licence is a reference only. Nothing extracted from a ROM may enter the repo.
- TCRF returned HTTP 526 on 2026-11-29 (on 2026-11-27 the BN1 run saw agent-targeted text from it); no TCRF content was used.
- Offsets in §4 come from a summary of a README, not from checking a ROM. Re-read and verify before relying on them.
- No page read contained instructions aimed at the agent.
- Open leads, in priority order: (1) open `worlds/mmbn3/` and `connector_mmbn3.lua` in Archipelago for RAM and ROM addresses; (2) read TextPet `mmbn3.ini`; (3) verify the StraDaMa chip-table offset against a BN3 ROM; (4) look for a BN3 page on TCRF/Data Crystal once reachable.
- Read dates: all sources above, 2026-11-29.
