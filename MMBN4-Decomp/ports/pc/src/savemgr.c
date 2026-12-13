#include "savemgr.h"

#include <SDL3/SDL.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SRAM_USED 0x73D2
#define KEY_AT 0x1554
#define SHIFT_AT 0x1550
#define BLOCK_BASE 0x2130
#define SPS_SRAM 0x10000

static const char* MAGIC = "ROCKMANEXE4 20031022";

static uint32_t rd32(const uint8_t* d, size_t o) {
    return (uint32_t) d[o] | (uint32_t) d[o + 1] << 8 | (uint32_t) d[o + 2] << 16 | (uint32_t) d[o + 3] << 24;
}
static uint16_t rd16(const uint8_t* d, size_t o) { return (uint16_t) (d[o] | d[o + 1] << 8); }

static void seterr(char* err, size_t n, const char* fmt, ...) {
    if (!err || !n) return;
    va_list ap;
    va_start(ap, fmt);
    SDL_vsnprintf(err, n, fmt, ap);
    va_end(ap);
}

bool savemgr_validate(const uint8_t* d, size_t n, SaveInfo* info, char* err, size_t errlen) {
    if (n < SRAM_USED) {
        seterr(err, errlen, "too small to be a BN4 save (%u bytes)", (unsigned) n);
        return false;
    }
    if (n != SAVEMGR_SIZE && n != SPS_SRAM) {
        seterr(err, errlen, "unexpected save size %u (expected 32768)", (unsigned) n);
        return false;
    }
    uint8_t* dec = (uint8_t*) SDL_malloc(SRAM_USED);
    if (!dec) return false;
    uint8_t key = d[KEY_AT];
    for (int i = 0; i < SRAM_USED; ++i) dec[i] = d[i] ^ key;
    memcpy(dec + KEY_AT, d + KEY_AT, 4);

    size_t blk = BLOCK_BASE + (rd32(dec, SHIFT_AT) & 0x1FE);
    size_t prog = blk + 0x84;
    bool ok = false;
    if (prog + 0x60 > SRAM_USED || blk + 0x118 + 0x3E0 > SRAM_USED) {
        seterr(err, errlen, "invalid save layout");
    } else if (memcmp(dec + prog + 0x54, MAGIC, 20) != 0) {
        seterr(err, errlen, "magic number missing (not a BN4 save, or corrupted)");
    } else {
        uint32_t total = 0, stored = rd32(dec, prog + 0x34);
        for (size_t i = 0; i < SRAM_USED; ++i)
            if (i < prog + 0x34 || i >= prog + 0x38) total += dec[i];
        const char* ver = NULL;
        const char* code = NULL;
        if (total + 0x16 == stored) { ver = "Red Sun"; code = "B4WE"; }
        else if (total + 0x22 == stored) { ver = "Blue Moon"; code = "B4BE"; }
        if (!ver) {
            seterr(err, errlen, "checksum mismatch (the save is corrupted or from another game)");
        } else {
            ok = true;
            if (info) {
                const uint8_t* fl = dec + blk + 0x118;
                info->version = ver;
                info->code = code;
                info->playthrough = dec[prog + 0xD] + 1u;
                info->frames = rd32(dec, prog + 0x2C);
                info->zenny = rd32(dec, blk + 0x74);
                info->bugfrags = rd32(dec, blk + 0x78);
                info->souls = 0;
                info->library = 0;
                for (int i = 0; i < 12; ++i) {
                    int n2 = 0x17 + i;
                    if (fl[n2 >> 3] & (0x80 >> (n2 & 7))) info->souls++;
                }
                for (int i = 0; i < 512; ++i) {
                    int n2 = 0x16C0 + i;
                    if (fl[n2 >> 3] & (0x80 >> (n2 & 7))) info->library++;
                }
            }
        }
    }
    SDL_free(dec);
    return ok;
}

/* ---- SharkPort ---- */

static bool sps_unwrap(const uint8_t* d, size_t n, size_t* off, size_t* len) {
    if (n < 17 || memcmp(d + 4, "SharkPortSave", 13) != 0) return false;
    size_t p = 4 + (size_t) rd32(d, 0) + 4;
    for (int i = 0; i < 3; ++i) {
        if (p + 4 > n) return (*off = 0, *len = (size_t) -1, true);
        p += 4 + (size_t) rd32(d, p);
    }
    if (p + 4 > n) return (*off = 0, *len = (size_t) -1, true);
    size_t size = rd32(d, p);
    p += 4;
    if (size < 0x1C || p + size > n) return (*off = 0, *len = (size_t) -1, true);  /* truncated */
    *off = p + 0x1C;
    *len = size - 0x1C;
    return true;
}

