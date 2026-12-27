/* HLE hooks: status bits, ailment timers, barrier and shadow timer (batch N2,
 * C3-B3a). One area of the hook table, joined in registry.c; the shared helpers
 * and the HleDef row format are in hle_util.h. The C is
 * decomp/src/modern/core_status_effects_rom.c.
 *
 * Every function takes the actor in r5 (StatusApplyAilmentCode also one in r0)
 * and works on its status struct at actor+0x54 ("coll"). The same bytes are at
 * the same addresses in Red Sun and Blue Moon. */
#include "hle_util.h"

#define ACTOR_LEN 0x60u
#define COLL_LEN 0x78u

#define C_STATUS 0x64u   /* status bits */
#define C_AILMENT 0x68u  /* pending ailment bits */

static uint8_t* ewram(Emu* emu) { return ram_ptr(emu, 0x02000000u, 0x40000u); }

static bool in_ewram(uint32_t a, uint32_t len) {
    return a >= 0x02000000u && a - 0x02000000u <= 0x40000u - len && !(a & 3u);
}

/* The actor's status struct, or 0 to decline: both must be aligned EWRAM
 * structs (the C's guards) that do not overlap (the C's access order is only
 * the asm's for separate structs). */
static uint32_t coll_of(Emu* emu, uint32_t actor) {
    if (!in_ewram(actor, ACTOR_LEN)) return 0;
    uint32_t coll = emu_read32(emu, actor + 0x54);
    if (!in_ewram(coll, COLL_LEN)) return 0;
    if (coll < actor + ACTOR_LEN && actor < coll + COLL_LEN) return 0;
    return coll;
}

/* --hle-mutate: flip one bit of a byte the function is about */
static void flip(Emu* emu, uint32_t addr) { emu_write8(emu, addr, (uint8_t) (emu_read8(emu, addr) ^ 1u)); }

/* What a bl to Set/Clear{Status,Ailment}Bits leaves: r1 = coll, r2 = the word
 * after it, N and Z of that word. */
static void after_bits(Emu* emu, EmuCpu* c, uint32_t coll, uint32_t off) {
    c->r[1] = coll;
    c->r[2] = emu_read32(emu, coll + off);
    c->cpsr = nz(c->cpsr, c->r[2]);
}

/* Cycles charged: --hle probe medians (2026-12-26) for the functions the battle
 * runs reach (StepAllTimed 398, ShadowTimer 139, bit set/clear 12, get 6); the
 * others are estimates from their instructions. */

/* ---- collision leaves ---- */

/* 0x08012DB2: push {r4, lr}; coll+8, +9 = actor+0x12, +0x13; r0, r1 = those, r2 = coll */
static int hle_coll_sync_panel(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor), ret = c->r[14];
    if (!coll) return -1;
    const uint32_t w[2] = { c->r[4], ret };
    push_words(emu, c->r[13], w, 2);
    RomStatusCollSyncPanel(ewram(emu), actor);
    c->r[0] = emu_read8(emu, actor + 0x12);
    c->r[1] = emu_read8(emu, actor + 0x13);
    c->r[2] = coll;
    if (MUTATE(user)) flip(emu, coll + 8);
    c->r[15] = ret;
    return 40;
}

/* 0x08012DC0: coll+1 = 0; r0 = coll, r1 = 0 */
static int hle_coll_deactivate(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor);
    if (!coll) return -1;
    RomStatusCollDeactivate(ewram(emu), actor);
    if (MUTATE(user)) flip(emu, coll + 1);
    c->r[0] = coll;
    c->r[1] = 0;
    c->cpsr = nz(c->cpsr, 0);
    c->r[15] = c->r[14];
    return 16;
}

/* 0x08012DC8: coll+1 = r0; r1 = coll */
static int hle_coll_set_active(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor);
    if (!coll) return -1;
    RomStatusCollSetActive(ewram(emu), actor, (u8) c->r[0]);
    if (MUTATE(user)) flip(emu, coll + 1);
    c->r[1] = coll;
    c->r[15] = c->r[14];
    return 14;
}

/* ---- barrier ---- */

/* 0x08012DCE BN4_BARRIER_SET(r0 = kind): coll+4 = kind, +0x20..0x25 from the
 * 6-byte entry at 0x080185E0. r0 = the entry, r1 = its duration, r3 = coll;
 * flags of the adds (all clear). */
#define BARRIER_TABLE 0x080185E0u

static int hle_barrier_set(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor), kind = c->r[0];
    if (!coll || kind >= 8) return -1;  /* the asm indexes past the 8 kinds; the C does nothing */
    RomStatusBarrierSet(ewram(emu), actor, (u8) kind);
    c->r[0] = BARRIER_TABLE + 6 * kind;
    c->r[1] = emu_read16(emu, coll + 0x24);
    c->r[3] = coll;
    if (MUTATE(user)) flip(emu, coll + 0x20);
    c->cpsr = set_cv(nz(c->cpsr, c->r[0]), 0, 0);
    c->r[15] = c->r[14];
    return 40;
}

/* 0x08012DEC: actor+0x50 = 0, coll+4 = 0; r0 = coll, r1 = 0 */
static int hle_barrier_clear(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor);
    if (!coll) return -1;
    RomStatusBarrierClear(ewram(emu), actor);
    if (MUTATE(user)) flip(emu, coll + 4);
    c->r[0] = coll;
    c->r[1] = 0;
    c->cpsr = nz(c->cpsr, 0);
    c->r[15] = c->r[14];
    return 22;
}

/* ---- status and ailment bits: leaves ---- */

static int bits_op(Emu* emu, EmuCpu* c, void* user, void (*op)(u8*, u32, u32), uint32_t off) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor);
    if (!coll) return -1;
    op(ewram(emu), actor, c->r[0]);
    if (MUTATE(user)) flip(emu, coll + off);
    after_bits(emu, c, coll, off);
    c->r[15] = c->r[14];
    return 12;
}
static int hle_status_set(Emu* e, EmuCpu* c, void* u) { return bits_op(e, c, u, RomStatusSetBits, C_STATUS); }
static int hle_status_clear(Emu* e, EmuCpu* c, void* u) { return bits_op(e, c, u, RomStatusClearBits, C_STATUS); }
static int hle_ailment_set(Emu* e, EmuCpu* c, void* u) { return bits_op(e, c, u, RomStatusSetAilmentBits, C_AILMENT); }
static int hle_ailment_clear(Emu* e, EmuCpu* c, void* u) { return bits_op(e, c, u, RomStatusClearAilmentBits, C_AILMENT); }

