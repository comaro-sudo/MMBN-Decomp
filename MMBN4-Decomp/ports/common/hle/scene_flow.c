/* HLE hooks: scene-change requests, story-battle lookups and a dialogue flag
 * leaf (N15 part 5, on Gemini's cprep58/59 C). One area of the hook table,
 * joined in registry.c; the shared helpers and the HleDef row format are in
 * hle_util.h. Each hook declines (fails) where its C would refuse a pointer,
 * so the C and the asm always make the same stores. */
#include "hle_util.h"

static uint8_t* ewram(Emu* emu) { return ram_ptr(emu, 0x02000000u, 0x40000u); }
static bool ew(uint32_t a, uint32_t len, uint32_t align) {
    return a >= 0x02000000u && a + len <= 0x02040000u && a + len > a && !(a & (align - 1u));
}
static bool need(HleNest* n, bool ok) {
    if (!ok) n->fail = true;
    return ok;
}
static uint32_t nr32(HleNest* n, uint32_t a) { return emu_read32(n->emu, a); }

#define SCENE_REQ 0x0200A140u  /* sub_08005760's literal */

/* 0x08005664 warp_2(r0 = list, r1 = entry): warp = [sl+0x14]; +0x10 = 1,
 * +0x12 = r1 + 1, +0x14 = r0. r2 = r1 + 1 (adds), r3 = warp. */
static void b_warp_request(HleNest* n) {
    uint32_t sl = n->c.r[10];
    if (!need(n, ew(sl + 0x14u, 4, 4))) return;
    uint32_t warp = nr32(n, sl + 0x14u);
    if (!need(n, ew(warp, 0x18, 4))) return;
    RomGbaWarpRequest(ewram(n->emu), sl, n->c.r[0], n->c.r[1]);
    n->c.r[3] = warp;
    n->c.r[2] = n->c.r[1] + 1u;
    hle_adds(n, n->c.r[1], 1);
}

/* 0x08005674: r0 = [sl+0x14], r1 = its +0x10 byte, cmp r1, #0 */
static void b_warp_pending(HleNest* n) {
    uint32_t sl = n->c.r[10];
    if (!need(n, ew(sl + 0x14u, 4, 4))) return;
    uint32_t warp = nr32(n, sl + 0x14u);
    if (!need(n, ew(warp + 0x10u, 1, 1))) return;
    u32 b = RomGbaWarpIsPending(ewram(n->emu), sl);
    n->c.r[0] = warp;
    n->c.r[1] = b;
    hle_cmp(n, b, 0);
}

/* 0x08005760(r0, r1): [0x0200A140+8] = r0, [+3] = r1, [[sl+0x40]] = 0x10.
 * r2 = 0x0200A140, r3 = [sl+0x40], r0 = 0x10 (movs). */
static void b_scene_req_10(HleNest* n) {
    uint32_t sl = n->c.r[10];
    if (!need(n, ew(sl + 0x40u, 4, 4))) return;
    uint32_t gs = nr32(n, sl + 0x40u);
    if (!need(n, ew(gs, 1, 1))) return;
    RomGbaSceneReq5760(ewram(n->emu), sl, n->c.r[0], n->c.r[1]);
    n->c.r[2] = SCENE_REQ;
    n->c.r[3] = gs;
    n->c.r[0] = 0x10;
    hle_nz(n, 0x10);
}

/* 0x08005774: push {r5, lr}; gs = [sl+0x40], pl = [gs+0x28]; gs+0x38/+0x3C/+0x40
 * = pl+0x24/+0x28/+0x2C, gs+0x44 = pl's +0x10 byte, [gs] = 0x18. r0 = that byte,
 * r1 = 0x18 (movs), r5 restored. */
