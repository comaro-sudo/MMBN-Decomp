# Legacy Collection saves (Switch / PS4 / Steam): research, 2026-12-13

**Status: documented gap. Not implemented in the save manager (E-1c).**

Method: public web search only; no game data or saves were fetched or read.

Findings:
- No public documentation of the Battle Network Legacy Collection save format was found (file layout, container, or whether the GBA SRAM is stored as-is inside it).
- Steam saves are reported to carry a checksum and the Steam ID, verified at load; a save from another account, or an edited one, is ignored ([Steam guide](https://steamcommunity.com/sharedfiles/filedetails/?id=2987226338), unverified second-hand).
- The only save path found (`%AppData%\Roaming\MegaMan`) belongs to the separate Mega Man Legacy Collection; it is not confirmed for Battle Network.
- Switch and PS4 saves live in console-protected storage (Nintendo's transfer guidance covers console-to-console only); no export route to a file is documented.

Consequence: the importer cannot recognise or validate this format, so it refuses such files with its normal "magic missing / too small" message. Players therefore cannot bring a Legacy Collection save over for now. To revisit: if the community documents the container, add a reader in `mgr.rs` and `savemgr.c` that unwraps it to the 32 KB SRAM; everything after that (validation, backup, export) already works.