/* r0 = the word, r1 = coll; no flags */
static int bits_get(Emu* emu, EmuCpu* c, void* user, u32 (*get)(const u8*, u32)) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor);
    if (!coll) return -1;
    c->r[0] = get(ewram(emu), actor);
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[1] = coll;
    c->r[15] = c->r[14];
    return 6;
}
static int hle_status_get(Emu* e, EmuCpu* c, void* u) { return bits_get(e, c, u, RomStatusGetBits); }
static int hle_ailment_get(Emu* e, EmuCpu* c, void* u) { return bits_get(e, c, u, RomStatusGetAilmentBits); }

/* 0x08013212 BN4_SET_STATUS_GIVEN: coll+0x0E = r0; r3 = coll */
static int hle_set_given(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor);
    if (!coll) return -1;
    RomStatusSetGiven(ewram(emu), actor, (u8) c->r[0]);
    if (MUTATE(user)) flip(emu, coll + 0x0E);
    c->r[3] = coll;
    c->r[15] = c->r[14];
    return 14;
}

/* 0x08013218: push {lr}; clears bits 0xE800 / 0x8068 and the timers +0x10..0x17;
 * r0 = 0, r1 = r3 = coll, r2 = the ailment word; Z from movs r0, #0 */
static int hle_clear_all(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor), ret = c->r[14];
    if (!coll) return -1;
    push_words(emu, c->r[13], &ret, 1);
    RomStatusClearAllAilments(ewram(emu), actor);
    if (MUTATE(user)) flip(emu, coll + 0x10);
    after_bits(emu, c, coll, C_AILMENT);
    c->r[0] = 0;
    c->r[3] = coll;
    c->cpsr = nz(c->cpsr, 0);
    c->r[14] = 0x08013227u;
    c->r[15] = ret;
    return 90;
}

/* 0x08013234: as 0x08013218 for the stun bits and timer +0x10 */
static int hle_clear_stun(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor), ret = c->r[14];
    if (!coll) return -1;
    push_words(emu, c->r[13], &ret, 1);
    RomStatusClearStunAilment(ewram(emu), actor);
    if (MUTATE(user)) flip(emu, coll + 0x10);
    after_bits(emu, c, coll, C_AILMENT);
    c->r[0] = 0;
    c->r[3] = coll;
    c->cpsr = nz(c->cpsr, 0);
    c->r[14] = 0x08013243u;
    c->r[15] = ret;
    return 70;
}

/* 0x0801324A: if coll+0x54 & 0x10: actor+0x2A = 0xFFFF (r0 too); else r0 = the
 * word. r1 = 0x10, r3 = coll; flags of tst */
static int hle_check_hit_stop(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor);
    if (!coll) return -1;
    uint32_t f = emu_read32(emu, coll + 0x54);
    RomStatusCheckHitStop(ewram(emu), actor);
    if (MUTATE(user)) flip(emu, actor + 0x2A);
    c->r[0] = (f & 0x10) ? 0xFFFFu : f;
    c->r[1] = 0x10;
    c->r[3] = coll;
    c->cpsr = nz(c->cpsr, f & 0x10);
    c->r[15] = c->r[14];
    return 24;
}

/* 0x080133C0: coll+0x0B counts down to 0; r0 = the new byte, r3 = coll; flags
 * of subs, or of tst when it was 0 */
static int hle_dec_flinch(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor);
    if (!coll) return -1;
    uint32_t v = emu_read8(emu, coll + 0x0B) & 0xFFu;
    RomStatusDecFlinchTimer(ewram(emu), actor);
    if (MUTATE(user)) flip(emu, coll + 0x0B);
    c->r[0] = v ? v - 1 : 0;
    c->r[3] = coll;
    c->cpsr = v ? flags_cmp(c->cpsr, v, 1) : nz(c->cpsr, 0);
    c->r[15] = c->r[14];
    return 22;
}

/* 0x08013444(r0 = lo, r1 = hi): coll+0x74 = (hi << 8) + lo (halfword); r0 =
 * 0x74, r1 = the sum, r3 = coll; C and V of the adds */
static int hle_set_param(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor), lo = c->r[0], hi = c->r[1];
    if (!coll) return -1;
    RomStatusSetParam(ewram(emu), actor, lo, hi);
    if (MUTATE(user)) flip(emu, coll + 0x74);
    c->cpsr = nz(flags_add(c->cpsr, hi << 8, lo), 0x74);
    c->r[0] = 0x74;
    c->r[1] = (hi << 8) + lo;
    c->r[3] = coll;
    c->r[15] = c->r[14];
    return 20;
}

/* ---- applying ailments through the table at 0x08018550 ---- */

#define AILMENT_TABLE 0x08018550u

/* The C's table holds codes 0x10..0x43 with a low nibble below 4; the asm
 * indexes past it for any other code: declined. */
static bool code_ok(uint32_t code) { return code >= 0x10 && code <= 0x4F && (code & 0x0F) < 4; }

/* The registers after the table lookup and bl 0x08012F9C: r0 = the mask, r1 =
 * r5's coll, r2 = its ailment word; C and V clear (adds on two ROM addresses). */
static void after_apply(Emu* emu, EmuCpu* c, uint32_t code, uint32_t ail_coll) {
    uint32_t entry = emu_read32(emu, AILMENT_TABLE + 4 * ((code >> 4) - 1)) + 8 * (code & 0x0F);
    c->r[0] = emu_read32(emu, entry);
    after_bits(emu, c, ail_coll, C_AILMENT);
    c->cpsr = set_cv(c->cpsr, 0, 0);
}

/* 0x08013470 / 0x08013498: push {lr}; apply the code at coll+0x0F (13498: only
 * group 1). r3 = coll. */
static int pending_op(Emu* emu, EmuCpu* c, void* user, bool group1, uint32_t lr_after_bl) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor), ret = c->r[14];
    if (!coll) return -1;
    uint32_t code = emu_read8(emu, coll + 0x0F) & 0xFFu;
    bool apply = code && (!group1 || (code >> 4) == 1);
    if (apply && !code_ok(code)) return -1;
    push_words(emu, c->r[13], &ret, 1);
    if (group1) RomStatusApplyPendingAilmentGroup1(ewram(emu), actor);
    else RomStatusApplyPendingAilment(ewram(emu), actor);
    c->r[0] = code;
    c->r[3] = coll;
    if (apply) {
        after_apply(emu, c, code, coll);
        c->r[14] = lr_after_bl;
    } else if (code) {  /* group1, another group: cmp r1, #1 */
        c->r[1] = code >> 4;
        c->cpsr = flags_cmp(c->cpsr, code >> 4, 1);
    } else {  /* cmp r0, #0 */
        c->cpsr = flags_cmp(c->cpsr, 0, 0);
    }
    if (MUTATE(user)) flip(emu, coll + C_AILMENT);
    c->r[15] = ret;
    return apply ? 90 : 30;
}
static int hle_apply_pending(Emu* e, EmuCpu* c, void* u) { return pending_op(e, c, u, false, 0x08013497u); }
static int hle_apply_pending_group1(Emu* e, EmuCpu* c, void* u) { return pending_op(e, c, u, true, 0x080134C3u); }

