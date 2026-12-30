/* HLE hooks: object list, spawns and sprite cache (C-2 batch 6). One area of the hook table, joined in registry.c;
 * the shared helpers and the HleDef row format are in hle_util.h. */
#include "hle_util.h"

/* ---- C-2 batch 6: object list and sprite cache ---- */
/* core_object_list_rom.c and core_sprite_cache_rom.c work on GBA addresses in
 * an EWRAM image. Each helper below declines (false) before it writes anything.
 * The cycle charges are --hle probe times or instruction-count estimates. */

static uint8_t* ewram_base(Emu* emu) {
    size_t size = 0;
    uint8_t* p = emu_mem_ptr(emu, EMU_MEM_EWRAM, &size);
    return size >= 0x40000u ? p : NULL;
}

/* 0x0800312C ObjectList_Init: r0 = head, r1 = tail, r2 = &current, r3 = 0 */
static int hle_objlist_init(Emu* emu, EmuCpu* c, void* user) {
    uint8_t* ew = ewram_base(emu);
    if (!ew) return -1;
    RomGbaObjListInit(ew);
    c->r[0] = ROM_OBJLIST_HEAD_ADDR, c->r[1] = ROM_OBJLIST_TAIL_ADDR, c->r[2] = ROM_OBJLIST_CURRENT_ADDR, c->r[3] = 0;
    if (MUTATE(user)) c->r[3] ^= 1;
    c->cpsr = nz(c->cpsr, 0);
    c->r[15] = c->r[14];
    return 40;
}

/* InsertTail / InsertHead: r0 = node = r5 - 0x10 (flags of the subs), r1 = the sentinel, r2 = the neighbour */
static bool insert_end(Emu* emu, EmuCpu* c, void* user, bool head) {
    uint8_t* ew = ewram_base(emu);
    u32 node = c->r[5] - 0x10u, other = 0;
    if (!ew || !(head ? RomGbaObjListInsertHead(ew, node, &other) : RomGbaObjListInsertTail(ew, node, &other))) return false;
    c->cpsr = flags_cmp(c->cpsr, c->r[5], 0x10);
    c->r[0] = node;
    c->r[1] = head ? ROM_OBJLIST_HEAD_ADDR : ROM_OBJLIST_TAIL_ADDR;
    c->r[2] = MUTATE(user) ? other ^ 4u : other;
    return true;
}

static int hle_objlist_tail(Emu* emu, EmuCpu* c, void* user) {
    if (!insert_end(emu, c, user, false)) return -1;
    c->r[15] = c->r[14];
    return 35;
}

static int hle_objlist_head(Emu* emu, EmuCpu* c, void* user) {
    if (!insert_end(emu, c, user, true)) return -1;
    c->r[15] = c->r[14];
    return 35;
}

/* 0x0800337C: push {lr}; after the current object, else bl InsertTail (lr = 0x0800339F) */
static bool insert_after(Emu* emu, EmuCpu* c, void* user) {
    uint8_t* ew = ewram_base(emu);
    u32 node = c->r[5] - 0x10u, cur = 0, other = 0, sp = c->r[13], lr = c->r[14];
    if (!ew) return false;
    int path = RomGbaObjListInsertAfterCurrent(ew, node, &cur, &other);
    if (!path) return false;
    push_words(emu, sp, &lr, 1);
    if (path == ROM_OBJLIST_AFTER) {
        c->cpsr = nz(flags_cmp(c->cpsr, node, cur), cur);
        c->r[1] = cur;
        c->r[2] = other;
    } else {
        c->cpsr = flags_cmp(c->cpsr, c->r[5], 0x10);
        c->r[1] = ROM_OBJLIST_TAIL_ADDR;
        c->r[2] = other;
        c->r[14] = 0x0800339Fu;
    }
    c->r[0] = MUTATE(user) ? node ^ 4u : node;
    return true;
}

static int hle_objlist_after(Emu* emu, EmuCpu* c, void* user) {
    uint32_t lr = c->r[14];
    if (!insert_after(emu, c, user)) return -1;
    c->r[15] = lr;
    return 86;
}

/* 0x080033D4 Object_Delete(r5 = object): push {r5, lr}; bl SpriteObj_FreeAffine
 * (push {r5, lr}), which calls 0x08025CC6 only if the sprite has a slot. */
static int hle_object_delete(Emu* emu, EmuCpu* c, void* user) {
    uint8_t* ew = ewram_base(emu);
    uint32_t obj = c->r[5], sp = c->r[13];
    uint8_t* o = ram_ptr(emu, obj, 3);
    if (!ew || !o || (o[2] & 0x0F) > 5) return -1;  /* six pools */
    uint32_t mask = emu_read32(emu, 0x080030FCu + 4u * (o[2] & 0x0Fu));
    struct RomGbaObjDelete d = { 0 };
    if (!RomGbaObjDelete(ew, obj, mask, &d)) return -1;
    const uint32_t w[4] = { obj, 0x08003405u, obj, c->r[14] };
    push_words(emu, sp, w, 4);
    c->cpsr = flags_add(c->cpsr, obj, d.spriteOff);  /* C and V of adds r5, r5, r3 */
    if (d.freedAffine) {
        c->r[0] = d.affineSlot, c->r[1] = d.affineMask, c->r[2] = d.affineBit, c->r[3] = ROM_AFFINE_ALLOC_ADDR;
        c->cpsr = nz(set_cv(c->cpsr, 0, !!(c->cpsr & EMU_CPSR_V)), d.affineMask);
        c->r[14] = 0x08002DEBu;
    } else {
        c->r[0] = d.spriteMode, c->r[1] = 3, c->r[2] = d.next, c->r[3] = d.spriteOff;
        c->cpsr = nz(c->cpsr, 0);
        c->r[14] = 0x08003405u;
    }
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[15] = w[3];
    return 125;
}

/* The pool record of an object kind (ROM 0x08003268 + 16 * kind). There are
 * five records; those of kinds 1, 3 and 4 point to RAM, 0 and 2 are zero. */
static bool pool_of(Emu* emu, uint32_t kind, struct RomGbaObjPool* p) {
    uint32_t a = 0x08003268u + 16u * kind;
    p->maskAddr = emu_read32(emu, a);
    p->first = emu_read32(emu, a + 4);
    p->end = emu_read32(emu, a + 8);
    p->stride = (u8) emu_read8(emu, a + 12);
    p->clearSize = (u8) emu_read8(emu, a + 13);
    p->flags = (u8) emu_read8(emu, a + 14);
    return kind < 5 && p->maskAddr >= 0x02000000u && p->maskAddr < 0x02040000u && p->stride != 0;
}

/* 0x08003210 BN4_SPAWN_COMMON(r0 = kind, r1 = five words): push {r4, r6, r7, lr},
 * the params pointer, and for a free element bl ZeroFillByWord (its stack and
 * BIOS fill; it leaves lr = 0x0800094F and Z). r5 = the object, or 0. */
static bool spawn_common(Emu* emu, EmuCpu* c, const u32 params[5], const struct RomGbaObjPool* pool) {
    uint8_t* ew = ewram_base(emu);
    uint32_t sp = c->r[13], kind = c->r[0] & 0xF;
    struct RomGbaObjSpawn s;
    if (!ew || !RomGbaObjSpawnCommon(ew, pool, params, &s)) return false;
    const uint32_t w[5] = { c->r[1], c->r[4], c->r[6], c->r[7], c->r[14] };
    push_words(emu, sp, w, 5);
    if (s.obj) {
        const uint32_t z[6] = { 0, s.obj + 4, pool->clearSize, s.bit, pool->end, 0x0800324Fu };
        push_words(emu, sp - 20, z, 6);
        for (int r = 0; r < 4; ++r) c->r[r] = params[r];
        c->r[14] = 0x0800094Fu;
        c->cpsr = set_cv(nz(c->cpsr, 0), 0, 0);
    } else {
        c->r[0] = kind << 4, c->r[1] = pool->maskAddr, c->r[2] = s.bit, c->r[3] = pool->end;
        c->cpsr = nz(flags_cmp(c->cpsr, s.scanEnd, pool->end), 0);
    }
    c->r[5] = s.obj;
    return true;
}

