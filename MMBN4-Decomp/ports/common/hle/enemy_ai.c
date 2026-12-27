/* HLE hooks: shared battle AI helpers and the Mettaur's decisions and move
 * (batch N12, C4-B3a). One area of the hook table, joined in registry.c; the
 * shared helpers and the HleDef row format are in hle_util.h. The C is
 * decomp/src/modern/core_enemy_ai_rom.c, with core_navi_pal_rom.c for the
 * queue, AI-side and karma-palette helpers (canonical since cprep9 D2),
 * core_soul_bonus_rom.c (FindPlayer), core_karma_rom.c (side karma),
 * core_battle_action_rom.c (the Soul palette), core_actor_status_rom.c (CanMove,
 * Direction) and core_obj_hud_rom.c (panel reservation).
 *
 * Not used, because they differ from the asm (docs/tests/hle-c4-b3a.md):
 * RomGbaPanelReserve / Unreserve, RomGbaActorSnapPosToPanel and, through them,
 * RomEnemyMettaurMoveCase0 / Case1.
 *
 * code_00 and code_01 are at the same addresses in both ROMs; the Mettaur
 * (code_07) and BN4_SPAWN_EFFECT (code_08) are 0xC later in Blue Moon. `d`
 * below is that shift, taken from the hooked address.
 *
 * Every body takes the registers at the function's first instruction (sp, lr)
 * and does not set pc, so that one body can run inside another. A hooked callee
 * of another area is run through its table row (nest). */
#include "hle_util.h"

#define NAVI_STATS 0x0203BEC0u
#define PANEL_GRID 0x0203AC70u   /* 40 cells of 0x20; cell+0x14 = the reserver */
#define SPECIAL_MODE 0x020015E1u /* sub_08044AEC's byte */
#define PAL_NUMBERS 0x0800B9B1u  /* 15 entries */
#define PAL_VERSIONS 0x0800B9ACu
#define ACTOR_LEN 0x90u          /* up to the Mettaur's state at actor+0x80..0x87 */
#define COLL_LEN 0x78u
#define MASKS_TABLE 0x080B3860u  /* two (required, forbidden) panel mask pairs */
#define DELTA_TABLE 0x080B3874u  /* 1, -1, 1, 0 */

/* --hle-fuzz inputs of this batch: 0x02024800..0x02024BFF */
#define N12_SCRATCH 0x02024800u

/* Cycles charged per function on top of its callees': --hle probe medians of
 * the asm (BM battle and RS forced, 2026-12-26) for GetRequestBits, the karma
 * tier and the palette index; the rest are estimates from the instructions. */
#define CYC_LEAF 14
#define CYC_GET_REQUESTS 6
#define CYC_REQUESTS 10
#define CYC_KARMA_TIER 20
#define CYC_PALETTE 165 /* 397 in all, less the four stat reads and the karma calls */
#define CYC_STUB 20 /* a wrapper around one call */

static uint8_t* ewram(Emu* emu) { return ram_ptr(emu, 0x02000000u, 0x40000u); }

static bool in_ewram(uint32_t a, uint32_t len) {
    return a >= 0x02000000u && a - 0x02000000u <= 0x40000u - len && !(a & 3u);
}

/* The actor's status struct, or 0 to decline: aligned EWRAM that does not
 * overlap the actor. */
static uint32_t coll_of(Emu* emu, uint32_t actor) {
    if (!in_ewram(actor, ACTOR_LEN)) return 0;
    uint32_t coll = emu_read32(emu, actor + 0x54);
    if (!in_ewram(coll, COLL_LEN)) return 0;
    if (coll < actor + ACTOR_LEN && actor < coll + COLL_LEN) return 0;
    return coll;
}

static void push1(Emu* emu, uint32_t sp, uint32_t a) { push_words(emu, sp, &a, 1); }
static void push2(Emu* emu, uint32_t sp, uint32_t a, uint32_t b) {
    const uint32_t w[2] = { a, b };
    push_words(emu, sp, w, 2);
}
static void push3(Emu* emu, uint32_t sp, uint32_t a, uint32_t b, uint32_t c) {
    const uint32_t w[3] = { a, b, c };
    push_words(emu, sp, w, 3);
}

/* A hooked callee of another area, by its row name: called with sp and lr as
 * the asm's bl has them. Returns its cycles, or -1 if it declined. */
static int nest(Emu* emu, EmuCpu* c, const char* name, uint32_t sp, uint32_t lr) {
    for (int a = 0; a < hle_n_areas; ++a)
        for (int i = 0; i < *hle_areas[a].n; ++i) {
            if (strcmp(hle_areas[a].defs[i].name, name)) continue;
            uint32_t save_sp = c->r[13], save_pc = c->r[15];
            c->r[13] = sp, c->r[14] = lr;
            int cyc = hle_areas[a].defs[i].fn(emu, c, NULL);
            c->r[13] = save_sp, c->r[15] = save_pc;
            return cyc;
        }
    return -1;
}

typedef int (*Body)(Emu* emu, EmuCpu* c, uint32_t d);

/* bl to a body of this file */
static int call(Emu* emu, EmuCpu* c, Body body, uint32_t d, uint32_t sp, uint32_t lr) {
    uint32_t save_sp = c->r[13];
    c->r[13] = sp, c->r[14] = lr;
    int cyc = body(emu, c, d);
    c->r[13] = save_sp;
    return cyc;
}

/* ---- the shared helpers (code_00) ---- */

/* 0x0800C456 BN4_FIND_PLAYER(r0 = side), not hooked here (batch N8 hooks it):
 * push {r4, lr}; st = [sl+0x18]; own side: st+0x44, else the first non-zero of
 * st+0x48.. */
static bool find_player_ok(Emu* emu, const EmuCpu* c) {
    return in_ewram(emu_read32(emu, c->r[10] + 0x18u), 0x54);
}

static void find_player(Emu* emu, EmuCpu* c, uint32_t side, uint32_t sp, uint32_t lr) {
    uint32_t st = emu_read32(emu, c->r[10] + 0x18u);
    push2(emu, sp, c->r[4], lr);
    uint32_t own = emu_read8(emu, st + 0xD);
    void* opp[3];
    for (int i = 0; i < 3; ++i) opp[i] = (void*) (uintptr_t) emu_read32(emu, st + 0x48 + 4u * (uint32_t) i);
    void* player = (void*) (uintptr_t) emu_read32(emu, st + 0x44);
    uint32_t r = (uint32_t) (uintptr_t) RomBattleFindPlayer((u8) side, (u8) own, player, opp);
    uint32_t cpsr = c->cpsr;
    if (side == own) {
        cpsr = nz(cpsr, 0);
        c->r[1] = 0;
        c->r[3] = st;
    } else {
        int i = 0;
        while (i < 3 && !opp[i]) ++i;
        if (i == 0) cpsr = nz(flags_add(cpsr, st, 0x48), r);
        else if (i < 3) cpsr = nz(flags_cmp(cpsr, (uint32_t) i, 3), r);
        else cpsr = flags_cmp(cpsr, 3, 3);
        c->r[1] = (uint32_t) i;
        c->r[3] = st + 0x48 + 4u * (uint32_t) i;
    }
    c->r[0] = r;
    c->cpsr = cpsr;
}