static void b_scene_save_pos(HleNest* n) {
    uint32_t sl = n->c.r[10];
    if (!need(n, ew(sl + 0x40u, 4, 4))) return;
    uint32_t gs = nr32(n, sl + 0x40u);
    if (!need(n, ew(gs, 0x48, 4))) return;
    uint32_t pl = nr32(n, gs + 0x28u);
    if (!need(n, ew(pl, 0x30, 4))) return;
    hle_push(n, 1u << 5, true);
    RomGbaSceneReq5774(ewram(n->emu), sl);
    n->c.r[0] = emu_read8(n->emu, gs + 0x44u);  /* the byte it stored (pl may overlap gs) */
    n->c.r[1] = 0x18;
    hle_nz(n, 0x18);
    hle_pop(n, 1u << 5, true);
}

/* 0x08007BEC / 0x08007BF6 (r0 = index): r1 = 12 r0, r0 = table + r1 (adds);
 * the table is the word after each function's literal (RS != BM values) */
static void story_entry(HleNest* n, uint32_t lit, bool alt) {
    uint32_t base = nr32(n, lit), idx = n->c.r[0];
    u32 a = alt ? RomStoryBattleEntryAddrAlt(base, idx) : RomStoryBattleEntryAddr(base, idx);
    n->c.r[1] = idx * 12u;
    n->c.r[0] = a;
    hle_adds(n, base, idx * 12u);
}
static void b_story_battle(HleNest* n) { story_entry(n, 0x08007E00u, false); }
static void b_story_battle_alt(HleNest* n) { story_entry(n, 0x08007E04u, true); }

/* 0x0804E660 (BM +8)(r0 = mask, r5 = the dialogue): push {r1}; +0x3E |= r0
 * (halfword; the flags are the 32-bit orrs); pop {r1} */
static void b_dialogue_sub_flags(HleNest* n) {
    uint32_t dlg = n->c.r[5];
    if (!need(n, ew(dlg + 0x3Eu, 2, 2))) return;
    uint32_t v = emu_read16(n->emu, dlg + 0x3Eu) | n->c.r[0];
    hle_push(n, 1u << 1, false);
    RomGbaDialogueSetSubFlags(ewram(n->emu), dlg, n->c.r[0]);
    hle_nz(n, v);
    hle_pop(n, 1u << 1, false);
}

HLE_BODY(hle_warp_request, b_warp_request, 14, false)        /* estimates from */
HLE_BODY(hle_warp_pending, b_warp_pending, 10, false)        /* the instruction */
HLE_BODY(hle_scene_req_10, b_scene_req_10, 14, false)        /* counts */
HLE_BODY(hle_scene_save_pos, b_scene_save_pos, 40, false)
HLE_BODY(hle_story_battle, b_story_battle, 12, false)
HLE_BODY(hle_story_battle_alt, b_story_battle_alt, 12, false)
HLE_BODY(hle_dialogue_sub_flags, b_dialogue_sub_flags, 16, false)

/* ---- N15 part 7: screen fade start (channel 0) ---- */
#define PALFX 0x0200A230u      /* 22 palette-effect slots of 12 bytes */
#define FADE_CH 0x0200A7A0u    /* two fade channels, 0x20 apart */
#define FADE_DESC 0x0800597Cu  /* descriptors, 4 apart, 16 bytes read */

/* 0x08002546 PaletteEffect_Stop(r0 = slot): [0x0200A230 + 12 r0] = 0.
 * r1 = 12, r2 = the slot, r0 = 0 (movs: N, Z; C and V of the adds). */
static void b_palfx_stop(HleNest* n) {
    uint32_t slot = n->c.r[0];
    if (!need(n, slot < 22u)) return;
    RomPalFxStop((struct RomPalFxTable*) (void*) ram_ptr(n->emu, PALFX, 22u * 12u), (u8) slot);
    n->c.r[1] = 12;
    n->c.r[2] = PALFX + slot * 12u;
    hle_adds(n, PALFX, slot * 12u);
    n->c.r[0] = 0;
    hle_nz(n, 0);
}