bool savemgr_load_any(const char* path, uint8_t** sav, SaveInfo* info, char* err, size_t errlen) {
    size_t n = 0;
    uint8_t* raw = (uint8_t*) SDL_LoadFile(path, &n);
    if (!raw) {
        seterr(err, errlen, "cannot read %s", path);
        return false;
    }
    const uint8_t* d = raw;
    size_t off = 0, len = n;
    size_t so, sl;
    if (sps_unwrap(raw, n, &so, &sl)) {
        if (sl == (size_t) -1) {
            seterr(err, errlen, "truncated SharkPort file");
            SDL_free(raw);
            return false;
        }
        off = so;
        len = sl;
    }
    d += off;
    if (len > SAVEMGR_SIZE) len = SAVEMGR_SIZE;
    SaveInfo tmp;
    if (!savemgr_validate(d, len, info ? info : &tmp, err, errlen)) {
        SDL_free(raw);
        return false;
    }
    *sav = (uint8_t*) SDL_malloc(SAVEMGR_SIZE);
    memcpy(*sav, d, len);
    SDL_free(raw);
    return true;
}

static uint32_t crc32_of(const uint8_t* d, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; ++i) {
        c ^= d[i];
        for (int k = 0; k < 8; ++k) c = (c & 1) ? (c >> 1) ^ 0xEDB88320u : c >> 1;
    }
    return ~c;
}

static void put32(uint8_t* o, size_t* p, uint32_t v) {
    for (int i = 0; i < 4; ++i) o[(*p)++] = (uint8_t) (v >> (8 * i));
}
static void putstr(uint8_t* o, size_t* p, const char* s) {
    size_t n = strlen(s);
    put32(o, p, (uint32_t) n);
    memcpy(o + *p, s, n);
    *p += n;
}

bool savemgr_to_sps(const uint8_t* sav, const SaveInfo* info, uint8_t** out, size_t* outlen) {
    bool rs = !strcmp(info->version, "Red Sun");
    const char* title = rs ? "MEGAMANBN4RS" : "MEGAMANBN4BM";
    SDL_Time t = 0;
    SDL_DateTime dt;
    SDL_GetCurrentTime(&t);
    SDL_TimeToDateTime(t, &dt, false);
    char date[40];
    SDL_snprintf(date, sizeof date, "%02d/%02d/%04d %02d:%02d:%02d %s.m.", dt.day, dt.month, dt.year,
                 (dt.hour + 11) % 12 + 1, dt.minute, dt.second, dt.hour < 12 ? "a" : "p");
    uint8_t* o = (uint8_t*) SDL_calloc(1, 256 + SPS_SRAM);
    size_t p = 0;
    putstr(o, &p, "SharkPortSave");
    put32(o, &p, 0x000F0000u);
    putstr(o, &p, title);
    putstr(o, &p, date);
    putstr(o, &p, "MMBN4 Violet Eclipse");
    put32(o, &p, 0x1C + SPS_SRAM);
    memcpy(o + p, title, 12); p += 12;
    memcpy(o + p, info->code, 4); p += 4;
    o[p++] = 0; o[p++] = 0;
    o[p++] = rs ? 0x78 : 0xA3; o[p++] = 0x30;
    put32(o, &p, 1);
    put32(o, &p, 0);
    memcpy(o + p, sav, SAVEMGR_SIZE);  /* rest of the 64 KB stays zero */
    uint32_t c = crc32_of(o + p, SPS_SRAM);
    p += SPS_SRAM;
    put32(o, &p, c);
    *out = o;
    *outlen = p;
    return true;
}

/* ---- paths, backups ---- */

static void join(char* out, size_t n, const char* dir, const char* name) {
    size_t l = strlen(dir);
    bool sep = l > 0 && (dir[l - 1] == '/' || dir[l - 1] == '\\');
    SDL_snprintf(out, n, "%s%s%s", dir, sep ? "" : "/", name);
}

static bool is_code(const char* s) {
    if (strlen(s) != 4) return false;
    for (int i = 0; i < 4; ++i)
        if (!SDL_isalnum((unsigned char) s[i])) return false;
    return true;
}

static bool write_atomic(const char* path, const uint8_t* d, size_t n) {
    char tmp[1100];
    SDL_snprintf(tmp, sizeof tmp, "%s.tmp", path);
    if (!SDL_SaveFile(tmp, d, n)) return false;
    if (!SDL_RenamePath(tmp, path)) {
        SDL_RemovePath(tmp);
        return false;
    }
    return true;
}

typedef struct {
    char names[SAVEMGR_MAX_BACKUPS * 4][64];
    int n;
    char prefix[8];
} Names;