/* The player the targeting helpers would read: false to decline (no battle
 * state, no actor, or a pointer that is not an actor in EWRAM). */
static bool target_ok(Emu* emu, const EmuCpu* c) {
    uint32_t actor = c->r[5];
    if (!in_ewram(actor, 0x60) || !find_player_ok(emu, c)) return false;
    uint32_t st = emu_read32(emu, c->r[10] + 0x18u);
    uint32_t t = 0;
    if ((emu_read8(emu, actor + 0x16) ^ 1u) == emu_read8(emu, st + 0xD)) t = emu_read32(emu, st + 0x44);
    else
        for (int i = 0; i < 3 && !t; ++i) t = emu_read32(emu, st + 0x48 + 4u * (uint32_t) i);
    return !t || in_ewram(t, 0x60);
}

/* 0x0800A17A BN4_ENEMY_PLAYER_ROW: push {lr}; bl FindPlayer(side ^ 1) */
static int body_target_row(Emu* emu, EmuCpu* c, uint32_t d) {
    (void) d;
    if (!target_ok(emu, c)) return -1;
    uint32_t actor = c->r[5], sp = c->r[13], side = emu_read8(emu, actor + 0x16) ^ 1u;
    push1(emu, sp, c->r[14]);
    find_player(emu, c, side, sp - 4, 0x0800A187u);
    uint32_t target = c->r[0];
    c->cpsr = nz(c->cpsr, target);
    c->r[0] = RomAiTargetRowOrSelf(ewram(emu), actor, target);
    c->r[14] = 0x0800A187u;
    return CYC_STUB + 15;
}

/* 0x0800A192: as 0x0800A17A, r0 = column and r1 = row */
static int body_target_col_row(Emu* emu, EmuCpu* c, uint32_t d) {
    (void) d;
    if (!target_ok(emu, c)) return -1;
    uint32_t actor = c->r[5], sp = c->r[13], side = emu_read8(emu, actor + 0x16) ^ 1u;
    push1(emu, sp, c->r[14]);
    find_player(emu, c, side, sp - 4, 0x0800A19Fu);
    uint32_t target = c->r[0];
    c->cpsr = nz(c->cpsr, target);
    u8 col = 0, row = 0;
    RomAiTargetColRowOrSelf(ewram(emu), actor, target, &col, &row);
    c->r[0] = col;
    c->r[1] = row;
    c->r[14] = 0x0800A19Fu;
    return CYC_STUB + 18;
}

/* 0x0800AE10 / AE30 (r0 = a, r1 = b, r2 = v): leaves; r0 = r3 = 1 or 0, the
 * flags of adds r0, r3, #0 */
static int range_result(EmuCpu* c, uint32_t r) {
    c->r[0] = r;
    c->r[3] = r;
    c->cpsr = flags_add(c->cpsr, r, 0);
    return CYC_LEAF;
}
static int body_range_exclusive(Emu* emu, EmuCpu* c, uint32_t d) {
    (void) emu, (void) d;
    return range_result(c, RomAiInRangeExclusiveLow((s32) c->r[0], (s32) c->r[1], (s32) c->r[2]));
}
static int body_range_inclusive(Emu* emu, EmuCpu* c, uint32_t d) {
    (void) emu, (void) d;
    return range_result(c, RomAiInRangeInclusive((s32) c->r[0], (s32) c->r[1], (s32) c->r[2]));
}

/* The AI struct at [r5+0x58], or 0 to decline. */
static uint32_t ai_of(Emu* emu, uint32_t actor) {
    if (!in_ewram(actor, 0x60)) return 0;
    uint32_t ai = emu_read32(emu, actor + 0x58);
    return in_ewram(ai, 0x48) ? ai : 0;
}

/* 0x0800BFB6 / BFC0 (r5, r0 = mask): r3 = the AI struct, r1 = the new word,
 * N and Z of it */
static int requests_op(Emu* emu, EmuCpu* c, void (*op)(u8*, u32, u32)) {
    uint32_t ai = ai_of(emu, c->r[5]);
    if (!ai) return -1;
    op(ewram(emu), c->r[5], c->r[0]);
    c->r[1] = emu_read32(emu, ai + 0x44);
    c->r[3] = ai;
    c->cpsr = nz(c->cpsr, c->r[1]);
    return CYC_REQUESTS;
}
static int body_requests_set(Emu* emu, EmuCpu* c, uint32_t d) {
    (void) d;
    return requests_op(emu, c, RomAiSetRequestBits);
}
static int body_requests_clear(Emu* emu, EmuCpu* c, uint32_t d) {
    (void) d;
    return requests_op(emu, c, RomAiClearRequestBits);
}

/* 0x0800BFCA / BFD0: r0 = the word, r3 = the AI struct */
static int body_requests_get(Emu* emu, EmuCpu* c, uint32_t d) {
    (void) d;
    uint32_t ai = ai_of(emu, c->r[5]);
    if (!ai) return -1;
    c->r[0] = RomAiGetRequestBits(ewram(emu), c->r[5]);
    c->r[3] = ai;
    return CYC_GET_REQUESTS;
}

/* 0x0800BFD6: push {lr}; bl ChipQueueAddr([r5+0x16]); r2 = the queue, r1 = the
 * entry's offset, r0 = the chip; NZCV of adds r1, #2 (all clear). An index
 * whose entry is past the 0x50-byte queue is declined (the C returns 0xFFFF). */
static int body_queued_chip(Emu* emu, EmuCpu* c, uint32_t d) {
    (void) d;
    uint32_t actor = c->r[5], sp = c->r[13];
    if (!in_ewram(actor, 0x60)) return -1;
    uint32_t side = emu_read8(emu, actor + 0x16), q = RomBattleChipQueueAddr(side);
    const u8* buf = ram_ptr(emu, q, 0x50);
    if (!buf || 2u + 2u * buf[0] + 2u > 0x50u) return -1;
    push1(emu, sp, c->r[14]);
    c->r[0] = side;
    int cyc = nest(emu, c, "BattleChipQueueAddr", sp - 4, 0x0800BFDFu);
    if (cyc < 0) return -1;
    c->r[2] = q;
    c->r[1] = 2u + 2u * buf[0];
    c->r[0] = RomBattleCurrentQueuedChip(buf);
    c->cpsr = set_cv(nz(c->cpsr, c->r[1]), 0, 0);
    c->r[14] = 0x0800BFDFu;
    return cyc + CYC_STUB;
}

/* 0x0800C052 (r0 = karma): push {r4, lr}; r0 = the tier (flags of adds r0, r4,
 * #0), r1 = the last threshold compared */
static int body_karma_tier(Emu* emu, EmuCpu* c, uint32_t d) {
    (void) d;
    s32 karma = (s32) c->r[0];
    push2(emu, c->r[13], c->r[4], c->r[14]);
    uint32_t r = RomKarmaToPaletteIndex(karma);
    c->r[1] = karma >= 1000 ? 1000u : karma >= 500 ? 500u : 470u;
    c->r[0] = r;
    c->cpsr = flags_add(c->cpsr, r, 0);
    return CYC_KARMA_TIER;
}