static int hle_spawn_common(Emu* emu, EmuCpu* c, void* user) {
    uint32_t p = c->r[1], sp = c->r[13], lr = c->r[14];
    struct RomGbaObjPool pool;
    u32 params[5];
    if ((p & 3) || !ram_ptr(emu, p, 20) || (p < sp && p + 20 > sp - 0x30) || !pool_of(emu, c->r[0] & 0xF, &pool)) return -1;
    for (int k = 0; k < 5; ++k) params[k] = emu_read32(emu, p + 4u * (uint32_t) k);
    if (!spawn_common(emu, c, params, &pool)) return -1;
    if (MUTATE(user)) c->r[5] ^= 4;
    c->r[15] = lr;
    return c->r[5] ? 220 + 10 * (pool.clearSize >> 2) : 130;
}

/* 0x080032B8..0x08003378, BN4_SPAWN_*: push {r7, lr}; r0-r4 on the stack;
 * bl SPAWN_COMMON; if it gave an object, bl one of the three inserts. */
enum { INSERT_AFTER, INSERT_TAIL, INSERT_HEAD };

static int spawn(Emu* emu, EmuCpu* c, void* user, uint32_t start, uint32_t kind, int insert) {
    uint8_t* ew = ewram_base(emu);
    uint32_t sp = c->r[13], lr = c->r[14], r7 = c->r[7];
    struct RomGbaObjPool pool;
    if (!ew || !pool_of(emu, kind, &pool) || !RomGbaObjListValid(ew, pool.first)) return -1;
    u32 params[5];
    for (int k = 0; k < 5; ++k) params[k] = c->r[k];
    EmuCpu in = *c;
    in.r[0] = kind, in.r[1] = sp - 28, in.r[7] = sp - 8, in.r[13] = sp - 28, in.r[14] = start + 0x11;
    if (!spawn_common(emu, &in, params, &pool)) return -1;
    const uint32_t outer[2] = { r7, lr };
    push_words(emu, sp, outer, 2);
    for (int k = 0; k < 5; ++k) emu_write32(emu, sp - 28 + 4u * (uint32_t) k, params[k]);
    if (in.r[5]) {
        in.r[14] = start + 0x19;
        if (!(insert == INSERT_AFTER ? insert_after(emu, &in, NULL) : insert_end(emu, &in, NULL, insert == INSERT_HEAD)))
            return -1;  /* unreachable: the list was checked above */
    }
    in.r[7] = r7, in.r[13] = sp, in.r[15] = lr;
    if (MUTATE(user)) in.r[5] ^= 4;
    *c = in;
    return in.r[5] ? 340 + 10 * (pool.clearSize >> 2) : 170;
}

static int hle_spawn_1(Emu* e, EmuCpu* c, void* u) { return spawn(e, c, u, 0x080032B8u, 1, INSERT_AFTER); }
static int hle_spawn_1_last(Emu* e, EmuCpu* c, void* u) { return spawn(e, c, u, 0x080032D4u, 1, INSERT_TAIL); }
static int hle_spawn_3(Emu* e, EmuCpu* c, void* u) { return spawn(e, c, u, 0x080032F0u, 3, INSERT_AFTER); }
static int hle_spawn_3_last(Emu* e, EmuCpu* c, void* u) { return spawn(e, c, u, 0x0800330Cu, 3, INSERT_TAIL); }
static int hle_spawn_3_first(Emu* e, EmuCpu* c, void* u) { return spawn(e, c, u, 0x08003328u, 3, INSERT_HEAD); }
static int hle_spawn_4(Emu* e, EmuCpu* c, void* u) { return spawn(e, c, u, 0x08003344u, 4, INSERT_AFTER); }
static int hle_spawn_1_last2(Emu* e, EmuCpu* c, void* u) { return spawn(e, c, u, 0x08003360u, 1, INSERT_TAIL); }

/* 0x08002A18 SpriteCache_Init(r0 = data address): push {r5, lr}, push {r0};
 * ZeroFillByWord, HalfwordFill 0x080009C4 (BIOS CpuSet, 16-bit fill from a
 * stack word) and ByteFill 0x080009BC, whose last subs leaves Z and C. */
static int hle_cache_init(Emu* emu, EmuCpu* c, void* user) {
    uint8_t* ew = ewram_base(emu);
    uint32_t sp = c->r[13], cache = ROM_SPRITE_CACHE_ADDR;
    if (!ew || !RomGbaSpriteCacheInit(ew, cache, c->r[0])) return -1;
    /* The first word is ZeroFillByWord's zero, which the BIOS overwrites during
     * HalfwordFill's SWI: mGBA's HLE BIOS stall pushes {r2, lr} on the caller's
     * stack, lr = 0x080009DB (after the bl to the SWI). */
    const uint32_t w[9] = { 0x080009DBu, 0x7FFFu, cache + 4, 0x10, 0x7FFFu, c->r[3], 0x08002A3Du, c->r[5], c->r[14] };
    push_words(emu, sp, w, 9);
    c->r[0] = cache + 0x14, c->r[1] = 0, c->r[2] = 0xFF;
    c->r[14] = 0x08002A49u;
    c->cpsr = set_cv(nz(c->cpsr, 0), 1, 0);
    if (MUTATE(user)) c->r[2] ^= 1;
    c->r[15] = w[8];
    return 750;
}

/* 0x08002ACA BN4_SPRITE_CACHED(r0 = key): push {r5, lr} */
static int hle_cache_lookup(Emu* emu, EmuCpu* c, void* user) {
    uint8_t* ew = ewram_base(emu);
    u32 data = 0, last = 0;
    if (!ew) return -1;
    int slot = RomGbaSpriteCacheLookup(ew, ROM_SPRITE_CACHE_ADDR, c->r[0], &data, &last);
    if (slot < 0) return -1;
    const uint32_t w[2] = { c->r[5], c->r[14] };
    push_words(emu, c->r[13], w, 2);
    c->r[0] = data;
    c->r[1] = slot < 8 ? 4u * (uint32_t) slot + 0x14u : last;
    c->r[2] = (uint32_t) slot;
    /* found: NZCV of the last adds (all clear); not found: cmp r2, #8 then movs r0, #0 */
    c->cpsr = slot < 8 ? set_cv(nz(c->cpsr, 1), 0, 0) : set_cv(nz(c->cpsr, 0), 1, 0);
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[15] = w[1];
    return 31 + 20 * (slot < 8 ? slot : 8);
}

/* 0x08002C54 SpriteCache_ClearNextSlot(r5 = cache): push {r0-r7, lr} ... pop:
 * only NZCV changes (N from mvns; C, V of adds r7, #0x14). */
static int hle_cache_clear_next(Emu* emu, EmuCpu* c, void* user) {
    uint8_t* ew = ewram_base(emu);
    uint32_t cache = c->r[5];
    if (!ew || !RomGbaSpriteCacheClearNextSlot(ew, cache)) return -1;
    uint32_t w[9];
    for (int r = 0; r < 8; ++r) w[r] = c->r[r];
    w[8] = c->r[14];
    push_words(emu, c->r[13], w, 9);
    c->cpsr = set_cv(nz(c->cpsr, 0x80000000u), 0, 0);
    if (MUTATE(user)) emu_write8(emu, cache + 4, emu_read8(emu, cache + 4) ^ 1);
    c->r[15] = w[8];
    return 80;
}

/* 0x08002C72: push {r5, lr}; pop {r5, pc} */
static int hle_cache_stub(Emu* emu, EmuCpu* c, void* user) {
    const uint32_t w[2] = { c->r[5], c->r[14] };
    push_words(emu, c->r[13], w, 2);
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[15] = w[1];
    return 14;
}

/* ---- N15 part 5: cprep57's kind-5 pool and effect spawners ---- */
#define KIND5_MASK 0x0200B140u
#define KIND5_POOL 0x0200B820u
#define KIND5_END 0x0200CF20u

/* 0x08004460 ObjectKind5_Spawn(r0-r4): push {r0-r4, lr}; the first free of the
 * 32 slots (0xB8 bytes) gets type 9, [1] = r0, +0x34/+0x38/+0x3C = r1-r3,
 * +4 = r4, +8 = 0 (the C's stores); r5 = the slot, r0 = 0. Full: r5 = 0, r0-r4
 * as passed. C and V: the scan's last cmp, or lsls #24's C = 0 if slot 0 is free. */
