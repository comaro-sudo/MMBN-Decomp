/* HLE hooks: actor status and damage (batch N11, C3-B3b): HP subtraction, the
 * CanMove tests, panel direction, the invisibility timer and the damage
 * lookups. One area of the hook table, joined in registry.c; the shared helpers
 * and the HleDef row format are in hle_util.h. The C is
 * decomp/src/modern/core_actor_status_rom.c, core_damage_rom.c,
 * core_side_tick_rom.c (the side record) and, for the status words,
 * core_status_effects_rom.c.
 *
 * The actor is in r5; its status struct ("coll") is at actor+0x54. All the
 * functions are at the same addresses in Red Sun and Blue Moon except
 * SideRecordSubHp28 (code_02, +4). */
#include "hle_util.h"

#define ACTOR_LEN 0x60u
#define COLL_LEN 0x78u

#define C_STATUS 0x64u

#define PANEL_GRID 0x0203AC70u
#define PANEL_GRID_SIZE 0x500u
#define SIDE_RECORDS 0x020374B0u

static uint8_t* ewram(Emu* emu) { return ram_ptr(emu, 0x02000000u, 0x40000u); }

static bool in_ewram(uint32_t a, uint32_t len) {
    return a >= 0x02000000u && a - 0x02000000u <= 0x40000u - len && !(a & 3u);
}

/* The actor's status struct, or 0 to decline: both aligned EWRAM, not overlapping. */
static uint32_t coll_of(Emu* emu, uint32_t actor) {
    if (!in_ewram(actor, ACTOR_LEN)) return 0;
    uint32_t coll = emu_read32(emu, actor + 0x54);
    if (!in_ewram(coll, COLL_LEN)) return 0;
    if (coll < actor + ACTOR_LEN && actor < coll + COLL_LEN) return 0;
    return coll;
}

/* --hle-mutate: flip one bit of a byte the function is about */
static void flip(Emu* emu, uint32_t addr) { emu_write8(emu, addr, (uint8_t) (emu_read8(emu, addr) ^ 1u)); }

/* The target of the Thumb `bl` at site. */
static uint32_t bl_dest(Emu* emu, uint32_t site) {
    uint32_t off = ((emu_read16(emu, site) & 0x7FFu) << 12) | ((emu_read16(emu, site + 2) & 0x7FFu) << 1);
    if (off & 0x400000u) off |= 0xFF800000u;
    return site + 4 + off;
}

/* Cycles charged: --hle probe median for InvisStep (the corpus reaches it);
 * estimates from the instruction counts for the rest. */
#define CYC_SIDE_SUB 30
#define CYC_SUB_HP 70
#define CYC_CAN_MOVE_BLOCKED 25
#define CYC_CAN_MOVE_PANEL 75
#define CYC_DIRECTION 12
#define CYC_INVIS_STEP 63
#define CYC_INVIS_HIT 22
#define CYC_HIDE 45
#define CYC_SHOW 35
#define CYC_WEAKNESS 20
#define CYC_SCALE_PLAIN 25
#define CYC_PANEL_BONUS 75

/* ---- HP ---- */

/* 0x08022D68 (BM +4) SideRecordSubHp28(r0 = side, r1 = amount): push {lr},
 * {r1}; bl 0x08022D8A (r0 = record of the side); record+0x28 = max(it - r1, 0).
 * r0 = the result, r1 = the amount, r2 = the record, lr = the bl's return;
 * flags of the subs, or N = 0, Z = 1 after movs r0, #0. */
#define SUB_HP_BL_SITE 0x0800ABA8u  /* BattleMegaManSubHP's bl: the ROM's own address of 22D68 */

/* false to decline: a side whose record's HP halfword is outside EWRAM. Any
 * side and any amount otherwise (cprep13 B1: RomGbaSideRecordSubHp28Ex takes
 * the full word and compares signed, as the asm does). */
static bool side_ok(uint32_t side, uint32_t amount) {
    (void) amount;
    uint32_t hp = SIDE_RECORDS + side * 0x1B0u + 0x28u;
    return hp >= 0x02000000u && hp <= 0x02040000u - 2u;
}

