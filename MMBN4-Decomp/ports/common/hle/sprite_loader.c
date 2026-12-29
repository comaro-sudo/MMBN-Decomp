/* HLE hooks: sprite loaders, camera scroll writers, the GFX transfer queues and
 * BN4_ENEMY_RECORD (C-2 batch 8, N7). One area of the hook table, joined in
 * registry.c; the shared helpers and the HleDef row format are in hle_util.h. */
#include "hle_util.h"

static uint8_t* ewram(Emu* emu) {
    size_t size = 0;
    uint8_t* p = emu_mem_ptr(emu, EMU_MEM_EWRAM, &size);
    return size >= 0x40000u ? p : NULL;
}

static uint32_t le32(const uint8_t* p) {
    return p[0] | (uint32_t) p[1] << 8 | (uint32_t) p[2] << 16 | (uint32_t) p[3] << 24;
}

/* ---- sprite loaders: 0x08002A4A, 0x08002AEC, 0x08002BA6 (core_sprite_loader_rom.c) ----
 * All three may end in BIOS LZ77UnCompWram calls. A walk that writes nothing
 * mirrors the asm first: it declines what the C does not model (and, so the C
 * sees the same data, copies each ROM byte the C will read into a host image),
 * and notes what the asm leaves on the stack. Then the C does the work. */
#define CACHE_ADDR      0x0200F720u
#define CACHE_SPAN      0x414u      /* ClearNextSlot reaches slot 255 */
#define CACHE_HDR       0x38u
#define ROM_SIZE        0x800000u
#define SPRITE_LISTS_AT 0x08002C48u /* literal: the sprite list table */
#define ENEMY_TABLE_AT  0x08011884u /* literal: BN4_ENEMY_STATS */
#define LOADLIST_LIMIT  0x02040000u
#define PRELOAD_LIMIT   0x02033000u
#define LOADLIST_LZ_RET 0x08002AABu
#define PRELOAD_REC_RET 0x08002B13u
#define PRELOAD_LZ_RET  0x08002B83u
#define TEMP_CLR_RET    0x08002BB7u
#define TEMP_REC_RET    0x08002BC3u
#define TEMP_LZ_RET     0x08002C2Du
#define MAX_ENTRIES     256
/* a BL to LZ77UnCompWram, the SWI dispatch and the return, around the BIOS stall */
#define SWI_PATH_CYCLES 90

static uint8_t g_rom[ROM_SIZE];
static uint8_t g_lz_in[LZ77_MAX_OUT + LZ77_MAX_OUT / 8 + 8], g_lz_out[LZ77_MAX_OUT];

static bool rom_copy(Emu* emu, uint32_t addr, uint32_t len) {
    if (addr < 0x08000000u || addr - 0x08000000u > ROM_SIZE - len) return false;
    for (uint32_t i = 0; i < len; ++i) g_rom[addr - 0x08000000u + i] = (uint8_t) emu_read8(emu, addr + i);
    return true;
}

typedef struct { uint32_t ptr, cur, size, src; } Load;
typedef struct {
    uint8_t cache[CACHE_SPAN];  /* the cache region as the walk changes it */
    uint32_t table, limit;
    Load load[8];
    int n;
    uint32_t ret;               /* r0 */
    uint32_t fail_a, fail_b;    /* the failing cmp */
    uint32_t sum;               /* r3 of a failed entry: curDst + size */
    uint32_t w36;               /* preload: the last word pushed at sp - 36 */
    bool has36, any_bl;
    uint32_t lr;                /* the last bl's return */
    int entries;
} Walk;

static uint32_t walk_cur(const Walk* w) { return le32(w->cache + 0x34); }

static void walk_put16(Walk* w, uint32_t at, uint32_t v) { w->cache[at] = (uint8_t) v, w->cache[at + 1] = (uint8_t) (v >> 8); }
static void walk_put32(Walk* w, uint32_t at, uint32_t v) { walk_put16(w, at, v), walk_put16(w, at + 2, v >> 16); }

static bool walk_cached(const Walk* w, uint32_t key) {
    for (int i = 0; i < 8; ++i)
        if ((w->cache[4 + 2 * i] | (uint32_t) w->cache[5 + 2 * i] << 8) == key) return true;
    return false;
}

static bool walk_init(Emu* emu, Walk* w, uint32_t limit) {
    uint8_t* ew = ewram(emu);
    if (!ew) return false;
    memset(w, 0, sizeof *w);
    memcpy(w->cache, ew + (CACHE_ADDR - 0x02000000u), CACHE_SPAN);
    w->table = emu_read32(emu, SPRITE_LISTS_AT);
    w->limit = limit;
    return true;
}

enum { E_BAD, E_SKIP, E_FAIL, E_LOAD };

/* One entry: list_off selects a table, idx the sprite. compressed_only: the
 * preload and temp loaders skip entries with bit 31 clear. */
static int walk_entry(Emu* emu, Walk* w, uint32_t list_off, uint32_t idx, bool compressed_only, uint32_t ptr) {
    if ((list_off & 3) || !rom_copy(emu, w->table + list_off, 4)) return E_BAD;  /* ldr rotates */
    uint32_t sub = emu_read32(emu, w->table + list_off);
    if ((sub & 3) || !rom_copy(emu, sub + 4 * idx, 4)) return E_BAD;
    uint32_t raw = emu_read32(emu, sub + 4 * idx);
    if (compressed_only && !(raw & 0x80000000u)) return E_SKIP;
    uint32_t src = raw & 0x7FFFFFFFu;
    if ((src & 3) || !rom_copy(emu, src, 4)) return E_BAD;
    uint32_t header = emu_read32(emu, src), size = header >> 8, cur = walk_cur(w);
    w->sum = cur + size;
    if ((int32_t) (cur + size) >= (int32_t) w->limit) {
        w->fail_a = cur + size, w->fail_b = w->limit;
        return E_FAIL;
    }
    uint32_t count = w->cache[0];
    if (count >= 8) {
        w->fail_a = count, w->fail_b = 8;
        return E_FAIL;
    }
    if ((header & 0xFF) != 0x10 || size > LZ77_MAX_OUT || !lz77_scan(emu, src, size, false)) return E_BAD;
    if (cur < 0x02000000u || cur + size > 0x02040000u || (cur < CACHE_ADDR + CACHE_HDR && cur + size > CACHE_ADDR))
        return E_BAD;
    if (w->n >= 8) return E_BAD;
    w->load[w->n++] = (Load){ ptr, cur, size, src };
    return E_LOAD;
}