/* 0x08005BB4 ScreenFadeStopChannel(r0 = 0 or 0x20): push {r5, lr}; ch = the
 * channel; +0xC = r0 >> 4, +3 = +0 = +2 = +0xD = 0; PaletteEffect_Stop(+0xC +
 * 0x12) and (+0xC + 0x13). Stores of its own, made here. */
static void b_fade_stop(HleNest* n) {
    uint32_t off = n->c.r[0];
    if (!need(n, off == 0 || off == 0x20u)) return;
    uint32_t ch = FADE_CH + off, idx = off >> 4;
    hle_push(n, 1u << 5, true);
    n->c.r[5] = ch;
    n->c.r[2] = idx;
    emu_write8(n->emu, ch + 0xCu, (uint8_t) idx);
    emu_write8(n->emu, ch + 3u, 0);
    emu_write8(n->emu, ch, 0);
    emu_write8(n->emu, ch + 2u, 0);
    emu_write8(n->emu, ch + 0xDu, 0);
    for (uint32_t k = 0; k < 2; ++k) {
        n->c.r[0] = idx + 0x12u + k;
        hle_adds(n, idx, 0x12u + k);
        hle_call(n, "PaletteEffect_Stop", k ? 0x08005BD8u : 0x08005BD0u);
        if (n->fail) return;
    }
    hle_pop(n, 1u << 5, true);
}

/* 0x08005AFC ScreenFadeStartCh0(r0 = mode, r1 = speed): r3 = 0; push {r5, lr};
 * mode 0xFF: nothing. Else ScreenFadeStopChannel(0), then the channel's mode,
 * the descriptor's words and bytes, +0 = +3 = 1, +2 = 0, +4 = speed (0xFF:
 * 0x100). cprep37b's RomGbaScreenFadeStartCh0 makes the stores (its stop
 * stores repeat the call's). r0 = 0, r2 = the descriptor, flags of cmp r1, #0xFF (or of
 * adds r1, #1 for 0xFF). */
static void b_fade_start0(HleNest* n) {
    static uint8_t rom[0x6000];
    uint32_t mode = n->c.r[0], speed = n->c.r[1];
    n->c.r[3] = 0;
    hle_push(n, 1u << 5, true);
    hle_cmp(n, mode, 0xFF);
    if (mode != 0xFFu) {
        if (!need(n, mode < 0x100u)) return;
        uint32_t desc = FADE_DESC + (mode << 2), off = desc - 0x08000000u;
        for (uint32_t k = 0; k < 0x10; ++k) rom[off + k] = (uint8_t) emu_read8(n->emu, desc + k);
        n->c.r[5] = FADE_CH;
        hle_push(n, 0x3u, false);
        n->c.r[0] = 0;
        hle_adds(n, 0, 0);
        hle_call(n, "ScreenFadeStopChannel", 0x08005B10u);
        if (n->fail) return;
        hle_pop(n, 0x3u, false);
        RomGbaScreenFadeStartCh0(ewram(n->emu), rom, sizeof rom, mode, speed);
        n->cyc += 148;  /* the stores: 162 own cycles in all */
        n->c.r[2] = desc;
        n->c.r[0] = 0;
        hle_cmp(n, speed, 0xFF);
        if (speed == 0xFFu) n->c.r[1] = 0x100u, hle_adds(n, 0xFF, 1);  /* adds r1, #1 */
    }
    hle_pop(n, 1u << 5, true);
}
/* --hle probe (forced battle): PaletteEffect_Stop 21, ScreenFadeStopChannel 119 =
 * 69 + 2 x (21 + 4), ScreenFadeStartCh0 285 = 162 + (119 + 4); mode 0xFF: 14 (estimate) */
HLE_BODY(hle_palfx_stop, b_palfx_stop, 21, false)
HLE_BODY(hle_fade_stop, b_fade_stop, 69, false)
HLE_BODY(hle_fade_start0, b_fade_start0, 14, false)