static void side_sub(Emu* emu, EmuCpu* c, uint32_t side, uint32_t amount, uint32_t sp, uint32_t ret) {
    uint32_t rec = SIDE_RECORDS + side * 0x1B0u;
    uint32_t old = emu_read16(emu, rec + 0x28) & 0xFFFFu;
    const uint32_t w[2] = { amount, ret };
    push_words(emu, sp, w, 2);
    (void) RomGbaSideRecordSubHp28Ex(ewram(emu), side, amount, NULL);
    bool ge = (int32_t) old >= (int32_t) amount;
    c->r[0] = ge ? old - amount : 0;
    c->r[1] = amount;
    c->r[2] = rec;
    c->r[14] = (bl_dest(emu, SUB_HP_BL_SITE) + 9) | 1u;  /* 22D68's bl 0x08022D8A */
    c->cpsr = flags_cmp(c->cpsr, old, amount);
    if (!ge) c->cpsr = nz(c->cpsr, 0);
}

static int hle_side_sub_hp(Emu* emu, EmuCpu* c, void* user) {
    uint32_t side = c->r[0], amount = c->r[1], ret = c->r[14];
    if (!side_ok(side, amount)) return -1;
    side_sub(emu, c, side, amount, c->r[13], ret);
    if (MUTATE(user)) flip(emu, SIDE_RECORDS + side * 0x1B0u + 0x28);
    c->r[15] = ret;
    return CYC_SIDE_SUB;
}

/* 0x0800AB9E BattleMegaManSubHP(r0 = amount): push {lr}, {r0}; the side record
 * loses amount << 7; then actor+0x24 = max(it - amount, 0). r0 = amount, r1 =
 * the new HP (not truncated), r2 and lr from 22D68; flags of the last subs. */
static int hle_sub_hp(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], amount = c->r[0], ret = c->r[14], sp = c->r[13];
    if (!in_ewram(actor, ACTOR_LEN)) return -1;
    uint32_t side = emu_read8(emu, actor + 0x16) & 0xFFu, shifted = amount << 7;
    if (!side_ok(side, shifted)) return -1;
    uint32_t rec = SIDE_RECORDS + side * 0x1B0u;
    if (rec < actor + ACTOR_LEN && actor < rec + 0x1B0u) return -1;
    const uint32_t w[2] = { amount, ret };
    push_words(emu, sp, w, 2);
    side_sub(emu, c, side, shifted, sp - 8, 0x0800ABADu);
    uint16_t hp = (uint16_t) emu_read16(emu, actor + 0x24);
    s16 left = RomBattleSubHpClamped((s16) hp, (s32) amount);
    emu_write16(emu, actor + 0x24, (uint16_t) left);
    bool ge = (int32_t) hp >= (int32_t) amount;
    c->r[0] = amount;
    c->r[1] = ge ? hp - amount : 0;
    c->cpsr = flags_cmp(c->cpsr, hp, amount);
    if (!ge) c->cpsr = nz(c->cpsr, 0);
    if (MUTATE(user)) flip(emu, actor + 0x24);
    c->r[15] = ret;
    return CYC_SUB_HP;
}

/* ---- can the actor act on its panel ---- */

/* 0x0800AD2A / AD54 / AD7E: push {r4, lr}; bl StatusGetBits; a status bit of the
 * mask blocks (r0 = 0, r1 = the mask). Else bl 0x08009ABC for the actor's panel
 * (actor+0x12, +0x13): panel type 0x0A blocks unless status bit 0x20 is set.
 * A panel outside the field is declined: the asm would read address 0. */
