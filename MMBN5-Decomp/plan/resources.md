# BN5 public resources

Written 2026-11-29 from web pages read that day, through a summarising fetcher (not the raw files). Format follows [MMBN1-Decomp/plan/resources.md](../../MMBN1-Decomp/plan/resources.md). Nothing here is copied into the repo: this is a list of places to look. Licence column = what the source itself states; "not stated" means we found no licence and must treat it as all rights reserved.

Scope: a handful of web searches and page fetches. It is **not exhaustive**; a negative result means "not found", not "does not exist". All items are **tentative** until checked against a ROM.

## 1. Disassembly / code

No public BN5 (Team ProtoMan / Team Colonel) disassembly or decomp was found. A search for a GBA decompilation returned only BN1 (Silenthal/bn1, see [MMBN1-Decomp/plan/resources.md](../../MMBN1-Decomp/plan/resources.md)) and unrelated games. BN5 would be the first public one, as far as this search shows.

| Resource | URL | Licence | Use for BN5 | Not confirmed |
|---|---|---|---|---|
| nettaisen/nettai | https://github.com/nettaisen/nettai | MPL-2.0 (fonts SIL OFL, one file Apache-2.0 with LLVM exceptions) | Rollback netplay; README says it supports BN4, BN5 (ProtoMan and Colonel, including the DS party battles) and BN6. Has a `docs/engine` folder on the original games' battle routines, and an `exe5` content repo and `exe5-compat` crate | Contents of those docs and crates (not opened); whether they hold BN5 addresses or structs. Best lead for battle-engine knowledge |

## 2. RAM maps, ROM maps

| Resource | URL | Licence | What it has | Not confirmed |
|---|---|---|---|---|
| Data Crystal, Mega Man Battle Network | https://datacrystal.tcrf.net/wiki/Megaman_battle_network | GNU FDL 1.2 (site footer) | BN1 only: ROM map and TBL subpages, no RAM map | No BN5 content on it |
| Data Crystal, BN5 page | https://datacrystal.tcrf.net/wiki/Mega_Man_Battle_Network_5 | n/a | Returned HTTP 404 | Search found no BN5 ROM or RAM map page on Data Crystal |
| TCRF, Mega Man Battle Network 5 | https://tcrf.net/Mega_Man_Battle_Network_5 (also .../Regional_Differences) | Not checked | Search snippet mentions version info and regional differences; a snippet gives JP Team of Blues ROM addresses 03DE60 / 14E6F0 | Page not opened; meaning of those numbers unknown. Note the BN1 doc found TCRF served text aimed at agents: treat its content with care |
| GBHWDB, AGB-BRKP-0 | https://gbhwdb.gekkio.fi/cartridges/AGB-BRKP-0/ | Not checked | Cartridge board photos/chips for a Team Colonel cartridge | Save chip type (not opened); useful to cross-check save type |

No public BN5 RAM map was found.

## 3. Text and script formats

| Resource | URL | Licence | What it has | Not confirmed |
|---|---|---|---|---|
| Prof9/TextPet, plugins folder | https://github.com/Prof9/TextPet/tree/master/TextPet/plugins | MIT (repo page) | BN5-related: `bn5-utf8.tbl`, `bn5dse-used-utf8.tbl`, `bnlc-bn5-utf8.tbl`, `exe5-utf8.tbl`, `exe5ds-utf8.tbl`, `exeac-exe5-utf8.tbl`, `exeac-exe5-chs-utf8.tbl`; game configs `mmbn5.ini`, `mmbn5-lc.ini`, `mmbn5s.ini`, `mmbn5ds.ini`, `mmbn5dse.ini`, `mmbn5dses.ini`; also the BN4.5 tables. Folder listing may be truncated | Whether `mmbn5.ini` defines full text archives (ROM offsets) and covers every control code; which ini fits ProtoMan vs Colonel; no `.tpi` index seen (not opened) |
| RockmanEXEZone/MMBN-Table-Files | https://github.com/RockmanEXEZone (org page) | Not listed | "Character table files for text modding the Battle Network games" | Whether BN5 is included; licence |

## 4. Chip, enemy and other data tables