const HleDef hle_defs_scene_flow[] = {
    { "SceneWarpRequest", 0x08005664u, 0, 0x695B4653u, hle_warp_request, { 0x08005672u }, false, false },
    { "SceneWarpIsPending", 0x08005674u, 0, 0x69404650u, hle_warp_pending, { 0x0800567Cu }, false, false },
    { "SceneRequestMode10", 0x08005760u, 0, 0x6C1B4653u, hle_scene_req_10, { 0x0800576Eu }, false, false },
    { "SceneSavePlayerPos", 0x08005774u, 0, 0x4655B520u, hle_scene_save_pos, { 0x08005790u }, false, false },
    { "StoryBattleRecord", 0x08007BECu, 0, 0x4341210Cu, hle_story_battle, { 0x08007BF4u }, false, false },
    { "StoryBattleRecordAlt", 0x08007BF6u, 0, 0x4341210Cu, hle_story_battle_alt, { 0x08007BFEu }, false, false },
    { "DialogueSetSubFlags", 0x0804E660u, 8, 0x8FE9B402u, hle_dialogue_sub_flags, { 0x0804E66Au }, false, false },
    { "PaletteEffect_Stop", 0x08002546u, 0, 0x210C4A32u, hle_palfx_stop, { 0x08002552u }, false, false },
    { "ScreenFadeStopChannel", 0x08005BB4u, 0, 0x4D1EB520u, hle_fade_stop, { 0x08005BDCu }, false, false },
    { "ScreenFadeStartCh0", 0x08005AFCu, 0, 0xE0002300u, hle_fade_start0, { 0x08005B4Cu }, false, false },
};
const int hle_n_scene_flow = (int) (sizeof hle_defs_scene_flow / sizeof hle_defs_scene_flow[0]);

/* --hle-fuzz: the real warp buffer ([sl+0x14]) and scene state ([sl+0x40]),
 * their read fields randomised; the dialogue in FUZZ_SCRATCH */
void hle_fuzz_scene_flow(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    if (!strncmp(n, "SceneWarp", 9)) {
        uint32_t warp = emu_read32(emu, sl + 0x14);
        if (ew(warp + 0x10u, 1, 1)) emu_write8(emu, warp + 0x10, (uint8_t) (frand() % 2 ? 0 : frand()));
        c->r[1] = frand() % 4 ? frand() % 16 : frand();
    } else if (!strcmp(n, "SceneSavePlayerPos")) {
        uint32_t gs = emu_read32(emu, sl + 0x40);
        if (ew(gs, 0x48, 4) && frand() % 4 == 0) emu_write32(emu, gs + 0x28, FUZZ_SCRATCH + 4 * (frand() % 8));
        for (uint32_t k = 0; k < 0x60; k += 4) emu_write32(emu, FUZZ_SCRATCH + k, frand());
    } else if (!strncmp(n, "StoryBattle", 11)) {
        c->r[0] = frand() % 4 ? frand() % 64 : frand();
    } else if (!strcmp(n, "PaletteEffect_Stop")) {
        c->r[0] = frand() % 8 ? frand() % 22 : frand();
    } else if (!strncmp(n, "ScreenFade", 10)) {
        for (uint32_t k = 0; k < 0x40; k += 4) emu_write32(emu, FADE_CH + k, frand());
        c->r[0] = !strcmp(n, "ScreenFadeStopChannel") ? (frand() % 8 ? (frand() % 2) * 0x20u : frand())
                : frand() % 8 ? frand() % 0x20 : frand() % 2 ? 0xFF : frand();
        c->r[1] = frand() % 4 ? frand() % 0x100 : frand() % 2 ? 0xFF : frand();
    } else if (!strcmp(n, "DialogueSetSubFlags")) {
        emu_write16(emu, FUZZ_SCRATCH + 0x3E, (uint16_t) frand());
        c->r[5] = FUZZ_SCRATCH;
        c->r[0] = frand() % 2 ? 1u << (frand() % 16) : frand();
    }
}