/* 0x080134C4(r0 = the actor whose timer is set, r1 = code, r5 = the actor whose
 * ailment bit is set): push {lr}; r3 = r0's coll. */
static int hle_apply_code(Emu* emu, EmuCpu* c, void* user) {
    uint32_t timer_actor = c->r[0], code = c->r[1], actor = c->r[5], ret = c->r[14];
    if (!in_ewram(timer_actor, ACTOR_LEN)) return -1;
    uint32_t timer_coll = emu_read32(emu, timer_actor + 0x54), ail_coll = 0;
    if (code) {
        if (!code_ok(code)) return -1;
        timer_coll = coll_of(emu, timer_actor);
        ail_coll = coll_of(emu, actor);
        if (!timer_coll || !ail_coll) return -1;
        /* neither struct may overlap the other actor */
        if ((timer_coll < actor + ACTOR_LEN && actor < timer_coll + COLL_LEN) ||
            (ail_coll < timer_actor + ACTOR_LEN && timer_actor < ail_coll + COLL_LEN))
            return -1;
    }
    push_words(emu, c->r[13], &ret, 1);
    if (code) {
        RomStatusApplyAilmentCode(ewram(emu), timer_actor, actor, (u8) code);
        after_apply(emu, c, code, ail_coll);
        c->r[14] = 0x080134EBu;
        if (MUTATE(user)) flip(emu, ail_coll + C_AILMENT);
    } else {
        c->cpsr = flags_cmp(c->cpsr, 0, 0);
        if (MUTATE(user)) c->r[1] ^= 1;
    }
    c->r[3] = timer_coll;
    c->r[15] = ret;
    return code ? 90 : 24;
}

/* 0x080134EC: coll+0x6C = +0x70 = 0; r0 = coll, r1 = 0 */
static int hle_clear_scratch(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor);
    if (!coll) return -1;
    RomStatusClearScratch(ewram(emu), actor);
    if (MUTATE(user)) flip(emu, coll + 0x6C);
    c->r[0] = coll;
    c->r[1] = 0;
    c->cpsr = nz(c->cpsr, 0);
    c->r[15] = c->r[14];
    return 20;
}

/* ---- shadow timer (coll+0x18) ---- */

/* 0x080134F6: push {r6, lr}. Three ends: the timer is 0 (C, V kept), it just
 * ran out (C = 1) or it is running (C = 0, from lsls r0, #9). The expiry that
 * plays SFX 0xB0 (status bit 2 set) is declined: PlaySoundEffect is not modelled. */
static int hle_step_shadow(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor), ret = c->r[14];
    if (!coll) return -1;
    uint32_t t = emu_read16(emu, coll + 0x18) & 0xFFFFu;
    if (!t && (emu_read32(emu, coll + C_AILMENT) & 2)) t = 0x78;
    if (t == 1 && (emu_read32(emu, coll + C_STATUS) & 2)) return -1;
    const uint32_t w[2] = { c->r[6], ret };
    push_words(emu, c->r[13], w, 2);
    RomStatusStepShadowTimer(ewram(emu), actor);
    after_bits(emu, c, coll, C_STATUS);
    if (t > 1) {
        c->r[0] = 0x200;
        c->cpsr = set_cv(c->cpsr, 0, 0);
        c->r[14] = 0x08013541u;
    } else {
        c->r[0] = 0x202;
        if (t) c->cpsr = set_cv(c->cpsr, 1, 0);
        c->r[14] = 0x08013537u;
    }
    if (MUTATE(user)) flip(emu, coll + 0x18);
    c->r[15] = ret;
    return 139;
}

/* 0x08013548: push {lr}; a running shadow timer is cleared if coll+0x54 & 4;
 * r3 = coll; Z set on every path */
static int hle_cancel_shadow(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor), ret = c->r[14];
    if (!coll) return -1;
    push_words(emu, c->r[13], &ret, 1);
    uint32_t t = emu_read16(emu, coll + 0x18) & 0xFFFFu, f = emu_read32(emu, coll + 0x54);
    RomStatusCancelShadowOnHit(ewram(emu), actor);
    if (MUTATE(user)) flip(emu, coll + 0x18);
    c->r[1] = 0;
    if (t) {
        c->r[0] = (f & 4) ? 0 : f;
        c->r[1] = 4;
    }
    c->r[3] = coll;
    c->cpsr = nz(c->cpsr, 0);
    c->r[15] = ret;
    return 35;
}

/* 0x08013560: coll+0x18 = 0; r0 = 0, r3 = coll */
static int hle_clear_shadow(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor);
    if (!coll) return -1;
    RomStatusClearShadowTimer(ewram(emu), actor);
    if (MUTATE(user)) flip(emu, coll + 0x18);
    c->r[0] = 0;
    c->r[3] = coll;
    c->cpsr = nz(c->cpsr, 0);
    c->r[15] = c->r[14];
    return 16;
}

/* ---- hit-frame reset (both call ZeroFillByHalfword 0x08000918, which pushes
 * {r0-r3, lr} and a zero word for BIOS CpuSet and restores r0-r3) ---- */

static void zero_fill_frame(Emu* emu, const EmuCpu* c, uint32_t sp, uint32_t coll, uint32_t lr) {
    const uint32_t w[6] = { 0, coll + 0x28, 0x14, c->r[2], c->r[3], lr };
    push_words(emu, sp, w, 6);
}

/* 0x08013568: push {r4, lr}; zeroes +0x0D, +0x0F, +0x48, +0x28..0x3B and clears
 * ailment bits 0x106; r0 = 0x106, r1 = coll, r2 = the ailment word */
static int hle_reset_hit_frame(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor), sp = c->r[13], ret = c->r[14];
    if (!coll) return -1;
    const uint32_t w[2] = { c->r[4], ret };
    push_words(emu, sp, w, 2);
    zero_fill_frame(emu, c, sp - 8, coll, 0x08013581u);
    RomStatusResetHitFrameState(ewram(emu), actor);
    if (MUTATE(user)) flip(emu, coll + 0x28);
    after_bits(emu, c, coll, C_AILMENT);
    c->r[0] = 0x106;
    c->cpsr = set_cv(c->cpsr, 0, 0);
    c->r[14] = 0x08013587u;
    c->r[15] = ret;
    return 260;
}

/* 0x08013588: push {r4, lr}; zeroes +0x28..0x3B; r0 = coll+0x28, r1 = 0x14 */
static int hle_zero_damage_slots(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor), sp = c->r[13], ret = c->r[14];
    if (!coll) return -1;
    const uint32_t w[2] = { c->r[4], ret };
    push_words(emu, sp, w, 2);
    zero_fill_frame(emu, c, sp - 8, coll, 0x08013595u);
    RomStatusZeroHitDamageSlots(ewram(emu), actor);
    if (MUTATE(user)) flip(emu, coll + 0x28);
    c->r[0] = coll + 0x28;
    c->r[1] = 0x14;
    c->cpsr = set_cv(nz(c->cpsr, 0), 0, 0);
    c->r[14] = 0x0800092Fu;  /* ZeroFillByHalfword's bl to the CpuSet stub */
    c->r[15] = ret;
    return 200;
}