/* 0x0800C09A BN4_AI_TAKE: push {lr}; bl AiOfSide([r5+0x16]); [r5+0x58] = r0 */
static int body_ai_take(Emu* emu, EmuCpu* c, uint32_t d) {
    (void) d;
    uint32_t actor = c->r[5], sp = c->r[13];
    if (!in_ewram(actor, 0x60)) return -1;
    push1(emu, sp, c->r[14]);
    c->r[0] = emu_read8(emu, actor + 0x16);
    int cyc = nest(emu, c, "BattleAiOfSide", sp - 4, 0x0800C0A3u);
    if (cyc < 0) return -1;
    RomAiTakeSideData(ewram(emu), actor);
    c->r[14] = 0x0800C0A3u;
    return cyc + CYC_STUB;
}

/* r0 = [the actor's side's navi stats + off] through BN4_NAVI_BYTE */
static int navi_byte(Emu* emu, EmuCpu* c, uint32_t off, uint32_t sp, uint32_t lr) {
    c->r[1] = off;
    return nest(emu, c, "NaviByte", sp, lr);
}

/* 0x0800B95E, not hooked (only 0x0800BFFE calls it here): push {lr}; bl
 * 0x08044AEC; in the special mode r0 = 0, else number[stat 0x23] times the
 * version (4 if stat 0x26 is 1). */
static int soul_palette(Emu* emu, EmuCpu* c, uint32_t sp, uint32_t lr) {
    push1(emu, sp, lr);
    push1(emu, sp - 4, 0x0800B965u); /* 0x08044AEC's push {lr} */
    c->r[14] = 0x0800B965u;
    uint32_t mode = emu_read8(emu, SPECIAL_MODE);
    if (mode) {
        c->r[0] = 0;
        c->cpsr = nz(c->cpsr, 0); /* C, V of cmp r0, #0 in the caller */
        return 30;
    }
    int cyc = navi_byte(emu, c, 0x23, sp - 4, 0x0800B973u);
    if (cyc < 0) return -1;
    uint32_t stat23 = c->r[0];
    u8 numbers[15];
    for (int i = 0; i < 15; ++i) numbers[i] = (u8) emu_read8(emu, PAL_NUMBERS + (uint32_t) i);
    uint32_t num = numbers[stat23];
    push1(emu, sp - 4, num); /* push {r0} */
    int cyc2 = navi_byte(emu, c, 0x26, sp - 8, 0x0800B97Fu);
    if (cyc2 < 0) return -1;
    uint32_t stat26 = c->r[0];
    uint32_t index = stat26 == 1 ? 4u : 0u;
    c->r[2] = index;
    c->r[1] = emu_read8(emu, PAL_VERSIONS + index);
    c->r[0] = RomNaviPaletteIndexForPlayer(0, (u8) stat23, (u8) stat26, numbers, 15);
    c->cpsr = nz(flags_cmp(c->cpsr, stat26, 1), c->r[0]);
    return cyc + cyc2 + 50;
}

/* 0x0800BFFE: push {r4, lr}; the palette index of the actor's side from its
 * stats (and karma); with a Soul (stat 0x23) 0x0800B95E's. */
static int body_palette_index(Emu* emu, EmuCpu* c, uint32_t d) {
    uint32_t actor = c->r[5], sp = c->r[13], r4 = c->r[4];
    if (!in_ewram(actor, 0x60)) return -1;
    uint32_t side = emu_read8(emu, actor + 0x16);
    if (side >= 2u) return -1;
    uint32_t stats = NAVI_STATS + 0x40u * side;
    uint32_t stat23 = emu_read8(emu, stats + 0x23);
    if (stat23 >= 15u && !emu_read8(emu, SPECIAL_MODE)) return -1; /* past the number table */

    push2(emu, sp, r4, c->r[14]);
    int cyc = navi_byte(emu, c, 0x23, sp - 8, 0x0800C007u);
    if (cyc < 0) return -1;
    c->cpsr = flags_cmp(c->cpsr, stat23, 0);
    if (stat23) {
        int cyc2 = soul_palette(emu, c, sp - 8, 0x0800C04Du);
        return cyc2 < 0 ? -1 : cyc + cyc2 + CYC_PALETTE;
    }
    u8 alt = (u8) emu_read8(emu, actor + 4);
    u8 stat24 = 0, stat00 = 0;
    s32 karma = 0;
    if (!alt) {
        int cyc2 = navi_byte(emu, c, 0x24, sp - 8, 0x0800C019u);
        if (cyc2 < 0) return -1;
        cyc += cyc2;
        stat24 = (u8) c->r[0];
        if (stat24 != 0x0F && stat24 != 0) {
            c->r[0] = RomNaviGetBasePaletteIndex(alt, stat24, 0, 0, 0);
            c->cpsr = flags_add(c->cpsr, c->r[0], 0);
            return cyc + CYC_PALETTE;
        }
        if (stat24 == 0) {
            c->r[4] = 0;
            cyc2 = navi_byte(emu, c, 0, sp - 8, 0x0800C029u);
            if (cyc2 < 0) return -1;
            cyc += cyc2;
            stat00 = (u8) c->r[0];
            if (stat00 != 0xFF) {
                /* bl BattleGetSideKarma (0x0800F5A6, batch N8's): push {lr}; bl D742 */
                push1(emu, sp - 8, 0x0800C035u);
                karma = (s32) RomBattleGetSideKarma(ewram(emu), side);
                c->r[1] = NAVI_STATS;
                c->r[4] = 4;
                c->r[0] = (uint32_t) karma;
                cyc2 = call(emu, c, body_karma_tier, d, sp - 8, 0x0800C039u);
                cyc += cyc2 + 39;
                c->r[4] = c->r[0];
            }
        }
    }
    int cyc3 = navi_byte(emu, c, 0x27, sp - 8, 0x0800C041u);
    if (cyc3 < 0) return -1;
    u8 color = (u8) c->r[0];
    uint32_t pal = RomNaviGetBasePaletteIndex(alt, stat24, stat00, karma, color);
    c->r[0] = pal;
    c->r[1] = 5;
    c->r[4] = r4;
    c->cpsr = flags_add(c->cpsr, pal, 0);
    return cyc + cyc3 + CYC_PALETTE;
}

/* ---- the Mettaur's panel helpers (code_07) ---- */

/* 0x080B3878 (r3 = the mask table, r5): r2 = required, r3 = forbidden by side.
 * A side above 1 reads past the two pairs (the C masks it). */
static int body_panel_masks(Emu* emu, EmuCpu* c, uint32_t d) {
    uint32_t actor = c->r[5];
    if (!in_ewram(actor, 0x60) || c->r[3] != MASKS_TABLE + d) return -1;
    uint32_t side = emu_read8(emu, actor + 0x16);
    if (side > 1) return -1;
    u32 req = 0, forbid = 0;
    RomEnemyMettaurPanelFlags(ewram(emu), actor, &req, &forbid);
    c->cpsr = flags_add(c->cpsr, c->r[3] + 8 * side, 4);
    c->r[2] = req;
    c->r[3] = forbid;
    return CYC_LEAF;
}

static bool mettaur_ok(Emu* emu, uint32_t actor) {
    return in_ewram(actor, ACTOR_LEN) && emu_read8(emu, actor + 0x16) <= 1;
}

/* 0x080B37F8: push {r4, r6, lr}; the next panel toward the player's row, if it
 * may be entered: r0 = column or 0, r1 = row. */