static void walk_commit(Walk* w, uint32_t key, bool keep) {
    uint32_t count = w->cache[0], cur = walk_cur(w), size = w->load[w->n - 1].size;
    walk_put16(w, 4 + 2 * count, key);
    walk_put32(w, 0x14 + 4 * count, cur + 4);
    if (!keep) return;
    w->cache[0] = (uint8_t) (count + 1);
    walk_put32(w, 0x34, cur + size);
}

static bool walk_list(Emu* emu, Walk* w, uint32_t list) {
    if (!walk_init(emu, w, LOADLIST_LIMIT)) return false;
    for (; w->entries < MAX_ENTRIES; ++w->entries, list += 2) {
        if (!rom_copy(emu, list, 2)) return false;
        uint32_t off = emu_read8(emu, list), idx = emu_read8(emu, list + 1);
        if (off == 0xFF) {
            w->ret = 1;
            return true;
        }
        int e = walk_entry(emu, w, off, idx, false, list);
        if (e == E_BAD) return false;
        if (e == E_FAIL) return true;
        walk_commit(w, off << 8 | idx, true);
        w->any_bl = true, w->lr = LOADLIST_LZ_RET;
    }
    return false;
}

static void enemy_key(Emu* emu, uint32_t id, uint32_t* off, uint32_t* idx) {
    uint32_t rec = emu_read32(emu, ENEMY_TABLE_AT) + 12 * id;
    *off = emu_read8(emu, rec + 3);
    *idx = emu_read8(emu, rec + 4);
}

static bool walk_preload(Emu* emu, Walk* w, uint32_t form) {
    if (!walk_init(emu, w, PRELOAD_LIMIT)) return false;
    for (; w->entries < MAX_ENTRIES; ++w->entries, form += 4) {
        if (!rom_copy(emu, form, 4)) return false;
        uint32_t id = emu_read8(emu, form);
        if (id == 0xFF) {
            w->ret = 1;
            return true;
        }
        if (!emu_read8(emu, form + 3)) continue;
        uint32_t off, idx;
        enemy_key(emu, id, &off, &idx);
        if (off == 0xFF) idx = 0x7F;
        w->w36 = walk_cur(w), w->has36 = true;
        w->any_bl = true, w->lr = PRELOAD_REC_RET;
        if (walk_cached(w, off << 8 | idx)) continue;
        int e = walk_entry(emu, w, off, idx, true, form);
        if (e == E_BAD) return false;
        if (e == E_SKIP) continue;
        if (e == E_FAIL) return true;
        walk_commit(w, off << 8 | idx, true);
        w->w36 = form;
        w->lr = PRELOAD_LZ_RET;
    }
    return false;
}

static bool walk_temp(Emu* emu, Walk* w, uint32_t id) {
    if (!walk_init(emu, w, PRELOAD_LIMIT)) return false;
    uint32_t slot = w->cache[0];
    walk_put16(w, 4 + 2 * slot, 0xFF7F);  /* ClearNextSlot */
    walk_put32(w, 0x14 + 4 * slot, 0xFFFFFFFFu);
    uint32_t off, idx;
    enemy_key(emu, id, &off, &idx);
    if (off == 0xFF) idx = 0x7F;
    w->any_bl = true, w->lr = TEMP_REC_RET;
    w->w36 = walk_cur(w);  /* r1 at both pushes */
    if (walk_cached(w, off << 8 | idx)) {
        w->fail_a = w->fail_b = off << 8 | idx;  /* cmp r0, r1: equal */
        return true;
    }
    int e = walk_entry(emu, w, off, idx, true, 0);
    if (e == E_BAD) return false;
    if (e == E_SKIP) {
        uint32_t sub = emu_read32(emu, w->table + off);
        w->fail_a = emu_read32(emu, sub + 4 * idx), w->fail_b = 0;  /* cmp r2, #0 */
        return true;
    }
    if (e == E_FAIL) return true;
    w->ret = 1;
    w->lr = TEMP_LZ_RET;
    return true;
}

typedef struct {
    Emu* emu;
    uint32_t id;
    int cycles;
} LoadCtx;

/* The C's LZ77UnCompWram: the BIOS's bus accesses and cost (lz77_unpack). */
static void load_lz77(u32 src, u32 dst, void* ctx) {
    LoadCtx* x = ctx;
    uint32_t size = emu_read32(x->emu, src) >> 8;
    uint32_t used = lz77_scan(x->emu, src, size, false);
    if (!used || !read_src(x->emu, src, used, g_lz_in, sizeof g_lz_in)) return;  /* checked by the walk */
    if (Lz77Decompress(g_lz_in, used, g_lz_out, size) != size) return;
    x->cycles += SWI_PATH_CYCLES + lz77_unpack(x->emu, src, dst, g_lz_out, size, false);
}

/* the formation's ids are bytes */
static void load_key_byte(u8 id, u8* off, u8* idx, void* ctx) {
    uint32_t o, i;
    enemy_key(((LoadCtx*) ctx)->emu, id, &o, &i);
    *off = (u8) o, *idx = (u8) i;
}

static void load_key(u8 id, u8* off, u8* idx, void* ctx) {
    LoadCtx* x = ctx;
    uint32_t o, i;
    (void) id;  /* the asm indexes with all of r0; the wrapper declines ids above 0xFF */
    enemy_key(x->emu, x->id, &o, &i);
    *off = (u8) o, *idx = (u8) i;
}

/* The BIOS's stall loop pushes {r2 = the unpacked size, lr} below the caller's
 * stack; svc_sp is sp at the SWI. */
static void bios_push(Emu* emu, uint32_t svc_sp, uint32_t size, uint32_t lz_ret) {
    const uint32_t w[2] = { size, lz_ret };
    push_words(emu, svc_sp, w, 2);
}

/* NZCV at the pops: "cmp a, b" then movs r0, #0 */
static uint32_t fail_flags(uint32_t cpsr, const Walk* w) { return nz(flags_cmp(cpsr, w->fail_a, w->fail_b), 0); }

/* 0x08002A4A SpriteCache_LoadList(r0 = list): push {r4-r7, lr}, {r8, sb}; per
 * entry push {r7}, {r1, r2, r4, r5, r6} around the bl. At the end r1 and r2 are
 * the caller's r8 and sb (popped, then moved back). */