/* ---- all five timed statuses ---- */

/* 0x0800AE58: push {r4, r6, r7, lr}; the ailment word on entry at sp-20; steps
 * the timers +0x10, +0x12, +0x16, +0x14, +0x1C. r1 = coll, r2 = the status word,
 * r0 = 8 or 0 by the last timer; C from its subs. The two paths that spawn a
 * VFX (sub_080E23B2, not modelled) are declined, decided before anything is written. */
static int hle_step_all_timed(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor), sp = c->r[13], ret = c->r[14];
    if (!coll) return -1;
    uint32_t snap = emu_read32(emu, coll + C_AILMENT);
    uint32_t h10 = emu_read16(emu, coll + 0x10) & 0xFFFFu, h12 = emu_read16(emu, coll + 0x12) & 0xFFFFu;
    uint32_t h14 = emu_read16(emu, coll + 0x14) & 0xFFFFu, h1c = emu_read16(emu, coll + 0x1C) & 0xFFFFu;
    if (h10 > 1 && (snap & 8)) h12 = 0;  /* a running stun drops the confuse timer first */
    if (h12 > 1 && !emu_read32(emu, coll + 0x6C)) return -1;
    if (h14 > 1 && (snap & 0x20) && !emu_read32(emu, coll + 0x70)) return -1;
    const uint32_t w[5] = { snap, c->r[4], c->r[6], c->r[7], ret };
    push_words(emu, sp, w, 5);
    u8 fx = 0;
    RomStatusStepAllTimed(ewram(emu), actor, &fx);
    if (MUTATE(user)) flip(emu, coll + 0x1C);
    after_bits(emu, c, coll, C_STATUS);
    c->r[0] = h1c > 1 ? 8 : 0;
    if (h1c <= 1) c->cpsr = nz(c->cpsr, 0);
    c->cpsr = set_cv(c->cpsr, h1c >= 1, 0);
    c->r[14] = h1c > 1 ? 0x0800AF8Du : 0x0800AF81u;
    c->r[15] = ret;
    return 398;
}

/* ---- N13 (C3-B2b): the status step's callers and the leaves they need.
 * Composite bodies are written call by call over HleNest (hle_util.h). ---- */

static bool ew4(uint32_t a, uint32_t len) { return in_ewram(a, len); }  /* aligned EWRAM */
static uint32_t rd8n(HleNest* n, uint32_t a) { return emu_read8(n->emu, a) & 0xFFu; }
static uint32_t rd16n(HleNest* n, uint32_t a) { return emu_read16(n->emu, a) & 0xFFFFu; }
static uint32_t rd32n(HleNest* n, uint32_t a) { return emu_read32(n->emu, a); }
/* Blue Moon's extra offset of a code_03 routine (8 bytes there) */
static uint32_t bm_off(HleNest* n, uint32_t d) {
    char code[16];
    emu_game_code(n->emu, code);
    return strcmp(code, "AGB-B4BE") ? 0 : d;
}

/* 0x08000918 ZeroFillByHalfword(r0 = dst, r1 = bytes): push {r0-r3, lr}; a zero
 * word; BIOS CpuSet. All of r0-r3 come back. */
static void b_zero_fill(HleNest* n) {
    uint32_t dst = n->c.r[0], len = n->c.r[1], count = len >> 1, at = dst & ~1u;
    if (len > 0x20000u || (count && !(at >= 0x02000000u && at - 0x02000000u <= 0x40000u - 2 * count))) {
        n->fail = true;
        return;
    }
    hle_push(n, 0x0Fu, true);
    emu_write32(n->emu, n->c.r[13] - 4, 0);
    RomGbaZeroFillByHalfword(ewram(n->emu), dst, len);
    n->c.r[13] += 20;
    n->c.r[14] = 0x0800092Fu;
    n->c.cpsr = set_cv(nz(n->c.cpsr, 0), 0, 0);
    n->cyc += (int) count * 2;
}

/* 0x08012968 / 0x08012980 (r0 = col, r1 = row, r2 = coll): the cell's word at
 * 0x020360C0 gets the bits of coll+0x78 set or cleared. Leaves. */
static bool panel_bit_ok(HleNest* n) {
    uint32_t at = 0x020360C0u + (((n->c.r[1] << 3) + n->c.r[0]) << 2);
    if (ew4(at, 4) && ew4(n->c.r[2] + 0x78u, 4)) return true;
    n->fail = true;
    return false;
}

static void b_panel_bit_or(HleNest* n) {
    if (!panel_bit_ok(n)) return;
    uint32_t col = n->c.r[0], row = n->c.r[1], coll = n->c.r[2];
    uint32_t sum = (row << 3) + col, off = sum << 2, at = 0x020360C0u + off;
    int v = !!((~(col ^ (row << 3)) & (col ^ sum)) >> 31);
    RomStatusPanelBitOr(ewram(n->emu), col, row, coll);
    n->c.r[0] = off;
    n->c.r[1] = rd32n(n, at);
    n->c.r[2] = rd32n(n, coll + 0x78u);
    n->c.r[3] = 0x020360C0u;
    n->c.cpsr = nz(set_cv(n->c.cpsr, (int) (sum >> 30) & 1, v), n->c.r[1]);
}

/* 0x08012980: r0 = the old word (the C returns it too since cprep23; Ex gives the was-set flag), r1 = the new one,
 * r2 = the mask, r3 = the address; Z = no bit was set */
static void b_panel_bit_clear(HleNest* n) {
    if (!panel_bit_ok(n)) return;
    uint32_t col = n->c.r[0], row = n->c.r[1], coll = n->c.r[2];
    uint32_t at = 0x020360C0u + (((row << 3) + col) << 2);
    uint32_t old = rd32n(n, at), mask = rd32n(n, coll + 0x78u);
    u32 was = 0;
    (void) RomStatusPanelBitClearEx(ewram(n->emu), col, row, coll, &was);
    n->c.r[0] = old;
    n->c.r[1] = rd32n(n, at);
    n->c.r[2] = mask;
    n->c.r[3] = at;
    n->c.cpsr = set_cv(n->c.cpsr, 0, 0);
    hle_nz(n, was);
    n->c.cpsr = (n->c.cpsr & ~EMU_CPSR_N) | ((old & mask) & 0x80000000u ? EMU_CPSR_N : 0);
}

