#include "core_ewram_rom.h"

/*
 * core_modcard_rom.c (cprep65, code_03.s)
 *
 * ROM-traced Mod Card effect handlers & dispatchers:
 *   - dat_08041E8C: 125 distinct handlers (RS 0x08041D38..0x08042A04, all verified BM = RS + 8)
 *   - dat_08042B18:  44 distinct handlers (RS 0x08042BD8..0x08042F5A, all verified BM = RS + 8)
 *   - Helpers 0x08042A18 / 0x08042A20 BM and 0x08042A38 / 0x08042A40 BM
 */

static void mc_hp_bonus_add(u8 *ewram, u32 slAddr, s32 delta) {
    u32 p;
    if (!ewram || !ew_ok(slAddr + 0x6Cu, 4u, 4u)) { return; }
    p = ew_r32(ewram, slAddr + 0x6Cu);
    if (ew_ok(p, 2u, 2u)) { ew_w16(ewram, p, (u16)((s32)(u32)ew_r16(ewram, p) + delta)); }
}
static u32 mc_slot_eq(const u8 *ewram, u32 slAddr, u32 slot, u8 cardId) {
    u32 p;
    if (!ewram || !ew_ok(slAddr + 0x70u, 4u, 4u)) { return 0u; }
    p = ew_r32(ewram, slAddr + 0x70u);
    return (ew_ok(p + slot, 1u, 1u) && ew_r8(ewram, p + slot) == cardId) ? 1u : 0u;
}
static u32 mc_var_get8(const struct RomGbaModCardCalls *c, void *ctx, u32 off) {
    return (c && c->varGet8) ? c->varGet8(ctx, off) : 0u;
}
static void mc_var_set8(const struct RomGbaModCardCalls *c, void *ctx, u32 off, u32 val) {
    if (c && c->varSet8) { c->varSet8(ctx, off, val); }
}
static void mc_var_add_max(const struct RomGbaModCardCalls *c, void *ctx, u32 off, s32 d, s32 hi) {
    s32 v = (s32)mc_var_get8(c, ctx, off) + d;
    if (v > hi) { v = hi; }
    mc_var_set8(c, ctx, off, (u32)v);
}
static void mc_var_add_min(const struct RomGbaModCardCalls *c, void *ctx, u32 off, s32 d, s32 lo) {
    s32 v = (s32)mc_var_get8(c, ctx, off) + d;
    if (v < lo) { v = lo; }
    mc_var_set8(c, ctx, off, (u32)v);
}
static void mc_add_bug(const struct RomGbaModCardCalls *c, void *ctx, u32 bid, u32 amt) {
    if (c && c->addBug) { c->addBug(ctx, bid, amt); }
}
static void mc_clear_bug(const struct RomGbaModCardCalls *c, void *ctx, u32 bid) {
    if (c && c->clearBug) { c->clearBug(ctx, bid); }
}
/* 0x08042A18 RS / 0x08042A20 BM: var[0x12] = max(2, var[0x12] - 1), addBug(0x0B, 1) */
static void mc_helper_2A18(const struct RomGbaModCardCalls *c, void *ctx) {
    if (c && c->helper2A18) { c->helper2A18(ctx); return; }
    mc_var_add_min(c, ctx, 0x12u, -1, 2);
    mc_add_bug(c, ctx, 0x0Bu, 1u);
}
/* 0x08042A38 RS / 0x08042A40 BM: var[0x12] = max(2, var[0x12] - 2), addBug(0x0B, 1) */
static void mc_helper_2A38(const struct RomGbaModCardCalls *c, void *ctx) {
    if (c && c->helper2A38) { c->helper2A38(ctx); return; }
    mc_var_add_min(c, ctx, 0x12u, -2, 2);
    mc_add_bug(c, ctx, 0x0Bu, 1u);
}
static void mc_bug_set8(const struct RomGbaModCardCalls *c, void *ctx, u32 naviSlot, u32 isNaviMode, u32 off, u32 val) {
    if (isNaviMode == 0u) { mc_var_set8(c, ctx, off, val); }
    else if (c && c->naviByteSet) { c->naviByteSet(ctx, naviSlot, off, val); }
}
static void mc_bug_hp_shift(u8 *ewram, u32 slAddr, u32 shift) {
    u32 gs, prog, hb, hp;
    if (!ewram || !ew_ok(slAddr + 0x40u, 8u, 4u) || !ew_ok(slAddr + 0x6Cu, 4u, 4u)) { return; }
    gs = ew_r32(ewram, slAddr + 0x40u);
    prog = ew_r32(ewram, slAddr + 0x44u);
    hb = ew_r32(ewram, slAddr + 0x6Cu);
    if (!ew_ok(gs + 0x22u, 2u, 2u) || !ew_ok(prog + 0x16u, 2u, 2u) || !ew_ok(hb, 2u, 2u)) { return; }
    hp = (u32)ew_r16(ewram, prog + 0x16u) >> shift;
    if (hp == 0u) { hp = 1u; }
    ew_w16(ewram, gs + 0x22u, (u16)(hp + (u32)ew_r16(ewram, hb)));
}