static int hle_load_list(Emu* emu, EmuCpu* c, void* user) {
    static Walk w;
    uint32_t list = c->r[0], sp = c->r[13], lr = c->r[14];
    if (!walk_list(emu, &w, list)) return -1;
    const uint32_t pre[7] = { c->r[8], c->r[9], c->r[4], c->r[5], c->r[6], c->r[7], lr };
    push_words(emu, sp, pre, 7);
    for (int i = 0; i < w.n; ++i) {
        const Load* l = &w.load[i];
        emu_write32(emu, sp - 32, l->ptr);
        const uint32_t in[5] = { l->cur, l->size, w.table, CACHE_ADDR, LOADLIST_LIMIT };
        push_words(emu, sp - 32, in, 5);
        bios_push(emu, sp - 52, l->size, LOADLIST_LZ_RET);
    }
    LoadCtx x = { emu, 0, 0 };
    uint32_t ret = RomGbaSpriteCacheLoadList(ewram(emu), g_rom, ROM_SIZE, w.table, list, load_lz77, &x);
    c->r[0] = ret;
    c->r[1] = c->r[8];
    c->r[2] = c->r[9];
    if (!w.ret) c->r[3] = w.sum;
    else if (w.n) c->r[3] = 0;       /* left by the BIOS */
    if (w.any_bl) c->r[14] = w.lr;
    c->cpsr = w.ret ? set_cv(nz(c->cpsr, 1), 1, 0) : fail_flags(c->cpsr, &w);
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[15] = lr;
    return 70 + 110 * w.entries + x.cycles;
}

/* 0x08002AEC BN4_SPRITE_PRELOAD(r0 = formation): push {r4-r7, lr}, {r8, sb, ip};
 * push {r1} per active entry, {r7} and {r1, r2, r4, r5, r6} per load. */
static int hle_preload(Emu* emu, EmuCpu* c, void* user) {
    static Walk w;
    uint32_t form = c->r[0], sp = c->r[13], lr = c->r[14];
    if (!walk_preload(emu, &w, form)) return -1;
    const uint32_t pre[8] = { c->r[8], c->r[9], c->r[12], c->r[4], c->r[5], c->r[6], c->r[7], lr };
    push_words(emu, sp, pre, 8);
    if (w.has36) emu_write32(emu, sp - 36, w.w36);
    if (w.n) {
        const Load* l = &w.load[w.n - 1];
        const uint32_t in[5] = { l->cur, l->size, w.table, CACHE_ADDR, PRELOAD_LIMIT };
        push_words(emu, sp - 36, in, 5);
        bios_push(emu, sp - 56, l->size, PRELOAD_LZ_RET);
    }
    LoadCtx x = { emu, 0, 0 };
    uint32_t ret = RomGbaSpriteCachePreload(ewram(emu), g_rom, ROM_SIZE, w.table, form, load_key_byte, load_lz77, &x);
    c->r[0] = ret;
    c->r[1] = c->r[8];
    c->r[2] = c->r[9];
    c->r[3] = c->r[12];
    if (w.any_bl) c->r[14] = w.lr;
    c->cpsr = w.ret ? set_cv(nz(c->cpsr, 1), 1, 0) : fail_flags(c->cpsr, &w);
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[15] = lr;
    return 70 + 240 * w.entries + x.cycles;
}

/* 0x08002BA6 SpriteCache_LoadEnemyTemp(r0 = enemy id): push {r4-r7, lr},
 * {r8, sb, ip}; bl ClearNextSlot (push {r0-r7, lr}); push {r1, r4, r5, r6}
 * around bl BN4_ENEMY_RECORD; a load pushes {r1, r2, r4, r5, r6}. */
static int hle_load_temp(Emu* emu, EmuCpu* c, void* user) {
    static Walk w;
    uint32_t id = c->r[0], sp = c->r[13], lr = c->r[14];
    if (id > 0xFF || !walk_temp(emu, &w, id)) return -1;
    const uint32_t pre[8] = { c->r[8], c->r[9], c->r[12], c->r[4], c->r[5], c->r[6], c->r[7], lr };
    push_words(emu, sp, pre, 8);
    const uint32_t clr[9] = { id, c->r[8], c->r[9], c->r[12], c->r[4], CACHE_ADDR, c->r[6], c->r[7], TEMP_CLR_RET };
    push_words(emu, sp - 32, clr, 9);
    const uint32_t rec[4] = { w.w36, w.table, CACHE_ADDR, PRELOAD_LIMIT };
    push_words(emu, sp - 32, rec, 4);
    if (w.ret) {
        const Load* l = &w.load[0];
        const uint32_t in[5] = { l->cur, l->size, w.table, CACHE_ADDR, PRELOAD_LIMIT };
        push_words(emu, sp - 32, in, 5);
        bios_push(emu, sp - 52, l->size, TEMP_LZ_RET);
    }
    LoadCtx x = { emu, id, 0 };
    uint32_t ret = RomGbaSpriteCacheLoadEnemyTemp(ewram(emu), g_rom, ROM_SIZE, w.table, (u8) id, load_key, load_lz77, &x);
    c->r[0] = ret;
    c->r[1] = c->r[8];
    c->r[2] = c->r[9];
    c->r[3] = c->r[12];
    c->r[14] = w.lr;
    c->cpsr = w.ret ? set_cv(nz(c->cpsr, 1), 1, 0) : fail_flags(c->cpsr, &w);  /* subs r1, #4: C = 1 */
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[15] = lr;
    return 260 + x.cycles;
}

/* 0x08011878 BN4_ENEMY_RECORD(r0 = id): r0 = table + 12 * id, r1 = 12 * id. */
static int hle_enemy_record(Emu* emu, EmuCpu* c, void* user) {
    static struct RomEnemyRecord12 table[0x10000];  /* host stand-in: only offsets are used */
    uint32_t id = c->r[0];
    if (id > 0xFFFF) return -1;  /* the C takes a u16 */
    const struct RomEnemyRecord12* rec = RomGetEnemyRecord(table, 0x10000u, (u16) id);
    if (!rec) return -1;
    uint32_t off = (uint32_t) ((const uint8_t*) rec - (const uint8_t*) table);
    uint32_t base = emu_read32(emu, ENEMY_TABLE_AT);
    c->cpsr = flags_add(c->cpsr, base, off);
    c->r[0] = base + off;
    c->r[1] = off;
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[15] = c->r[14];
    return 17;
}

