/* E-1 save manager for the PC port: validation, automatic and manual backups,
 * restore, import and export (.sav, SharkPort .sps, 3DS / Wii U saves).
 * Same rules as the Rust `mmbn-save` tool (decomp/tools/rust/mmbn-save/src/mgr.rs):
 * backups are <dir>/backups/<CODE>_<YYYYMMDD>-<HHMMSS>[_nnn].sav (UTC), a save is
 * accepted only if the game's magic and checksum check passes (docs/re/save-and-flags.md).
 * Plain C on SDL3 file functions: no runtime dependency on another exe. */
#ifndef MMBN4_PC_SAVEMGR_H
#define MMBN4_PC_SAVEMGR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SAVEMGR_SIZE 0x8000
#define SAVEMGR_KEEP 10
#define SAVEMGR_MAX_BACKUPS 64

typedef struct {
    const char* version;  /* "Red Sun" / "Blue Moon" */
    const char* code;     /* "B4WE" / "B4BE" */
    uint32_t playthrough, frames, zenny, bugfrags;
    int souls, library;   /* souls out of 12; Library chips out of 512 */
} SaveInfo;

typedef struct {
    char name[64];        /* file name inside backups/ */
    SaveInfo info;
    bool valid;
} SaveBackup;

/* Validates a raw save image (size, magic, checksum). On failure writes a short reason to err. */
bool savemgr_validate(const uint8_t* d, size_t n, SaveInfo* info, char* err, size_t errlen);
/* Loads .sav / .sps from disk and validates; *sav receives SAVEMGR_SIZE bytes (SDL_free it). */
bool savemgr_load_any(const char* path, uint8_t** sav, SaveInfo* info, char* err, size_t errlen);
/* Builds a SharkPort file from a validated 32 KB save; *out is SDL_malloc'd. */
bool savemgr_to_sps(const uint8_t* sav, const SaveInfo* info, uint8_t** out, size_t* outlen);

/* Copies <dir>/<code>.sav to backups/. dedupe: skip if identical to the newest backup.
 * Keeps the newest `keep`. Returns true if a file was made (name in made) or skipped on purpose (made = ""). */
bool savemgr_backup(const char* dir, const char* code, int keep, bool dedupe, char* made, size_t madelen);
/* Backs up every live save found in dir. Returns the number of backups made. */
int savemgr_backup_all(const char* dir, int keep, bool dedupe);
/* Newest first. */
int savemgr_list_backups(const char* dir, SaveBackup* out, int max);
/* Validates the backup, backs up the current save, then replaces it. Use only while the emulator is
 * not holding the save (see savemgr_request_restore). */
bool savemgr_restore(const char* dir, const char* backup_name, char* err, size_t errlen);
/* The running emulator rewrites the save on exit, so the app asks for a restore and applies it at the
 * next boot, before the emulator opens the save. */
bool savemgr_request_restore(const char* dir, const char* backup_name, char* err, size_t errlen);
bool savemgr_apply_pending(const char* dir, char* msg, size_t msglen);
bool savemgr_import(const char* dir, const char* src, bool force, char* msg, size_t msglen);
bool savemgr_export(const char* dir, const char* code_or_file, const char* dst, char* msg, size_t msglen);
bool savemgr_open_folder(const char* dir);

/* "--savemgr DIR CMD ..." command line used by the tests; returns the exit code. */
int savemgr_cli(int argc, char** argv);

#endif