/* 0x08007A12: r0 = 1 when [[sl+0x18] + 0x12, +0x13] has a zero or +0x0B is set; r1 = the last byte read */
static void b_blocked(HleNest* n) {
    uint32_t sl = n->c.r[10];
    if (!ew4(sl + 0x18u, 4) || !ew4(rd32n(n, sl + 0x18u), 0x14)) {
        n->fail = true;
        return;
    }
    uint32_t st = rd32n(n, sl + 0x18u);
    u32 r = RomBattleIsBlockedByState(ewram(n->emu), sl);
    uint32_t a = rd8n(n, st + 0x12u), b = rd8n(n, st + 0x13u), d = rd8n(n, st + 0x0Bu);
    n->c.r[1] = !a ? a : !b ? b : d;
    n->c.r[3] = st;
    n->c.r[0] = r;
    hle_nz(n, r ? n->c.r[1] : 0);
}

/* 0x080406A4 (BM 0x080406AC): TestEventFlagHL(0x11, 0x87); Z clear = flag set */
static void b_demo_flag(HleNest* n) {
    uint32_t sl = n->c.r[10];
    if (!ew4(sl + 0x48u, 4)) {
        n->fail = true;
        return;
    }
    uint32_t flags = rd32n(n, sl + 0x48u);
    if (!ew4(flags, 0x240)) {
        n->fail = true;
        return;
    }
    u32 set = RomBattleIsDemoOrLockedFlag(ewram(n->emu), flags);
    hle_push(n, 0, true);
    n->c.r[0] = 0x11;
    n->c.r[1] = 0x87;
    hle_call(n, "TestEventFlagHL", 0x080406AAu + bm_off(n, 8));
    n->c.cpsr = (n->c.cpsr & ~EMU_CPSR_Z) | (set ? 0 : EMU_CPSR_Z);
    hle_pop(n, 0, true);
}

/* 0x08007E4E: r0 = 1 when no demo flag, [st+0x0F] >= 0x46 and [st+8] >= 0x0F */
static void b_add_button(HleNest* n) {
    uint32_t sl = n->c.r[10];
    if (!ew4(sl + 0x18u, 4) || !ew4(rd32n(n, sl + 0x18u), 0x10) || !ew4(sl + 0x48u, 4)) {
        n->fail = true;
        return;
    }
    hle_push(n, 0, true);
    hle_call(n, "BattleIsDemoOrLockedFlag", 0x08007E50u);
    if (n->fail) return;
    u32 r = RomBattleCanShowAddButton(ewram(n->emu), sl, rd32n(n, sl + 0x48u));
    if (!(n->c.cpsr & EMU_CPSR_Z)) {
        n->c.r[0] = r;
        hle_nz(n, 0);
    } else {
        uint32_t st = rd32n(n, sl + 0x18u);
        n->c.r[3] = st;
        n->c.r[1] = rd8n(n, st + 0x0Fu);
        hle_cmp(n, n->c.r[1], 0x46);
        if (n->c.r[1] >= 0x46u) {
            n->c.r[1] = rd8n(n, st + 8u);
            hle_cmp(n, n->c.r[1], 0x0F);
        }
        n->c.r[0] = r;
        hle_nz(n, r);
    }
    hle_pop(n, 0, true);
}

/* ---- 0x08012894 ApplyPanelShape(r0 = coll) ---- */

typedef struct { HleNest* n; bool masked; uint32_t m0, m1; } ShapeCtx;

/* bl 0x08009ADC: push {lr}; bx PanelUpdateFlags with lr = 0x08009AE4 */
static void shape_update(HleNest* n, uint32_t bl_addr) {
    if (n->fail) return;
    n->c.r[14] = (bl_addr + 4) | 1u;
    uint32_t col = n->c.r[0], row = n->c.r[1];
    if (col - 1 < 6u && row - 1 < 3u && rd8n(n, 0x0203AC70u + ((row << 3) + col) * 0x20) >= 12) {
        n->fail = true;  /* past the flag table: PanelUpdateFlags declines it */
        return;
    }
    hle_push(n, 0, true);
    n->c.r[2] = 0x0800A369u;
    EmuHleFn fn = hle_callee("PanelUpdateFlags");
    uint32_t pc = n->c.r[15];
    n->c.r[14] = 0x08009AE4u;
    int cyc = fn(n->emu, &n->c, NULL);
    n->c.r[15] = pc;
    if (cyc < 0) n->fail = true;
    else n->cyc += cyc + 12;
    hle_pop(n, 0, true);
}

static u32 shape_check(u32 col, u32 row, u32 m0, u32 m1, void* ctx) {
    ShapeCtx* s = ctx;
    HleNest* n = s->n;
    if (n->fail) return 0;
    n->c.r[2] = m0, n->c.r[3] = m1;
    hle_push(n, 0x0Cu, false);
    n->c.r[0] = col, n->c.r[1] = row;
    n->c.r[6] = col, n->c.r[7] = row;
    hle_call(n, "PanelMatchesMasks", 0x080128F4u);
    uint32_t r = n->c.r[0];
    hle_nz(n, r);
    if (!r) hle_pop(n, 0x0Cu, false);
    return n->fail ? 0 : r;
}

static void shape_mark(u32 col, u32 row, void* ctx) {
    ShapeCtx* s = ctx;
    HleNest* n = s->n;
    if (n->fail) return;
    if (s->masked) {
        /* the asm passes r0 = the row and r1 = r8 (the caller's), not (col, row) */
        n->c.r[3] = 0x020360C0u;
        n->c.r[0] = row;
        n->c.r[1] = n->c.r[8];
        n->c.cpsr = set_cv(nz(n->c.cpsr, row), 0, 0);
        shape_update(n, 0x0801290Au);
        hle_pop(n, 0x0Cu, false);
        return;
    }
    n->c.r[7] = col;
    n->c.r[8] = row;
    n->c.r[3] = 0x020360C0u;
    n->c.r[0] = col;
    n->c.r[1] = row;
    n->c.cpsr = set_cv(nz(n->c.cpsr, col), 0, 0);
    shape_update(n, 0x080128D6u);
    n->c.r[4] += 2;
}