static int body_next_chase_row(Emu* emu, EmuCpu* c, uint32_t d) {
    uint32_t actor = c->r[5], sp = c->r[13], r4 = c->r[4], r6 = c->r[6];
    if (!mettaur_ok(emu, actor) || !target_ok(emu, c)) return -1;
    uint32_t self_row = emu_read8(emu, actor + 0x13);
    if (self_row == 0xFF) return -1; /* the C's row is a byte */
    push3(emu, sp, r4, r6, c->r[14]);
    int cyc = call(emu, c, body_target_row, d, sp - 12, 0x080B37FFu + d);
    if (cyc < 0) return -1;
    uint32_t target = c->r[0];
    uint32_t row = RomMettaurNextChaseRow((u8) self_row, (u8) target);
    uint32_t col = emu_read8(emu, actor + 0x12);
    c->r[0] = col, c->r[1] = row, c->r[4] = col, c->r[6] = row;
    c->r[3] = MASKS_TABLE + d;
    if (call(emu, c, body_panel_masks, d, sp - 12, 0x080B3817u + d) < 0) return -1;
    int cyc2 = nest(emu, c, "PanelMatchesMasks", sp - 12, 0x080B381Bu + d);
    if (cyc2 < 0) return -1;
    if (c->r[0]) {
        c->r[0] = col;
        c->r[1] = row;
        c->cpsr = flags_add(c->cpsr, row, 0);
    } else {
        c->cpsr = flags_cmp(c->cpsr, 0, 0);
    }
    c->r[4] = r4, c->r[6] = r6;
    return cyc + cyc2 + 50;
}

/* The C's panel test, running 0x080B3824's loop body: bl 0x080B3878, keep the
 * panel in r6/r7, bl PanelMatchesMasks. */
typedef struct {
    Emu* emu;
    EmuCpu* c;
    uint32_t d, sp, table, calls;
    int cycles;
    bool failed;
} Walk;

static u32 walk_check(u32 col, u32 row, u32 m0, u32 m1, void* ctx) {
    (void) m0, (void) m1; /* body_panel_masks reads the same pair */
    Walk* w = ctx;
    EmuCpu* c = w->c;
    c->r[4] = w->table + ++w->calls;
    c->r[0] = col, c->r[1] = row, c->r[3] = MASKS_TABLE + w->d;
    if (call(w->emu, c, body_panel_masks, w->d, w->sp, 0x080B3849u + w->d) < 0) w->failed = true;
    c->r[6] = col, c->r[7] = row;
    int cyc = nest(w->emu, c, "PanelMatchesMasks", w->sp, 0x080B3851u + w->d);
    if (cyc < 0) w->failed = true;
    w->cycles += cyc + 40;
    return c->r[0];
}

/* 0x080B3824: push {r4, r6, r7, lr}; bl GetPositiveSignedRNG; a free panel
 * above or below, in random order: r0 = column or 0, r1 = row. */
static int body_pick_rand_row(Emu* emu, EmuCpu* c, uint32_t d) {
    uint32_t actor = c->r[5], sp = c->r[13], r4 = c->r[4], r6 = c->r[6], r7 = c->r[7];
    if (!mettaur_ok(emu, actor)) return -1;
    const uint32_t w4[4] = { r4, r6, r7, c->r[14] };
    push_words(emu, sp, w4, 4);
    int cyc = nest(emu, c, "GetPositiveSignedRNG", sp - 16, 0x080B382Bu + d);
    if (cyc < 0) return -1;
    uint32_t rng = c->r[0];
    Walk w = { emu, c, d, sp - 16, DELTA_TABLE + d + (rng & 1), 0, 0, false };
    u32 col = 0, row = 0;
    RomEnemyMettaurPickRandRow(ewram(emu), actor, rng, walk_check, &w, &col, &row);
    if (w.failed || !w.calls) return -1;
    if (c->r[0]) {
        c->r[0] = c->r[6];
        c->r[1] = c->r[7];
        c->cpsr = flags_add(c->cpsr, c->r[7], 0);
    } else {
        c->cpsr = flags_cmp(c->cpsr, 0, 0);
    }
    c->r[4] = r4, c->r[6] = r6, c->r[7] = r7;
    return cyc + w.cycles + 40;
}

/* ---- the Mettaur's move state machine ---- */

static struct RomPanelGridCell* panel_grid40(Emu* emu) {
    return (struct RomPanelGridCell*) (void*) ram_ptr(emu, PANEL_GRID, 40 * 0x20);
}

/* BN4_RESERVE_PANEL (0x080143A8) or BN4_UNRESERVE_PANEL (0x080143CA) through
 * the C's host-side reserver list. */
static void reserve(Emu* emu, uint32_t col, uint32_t row, uint32_t actor, bool take) {
    struct RomPanelGridCell* grid = panel_grid40(emu);
    if (!grid || !RomPanelGridGetPtr(grid, (s32) col, (s32) row)) return;
    uint32_t idx = (row << 3) + col, at = PANEL_GRID + 0x20 * idx + 0x14;
    void* list[40] = { 0 };
    list[idx] = (void*) (uintptr_t) emu_read32(emu, at);
    if (take) RomPanelReserve(grid, list, (s32) col, (s32) row, (void*) (uintptr_t) actor);
    else RomPanelUnreserve(grid, list, (s32) col, (s32) row, (void*) (uintptr_t) actor);
    emu_write32(emu, at, (uint32_t) (uintptr_t) list[idx]);
}

/* Whether 0x080B38B0 can run with substate `sub`; decided before any write. */
static bool move_ok(Emu* emu, uint32_t actor, uint32_t sub) {
    if (!in_ewram(actor, ACTOR_LEN)) return false;
    uint32_t timer = emu_read16(emu, actor + 0x20);
    switch (sub) {
    case 0x0: {
        uint32_t coll = coll_of(emu, actor);
        if (!coll) return false;
        if (emu_read32(emu, coll + 0x64) & 0x5040u) return true;
        /* GetPanelPtr of the own panel is read unchecked: it must exist */
        return emu_read8(emu, actor + 0x12) - 1u < 6u && emu_read8(emu, actor + 0x13) - 1u < 3u;
    }
    case 0x4: return timer != 1 || coll_of(emu, actor);
    case 0x8: return timer != 1 || (coll_of(emu, actor) && emu_read8(emu, actor + 4) < 6);
    case 0xC: return true;
    default: return false;
    }
}

/* 0x080B38D4: push {r4, r6, r7, lr}. If the Mettaur can move (0x0800AD2A):
 * reserve the destination, spawn the effect, and start the timer. */