static int can_move(Emu* emu, EmuCpu* c, void* user, uint32_t mask, uint32_t base) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor), sp = c->r[13], ret = c->r[14];
    if (!coll) return -1;
    uint32_t status = RomStatusGetBits(ewram(emu), actor);
    const uint32_t w[2] = { c->r[4], ret };
    if (status & mask) {
        push_words(emu, sp, w, 2);
        c->r[0] = RomBattleCanMove(status, mask, 0, 0);
        c->r[1] = mask;
        c->r[14] = base + 7;  /* the bl to StatusGetBits */
        c->cpsr = set_cv(nz(c->cpsr, 0), 0, 0);  /* C, V of adds r4, r0, #0 */
    } else {
        uint32_t col = emu_read8(emu, actor + 0x12) & 0xFFu, row = emu_read8(emu, actor + 0x13) & 0xFFu;
        struct RomPanelGridCell* grid = (struct RomPanelGridCell*) (void*) ram_ptr(emu, PANEL_GRID, PANEL_GRID_SIZE);
        struct RomPanelGridCell* cell = grid ? RomPanelGridGetPtr(grid, (s32) col, (s32) row) : NULL;
        if (!cell) return -1;
        uint32_t at = PANEL_GRID + (uint32_t) ((uint8_t*) cell - (uint8_t*) grid);
        uint32_t type = emu_read8(emu, at) & 0xFFu;
        push_words(emu, sp, w, 2);
        const uint32_t inner = base + 0x17;  /* the bl to PanelGetPtrCall */
        push_words(emu, sp - 8, &inner, 1);
        uint32_t r = RomBattleCanMove(status, mask, type == 0x0Au, (status & 0x20u) != 0);
        c->r[0] = r;
        c->r[1] = type == 0x0Au ? 0x20u : type;
        c->r[2] = 0x0800A3D9u;
        c->r[3] = row - 1;
        c->r[14] = 0x08009AC4u;
        c->cpsr = nz(flags_cmp(c->cpsr, type, 0x0A), r);
    }
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[15] = ret;
    return (status & mask) ? CYC_CAN_MOVE_BLOCKED : CYC_CAN_MOVE_PANEL;
}
static int hle_can_move(Emu* e, EmuCpu* c, void* u) { return can_move(e, c, u, 0x00005040u, 0x0800AD2Au); }
static int hle_can_move_kin(Emu* e, EmuCpu* c, void* u) { return can_move(e, c, u, 0x00001040u, 0x0800AD54u); }
static int hle_can_move_third(Emu* e, EmuCpu* c, void* u) { return can_move(e, c, u, 0x00105040u, 0x0800AD7Eu); }

/* ---- panel direction ---- */

/* 0x0800AF90 (r0, r1 = a point, r2, r3 = another): r0 = 0 same, 1..4 by the
 * first coordinate that differs. r1 = r1 - r3 only if r0 == r2. C and V of the
 * last subs, N and Z of the movs. Any values: the C compares, as the asm does
 * (cprep13 B2). */
static int hle_direction(Emu* emu, EmuCpu* c, void* user) {
    (void) emu;
    uint32_t a = c->r[0], b = c->r[1], x = c->r[2], y = c->r[3];
    u32 r = RomBattlePanelDirection((s32) a, (s32) b, (s32) x, (s32) y);
    if (a == x) {
        c->r[1] = b - y;
        c->cpsr = flags_cmp(c->cpsr, b, y);
    } else {
        c->cpsr = flags_cmp(c->cpsr, a, x);
    }
    c->r[0] = MUTATE(user) ? r ^ 1 : r;
    c->cpsr = nz(c->cpsr, r);
    c->r[15] = c->r[14];
    return CYC_DIRECTION;
}

/* ---- invisibility timer (coll+0x1A, status bit 4) ---- */

/* 0x0800C0DA: push {r4, lr}; a timer of 0xFFFF stays; else it counts down. The
 * step that reaches 0 plays SFX 0xB0 through PlaySoundEffect: declined. r0 = 4,
 * r1 = coll, r2 = the status word; N and Z of the bit write, C and V of the
 * subs (or of the cmp with 0xFFFF). */
static int hle_invis_step(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor), ret = c->r[14];
    if (!coll) return -1;
    uint32_t t = emu_read16(emu, coll + 0x1A) & 0xFFFFu;
    if (t == 1) return -1;
    u16* timer = (u16*) (void*) ram_ptr(emu, coll + 0x1A, 2);
    u32* status = (u32*) (void*) ram_ptr(emu, coll + C_STATUS, 4);
    bool clear = t == 0 || (*status & 0x00400000u);
    const uint32_t w[2] = { c->r[4], ret };
    push_words(emu, c->r[13], w, 2);
    RomBattleActorInvisStep(timer, status, 0x00400000u);
    if (MUTATE(user)) flip(emu, coll + 0x1A);
    c->r[0] = 4;
    c->r[1] = coll;
    c->r[2] = *status;
    c->cpsr = nz(c->cpsr, *status);
    c->cpsr = t == 0xFFFFu ? set_cv(c->cpsr, 1, 0) : set_cv(c->cpsr, t != 0, 0);
    c->r[14] = clear ? 0x0800C10Fu : 0x0800C107u;
    c->r[15] = ret;
    return CYC_INVIS_STEP;
}