/* Dispatcher 1: dat_08041E8C (125 distinct handlers; RS addr or BM addr with isBlueMoon=1).
 * Returns 1 if recognized and executed, 0 otherwise. */
u32 RomGbaModCardApply(u8 *ewram, u32 slAddr, u32 target, u8 isBlueMoon,
                       const struct RomGbaModCardCalls *calls, void *ctx) {
    u32 rs = (target & ~1u) - (isBlueMoon ? 8u : 0u);
    switch (rs) {
    case 0x08041D38u: /* BM 0x08041D40 */ mc_var_set8(calls, ctx, 0x0Au, 0x04u); break;
    case 0x08041DE0u: /* BM 0x08041DE8 */ mc_hp_bonus_add(ewram, slAddr, 50); break;
    case 0x08041DF0u: /* BM 0x08041DF8 */ mc_hp_bonus_add(ewram, slAddr, 100); break;
    case 0x08041E00u: /* BM 0x08041E08 */ mc_hp_bonus_add(ewram, slAddr, 200); break;
    case 0x08041E10u: /* BM 0x08041E18 */ mc_hp_bonus_add(ewram, slAddr, 300); break;
    case 0x08041E24u: /* BM 0x08041E2C */ mc_hp_bonus_add(ewram, slAddr, 400); break;
    case 0x08041E38u: /* BM 0x08041E40 */ mc_hp_bonus_add(ewram, slAddr, 500); break;
    case 0x080420A4u: /* BM 0x080420AC */ mc_hp_bonus_add(ewram, slAddr, 150); break;
    case 0x080420B4u: /* BM 0x080420BC */ mc_hp_bonus_add(ewram, slAddr, 250); break;
    case 0x080420C4u: /* BM 0x080420CC */ mc_var_set8(calls, ctx, 0x21u, 0x02u); mc_add_bug(calls, ctx, 0x02u, 1u); break;
    case 0x080420D8u: /* BM 0x080420E0 */ mc_var_set8(calls, ctx, 0x09u, 0x5Au); mc_add_bug(calls, ctx, 0x01u, 2u); break;
    case 0x080420ECu: /* BM 0x080420F4 */ mc_var_set8(calls, ctx, 0x09u, 0x68u); break;
    case 0x080420F8u: /* BM 0x08042100 */ mc_var_set8(calls, ctx, 0x1Bu, 0x05u); mc_clear_bug(calls, ctx, 0x04u); break;
    case 0x0804210Cu: /* BM 0x08042114 */ mc_var_set8(calls, ctx, 0x1Bu, 0x03u); mc_clear_bug(calls, ctx, 0x04u); break;
    case 0x08042120u: /* BM 0x08042128 */ mc_var_set8(calls, ctx, 0x1Bu, 0x01u); mc_clear_bug(calls, ctx, 0x04u); break;
    case 0x08042134u: /* BM 0x0804213C */ mc_var_add_max(calls, ctx, 0x12u, 2, 8); mc_add_bug(calls, ctx, 0x03u, 1u); break;
    case 0x08042154u: /* BM 0x0804215C */ mc_var_add_max(calls, ctx, 0x13u, 2, 10); mc_helper_2A18(calls, ctx); break;
    case 0x08042170u: /* BM 0x08042178 */ mc_var_set8(calls, ctx, 0x05u, 0x09u); mc_add_bug(calls, ctx, 0x02u, 2u); break;
    case 0x08042184u: /* BM 0x0804218C */ mc_var_set8(calls, ctx, 0x0Au, 0x28u); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x08042198u: /* BM 0x080421A0 */ mc_var_set8(calls, ctx, 0x0Au, 0x29u); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x080421ACu: /* BM 0x080421B4 */ mc_var_set8(calls, ctx, 0x0Au, 0x2Au); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x080421C0u: /* BM 0x080421C8 */ mc_var_set8(calls, ctx, 0x0Au, 0x2Bu); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x080421D4u: /* BM 0x080421DC */ mc_var_set8(calls, ctx, 0x0Au, 0x2Cu); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x080421E8u: /* BM 0x080421F0 */ mc_var_set8(calls, ctx, 0x0Au, 0x2Du); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x080421FCu: /* BM 0x08042204 */ mc_var_set8(calls, ctx, 0x0Au, 0x2Eu); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x08042210u: /* BM 0x08042218 */ mc_var_set8(calls, ctx, 0x0Au, 0x2Fu); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x08042224u: /* BM 0x0804222C */ /* noop */ break;
    case 0x08042228u: /* BM 0x08042230 */ /* noop */ break;
    case 0x0804222Cu: /* BM 0x08042234 */ /* noop */ break;
    case 0x08042230u: /* BM 0x08042238 */ mc_hp_bonus_add(ewram, slAddr, 350); break;
    case 0x08042244u: /* BM 0x0804224C */ mc_hp_bonus_add(ewram, slAddr, 450); mc_add_bug(calls, ctx, 0x02u, 1u); break;
    case 0x08042260u: /* BM 0x08042268 */ mc_hp_bonus_add(ewram, slAddr, 450); mc_add_bug(calls, ctx, 0x01u, 1u); break;
    case 0x0804227Cu: /* BM 0x08042284 */ mc_hp_bonus_add(ewram, slAddr, 500); mc_add_bug(calls, ctx, 0x02u, 1u); break;
    case 0x08042298u: /* BM 0x080422A0 */ mc_var_set8(calls, ctx, 0x0Cu, 0x5Fu); break;
    case 0x080422A4u: /* BM 0x080422AC */ mc_var_set8(calls, ctx, 0x0Cu, 0x31u); break;
    case 0x080422B0u: /* BM 0x080422B8 */ mc_var_set8(calls, ctx, 0x0Cu, 0x51u); break;
    case 0x080422BCu: /* BM 0x080422C4 */ mc_var_set8(calls, ctx, 0x0Cu, 0x36u); break;
    case 0x080422C8u: /* BM 0x080422D0 */ mc_var_set8(calls, ctx, 0x09u, 0x34u); break;
    case 0x080422D4u: /* BM 0x080422DC */ mc_var_set8(calls, ctx, 0x09u, 0x35u); break;
    case 0x080422E0u: /* BM 0x080422E8 */ mc_var_set8(calls, ctx, 0x1Fu, 0x01u); break;
    case 0x080422ECu: /* BM 0x080422F4 */ mc_var_set8(calls, ctx, 0x21u, 0x03u); mc_add_bug(calls, ctx, 0x02u, 1u); break;
    case 0x08042300u: /* BM 0x08042308 */ mc_var_set8(calls, ctx, 0x09u, 0x62u); break;
    case 0x0804230Cu: /* BM 0x08042314 */ mc_var_set8(calls, ctx, 0x09u, 0x36u); break;
    case 0x08042318u: /* BM 0x08042320 */ mc_var_set8(calls, ctx, 0x05u, 0x0Eu); mc_add_bug(calls, ctx, 0x02u, 1u); mc_add_bug(calls, ctx, 0x01u, 1u); break;
    case 0x08042334u: /* BM 0x0804233C */ mc_var_add_max(calls, ctx, 0x14u, 1, 10); mc_add_bug(calls, ctx, 0x03u, 2u); break;
    case 0x08042354u: /* BM 0x0804235C */ mc_var_set8(calls, ctx, 0x0Au, 0x37u); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x08042368u: /* BM 0x08042370 */ mc_var_set8(calls, ctx, 0x0Au, 0x38u); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x0804237Cu: /* BM 0x08042384 */ mc_var_set8(calls, ctx, 0x0Au, 0x5Bu); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x08042390u: /* BM 0x08042398 */ mc_var_set8(calls, ctx, 0x0Au, 0x5Cu); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x080423A4u: /* BM 0x080423AC */ mc_var_set8(calls, ctx, 0x0Au, 0x60u); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x080423B8u: /* BM 0x080423C0 */ mc_var_set8(calls, ctx, 0x0Au, 0x5Du); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x080423CCu: /* BM 0x080423D4 */ mc_var_set8(calls, ctx, 0x0Au, 0x55u); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x080423E0u: /* BM 0x080423E8 */ mc_var_set8(calls, ctx, 0x0Au, 0x3Eu); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x080423F4u: /* BM 0x080423FC */ mc_var_set8(calls, ctx, 0x27u, 0x01u); break;
    case 0x08042400u: /* BM 0x08042408 */ mc_var_set8(calls, ctx, 0x27u, 0x02u); break;
    case 0x0804240Cu: /* BM 0x08042414 */ mc_hp_bonus_add(ewram, slAddr, 550); break;
    case 0x08042420u: /* BM 0x08042428 */ mc_hp_bonus_add(ewram, slAddr, 650); break;
    case 0x08042434u: /* BM 0x0804243C */ mc_hp_bonus_add(ewram, slAddr, 650); mc_add_bug(calls, ctx, 0x02u, 1u); break;
    case 0x08042450u: /* BM 0x08042458 */ mc_hp_bonus_add(ewram, slAddr, 700); mc_add_bug(calls, ctx, 0x01u, 1u); break;
    case 0x0804246Cu: /* BM 0x08042474 */ mc_var_set8(calls, ctx, 0x0Cu, 0x4Fu); break;
    case 0x08042478u: /* BM 0x08042480 */ mc_var_set8(calls, ctx, 0x0Cu, 0x40u); break;
    case 0x08042484u: /* BM 0x0804248C */ mc_var_set8(calls, ctx, 0x0Cu, 0x55u); break;
    case 0x08042490u: /* BM 0x08042498 */ mc_var_set8(calls, ctx, 0x0Cu, 0x54u); break;
    case 0x0804249Cu: /* BM 0x080424A4 */ if (mc_slot_eq(ewram, slAddr, 3u, 0x4Du) && mc_var_get8(calls, ctx, 0x28u) != 1u) { mc_var_set8(calls, ctx, 0x28u, 1u); mc_add_bug(calls, ctx, 2u, 3u); } break;
    case 0x080424C8u: /* BM 0x080424D0 */ if (mc_slot_eq(ewram, slAddr, 2u, 0x4Cu) && mc_var_get8(calls, ctx, 0x28u) != 1u) { mc_var_set8(calls, ctx, 0x28u, 1u); mc_add_bug(calls, ctx, 2u, 3u); } break;
    case 0x080424F4u: /* BM 0x080424FC */ if (mc_slot_eq(ewram, slAddr, 2u, 0x4Bu) && mc_var_get8(calls, ctx, 0x18u) != 7u) { mc_var_set8(calls, ctx, 0x18u, 7u); mc_clear_bug(calls, ctx, 7u); } break;
    case 0x0804251Cu: /* BM 0x08042524 */ if (mc_slot_eq(ewram, slAddr, 1u, 0x4Au) && mc_var_get8(calls, ctx, 0x18u) != 7u) { mc_var_set8(calls, ctx, 0x18u, 7u); mc_clear_bug(calls, ctx, 7u); } break;
    case 0x08042544u: /* BM 0x0804254C */ mc_var_set8(calls, ctx, 0x0Cu, 0x41u); break;
    case 0x08042550u: /* BM 0x08042558 */ mc_var_set8(calls, ctx, 0x0Cu, 0x3Cu); break;
    case 0x0804255Cu: /* BM 0x08042564 */ mc_var_set8(calls, ctx, 0x21u, 0x06u); mc_add_bug(calls, ctx, 0x02u, 1u); break;
    case 0x08042570u: /* BM 0x08042578 */ mc_var_set8(calls, ctx, 0x0Au, 0x42u); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x08042584u: /* BM 0x0804258C */ mc_var_set8(calls, ctx, 0x0Au, 0x43u); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x080425ACu: /* BM 0x080425B4 */ mc_var_set8(calls, ctx, 0x0Au, 0x44u); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x080425C0u: /* BM 0x080425C8 */ mc_var_set8(calls, ctx, 0x0Au, 0x45u); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x080425D4u: /* BM 0x080425DC */ mc_var_set8(calls, ctx, 0x0Au, 0x3Au); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x080425E8u: /* BM 0x080425F0 */ mc_var_set8(calls, ctx, 0x0Au, 0x5Eu); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x080425FCu: /* BM 0x08042604 */ mc_var_set8(calls, ctx, 0x0Au, 0x48u); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x08042610u: /* BM 0x08042618 */ mc_var_set8(calls, ctx, 0x0Au, 0x49u); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x08042624u: /* BM 0x0804262C */ /* noop */ break;
    case 0x08042628u: /* BM 0x08042630 */ mc_var_set8(calls, ctx, 0x27u, 0x03u); break;
    case 0x08042634u: /* BM 0x0804263C */ mc_var_set8(calls, ctx, 0x27u, 0x04u); break;
    case 0x08042640u: /* BM 0x08042648 */ mc_hp_bonus_add(ewram, slAddr, 700); mc_add_bug(calls, ctx, 0x04u, 3u); break;
    case 0x0804265Cu: /* BM 0x08042664 */ mc_hp_bonus_add(ewram, slAddr, 750); break;
    case 0x08042670u: /* BM 0x08042678 */ mc_hp_bonus_add(ewram, slAddr, 750); mc_add_bug(calls, ctx, 0x02u, 1u); break;
    case 0x0804268Cu: /* BM 0x08042694 */ mc_hp_bonus_add(ewram, slAddr, 800); break;
    case 0x080426A0u: /* BM 0x080426A8 */ mc_hp_bonus_add(ewram, slAddr, 800); mc_add_bug(calls, ctx, 0x04u, 3u); break;
    case 0x080426BCu: /* BM 0x080426C4 */ mc_hp_bonus_add(ewram, slAddr, 850); break;
    case 0x080426D0u: /* BM 0x080426D8 */ mc_hp_bonus_add(ewram, slAddr, 850); mc_add_bug(calls, ctx, 0x02u, 2u); break;
    case 0x080426ECu: /* BM 0x080426F4 */ mc_hp_bonus_add(ewram, slAddr, 900); break;
    case 0x08042700u: /* BM 0x08042708 */ mc_hp_bonus_add(ewram, slAddr, 900); mc_add_bug(calls, ctx, 0x02u, 2u); break;
    case 0x0804271Cu: /* BM 0x08042724 */ mc_hp_bonus_add(ewram, slAddr, 950); mc_add_bug(calls, ctx, 0x02u, 2u); break;
    case 0x08042738u: /* BM 0x08042740 */ mc_hp_bonus_add(ewram, slAddr, 1000); break;
    case 0x0804274Cu: /* BM 0x08042754 */ mc_var_set8(calls, ctx, 0x09u, 0x69u); break;
    case 0x08042758u: /* BM 0x08042760 */ if (mc_slot_eq(ewram, slAddr, 4u, 0x68u) && mc_var_get8(calls, ctx, 0x0Au) != 0x4Bu) { mc_var_set8(calls, ctx, 0x0Au, 0x4Bu); mc_helper_2A38(calls, ctx); } break;
    case 0x08042780u: /* BM 0x08042788 */ if (mc_slot_eq(ewram, slAddr, 3u, 0x67u) && mc_var_get8(calls, ctx, 0x0Au) != 0x4Bu) { mc_var_set8(calls, ctx, 0x0Au, 0x4Bu); mc_helper_2A38(calls, ctx); } break;
    case 0x080427A8u: /* BM 0x080427B0 */ mc_var_set8(calls, ctx, 0x1Bu, 0x09u); mc_clear_bug(calls, ctx, 0x04u); mc_add_bug(calls, ctx, 0x02u, 1u); mc_add_bug(calls, ctx, 0x03u, 1u); break;
    case 0x080427CCu: /* BM 0x080427D4 */ mc_var_set8(calls, ctx, 0x09u, 0x26u); mc_add_bug(calls, ctx, 0x02u, 2u); break;
    case 0x080427E0u: /* BM 0x080427E8 */ mc_var_set8(calls, ctx, 0x09u, 0x21u); break;
    case 0x080427ECu: /* BM 0x080427F4 */ mc_var_set8(calls, ctx, 0x09u, 0x20u); break;
    case 0x080427F8u: /* BM 0x08042800 */ mc_var_add_max(calls, ctx, 0x13u, 3, 10); mc_helper_2A18(calls, ctx); break;
    case 0x08042814u: /* BM 0x0804281C */ mc_var_add_max(calls, ctx, 0x14u, 1, 10); break;
    case 0x0804282Cu: /* BM 0x08042834 */ mc_var_set8(calls, ctx, 0x0Au, 0x4Cu); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x08042840u: /* BM 0x08042848 */ mc_var_set8(calls, ctx, 0x0Cu, 0x48u); break;
    case 0x0804284Cu: /* BM 0x08042854 */ mc_var_set8(calls, ctx, 0x0Au, 0x4Eu); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x08042860u: /* BM 0x08042868 */ mc_var_set8(calls, ctx, 0x0Au, 0x4Fu); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x08042874u: /* BM 0x0804287C */ mc_var_set8(calls, ctx, 0x0Au, 0x50u); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x08042888u: /* BM 0x08042890 */ mc_var_set8(calls, ctx, 0x0Au, 0x51u); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x0804289Cu: /* BM 0x080428A4 */ mc_var_set8(calls, ctx, 0x0Au, 0x52u); mc_add_bug(calls, ctx, 0x01u, 2u); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x080428B8u: /* BM 0x080428C0 */ mc_var_set8(calls, ctx, 0x0Au, 0x53u); mc_add_bug(calls, ctx, 0x01u, 2u); mc_clear_bug(calls, ctx, 0x08u); break;
    case 0x080428D4u: /* BM 0x080428DC */ mc_var_set8(calls, ctx, 0x24u, 0x01u); mc_add_bug(calls, ctx, 0x02u, 2u); break;
    case 0x080428E8u: /* BM 0x080428F0 */ mc_var_set8(calls, ctx, 0x24u, 0x02u); mc_add_bug(calls, ctx, 0x02u, 2u); break;
    case 0x080428FCu: /* BM 0x08042904 */ mc_var_set8(calls, ctx, 0x24u, 0x03u); mc_add_bug(calls, ctx, 0x02u, 2u); break;
    case 0x08042910u: /* BM 0x08042918 */ mc_var_set8(calls, ctx, 0x24u, 0x04u); mc_add_bug(calls, ctx, 0x02u, 2u); break;
    case 0x08042924u: /* BM 0x0804292C */ mc_var_set8(calls, ctx, 0x24u, 0x05u); mc_add_bug(calls, ctx, 0x02u, 2u); break;
    case 0x08042938u: /* BM 0x08042940 */ mc_var_set8(calls, ctx, 0x24u, 0x06u); mc_add_bug(calls, ctx, 0x02u, 2u); break;
    case 0x0804294Cu: /* BM 0x08042954 */ mc_var_set8(calls, ctx, 0x24u, 0x07u); mc_add_bug(calls, ctx, 0x02u, 2u); break;
    case 0x08042960u: /* BM 0x08042968 */ mc_var_set8(calls, ctx, 0x24u, 0x08u); mc_add_bug(calls, ctx, 0x02u, 2u); break;
    case 0x08042974u: /* BM 0x0804297C */ mc_var_set8(calls, ctx, 0x24u, 0x09u); mc_add_bug(calls, ctx, 0x02u, 2u); break;
    case 0x08042988u: /* BM 0x08042990 */ mc_var_set8(calls, ctx, 0x24u, 0x0Au); mc_add_bug(calls, ctx, 0x02u, 2u); break;
    case 0x0804299Cu: /* BM 0x080429A4 */ mc_var_set8(calls, ctx, 0x24u, 0x0Bu); mc_add_bug(calls, ctx, 0x02u, 2u); break;
    case 0x080429B0u: /* BM 0x080429B8 */ mc_var_set8(calls, ctx, 0x24u, 0x0Cu); mc_add_bug(calls, ctx, 0x02u, 2u); break;
    case 0x080429C4u: /* BM 0x080429CC */ mc_hp_bonus_add(ewram, slAddr, 600); break;
    case 0x080429D8u: /* BM 0x080429E0 */ mc_var_add_max(calls, ctx, 0x12u, 3, 8); mc_add_bug(calls, ctx, 0x03u, 1u); break;
    case 0x080429F8u: /* BM 0x08042A00 */ mc_var_set8(calls, ctx, 0x09u, 0x2Au); break;
    case 0x08042A04u: /* BM 0x08042A0C */ mc_var_set8(calls, ctx, 0x0Au, 0x46u); mc_clear_bug(calls, ctx, 0x08u); break;
    default: return 0u;
    }
    return 1u;
}