static void b_kind5_spawn(HleNest* n) {
    uint8_t* ew = ewram_base(n->emu);
    if (!ew) { n->fail = true; return; }
    const u32 p[5] = { n->c.r[0], n->c.r[1], n->c.r[2], n->c.r[3], n->c.r[4] };
    uint32_t mask = emu_read32(n->emu, KIND5_MASK), bit = 0x80000000u, slot = KIND5_POOL;
    bool full = false, moved = false;
    while (mask & bit) {
        bit >>= 1;
        slot += 0xB8u;
        moved = true;
        n->c.cpsr = flags_cmp(n->c.cpsr, slot, KIND5_END);
        if (slot >= KIND5_END) { full = true; break; }
    }
    if (!moved) n->c.cpsr = set_cv(n->c.cpsr, 0, !!(n->c.cpsr & EMU_CPSR_V));
    hle_push(n, 0x1Fu, true);
    u32 obj = RomGbaObjKind5Spawn(ew, p);
    if (obj != (full ? 0u : slot)) { n->fail = true; return; }
    hle_pop(n, 0x1Fu, true);
    n->c.r[5] = obj;
    if (!full) n->c.r[0] = 0;
    n->c.cpsr = nz(n->c.cpsr, 0);
}

/* the bl to ObjectSpawn_4 from the cprep57 callback forms: r0-r4 = the params */
typedef struct { HleNest* n; uint32_t bl; } Spawn4Ctx;
static u32 spawn4_cb(void* x, const u32 p[5]) {
    Spawn4Ctx* s = x;
    for (int i = 0; i < 5; ++i) s->n->c.r[i] = p[i];
    s->n->c.cpsr = nz(s->n->c.cpsr, p[0]);  /* movs r0, #imm */
    hle_call(s->n, "ObjectSpawn_4", s->bl);
    return s->n->fail ? 0u : s->n->c.r[5];
}

/* 0x080E18EE (BM +0xC) BN4_SPAWN_EFFECT: push {r5, lr}; ObjectSpawn_4(0, r1-r4);
 * r0 = the object (adds), r5 restored */
static void b_spawn_effect(HleNest* n) {
    uint32_t fn = n->c.r[15] & ~1u;
    hle_push(n, 1u << 5, true);
    Spawn4Ctx s = { n, fn + 4u };
    u32 obj = RomGbaSpawnEffectCb(n->c.r[1], n->c.r[2], n->c.r[3], n->c.r[4], spawn4_cb, &s);
    if (n->fail) return;
    n->c.r[0] = obj;
    hle_adds(n, obj, 0);
    hle_pop(n, 1u << 5, true);
}

/* 0x080E9988 (BM +0xC): push {lr}; push {r5}; ObjectSpawn_4(0x6B, r1-r4);
 * r0 = the object (adds), r5 restored; a new object gets +0x4C = r5 (the C's store) */
static void b_spawn_parent6b(HleNest* n) {
    uint8_t* ew = ewram_base(n->emu);
    if (!ew) { n->fail = true; return; }
    uint32_t fn = n->c.r[15] & ~1u, parent = n->c.r[5];
    hle_push(n, 0, true);
    hle_push(n, 1u << 5, false);
    Spawn4Ctx s = { n, fn + 6u };
    u32 obj = RomGbaSpawnKind4WithParent6BCb(ew, n->c.r[1], n->c.r[2], n->c.r[3], n->c.r[4], parent, spawn4_cb, &s);
    if (n->fail) return;
    n->c.r[0] = obj;
    hle_adds(n, obj, 0);
    hle_pop(n, 1u << 5, false);
    hle_pop(n, 0, true);
}
HLE_BODY(hle_kind5_spawn, b_kind5_spawn, 40, false)      /* estimate */
HLE_BODY(hle_spawn_effect, b_spawn_effect, 12, false)    /* estimate */
HLE_BODY(hle_spawn_parent6b, b_spawn_parent6b, 16, false) /* estimate */

/* 0x08025CC6 (BM +4) OamAffinePoolFree(r0 = slot): [0x0200A42C] &= ~(0x80000000
 * >> r0). r3 = the word's address, r1 = the new word, r2 = the bit; C = 0 (the
 * shifts), N and Z of the bics. A slot of 32 or more (lsrs takes r0's low byte)
 * is declined: the C refuses it. */
#define AFFINE_POOL 0x0200A42Cu
static int hle_affine_free(Emu* emu, EmuCpu* c, void* user) {
    uint8_t* ew = ewram_base(emu);
    if (!ew || c->r[0] >= 32u) return -1;
    uint32_t bit = 0x80000000u >> c->r[0];
    RomGbaOamAffinePoolFree(ew, c->r[0]);
    uint32_t w = emu_read32(emu, AFFINE_POOL);
    if (MUTATE(user)) w ^= 1u, emu_write32(emu, AFFINE_POOL, w);
    c->r[1] = w, c->r[2] = bit, c->r[3] = AFFINE_POOL;
    c->cpsr = set_cv(nz(c->cpsr, w), 0, !!(c->cpsr & EMU_CPSR_V));
    c->r[15] = c->r[14];
    return 14;
}

/* 0x08002DBE SpriteObj_FreeAffine(r5 = object): push {r5, lr}; r5 += [+2] & 0xF0
 * (the sprite); if its +0x11 has bits 0-1: clear them, +0x13 &= ~0x3E and free
 * slot (+0x13 & 0x3E) >> 1. The C makes the stores and the free first (they
 * repeat: the free's hook clears the same bit again). */
static void b_free_affine(HleNest* n) {
    uint8_t* ew = ewram_base(n->emu);
    uint32_t obj = n->c.r[5];
    if (!ew || obj < 0x02000000u || obj + 3u > 0x02040000u) { n->fail = true; return; }
    uint32_t off = emu_read8(n->emu, obj + 2u) & 0xF0u, spr = obj + off;
    if (spr + 0x14u > 0x02040000u) { n->fail = true; return; }
    uint32_t b11 = emu_read8(n->emu, spr + 0x11u), b13 = emu_read8(n->emu, spr + 0x13u);
    hle_push(n, 1u << 5, true);
    n->c.r[3] = off;
    hle_adds(n, obj, off);
    n->c.r[5] = spr;
    RomGbaSpriteObjFreeAffine(ew, obj);
    n->c.r[0] = b11, n->c.r[1] = 3;
    hle_nz(n, b11 & 3u);
    if (b11 & 3u) {
        n->c.r[2] = b13 & ~0x3Eu;
        n->c.r[0] = (b13 & 0x3Eu) >> 1;
        hle_nz(n, n->c.r[2]);
        n->c.r[1] = 0x3E;
        hle_call(n, "OamAffinePoolFree", 0x08002DE6u);
        if (n->fail) return;
    }
    hle_pop(n, 1u << 5, true);
}

/* 0x0800449A ObjectKind5_Delete(r5 = object): push {lr}; [0x0200B140] &=
 * ~(0x80000000 >> [+3]), [+0] = 0 (cprep57's callback form makes both), then
 * SpriteObj_FreeAffine. */
typedef struct { HleNest* n; } K5DelCtx;
static void k5del_free(void* x, u32 obj) {
    K5DelCtx* k = x;
    HleNest* n = k->n;
    uint32_t idx = emu_read8(n->emu, obj + 3u), bit = idx < 32u ? 0x80000000u >> idx : 0u;
    n->c.r[0] = bit;
    n->c.r[1] = 0;
    n->c.r[2] = emu_read32(n->emu, KIND5_MASK);
    hle_nz(n, 0);
    hle_call(n, "SpriteObj_FreeAffine", 0x080044B0u);
}
static void b_kind5_delete(HleNest* n) {
    uint8_t* ew = ewram_base(n->emu);
    uint32_t obj = n->c.r[5];
    if (!ew || obj < 0x02000000u || obj + 4u > 0x02040000u) { n->fail = true; return; }
    hle_push(n, 0, true);
    K5DelCtx k = { n };
    RomGbaObjKind5DeleteCb(ew, obj, k5del_free, &k);
    if (n->fail) return;
    hle_pop(n, 0, true);
}
HLE_BODY(hle_free_affine, b_free_affine, 30, true)    /* estimate */
HLE_BODY(hle_kind5_delete, b_kind5_delete, 24, true)  /* estimate */

/* ---- N15 part 8: the kind-0/2 deletes and Object_DeleteKindsByMask ---- */
#define KIND0_MASK 0x0200A5FCu
#define KIND2_MASK 0x020015D0u

/* 0x0800390E ObjectKind0_Delete / 0x0800427A ObjectKind2_Delete (r5 = object):
 * the same code as ObjectKind5_Delete with another mask word. Both make their
 * two stores here: kind 0 has no C yet, and kind 2's C (RomGbaObjectKind2Delete)
 * frees the affine slot itself, so the hooked free after it would see a freed
 * slot and return another r0. It needs a callback form like kind 5's. */