static void b_panel_shape(HleNest* n) {
    uint32_t coll = n->c.r[0];
    if (!ew4(coll, 0x7C)) {
        n->fail = true;
        return;
    }
    uint32_t patterns = rd32n(n, 0x08012924u), masks = rd32n(n, 0x08012928u), shape = rd8n(n, coll + 1);
    const uint8_t* rom = hle_rom(n->emu);
    hle_push(n, 0xF0u, true);
    n->c.r[3] = n->c.r[8];
    hle_push(n, 0x01u, false);
    n->c.r[5] = coll;
    n->c.r[1] = shape;
    n->c.r[2] = 0x80;
    hle_nz(n, shape & 0x80u);
    ShapeCtx s = { n, (shape & 0x80u) != 0, 0, 0 };
    if (!s.masked) {
        uint32_t pat = rd32n(n, patterns + 4 * shape);
        /* the walk ends at dx 0x7F; the C's direction is +-1 */
        uint32_t i = 0;
        while (pat >= 0x08000000u && pat < 0x087FFF00u && i < 32 && rd8n(n, pat + 2 * i) != 0x7F) ++i;
        if (!(pat >= 0x08000000u && pat < 0x087FFF00u) || i == 32 || rd8n(n, coll + 3) > 1) {
            n->fail = true;
            return;
        }
        n->c.r[1] = shape << 2;
        n->c.r[2] = patterns;
        n->c.r[4] = pat;
        n->c.r[0] = rd8n(n, coll + 3);
        hle_call(n, "BattleSideFacingDir", 0x080128ACu);
        n->c.r[6] = n->c.r[0];
    } else {
        n->c.r[1] = (shape & 0x7Fu) << 3;
        n->c.r[0] = masks + n->c.r[1];
        n->c.r[2] = rd32n(n, n->c.r[0]);
        n->c.r[3] = rd32n(n, n->c.r[0] + 4);
    }
    RomStatusApplyPanelShape(ewram(n->emu), rom, HLE_ROM_SIZE, patterns, masks, coll, shape_check, shape_mark, &s);
    if (n->fail) return;
    if (!s.masked) {
        n->c.r[0] = 0x7F;
        hle_cmp(n, 0x7F, 0x7F);
    } else {
        n->c.r[6] = 7, n->c.r[7] = 4;
        hle_cmp(n, 4, 3);
    }
    hle_pop(n, 0x01u, false);
    n->c.r[8] = n->c.r[0];
    hle_pop(n, 0xF0u, true);
}

/* ---- 0x08012D62 BeginStep(r5 = actor) ---- */
static void b_begin_step(HleNest* n) {
    uint32_t actor = n->c.r[5], coll = coll_of(n->emu, actor);
    if (!coll || !ew4(coll, 0x84)) {
        n->fail = true;
        return;
    }
    hle_push(n, 1u << 4, true);
    n->c.r[4] = coll;
    n->c.r[1] = rd32n(n, coll + 0x54);
    n->c.r[2] = 0x80;
    n->c.r[0] = rd32n(n, coll + 0x80) | n->c.r[1];
    hle_nz(n, n->c.r[0]);
    hle_call(n, "BattleIsTimeStop", 0x08012D70u);
    if (n->fail) return;
    uint32_t stop = n->c.r[0];
    hle_nz(n, stop);
    RomStatusBeginStep(ewram(n->emu), NULL, 0, actor, stop, 0, 0, NULL, NULL, NULL);
    /* ZeroFillByHalfword(coll + 0x28, 0x30): the C did it; its frame is
     * overwritten by ApplyPanelShape's */
    n->c.r[0] = coll + 0x28;
    n->c.r[1] = 0x30;
    n->c.cpsr = set_cv(nz(n->c.cpsr, 0), 0, 0);
    n->c.r[14] = 0x0800092Fu;
    n->c.r[0] = coll;
    hle_call(n, "StatusApplyPanelShape", 0x08012D94u);
    hle_pop(n, 1u << 4, true);
}

/* ---- 0x080131E4 ApplyMoodDamage(r5 = actor) ---- */
typedef struct { HleNest* n; } MoodCtx;

static void mood_hit(u32 side, u32 amount, void* ctx) {
    HleNest* n = ((MoodCtx*) ctx)->n;
    n->c.r[1] = amount;
    n->c.r[2] = 1;
    n->c.r[0] = side;
    hle_nz(n, side);
    hle_call(n, "MoodAddClampedFF", 0x08013202u);
}
static void mood_dmg(u32 side, u32 amount, void* ctx) {
    HleNest* n = ((MoodCtx*) ctx)->n;
    if (n->fail) return;
    n->c.r[1] = amount;
    n->c.r[0] = side;
    hle_call(n, "MoodSubClamped1", 0x0801320Cu);
}

static void b_mood_damage(HleNest* n) {
    uint32_t actor = n->c.r[5], coll = coll_of(n->emu, actor), sl = n->c.r[10];
    if (!coll || rd8n(n, actor + 0x16) > 1) {
        n->fail = true;
        return;
    }
    hle_push(n, 1u << 4, true);
    hle_call(n, "BattleIsBlockedByState", 0x080131E6u);
    if (n->fail) return;
    hle_nz(n, n->c.r[0]);
    if (!n->c.r[0]) {
        hle_call(n, "BattleIsDemoOrLockedFlag", 0x080131EEu);
        if (n->fail) return;
        if (n->c.cpsr & EMU_CPSR_Z) {
            MoodCtx m = { n };
            n->c.r[4] = coll;
            n->c.r[1] = rd16n(n, coll + 0x38);
            hle_nz(n, n->c.r[1]);
            RomStatusApplyMoodDamage(ewram(n->emu), sl, rd32n(n, sl + 0x48u), actor, mood_hit, mood_dmg, &m);
        }
    }
    hle_pop(n, 1u << 4, true);
}

/* ---- 0x080133CE SpawnAilmentVfx(r5 = actor): the early outs; a spawn
 * (sub_080E9988) is not modelled ---- */
static void b_ailment_vfx(HleNest* n) {
    uint32_t actor = n->c.r[5], coll = coll_of(n->emu, actor);
    if (!coll || rd8n(n, coll + 2) >= 8u) {
        n->fail = true;
        return;
    }
    uint32_t elem = rd8n(n, coll + 2), off = rd8n(n, 0x08013408u + elem);
    if (off != 0xFFu && ((off & 1u) || off >= COLL_LEN || rd16n(n, coll + off))) {
        n->fail = true;
        return;
    }
    if (RomStatusSpawnAilmentVfx(ewram(n->emu), actor, NULL, NULL)) {
        n->fail = true;
        return;
    }
    hle_push(n, 1u << 4, true);
    n->c.r[0] = coll;
    n->c.r[1] = off;
    n->c.r[2] = 0x08013408u;
    hle_cmp(n, off, 0xFF);
    if (off != 0xFFu) {
        n->c.r[2] = 0;
        hle_nz(n, 0);
    }
    hle_pop(n, 1u << 4, true);
}

/* ---- 0x08013410 CheckCounterHit(r5 = actor): only without status bit 0x40
 * (else a HUD banner and SFX) ---- */
static void b_counter_hit(HleNest* n) {
    uint32_t actor = n->c.r[5], coll = coll_of(n->emu, actor);
    if (!coll || (rd32n(n, coll + 0x54) & 0x40u) ||
        RomStatusCheckCounterHit(ewram(n->emu), actor, NULL, NULL, NULL)) {
        n->fail = true;
        return;
    }
    hle_push(n, 1u << 4 | 1u << 6, true);
    n->c.r[2] = 0x40;
    hle_nz(n, 0);
    hle_pop(n, 1u << 4 | 1u << 6, true);
}