/* 0x0800C110: push {lr}; a running timer is cleared if coll+0x54 is not 0.
 * r3 = coll, r1 = the timer; r0 = 0 (or coll+0x54 = 0) once it was read. */
static int hle_invis_on_hit(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor), ret = c->r[14];
    if (!coll) return -1;
    u16* timer = (u16*) (void*) ram_ptr(emu, coll + 0x1A, 2);
    uint32_t t = *timer, hits = emu_read32(emu, coll + 0x54);
    push_words(emu, c->r[13], &ret, 1);
    RomBattleActorInvisOnHit(timer, hits);
    if (MUTATE(user)) flip(emu, coll + 0x1A);
    c->r[1] = t;
    c->r[3] = coll;
    if (t) c->r[0] = 0;
    c->cpsr = nz(c->cpsr, 0);
    c->r[15] = ret;
    return CYC_INVIS_HIT;
}

/* 0x0800C126 (r0 = frames): push {lr}; timer = r0, status bit 4 set, actor byte
 * 0 loses bit 2. r0 = that byte, r1 = 2, r2 = the status word. */
static int hle_hide(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor), ret = c->r[14];
    if (!coll) return -1;
    push_words(emu, c->r[13], &ret, 1);
    RomBattleActorHide((u16*) (void*) ram_ptr(emu, coll + 0x1A, 2), (u32*) (void*) ram_ptr(emu, coll + C_STATUS, 4),
                       ram_ptr(emu, actor, 1), (u16) c->r[0]);
    if (MUTATE(user)) flip(emu, coll + 0x1A);
    c->r[0] = emu_read8(emu, actor) & 0xFFu;
    c->r[1] = 2;
    c->r[2] = emu_read32(emu, coll + C_STATUS);
    c->cpsr = nz(c->cpsr, c->r[0]);
    c->r[14] = 0x0800C133u;
    c->r[15] = ret;
    return CYC_HIDE;
}

/* 0x0800C13C: push {lr}; timer = 0, status bit 4 cleared. r0 = 4, r1 = coll,
 * r2 = the status word. */
static int hle_show(Emu* emu, EmuCpu* c, void* user) {
    uint32_t actor = c->r[5], coll = coll_of(emu, actor), ret = c->r[14];
    if (!coll) return -1;
    push_words(emu, c->r[13], &ret, 1);
    RomBattleActorShow((u16*) (void*) ram_ptr(emu, coll + 0x1A, 2), (u32*) (void*) ram_ptr(emu, coll + C_STATUS, 4));
    if (MUTATE(user)) flip(emu, coll + 0x1A);
    c->r[0] = 4;
    c->r[1] = coll;
    c->r[2] = emu_read32(emu, coll + C_STATUS);
    c->cpsr = nz(c->cpsr, c->r[2]);
    c->r[14] = 0x0800C14Bu;
    c->r[15] = ret;
    return CYC_SHOW;
}

/* ---- damage lookups ---- */

#define WEAKNESS_TABLE 0x08012CA4u

static u8 bus_read8(u32 addr, void* ctx) { return (u8) emu_read8((Emu*) ctx, addr); }

/* 0x08012C94(r0 = defender element, r1 = attacker element): r0 = byte
 * [table + r0 * 5 + r1], r1 = the table, r2 = 5; flags of the adds. Any
 * elements: cprep13 B3's RomGbaElemWeaknessShiftEx reads that byte from the bus,
 * as the asm does. */
static int hle_weakness(Emu* emu, EmuCpu* c, void* user) {
    uint32_t def = c->r[0], atk = c->r[1];
    u32 r = RomGbaElemWeaknessShiftEx(NULL, 0, def, atk, bus_read8, emu);
    c->cpsr = flags_add(c->cpsr, def * 5, atk);
    c->r[0] = MUTATE(user) ? r ^ 1 : r;
    c->r[1] = WEAKNESS_TABLE;
    c->r[2] = 5;
    c->r[15] = c->r[14];
    return CYC_WEAKNESS;
}