static void kind_delete(HleNest* n, uint32_t mask_addr) {
    uint8_t* ew = ewram_base(n->emu);
    uint32_t obj = n->c.r[5];
    if (!ew || obj < 0x02000000u || obj + 4u > 0x02040000u) { n->fail = true; return; }
    uint32_t idx = emu_read8(n->emu, obj + 3u), bit = idx < 32u ? 0x80000000u >> idx : 0u;
    hle_push(n, 0, true);
    emu_write32(n->emu, mask_addr, emu_read32(n->emu, mask_addr) & ~bit);
    emu_write8(n->emu, obj, 0);
    n->c.r[0] = bit;
    n->c.r[1] = 0;
    n->c.r[2] = emu_read32(n->emu, mask_addr);
    hle_nz(n, 0);
    hle_call(n, "SpriteObj_FreeAffine", (n->c.r[15] & ~1u) + 0x16u);
    if (n->fail) return;
    hle_pop(n, 0, true);
}
static void b_kind0_delete(HleNest* n) { kind_delete(n, KIND0_MASK); }
static void b_kind2_delete(HleNest* n) { kind_delete(n, KIND2_MASK); }

/* ---- N15 part 9: cprep62's kind-2 spawn and the NPC spawn list ---- */
#define KIND2_POOL 0x02006140u
#define KIND2_END 0x02006EC0u

/* a bl to a hooked function whose body finds its own bl addresses from r15 */
static void call_at(HleNest* n, const char* name, uint32_t bl, uint32_t target) {
    uint32_t pc = n->c.r[15];
    n->c.r[15] = target;
    hle_call(n, name, bl);
    n->c.r[15] = pc;
}

/* 0x08004224 ObjectKind2_Spawn(r0-r4): push {r0-r4, lr}; the first free of 16
 * slots (0xD8 bytes) gets its mask bit, ByteFill(+4, 0x9C, 0x7E) at 0x0800424E,
 * then the C's stores; r5 = the slot, r0 = 0, r1 = 0x8C, r2-r4 as passed, N = Z
 * = 0 and C, V from ByteFill. Full: r5 = 0, r0-r4 as passed, the scan's last
 * cmp then movs r5, #0. */
typedef struct { HleNest* n; } Kind2Ctx;
static void k2_fill(void* x, u32 dst, u32 size, u8 val) {
    HleNest* n = ((Kind2Ctx*) x)->n;
    n->c.r[0] = dst, n->c.r[1] = size, n->c.r[2] = val;
    /* bl ByteFill at 0x0800424E, made here (ByteFill has no row, see mem_bcd.c):
     * r1 = 0, r0 and r2 kept, subs r1, #1 = 0 (Z = C = 1, N = V = 0) */
    if (n->fail) return;
    uint8_t* ew = ewram_base(n->emu);
    if (!size || !RomGbaByteFill(ew, dst, size, val)) { n->fail = true; return; }
    n->c.r[0] = dst, n->c.r[1] = 0, n->c.r[2] = val;
    n->c.r[14] = 0x08004253u;
    n->c.cpsr = set_cv(nz(n->c.cpsr, 0), 1, 0);
    n->cyc += 4 + 6 * (int) size;
}
static void b_kind2_spawn(HleNest* n) {
    uint8_t* ew = ewram_base(n->emu);
    if (!ew) { n->fail = true; return; }
    const u32 p[5] = { n->c.r[0], n->c.r[1], n->c.r[2], n->c.r[3], n->c.r[4] };
    uint32_t mask = emu_read32(n->emu, KIND2_MASK), bit = 0x80000000u, slot = KIND2_POOL;
    bool full = false;
    while (mask & bit) {
        bit >>= 1;
        slot += 0xD8u;
        n->c.cpsr = flags_cmp(n->c.cpsr, slot, KIND2_END);
        if (slot >= KIND2_END) { full = true; break; }
    }
    hle_push(n, 0x1Fu, true);
    if (full) {
        if (RomGbaObjKind2SpawnCb(ew, p, NULL, NULL) != 0u) { n->fail = true; return; }
        n->c.r[5] = 0;
        hle_nz(n, 0);
        hle_pop(n, 0x1Fu, true);
        return;
    }
    Kind2Ctx k = { n };
    u32 obj = RomGbaObjKind2SpawnCb(ew, p, k2_fill, &k);
    if (n->fail) return;
    if (obj != slot) { n->fail = true; return; }
    hle_pop(n, 0x1Fu, true);
    n->c.r[5] = obj;
    n->c.r[0] = 0, n->c.r[1] = 0x8C;
    hle_nz(n, 0x8C);
}

/* 0x08026774 (BM +4) NpcSpawnEntry(r1 = index, r2 = script): push {lr}, push
 * {r0-r2}; ObjectKind2_Spawn(0, r1-r4); pop {r0-r2}; tst r5, r5; a slot gets
 * +0x10 = index, +0x60 = script (the C's stores). */
typedef struct { HleNest* n; uint32_t bl; } NpcEntryCtx;
static u32 npc_entry_spawn(void* x, u32 r0) {
    NpcEntryCtx* k = x;
    k->n->c.r[0] = r0;
    hle_nz(k->n, r0);  /* movs r0, #0 */
    call_at(k->n, "ObjectKind2_Spawn", k->bl, 0x08004224u);
    return k->n->fail ? 0u : k->n->c.r[5];
}
static void b_npc_spawn_entry(HleNest* n) {
    uint8_t* ew = ewram_base(n->emu);
    if (!ew) { n->fail = true; return; }
    uint32_t fn = n->c.r[15] & ~1u;
    hle_push(n, 0, true);
    hle_push(n, 0x7u, false);
    NpcEntryCtx k = { n, fn + 6u };
    u32 obj = RomGbaNpcSpawnEntryCb(ew, n->c.r[1], n->c.r[2], npc_entry_spawn, &k);
    if (n->fail) return;
    hle_pop(n, 0x7u, false);
    hle_nz(n, obj);
    hle_pop(n, 0, true);
}

/* 0x08026748 (BM +4) NpcSpawnList(r0 = list): push {r4-r6, lr}; r4 = [sl+0x40];
 * the same list as [r4+0x34]: done (flags of the cmp, r1 = it). Else store it,
 * Object_DeleteKindsByMask(4) between push/pop {r0}, then NpcSpawnEntry for each
 * word until 0xFF (r0 = its address, r1 = index, r2 = the word). Exit: r0 at the
 * 0xFF, r1 = the count, r2 = 0xFF, flags of cmp r2, #0xFF. A list that isn't
 * word-aligned EWRAM or ROM, or longer than 256 entries, is declined (txn). */
typedef struct { HleNest* n; uint32_t fn; } NpcListCtx;
static void npc_list_delete(void* x, u32 mask) {
    NpcListCtx* l = x;
    HleNest* n = l->n;
    hle_push(n, 1u, false);
    n->c.r[0] = mask;
    hle_nz(n, mask);
    call_at(n, "ObjectDeleteKindsByMask", l->fn + 0x12u, 0x08003516u);
    if (n->fail) return;
    hle_pop(n, 1u, false);
}
static u32 npc_list_entry(void* x, u32 ptr, u32 idx, u32 word) {
    NpcListCtx* l = x;
    HleNest* n = l->n;
    if (n->fail) return 0u;
    n->c.r[0] = ptr, n->c.r[1] = idx, n->c.r[2] = word;
    hle_cmp(n, word, 0xFFu);
    call_at(n, "NpcSpawnEntry", l->fn + 0x20u, l->fn + 0x2Cu);
    n->cyc += 10;  /* adds, adds, b, ldr, cmp, beq */
    return n->c.r[5];
}
static void b_npc_spawn_list(HleNest* n) {
    uint8_t* ew = ewram_base(n->emu);
    uint32_t fn = n->c.r[15] & ~1u, list = n->c.r[0], sl = n->c.r[10];
    if (!ew || sl < 0x02000000u || sl + 0x44u > 0x02040000u) { n->fail = true; return; }
    uint32_t gs = emu_read32(n->emu, sl + 0x40u);
    if (gs < 0x02000000u || gs + 0x38u > 0x02040000u || (gs & 3u)) { n->fail = true; return; }
    uint32_t cur = emu_read32(n->emu, gs + 0x34u);
    hle_push(n, 0x70u, true);
    n->c.r[4] = gs, n->c.r[1] = cur;
    hle_cmp(n, list, cur);
    if (list != cur) {
        n->cyc += 24;  /* the store, push/pop {r0}, movs; estimate */
        bool ewl = list >= 0x02000000u && list < 0x02040000u, roml = list >= 0x08000000u && list < 0x08000000u + HLE_ROM_SIZE;
        if ((list & 3u) || !(ewl || roml)) { n->fail = true; return; }
        NpcListCtx l = { n, fn };
        const struct RomGbaNpcSpawnListCalls calls = { npc_list_delete, npc_list_entry };
        u32 cnt = RomGbaNpcSpawnListCb(ew, hle_rom(n->emu), HLE_ROM_SIZE, sl, list, 256u, &calls, &l);
        if (n->fail || cnt >= 256u) { n->fail = true; return; }
        n->c.r[0] = list + 4u * cnt, n->c.r[1] = cnt, n->c.r[2] = 0xFFu;
        hle_cmp(n, 0xFFu, 0xFFu);
    }
    hle_pop(n, 0x70u, true);
}