/* Dispatcher 2: dat_08042B18 (44 distinct bug-level handlers; RS addr or BM addr with isBlueMoon=1).
 * Passes r1 (naviSlot) and r2 (isNaviMode) through: r2!=0 uses BN4_NAVI_BYTE_SET (0x0800D756).
 * Returns 1 if recognized and executed, 0 otherwise. */
u32 RomGbaModCardBugApply(u8 *ewram, u32 slAddr, u32 target, u8 isBlueMoon,
                          u32 naviSlot, u32 isNaviMode,
                          const struct RomGbaModCardCalls *calls, void *ctx) {
    u32 rs = (target & ~1u) - (isBlueMoon ? 8u : 0u);
    switch (rs) {
    case 0x08042BD8u: /* BM 0x08042BE0 */ /* noop */ break;
    case 0x08042BDCu: /* BM 0x08042BE4 */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x0Du, 0xFFu); break;
    case 0x08042BF8u: /* BM 0x08042C00 */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x0Du, 0x10u); break;
    case 0x08042C14u: /* BM 0x08042C1C */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x0Du, 0x20u); break;
    case 0x08042C30u: /* BM 0x08042C38 */ /* noop */ break;
    case 0x08042C34u: /* BM 0x08042C3C */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x0Eu, 0x0Au); break;
    case 0x08042C50u: /* BM 0x08042C58 */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x0Eu, 0x06u); break;
    case 0x08042C6Cu: /* BM 0x08042C74 */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x0Eu, 0x03u); break;
    case 0x08042C88u: /* BM 0x08042C90 */ /* noop */ break;
    case 0x08042C8Cu: /* BM 0x08042C94 */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x0Fu, 0x06u); break;
    case 0x08042CA8u: /* BM 0x08042CB0 */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x0Fu, 0x04u); break;
    case 0x08042CC4u: /* BM 0x08042CCC */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x0Fu, 0x03u); break;
    case 0x08042CE0u: /* BM 0x08042CE8 */ /* noop */ break;
    case 0x08042CE4u: /* BM 0x08042CEC */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x1Bu, 0x03u); break;
    case 0x08042D00u: /* BM 0x08042D08 */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x1Bu, 0x01u); break;
    case 0x08042D1Cu: /* BM 0x08042D24 */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x1Bu, 0x04u); break;
    case 0x08042D38u: /* BM 0x08042D40 */ /* noop */ break;
    case 0x08042D3Cu: /* BM 0x08042D44 */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x15u, 0x01u); break;
    case 0x08042D58u: /* BM 0x08042D60 */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x15u, 0x01u); break;
    case 0x08042D74u: /* BM 0x08042D7C */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x15u, 0x01u); break;
    case 0x08042D90u: /* BM 0x08042D98 */ /* noop */ break;
    case 0x08042D94u: /* BM 0x08042D9C */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x08u, 0x04u); break;
    case 0x08042DB0u: /* BM 0x08042DB8 */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x08u, 0x08u); break;
    case 0x08042DCCu: /* BM 0x08042DD4 */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x08u, 0x0Au); break;
    case 0x08042DE8u: /* BM 0x08042DF0 */ /* noop */ break;
    case 0x08042DECu: /* BM 0x08042DF4 */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x18u, 0xFFu); break;
    case 0x08042E08u: /* BM 0x08042E10 */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x18u, 0xFFu); break;
    case 0x08042E24u: /* BM 0x08042E2C */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x18u, 0xFFu); break;
    case 0x08042E40u: /* BM 0x08042E48 */ /* noop */ break;
    case 0x08042E44u: /* BM 0x08042E4C */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x0Au, 0x1Fu); break;
    case 0x08042E60u: /* BM 0x08042E68 */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x0Au, 0x20u); break;
    case 0x08042E7Cu: /* BM 0x08042E84 */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x0Au, 0x21u); break;
    case 0x08042E98u: /* BM 0x08042EA0 */ /* noop */ break;
    case 0x08042E9Cu: /* BM 0x08042EA4 */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x19u, 0x01u); break;
    case 0x08042EB8u: /* BM 0x08042EC0 */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x19u, 0x01u); break;
    case 0x08042ED4u: /* BM 0x08042EDC */ mc_bug_set8(calls, ctx, naviSlot, isNaviMode, 0x19u, 0x01u); break;
    case 0x08042EF0u: /* BM 0x08042EF8 */ /* noop */ break;
    case 0x08042EF4u: /* BM 0x08042EFC */ mc_bug_hp_shift(ewram, slAddr, 1u); break;
    case 0x08042F12u: /* BM 0x08042F1A */ mc_bug_hp_shift(ewram, slAddr, 1u); break;
    case 0x08042F30u: /* BM 0x08042F38 */ mc_bug_hp_shift(ewram, slAddr, 1u); break;
    case 0x08042F4Eu: /* BM 0x08042F56 */ /* noop */ break;
    case 0x08042F52u: /* BM 0x08042F5A */ /* noop */ break;
    case 0x08042F56u: /* BM 0x08042F5E */ /* noop */ break;
    case 0x08042F5Au: /* BM 0x08042F62 */ /* noop */ break;
    default: return 0u;
    }
    return 1u;
}