static int move_case0(Emu* emu, EmuCpu* c, uint32_t d) {
    uint32_t actor = c->r[5], sp = c->r[13], r4 = c->r[4], r6 = c->r[6], r7 = c->r[7];
    const uint32_t outer[4] = { r4, r6, r7, c->r[14] };
    push_words(emu, sp, outer, 4);

    /* bl BN4_CAN_MOVE: push {r4, lr} */
    push2(emu, sp - 16, r4, 0x080B38DBu + d);
    int cyc = nest(emu, c, "StatusGetBits", sp - 24, 0x0800AD31u);
    if (cyc < 0) return -1;
    uint32_t status = c->r[0], can;
    c->cpsr = flags_add(c->cpsr, status, 0);
    c->r[1] = 0x5040;
    c->cpsr = nz(c->cpsr, status & 0x5040u);
    if (status & 0x5040u) {
        can = RomBattleCanMove(status, 0x5040, 0, 0);
    } else {
        c->r[0] = emu_read8(emu, actor + 0x12);
        c->r[1] = emu_read8(emu, actor + 0x13);
        int cyc2 = nest(emu, c, "PanelGetPtrCall", sp - 24, 0x0800AD41u);
        if (cyc2 < 0) return -1;
        cyc += cyc2;
        uint32_t type = emu_read8(emu, c->r[0]);
        c->r[1] = type;
        c->cpsr = flags_cmp(c->cpsr, type, 0xA);
        if (type == 0xA) {
            c->r[1] = 0x20;
            c->cpsr = nz(c->cpsr, status & 0x20u);
        }
        can = RomBattleCanMove(status, 0x5040, type == 0xA, (status & 0x20u) != 0);
    }
    c->r[0] = can;
    c->cpsr = nz(c->cpsr, can);
    c->r[4] = r4;

    if (!can) {
        emu_write8(emu, actor + 9, 6);
        emu_write16(emu, actor + 0x0A, 0);
        c->r[0] = 0;
        c->cpsr = nz(c->cpsr, 0);
        return cyc + 60;
    }

    /* bl BN4_SPAWN_EFFECT: push {r5, lr}; r0 = 0; bl BN4_SPAWN_4. It runs
     * first here, so that a decline leaves nothing written; its frames lie
     * over those of the calls before it (0x08012F82, 0x080143A8). */
    uint32_t col = emu_read8(emu, actor + 0x84), row = emu_read8(emu, actor + 0x85);
    uint32_t x = emu_read32(emu, actor + 0x34), y = emu_read32(emu, actor + 0x38);
    uint32_t z = emu_read32(emu, actor + 0x3C) + 0x00080000u;
    push2(emu, sp - 16, actor, 0x080B3905u + d);
    c->r[0] = 0, c->r[1] = x, c->r[2] = y, c->r[3] = z, c->r[4] = 0x15, c->r[6] = actor + 0x80;
    int cyc3 = nest(emu, c, "ObjectSpawn_4", sp - 24, 0x080E18F7u + d);
    if (cyc3 < 0) return -1;
    c->r[0] = c->r[5];
    c->r[5] = actor;

    emu_write8(emu, actor + 0x14, (uint8_t) col);
    emu_write8(emu, actor + 0x15, (uint8_t) row);
    RomStatusSetBits(ewram(emu), actor, 0x40);
    reserve(emu, col, row, actor, true);
    emu_write16(emu, actor + 0x20, 3);
    emu_write16(emu, actor + 0x0A, 4);
    c->r[0] = 4;
    c->cpsr = set_cv(nz(c->cpsr, 4), 0, 0); /* C, V of adds r0, r5, #0 */
    c->r[4] = r4, c->r[6] = r6, c->r[7] = r7;
    return cyc + cyc3 + 130;
}

/* The timer step every case but 0 begins with: subs r0, #1; bne to the end. */
static bool timer_runs(Emu* emu, EmuCpu* c) {
    uint32_t t = emu_read16(emu, c->r[5] + 0x20);
    c->r[0] = t - 1;
    c->cpsr = flags_cmp(c->cpsr, t, 1);
    return t != 1;
}

/* 0x080B3918: push {lr}; at 0: move to the reserved panel, release it, set the
 * world position (0x0800AB64) and the facing (0x08012D9A). */
static int move_case1(Emu* emu, EmuCpu* c, uint32_t d) {
    uint32_t actor = c->r[5], sp = c->r[13], r4 = c->r[4];
    push1(emu, sp, c->r[14]);
    if (timer_runs(emu, c)) {
        emu_write16(emu, actor + 0x20, (uint16_t) c->r[0]);
        return 25;
    }
    uint32_t coll = emu_read32(emu, actor + 0x54);
    emu_write16(emu, actor + 0x20, 0);
    uint32_t col = emu_read8(emu, actor + 0x14), row = emu_read8(emu, actor + 0x15);
    emu_write8(emu, actor + 0x12, (uint8_t) col);
    emu_write8(emu, actor + 0x13, (uint8_t) row);
    reserve(emu, col, row, actor, false);
    /* bl 0x0800AB64: push {lr}; bl BattlePanelToWorld */
    push1(emu, sp - 4, 0x080B3933u + d);
    c->r[0] = col, c->r[1] = row;
    int cyc = nest(emu, c, "BattlePanelToWorld", sp - 8, 0x0800AB6Fu);
    if (cyc < 0) return -1;
    emu_write32(emu, actor + 0x34, c->r[0]);
    emu_write32(emu, actor + 0x38, c->r[1]);
    /* bl 0x08012D9A: push {r4, lr}; bl BN4_DIRECTION */
    push2(emu, sp - 4, r4, 0x080B3937u + d);
    uint32_t old_col = emu_read8(emu, coll + 8), old_row = emu_read8(emu, coll + 9);
    RomGbaActorUpdateFacingFromMove(ewram(emu), actor);
    c->r[1] = col != old_col ? row : row - old_row;
    c->r[2] = old_col;
    c->r[3] = old_row;
    c->cpsr = col != old_col ? flags_cmp(c->cpsr, col, old_col) : flags_cmp(c->cpsr, row, old_row);
    c->r[14] = 0x08012DAFu;
    emu_write16(emu, actor + 0x20, 3);
    emu_write16(emu, actor + 0x0A, 8);
    c->r[0] = 8;
    c->cpsr = nz(c->cpsr, 8);
    return cyc + 130;
}

/* 0x080B3940: push {lr}; at 0: status bit 6 off, bit 19 on, the cooldown by the
 * Mettaur's level. */
static int move_case2(Emu* emu, EmuCpu* c, uint32_t d) {
    uint32_t actor = c->r[5];
    push1(emu, c->r[13], c->r[14]);
    bool runs = timer_runs(emu, c);
    RomEnemyMettaurMoveCase2(ewram(emu), actor);
    if (runs) return 25;
    c->r[0] = 0xC;
    c->r[1] = 0x080B396Cu + d;
    c->r[2] = emu_read32(emu, emu_read32(emu, actor + 0x54) + 0x64);
    c->r[14] = 0x080B3959u + d;
    c->cpsr = set_cv(nz(c->cpsr, 0xC), 0, !!(c->cpsr & EMU_CPSR_V)); /* C = 0 of lsls r0, #0x13 */
    return 70;
}

/* 0x080B3972: push {lr}; at 0: back to state 6 */
static int move_case3(Emu* emu, EmuCpu* c, uint32_t d) {
    (void) d;
    uint32_t actor = c->r[5];
    push1(emu, c->r[13], c->r[14]);
    bool runs = timer_runs(emu, c);
    RomEnemyMettaurMoveCase3(ewram(emu), actor);
    if (runs) return 25;
    c->r[0] = 0;
    c->cpsr = nz(c->cpsr, 0);
    return 40;
}

