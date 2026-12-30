/* HLE hooks: tile animations 0x08002048..0x08002500 and PaletteEffect_Set
 * 0x08002524 (N15 part 10). C: decomp/src/modern/core_tile_anim_calls_rom.c
 * (cprep68) and core_npc_list_rom.c (cprep62, the start list). One area of the
 * hook table, joined in registry.c; the shared helpers and the HleDef row format
 * are in hle_util.h. All addresses are the same in Red Sun and Blue Moon.
 *
 * The 18 slots (0x18 bytes) are at 0x02009F50. A slot's handler is picked by the
 * byte at +0x14, a byte offset into gTileAnimHandlers (0x0800214C): 0 DMA copy,
 * 4 compose tiles, 8 patch map tiles, 0xC palette effect, 0x10 sound, 0x14 event
 * flag. Start and UpdateAll call it with mov lr, pc; bx r6 (lr even). Compose
 * (part 11) copies tiles with RomCopyTile4bpp (core_tilemap_rom.c). Patch-map
 * calls a full map redraw (0x0802650C) that has no hook: Start and UpdateAll
 * decline a call that would reach it, and any other offset (the asm would jump
 * through the next table).
 *
 * The C reads descriptors and frames from ROM only: a frame outside ROM or not
 * word aligned (ldr rotates) is declined. Composites are txn: a nested decline
 * puts EWRAM and IWRAM back. */
#include "hle_util.h"

#define TA_SLOTS    0x02009F50u
#define TA_NSLOTS   18u
#define TA_SLOT_SZ  0x18u
#define TA_STRIDES  0x08002134u
#define TA_HANDLERS 0x0800214Cu
#define TA_PALFX    0x0200A230u

/* bl at bl to the hooked `name` at target (its wrapper finds its bl sites from r15) */
static void call_at_fn(HleNest* n, const char* name, uint32_t bl, uint32_t target) {
    uint32_t pc = n->c.r[15];
    n->c.r[15] = target;
    hle_call(n, name, bl);
    n->c.r[15] = pc;
}

/* SetEventFlag and ClearEventFlag are 4 bytes later in Blue Moon */
static uint32_t ta_bm(Emu* emu) {
    char code[16];
    emu_game_code(emu, code);
    return strcmp(code, "AGB-B4BE") ? 0u : 4u;
}

static uint8_t* ta_ew(Emu* emu) { return ram_ptr(emu, 0x02000000u, 0x40000u); }

static bool ta_rom_word(uint32_t a) { return !(a & 3u) && a >= 0x08000000u && a + 4u <= 0x08000000u + HLE_ROM_SIZE; }

/* the handler offsets a hooked handler serves */
static bool ta_type_ok(uint32_t t) { return t == 0u || t == 4u || t == 0xCu || t == 0x10u || t == 0x14u; }

/* A handler through its hook, as mov lr, pc; bx r6 calls it: lr = the even ret. */
static void ta_call_handler(HleNest* n, uint32_t target, uint32_t ret) {
    if (n->fail) return;
    EmuHleFn fn = NULL;
    for (int a = 0; a < hle_n_areas && !fn; ++a)
        for (int j = 0; j < *hle_areas[a].n; ++j)
            if (hle_areas[a].defs[j].addr == (target & ~1u)) { fn = hle_areas[a].defs[j].fn; break; }
    uint32_t pc = n->c.r[15];
    n->c.r[14] = ret;
    n->c.r[15] = target & ~1u;
    int cyc = fn ? fn(n->emu, &n->c, NULL) : -1;
    n->c.r[15] = pc;
    if (cyc < 0) n->fail = true;
    else n->cyc += cyc + 6;
}

/* ---- 0x08002524 PaletteEffect_Set(r0 = effect, r1 = data, r2 = speed, r3 = slot,
 * r4 = arg): push {r5-r7, lr}; slot 0x0200A230 + r3 * 0xC; if r1 and r2 are set,
 * stores them and active = 1, else active = 0. Exit: r3 = active, flags N = 0,
 * Z = !active, C and V of adds r7, r7, r3. A slot past 0xFF is declined. */