/* 0x0802A438 (BM +4) NpcClearList: push {r4-r7, lr}; NpcSpawnList(the empty list
 * that follows it, 0x0802A448); pop. C: RomGbaNpcClearListCb (cprep62). */
typedef struct { HleNest* n; uint32_t fn, d; } NpcMapCtx;
static void npc_map_spawn(void* x, u32 list) {
    NpcMapCtx* m = x;
    HleNest* n = m->n;
    if (n->fail) return;
    n->c.r[0] = list;
    call_at(n, "NpcSpawnList", m->fn + (m->fn - m->d == 0x0802A438u ? 0x4u : 0x28u), 0x08026748u + m->d);
}
static void b_npc_clear_list(HleNest* n) {
    uint32_t fn = n->c.r[15] & ~1u, d = fn - 0x0802A438u;
    hle_push(n, 0xF0u, true);
    NpcMapCtx m = { n, fn, d };
    RomGbaNpcClearListCb(emu_read32(n->emu, fn + 0xCu), npc_map_spawn, &m);
    hle_pop(n, 0xF0u, true);
}

/* 0x0802A3D2 (BM +4) MapSpawnNPCs: if event flag 0x1181 is clear, NpcSpawnList(
 * table[group][map]) from [sl+0x40]+4/+5 (BN4_RW_MAP_NPCS below group 0x80,
 * BN4_CW_MAP_NPCS above); then clears the flag. Before the spawn: r3 = gs, r2 = the
 * group's map table, r1 = map * 4, flags of the lsls. C: RomGbaMapSpawnNpcsCb
 * (cprep58), which reads only EWRAM and ROM: a game state outside EWRAM, a map
 * table outside ROM or an unaligned word (ldr rotates) is declined (txn). */
static u32 npc_map_test(void* x, u32 hi, u32 lo) {
    NpcMapCtx* m = x;
    HleNest* n = m->n;
    n->c.r[0] = hi, n->c.r[1] = lo;
    hle_nz(n, lo);
    call_at(n, "TestEventFlagHL", m->fn + 6u, 0x0802509Cu + m->d);
    return n->fail || !(n->c.cpsr & EMU_CPSR_Z);
}
static void npc_map_list(void* x, u32 list) {
    NpcMapCtx* m = x;
    HleNest* n = m->n;
    uint32_t gs = emu_read32(n->emu, n->c.r[10] + 0x40u);
    uint32_t group = emu_read8(n->emu, gs + 4u), map = emu_read8(n->emu, gs + 5u);
    uint32_t tbl = emu_read32(n->emu, m->fn + (group < 0x80u ? 0x36u : 0x3Au));
    uint32_t gp = emu_read32(n->emu, tbl + 4u * (group & 0x7Fu));
    if ((gp & 3u) || gp < 0x08000000u || gp + 4u * map + 4u > 0x08000000u + HLE_ROM_SIZE) { n->fail = true; return; }
    n->c.r[3] = gs, n->c.r[2] = gp, n->c.r[1] = map << 2;
    n->c.cpsr = nz(set_cv(n->c.cpsr, 0, !!(n->c.cpsr & EMU_CPSR_V)), map << 2);
    n->cyc += 28;  /* the loads, cmp, branches and shifts; estimate */
    npc_map_spawn(x, list);
}
static void npc_map_clear(void* x, u32 hi, u32 lo) {
    NpcMapCtx* m = x;
    HleNest* n = m->n;
    if (n->fail) return;
    n->c.r[0] = hi, n->c.r[1] = lo;
    hle_nz(n, lo);
    call_at(n, "ClearEventFlagHL", m->fn + 0x30u, 0x08025064u + m->d);
}
static void b_map_spawn_npcs(HleNest* n) {
    uint8_t* ew = ewram_base(n->emu);
    uint32_t fn = n->c.r[15] & ~1u, d = fn - 0x0802A3D2u, sl = n->c.r[10];
    if (!ew || (sl & 3u) || sl < 0x02000000u || sl + 0x4Cu > 0x02040000u) { n->fail = true; return; }
    uint32_t gs = emu_read32(n->emu, sl + 0x40u);
    if (gs < 0x02000000u || gs + 6u > 0x02040000u) { n->fail = true; return; }
    hle_push(n, 0xF0u, true);
    NpcMapCtx m = { n, fn, d };
    const struct RomGbaMapSpawnNpcsCalls calls = { npc_map_test, npc_map_list, npc_map_clear };
    RomGbaMapSpawnNpcsCb(ew, hle_rom(n->emu), HLE_ROM_SIZE, sl, emu_read32(n->emu, fn + 0x36u),
                         emu_read32(n->emu, fn + 0x3Au), &calls, &m);
    hle_pop(n, 0xF0u, true);
}

/* a hooked function by its address (RS == BM here) */
static EmuHleFn hle_at(uint32_t addr) {
    for (int a = 0; a < hle_n_areas; ++a)
        for (int j = 0; j < *hle_areas[a].n; ++j)
            if (hle_areas[a].defs[j].addr == addr && !hle_areas[a].defs[j].bm_delta) return hle_areas[a].defs[j].fn;
    return NULL;
}

/* 0x08003516 Object_DeleteKindsByMask(r0 = kind mask): for each set bit k (kind
 * 0-5), the kind's mask word as it is then, and for each set bit of it, the
 * kind's delete (gObjectDeleteTable) with r5 = the object, called by mov lr, pc;
 * bx r7 (lr = the even 0x08003546). Transcribed: it has no stores of its own,
 * only the pushes. Exit: r0 = 0, r1-r3 the table pointers past the last kind,
 * r4-r7 restored, flags of cmp r0, #0. A mask of 0x40 or more would read past
 * the tables: declined. */
#define DEL_TABLE 0x080030CCu
#define POOL_TABLE 0x080030E4u
#define MASKP_TABLE 0x080030FCu
#define STRIDE_TABLE 0x08003114u
static void b_delete_kinds(HleNest* n) {
    uint32_t mask = n->c.r[0];
    if (mask >= 0x40u) { n->fail = true; return; }
    hle_push(n, 0xF0u, true);
    uint32_t t1 = DEL_TABLE, t2 = POOL_TABLE, t3 = MASKP_TABLE, t4 = STRIDE_TABLE;
    n->c.r[1] = t1, n->c.r[2] = t2, n->c.r[3] = t3, n->c.r[4] = t4;
    for (;;) {
        n->c.r[5] = 0;
        hle_cmp(n, mask, 0);
        if (!mask) break;
        if (mask & 1u) {
            n->c.r[0] = mask;
            hle_push(n, 1u, false);
            uint32_t obj = emu_read32(n->emu, t2), bit = 0x80000000u;
            uint32_t rem = emu_read32(n->emu, emu_read32(n->emu, t3));
            for (;;) {
                n->c.r[0] = obj, n->c.r[5] = bit, n->c.r[6] = rem;
                hle_nz(n, rem & bit);
                if (rem & bit) {
                    hle_push(n, 0x7Fu, false);
                    uint32_t target = emu_read32(n->emu, t1);
                    EmuHleFn fn = hle_at(target & ~1u);
                    n->c.r[7] = target;
                    n->c.r[5] = obj;
                    hle_adds(n, obj, 0);
                    uint32_t pc = n->c.r[15];
                    n->c.r[14] = 0x08003546u;
                    n->c.r[15] = target;  /* the callee finds its own bl addresses from r15 */
                    int cyc = fn ? fn(n->emu, &n->c, NULL) : -1;
                    n->c.r[15] = pc;
                    if (cyc < 0) { n->fail = true; return; }
                    n->cyc += cyc + 8;
                    hle_pop(n, 0x7Fu, false);
                }
                n->c.r[7] = 0;
                rem &= ~bit;
                bit >>= 1;
                n->c.r[5] = bit, n->c.r[6] = rem;
                hle_cmp(n, rem, 0);
                if (!rem) break;
                n->c.r[7] = emu_read32(n->emu, t4);
                obj += n->c.r[7];
                n->c.r[0] = obj;
                n->cyc += 10;
            }
            hle_pop(n, 1u, false);
        }
        mask >>= 1;
        t1 += 4, t2 += 4, t3 += 4, t4 += 4;
        n->c.r[0] = mask, n->c.r[1] = t1, n->c.r[2] = t2, n->c.r[3] = t3, n->c.r[4] = t4;
        n->cyc += 12;
    }
    n->c.r[0] = 0;
    hle_pop(n, 0xF0u, true);
}
/* ---- N15 part 11: kind 0's spawn and the object spawn list ---- */
#define KIND0_POOL 0x0200A610u
#define KIND0_END 0x0200A6B8u  /* one 0xA8-byte slot */