/* 0x080B38B0: push {r6, lr}; call dat_080B38C4[[r5+0xA]] */
static int body_move_step(Emu* emu, EmuCpu* c, uint32_t d) {
    uint32_t actor = c->r[5], sp = c->r[13], r6 = c->r[6];
    if (!in_ewram(actor, ACTOR_LEN)) return -1;
    uint32_t sub = emu_read8(emu, actor + 0x0A);
    if (!move_ok(emu, actor, sub)) return -1;
    static const struct {
        Body body;
        uint32_t fn;
    } cases[4] = { { move_case0, 0x080B38D5u }, { move_case1, 0x080B3919u },
                   { move_case2, 0x080B3941u }, { move_case3, 0x080B3973u } };
    push2(emu, sp, r6, c->r[14]);
    c->r[0] = sub;
    c->r[1] = cases[sub >> 2].fn + d;
    int cyc = call(emu, c, cases[sub >> 2].body, d, sp - 8, 0x080B38BCu + d);
    if (cyc < 0) return -1;
    c->r[6] = r6;
    return cyc + CYC_STUB;
}

/* ---- the Mettaur's decisions ---- */

/* 0x080B36B4 calls these three with r6 = r5 + 0x80; other r6 are declined. */
static bool state_ok(Emu* emu, const EmuCpu* c) {
    return mettaur_ok(emu, c->r[5]) && c->r[6] == c->r[5] + 0x80u;
}

/* 0x080B36E8: push {lr}; the decision state */
static int body_decide(Emu* emu, EmuCpu* c, uint32_t d) {
    uint32_t actor = c->r[5], sp = c->r[13];
    if (!state_ok(emu, c) || !coll_of(emu, actor) || !target_ok(emu, c)) return -1;
    push1(emu, sp, c->r[14]);
    int cyc = nest(emu, c, "BattleQueueIsHead", sp - 4, 0x080B36EFu + d);
    if (cyc < 0) return -1;
    uint32_t head = c->r[0], status = 0;
    u8 target = 0;
    if (!head) {
        c->r[0] = 0;
        c->cpsr = nz(flags_cmp(c->cpsr, emu_read8(emu, actor + 4), 0), 0);
    } else if (!emu_read8(emu, actor + 7)) {
        c->r[0] = 0;
        c->cpsr = nz(flags_cmp(c->cpsr, 0, 0), 0);
    } else {
        c->cpsr = flags_cmp(c->cpsr, emu_read8(emu, actor + 7), 0);
        int cyc2 = nest(emu, c, "StatusGetBits", sp - 4, 0x080B371Du + d);
        if (cyc2 < 0) return -1;
        cyc += cyc2;
        status = c->r[0];
        c->r[1] = 0x4000;
        c->cpsr = nz(set_cv(c->cpsr, 0, !!(c->cpsr & EMU_CPSR_V)), status & 0x4000u);
        if (!(status & 0x4000u)) {
            c->r[1] = 0xA000;
            c->cpsr = nz(c->cpsr, status & 0xA000u);
            if (status & 0xA000u) {
                c->r[0] = 0;
                c->cpsr = nz(c->cpsr, 0);
            } else {
                int cyc3 = call(emu, c, body_target_row, d, sp - 4, 0x080B3739u + d);
                if (cyc3 < 0) return -1;
                cyc += cyc3;
                target = (u8) c->r[0];
                uint32_t row = emu_read8(emu, actor + 0x13);
                c->r[1] = row;
                c->cpsr = nz(flags_cmp(c->cpsr, target, row), 0);
                c->r[0] = 0;
            }
        }
    }
    RomMettaurDecideState(ewram(emu), actor, head, status, target);
    return cyc + 45;
}

/* 0x080B37C0: push {lr}; confused: attack with 2 in 16, else wait 50 frames */
static int body_confused_wait(Emu* emu, EmuCpu* c, uint32_t d) {
    uint32_t actor = c->r[5], sp = c->r[13];
    if (!state_ok(emu, c)) return -1;
    push1(emu, sp, c->r[14]);
    uint32_t first = !emu_read8(emu, actor + 0x83), rng = 0, t;
    int cyc = 30;
    c->r[0] = emu_read8(emu, actor + 0x83);
    c->cpsr = flags_cmp(c->cpsr, c->r[0], 0);
    if (first) {
        int cyc2 = nest(emu, c, "GetPositiveSignedRNG", sp - 4, 0x080B37D1u + d);
        if (cyc2 < 0) return -1;
        cyc += cyc2;
        rng = c->r[0];
        c->r[1] = 0xF;
        c->cpsr = flags_cmp(c->cpsr, rng & 0xF, 2);
        if ((rng & 0xF) < 2) {
            c->r[0] = 0;
            c->cpsr = nz(c->cpsr, 0);
        } else {
            c->r[0] = 0x32;
        }
    }
    t = first ? 0x32u : emu_read16(emu, actor + 0x20);
    if (!first || (rng & 0xF) >= 2) {
        c->r[0] = t - 1;
        c->cpsr = flags_cmp(c->cpsr, t, 1);
        if (t == 1) {
            c->r[0] = 0;
            c->cpsr = nz(c->cpsr, 0);
        }
    }
    RomMettaurConfusedWaitStep(ewram(emu), actor, rng);
    return cyc;
}

/* What the C's move step callback needs: 0x080B38B0 from r6-relative code. */
typedef struct {
    Emu* emu;
    EmuCpu* c;
    uint32_t d, sp, lr;
    int cycles;
} Step;

static void step_move(void* ctx) {
    Step* s = ctx;
    s->c->r[0] = 0;
    s->cycles = call(s->emu, s->c, body_move_step, s->d, s->sp, s->lr);
}

/* The RNG state, restored if a nested call declines after GetRNG ran: the asm
 * then draws the same value. (The other writes before it are repeated by the
 * asm with the same values.) */
#define RNG_UNDO_BEGIN uint32_t rng_before = emu_read32(emu, RNG_ADDR)
#define RNG_UNDO() emu_write32(emu, RNG_ADDR, rng_before)

/* 0x080B3758: push {lr}; step toward the player's row, or attack */
static int body_chase_step(Emu* emu, EmuCpu* c, uint32_t d) {
    uint32_t actor = c->r[5], sp = c->r[13];
    if (!state_ok(emu, c) || !coll_of(emu, actor)) return -1;
    push1(emu, sp, c->r[14]);
    int cyc = call(emu, c, body_next_chase_row, d, sp - 4, 0x080B375Fu + d);
    if (cyc < 0) return -1;
    uint32_t col = c->r[0], row = c->r[1];
    /* the move step starts at substate 0 whatever is there now */
    if (col && !move_ok(emu, actor, 0)) return -1;
    Step s = { emu, c, d, sp - 4, 0x080B377Du + d, 0 };
    RomEnemyMettaurChaseStep(ewram(emu), actor, actor + 0x80, col, row, step_move, &s);
    if (s.cycles < 0) return -1;
    c->r[0] = 0;
    c->cpsr = nz(c->cpsr, 0); /* C, V of the last call: tst keeps them */
    return cyc + s.cycles + 40;
}

/* The C's panel test for WanderStep and IdleDispatch: body_wander runs the
 * pick itself (body_pick_rand_row), so the C is told what it found. */
typedef struct {
    Step step;
    u32 col, row;
} Picked;