static int hle_palfx_set(Emu* emu, EmuCpu* c, void* user) {
    uint32_t slot = c->r[3], sp = c->r[13];
    uint8_t* ew = ta_ew(emu);
    if (!ew || slot > 0xFFu) return -1;
    uint32_t at = TA_PALFX + slot * 0xCu;
    const uint32_t w[4] = { c->r[5], c->r[6], c->r[7], c->r[14] };
    push_words(emu, sp, w, 4);
    RomGbaPalFxSet(ew, c->r[0], c->r[1], c->r[2], slot, c->r[4]);
    uint32_t active = c->r[1] && c->r[2];
    if (MUTATE(user)) ew[at - 0x02000000u] ^= 1;
    uint32_t cpsr = flags_add(c->cpsr, TA_PALFX, slot * 0xCu);
    c->cpsr = nz(cpsr, active);
    c->r[3] = active;
    c->r[15] = c->r[14];
    return active ? 41 : 33;  /* --hle probe: 41 and 33 */
}

/* ---- the handlers: r0 = the frame, r7 = the slot ---- */
static bool ta_frame_slot(HleNest* n) {
    uint32_t f = n->c.r[0], s = n->c.r[7];
    if (!ta_rom_word(f) || (s & 3u) || s < 0x02000000u || s + TA_SLOT_SZ > 0x02040000u) { n->fail = true; return false; }
    return true;
}

/* 0x08002168 DmaCopy: push {lr}; DmaQueue_PushMode2([r0], [r7+0xC], [r7+0x10]); pop */
static void ta_dma_cb(void* x, u32 src, u32 dst, u32 size) {
    HleNest* n = x;
    n->c.r[0] = src, n->c.r[1] = dst, n->c.r[2] = size;
    call_at_fn(n, "DmaQueue_PushMode2", 0x08002170u, 0x0800087Cu);
}
static void b_ta_dma(HleNest* n) {
    if (!ta_frame_slot(n)) return;
    hle_push(n, 0, true);
    RomGbaTileAnimHandlerDmaCb(ta_ew(n->emu), hle_rom(n->emu), HLE_ROM_SIZE, n->c.r[0], n->c.r[7], ta_dma_cb, n);
    hle_pop(n, 0, true);
}

/* 0x080024BC PaletteEffect: push {lr}; push {r4, r7}; PaletteEffect_Set([r7+0xC],
 * [r0] & 0x7FFFFFFF, [r7+0x16], [r7+1], [r7+0x10]); pop. The lsrs leaves N = C = 0. */
static void ta_palfx_cb(void* x, u32 r0, u32 r1, u32 r2, u32 r3, u32 r4) {
    HleNest* n = x;
    n->c.r[0] = r0, n->c.r[1] = r1, n->c.r[2] = r2, n->c.r[3] = r3, n->c.r[4] = r4;
    n->c.cpsr = nz(set_cv(n->c.cpsr, 0, !!(n->c.cpsr & EMU_CPSR_V)), r1);
    call_at_fn(n, "PaletteEffect_Set", 0x080024CEu, 0x08002524u);
}
static void b_ta_palfx(HleNest* n) {
    if (!ta_frame_slot(n)) return;
    hle_push(n, 0, true);
    hle_push(n, 0x90u, false);
    RomGbaTileAnimHandlerPalFxCb(ta_ew(n->emu), hle_rom(n->emu), HLE_ROM_SIZE, n->c.r[0], n->c.r[7], ta_palfx_cb, n);
    hle_pop(n, 0x90u, false);
    hle_pop(n, 0, true);
}

/* 0x080024D6 PlaySound: push {lr}; r0 = [r0]; cmp r0, #0; blt; PlaySoundEffect(r0); pop */
static void ta_sfx_cb(void* x, u32 id) {
    HleNest* n = x;
    n->c.r[0] = id;
    call_at_fn(n, "PlaySoundEffect", 0x080024DEu, 0x08000560u);
}
static void b_ta_sfx(HleNest* n) {
    if (!ta_frame_slot(n)) return;
    uint32_t f = n->c.r[0], w = emu_read32(n->emu, f);
    hle_push(n, 0, true);
    n->c.r[0] = w;
    hle_cmp(n, w, 0);
    RomGbaTileAnimHandlerSfxCb(hle_rom(n->emu), HLE_ROM_SIZE, f, ta_sfx_cb, n);
    hle_pop(n, 0, true);
}

