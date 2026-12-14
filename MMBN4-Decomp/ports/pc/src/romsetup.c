#include "romsetup.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

const RomVersion ROMSETUP_VERSION[ROMSETUP_VERSIONS] = {
    { "rs", "Red Sun", "a97e96a7da03abd70f7953328e511b9fa29179f1" },
    { "bm", "Blue Moon", "5e017c803ddc768efb8010314b46bc17e9757f71" },
};

/* ---------- SHA-1 ---------- */
typedef struct { uint32_t h[5]; uint64_t len; uint8_t buf[64]; size_t n; } Sha1;

static uint32_t rol(uint32_t v, int s) { return (v << s) | (v >> (32 - s)); }

static void sha1_block(Sha1* s, const uint8_t* p) {
    uint32_t w[80];
    for (int i = 0; i < 16; ++i)
        w[i] = ((uint32_t) p[i * 4] << 24) | ((uint32_t) p[i * 4 + 1] << 16) | ((uint32_t) p[i * 4 + 2] << 8) | p[i * 4 + 3];
    for (int i = 16; i < 80; ++i) w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    uint32_t a = s->h[0], b = s->h[1], c = s->h[2], d = s->h[3], e = s->h[4];
    for (int i = 0; i < 80; ++i) {
        uint32_t f, k;
        if (i < 20)      { f = (b & c) | (~b & d); k = 0x5A827999; }
        else if (i < 40) { f = b ^ c ^ d; k = 0x6ED9EBA1; }
        else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDC; }
        else             { f = b ^ c ^ d; k = 0xCA62C1D6; }
        uint32_t t = rol(a, 5) + f + e + k + w[i];
        e = d; d = c; c = rol(b, 30); b = a; a = t;
    }
    s->h[0] += a; s->h[1] += b; s->h[2] += c; s->h[3] += d; s->h[4] += e;
}

void romsetup_sha1(const uint8_t* d, size_t n, char hex[41]) {
    Sha1 s = { { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0 }, (uint64_t) n * 8, { 0 }, 0 };
    size_t i = 0;
    for (; i + 64 <= n; i += 64) sha1_block(&s, d + i);
    s.n = n - i;
    memcpy(s.buf, d + i, s.n);
    s.buf[s.n++] = 0x80;
    if (s.n > 56) {
        memset(s.buf + s.n, 0, 64 - s.n);
        sha1_block(&s, s.buf);
        s.n = 0;
    }
    memset(s.buf + s.n, 0, 56 - s.n);
    for (int k = 0; k < 8; ++k) s.buf[56 + k] = (uint8_t) (s.len >> (56 - 8 * k));
    sha1_block(&s, s.buf);
    for (int k = 0; k < 5; ++k) snprintf(hex + k * 8, 9, "%08x", (unsigned) s.h[k]);
}

/* ---------- BPS ---------- */
static void seterr(char* err, size_t n, const char* m) {
    if (err && n) snprintf(err, n, "%s", m);
}

static uint32_t rd32(const uint8_t* p) {
    return (uint32_t) p[0] | ((uint32_t) p[1] << 8) | ((uint32_t) p[2] << 16) | ((uint32_t) p[3] << 24);
}

typedef struct { const uint8_t* p; size_t pos, end; bool bad; } Cur;

static uint64_t varint(Cur* c) {
    uint64_t data = 0, shift = 1;
    for (;;) {
        if (c->pos >= c->end) { c->bad = true; return 0; }
        uint8_t x = c->p[c->pos++];
        data += (uint64_t) (x & 0x7f) * shift;
        if (x & 0x80) break;
        shift <<= 7;
        data += shift;
        if (shift > ((uint64_t) 1 << 56)) { c->bad = true; return 0; }
    }
    return data;
}