#define SCALE_TABLE 0x08012CECu

/* 0x08012CC0(r0 = defender record, r1 = attacker record): push {r6, r7, lr};
 * r0 = 0x10 unless defender+0x0B and attacker+5 & 0x7F, else the byte for the
 * emotion of side attacker+3 (bl BN4_EMOTION, the hook of navi_stats.c). */
static int hle_emotion_scale(Emu* emu, EmuCpu* c, void* user) {
    uint32_t def = c->r[0], atk = c->r[1], ret = c->r[14], sp = c->r[13];
    if (!ram_ptr(emu, def, 0x0C) || !ram_ptr(emu, atk, 6)) return -1;
    uint32_t counter = emu_read8(emu, def + 0x0B) & 0xFFu, chip = emu_read8(emu, atk + 5) & 0xFFu;
    uint32_t side = emu_read8(emu, atk + 3) & 0xFFu;
    bool look = counter && (chip & 0x7Fu);
    if (look && side >= 2u) return -1;
    const uint32_t w[3] = { c->r[6], c->r[7], ret };
    push_words(emu, sp, w, 3);
    const uint32_t cpsr = set_cv(c->cpsr, 0, 0);  /* C, V of adds r7, r1, #0 */
    u32 r;
    if (look) {
        EmuCpu in = *c;
        in.r[0] = side, in.r[1] = chip, in.r[2] = counter, in.r[6] = def, in.r[7] = atk;
        in.r[13] = sp - 12, in.r[14] = 0x08012CDDu;
        in.cpsr = cpsr;
        if (hle_battle_emotion(emu, &in, NULL) < 0) return -1;
        uint32_t emotion = in.r[0];
        r = RomEmotionDamageScaleQ4((u8) counter, (u8) chip, emotion);
        c->r[1] = SCALE_TABLE;
        c->r[2] = in.r[2], c->r[3] = in.r[3];
        c->r[14] = in.r[14];
        c->cpsr = in.cpsr;
    } else {
        r = RomEmotionDamageScaleQ4((u8) counter, (u8) chip, 0);
        c->r[2] = counter;
        if (counter) c->r[1] = 0, c->r[2] = chip;
        c->cpsr = nz(cpsr, r);
    }
    c->r[0] = MUTATE(user) ? r ^ 1 : r;
    c->r[15] = ret;
    return look ? CYC_SCALE_PLAIN + 130 : CYC_SCALE_PLAIN;
}

/* 0x08012CF2(r0 = defender, r1 = attack): push {r4, lr}; the type of the panel
 * at defender+8, +9 (bl 0x08009ABC): element 1 on type 6 or element 3 on type 7
 * gives the halfword attack+0x1E, else 0. A panel outside the field or an odd
 * record is declined. */
static int hle_panel_bonus(Emu* emu, EmuCpu* c, void* user) {
    uint32_t def = c->r[0], atk = c->r[1], ret = c->r[14], sp = c->r[13];
    if (!ram_ptr(emu, def, 0x0A) || !ram_ptr(emu, atk, 0x20) || (atk & 1u)) return -1;
    uint32_t col = emu_read8(emu, def + 8) & 0xFFu, row = emu_read8(emu, def + 9) & 0xFFu;
    struct RomPanelGridCell* grid = (struct RomPanelGridCell*) (void*) ram_ptr(emu, PANEL_GRID, PANEL_GRID_SIZE);
    struct RomPanelGridCell* cell = grid ? RomPanelGridGetPtr(grid, (s32) col, (s32) row) : NULL;
    if (!cell) return -1;
    const uint32_t w[2] = { c->r[4], ret };
    push_words(emu, sp, w, 2);
    const uint32_t inner = 0x08012CFFu;  /* the bl to PanelGetPtrCall */
    push_words(emu, sp - 8, &inner, 1);
    uint32_t type = emu_read8(emu, PANEL_GRID + (uint32_t) ((uint8_t*) cell - (uint8_t*) grid)) & 0xFFu;
    uint32_t elem = emu_read8(emu, atk + 2) & 0xFFu;
    u16 r = RomPanelElemBonusDamage((u8) type, (u8) elem, (u16) emu_read16(emu, atk + 0x1E));
    if (elem == 1u) c->cpsr = flags_cmp(c->cpsr, type, 6);
    else if (elem == 3u) c->cpsr = flags_cmp(c->cpsr, type, 7);
    else c->cpsr = flags_cmp(c->cpsr, elem, 3);
    if (!((elem == 1u && type == 6u) || (elem == 3u && type == 7u))) c->cpsr = nz(c->cpsr, 0);
    c->r[0] = MUTATE(user) ? r ^ 1u : r;
    c->r[1] = elem;
    c->r[2] = 0x0800A3D9u;
    c->r[3] = row - 1;
    c->r[14] = 0x08009AC4u;
    c->r[15] = ret;
    return CYC_PANEL_BONUS;
}