/* Cycle charges from here on are --hle probe medians where the corpus reaches the
 * function, else estimates.
 *
 * ---- camera scroll writers 0x080260BC..0x08026142 (BM +4), core_camera_scroll_rom.c ----
 * r7 = sl, r5 = the camera ([sl+0x0C]), r3 = the render state ([sl+8]), r4 =
 * 0xFF, r2 = y; r1 = x (all three layers) or 0; mov pc, lr. */
typedef void (*ScrollFn)(u8* ew, u32 slAddr);

static int camera_scroll(Emu* emu, EmuCpu* c, void* user, ScrollFn fn, bool zeroes, int cycles) {
    uint8_t* ew = ewram(emu);
    uint32_t sl = c->r[10];
    if (!ew || (sl & 3) || !ram_span(emu, sl + 8, 8) || sl >= 0x03000000u) return -1;
    uint32_t render = emu_read32(emu, sl + 8), cam = emu_read32(emu, sl + 0x0C);
    if ((cam & 1) || (render & 1) || cam < 0x02000000u || cam > 0x0203FFF8u || render < 0x02000000u ||
        render > 0x0203FFE4u)
        return -1;
    uint32_t x = emu_read16(emu, cam + 4) & 0xFFu, y = emu_read16(emu, cam + 6) & 0xFFu;
    fn(ew, sl);
    c->r[1] = zeroes ? 0 : x;
    c->r[2] = y;
    c->r[3] = render;
    c->r[4] = 0xFF;
    c->r[5] = cam;
    c->r[7] = sl;
    c->cpsr = nz(c->cpsr, zeroes ? 0 : y);  /* ands r2, r4 or movs r1, #0 */
    if (MUTATE(user)) emu_write16(emu, render + 0x10, emu_read16(emu, render + 0x10) ^ 1);
    c->r[15] = c->r[14];
    return cycles;
}

static int hle_scroll_all(Emu* e, EmuCpu* c, void* u) { return camera_scroll(e, c, u, RomCameraApplyScrollAll3, false, 32); }
static int hle_scroll_01(Emu* e, EmuCpu* c, void* u) { return camera_scroll(e, c, u, RomCameraApplyScrollBg01, true, 34); }
static int hle_scroll_1(Emu* e, EmuCpu* c, void* u) { return camera_scroll(e, c, u, RomCameraApplyScrollBg1Only, true, 42); }
static int hle_scroll_0(Emu* e, EmuCpu* c, void* u) { return camera_scroll(e, c, u, RomCameraApplyScrollBg0Only, true, 34); }

/* ---- the sound and GFX transfer queues 0x08000702..0x0800090A (core_queues_rom.c) ----
 * The C works on host structs; each wrapper loads the words the C reads and
 * stores the ones it changed. */
#define SOUNDQ_ADDR   0x0200A800u  /* u32 count, 32 entries of {r0, r1, r2, function} */
#define SOUNDQ_SIZE   0x204u
#define DMAQ_COUNT    0x0200B134u
#define DMAQ_ENTRIES  0x0200D120u  /* 96 entries of {src, dst, bytes, ctrl, mode} */
#define CLEAR_ZF_RET  0x0800070Du
#define PROC_CLR_RET  0x0800086Bu
#define LIST_MAX      200

static struct RomSoundQueue g_soundq;
static struct RomDmaQueue g_dmaq;

/* 0x08000702 SoundQueue_Clear: push {lr}; ZeroFillByWord(queue, 0x204) */
static int hle_soundq_clear(Emu* emu, EmuCpu* c, void* user) {
    uint32_t sp = c->r[13], lr = c->r[14];
    g_soundq.count = 1;
    RomSoundQueueClear(&g_soundq);
    for (uint32_t a = 0; a < SOUNDQ_SIZE; a += 4) emu_write32(emu, SOUNDQ_ADDR + a, a ? 0 : g_soundq.count);
    push_words(emu, sp, &lr, 1);
    const uint32_t zf[6] = { 0, SOUNDQ_ADDR, SOUNDQ_SIZE, c->r[2], c->r[3], CLEAR_ZF_RET };
    push_words(emu, sp - 4, zf, 6);
    c->r[0] = SOUNDQ_ADDR;
    c->r[1] = SOUNDQ_SIZE;
    c->r[14] = 0x0800094Fu;
    c->cpsr = set_cv(nz(c->cpsr, 0), 0, 0);
    if (MUTATE(user)) c->r[1] ^= 1;
    c->r[15] = lr;
    return 1831;
}

/* 0x0800070E SoundQueue_Process: only an empty queue (a queued entry is a call
 * into game code). */
static int hle_soundq_process(Emu* emu, EmuCpu* c, void* user) {
    if (emu_read32(emu, SOUNDQ_ADDR)) return -1;
    const uint32_t w[5] = { c->r[4], c->r[5], c->r[6], c->r[7], c->r[14] };
    push_words(emu, c->r[13], w, 5);
    g_soundq.count = 0;
    c->r[0] = RomSoundQueueProcess(&g_soundq);
    emu_write32(emu, SOUNDQ_ADDR, g_soundq.count);
    c->cpsr = set_cv(nz(c->cpsr, 0), 1, 0);  /* cmp r7, #0; movs r0, #0 */
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[15] = w[4];
    return 29;
}

/* 0x0800073C SoundQueue_Enqueue(r0-r2, r3 = function): push {r4-r7, lr} */
static int hle_soundq_enqueue(Emu* emu, EmuCpu* c, void* user) {
    uint32_t count = emu_read32(emu, SOUNDQ_ADDR);
    if ((int32_t) count < 0) return -1;  /* blt: the asm would store below the queue */
    const uint32_t w[5] = { c->r[4], c->r[5], c->r[6], c->r[7], c->r[14] };
    push_words(emu, c->r[13], w, 5);
    g_soundq.count = count;
    if (RomSoundQueueEnqueue(&g_soundq, c->r[0], c->r[1], c->r[2], (RomSoundCmdFn) (uintptr_t) c->r[3])) {
        const struct RomSoundEntry* e = &g_soundq.entries[count];
        uint32_t at = SOUNDQ_ADDR + 4 + 16 * count;
        emu_write32(emu, at, e->arg0);
        emu_write32(emu, at + 4, e->arg1);
        emu_write32(emu, at + 8, e->arg2);
        emu_write32(emu, at + 12, (uint32_t) (uintptr_t) e->fn ^ (MUTATE(user) ? 2u : 0u));
        emu_write32(emu, SOUNDQ_ADDR, g_soundq.count);
        c->cpsr = flags_add(c->cpsr, 16 * count + 4, SOUNDQ_ADDR);  /* adds r7, r7, r5 */
    } else {
        c->cpsr = flags_cmp(c->cpsr, count, 0x20);
        if (MUTATE(user)) c->r[0] ^= 1;
    }
    c->r[15] = w[4];
    return 52;
}