/* 0x080038D4 ObjectKind0_Spawn(r0-r4): push {r0-r4, lr}; the first free slot
 * (mask bit from 0x80000000) gets its bit, +0 = 9, pop {r0-r4}, +1 = r0 (byte),
 * +0x24/+0x28/+0x2C = r1-r3, +4 = r4, +8 = 0; r5 = the slot, r0 = 0, flags of
 * movs r0, #0 (C, V of the movs/lsls before: C = 0). Full: the scan's adds and
 * cmp, then movs r5, #0; r0-r4 as passed. Transcribed: no decomp C, like
 * ObjectKind0_Delete. */
static void b_kind0_spawn(HleNest* n) {
    if (!ewram_base(n->emu)) { n->fail = true; return; }
    const uint32_t p[5] = { n->c.r[0], n->c.r[1], n->c.r[2], n->c.r[3], n->c.r[4] };
    uint32_t mask = emu_read32(n->emu, KIND0_MASK), bit = 0x80000000u, slot = KIND0_POOL;
    hle_push(n, 0x1Fu, true);
    n->c.cpsr = set_cv(nz(n->c.cpsr, bit), 0, !!(n->c.cpsr & EMU_CPSR_V));  /* lsls r1, r1, #0x18: C = 0 */
    for (;;) {
        hle_nz(n, mask & bit);
        if (!(mask & bit)) break;
        int c = (int) (bit & 1u);
        bit >>= 1;
        n->c.cpsr = set_cv(nz(n->c.cpsr, bit), c, !!(n->c.cpsr & EMU_CPSR_V));
        hle_adds(n, slot, 0xA8u);
        slot += 0xA8u;
        hle_cmp(n, slot, KIND0_END);
        n->cyc += 12;
        if ((int32_t) slot >= (int32_t) KIND0_END) {
            n->c.r[5] = 0;
            hle_nz(n, 0);
            hle_pop(n, 0x1Fu, true);
            return;
        }
    }
    mask |= bit;
    emu_write32(n->emu, KIND0_MASK, mask);
    emu_write8(n->emu, slot, 9);
    emu_write8(n->emu, slot + 1u, (uint8_t) p[0]);
    emu_write32(n->emu, slot + 0x24u, p[1]);
    emu_write32(n->emu, slot + 0x28u, p[2]);
    emu_write32(n->emu, slot + 0x2Cu, p[3]);
    emu_write32(n->emu, slot + 4u, p[4]);
    emu_write32(n->emu, slot + 8u, 0);
    hle_pop(n, 0x1Fu, true);  /* pop {r0-r4} then pop {pc}: the same words */
    n->c.r[0] = 0, n->c.r[5] = slot;
    hle_nz(n, 0);
}

/* 0x080034E4 Object_SpawnList(r0 = list): push {r4-r7, lr}; for each 0x14-byte
 * entry up to kind 0xFF: push {r4, r7}; the kind's spawn (gObjectSpawnTable
 * 0x080030B4) with r0 = +1 (byte), r1-r4 = +4..+0x10, called by mov lr, pc; bx
 * r6 (lr = the even 0x08003506); pop {r4, r7}; a non-zero r5 counts. Exit: r0 =
 * the count, r1 = 0xFF, r6 = the last spawn's address, r7 = the terminator,
 * flags of the adds r0, r4, #0. Declined:
 * a list not word aligned, over 64 entries, or a kind past 7 or without a hook. */
#define SPAWN_TABLE 0x080030B4u
static void b_spawn_list(HleNest* n) {
    uint32_t e = n->c.r[0];
    if (e & 3u) { n->fail = true; return; }
    for (uint32_t i = 0;; ++i, e += 0x14u) {
        uint32_t k = emu_read8(n->emu, e);
        if (k == 0xFFu) break;
        if (i >= 64 || k > 7 || !hle_at(emu_read32(n->emu, SPAWN_TABLE + 4u * k) & ~1u)) { n->fail = true; return; }
    }
    hle_push(n, 0xF0u, true);
    uint32_t r4 = 0, r7 = n->c.r[0];
    n->c.r[7] = r7, n->c.r[4] = 0;
    for (;;) {
        uint32_t k = emu_read8(n->emu, r7);
        n->c.r[0] = SPAWN_TABLE, n->c.r[1] = k;
        hle_cmp(n, k, 0xFFu);
        if (k == 0xFFu) break;
        uint32_t target = emu_read32(n->emu, SPAWN_TABLE + 4u * k);
        n->c.r[1] = k << 2, n->c.r[6] = target;
        n->c.cpsr = set_cv(nz(n->c.cpsr, k << 2), 0, !!(n->c.cpsr & EMU_CPSR_V));
        hle_push(n, 0x90u, false);
        n->c.r[0] = emu_read8(n->emu, r7 + 1u);
        for (uint32_t j = 0; j < 4; ++j) n->c.r[1 + j] = emu_read32(n->emu, r7 + 4u + 4u * j);
        EmuHleFn fn = hle_at(target & ~1u);
        uint32_t pc = n->c.r[15];
        n->c.r[14] = 0x08003506u;
        n->c.r[15] = target & ~1u;  /* the callee finds its own bl addresses from r15 */
        int cyc = fn ? fn(n->emu, &n->c, NULL) : -1;
        n->c.r[15] = pc;
        if (cyc < 0) { n->fail = true; return; }
        n->cyc += cyc + 128;  /* the entry's loads and the call (probe: 254 = 38 + 128 + kind 0's 88) */
        hle_pop(n, 0x90u, false);
        n->c.r[4] = r4, n->c.r[7] = r7;
        hle_nz(n, n->c.r[5]);
        if (n->c.r[5]) hle_adds(n, r4, 1u), n->c.r[4] = ++r4;
        hle_adds(n, r7, 0x14u);
        n->c.r[7] = r7 += 0x14u;
    }
    n->c.r[0] = r4;
    hle_adds(n, r4, 0);
    hle_pop(n, 0xF0u, true);
}

HLE_BODY(hle_kind0_delete, b_kind0_delete, 24, true)   /* estimates */
HLE_BODY(hle_kind2_delete, b_kind2_delete, 24, true)
HLE_BODY(hle_delete_kinds, b_delete_kinds, 30, true)
HLE_BODY(hle_kind2_spawn, b_kind2_spawn, 60, true)     /* estimates */
HLE_BODY(hle_npc_spawn_entry, b_npc_spawn_entry, 20, true)
HLE_BODY(hle_npc_spawn_list, b_npc_spawn_list, 20, true)  /* the same list: 20 (--hle probe) */
HLE_BODY(hle_npc_clear_list, b_npc_clear_list, 16, true)  /* estimate: no calls in the corpus */
HLE_BODY(hle_map_spawn_npcs, b_map_spawn_npcs, 83, true)  /* --hle probe 195 = 83 + the flag test, lookup, same-list spawn and clear */
HLE_BODY(hle_kind0_spawn, b_kind0_spawn, 88, true)    /* --hle probe: 88 (a free slot) */
HLE_BODY(hle_spawn_list, b_spawn_list, 38, true)     /* --hle probe: 38 for the empty list */