/* 0x080024E4 EventFlag: push {lr}; r0 = [r0]; set (>= 0) or clear (w << 1 >> 1),
 * each after adds r0, r0, #0 (N = 0, C = V = 0); pop */
static void ta_flag_set(void* x, u32 id) {
    HleNest* n = x;
    n->c.r[0] = id;
    n->c.cpsr = nz(set_cv(n->c.cpsr, 0, 0), id);
    call_at_fn(n, "SetEventFlag", 0x080024EEu, 0x0802504Cu + ta_bm(n->emu));
}
static void ta_flag_clear(void* x, u32 id) {
    HleNest* n = x;
    n->c.r[0] = id;
    n->c.cpsr = nz(set_cv(n->c.cpsr, 0, 0), id);
    call_at_fn(n, "ClearEventFlag", 0x080024FAu, 0x08025068u + ta_bm(n->emu));
}
static void b_ta_flag(HleNest* n) {
    if (!ta_frame_slot(n)) return;
    uint32_t f = n->c.r[0];
    hle_push(n, 0, true);
    n->c.r[0] = emu_read32(n->emu, f);
    hle_cmp(n, n->c.r[0], 0);
    const struct RomGbaTileAnimFlagCalls calls = { ta_flag_set, ta_flag_clear };
    RomGbaTileAnimHandlerFlagCb(hle_rom(n->emu), HLE_ROM_SIZE, f, &calls, n);
    hle_pop(n, 0, true);
}

/* 0x080021B8 ComposeTiles: push {r4, r7, lr}; for each of [r7+0x16] tiles (at least
 * one) of the halfword list [r0]: tile [r7+0xC] + (entry & 0x3FF) * 32 through
 * gTileCopyFlipHandlers[entry >> 10] (mov lr, pc; bx r0) into the scratch buffer
 * gTileAnimScratchBuffers[[r7+0x17]] + 32 * i; then DmaQueue_PushMode2(the
 * buffer, [r7+0x10], count * 32); pop. The four copy leaves are made here: they
 * touch only the buffer, r0, r2, r3 and, for the two H flips, r8 = 0xFF00FF00 and
 * sb = 0xF0F0F0F0, and everything but r8 and sb is set again before the exit.
 * Exit: r5 = past the last tile, r6 = the list. Declined: a list or a tile that
 * isn't aligned ROM/RAM, a flip index past 3, a buffer outside EWRAM, a tile that
 * overlaps its buffer (the asm copies word by word). */
