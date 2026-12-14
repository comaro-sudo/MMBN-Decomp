# PC port: cached ROM refresh on a new patch (2026-12-14)

Branch `claude-agent/pc-fix`. Fixes the open item of [pc-e2-launcher-settings.md](pc-e2-launcher-settings.md): a release with a new `.bps`
did not rebuild `violet-eclipse-<rs|bm>.gba`.

## Design

- After a successful setup, `violet-eclipse-<key>.patch` is written next to the cache: `bps_crc32=<hex>`, the CRC-32 of the `.bps`
  without its 4-byte footer. (The CRC-32 of a whole BPS file is a constant, 0x2144df1c, because the file ends with its own CRC, so the
  footer value is the identity.)
- The clean ROM path is remembered in `mmbn4.ini` as `clean_rs=` / `clean_bm=` (written by the first-run window and `--setup`).
- At start, with a cached ROM and no ROM argument, `romsetup_refresh()` compares the installed `.bps` with the record:
  - same: nothing happens. No record: the cache is accepted when its CRC-32 equals the target CRC-32 in the BPS footer (caches made before
    this check), and the record is written.
  - different, clean ROM known and its SHA-1 still matches that version: the cache is rebuilt (`.tmp` file, then rename; the old cache is
    replaced only after the new one passed the BPS CRCs and, if `RELEASE-SHA1.txt` is there, its SHA-1).
  - different, clean ROM missing or no longer clean: the setup window opens with the reason and asks for the ROM (only the version being
    updated is accepted). Cancelling, or any failure, keeps the old cache and starts the game with it.
- Test hook: `mmbn4.exe --refresh DIR [ROM]` (headless; prints `CURRENT`, `REFRESHED`, `NEED_ROM` or `FAILED`).

## Tests (x64 exe, temp dirs via `MMBN4_DATA_DIR` / `MMBN4_PATCH_DIR`, live `%APPDATA%` untouched)

Patch A = `python patch/build.py rs` (patch CRC b4592520), patch B = `... rs --hello` (26f9788a); only their `.bps` were copied to temp folders.

| Case | Result |
|---|---|
| Setup with A, refresh with A | `CURRENT`, cache unchanged (SHA-1 bd024653...) |
| Refresh with B, clean ROM present | `REFRESHED`, cache = B's ROM (686a2d20...), record 26f9788a; again with B: `CURRENT` |
| New patch, clean ROM deleted | `NEED_ROM` with message, old cache kept |
| New patch, clean path now holds the JP ROM | `NEED_ROM` ("not a clean US ... ROM"), old cache kept |
| New patch, corrupted `.bps` (one bit) | `FAILED` ("patch file is damaged (CRC)"), old cache and record kept; the genuine B afterwards refreshes |
| Cache without a record, `.bps` that produced it | `CURRENT`, record written |
| Cache without a record, other `.bps`, no clean path | `NEED_ROM` |
| Full app, patch B, clean ROM present | silent rebuild, game starts with the new ROM |
| Full app, stale cache, clean ROM gone, cancel (`--launcher-shot`) | log "keeping the current ROM", game starts with the old cache |
| Full app, stale cache, scripted pick of a Blue Moon ROM | message "That is Blue Moon, but Red Sun is being updated", old cache runs |

Not tested by hand: the file dialog in the update window (same code as first run).