bool romsetup_bps_apply(const uint8_t* patch, size_t plen, const uint8_t* src, size_t slen,
                        uint8_t** out, size_t* olen, char* err, size_t errlen) {
    *out = NULL;
    if (plen < 4 + 3 + 12 || memcmp(patch, "BPS1", 4) != 0) { seterr(err, errlen, "not a BPS patch"); return false; }
    uint32_t src_crc = rd32(patch + plen - 12), tgt_crc = rd32(patch + plen - 8), pat_crc = rd32(patch + plen - 4);
    if ((uint32_t) SDL_crc32(0, patch, plen - 4) != pat_crc) { seterr(err, errlen, "the patch file is damaged (CRC)"); return false; }
    if ((uint32_t) SDL_crc32(0, src, slen) != src_crc) { seterr(err, errlen, "the patch was made for a different ROM"); return false; }
    Cur c = { patch, 4, plen - 12, false };
    uint64_t ssize = varint(&c), tsize = varint(&c), msize = varint(&c);
    if (c.bad || ssize != slen || tsize > (64u << 20) || msize > c.end - c.pos) {
        seterr(err, errlen, "unexpected patch header");
        return false;
    }
    c.pos += (size_t) msize;
    uint8_t* t = (uint8_t*) SDL_calloc(1, tsize ? (size_t) tsize : 1);
    if (!t) { seterr(err, errlen, "out of memory"); return false; }
    size_t o = 0;
    int64_t srel = 0, trel = 0;
    while (c.pos < c.end && !c.bad) {
        uint64_t cmd = varint(&c);
        uint64_t len = (cmd >> 2) + 1;
        if (len > tsize - o) { c.bad = true; break; }
        switch (cmd & 3) {
        case 0:  /* SourceRead */
            if (o + len > slen) { c.bad = true; break; }
            memcpy(t + o, src + o, (size_t) len);
            o += (size_t) len;
            break;
        case 1:  /* TargetRead */
            if (len > c.end - c.pos) { c.bad = true; break; }
            memcpy(t + o, patch + c.pos, (size_t) len);
            c.pos += (size_t) len;
            o += (size_t) len;
            break;
        case 2: {  /* SourceCopy */
            uint64_t d = varint(&c);
            srel += (d & 1 ? -1 : 1) * (int64_t) (d >> 1);
            if (srel < 0 || (uint64_t) srel + len > slen) { c.bad = true; break; }
            memcpy(t + o, src + srel, (size_t) len);
            srel += (int64_t) len;
            o += (size_t) len;
            break;
        }
        default: {  /* TargetCopy (may overlap: byte by byte) */
            uint64_t d = varint(&c);
            trel += (d & 1 ? -1 : 1) * (int64_t) (d >> 1);
            if (trel < 0 || (uint64_t) trel >= o) { c.bad = true; break; }
            for (uint64_t k = 0; k < len; ++k) t[o++] = t[trel++];
            break;
        }
        }
    }
    if (c.bad || o != tsize) { SDL_free(t); seterr(err, errlen, "the patch is damaged (bad action stream)"); return false; }
    if ((uint32_t) SDL_crc32(0, t, o) != tgt_crc) { SDL_free(t); seterr(err, errlen, "the patched ROM failed its CRC check"); return false; }
    *out = t;
    *olen = o;
    return true;
}

/* ---------- identify / paths ---------- */
int romsetup_identify(const char* path, char hex[41], char* err, size_t errlen) {
    hex[0] = 0;
    size_t n = 0;
    uint8_t* d = (uint8_t*) SDL_LoadFile(path, &n);
    if (!d) { seterr(err, errlen, "could not read that file"); return -1; }
    if (n != 8u * 1024 * 1024) {
        SDL_free(d);
        seterr(err, errlen, "that is not an 8 MB GBA ROM of Battle Network 4");
        return -1;
    }
    romsetup_sha1(d, n, hex);
    SDL_free(d);
    for (int i = 0; i < ROMSETUP_VERSIONS; ++i)
        if (!strcmp(hex, ROMSETUP_VERSION[i].clean_sha1)) return i;
    seterr(err, errlen, "not a clean US Red Sun or Blue Moon ROM (the SHA-1 does not match)");
    return -1;
}

void romsetup_cache_path(const char* data_dir, int ver, char* out, size_t n) {
    snprintf(out, n, "%sviolet-eclipse-%s.gba", data_dir, ROMSETUP_VERSION[ver].key);
}

bool romsetup_cached(const char* data_dir, int ver) {
    char p[1024];
    SDL_PathInfo info;
    romsetup_cache_path(data_dir, ver, p, sizeof p);
    return SDL_GetPathInfo(p, &info) && info.type == SDL_PATHTYPE_FILE && info.size == 8u * 1024 * 1024;
}

bool romsetup_find_patch(const char* data_dir, int ver, char* bps, size_t n, char* sums, size_t nsums) {
    char dirs[8][1024];
    int nd = 0;
    const char* env = SDL_getenv("MMBN4_PATCH_DIR");
    const char* base = SDL_GetBasePath();
    if (env && env[0]) snprintf(dirs[nd++], sizeof dirs[0], "%s%s", env, (env[strlen(env) - 1] == '/' || env[strlen(env) - 1] == '\\') ? "" : "/");
    if (base) {
        snprintf(dirs[nd++], sizeof dirs[0], "%s", base);
        snprintf(dirs[nd++], sizeof dirs[0], "%spatches/", base);
    }
    snprintf(dirs[nd++], sizeof dirs[0], "%s", data_dir);
    snprintf(dirs[nd++], sizeof dirs[0], "%spatches/", data_dir);
    snprintf(dirs[nd++], sizeof dirs[0], "build/release/");  /* dev: run from MMBN4-Decomp/ */
    snprintf(dirs[nd++], sizeof dirs[0], "build/");
    for (int i = 0; i < nd; ++i) {
        SDL_PathInfo info;
        snprintf(bps, n, "%sbn4_%s_overhaul.bps", dirs[i], ROMSETUP_VERSION[ver].key);
        if (SDL_GetPathInfo(bps, &info) && info.type == SDL_PATHTYPE_FILE) {
            snprintf(sums, nsums, "%sRELEASE-SHA1.txt", dirs[i]);
            if (!SDL_GetPathInfo(sums, &info)) sums[0] = '\0';
            return true;
        }
    }
    return false;
}