#define TA_SCRATCH 0x08001FB8u
#define TA_FLIPS   0x08002210u
typedef struct { HleNest* n; bool hflip; int tiles; } TaCompose;
static void ta_copy_cb(void* x, u32 fn, u32 src, u32 dst) {
    TaCompose* k = x;
    HleNest* n = k->n;
    if (n->fail) return;
    uint32_t mode = 4;
    for (uint32_t i = 0; i < 4; ++i)
        if (fn == emu_read32(n->emu, TA_FLIPS + 4u * i)) mode = i;
    uint8_t* d = ram_ptr(n->emu, dst, 32);
    u32 s[8], o[8];
    if (mode > 3 || (src & 3u) || (dst & 3u) || !d || !read_src(n->emu, src, 32, (uint8_t*) s, sizeof s) ||
        (src < dst + 32u && dst < src + 32u)) { n->fail = true; return; }
    RomCopyTile4bpp(s, o, mode);
    memcpy(d, o, 32);
    if (mode & 1u) k->hflip = true;
    ++k->tiles;
    n->cyc += 83 + (mode & 1u ? 392 : 115);  /* the loop, then the leaf (probe: N/V 115, H/HV 392) */
}
static void ta_compose_dma(void* x, u32 src, u32 dst, u32 size) {
    TaCompose* k = x;
    HleNest* n = k->n;
    if (n->fail) return;
    n->c.r[13] += 4u;  /* pop {r0} first: DmaQueue_PushMode2 pushes r4-r7 over it */
    n->c.r[0] = src, n->c.r[1] = dst, n->c.r[2] = size;
    n->c.cpsr = nz(set_cv(n->c.cpsr, 0, !!(n->c.cpsr & EMU_CPSR_V)), size);
    call_at_fn(n, "DmaQueue_PushMode2", 0x08002200u, 0x0800087Cu);
}
static void b_ta_compose(HleNest* n) {
    if (!ta_frame_slot(n)) return;
    uint32_t f = n->c.r[0], s = n->c.r[7], list = emu_read32(n->emu, f);
    uint32_t cnt = emu_read8(n->emu, s + 0x16u), buf = emu_read32(n->emu, TA_SCRATCH + 4u * emu_read8(n->emu, s + 0x17u));
    uint32_t tiles = cnt ? cnt : 1u;
    if ((list & 1u) || !(list >= 0x08000000u && list + 2u * tiles <= 0x08000000u + HLE_ROM_SIZE) ||
        !ram_ptr(n->emu, buf, 32u * tiles) || buf < 0x02000000u || buf >= 0x02040000u) { n->fail = true; return; }
    hle_push(n, 0x90u, true);
    hle_push(n, 1u, false);
    /* each tile's push {r4, r6} leaves the same two words below sp; r4-r6 as at the DMA call */
    n->c.r[4] = emu_read32(n->emu, s + 0xCu), n->c.r[6] = list;
    hle_push(n, 0x50u, false);
    hle_pop(n, 0x50u, false);
    n->c.r[5] = buf + 32u * tiles;
    TaCompose k = { n, false, 0 };
    const struct RomGbaTileAnimComposeCalls calls = { ta_copy_cb, ta_compose_dma };
    hle_cmp(n, 2u * tiles, 2u * cnt);  /* the loop's last cmp r1, r2; the lsls keeps V */
    RomGbaTileAnimHandlerComposeCb(ta_ew(n->emu), hle_rom(n->emu), HLE_ROM_SIZE, f, s, TA_SCRATCH, TA_FLIPS, &calls, &k);
    if (n->fail) return;
    if (k.hflip) n->c.r[8] = 0xFF00FF00u, n->c.r[9] = 0xF0F0F0F0u;
    hle_pop(n, 0x90u, true);
}

/* ---- 0x08002048 TileAnim_Start(r0 = descriptor): push {r4-r7, lr}; push {r8,
 * sb, ip}; slot [desc+9] gets its words, timer ([desc+0x10], 1 for offset 8) and
 * frame desc + 0xC; then the handler with r0 = the frame, r1 = the offset, r2 =
 * [desc+4], r3 = [desc+8], r6 = the handler, r7 = the slot, flags of cmp r3, #8;
 * then pop: r1-r3 = r8, sb, ip. ---- */
typedef struct { HleNest* n; uint32_t ret, w1, w2; } TaCall;
static void ta_start_handler(void* x, u32 target, u32 frame, u32 slot) {
    TaCall* t = x;
    HleNest* n = t->n;
    n->c.r[0] = frame, n->c.r[1] = t->w2 & 0xFFu, n->c.r[2] = t->w1, n->c.r[3] = t->w2;
    n->c.r[6] = target, n->c.r[7] = slot;
    hle_cmp(n, t->w2, 8);
    ta_call_handler(n, target, t->ret);
}
static void b_ta_start(HleNest* n) {
    uint32_t desc = n->c.r[0];
    if (!ta_rom_word(desc) || !ta_rom_word(desc + 0x10u) || !ta_ew(n->emu)) { n->fail = true; return; }
    uint32_t w1 = emu_read32(n->emu, desc + 4u), w2 = emu_read32(n->emu, desc + 8u);
    if (!ta_type_ok(w2 & 0xFFu)) { n->fail = true; return; }
    hle_push(n, 0xF0u, true);
    n->c.r[1] = n->c.r[8], n->c.r[2] = n->c.r[9], n->c.r[3] = n->c.r[12];
    hle_push(n, 0xEu, false);
    TaCall t = { n, 0x08002088u, w1, w2 };
    RomGbaTileAnimStartCb(ta_ew(n->emu), hle_rom(n->emu), HLE_ROM_SIZE, desc, TA_HANDLERS, ta_start_handler, &t);
    hle_pop(n, 0xEu, false);
    n->c.r[8] = n->c.r[1], n->c.r[9] = n->c.r[2], n->c.r[12] = n->c.r[3];  /* compose's H flips change r8, sb */
    hle_pop(n, 0xF0u, true);
}