/* 0x08000800 DmaQueue_Clear: r0 = &count, r1 = 0 */
static int hle_dmaq_clear(Emu* emu, EmuCpu* c, void* user) {
    g_dmaq.count = emu_read32(emu, DMAQ_COUNT);
    RomDmaQueueClear(&g_dmaq);
    emu_write32(emu, DMAQ_COUNT, g_dmaq.count);
    c->r[0] = DMAQ_COUNT;
    c->r[1] = MUTATE(user) ? 1 : 0;
    c->cpsr = nz(c->cpsr, 0);
    c->r[15] = c->r[14];
    return 15;
}

/* 0x08000808 DmaQueue_Process: only an empty queue. A queued transfer goes to
 * VRAM, PRAM, OAM or the DMA registers, which check mode does not compare.
 * push {lr}; push {r0 = r8, r1 = sb, r4-r7}; bl DmaQueue_Clear. */
static int hle_dmaq_process(Emu* emu, EmuCpu* c, void* user) {
    if (emu_read32(emu, DMAQ_COUNT)) return -1;
    uint32_t sp = c->r[13], lr = c->r[14];
    const uint32_t w[7] = { c->r[8], c->r[9], c->r[4], c->r[5], c->r[6], c->r[7], lr };
    push_words(emu, sp, w, 7);
    g_dmaq.count = 0;
    RomDmaQueueProcess(&g_dmaq, NULL);
    emu_write32(emu, DMAQ_COUNT, g_dmaq.count);
    c->r[0] = c->r[8];
    c->r[1] = c->r[9];
    c->r[2] = DMAQ_ENTRIES;
    c->r[14] = PROC_CLR_RET;
    c->cpsr = set_cv(nz(c->cpsr, 0), 0, 0);  /* subs r1, #1 from 0, then movs r1, #0 */
    if (MUTATE(user)) c->r[2] ^= 1;
    c->r[15] = lr;
    return 81;
}

/* One push through the C: writes what it added. Returns r3 and sets the flags. */
static uint32_t dmaq_push(Emu* emu, uint32_t count, uint32_t src, uint32_t dst, uint32_t size, uint32_t mode,
                          uint32_t* cpsr, bool mutate) {
    g_dmaq.count = count;
    if (!RomDmaQueuePush(&g_dmaq, (const void*) (uintptr_t) src, (void*) (uintptr_t) dst, size, mode)) {
        *cpsr = flags_cmp(*cpsr, count, 0x60);
        return DMAQ_COUNT;
    }
    const struct RomDmaEntry* e = &g_dmaq.entries[count];
    uint32_t at = DMAQ_ENTRIES + 20 * count;
    emu_write32(emu, at, (uint32_t) (uintptr_t) e->src);
    emu_write32(emu, at + 4, (uint32_t) (uintptr_t) e->dst);
    emu_write32(emu, at + 8, e->sizeBytes ^ (mutate ? 4u : 0u));
    emu_write32(emu, at + 12, e->ctrl);
    emu_write32(emu, at + 16, e->mode);
    emu_write32(emu, DMAQ_COUNT, g_dmaq.count);
    *cpsr = set_cv(nz(*cpsr, mode << 2), 0, 0);  /* lsls r7, #2 (V of the adds) */
    return e->ctrl;
}

/* 0x08000874/878/87C DmaQueue_Push*(r0 = src, r1 = dst, r2 = bytes): push {r4-r7} */
static int dmaq_push_one(Emu* emu, EmuCpu* c, void* user, uint32_t mode) {
    uint32_t count = emu_read32(emu, DMAQ_COUNT);
    if ((int32_t) count < 0) return -1;  /* bge: the asm would store below the queue */
    const uint32_t w[4] = { c->r[4], c->r[5], c->r[6], c->r[7] };
    push_words(emu, c->r[13], w, 4);
    c->r[3] = dmaq_push(emu, count, c->r[0], c->r[1], c->r[2], mode, &c->cpsr, MUTATE(user));
    if (count >= 0x60 && MUTATE(user)) c->r[3] ^= 1;
    c->r[15] = c->r[14];
    return 90;
}

static int hle_dmaq_push0(Emu* e, EmuCpu* c, void* u) { return dmaq_push_one(e, c, u, 0); }
static int hle_dmaq_push1(Emu* e, EmuCpu* c, void* u) { return dmaq_push_one(e, c, u, 1); }
static int hle_dmaq_push2(Emu* e, EmuCpu* c, void* u) { return dmaq_push_one(e, c, u, 2); }

/* 0x080008C4/8DC/8F4 DmaQueue_PushList*(r0 = {src, dst, bytes}... until src = 0):
 * push {r4-r7, lr}; bl the push per item (its push {r4-r7}). The C stops at a
 * full queue; the asm's later pushes do nothing but set r3 and the flags. */
