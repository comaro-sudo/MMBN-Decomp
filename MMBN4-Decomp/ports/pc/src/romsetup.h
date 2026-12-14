/* E-2a ROM setup for the PC port: identify a clean US ROM by SHA-1, apply the Violet Eclipse
 * .bps (BPS format, applied in C, no library), verify the result and cache the patched ROM
 * next to the config. No ROM bytes are shipped or committed: the player's ROM is read, the
 * result is written only into the player's own data folder. */
#ifndef MMBN4_PC_ROMSETUP_H
#define MMBN4_PC_ROMSETUP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ROMSETUP_VERSIONS 2  /* 0 = Red Sun, 1 = Blue Moon */

typedef struct {
    const char* key;        /* "rs" / "bm": file names bn4_<key>_overhaul.bps */
    const char* name;       /* "Red Sun" / "Blue Moon" */
    const char* clean_sha1; /* clean US ROM, same values as patch/build.py */
} RomVersion;

extern const RomVersion ROMSETUP_VERSION[ROMSETUP_VERSIONS];

/* SHA-1 (lowercase hex, 41 bytes with the NUL). */
void romsetup_sha1(const uint8_t* d, size_t n, char hex[41]);
/* Applies a BPS patch. On success *out is SDL_malloc'd (SDL_free it). Checks the three CRC-32s. */
bool romsetup_bps_apply(const uint8_t* patch, size_t plen, const uint8_t* src, size_t slen,
                        uint8_t** out, size_t* olen, char* err, size_t errlen);
/* Returns 0 / 1 when the file is a clean US ROM of that version, -1 otherwise (err says why). */
int romsetup_identify(const char* path, char hex[41], char* err, size_t errlen);
/* Where the patched ROM of a version is cached: <data_dir>violet-eclipse-<key>.gba */
void romsetup_cache_path(const char* data_dir, int ver, char* out, size_t n);
/* Finds bn4_<key>_overhaul.bps (env MMBN4_PATCH_DIR, next to the exe, patches/, the data dir, build/release,
 * build); on success also sets sums to RELEASE-SHA1.txt in the same folder or "" if absent. */
bool romsetup_find_patch(const char* data_dir, int ver, char* bps, size_t n, char* sums, size_t nsums);
/* Applies the patch to the clean ROM at src_path and writes the cache. verified is set when the result
 * matched the SHA-1 list of the release (otherwise only the BPS CRC-32 guarantees it). */
bool romsetup_build(const char* data_dir, int ver, const char* src_path, bool* verified, char* msg, size_t msglen);
/* True if the cache exists (and, when `deep`, its size is plausible). */
bool romsetup_cached(const char* data_dir, int ver);

/* The patch identity recorded next to the cache: <data_dir>violet-eclipse-<key>.patch holds
 * "bps_crc32=<hex>", the CRC-32 of the .bps file that built the cache. */
typedef enum {
    RS_CURRENT,    /* the cache was built by the .bps that is installed now (or there is no cache/patch to compare) */
    RS_REFRESHED,  /* a new .bps was found and the cache was rebuilt from the remembered clean ROM */
    RS_NEED_ROM,   /* a new .bps was found but the clean ROM is gone or changed: ask the player (msg says why) */
    RS_FAILED      /* the rebuild failed (msg says why); the old cache is untouched */
} RsRefresh;
/* Compares the installed .bps with the one recorded for the cache and, when they differ, rebuilds from
 * clean_path (SHA-1 is checked again). The old cache stays until the new one is verified and written. */
RsRefresh romsetup_refresh(const char* data_dir, int ver, const char* clean_path, char* msg, size_t msglen);

/* "--setup DIR ROM" test command: identify + patch + cache in DIR. Returns the exit code. */
int romsetup_cli(int argc, char** argv);

#endif