/* ---- 0x08002098 TileAnim_Stop(r0 = slot): push {r4-r7, lr}; push {r0}; active
 * = 0; pop {r0}; PaletteEffect_Stop(r0); pop. r1 = slot * 0x18 (muls); r7 and
 * the flags as PaletteEffect_Stop leaves them. A slot past 0xFF is declined. ---- */
static void ta_stop_cb(void* x, u32 slot) {
    HleNest* n = x;
    n->c.r[0] = slot;
    call_at_fn(n, "PaletteEffect_Stop", 0x080020AAu, 0x08002546u);
}
static void b_ta_stop(HleNest* n) {
    uint32_t slot = n->c.r[0];
    if (slot > 0xFFu || !ta_ew(n->emu)) { n->fail = true; return; }
    hle_push(n, 0xF0u, true);
    hle_push(n, 1u, false);
    n->c.r[7] = TA_SLOTS + slot * TA_SLOT_SZ, n->c.r[1] = slot * TA_SLOT_SZ;
    hle_adds(n, TA_SLOTS, slot * TA_SLOT_SZ);
    n->c.r[0] = 0;
    hle_nz(n, 0);
    hle_pop(n, 1u, false);
    RomGbaTileAnimStopCb(ta_ew(n->emu), slot, ta_stop_cb, n);
    hle_pop(n, 0xF0u, true);
}

/* ---- 0x08002500 TileAnim_StartList(r0 = list of descriptors, ends < 0):
 * push {r5, lr}; TileAnim_Start for each; pop. Exit: r0 = the end word, flags
 * of cmp r0, #0. The list is word-aligned ROM or EWRAM, at most 64 entries. ---- */
static void ta_list_cb(void* x, u32 desc) {
    HleNest* n = x;
    if (n->fail) return;
    n->c.r[0] = desc;
    hle_cmp(n, desc, 0);
    call_at_fn(n, "TileAnim_Start", 0x0800250Au, 0x08002048u);
    n->c.r[5] += 4u;
    n->cyc += 39;  /* 43 per entry with hle_call's 4 (--hle probe, RS forced: 2188 = 25 + 2120 + 43) */
}
static void b_ta_start_list(HleNest* n) {
    uint32_t list = n->c.r[0];
    bool ew = list >= 0x02000000u && list + 4u <= 0x02040000u;
    if ((list & 3u) || !(ew || ta_rom_word(list))) { n->fail = true; return; }
    u32 d[64];
    uint32_t cnt = 0;
    for (;; ++cnt) {
        if (cnt == 64u || !(ew ? list + 4u * cnt + 4u <= 0x02040000u : ta_rom_word(list + 4u * cnt))) { n->fail = true; return; }
        d[cnt] = emu_read32(n->emu, list + 4u * cnt);
        if (d[cnt] & 0x80000000u) break;
    }
    hle_push(n, 0x20u, true);
    n->c.r[5] = list;
    RomGbaTileAnimStartListCb(d, cnt + 1u, ta_list_cb, n);
    if (n->fail) return;
    n->c.r[0] = d[cnt];
    hle_cmp(n, d[cnt], 0);
    hle_pop(n, 0x20u, true);
}