static SDL_EnumerationResult enum_cb(void* ud, const char* dirname, const char* fname) {
    (void) dirname;
    Names* nm = (Names*) ud;
    size_t l = strlen(fname);
    if (l < 6 || l >= 64 || strcmp(fname + l - 4, ".sav") != 0 || fname[4] != '_') return SDL_ENUM_CONTINUE;
    if (nm->prefix[0] && strncmp(fname, nm->prefix, 4) != 0) return SDL_ENUM_CONTINUE;
    if (nm->n < SAVEMGR_MAX_BACKUPS * 4) strcpy(nm->names[nm->n++], fname);
    return SDL_ENUM_CONTINUE;
}

static int cmp_str(const void* a, const void* b) { return strcmp((const char*) a, (const char*) b); }

static void backup_names(const char* dir, const char* code, Names* nm) {
    char bdir[1100];
    join(bdir, sizeof bdir, dir, "backups");
    nm->n = 0;
    nm->prefix[0] = 0;
    if (code) SDL_strlcpy(nm->prefix, code, sizeof nm->prefix);
    SDL_EnumerateDirectory(bdir, enum_cb, nm);
    qsort(nm->names, (size_t) nm->n, 64, cmp_str);  /* oldest first */
}

bool savemgr_backup(const char* dir, const char* code, int keep, bool dedupe, char* made, size_t madelen) {
    if (made && madelen) made[0] = 0;
    char src[1100], bdir[1100];
    snprintf(src, sizeof src, "%s%s%s.sav", dir, (dir[0] && dir[strlen(dir) - 1] != '/' && dir[strlen(dir) - 1] != '\\') ? "/" : "", code);
    size_t n = 0;
    uint8_t* cur = (uint8_t*) SDL_LoadFile(src, &n);
    if (!cur) return false;
    join(bdir, sizeof bdir, dir, "backups");
    SDL_CreateDirectory(bdir);
    Names* nm = (Names*) SDL_malloc(sizeof(Names));
    backup_names(dir, code, nm);
    bool result = true;
    if (dedupe && nm->n > 0) {
        char last[1200];
        char rel[80];
        SDL_snprintf(rel, sizeof rel, "backups/%s", nm->names[nm->n - 1]);
        join(last, sizeof last, dir, rel);
        size_t ln = 0;
        uint8_t* prev = (uint8_t*) SDL_LoadFile(last, &ln);
        bool same = prev && ln == n && memcmp(prev, cur, n) == 0;
        SDL_free(prev);
        if (same) {
            SDL_free(cur);
            SDL_free(nm);
            return true;
        }
    }
    SDL_Time t = 0;
    SDL_DateTime dt;
    SDL_GetCurrentTime(&t);
    SDL_TimeToDateTime(t, &dt, false);
    char name[64], dst[1200];
    for (int k = 0;; ++k) {
        if (k == 0) SDL_snprintf(name, sizeof name, "%s_%04d%02d%02d-%02d%02d%02d.sav", code, dt.year, dt.month, dt.day, dt.hour, dt.minute, dt.second);
        else SDL_snprintf(name, sizeof name, "%s_%04d%02d%02d-%02d%02d%02d_%03d.sav", code, dt.year, dt.month, dt.day, dt.hour, dt.minute, dt.second, k);
        char rel[80];
        SDL_snprintf(rel, sizeof rel, "backups/%s", name);
        join(dst, sizeof dst, dir, rel);
        SDL_PathInfo pi;
        if (!SDL_GetPathInfo(dst, &pi)) break;
    }
    if (!write_atomic(dst, cur, n)) result = false;
    else {
        if (made) SDL_strlcpy(made, name, madelen);
        backup_names(dir, code, nm);
        for (int i = 0; i < nm->n - keep; ++i) {
            char rel[80], p[1200];
            SDL_snprintf(rel, sizeof rel, "backups/%s", nm->names[i]);
            join(p, sizeof p, dir, rel);
            SDL_RemovePath(p);
        }
    }
    SDL_free(cur);
    SDL_free(nm);
    return result;
}

int savemgr_backup_all(const char* dir, int keep, bool dedupe) {
    static const char* codes[] = { "B4WE", "B4BE" };
    int made = 0;
    for (int i = 0; i < 2; ++i) {
        char name[64];
        if (savemgr_backup(dir, codes[i], keep, dedupe, name, sizeof name) && name[0]) {
            SDL_Log("save backup: %s", name);
            ++made;
        }
    }
    return made;
}