static u32 picked_check(u32 col, u32 row, u32 m0, u32 m1, void* ctx) {
    (void) col, (void) m0, (void) m1;
    const Picked* p = ctx;
    return p->col && row == p->row;
}

static void picked_step(void* ctx) {
    Picked* p = ctx;
    step_move(&p->step);
}

/* 0x080B37A0: push {lr}; wander to a random neighbour panel, then wait (r6+2 = 4) */
static int body_wander(Emu* emu, EmuCpu* c, uint32_t d) {
    uint32_t actor = c->r[5], sp = c->r[13];
    if (!state_ok(emu, c) || !coll_of(emu, actor) || !move_ok(emu, actor, 0)) return -1;
    RNG_UNDO_BEGIN;
    push1(emu, sp, c->r[14]);
    uint32_t rng = emu_read32(emu, RNG_ADDR);
    int cyc = call(emu, c, body_pick_rand_row, d, sp - 4, 0x080B37A7u + d);
    if (cyc < 0) goto fail;
    /* the value GetPositiveSignedRNG gave: the state's low 31 bits */
    rng = emu_read32(emu, RNG_ADDR) & 0x7FFFFFFFu;
    Picked p = { { emu, c, d, sp - 4, 0x080B37BBu + d, 0 }, c->r[0], c->r[1] };
    RomEnemyMettaurWanderStep(ewram(emu), actor, actor + 0x80, rng, picked_check, picked_step, &p);
    if (p.step.cycles < 0) goto fail;
    c->r[0] = 4;
    c->cpsr = nz(c->cpsr, 4);
    return cyc + p.step.cycles + 30;
fail:
    RNG_UNDO();
    return -1;
}

/* 0x080B3786: push {lr}; call dat_080B3798[[r6+2]] */
static int body_idle(Emu* emu, EmuCpu* c, uint32_t d) {
    uint32_t actor = c->r[5], sp = c->r[13];
    if (!state_ok(emu, c)) return -1;
    uint32_t sub = emu_read8(emu, actor + 0x82);
    if (sub != 0 && sub != 4) return -1;
    push1(emu, sp, c->r[14]);
    c->r[0] = 0x080B37A1u + d + (sub ? 0x20u : 0u);
    c->r[1] = 0x080B3798u + d;
    int cyc = call(emu, c, sub ? body_confused_wait : body_wander, d, sp - 4, 0x080B3792u + d);
    return cyc < 0 ? -1 : cyc + CYC_STUB;
}

/* ---- hooks ---- */

/* Runs a body for a real call at `rs` (Red Sun). --hle-mutate flips r0. */
static int run(Emu* emu, EmuCpu* c, void* user, Body body, uint32_t rs) {
    uint32_t ret = c->r[14];
    int cyc = body(emu, c, c->r[15] - rs);
    if (cyc < 0) return -1;
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[15] = ret;
    return cyc;
}

#define N12_HOOKS(X) \
    X(target_row, 0x0800A17Au) \
    X(target_col_row, 0x0800A192u) \
    X(range_exclusive, 0x0800AE10u) \
    X(range_inclusive, 0x0800AE30u) \
    X(requests_set, 0x0800BFB6u) \
    X(requests_clear, 0x0800BFC0u) \
    X(requests_get, 0x0800BFCAu) \
    X(queued_chip, 0x0800BFD6u) \
    X(palette_index, 0x0800BFFEu) \
    X(karma_tier, 0x0800C052u) \
    X(ai_take, 0x0800C09Au) \
    X(decide, 0x080B36E8u) \
    X(chase_step, 0x080B3758u) \
    X(idle, 0x080B3786u) \
    X(wander, 0x080B37A0u) \
    X(confused_wait, 0x080B37C0u) \
    X(next_chase_row, 0x080B37F8u) \
    X(pick_rand_row, 0x080B3824u) \
    X(panel_masks, 0x080B3878u) \
    X(move_step, 0x080B38B0u)
#define N12_HOOK(name, addr) \
    static int hle_##name(Emu* e, EmuCpu* c, void* u) { return run(e, c, u, body_##name, addr); }
N12_HOOKS(N12_HOOK)

/* 0x0800BFD0 is a second copy of 0x0800BFCA */
static int hle_requests_get2(Emu* e, EmuCpu* c, void* u) { return run(e, c, u, body_requests_get, 0x0800BFD0u); }

const HleDef hle_defs_enemy_ai[] = {
    { "AiTargetRow", 0x0800A17Au, 0, 0x7DA8B500u, hle_target_row, { 0x0800A18Cu, 0x0800A190u }, false, false },
    { "AiTargetColRow", 0x0800A192u, 0, 0x7DA8B500u, hle_target_col_row, { 0x0800A1A6u, 0x0800A1ACu }, false, false },
    { "AiInRangeExclusiveLow", 0x0800AE10u, 0, 0x42882300u, hle_range_exclusive, { 0x0800AE2Eu }, false, false },
    { "AiInRangeInclusive", 0x0800AE30u, 0, 0x42902300u, hle_range_inclusive, { 0x0800AE56u }, false, false },
    { "AiSetRequestBits", 0x0800BFB6u, 0, 0x6C596DABu, hle_requests_set, { 0x0800BFBEu }, false, false },
    { "AiClearRequestBits", 0x0800BFC0u, 0, 0x6C596DABu, hle_requests_clear, { 0x0800BFC8u }, false, false },
    { "AiGetRequestBits", 0x0800BFCAu, 0, 0x6C586DABu, hle_requests_get, { 0x0800BFCEu }, false, false },
    { "AiGetRequestBits2", 0x0800BFD0u, 0, 0x6C586DABu, hle_requests_get2, { 0x0800BFD4u }, false, true },
    { "AiCurrentQueuedChip", 0x0800BFD6u, 0, 0x7DA8B500u, hle_queued_chip, { 0x0800BFE8u }, false, false },
    { "NaviPaletteIndex", 0x0800BFFEu, 0, 0x2123B510u, hle_palette_index, { 0x0800C04Cu, 0x0800C050u }, false, true },
    { "KarmaPaletteTier", 0x0800C052u, 0, 0x2404B510u, hle_karma_tier, { 0x0800C076u }, false, true },
    { "AiTakeSideData", 0x0800C09Au, 0, 0x7DA8B500u, hle_ai_take, { 0x0800C0A4u }, false, false },
    { "MettaurDecideState", 0x080B36E8u, 0xC, 0xF754B500u, hle_decide, { 0x080B3750u }, false, false },
    { "MettaurChaseStep", 0x080B3758u, 0xC, 0xF000B500u, hle_chase_step, { 0x080B3784u }, true, false },
    { "MettaurIdleDispatch", 0x080B3786u, 0xC, 0x78B0B500u, hle_idle, { 0x080B3792u }, true, false },
    { "MettaurWanderStep", 0x080B37A0u, 0xC, 0xF000B500u, hle_wander, { 0x080B37BEu }, true, false },
    { "MettaurConfusedWait", 0x080B37C0u, 0xC, 0x78F0B500u, hle_confused_wait, { 0x080B37F6u }, false, false },
    { "MettaurNextChaseRow", 0x080B37F8u, 0xC, 0xF756B550u, hle_next_chase_row, { 0x080B3822u }, false, false },
    { "MettaurPickRandRow", 0x080B3824u, 0xC, 0xF74EB5D0u, hle_pick_rand_row, { 0x080B3858u }, false, false },
    { "MettaurPanelMasks", 0x080B3878u, 0xC, 0x00D27DAAu, hle_panel_masks, { 0x080B3884u }, false, false },
    { "MettaurMoveStep", 0x080B38B0u, 0xC, 0x4903B540u, hle_move_step, { 0x080B38BCu }, true, false },
};
const int hle_n_enemy_ai = (int) (sizeof hle_defs_enemy_ai / sizeof hle_defs_enemy_ai[0]);