const HleDef hle_defs_actor_status[] = {
    { "SideRecordSubHp28", 0x08022D68u, 4, 0xB402B500u, hle_side_sub_hp, { 0x08022D7Eu }, false, false },
    { "BattleMegaManSubHP", 0x0800AB9Eu, 0, 0xB401B500u, hle_sub_hp, { 0x0800ABB8u }, false, false },
    { "BattleCanMove", 0x0800AD2Au, 0, 0xF008B510u, hle_can_move, { 0x0800AD4Eu, 0x0800AD52u }, false, false },
    { "BattleCanMoveKin", 0x0800AD54u, 0, 0xF008B510u, hle_can_move_kin, { 0x0800AD78u, 0x0800AD7Cu }, false, false },
    { "BattleCanMoveThird", 0x0800AD7Eu, 0, 0xF008B510u, hle_can_move_third, { 0x0800ADA2u, 0x0800ADA6u }, false, false },
    { "BattlePanelDirection", 0x0800AF90u, 0, 0xDC0B1A80u, hle_direction,
      { 0x0800AF9Eu, 0x0800AFA2u, 0x0800AFA6u, 0x0800AFAAu, 0x0800AFAEu }, false, false },
    { "BattleInvisStep", 0x0800C0DAu, 0, 0x6D6CB510u, hle_invis_step, { 0x0800C10Eu }, false, true },
    { "BattleInvisOnHit", 0x0800C110u, 0, 0x6D6BB500u, hle_invis_on_hit, { 0x0800C124u }, false, false },
    { "BattleHide", 0x0800C126u, 0, 0x6D69B500u, hle_hide, { 0x0800C13Au }, false, false },
    { "BattleShow", 0x0800C13Cu, 0, 0x6D69B500u, hle_show, { 0x0800C14Au }, false, false },
    { "ElemWeaknessShift", 0x08012C94u, 0, 0x43502205u, hle_weakness, { 0x08012C9Eu }, false, false },
    { "EmotionDamageScale", 0x08012CC0u, 0, 0x1C06B5C0u, hle_emotion_scale, { 0x08012CE0u, 0x08012CE4u }, false, false },
    { "PanelElemBonusDamage", 0x08012CF2u, 0, 0x1C0CB510u, hle_panel_bonus,
      { 0x08012D0Cu, 0x08012D18u, 0x08012D1Cu }, false, false },
};
const int hle_n_actor_status = (int) (sizeof hle_defs_actor_status / sizeof hle_defs_actor_status[0]);

/* --hle-fuzz: an actor, its status struct and two damage records in 0x02024400..0x020247FF */
#define N11_SCRATCH 0x02024400u