const HleDef hle_defs_objects[] = {
    { "ObjectList_Init", 0x0800312Cu, 0, 0x49064805u, hle_objlist_init, { 0x0800313Eu }, false, true },
    { "ObjectList_InsertAfterCurrent", 0x0800337Cu, 0, 0x2010B500u, hle_objlist_after, { 0x0800339Eu }, false, true },
    { "ObjectList_InsertTail", 0x080033A4u, 0, 0x1A282010u, hle_objlist_tail, { 0x080033B4u }, false, true },
    { "ObjectList_InsertHead", 0x080033BCu, 0, 0x1A282010u, hle_objlist_head, { 0x080033CCu }, false, false },
    { "Object_Delete", 0x080033D4u, 0, 0x2100B520u, hle_object_delete, { 0x08003404u }, false, true },
    { "ObjectSpawn_Common", 0x08003210u, 0, 0xB081B5D0u, hle_spawn_common, { 0x08003262u }, true, true },
    { "ObjectSpawn_1", 0x080032B8u, 0, 0xB085B580u, hle_spawn_1, { 0x080032D2u }, true, true },
    { "ObjectSpawn_1_Last", 0x080032D4u, 0, 0xB085B580u, hle_spawn_1_last, { 0x080032EEu }, true, false },
    { "ObjectSpawn_3", 0x080032F0u, 0, 0xB085B580u, hle_spawn_3, { 0x0800330Au }, true, false },
    { "ObjectSpawn_3_Last", 0x0800330Cu, 0, 0xB085B580u, hle_spawn_3_last, { 0x08003326u }, true, false },
    { "ObjectSpawn_3_First", 0x08003328u, 0, 0xB085B580u, hle_spawn_3_first, { 0x08003342u }, true, false },
    { "ObjectSpawn_4", 0x08003344u, 0, 0xB085B580u, hle_spawn_4, { 0x0800335Eu }, true, true },
    { "ObjectSpawn_1_Last2", 0x08003360u, 0, 0xB085B580u, hle_spawn_1_last2, { 0x0800337Au }, true, false },
    { "ObjectKind5_Spawn", 0x08004460u, 0, 0x4854B51Fu, hle_kind5_spawn, { 0x08004494u, 0x08004498u }, false, false },
    { "ObjectKind5_Delete", 0x0800449Au, 0, 0x2080B500u, hle_kind5_delete, { 0x080044B4u }, false, false },
    { "ObjectKind0_Delete", 0x0800390Eu, 0, 0x2080B500u, hle_kind0_delete, { 0x08003928u }, false, false },
    { "ObjectKind2_Delete", 0x0800427Au, 0, 0x2080B500u, hle_kind2_delete, { 0x08004294u }, false, false },
    { "ObjectDeleteKindsByMask", 0x08003516u, 0, 0x4913B5F0u, hle_delete_kinds, { 0x08003566u }, false, false },
    { "ObjectKind2_Spawn", 0x08004224u, 0, 0x485AB51Fu, hle_kind2_spawn, { 0x08004274u, 0x08004278u }, false, false },
    { "NpcSpawnEntry", 0x08026774u, 4, 0xB407B500u, hle_npc_spawn_entry, { 0x08026788u }, false, false },
    { "NpcSpawnList", 0x08026748u, 4, 0x4654B570u, hle_npc_spawn_list, { 0x08026772u }, false, false },
    { "NpcClearList", 0x0802A438u, 4, 0x4802B5F0u, hle_npc_clear_list, { 0x0802A440u }, false, false },
    { "MapSpawnNPCs", 0x0802A3D2u, 4, 0x2011B5F0u, hle_map_spawn_npcs, { 0x0802A406u }, false, false },
    { "ObjectKind0_Spawn", 0x080038D4u, 0, 0x4850B51Fu, hle_kind0_spawn, { 0x08003908u, 0x0800390Cu }, false, false },
    { "Object_SpawnList", 0x080034E4u, 0, 0x1C07B5F0u, hle_spawn_list, { 0x08003514u }, false, false },
    { "OamAffinePoolFree", 0x08025CC6u, 4, 0x68194B36u, hle_affine_free, { 0x08025CD4u }, false, false },
    { "SpriteObj_FreeAffine", 0x08002DBEu, 0, 0x78ABB520u, hle_free_affine, { 0x08002DEAu }, false, false },
    { "ObjectSpawn_4_Effect", 0x080E18EEu, 0xC, 0x2000B520u, hle_spawn_effect, { 0x080E18F8u }, true, false },
    { "ObjectSpawn_4_Parent6B", 0x080E9988u, 0xC, 0xB420B500u, hle_spawn_parent6b, { 0x080E999Au }, true, false },
    { "SpriteCache_Init", 0x08002A18u, 0, 0x4D97B520u, hle_cache_init, { 0x08002A48u }, true, true },
    { "SpriteCache_Lookup", 0x08002ACAu, 0, 0x4D6AB520u, hle_cache_lookup, { 0x08002AE0u, 0x08002AEAu }, false, true },
    { "SpriteCache_ClearNextSlot", 0x08002C54u, 0, 0x782BB5FFu, hle_cache_clear_next, { 0x08002C70u }, false, false },
    { "SpriteCache_Stub", 0x08002C72u, 0, 0xBD20B520u, hle_cache_stub, { 0x08002C74u }, false, false },
};
const int hle_n_objects = (int) (sizeof hle_defs_objects / sizeof hle_defs_objects[0]);

/* C-2 batch 6: a valid list head -> nodes 0..m-1 -> tail at 0x0203DC00 (0x40
 * apart), a current object, and the inputs of one list or spawn function. */
#define FUZZ_OBJ_NODES 0x0203DC00u
#define FUZZ_OBJ_PARAMS 0x0203DF00u
static void fuzz_objlist(Emu* emu, const char* n, EmuCpu* c) {
    uint32_t m = frand() % 5;
    uint32_t prev = ROM_OBJLIST_HEAD_ADDR;
    for (uint32_t k = 0; k < 0x300; k += 4) emu_write32(emu, FUZZ_OBJ_NODES + k, frand());
    emu_write32(emu, ROM_OBJLIST_HEAD_ADDR, 0);
    for (uint32_t i = 0; i < m; ++i) {
        uint32_t node = FUZZ_OBJ_NODES + 0x40 * i;
        emu_write32(emu, prev + 4, node);
        emu_write32(emu, node, prev);
        prev = node;
    }
    emu_write32(emu, prev + 4, ROM_OBJLIST_TAIL_ADDR);
    emu_write32(emu, ROM_OBJLIST_TAIL_ADDR, prev);
    emu_write32(emu, ROM_OBJLIST_TAIL_ADDR + 4, 0);
    uint32_t added = FUZZ_OBJ_NODES + 0x40 * 6, k = frand() % 6;
    uint32_t cur = k == 0 || !m ? 0 : k == 1 && !strncmp(n, "ObjectList_", 11) ? added : FUZZ_OBJ_NODES + 0x40 * (frand() % m);
    emu_write32(emu, ROM_OBJLIST_CURRENT_ADDR, cur);
    if (!strncmp(n, "ObjectList_", 11)) {
        c->r[5] = added + 0x10;
        return;
    }
    if (!strcmp(n, "Object_Delete")) {
        /* a listed node; its sprite (obj + 0..0xF0) may overlap the other nodes */
        uint32_t obj = FUZZ_OBJ_NODES + 0x40 * (m ? frand() % m : 6) + 0x10;
        if (!m) {  /* an unlisted node needs links */
            emu_write32(emu, obj - 0x10, ROM_OBJLIST_HEAD_ADDR);
            emu_write32(emu, obj - 0x0C, ROM_OBJLIST_TAIL_ADDR);
        }
        uint32_t off = frand() % 4 ? 0x50 + 0x10 * (frand() % 11) : 0;
        emu_write8(emu, obj + 2, (uint8_t) (off | frand() % 6));
        emu_write8(emu, obj + 3, (uint8_t) (frand() % 4 ? frand() % 32 : frand()));
        if (off) emu_write8(emu, obj + off + 0x11, (uint8_t) (frand() & 1 ? frand() & 0xFC : frand()));
        c->r[5] = obj;
        return;
    }
    /* spawns: the pool mask empty, partly or fully taken */
    static const uint32_t KINDS[3] = { 1, 3, 4 };
    uint32_t kind = !strncmp(n, "ObjectSpawn_1", 13) ? 1 : !strncmp(n, "ObjectSpawn_3", 13) ? 3
                  : !strncmp(n, "ObjectSpawn_4", 13) ? 4 : KINDS[frand() % 3];
    uint32_t mask = emu_read32(emu, 0x08003268u + 16 * kind), f = frand() % 5;
    emu_write32(emu, mask, f == 0 ? 0xFFFFFFFFu : f == 1 ? 0 : f == 2 ? 0xFFFFFFFFu << (frand() % 32) : frand());
    if (!strcmp(n, "ObjectSpawn_Common")) {
        for (uint32_t i = 0; i < 5; ++i) emu_write32(emu, FUZZ_OBJ_PARAMS + 4 * i, frand());
        c->r[0] = (frand() & 0xFFFFFFF0u) | kind;
        c->r[1] = FUZZ_OBJ_PARAMS;
    }
}