/* ---- 0x080020C0 TileAnim_UpdateAll: push {r4-r7, lr}; push {r8, sb, ip}; for
 * each of the 18 slots (r7, r4 = index): if active, timer - 1; at 0 or below the
 * next frame (+ the stride of its offset): 0 stops it, 1 loops to [slot+4], 2
 * jumps to [frame+4] (and keeps it as the loop), else frame + stride; the new
 * timer [frame+4]; then the handler with r0 = the frame, r1 = r2 = the offset,
 * r6 = the handler, lr = 0x08002118. Exit: r4 = 18, r7 past the slots, flags of
 * cmp r4, #18, r1-r3 = r8, sb, ip; r0 and r6 as the last firing slot left them.
 * Checked first, so nothing is written for a call that declines: every slot that
 * fires has a hooked offset and ROM frames. ---- */
typedef struct { HleNest* n; uint32_t cmd[TA_NSLOTS]; } TaUpd;
static void ta_upd_handler(void* x, u32 target, u32 frame, u32 slot) {
    TaUpd* u = x;
    HleNest* n = u->n;
    uint32_t i = (slot - TA_SLOTS) / TA_SLOT_SZ, t = emu_read8(n->emu, slot + 0x14u);
    n->c.r[0] = frame, n->c.r[1] = t, n->c.r[2] = t, n->c.r[4] = i;
    n->c.r[6] = target, n->c.r[7] = slot;
    hle_cmp(n, u->cmd[i], u->cmd[i] == 2u ? 2u : 1u);
    ta_call_handler(n, target, 0x08002118u);
}
static void b_ta_update_all(HleNest* n) {
    uint8_t* ew = ta_ew(n->emu);
    if (!ew) { n->fail = true; return; }
    TaUpd u = { n, { 0 } };
    int last = -1;          /* the last slot that sets r0 */
    bool last_stop = false;  /* it stopped (r0 = the frame + stride) */
    uint32_t last_r0 = 0, fired = 0, counted = 0;
    for (uint32_t i = 0; i < TA_NSLOTS; ++i) {
        uint32_t s = TA_SLOTS + i * TA_SLOT_SZ;
        if (!ew[s - 0x02000000u]) continue;
        ++counted;
        uint32_t timer = emu_read16(n->emu, s + 2u);
        if ((int32_t) timer - 1 > 0) continue;
        uint32_t t = emu_read8(n->emu, s + 0x14u), f = emu_read32(n->emu, s + 8u);
        if (t > 0x14u || (t & 3u)) { n->fail = true; return; }
        f += emu_read32(n->emu, TA_STRIDES + t);
        if (!ta_rom_word(f)) { n->fail = true; return; }
        uint32_t cmd = emu_read32(n->emu, f);
        u.cmd[i] = cmd;
        last = (int) i;
        if (cmd == 0u) { last_stop = true, last_r0 = f; continue; }
        last_stop = false;
        if (cmd == 2u) f = emu_read32(n->emu, f + 4u);
        else if (cmd == 1u) f = emu_read32(n->emu, s + 4u);
        if (!ta_rom_word(f) || !ta_rom_word(f + 4u) || !ta_type_ok(t)) { n->fail = true; return; }
        ++fired;
    }
    hle_push(n, 0xF0u, true);
    n->c.r[1] = n->c.r[8], n->c.r[2] = n->c.r[9], n->c.r[3] = n->c.r[12];
    hle_push(n, 0xEu, false);
    RomGbaTileAnimUpdateAllCb(ew, hle_rom(n->emu), HLE_ROM_SIZE, TA_STRIDES, TA_HANDLERS, ta_upd_handler, &u);
    if (n->fail) return;
    if (last >= 0 && last_stop) n->c.r[0] = last_r0;
    n->c.r[4] = TA_NSLOTS, n->c.r[7] = TA_SLOTS + TA_NSLOTS * TA_SLOT_SZ;
    hle_cmp(n, TA_NSLOTS, TA_NSLOTS);
    hle_pop(n, 0xEu, false);
    n->c.r[8] = n->c.r[1], n->c.r[9] = n->c.r[2], n->c.r[12] = n->c.r[3];  /* compose's H flips change r8, sb */
    hle_pop(n, 0xF0u, true);
    n->cyc += 22 * (int) TA_NSLOTS + 22 * (int) counted + 60 * (int) fired;  /* a fired slot's 60: estimate */
}