HLE_FIXED(hle_zero_fill, b_zero_fill, 343, false)
HLE_FIXED(hle_panel_bit_or, b_panel_bit_or, 29, false)
HLE_BODY(hle_panel_bit_clear, b_panel_bit_clear, 26, false)
HLE_FIXED(hle_blocked, b_blocked, 26, false)
HLE_FIXED(hle_demo_flag, b_demo_flag, 49, false)
HLE_FIXED(hle_add_button, b_add_button, 89, false)
HLE_FIXED(hle_panel_shape, b_panel_shape, 478, true)
HLE_FIXED(hle_begin_step, b_begin_step, 955, true)
HLE_FIXED(hle_mood_damage, b_mood_damage, 290, true)
HLE_FIXED(hle_ailment_vfx, b_ailment_vfx, 41, false)
HLE_FIXED(hle_counter_hit, b_counter_hit, 20, false)

const HleDef hle_defs_status_effects[] = {
    { "StatusStepAllTimed", 0x0800AE58u, 0, 0xB081B5D0u, hle_step_all_timed, { 0x0800AF8Eu }, false, true },
    { "StatusCollSyncPanel", 0x08012DB2u, 0, 0x6D6AB510u, hle_coll_sync_panel, { 0x08012DBEu }, false, false },
    { "StatusCollDeactivate", 0x08012DC0u, 0, 0x21006D68u, hle_coll_deactivate, { 0x08012DC6u }, false, false },
    { "StatusCollSetActive", 0x08012DC8u, 0, 0x70486D69u, hle_coll_set_active, { 0x08012DCCu }, false, false },
    { "StatusBarrierSet", 0x08012DCEu, 0, 0x71186D6Bu, hle_barrier_set, { 0x08012DE6u }, false, false },
    { "StatusBarrierClear", 0x08012DECu, 0, 0x65282000u, hle_barrier_clear, { 0x08012DF6u }, false, false },
    { "StatusSetBits", 0x08012F82u, 0, 0x6E4A6D69u, hle_status_set, { 0x08012F8Au }, false, true },
    { "StatusClearBits", 0x08012F8Cu, 0, 0x6E4A6D69u, hle_status_clear, { 0x08012F94u }, false, true },
    { "StatusGetBits", 0x08012F96u, 0, 0x6E486D69u, hle_status_get, { 0x08012F9Au }, false, true },
    { "StatusSetAilmentBits", 0x08012F9Cu, 0, 0x6E8A6D69u, hle_ailment_set, { 0x08012FA4u }, false, false },
    { "StatusClearAilmentBits", 0x08012FA6u, 0, 0x6E8A6D69u, hle_ailment_clear, { 0x08012FAEu }, false, true },
    { "StatusGetAilmentBits", 0x08012FB0u, 0, 0x6E886D69u, hle_ailment_get, { 0x08012FB4u }, false, true },
    { "StatusSetGiven", 0x08013212u, 0, 0x73986D6Bu, hle_set_given, { 0x08013216u }, false, false },
    { "StatusClearAllAilments", 0x08013218u, 0, 0x488FB500u, hle_clear_all, { 0x08013232u }, false, false },
    { "StatusClearStunAilment", 0x08013234u, 0, 0x488AB500u, hle_clear_stun, { 0x08013248u }, false, false },
    { "StatusCheckHitStop", 0x0801324Au, 0, 0x6D586D6Bu, hle_check_hit_stop, { 0x08013258u }, false, false },
    { "StatusDecFlinchTimer", 0x080133C0u, 0, 0x7AD86D6Bu, hle_dec_flinch, { 0x080133CCu }, false, false },
    { "StatusSetParam", 0x08013444u, 0, 0x02096D6Bu, hle_set_param, { 0x0801344Eu }, false, false },
    { "StatusApplyPendingAilment", 0x08013470u, 0, 0x6D6BB500u, hle_apply_pending, { 0x08013496u }, false, false },
    { "StatusApplyPendingAilmentGroup1", 0x08013498u, 0, 0x6D6BB500u, hle_apply_pending_group1, { 0x080134C2u }, false, false },
    { "StatusApplyAilmentCode", 0x080134C4u, 0, 0x6D43B500u, hle_apply_code, { 0x080134EAu }, false, false },
    { "StatusClearScratch", 0x080134ECu, 0, 0x21006D68u, hle_clear_scratch, { 0x080134F4u }, false, false },
    { "StatusStepShadowTimer", 0x080134F6u, 0, 0x6D6EB540u, hle_step_shadow, { 0x08013540u }, false, true },
    { "StatusCancelShadowOnHit", 0x08013548u, 0, 0x6D6BB500u, hle_cancel_shadow, { 0x0801355Eu }, false, false },
    { "StatusClearShadowTimer", 0x08013560u, 0, 0x20006D6Bu, hle_clear_shadow, { 0x08013566u }, false, false },
    { "StatusResetHitFrameState", 0x08013568u, 0, 0x6D6CB510u, hle_reset_hit_frame, { 0x08013586u }, true, false },
    { "StatusZeroHitDamageSlots", 0x08013588u, 0, 0x6D68B510u, hle_zero_damage_slots, { 0x08013594u }, true, false },
    { "ZeroFillByHalfword", 0x08000918u, 0, 0x4A06B50Fu, hle_zero_fill, { 0x08000930u }, true, true },
    { "StatusPanelBitOr", 0x08012968u, 0, 0x00C94B04u, hle_panel_bit_or, { 0x08012978u }, false, true },
    { "StatusPanelBitClear", 0x08012980u, 0, 0x00C94B05u, hle_panel_bit_clear, { 0x08012996u }, false, false },
    { "BattleIsBlockedByState", 0x08007A12u, 0, 0x46532001u, hle_blocked, { 0x08007A2Cu }, false, true },
    { "BattleIsDemoOrLockedFlag", 0x080406A4u, 8, 0x2011B500u, hle_demo_flag, { 0x080406AEu }, false, true },
    { "BattleCanShowAddButton", 0x08007E4Eu, 0, 0xF038B500u, hle_add_button, { 0x08007E68u, 0x08007E6Cu }, false, true },
    { "StatusApplyPanelShape", 0x08012894u, 0, 0x4643B5F0u, hle_panel_shape, { 0x08012920u }, false, true },
    { "StatusBeginStep", 0x08012D62u, 0, 0x6D6CB510u, hle_begin_step, { 0x08012D98u }, true, true },
    { "StatusApplyMoodDamage", 0x080131E4u, 0, 0xF7F4B510u, hle_mood_damage, { 0x08013210u }, false, true },
    { "StatusSpawnAilmentVfx", 0x080133CEu, 0, 0x6D68B510u, hle_ailment_vfx, { 0x08013402u }, false, true },
    { "StatusCheckCounterHit", 0x08013410u, 0, 0x6D6CB550u, hle_counter_hit, { 0x08013442u }, false, true },
};
const int hle_n_status_effects = (int) (sizeof hle_defs_status_effects / sizeof hle_defs_status_effects[0]);