int savemgr_list_backups(const char* dir, SaveBackup* out, int max) {
    Names* nm = (Names*) SDL_malloc(sizeof(Names));
    backup_names(dir, NULL, nm);
    int cnt = 0;
    for (int i = nm->n - 1; i >= 0 && cnt < max; --i) {  /* newest first */
        SaveBackup* b = &out[cnt++];
        memset(b, 0, sizeof *b);
        SDL_strlcpy(b->name, nm->names[i], sizeof b->name);
        char rel[80], p[1200], err[8];
        SDL_snprintf(rel, sizeof rel, "backups/%s", nm->names[i]);
        join(p, sizeof p, dir, rel);
        uint8_t* d = NULL;
        b->valid = savemgr_load_any(p, &d, &b->info, err, sizeof err);
        SDL_free(d);
    }
    SDL_free(nm);
    return cnt;
}

static bool safe_name(const char* n) {
    return n[0] && !strchr(n, '/') && !strchr(n, '\\') && !strstr(n, "..");
}

bool savemgr_restore(const char* dir, const char* backup_name, char* err, size_t errlen) {
    if (!safe_name(backup_name)) {
        seterr(err, errlen, "bad backup name");
        return false;
    }
    char rel[96], p[1200], live[1200];
    SDL_snprintf(rel, sizeof rel, "backups/%s", backup_name);
    join(p, sizeof p, dir, rel);
    uint8_t* sav = NULL;
    SaveInfo info;
    char why[160];
    if (!savemgr_load_any(p, &sav, &info, why, sizeof why)) {
        seterr(err, errlen, "backup refused: %s", why);
        return false;
    }
    char nm[16];
    SDL_snprintf(nm, sizeof nm, "%s.sav", info.code);
    join(live, sizeof live, dir, nm);
    savemgr_backup(dir, info.code, SAVEMGR_KEEP, false, NULL, 0);  /* current save first */
    bool ok = write_atomic(live, sav, SAVEMGR_SIZE);
    if (!ok) seterr(err, errlen, "could not write %s", live);
    SDL_free(sav);
    return ok;
}

bool savemgr_request_restore(const char* dir, const char* backup_name, char* err, size_t errlen) {
    if (!safe_name(backup_name)) {
        seterr(err, errlen, "bad backup name");
        return false;
    }
    char rel[96], p[1200], why[160];
    SDL_snprintf(rel, sizeof rel, "backups/%s", backup_name);
    join(p, sizeof p, dir, rel);
    uint8_t* sav = NULL;
    if (!savemgr_load_any(p, &sav, NULL, why, sizeof why)) {
        seterr(err, errlen, "backup refused: %s", why);
        return false;
    }
    SDL_free(sav);
    char pend[1200];
    join(pend, sizeof pend, dir, "restore.pending");
    if (!SDL_SaveFile(pend, backup_name, strlen(backup_name))) {
        seterr(err, errlen, "could not write restore.pending");
        return false;
    }
    return true;
}

bool savemgr_apply_pending(const char* dir, char* msg, size_t msglen) {
    char pend[1200];
    join(pend, sizeof pend, dir, "restore.pending");
    size_t n = 0;
    char* name = (char*) SDL_LoadFile(pend, &n);
    if (!name) return false;
    char nm[80] = { 0 };
    memcpy(nm, name, n < 79 ? n : 79);
    SDL_free(name);
    SDL_RemovePath(pend);
    char err[200];
    bool ok = savemgr_restore(dir, nm, err, sizeof err);
    seterr(msg, msglen, ok ? "restored %s" : "pending restore failed: %s", ok ? nm : err);
    return ok;
}

bool savemgr_import(const char* dir, const char* src, bool force, char* msg, size_t msglen) {
    (void) force;
    uint8_t* sav = NULL;
    SaveInfo info;
    char why[160];
    if (!savemgr_load_any(src, &sav, &info, why, sizeof why)) {
        seterr(msg, msglen, "refused: %s", why);
        return false;
    }
    SDL_CreateDirectory(dir);
    savemgr_backup(dir, info.code, SAVEMGR_KEEP, false, NULL, 0);
    char nm[16], live[1200];
    SDL_snprintf(nm, sizeof nm, "%s.sav", info.code);
    join(live, sizeof live, dir, nm);
    bool ok = write_atomic(live, sav, SAVEMGR_SIZE);
    if (ok) seterr(msg, msglen, "imported %s save (%d/12 Souls)", info.version, info.souls);
    else seterr(msg, msglen, "could not write %s", live);
    SDL_free(sav);
    return ok;
}