/* Own cycles, on top of the nested calls: from --hle probe medians (RS walk, BM
 * battle, RS forced): DmaCopy 127 = 33 + DmaQueue_PushMode2 90 + 4; PaletteEffect
 * 89 = 44 + PaletteEffect_Set 41 + 4; Start 246 / 284 = 151 + its handler + 6;
 * StartList 25 with an empty list, + 43 per entry around its Start (1006 = 25
 * + 3 x (284 + 43)); UpdateAll 425 / 447 / 469 = 29 + 22 per slot,
 * + 22 per active slot. PlaySound, EventFlag and Stop had no calls: estimated. */
HLE_BODY(hle_ta_dma, b_ta_dma, 33, true)
HLE_BODY(hle_ta_palfx, b_ta_palfx, 44, true)
HLE_BODY(hle_ta_compose, b_ta_compose, 87, true)  /* 181 - DmaQueue_PushMode2 (90 + 4) */
HLE_BODY(hle_ta_sfx, b_ta_sfx, 30, true)
HLE_BODY(hle_ta_flag, b_ta_flag, 34, true)
HLE_BODY(hle_ta_start, b_ta_start, 151, true)
HLE_BODY(hle_ta_stop, b_ta_stop, 40, true)
HLE_BODY(hle_ta_start_list, b_ta_start_list, 25, true)
HLE_BODY(hle_ta_update_all, b_ta_update_all, 29, true)

const HleDef hle_defs_tile_anim[] = {
    { "PaletteEffect_Set", 0x08002524u, 0, 0x4F3AB5E0u, hle_palfx_set, { 0x08002544u }, false, false },
    { "TileAnimHandler_DmaCopy", 0x08002168u, 0, 0x6800B500u, hle_ta_dma, { 0x08002174u }, false, false },
    { "TileAnimHandler_ComposeTiles", 0x080021B8u, 0, 0x6806B590u, hle_ta_compose, { 0x08002204u }, false, false },
    { "TileAnimHandler_PaletteEffect", 0x080024BCu, 0, 0xB490B500u, hle_ta_palfx, { 0x080024D4u }, false, false },
    { "TileAnimHandler_PlaySound", 0x080024D6u, 0, 0x6800B500u, hle_ta_sfx, { 0x080024E2u }, false, false },
    { "TileAnimHandler_EventFlag", 0x080024E4u, 0, 0x6800B500u, hle_ta_flag, { 0x080024FEu }, false, false },
    { "TileAnim_Start", 0x08002048u, 0, 0x4641B5F0u, hle_ta_start, { 0x08002090u }, false, false },
    { "TileAnim_Stop", 0x08002098u, 0, 0xB401B5F0u, hle_ta_stop, { 0x080020AEu }, false, false },
    { "TileAnim_StartList", 0x08002500u, 0, 0x1C05B520u, hle_ta_start_list, { 0x08002512u }, false, false },
    { "TileAnim_UpdateAll", 0x080020C0u, 0, 0x4641B5F0u, hle_ta_update_all, { 0x08002128u }, false, false },
};
const int hle_n_tile_anim = (int) (sizeof hle_defs_tile_anim / sizeof hle_defs_tile_anim[0]);

/* --hle-fuzz inputs. The slots are the game's own: random descriptors would send
 * the asm through random frames, flags and DMA. UpdateAll gets random timers on
 * the active slots; Start gets a real descriptor (an active slot's loop frame -
 * 0xC) or none; the handlers get a frame and slot of a real active slot. */