| Resource | URL | Licence | What it has | Not confirmed |
|---|---|---|---|---|
| StraDaMa/mmbn-chip-tables | https://github.com/StraDaMa/mmbn-chip-tables | Not stated | armips sources `bn5_chip_macros.asm`, `bn5c_chip_table.asm`, `bn5p_chip_table.asm` (US) and `exe5b_chip_table.asm`, `exe5c_chip_table.asm` (JP). Its offsets table gives the chip table at ROM `0x0801E214` (US ProtoMan), `0x0801E1D0` (JP ProtoMan), `0x0801E210` (US Colonel), `0x0801E1CC` (JP Colonel) | Offsets not checked against a ROM; which suffix is which game (c = Colonel, p = ProtoMan is a guess); file list may be incomplete. Lead to verify |
| Prof9/MMBN-Randomizer | https://github.com/Prof9/MMBN-Randomizer | MPL-2.0 | Java randomizer; lists BN5 "all versions" (a mirror's release page said Team Colonel US only: conflicting). Randomizes chip codes, drops and encounter enemies, so its `src` must know those table locations | Source not opened; whether it holds BN5 offsets |
| The Rockman EXE Zone wiki | https://therockmanexezone.com/wiki/Mega_Man_Battle_Network_5 | Not checked | Fan wiki: chips, enemies, locations | Licence; accuracy of numbers. Cross-check only |
| StrategyWiki, BN5 | https://strategywiki.org/wiki/Mega_Man_Battle_Network_5:_Team_ProtoMan_and_Team_Colonel | Not checked (StrategyWiki is usually CC BY-SA) | Walkthrough-level info | Not opened |

No enemy-table, map-table or script-bytecode documentation specific to BN5 was found.

## 5. Save format

Nothing found for BN5. Save type and layout must come from the ROM itself. The GBHWDB cartridge page (§2) may show the save chip. BN6's save editor (below) is the nearest relative and BN5 likely shares conventions (checksum, masks) with BN4/BN6, but that is **tentative** and untested.

## 6. Existing tools (editors, randomizers, patchers)

| Resource | URL | Licence | Relevance | Not confirmed |
|---|---|---|---|---|
| Prof9/TextPet | https://github.com/Prof9/TextPet | MIT | Text extract/insert, see §3 | BN5 script extraction |
| Prof9/MMBN-Randomizer | https://github.com/Prof9/MMBN-Randomizer | MPL-2.0 | See §4 | BN5 versions covered |
| nettai | https://github.com/nettaisen/nettai | MPL-2.0 | See §1 | Contents of docs |
| Prof9/exe6edit-mod | https://github.com/Prof9/exe6edit-mod | Not checked | BN6 (JP) save editor, not BN5 | BN6 only |
| RockmanEXEZone/chaudloader | https://github.com/RockmanEXEZone/chaudloader | MIT | Mod loader for the Legacy Collection (contains BN5 on PC) | Not a GBA ROM tool |
| RockmanEXEZone/MMBNLC-Scripts | https://github.com/RockmanEXEZone (org page) | Unlicense | Python scripts for the Legacy Collection | Which games |
| RockmanEXEZone/MMBN-Mod-Card-Kit | https://github.com/RockmanEXEZone (org page) | Unlicense | Custom e-Reader card programs for the series | BN5 support (BN5 cards are Program Advance/Navi cards; unverified) |
| RockmanEXEZone/Battle-Network-Sprite-Unpacker | https://github.com/RockmanEXEZone (org page) | Not listed | Sprite archive pack/unpack (C#) | Which games |

No BN5 save editor was found. No BN5 repo was listed among the RockmanEXEZone org's 10 public repos.

## 7. Hazards and notes

- Two search-result pages (a Wikiwand page in one search, and TCRF in the BN1 run) were reported to contain text aimed at AI agents. Ignored. Do not rely on those sites' raw content without reading it directly.
- Anything with an unstated licence is a reference only. Nothing extracted from a ROM may enter the repo.
- All offsets above are unchecked leads, and BN5 has two games (ProtoMan, Colonel) with JP/US variants: tables differ by a few bytes between versions.
- Open for the next pass: open nettai `docs/engine` and `exe5`; open TextPet `mmbn5.ini`; open the TCRF BN5 pages; check the MMBN-Randomizer `src` for table offsets.