static int dmaq_push_list(Emu* emu, EmuCpu* c, void* user, uint32_t mode, uint32_t bl_ret) {
    static struct RomDmaListItem host[LIST_MAX + 1];
    uint32_t list = c->r[0], sp = c->r[13], lr = c->r[14];
    uint32_t count = emu_read32(emu, DMAQ_COUNT);
    if ((list & 3) || (int32_t) count < 0) return -1;
    int n = 0;
    uint32_t dst = 0, size = 0, at = list;
    for (;; ++n, at += 12) {
        if (n > LIST_MAX) return -1;
        bool in_rom = at >= 0x08000000u && at < 0x09FFFFF0u;
        if (!in_rom && !ram_span(emu, at, 4)) return -1;
        uint32_t src = emu_read32(emu, at);
        if (!src) break;
        if (n == LIST_MAX || (!in_rom && !ram_span(emu, at, 12))) return -1;
        /* a list inside the queue would change as it is read */
        if ((at < DMAQ_ENTRIES + 96 * 20 && at + 12 > DMAQ_ENTRIES) || (at <= DMAQ_COUNT && at + 12 > DMAQ_COUNT))
            return -1;
        dst = emu_read32(emu, at + 4), size = emu_read32(emu, at + 8);
        host[n].src = (const void*) (uintptr_t) src;
        host[n].dst = (void*) (uintptr_t) dst;
        host[n].sizeBytes = size;
    }
    host[n].src = NULL;
    const uint32_t w[5] = { c->r[4], c->r[5], c->r[6], c->r[7], lr };
    push_words(emu, sp, w, 5);
    g_dmaq.count = count;
    uint32_t pushed = RomDmaQueuePushList(&g_dmaq, host, mode);
    for (uint32_t i = 0; i < pushed; ++i) {
        const struct RomDmaEntry* e = &g_dmaq.entries[count + i];
        uint32_t to = DMAQ_ENTRIES + 20 * (count + i);
        emu_write32(emu, to, (uint32_t) (uintptr_t) e->src);
        emu_write32(emu, to + 4, (uint32_t) (uintptr_t) e->dst);
        emu_write32(emu, to + 8, e->sizeBytes ^ (MUTATE(user) ? 4u : 0u));
        emu_write32(emu, to + 12, e->ctrl);
        emu_write32(emu, to + 16, e->mode);
    }
    if (pushed) emu_write32(emu, DMAQ_COUNT, g_dmaq.count);
    c->r[0] = 0;
    if (n) {
        const uint32_t in[4] = { c->r[4], c->r[5], c->r[6], at - 12 };
        push_words(emu, sp - 20, in, 4);
        c->r[1] = dst;
        c->r[2] = size;
        c->r[3] = pushed == (uint32_t) n ? (mode ? 0xFFFFFFFFu : 0x84000000u) : DMAQ_COUNT;
        c->r[14] = bl_ret;
    }
    c->cpsr = set_cv(nz(c->cpsr, 0), 0, 0);  /* C, V of adds r7 (#0 at entry, #0xC per item); tst r0, r0 */
    if (MUTATE(user) && !pushed) c->r[0] ^= 1;
    c->r[15] = lr;
    return 25 + 155 * n;
}

static int hle_dmaq_list0(Emu* e, EmuCpu* c, void* u) { return dmaq_push_list(e, c, u, 0, 0x080008D7u); }
static int hle_dmaq_list1(Emu* e, EmuCpu* c, void* u) { return dmaq_push_list(e, c, u, 1, 0x080008EFu); }
static int hle_dmaq_list2(Emu* e, EmuCpu* c, void* u) { return dmaq_push_list(e, c, u, 2, 0x08000907u); }

/* ---- N15 part 6: sound wrappers over SoundQueue_Enqueue ----
 * 0x0800059E SoundQueue_SongNumStart(r0 = song): push {lr}; push {sl}; r3 =
 * m4aSongNumStart (the literal at 0x08000760; RS and BM values differ);
 * Enqueue; pop {r1}; sl = r1. */
static void b_song_start(HleNest* n) {
    hle_push(n, 0, true);
    n->c.r[1] = n->c.r[10];
    hle_push(n, 1u << 1, false);
    n->c.r[3] = emu_read32(n->emu, 0x08000760u);
    hle_call(n, "SoundQueue_Enqueue", 0x080005A6u);
    if (n->fail) return;
    hle_pop(n, 1u << 1, false);
    n->c.r[10] = n->c.r[1];
    hle_pop(n, 0, true);
}

/* 0x08000560 PlaySoundEffect(r0 = sound): push {r1-r7, lr}; SongNumStart; pop */
static void b_play_sound(HleNest* n) {
    hle_push(n, 0xFEu, true);
    hle_call(n, "SoundQueue_SongNumStart", 0x08000562u);
    if (n->fail) return;
    hle_pop(n, 0xFEu, true);
}

/* 0x080006D4 SoundQueue_StopAllAndClearBgm: push {r7, lr}; push {sl}; r3 =
 * m4aSongNumStop (0x08000784); Enqueue; pop sl; [[sl+0x40]+0x19] = 0xFF
 * (the BGM id; a store of its own). r0 = 0xFF (movs), r7 restored. */
static void b_stop_all(HleNest* n) {
    uint32_t gs = emu_read32(n->emu, n->c.r[10] + 0x40u);
    if (gs < 0x02000000u || gs + 0x1Au > 0x02040000u) { n->fail = true; return; }
    hle_push(n, 1u << 7, true);
    n->c.r[1] = n->c.r[10];
    hle_push(n, 1u << 1, false);
    n->c.r[3] = emu_read32(n->emu, 0x08000784u);
    hle_call(n, "SoundQueue_Enqueue", 0x080006DCu);
    if (n->fail) return;
    hle_pop(n, 1u << 1, false);
    n->c.r[10] = n->c.r[1];
    n->c.r[7] = gs;
    n->c.r[0] = 0xFF;
    hle_nz(n, 0xFF);
    emu_write8(n->emu, gs + 0x19u, 0xFF);
    hle_pop(n, 1u << 7, true);
}
HLE_BODY(hle_song_start, b_song_start, 14, false)  /* estimates */
HLE_BODY(hle_play_sound, b_play_sound, 22, false)
HLE_BODY(hle_stop_all, b_stop_all, 24, false)