/* RELEASE-SHA1.txt: a line "  patched ROM (expected result): <sha1>  bn4_rs_overhaul.gba" */
static bool expected_sha1(const char* sums, int ver, char hex[41]) {
    if (!sums[0]) return false;
    size_t n = 0;
    char* t = (char*) SDL_LoadFile(sums, &n);
    if (!t) return false;
    char want[64];
    snprintf(want, sizeof want, "bn4_%s_overhaul.gba", ROMSETUP_VERSION[ver].key);
    bool found = false;
    for (char* line = strtok(t, "\n"); line && !found; line = strtok(NULL, "\n")) {
        if (!strstr(line, "patched ROM") || !strstr(line, want)) continue;
        const char* colon = strchr(line, ':');
        if (!colon) continue;
        while (*++colon == ' ') {}
        if (strlen(colon) >= 40) {
            memcpy(hex, colon, 40);
            hex[40] = '\0';
            found = true;
        }
    }
    SDL_free(t);
    return found;
}

bool romsetup_build(const char* data_dir, int ver, const char* src_path, bool* verified, char* msg, size_t msglen) {
    if (verified) *verified = false;
    char bps[1024], sums[1024], err[160];
    if (!romsetup_find_patch(data_dir, ver, bps, sizeof bps, sums, sizeof sums)) {
        snprintf(msg, msglen, "Patch bn4_%s_overhaul.bps not found. Put it next to mmbn4.exe.", ROMSETUP_VERSION[ver].key);
        return false;
    }
    size_t plen = 0, slen = 0, olen = 0;
    uint8_t* patch = (uint8_t*) SDL_LoadFile(bps, &plen);
    uint8_t* src = (uint8_t*) SDL_LoadFile(src_path, &slen);
    uint8_t* out = NULL;
    bool ok = false;
    if (!patch || !src) {
        snprintf(msg, msglen, "Could not read the patch or the ROM.");
    } else if (!romsetup_bps_apply(patch, plen, src, slen, &out, &olen, err, sizeof err)) {
        snprintf(msg, msglen, "%s", err);
    } else {
        char got[41], want[41];
        romsetup_sha1(out, olen, got);
        bool have_want = expected_sha1(sums, ver, want);
        if (have_want && strcmp(got, want) != 0) {
            snprintf(msg, msglen, "The patched ROM does not match the release SHA-1 list. Not saved.");
        } else {
            char cache[1024], tmp[1030];
            romsetup_cache_path(data_dir, ver, cache, sizeof cache);
            snprintf(tmp, sizeof tmp, "%s.tmp", cache);
            if (SDL_SaveFile(tmp, out, olen) && SDL_RenamePath(tmp, cache)) {
                ok = true;
                if (verified) *verified = have_want;
                snprintf(msg, msglen, "%s ready (SHA-1 %.12s%s).", ROMSETUP_VERSION[ver].name, got,
                         have_want ? ", matches the release list" : ", release list not found");
            } else {
                snprintf(msg, msglen, "Could not write the patched ROM to the data folder.");
            }
        }
    }
    SDL_free(patch);
    SDL_free(src);
    SDL_free(out);
    return ok;
}

int romsetup_cli(int argc, char** argv) {
    /* mmbn4.exe --setup DIR ROM */
    if (argc < 4) { fprintf(stderr, "usage: mmbn4 --setup DIR ROM\n"); return 2; }
    char dir[1024], hex[41] = "", err[160], msg[256];
    size_t l = strlen(argv[2]);
    snprintf(dir, sizeof dir, "%s%s", argv[2], (argv[2][l - 1] == '/' || argv[2][l - 1] == '\\') ? "" : "/");
    SDL_CreateDirectory(dir);
    int ver = romsetup_identify(argv[3], hex, err, sizeof err);
    if (ver < 0) { printf("REFUSED sha1=%s: %s\n", hex, err); return 1; }
    bool verified = false;
    if (!romsetup_build(dir, ver, argv[3], &verified, msg, sizeof msg)) { printf("FAILED: %s\n", msg); return 1; }
    printf("OK %s verified=%d: %s\n", ROMSETUP_VERSION[ver].key, verified, msg);
    return 0;
}