/* --hle-fuzz inputs of N13's rows, in 0x02024C00..0x02024CFF (zero in the corpus runs) */
#define N13_STATUS_SCRATCH 0x02024C00u

static bool fuzz_n13_status(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    static const char* const names[] = { "ZeroFillByHalfword", "StatusPanelBitOr", "StatusPanelBitClear",
        "BattleIsBlockedByState", "BattleIsDemoOrLockedFlag", "BattleCanShowAddButton", "StatusApplyPanelShape",
        "StatusBeginStep", "StatusApplyMoodDamage", "StatusSpawnAilmentVfx", "StatusCheckCounterHit" };
    bool mine = false;
    for (uint32_t i = 0; i < sizeof names / sizeof names[0]; ++i) mine |= !strcmp(n, names[i]);
    if (!mine) return false;
    const uint32_t actor = N13_STATUS_SCRATCH, coll = N13_STATUS_SCRATCH + 0x60;
    for (uint32_t k = 0; k < 0x100; k += 4) emu_write32(emu, N13_STATUS_SCRATCH + k, frand());
    emu_write32(emu, actor + 0x54, coll);
    emu_write8(emu, actor + 0x16, (uint8_t) (frand() % 2));
    uint32_t st = emu_read32(emu, sl + 0x18u), flags = emu_read32(emu, sl + 0x48u);
    static const uint32_t off[5] = { 0x0B, 0x12, 0x13, 0x0F, 0x08 };
    for (uint32_t k = 0; k < 3; ++k) emu_write8(emu, st + off[k], (uint8_t) (k ? frand() % 4 : frand() % 8 == 0));
    emu_write8(emu, st + 0x0F, (uint8_t) (0x44 + frand() % 5));
    emu_write8(emu, st + 0x08, (uint8_t) (0x0D + frand() % 5));
    emu_write16(emu, st + 0x32, (uint16_t) frand());
    emu_write8(emu, flags + 0x230u, (uint8_t) (frand() % 4 ? 0 : 0x01));
    emu_write8(emu, coll + 1, (uint8_t) (frand() % 2 ? frand() % 26 : 0x80 | frand() % 9));
    emu_write8(emu, coll + 2, (uint8_t) (frand() % 9));
    emu_write8(emu, coll + 3, (uint8_t) (frand() % 2));
    emu_write8(emu, coll + 8, (uint8_t) (1 + frand() % 6));
    emu_write8(emu, coll + 9, (uint8_t) (1 + frand() % 3));
    emu_write32(emu, coll + 0x78, 1u << (frand() % 32));
    for (uint32_t i = 0; i < 40; ++i) {
        emu_write8(emu, 0x0203AC70u + 0x20 * i, (uint8_t) (frand() % 12));
        emu_write32(emu, 0x0203AC70u + 0x20 * i + 0x14, frand() % 4 ? 0 : frand());
        emu_write32(emu, 0x020360C0u + 4 * i, frand() % 3 ? 0 : 0x80000000u >> (frand() % 32));
    }
    c->r[5] = actor;
    if (!strcmp(n, "ZeroFillByHalfword")) {
        c->r[0] = N13_STATUS_SCRATCH + 0x80 + frand() % 32;
        c->r[1] = frand() % 0x60;
    } else if (!strncmp(n, "StatusPanelBit", 14)) {
        c->r[0] = frand() % 8, c->r[1] = frand() % 5, c->r[2] = coll;
    } else if (!strcmp(n, "StatusApplyPanelShape")) {
        c->r[0] = coll;
    } else if (!strcmp(n, "StatusApplyMoodDamage")) {
        emu_write16(emu, coll + 0x36, (uint16_t) (frand() % 0x100));
        emu_write16(emu, coll + 0x38, (uint16_t) (frand() % 2 ? 0 : frand() % 0x100));
    } else if (!strcmp(n, "StatusSpawnAilmentVfx")) {
        for (uint32_t k = 0x28; k < 0x34; k += 2) emu_write16(emu, coll + k, (uint16_t) (frand() % 4 ? 0 : frand()));
        if (frand() % 2) emu_write16(emu, coll, 0);
    } else if (!strcmp(n, "StatusCheckCounterHit")) {
        if (frand() % 8) emu_write32(emu, coll + 0x54, emu_read32(emu, coll + 0x54) & ~0x40u);
    }
    return true;
}

/* --hle-fuzz: two actors and their status structs in 0x02022400..0x020227FF */
#define N2_SCRATCH 0x02022400u

void hle_fuzz_status_effects(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    if (fuzz_n13_status(emu, n, c, sl)) return;
    const uint32_t actor = N2_SCRATCH, coll = N2_SCRATCH + 0x100, other = N2_SCRATCH + 0x200, other_coll = N2_SCRATCH + 0x300;
    for (uint32_t k = 0; k < 0x400; k += 4) emu_write32(emu, N2_SCRATCH + k, frand());
    emu_write32(emu, actor + 0x54, coll);
    emu_write32(emu, other + 0x54, other_coll);
    if (frand() % 2) emu_write32(emu, actor + 0x5C, 0);
    /* timers around their end, mostly */
    static const uint32_t timers[6] = { 0x10, 0x12, 0x14, 0x16, 0x18, 0x1C };
    for (uint32_t k = 0; k < 6; ++k)
        if (frand() % 4) emu_write16(emu, coll + timers[k], (uint16_t) (frand() % 4));
    if (frand() % 8 == 0) emu_write32(emu, coll + 0x6C, 0);
    if (frand() % 8 == 0) emu_write32(emu, coll + 0x70, 0);
    if (frand() % 4 == 0) emu_write32(emu, coll + C_STATUS, 0);
    if (frand() % 4 == 0) emu_write32(emu, coll + C_AILMENT, 0);
    if (frand() % 4 == 0) emu_write8(emu, coll + 0x0B, 0);
    uint32_t code = (frand() % 5) << 4 | frand() % 4;
    if (frand() % 8 == 0) code = frand() & 0xFF;
    if (frand() % 8 == 0) code = 0;
    emu_write8(emu, coll + 0x0F, (uint8_t) code);
    c->r[5] = actor;
    if (!strcmp(n, "StatusBarrierSet")) c->r[0] = frand() % 16 ? frand() % 8 : frand() % 0x20;
    else if (!strcmp(n, "StatusApplyAilmentCode")) c->r[0] = frand() % 4 ? other : actor, c->r[1] = frand() % 32 ? code : frand();
    else if (!strcmp(n, "StatusSetParam") && frand() % 2) c->r[0] &= 0xFF, c->r[1] &= 0xFF;
}