#define F_TA_LIST (FUZZ_SCRATCH + 0xD00u)
static uint32_t ta_real_slot(Emu* emu) {
    uint32_t pick = 0, seen = 0;
    for (uint32_t i = 0; i < TA_NSLOTS; ++i) {
        uint32_t s = TA_SLOTS + i * TA_SLOT_SZ;
        if (emu_read8(emu, s) && ta_rom_word(emu_read32(emu, s + 4u)) && frand() % ++seen == 0) pick = s;
    }
    return pick;
}
void hle_fuzz_tile_anim(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    (void) sl;
    uint32_t s = ta_real_slot(emu);
    if (!strcmp(n, "PaletteEffect_Set")) {
        c->r[3] = frand() % TA_NSLOTS;
        if (frand() % 3 == 0) c->r[1] = 0;
        if (frand() % 3 == 0) c->r[2] = 0;
    } else if (!strcmp(n, "TileAnimHandler_ComposeTiles")) {
        /* a compose slot of the game's, or a stand-in: the ROM frame 0x08027AC0 (BM
         * +4) holds the list 0x0836DF38 (entries < 0x1000: flips 0-3), tiles from
         * ROM 0x08100000, 0-8 tiles, scratch buffer 0 or 1, DMA to VRAM 0x06008000 */
        if (s && emu_read8(emu, s + 0x14u) == 4u) c->r[0] = emu_read32(emu, s + 8u), c->r[7] = s;
        else {
            uint32_t f = FUZZ_SCRATCH + 0xE00u;
            for (uint32_t k = 0; k < TA_SLOT_SZ; k += 4) emu_write32(emu, f + k, 0);
            emu_write32(emu, f + 0xCu, 0x08100000u + 32u * (frand() % 64));
            emu_write32(emu, f + 0x10u, 0x06008000u);
            emu_write8(emu, f + 0x14u, 4u);
            emu_write8(emu, f + 0x16u, (uint8_t) (frand() % 9));
            emu_write8(emu, f + 0x17u, (uint8_t) (frand() % 2));
            c->r[0] = 0x08027AC0u + ta_bm(emu), c->r[7] = f;
        }
    } else if (!strncmp(n, "TileAnimHandler_", 16)) {
        if (s) c->r[0] = emu_read32(emu, s + 8u), c->r[7] = s;
        else {  /* a stand-in slot: DMA of 0x20 bytes into the scratch, palette slot 0 */
            uint32_t f = FUZZ_SCRATCH + 0xE00u;
            for (uint32_t k = 0; k < TA_SLOT_SZ; k += 4) emu_write32(emu, f + k, 0);
            emu_write32(emu, f + 0xCu, FUZZ_SCRATCH + 0xF00u);
            emu_write32(emu, f + 0x10u, 0x20u);
            c->r[0] = 0x08002134u, c->r[7] = f;  /* the stride table: the word 8 */
        }
        if (strstr(n, "EventFlag") || strstr(n, "PlaySound")) c->r[0] = 0x08002134u;  /* the word 8: flag 8, sound 8 */
    } else if (!strcmp(n, "TileAnim_Stop")) {
        c->r[0] = frand() % TA_NSLOTS;
    } else if (!strcmp(n, "TileAnim_Start") || !strcmp(n, "TileAnim_StartList")) {
        uint32_t d = s ? emu_read32(emu, s + 4u) - 0xCu : 0x08002134u;
        /* only a descriptor for slots 0-17 (others overwrite the palette effects and
         * the object masks) and of a hooked offset; else the stride table (offset 8: declined) */
        if (d != 0x08002134u && (emu_read8(emu, d + 9u) >= TA_NSLOTS || !ta_type_ok(emu_read8(emu, d + 8u)))) d = 0x08002134u;
        if (!strcmp(n, "TileAnim_Start")) c->r[0] = d;
        else {
            uint32_t m = frand() % 3;
            for (uint32_t i = 0; i < m; ++i) emu_write32(emu, F_TA_LIST + 4u * i, d);
            emu_write32(emu, F_TA_LIST + 4u * m, 0xFFFFFFFFu);
            c->r[0] = F_TA_LIST;
        }
    } else if (!strcmp(n, "TileAnim_UpdateAll")) {
        for (uint32_t i = 0; i < TA_NSLOTS; ++i) {
            uint32_t a = TA_SLOTS + i * TA_SLOT_SZ;
            if (emu_read8(emu, a)) emu_write16(emu, a + 2u, (uint16_t) (frand() % 3));
        }
    }
}