/* --hle-fuzz: a Mettaur actor, its status and AI structs, a stand-in toolkit
 * with a battle state (so the game's pointers stay), a target actor, and the
 * navi stats, chip queues and panel cells at their fixed addresses. */
void hle_fuzz_enemy_ai(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    (void) sl;
    const uint32_t actor = N12_SCRATCH, coll = N12_SCRATCH + 0x100, tk = N12_SCRATCH + 0x1A0,
                   st = N12_SCRATCH + 0x200, other = N12_SCRATCH + 0x280, ai = N12_SCRATCH + 0x300;
    const uint32_t d = emu_read32(emu, 0x080B385Cu) == MASKS_TABLE ? 0u : 0xCu;
    for (uint32_t k = 0; k < 0x400; k += 4) emu_write32(emu, N12_SCRATCH + k, frand());
    c->r[5] = actor;
    c->r[6] = frand() % 16 ? actor + 0x80 : ai;
    c->r[10] = tk;
    emu_write32(emu, tk + 0x18, st);
    emu_write32(emu, actor + 0x54, coll);
    emu_write32(emu, actor + 0x58, ai);
    uint32_t side = frand() % 16 ? frand() % 2 : frand() % 4;
    emu_write8(emu, actor + 0x16, (uint8_t) side);
    uint32_t col = frand() % 16 ? 1 + frand() % 6 : frand() % 9;
    uint32_t row = frand() % 16 ? 1 + frand() % 3 : frand() % 5;
    emu_write8(emu, actor + 0x12, (uint8_t) col);
    emu_write8(emu, actor + 0x13, (uint8_t) row);
    for (int k = 0; k < 2; ++k) { /* the reserved panel and the destination */
        uint32_t at = actor + (k ? 0x84u : 0x14u);
        emu_write8(emu, at, (uint8_t) (frand() % 16 ? 1 + frand() % 6 : frand() % 9));
        emu_write8(emu, at + 1, (uint8_t) (frand() % 16 ? 1 + frand() % 3 : frand() % 5));
    }
    if (frand() % 2) emu_write8(emu, actor + 4, (uint8_t) (frand() % 8));
    if (frand() % 2) emu_write8(emu, actor + 4, 0);
    if (frand() % 4 == 0) emu_write8(emu, actor + 7, 0);
    emu_write16(emu, actor + 0x20, (uint16_t) (frand() % 2 ? 1 : frand() % 4));
    /* only substates the jump tables hold: any other value jumps into garbage */
    emu_write8(emu, actor + 0x0A, (uint8_t) (4 * (frand() % 4)));
    emu_write8(emu, actor + 0x82, (uint8_t) (4 * (frand() % 2)));
    emu_write8(emu, ai + 2, (uint8_t) (4 * (frand() % 2)));
    if (frand() % 2) emu_write8(emu, actor + 0x83, 0);
    if (frand() % 2) emu_write32(emu, coll + 0x64, emu_read32(emu, coll + 0x64) & ~0xF040u);
    emu_write8(emu, coll + 8, (uint8_t) (frand() % 2 ? col : 1 + frand() % 6));
    emu_write8(emu, coll + 9, (uint8_t) (frand() % 2 ? row : 1 + frand() % 3));

    /* the battle state: its side, the turn queue and the players */
    emu_write8(emu, st + 0xD, (uint8_t) (frand() % 2));
    if (frand() % 2) emu_write8(emu, st + 0x58, (uint8_t) emu_read8(emu, actor + 0x0E));
    for (uint32_t k = 0; k < 4; ++k) emu_write32(emu, st + 0x44 + 4 * k, frand() % 2 ? other : 0);
    emu_write8(emu, other + 0x12, (uint8_t) (1 + frand() % 6));
    emu_write8(emu, other + 0x13, (uint8_t) (frand() % 2 ? row : 1 + frand() % 3));

    for (uint32_t x = 1; x <= 6; ++x)
        for (uint32_t y = 1; y <= 3; ++y) {
            uint32_t p = PANEL_GRID + 0x20 * ((y << 3) + x);
            emu_write8(emu, p, (uint8_t) (frand() % 4 ? frand() % 12 : 0xA));
            if (frand() % 2) emu_write32(emu, p + 4, frand() % 2 ? 0x10u : 0x30u);
            else emu_write32(emu, p + 4, frand());
            emu_write32(emu, p + 0x14, frand() % 3 ? 0 : (frand() % 2 ? actor : frand()));
        }

    emu_write8(emu, SPECIAL_MODE, (uint8_t) (frand() % 8 ? 0 : frand()));
    static const uint8_t forms[4] = { 0, 0, 0x0F, 3 };
    for (uint32_t s = 0; s < 2; ++s) {
        uint32_t at = NAVI_STATS + 0x40 * s;
        emu_write8(emu, at, (uint8_t) (frand() % 4 ? frand() : 0xFF));
        emu_write8(emu, at + 0x23, (uint8_t) (frand() % 3 ? 0 : (frand() % 8 ? frand() % 15 : frand())));
        emu_write8(emu, at + 0x24, forms[frand() % 4]);
        emu_write8(emu, at + 0x26, (uint8_t) (frand() % 3));
        emu_write8(emu, at + 0x27, (uint8_t) (frand() % 8));
        emu_write16(emu, at + 0x36, (uint16_t) (frand() % 2 ? 460 + frand() % 50 : frand() % 1100));
    }
    uint32_t q = RomBattleChipQueueAddr(side);
    if (frand() % 8) emu_write8(emu, q, (uint8_t) (frand() % 6));
    else emu_write8(emu, q, (uint8_t) frand());

    if (!strcmp(n, "KarmaPaletteTier")) {
        static const uint32_t edges[6] = { 469, 470, 499, 500, 999, 1000 };
        c->r[0] = frand() % 2 ? edges[frand() % 6] : (frand() % 2 ? fsmall(2000) : frand());
    } else if (!strncmp(n, "AiInRange", 9)) {
        for (int r = 0; r < 3; ++r) c->r[r] = frand() % 4 ? fsmall(4) : frand();
    } else if (!strcmp(n, "MettaurIdleDispatch")) {
        /* The dispatcher's own cases run with the Mettaur unable to move: with
         * the spawn under them, the BIOS's frames of its zero fill reach past
         * the 128 bytes of dead stack check mode allows below the entry sp. The
         * spawn path is fuzzed by the wander, chase and move hooks. */
        emu_write32(emu, coll + 0x64, emu_read32(emu, coll + 0x64) | 0x4000u);
    } else if (!strcmp(n, "MettaurPanelMasks")) {
        c->r[3] = frand() % 16 ? MASKS_TABLE + d : frand();
    }
}