bool savemgr_export(const char* dir, const char* code_or_file, const char* dst, char* msg, size_t msglen) {
    char src[1200];
    if (is_code(code_or_file)) {
        char nm[16];
        SDL_snprintf(nm, sizeof nm, "%s.sav", code_or_file);
        join(src, sizeof src, dir, nm);
    } else {
        SDL_strlcpy(src, code_or_file, sizeof src);
    }
    uint8_t* sav = NULL;
    SaveInfo info;
    char why[160];
    if (!savemgr_load_any(src, &sav, &info, why, sizeof why)) {
        seterr(msg, msglen, "refused: %s", why);
        return false;
    }
    size_t l = strlen(dst);
    bool sps = l > 4 && SDL_strcasecmp(dst + l - 4, ".sps") == 0;
    bool ok;
    if (sps) {
        uint8_t* o = NULL;
        size_t on = 0;
        savemgr_to_sps(sav, &info, &o, &on);
        ok = SDL_SaveFile(dst, o, on);
        SDL_free(o);
    } else {
        ok = SDL_SaveFile(dst, sav, SAVEMGR_SIZE);
    }
    seterr(msg, msglen, ok ? "exported %s" : "could not write %s", dst);
    SDL_free(sav);
    return ok;
}

bool savemgr_open_folder(const char* dir) {
    char url[1200];
    SDL_CreateDirectory(dir);
    SDL_snprintf(url, sizeof url, "file:///%s", dir);
    for (char* c = url; *c; ++c)
        if (*c == '\\') *c = '/';
    return SDL_OpenURL(url);
}

/* ---- test CLI: mmbn4.exe --savemgr DIR CMD ... ---- */

int savemgr_cli(int argc, char** argv) {
    if (argc < 4) {
        fprintf(stderr, "usage: mmbn4 --savemgr DIR list|backup|restore NAME|import FILE|export CODE|FILE DST|info CODE|FILE\n");
        return 2;
    }
    const char* dir = argv[2];
    const char* cmd = argv[3];
    char msg[300];
    if (!strcmp(cmd, "list")) {
        SaveBackup* b = (SaveBackup*) SDL_malloc(sizeof(SaveBackup) * SAVEMGR_MAX_BACKUPS);
        int n = savemgr_list_backups(dir, b, SAVEMGR_MAX_BACKUPS);
        for (int i = 0; i < n; ++i)
            printf("%s %s\n", b[i].name, b[i].valid ? b[i].info.version : "INVALID");
        printf("%d backups\n", n);
        SDL_free(b);
        return 0;
    }
    if (!strcmp(cmd, "backup")) {
        int n = savemgr_backup_all(dir, SAVEMGR_KEEP, argc > 4 && !strcmp(argv[4], "--dedupe"));
        printf("%d backups made\n", n);
        return 0;
    }
    if (!strcmp(cmd, "restore") && argc > 4) {
        bool ok = savemgr_restore(dir, argv[4], msg, sizeof msg);
        printf("%s\n", ok ? "restored" : msg);
        return ok ? 0 : 1;
    }
    if (!strcmp(cmd, "request-restore") && argc > 4) {
        bool ok = savemgr_request_restore(dir, argv[4], msg, sizeof msg);
        if (ok) ok = savemgr_apply_pending(dir, msg, sizeof msg);
        printf("%s\n", msg);
        return ok ? 0 : 1;
    }
    if (!strcmp(cmd, "import") && argc > 4) {
        bool ok = savemgr_import(dir, argv[4], false, msg, sizeof msg);
        printf("%s\n", msg);
        return ok ? 0 : 1;
    }
    if (!strcmp(cmd, "export") && argc > 5) {
        bool ok = savemgr_export(dir, argv[4], argv[5], msg, sizeof msg);
        printf("%s\n", msg);
        return ok ? 0 : 1;
    }
    if (!strcmp(cmd, "info") && argc > 4) {
        char p[1200];
        if (is_code(argv[4])) { char nm[16]; SDL_snprintf(nm, sizeof nm, "%s.sav", argv[4]); join(p, sizeof p, dir, nm); }
        else SDL_strlcpy(p, argv[4], sizeof p);
        uint8_t* s = NULL;
        SaveInfo i;
        if (!savemgr_load_any(p, &s, &i, msg, sizeof msg)) { printf("refused: %s\n", msg); return 1; }
        SDL_free(s);
        printf("%s [%s] playthrough %u time %u:%02u:%02u zenny %u souls %d/12 library %d/512\n", i.version, i.code,
               i.playthrough, i.frames / 60 / 3600, i.frames / 60 / 60 % 60, i.frames / 60 % 60, i.zenny, i.souls, i.library);
        return 0;
    }
    fprintf(stderr, "unknown command %s\n", cmd);
    return 2;
}