/* --hle-fuzz inputs for this area's functions: n = the name, c = the registers
 * (r0-r7 random already), sl = the toolkit pointer of the last real call. */
void hle_fuzz_objects(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    (void) emu, (void) n, (void) c, (void) sl;
    /* C-2 batch 6: nodes and spawn params at 0x0203DC00..0x0203DFFF (above the
     * kind-3 pool, which ends at 0x0203DB70); the real list, pools and cache */
    if (!strcmp(n, "ObjectKind0_Spawn") || !strcmp(n, "Object_SpawnList")) {
        /* kinds 0, 2 and 5 (bitmask pools); 1, 3 and 4 link list nodes (see
         * ObjectDeleteKindsByMask below). Masks as their spawns' fuzz. */
        uint32_t k = frand() % 3;
        emu_write32(emu, KIND0_MASK, k == 0 ? 0xFFFFFFFFu : k == 1 ? 0 : frand());
        if (!strcmp(n, "Object_SpawnList")) {
            k = frand() % 5;
            emu_write32(emu, KIND2_MASK, k == 0 ? 0xFFFF0000u | frand() : k == 1 ? 0 : frand());
            k = frand() % 5;
            emu_write32(emu, KIND5_MASK, k == 0 ? 0xFFFFFFFFu : k == 1 ? 0 : frand());
            static const uint8_t kinds[] = { 0, 2, 5 };
            uint32_t m = frand() % 4, list = FUZZ_OBJ_PARAMS + 0x80u;
            for (uint32_t i = 0; i < m; ++i) {
                for (uint32_t j = 0; j < 0x14u; j += 4) emu_write32(emu, list + 0x14u * i + j, frand());
                emu_write8(emu, list + 0x14u * i, kinds[frand() % 3]);
            }
            emu_write8(emu, list + 0x14u * m, 0xFFu);
            c->r[0] = list;
        }
        return;
    }
    if (!strncmp(n, "ObjectList_", 11) || !strncmp(n, "Object_", 7) || !strncmp(n, "ObjectSpawn_", 12)) {
        fuzz_objlist(emu, n, c);
        return;
    }
    if (!strcmp(n, "OamAffinePoolFree")) {
        emu_write32(emu, AFFINE_POOL, frand());
        c->r[0] = frand() % 8 ? frand() % 32 : frand();
        return;
    }
    if (!strcmp(n, "ObjectDeleteKindsByMask")) {
        /* kinds 0, 2 and 5 only (mask 0x25): their deletes clear bits and free
         * affine slots. Kinds 1, 3 and 4 delete through Object_Delete, which
         * unlinks list nodes: on a slot the game never filled, the asm follows
         * garbage pointers and crashes the run (the first N15 part 9 gate). Real
         * calls cover those kinds. The mask words stay the game's: a bit set on
         * an empty slot outlives the call and later code runs the slot. */
        c->r[0] = frand() % 0x40 & 0x25u;  /* not 0x40 and up: the C declines, but the asm reads past its tables and never returns */
        return;
    }
    if (!strcmp(n, "SpriteObj_FreeAffine") || (!strncmp(n, "ObjectKind", 10) && strstr(n, "_Delete"))) {
        uint32_t obj = !strcmp(n, "ObjectKind5_Delete") ? KIND5_POOL + 0xB8u * (frand() % 32)
                     : !strcmp(n, "ObjectKind0_Delete") ? 0x0200A610u + 0xA8u * (frand() % 32)
                     : !strcmp(n, "ObjectKind2_Delete") ? 0x02006140u + 0xD8u * (frand() % 32) : FUZZ_OBJ_NODES;
        for (uint32_t k = 0; k < 0x100; k += 4) emu_write32(emu, obj + k, frand());
        emu_write8(emu, obj + 2, (uint8_t) (frand() % 4 ? 0x10 * (frand() % 8) : frand()));
        emu_write8(emu, obj + 3, (uint8_t) (frand() % 8 ? frand() % 32 : frand()));
        emu_write32(emu, AFFINE_POOL, frand());
        emu_write32(emu, KIND5_MASK, frand());
        c->r[5] = obj;
        return;
    }
    if (!strcmp(n, "MapSpawnNPCs") || !strcmp(n, "NpcClearList")) {
        uint32_t k = frand() % 5;
        emu_write32(emu, KIND2_MASK, k == 0 ? 0xFFFF0000u | frand() : k == 1 ? 0 : frand());
        uint32_t gs = emu_read32(emu, c->r[10] + 0x40u), flags = emu_read32(emu, c->r[10] + 0x48u);
        if (gs >= 0x02000000u && gs + 0x38u <= 0x02040000u) {
            if (frand() % 2) emu_write32(emu, gs + 0x34u, frand());  /* not the list already set */
            if (!strcmp(n, "MapSpawnNPCs") && frand() % 2) {
                /* map 0 of a group: RW 0-5 or a CW group that has a table (9 of 0x80-0x94
                 * are null: the asm would read a list from the BIOS); else the game's own pair */
                static const uint8_t cw[] = { 0x80, 0x81, 0x82, 0x88, 0x8C, 0x8D, 0x8E, 0x90, 0x91, 0x92, 0x93, 0x94 };
                emu_write8(emu, gs + 4u, (uint8_t) (frand() % 2 ? frand() % 6 : cw[frand() % sizeof cw]));
                emu_write8(emu, gs + 5u, 0);
            }
        }
        uint8_t* fb = ram_ptr(emu, flags + 0x230u, 1);  /* event flag 0x1181 */
        if (fb) *fb = (uint8_t) (frand() % 3 ? *fb & ~0x40u : *fb | 0x40u);
        return;
    }
    if (!strcmp(n, "ObjectKind2_Spawn") || !strncmp(n, "NpcSpawn", 8)) {
        uint32_t k = frand() % 5;
        emu_write32(emu, KIND2_MASK, k == 0 ? 0xFFFF0000u | frand() : k == 1 ? 0 : k == 2 ? 0xFFFFFFFFu << (frand() % 32) : frand());
        if (!strcmp(n, "NpcSpawnList")) {
            /* a list of 0-5 script words at 0x0203DF00; sometimes the one already set */
            uint32_t m = frand() % 6, list = FUZZ_OBJ_PARAMS;
            for (uint32_t i = 0; i < m; ++i) {
                uint32_t w = frand();
                emu_write32(emu, list + 4u * i, w == 0xFFu ? 0 : w);
            }
            emu_write32(emu, list + 4u * m, 0xFFu);
            c->r[0] = list;  /* aligned only: the C declines others, and the asm then reads rotated words and runs off through memory */
            uint32_t gs = emu_read32(emu, c->r[10] + 0x40u);
            if (gs >= 0x02000000u && gs + 0x38u <= 0x02040000u)
                emu_write32(emu, gs + 0x34u, frand() % 4 ? frand() : c->r[0]);
        }
        return;
    }
    if (!strcmp(n, "ObjectKind5_Spawn")) {
        uint32_t k = frand() % 5;
        emu_write32(emu, KIND5_MASK, k == 0 ? 0xFFFFFFFFu : k == 1 ? 0 : k == 2 ? 0xFFFFFFFFu << (frand() % 32) : frand());
        return;
    }
    if (!strncmp(n, "SpriteCache_", 12)) {
        uint32_t cache = ROM_SPRITE_CACHE_ADDR, k = frand() % 4;
        uint16_t keys[8];
        emu_write8(emu, cache, (uint8_t) (k ? frand() % 9 : frand()));
        for (uint32_t i = 0; i < 8; ++i) {
            keys[i] = (uint16_t) (frand() % 3 ? frand() : frand() % 4);
            emu_write16(emu, cache + 4 + 2 * i, keys[i]);
            emu_write32(emu, cache + 0x14 + 4 * i, frand());
        }
        if (!strcmp(n, "SpriteCache_Lookup")) c->r[0] = k == 0 ? frand() : k == 1 ? frand() % 4 : keys[frand() % 8];
        if (!strcmp(n, "SpriteCache_ClearNextSlot")) c->r[5] = cache;
        return;
    }
}