void hle_fuzz_actor_status(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    (void) sl;
    const uint32_t actor = N11_SCRATCH, coll = N11_SCRATCH + 0x100, rec_a = N11_SCRATCH + 0x200, rec_b = N11_SCRATCH + 0x280;
    for (uint32_t k = 0; k < 0x400; k += 4) emu_write32(emu, N11_SCRATCH + k, frand());
    emu_write32(emu, actor + 0x54, coll);
    uint32_t col = frand() % 16 ? 1 + frand() % 6 : frand() % 9;
    uint32_t row = frand() % 16 ? 1 + frand() % 3 : frand() % 6;
    uint32_t type = frand() % 2 ? (frand() % 3 ? 0x0A : 6 + frand() % 2) : frand() % 14;
    emu_write8(emu, actor + 0x12, (uint8_t) col);
    emu_write8(emu, actor + 0x13, (uint8_t) row);
    emu_write8(emu, rec_a + 8, (uint8_t) col);
    emu_write8(emu, rec_a + 9, (uint8_t) row);
    emu_write8(emu, PANEL_GRID + (((row < 5 ? row : 0) << 3) + (col < 8 ? col : 0)) * 0x20, (uint8_t) type);
    uint32_t status = frand();
    if (frand() % 3) status &= ~0x00505040u;
    if (frand() % 4 == 0) status |= 1u << (frand() % 2 ? 6 : frand() % 2 ? 12 : frand() % 2 ? 14 : 20);
    if (frand() % 3 == 0) status |= 0x00400000u;
    emu_write32(emu, coll + C_STATUS, status);
    static const uint16_t timers[5] = { 0, 1, 2, 0xFFFF, 0x100 };
    emu_write16(emu, coll + 0x1A, frand() % 4 ? timers[frand() % 5] : (uint16_t) frand());
    if (frand() % 3 == 0) emu_write32(emu, coll + 0x54, 0);
    c->r[5] = actor;

    uint32_t side = frand() % 4 ? frand() % 2 : 2 + frand() % 2;  /* sides 2, 3: accepted since cprep13 */
    if (!strcmp(n, "SideRecordSubHp28") || !strcmp(n, "BattleMegaManSubHP")) {
        emu_write8(emu, actor + 0x16, (uint8_t) side);
        for (uint32_t s = 0; s < 2; ++s)
            emu_write16(emu, SIDE_RECORDS + s * 0x1B0u + 0x28u, (uint16_t) (frand() % 2 ? frand() : frand() % 0x200));
        emu_write16(emu, actor + 0x24, (uint16_t) (frand() % 2 ? frand() : frand() % 0x200));
        uint32_t amount = frand() % 4 ? frand() % 0x200 : frand() % 4 ? fsmall(0x20000) : frand();
        if (n[0] == 'S') c->r[0] = side, c->r[1] = amount;
        else c->r[0] = amount;
    } else if (!strcmp(n, "BattlePanelDirection")) {
        for (int r = 0; r < 4; ++r) c->r[r] = frand() % 4 ? fsmall(3) : frand();  /* overflowing differences too */
    } else if (!strcmp(n, "ElemWeaknessShift")) {
        c->r[0] = frand() % 4 ? frand() % 5 : frand() % 0x200;  /* past the table: read from the bus */
        c->r[1] = frand() % 4 ? frand() % 5 : frand() % 0x200;
    } else if (!strcmp(n, "EmotionDamageScale")) {
        c->r[0] = rec_a, c->r[1] = rec_b;
        uint32_t s = side < 2 ? side : 0;
        emu_write8(emu, rec_a + 0x0B, frand() % 4 ? 1 + frand() % 0xFF : 0);
        emu_write8(emu, rec_b + 5, frand() % 4 ? frand() & 0xFF : frand() % 2 ? 0x80 : 0);
        emu_write8(emu, rec_b + 3, (uint8_t) side);
        static const uint8_t moods[6] = { 0, 1, 0x40, 0x41, 0xFF, 0x80 };
        emu_write8(emu, 0x0203BEC0u + s * 0x40u, frand() % 2 ? moods[frand() % 6] : frand() & 0xFF);
        emu_write8(emu, 0x0203BEC0u + s * 0x40u + 0x24u, frand() % 4 ? 0 : frand() % 2 ? 0x0F : frand() & 0xFF);
        emu_write16(emu, RomBattleAiAddrOfSide((u8) s) + 0x2Eu, frand() % 4 ? 0 : (uint16_t) frand());
    } else if (!strcmp(n, "PanelElemBonusDamage")) {
        c->r[0] = rec_a, c->r[1] = rec_b;
        emu_write8(emu, rec_b + 2, (uint8_t) (frand() % 2 ? (frand() % 2 ? 1 : 3) : frand() % 6));
    } else if (!strcmp(n, "BattleHide") && frand() % 2) {
        c->r[0] = frand() % 0x200;
    }
}