const HleDef hle_defs_sprite_loader[] = {
    { "SpriteCache_LoadList", 0x08002A4Au, 0, 0x4641B5F0u, hle_load_list, { 0x08002ABEu, 0x08002AC8u }, true, true },
    { "SpriteCache_Preload", 0x08002AECu, 0, 0x4641B5F0u, hle_preload, { 0x08002B98u, 0x08002BA4u }, true, true },
    { "SpriteCache_LoadEnemyTemp", 0x08002BA6u, 0, 0x4641B5F0u, hle_load_temp, { 0x08002C38u, 0x08002C44u }, true, false },
    { "EnemyRecord", 0x08011878u, 0, 0x4341210Cu, hle_enemy_record, { 0x08011880u }, false, false },
    { "CameraApplyScrollAll3", 0x080260BCu, 4, 0x68FD4657u, hle_scroll_all, { 0x080260D8u }, false, false },
    { "CameraApplyScrollBg01", 0x080260DAu, 4, 0x68FD4657u, hle_scroll_01, { 0x080260F8u }, false, true },
    { "CameraApplyScrollBg1Only", 0x080260FAu, 4, 0x68FD4657u, hle_scroll_1, { 0x08026120u }, false, true },
    { "CameraApplyScrollBg0Only", 0x08026122u, 4, 0x68FD4657u, hle_scroll_0, { 0x08026140u }, false, true },
    { "SoundQueue_Clear", 0x08000702u, 0, 0x4814B500u, hle_soundq_clear, { 0x0800070Cu }, true, true },
    { "SoundQueue_Process", 0x0800070Eu, 0, 0x4D11B5F0u, hle_soundq_process, { 0x08000734u }, false, true },
    { "SoundQueue_Enqueue", 0x0800073Cu, 0, 0x4D06B5F0u, hle_soundq_enqueue, { 0x08000754u }, false, true },
    { "SoundQueue_SongNumStart", 0x0800059Eu, 0, 0x4651B500u, hle_song_start, { 0x080005AEu }, false, false },
    { "PlaySoundEffect", 0x08000560u, 0, 0xF000B5FEu, hle_play_sound, { 0x08000566u }, false, false },
    { "SoundQueue_StopAllAndClearBgm", 0x080006D4u, 0, 0x4651B580u, hle_stop_all, { 0x080006ECu }, false, false },
    { "DmaQueue_Clear", 0x08000800u, 0, 0x2100482Eu, hle_dmaq_clear, { 0x08000806u }, false, false },
    { "DmaQueue_Process", 0x08000808u, 0, 0x4640B500u, hle_dmaq_process, { 0x08000870u }, false, true },
    { "DmaQueue_PushDma3", 0x08000874u, 0, 0xE0022300u, hle_dmaq_push0, { 0x080008AAu }, false, false },
    { "DmaQueue_PushMode1", 0x08000878u, 0, 0xE0002301u, hle_dmaq_push1, { 0x080008AAu }, false, false },
    { "DmaQueue_PushMode2", 0x0800087Cu, 0, 0xB4F02302u, hle_dmaq_push2, { 0x080008AAu }, false, false },
    { "DmaQueue_PushListDma3", 0x080008C4u, 0, 0x1C07B5F0u, hle_dmaq_list0, { 0x080008DAu }, false, false },
    { "DmaQueue_PushListMode1", 0x080008DCu, 0, 0x1C07B5F0u, hle_dmaq_list1, { 0x080008F2u }, false, false },
    { "DmaQueue_PushListMode2", 0x080008F4u, 0, 0x1C07B5F0u, hle_dmaq_list2, { 0x0800090Au }, false, true },
};
const int hle_n_sprite_loader = (int) (sizeof hle_defs_sprite_loader / sizeof hle_defs_sprite_loader[0]);

/* ---- --hle-fuzz inputs ----
 * The sprite heap, the lists and the fake toolkit live in 0x0202B400..0x0202DBFF.
 * The loaders' sprite lists and formations must be ROM data, so they are
 * harvested from the ROM once. The heap gets the bytes the call will unpack,
 * a few of them changed, so check mode's write log (1024 bytes) holds the call. */
#define FZ_LO    0x0202B400u
#define FZ_HI    0x0202DC00u
#define FZ_LISTS 512
#define FZ_FORMS 512
static uint32_t g_fz_lists[FZ_LISTS], g_fz_forms[FZ_FORMS];
static int g_fz_n_lists, g_fz_n_forms;
static char g_fz_game[16];

/* The list tables of SpriteCache_LoadList's callers (ldr r0, =table; ldr r0, [r0, r1]; bl)
 * and formations: (0, x, y, 0), then (id, x 1-6, y 1-3, *) until 0xFF. */
static void fz_harvest(Emu* emu) {
    char code[16];
    emu_game_code(emu, code);
    if (!strcmp(code, g_fz_game)) return;
    strcpy(g_fz_game, code);
    g_fz_n_lists = g_fz_n_forms = 0;
    for (uint32_t a = 0x08030000u; a < 0x08100000u && g_fz_n_lists < FZ_LISTS; a += 2) {
        uint32_t h = emu_read16(emu, a), l = emu_read16(emu, a + 2);
        if ((h & 0xF800) != 0xF000 || (l & 0xF800) != 0xF800) continue;
        uint32_t off = (h & 0x7FF) << 12 | (l & 0x7FF) << 1;
        if (off & 0x400000u) off |= 0xFF800000u;
        if (a + 4 + off != 0x08002A4Au) continue;
        uint32_t ldr = emu_read16(emu, a - 4);
        if (emu_read16(emu, a - 2) != 0x5840 || (ldr & 0xFF00) != 0x4800) continue;
        uint32_t table = emu_read32(emu, (a & ~3u) + 4 * (ldr & 0xFF));
        for (int i = 0; i < 32 && g_fz_n_lists < FZ_LISTS; ++i) {
            uint32_t p = emu_read32(emu, table + 4 * (uint32_t) i);
            if (p < 0x08000000u || p >= 0x08800000u) break;
            g_fz_lists[g_fz_n_lists++] = p;
        }
    }
    for (uint32_t a = 0x080E0000u; a < 0x08120000u && g_fz_n_forms < FZ_FORMS; ++a) {
        if (emu_read8(emu, a) || emu_read8(emu, a + 3) || emu_read8(emu, a + 1) - 1u > 5 || emu_read8(emu, a + 2) - 1u > 2)
            continue;
        uint32_t k = 1;
        while (k < 6 && emu_read8(emu, a + 4 * k) != 0xFF && emu_read8(emu, a + 4 * k + 1) - 1u <= 5 &&
               emu_read8(emu, a + 4 * k + 2) - 1u <= 2)
            ++k;
        if (k > 1 && emu_read8(emu, a + 4 * k) == 0xFF) g_fz_forms[g_fz_n_forms++] = a;
    }
}

static void fz_cache(Emu* emu, uint32_t count, uint32_t cur) {
    emu_write8(emu, CACHE_ADDR, (uint8_t) count);
    for (uint32_t i = 0; i < 8; ++i) {
        uint32_t key = frand() % 4 ? 0x7FFF : frand() % 2 ? (frand() % 8) << 10 | frand() % 64 : 0xFF7F;
        emu_write16(emu, CACHE_ADDR + 4 + 2 * i, (uint16_t) key);
        emu_write32(emu, CACHE_ADDR + 0x14 + 4 * i, frand());
    }
    emu_write32(emu, CACHE_ADDR + 0x34, cur);
}

/* Pre-fills the heap with what the walk's loads unpack, about 1 byte in 32
 * changed. False if a load leaves the scratch range. */
static bool fz_prefill(Emu* emu, const Walk* w) {
    for (int i = 0; i < w->n; ++i)
        if (w->load[i].cur < FZ_LO || w->load[i].cur + w->load[i].size > FZ_HI) return false;
    for (int i = 0; i < w->n; ++i) {
        const Load* l = &w->load[i];
        uint32_t used = lz77_scan(emu, l->src, l->size, false);
        if (!used || !read_src(emu, l->src, used, g_lz_in, sizeof g_lz_in)) return false;
        if (Lz77Decompress(g_lz_in, used, g_lz_out, l->size) != l->size) return false;
        for (uint32_t k = 0; k < l->size; ++k)
            emu_write8(emu, l->cur + k, (uint8_t) (g_lz_out[k] ^ (frand() % 32 ? 0 : 1 + frand() % 255)));
    }
    return true;
}

static void fuzz_loader(Emu* emu, const char* n, EmuCpu* c) {
    static Walk w;
    fz_harvest(emu);
    bool list = !strcmp(n, "SpriteCache_LoadList"), pre = !strcmp(n, "SpriteCache_Preload");
    uint32_t limit = list ? LOADLIST_LIMIT : PRELOAD_LIMIT;
    for (int attempt = 0; attempt < 64; ++attempt) {
        uint32_t count = frand() % 8 ? frand() % 8 : 8 + frand() % (frand() % 2 ? 4 : 248);
        uint32_t cur = FZ_LO + 4 * (frand() % 64);
        if (frand() % 10 == 0) cur = limit - 4 * (frand() % 8);  /* over budget: nothing is unpacked */
        fz_cache(emu, count, cur);
        if (list) {
            if (!g_fz_n_lists) return;
            uint32_t p = g_fz_lists[frand() % (uint32_t) g_fz_n_lists], len = 0;
            while (len < 64 && emu_read8(emu, p + 2 * len) != 0xFF) ++len;
            c->r[0] = p + 2 * (len > 6 ? len - frand() % 6 : frand() % (len + 1));  /* a suffix is a list */
            if (!walk_list(emu, &w, c->r[0])) continue;
        } else if (pre) {
            if (!g_fz_n_forms) return;
            c->r[0] = g_fz_forms[frand() % (uint32_t) g_fz_n_forms];
            if (!walk_preload(emu, &w, c->r[0])) continue;
        } else {
            c->r[0] = 1 + frand() % 0xF0;
            if (!walk_temp(emu, &w, c->r[0])) continue;
        }
        if (fz_prefill(emu, &w)) return;
    }
    /* nothing fitted: an over-budget call */
    fz_cache(emu, 0, limit);
    c->r[0] = list ? g_fz_lists[0] : pre ? g_fz_forms[0] : 1;
}

/* --hle-fuzz inputs for this area's functions: n = the name, c = the registers
 * (r0-r7 random already), sl = the toolkit pointer of the last real call. */
void hle_fuzz_sprite_loader(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    (void) sl;
    if (!strncmp(n, "SpriteCache_", 12)) {
        fuzz_loader(emu, n, c);
        return;
    }
    if (!strcmp(n, "EnemyRecord")) {
        if (frand() % 8) c->r[0] = frand() % 0x200;
        else if (frand() % 2) c->r[0] &= 0xFFFF;
        return;
    }
    if (!strncmp(n, "CameraApplyScroll", 17)) {
        /* a fake toolkit: camera and render state may overlap */
        uint32_t tk = FZ_LO + 0x100 * (frand() % 4);
        uint32_t render = FZ_LO + 0x800 + 2 * (frand() % 16);
        uint32_t cam = frand() % 4 ? FZ_LO + 0xC00 + 2 * (frand() % 16) : render + 2 * (frand() % 16);
        emu_write32(emu, tk + 8, render);
        emu_write32(emu, tk + 0x0C, cam);
        for (uint32_t i = 0; i < 0x40; i += 2) {
            emu_write16(emu, render + i, (uint16_t) frand());
            emu_write16(emu, cam + i, (uint16_t) (frand() % 4 ? frand() : frand() & 0xFF00));
        }
        c->r[10] = tk;
        return;
    }
    if (!strncmp(n, "SoundQueue_", 11) || !strcmp(n, "PlaySoundEffect")) {
        for (uint32_t a = 4; a < SOUNDQ_SIZE; a += 4) emu_write32(emu, SOUNDQ_ADDR + a, frand());
        uint32_t count = frand() % 4 ? frand() % 34 : 0x1F + frand() % 3;
        if (!strcmp(n, "SoundQueue_Process")) {
            count = frand() % 8 ? 0 : 1 + frand() % 3;
            /* declined calls run the asm: queue a mov pc, lr */
            for (uint32_t i = 0; i < 3; ++i) emu_write32(emu, SOUNDQ_ADDR + 16 + 16 * i, 0x0800DA7Du);
        }
        emu_write32(emu, SOUNDQ_ADDR, count);
        return;
    }
    if (!strncmp(n, "DmaQueue_", 9)) {
        uint32_t count = frand() % 4 ? frand() % 98 : 0x5D + frand() % 5;
        if (!strcmp(n, "DmaQueue_Process")) {
            count = frand() % 8 ? 0 : 1 + frand() % 3;
            /* declined calls run the asm: small CpuSet copies inside the scratch range */
            for (uint32_t i = 0; i < 3; ++i) {
                const uint32_t e[5] = { FZ_LO + 0x40 * i, FZ_LO + 0x1000 + 0x40 * i, 0x20, 0xFFFFFFFFu, 1 };
                for (uint32_t k = 0; k < 5; ++k) emu_write32(emu, DMAQ_ENTRIES + 20 * i + 4 * k, e[k]);
            }
        }
        emu_write32(emu, DMAQ_COUNT, count);
        if (!strncmp(n, "DmaQueue_PushList", 17)) {
            uint32_t list = FZ_LO + 0x1800 + 4 * (frand() % 16), items = frand() % 8;
            for (uint32_t i = 0; i < items; ++i) {
                emu_write32(emu, list + 12 * i, frand() | 1);
                emu_write32(emu, list + 12 * i + 4, frand());
                emu_write32(emu, list + 12 * i + 8, frand());
            }
            emu_write32(emu, list + 12 * items, 0);
            c->r[0] = list;
        }
        return;
    }
}
