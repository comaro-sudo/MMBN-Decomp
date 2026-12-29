/*
 * ROM-traced virus and object helpers, part 1 (code_07, cprep103).
 * EWRAM-only C with explicit callback structs for every composite call.
 */
#include "core_ewram_rom.h"

#define ROM_BASE 0x08000000u

static int rom_ok(u32 addr, u32 len, u32 romSize) {
    return addr >= ROM_BASE && len <= romSize && addr - ROM_BASE <= romSize - len;
}

static u32 rom_r8(const u8 *rom, u32 a) { return rom[a - ROM_BASE]; }
static u32 rom_r16(const u8 *rom, u32 a) { return rom_r8(rom, a) | (rom_r8(rom, a + 1u) << 8); }
static u32 rom_r32(const u8 *rom, u32 a) { return rom_r16(rom, a) | (rom_r16(rom, a + 2u) << 16); }

/* RS 0x080B1B26 / BM 0x080B1B32 (asm/code_07.s:3322)
 * Subtracts [actorAddr+0x48] from [actorAddr+0x3C]. If ([+0x3C] >> 16) < u16[+0x20], returns 0;
 * else adds 0x800 to [+0x48] and returns 1. */
u32 RomGbaObjWaveCrossStep(u8 *ewram, u32 actorAddr) {
    u32 z, vel;
    if (!ewram || !ew_ok(actorAddr, 0x4Cu, 4u)) return 0u;
    z = ew_r32(ewram, actorAddr + 0x3Cu);
    vel = ew_r32(ewram, actorAddr + 0x48u);
    z -= vel;
    ew_w32(ewram, actorAddr + 0x3Cu, z);
    if ((z >> 16) < ew_r16(ewram, actorAddr + 0x20u)) return 0u;
    ew_w32(ewram, actorAddr + 0x48u, vel + 0x800u);
    return 1u;
}

/* RS 0x080B283C / BM 0x080B2848 (asm/code_07.s:5233)
 * Adds 0xD to u16 [actorAddr+0x36]. */
void RomGbaObjPhaseStep(u8 *ewram, u32 actorAddr) {
    if (!ewram || !ew_ok(actorAddr + 0x36u, 2u, 2u)) return;
    ew_w16(ewram, actorAddr + 0x36u, ew_r16(ewram, actorAddr + 0x36u) + 0xDu);
}

/* RS 0x080B284A / BM 0x080B2856 (asm/code_07.s:5248)
 * Checks partId against [[actorAddr+0x4C]+7]:
 * - Match: if [+6]!=0, subtracts 4, plays SFX 0x1AA, calls sub_080B2890([actorAddr+6]).
 * - Mismatch: if [+9]==0, plays SFX 0x1AB and 0x166, calls sub_080B2890([actorAddr+6]+4). */
void RomGbaBossShieldHitCb(u8 *ewram, u32 partId, u32 actorAddr,
                           const struct RomGbaBossShieldHitCalls *calls, void *ctx) {
    u32 ext;
    if (!ewram || !calls || !calls->playSfx || !calls->spawnSpark) return;
    if (!ew_ok(actorAddr + 0x4Cu, 4u, 4u) || !ew_ok(actorAddr + 6u, 1u, 1u)) return;
    ext = ew_r32(ewram, actorAddr + 0x4Cu);
    if (!ew_ok(ext + 6u, 4u, 1u)) return;
    if (partId == ew_r8(ewram, ext + 7u)) {
        u32 hits = ew_r8(ewram, ext + 6u);
        if (hits != 0u) {
            ew_w8(ewram, ext + 6u, (hits - 4u) & 0xFFu);
            calls->playSfx(ctx, 0x1AAu);
            calls->spawnSpark(ctx, actorAddr, ew_r8(ewram, actorAddr + 6u));
        }
    } else {
        if (ew_r8(ewram, ext + 9u) == 0u) {
            calls->playSfx(ctx, 0x1ABu);
            calls->playSfx(ctx, 0x166u);
            calls->spawnSpark(ctx, actorAddr, ew_r8(ewram, actorAddr + 6u) + 4u);
        }
    }
}

/* RS 0x080B2890 / BM 0x080B289C (asm/code_07.s:5284)
 * Spawns ObjectKind5(0x2A) at actor position + signed 16.16 offsets from tableAddr[kind].
 * RS tableAddr = 0x080B28C0, BM = 0x080B28CC. */
void RomGbaBossShieldSparkCb(const u8 *ewram, const u8 *rom, u32 romSize,
                             u32 kind, u32 actorAddr, u32 tableAddr,
                             const struct RomGbaBossShieldSparkCalls *calls, void *ctx) {
    u32 entry, x, y, z, param4;
    if (!ewram || !rom || !calls || !calls->spawnKind5) return;
    if (!ew_ok(actorAddr + 0x34u, 0xCu, 4u)) return;
    entry = tableAddr + (kind << 3);
    if (!rom_ok(entry, 8u, romSize)) return;
    x = ew_r32(ewram, actorAddr + 0x34u) + (rom_r16(rom, entry) << 16);
    y = ew_r32(ewram, actorAddr + 0x38u) + (rom_r16(rom, entry + 2u) << 16);
    z = ew_r32(ewram, actorAddr + 0x3Cu) + (rom_r16(rom, entry + 4u) << 16);
    param4 = rom_r16(rom, entry + 6u);
    calls->spawnKind5(ctx, 0x2Au, x, y, z, param4);
}

/* RS 0x080B2AD6 / BM 0x080B2AE2 (asm/code_07.s:5577)
 * If [[actorAddr+0x4C]+5] == 0 returns 0; else decrements u16[actorAddr+0x22], on underflow (< 0)
 * sets u16[actorAddr+0xA]=0x14, [[+0x4C]+7]=3, calls sub_080B2B16(3), and returns 1. */
u32 RomGbaBossShieldExpireCb(u8 *ewram, u32 actorAddr,
                             const struct RomGbaBossShieldExpireCalls *calls, void *ctx) {
    u32 ext;
    s32 t;
    if (!ewram || !calls || !calls->spawnMenuSprite) return 0u;
    if (!ew_ok(actorAddr, 0x50u, 4u)) return 0u;
    ext = ew_r32(ewram, actorAddr + 0x4Cu);
    if (!ew_ok(ext + 5u, 3u, 1u)) return 0u;
    if (ew_r8(ewram, ext + 5u) == 0u) return 0u;
    t = (s32)ew_r16(ewram, actorAddr + 0x22u) - 1;
    ew_w16(ewram, actorAddr + 0x22u, (u32)t);
    if (t < 0) {
        ew_w16(ewram, actorAddr + 0xAu, 0x14u);
        ew_w8(ewram, ew_r32(ewram, actorAddr + 0x4Cu) + 7u, 3u);
        calls->spawnMenuSprite(ctx, 3u);
    }
    return 1u;
}

/* RS 0x080B2DE2 / BM 0x080B2DEE (asm/code_07.s:6048)
 * Adds [stateAddr+2] + [stateAddr+3], stores low nibble in [stateAddr+2],
 * and calls sub_080B2E0E(x, y, z, r0) once per 0x10 of carry. */
void RomGbaPanelBitsEmitCb(u8 *ewram, u32 r0, u32 actorAddr, u32 stateAddr,
                           const struct RomGbaPanelBitsEmitCalls *calls, void *ctx) {
    u32 sum, carry;
    if (!ewram || !calls || !calls->emitParticle) return;
    if (!ew_ok(actorAddr + 0x34u, 0xCu, 4u) || !ew_ok(stateAddr + 2u, 2u, 1u)) return;
    sum = ew_r8(ewram, stateAddr + 2u) + ew_r8(ewram, stateAddr + 3u);
    ew_w8(ewram, stateAddr + 2u, sum & 0xFu);
    carry = sum & 0xF0u;
    while (carry != 0u) {
        calls->emitParticle(ctx, ew_r32(ewram, actorAddr + 0x34u),
                            ew_r32(ewram, actorAddr + 0x38u),
                            ew_r32(ewram, actorAddr + 0x3Cu), r0);
        carry -= 0x10u;
    }
}

/* RS 0x080B2E32 / BM 0x080B2E3E (asm/code_07.s:6099)
 * Runs handler handlerTableAddr[[entry+2]] for each of 0x60 active 0x20-byte entries at 0x0200F980.
 * RS handlerTableAddr = 0x080B2E60, BM = 0x080B2E6C. Returns active count. */
u32 RomGbaParticleListRunCb(const u8 *ewram, const u8 *rom, u32 romSize,
                            u32 handlerTableAddr,
                            const struct RomGbaParticleListRunCalls *calls, void *ctx) {
    u32 cur = 0x0200F980u, i, count = 0u;
    if (!ewram || !rom || !calls || !calls->indirectHandler) return 0u;
    for (i = 0u; i < 0x60u; i++, cur += 0x20u) {
        if (ew_r8(ewram, cur) != 0u) {
            u32 off = ew_r8(ewram, cur + 2u);
            u32 target = rom_ok(handlerTableAddr + off, 4u, romSize) ? rom_r32(rom, handlerTableAddr + off) : 0u;
            count++;
            calls->indirectHandler(ctx, target, cur);
        }
    }
    return count;
}

/* RS 0x080B3016 / BM 0x080B3022 (asm/code_07.s:6379)
 * Projects [actorAddr+4] via WorldToScreen_Iso (0x080035E0); if visible (r2 != 0),
 * queues one OAM entry via 0x08025C84 with tile 0x200 + ([actorAddr+0x1C] << 1). */
void RomGbaObjShadowSpriteDrawCb(const u8 *ewram, u32 actorAddr,
                                 const struct RomGbaObjShadowSpriteDrawCalls *calls, void *ctx) {
    u32 sx = 0u, sy = 0u, vis = 0u;
    if (!ewram || !calls || !calls->worldToScreenIso || !calls->oamQueue) return;
    if (!ew_ok(actorAddr + 0x1Cu, 1u, 1u)) return;
    calls->worldToScreenIso(ctx, actorAddr + 4u, &sx, &sy, &vis);
    if (vis != 0u) {
        u32 x = sx - 4u;
        u32 y = sy - 8u;
        u32 attr01 = (((x << 22) >> 6) | ((y << 24) >> 24)) | 0x8000u;
        u32 attr2 = (0xAu << 12) | (0x200u + (ew_r8(ewram, actorAddr + 0x1Cu) << 1));
        calls->oamQueue(ctx, attr01, attr2, 0u, 0u);
    }
}

/* Shared body for:
 * - RS 0x080B550E / BM 0x080B551A (asm/code_07.s:11460, actionFn = 0x080B5794)
 * - RS 0x080B6AB4 / BM 0x080B6AC0 (asm/code_07.s:14393, actionFn = 0x080B6D46)
 * Stores r0/r1 at aiAddr+4/+5, state=8 at actorAddr+9, step=0 at actorAddr+0xA,
 * calls actionFn, then clears [aiAddr] and u16[aiAddr+2]. */
void RomGbaNaviActionBeginCb(u8 *ewram, u32 r0, u32 r1, u32 actorAddr, u32 aiAddr,
                             const struct RomGbaNaviActionBeginCalls *calls, void *ctx) {
    if (!ewram || !calls || !calls->actionFn) return;
    if (!ew_ok(actorAddr + 8u, 4u, 2u) || !ew_ok(aiAddr, 6u, 2u)) return;
    ew_w8(ewram, aiAddr + 4u, r0);
    ew_w8(ewram, aiAddr + 5u, r1);
    ew_w8(ewram, actorAddr + 9u, 8u);
    ew_w16(ewram, actorAddr + 0xAu, 0u);
    calls->actionFn(ctx, actorAddr, aiAddr);
    ew_w8(ewram, aiAddr, 0u);
    ew_w16(ewram, aiAddr + 2u, 0u);
}

/* RS 0x080B6B46 / BM 0x080B6B52 (asm/code_07.s:14467)
 * Calls sub_0800A10E(row, 0x30, 0x0F880080, bufAddr) and returns r0. */
u32 RomGbaPanelListQueryCb(u32 row, u32 bufAddr,
                           const struct RomGbaPanelListQueryCalls *calls, void *ctx) {
    if (!calls || !calls->listPanelsRow) return 0u;
    return calls->listPanelsRow(ctx, row, 0x00000030u, 0x0F880080u, bufAddr);
}

/* RS 0x080B6C90 / BM 0x080B6C9C (asm/code_07.s:14648)
 * Advances X by [+0x40], reads panel pos via 0x0800AB3E, advances Y by [+0x44] (if 0 -> 0x0800AB74),
 * checks crossing via 0x0800AE30 -> 0x0800AB64, else decrements [+7] and ends at [+6] via 0x0800AB74. */
void RomGbaObjSlideStepCb(u8 *ewram, u32 actorAddr,
                          const struct RomGbaObjSlideStepCalls *calls, void *ctx) {
    u32 px = 0u, py = 0u, velY, oldY, newY, cnt;
    if (!ewram || !calls || !calls->panelToPos || !calls->checkCross ||
        !calls->snapToPanel || !calls->endSlide) return;
    if (!ew_ok(actorAddr, 0x48u, 4u)) return;
    ew_w32(ewram, actorAddr + 0x34u, ew_r32(ewram, actorAddr + 0x40u) + ew_r32(ewram, actorAddr + 0x34u));
    calls->panelToPos(ctx, ew_r8(ewram, actorAddr + 0x12u), ew_r8(ewram, actorAddr + 0x13u), &px, &py);
    velY = ew_r32(ewram, actorAddr + 0x44u);
    if (velY == 0u) {
        calls->endSlide(ctx, actorAddr);
        return;
    }
    oldY = ew_r32(ewram, actorAddr + 0x38u);
    newY = velY + oldY;
    ew_w32(ewram, actorAddr + 0x38u, newY);
    if (py != oldY && calls->checkCross(ctx, newY, oldY, py) != 0u) {
        calls->snapToPanel(ctx, actorAddr);
        ew_w8(ewram, actorAddr + 7u, ew_r8(ewram, actorAddr + 5u));
        return;
    }
    cnt = ew_r8(ewram, actorAddr + 7u) - 1u;
    ew_w8(ewram, actorAddr + 7u, cnt);
    if (cnt == ew_r8(ewram, actorAddr + 6u)) {
        calls->endSlide(ctx, actorAddr);
    }
}

/* RS 0x080B6DB4 / BM 0x080B6DC0 (asm/code_07.s:14812)
 * Decrements u16[actorAddr+0x20]; when it reaches 0, spawns effect 0x13 at (x, y, z+0x100000),
 * restores panel from +0x14/+0x15, calls 0x080143CA, 0x0800AB64, 0x08012D9A, sets timer=3, step=8. */
void RomGbaObjJumpLandSmashCb(u8 *ewram, u32 actorAddr,
                              const struct RomGbaObjJumpLandSmashCalls *calls, void *ctx) {
    u32 t, col, row;
    if (!ewram || !calls || !calls->spawnEffect || !calls->unreservePanel ||
        !calls->snapToPanel || !calls->refreshCollision) return;
    if (!ew_ok(actorAddr, 0x40u, 4u)) return;
    t = ew_r16(ewram, actorAddr + 0x20u) - 1u;
    ew_w16(ewram, actorAddr + 0x20u, t);
    if (t != 0u) return;
    calls->spawnEffect(ctx, ew_r32(ewram, actorAddr + 0x34u),
                       ew_r32(ewram, actorAddr + 0x38u),
                       ew_r32(ewram, actorAddr + 0x3Cu) + 0x00100000u, 0x13u);
    col = ew_r8(ewram, actorAddr + 0x14u);
    row = ew_r8(ewram, actorAddr + 0x15u);
    ew_w8(ewram, actorAddr + 0x12u, col);
    ew_w8(ewram, actorAddr + 0x13u, row);
    calls->unreservePanel(ctx, col, row);
    calls->snapToPanel(ctx, actorAddr);
    calls->refreshCollision(ctx, actorAddr);
    ew_w16(ewram, actorAddr + 0x20u, 3u);
    ew_w16(ewram, actorAddr + 0xAu, 8u);
}

/* RS 0x080B7952 / BM 0x080B795E (asm/code_07.s:16416)
 * Calls 0x0800A0D8(col, 0x30, 0x0F880080, bufAddr); if 0 and actor's col == col and
 * 0x08009EAC(col, row, 0x30, 0x0F800000) != 0, stores col|(row<<4) at [bufAddr] and returns 1. */
u32 RomGbaPanelMatchOwnColumnCb(u8 *ewram, u32 col, u32 actorAddr, u32 bufAddr,
                                const struct RomGbaPanelMatchOwnColumnCalls *calls, void *ctx) {
    u32 cnt, ac, ar;
    if (!ewram || !calls || !calls->listPanelsCol || !calls->checkPanel) return 0u;
    if (!ew_ok(actorAddr + 0x12u, 2u, 1u) || !ew_ok(bufAddr, 1u, 1u)) return 0u;
    cnt = calls->listPanelsCol(ctx, col, 0x00000030u, 0x0F880080u, bufAddr);
    if (cnt != 0u) return cnt;
    ac = ew_r8(ewram, actorAddr + 0x12u);
    if (ac != col) return 0u;
    ar = ew_r8(ewram, actorAddr + 0x13u);
    if (calls->checkPanel(ctx, ac, ar, 0x00000030u, 0x0F800000u) == 0u) return 0u;
    ew_w8(ewram, bufAddr, ac | (ar << 4));
    return 1u;
}

/* RS 0x080B7B96 / BM 0x080B7BA2 (asm/code_07.s:16725)
 * Spawns effect kind 1 at (x - dx, y, z + dz) via 0x080E18EE. */
void RomGbaObjSpawnImpactCb(const u8 *ewram, u32 dx, u32 dz, u32 actorAddr,
                            const struct RomGbaObjSpawnImpactCalls *calls, void *ctx) {
    if (!ewram || !calls || !calls->spawnEffect) return;
    if (!ew_ok(actorAddr + 0x34u, 0xCu, 4u)) return;
    calls->spawnEffect(ctx, ew_r32(ewram, actorAddr + 0x34u) - dx,
                       ew_r32(ewram, actorAddr + 0x38u),
                       ew_r32(ewram, actorAddr + 0x3Cu) + dz, 1u);
}

/* Shared body for:
 * - RS 0x080B9704 / BM 0x080B9710 (asm/code_07.s:20491, spawnAttack = 0x080E514E)
 * - RS 0x080BE634 / BM 0x080BE640 (asm/code_07.s:31278, spawnAttack = 0x080E49DC)
 * Calls 0x080B54D0, spawnAttack, 0x080090B8(side, 1, ret), then sets u16[actorAddr+0x2A] = 0xFFFF. */
void RomGbaHeldChipUseSpawnCb(u8 *ewram, u32 actorAddr,
                              const struct RomGbaHeldChipUseSpawnCalls *calls, void *ctx) {
    u32 v;
    if (!ewram || !calls || !calls->preUse || !calls->spawnAttack || !calls->notifySide) return;
    if (!ew_ok(actorAddr + 0x16u, 1u, 1u) || !ew_ok(actorAddr + 0x2Au, 2u, 2u)) return;
    calls->preUse(ctx, actorAddr);
    v = calls->spawnAttack(ctx, actorAddr);
    calls->notifySide(ctx, ew_r8(ewram, actorAddr + 0x16u), 1u, v);
    ew_w16(ewram, actorAddr + 0x2Au, 0xFFFFu);
}

/* RS 0x080BAA78 / BM 0x080BAA84 (asm/code_07.s:23142)
 * Clears [aiAddr+9], sets state=9, step=0, +0x10=1, +0x22=0x78, +0x20=0x13, toggles [+7] bit 0. */
void RomGbaNaviPhaseBeginBA(u8 *ewram, u32 actorAddr, u32 aiAddr) {
    if (!ewram || !ew_ok(actorAddr, 0x24u, 2u) || !ew_ok(aiAddr + 9u, 1u, 1u)) return;
    ew_w8(ewram, aiAddr + 9u, 0u);
    ew_w8(ewram, actorAddr + 9u, 9u);
    ew_w16(ewram, actorAddr + 0xAu, 0u);
    ew_w8(ewram, actorAddr + 0x10u, 1u);
    ew_w16(ewram, actorAddr + 0x22u, 0x78u);
    ew_w16(ewram, actorAddr + 0x20u, 0x13u);
    ew_w8(ewram, actorAddr + 7u, ew_r8(ewram, actorAddr + 7u) ^ 1u);
}

/* RS 0x080BCD00 / BM 0x080BCD0C (asm/code_07.s:27814)
 * Sets +0x10=3, +0x48=0x10000, +0x20=0x1E, state=7, step=0. */
void RomGbaNaviPhaseBeginBC(u8 *ewram, u32 actorAddr) {
    if (!ewram || !ew_ok(actorAddr, 0x4Cu, 4u)) return;
    ew_w8(ewram, actorAddr + 0x10u, 3u);
    ew_w32(ewram, actorAddr + 0x48u, 0x00010000u);
    ew_w16(ewram, actorAddr + 0x20u, 0x1Eu);
    ew_w8(ewram, actorAddr + 9u, 7u);
    ew_w16(ewram, actorAddr + 0xAu, 0u);
}

/* RS 0x080BD938 / BM 0x080BD944 (asm/code_07.s:29506)
 * If [actorAddr+0x60] != 0, clears it, collects up to 4 entries via 0x080BD8EC,
 * and calls 0x0800B026 on each. */
void RomGbaObjClearHitListCb(u8 *ewram, u32 actorAddr,
                             const struct RomGbaObjClearHitListCalls *calls, void *ctx) {
    u32 list[4], n, i;
    if (!ewram || !calls || !calls->collectList || !calls->clearEntry) return;
    if (!ew_ok(actorAddr + 0x60u, 4u, 4u)) return;
    if (ew_r32(ewram, actorAddr + 0x60u) == 0u) return;
    ew_w32(ewram, actorAddr + 0x60u, 0u);
    n = calls->collectList(ctx, actorAddr, list, 4u);
    for (i = 0u; i < n && i < 4u; i++) {
        calls->clearEntry(ctx, list[i]);
    }
}

/* RS 0x080BD966 / BM 0x080BD972 (asm/code_07.s:29533)
 * Calls 0x080CD7E2(1, 1, [actorAddr+0x17], 0x2D00FF00 + (0x85 - [actorAddr+0x16]), actorAddr, 0, r0 << 8). */
void RomGbaObjSpawnRowWaveCb(const u8 *ewram, u32 r0, u32 actorAddr,
                             const struct RomGbaObjSpawnRowWaveCalls *calls, void *ctx) {
    u32 packed, r2;
    if (!ewram || !calls || !calls->spawnWave) return;
    if (!ew_ok(actorAddr + 0x16u, 2u, 1u)) return;
    packed = 0x2D00FF00u + (0x85u - ew_r8(ewram, actorAddr + 0x16u));
    r2 = ew_r8(ewram, actorAddr + 0x17u);
    calls->spawnWave(ctx, 1u, 1u, r2, packed, actorAddr, 0u, r0 << 8);
}

/* RS 0x080BDC10 / BM 0x080BDC1C (asm/code_07.s:29897)
 * Stores r0/r1 at aiAddr+4/+5, state=8, step=0, and calls 0x080BDDC8. */
void RomGbaNaviActionBeginBDCb(u8 *ewram, u32 r0, u32 r1, u32 actorAddr, u32 aiAddr,
                               const struct RomGbaNaviActionBeginCalls *calls, void *ctx) {
    if (!ewram || !calls || !calls->actionFn) return;
    if (!ew_ok(actorAddr + 8u, 4u, 2u) || !ew_ok(aiAddr + 4u, 2u, 1u)) return;
    ew_w8(ewram, aiAddr + 4u, r0);
    ew_w8(ewram, aiAddr + 5u, r1);
    ew_w8(ewram, actorAddr + 9u, 8u);
    ew_w16(ewram, actorAddr + 0xAu, 0u);
    calls->actionFn(ctx, actorAddr, aiAddr);
}

/* RS 0x080BF0D0 / BM 0x080BF0DC (asm/code_07.s:32708)
 * Clears [actorAddr+0x64] and [actorAddr+0x68], then calls 0x0800AB64. */
void RomGbaObjStopMotionCb(u8 *ewram, u32 actorAddr,
                           const struct RomGbaObjStopMotionCalls *calls, void *ctx) {
    if (!ewram || !calls || !calls->snapToPanel) return;
    if (!ew_ok(actorAddr + 0x64u, 8u, 4u)) return;
    ew_w32(ewram, actorAddr + 0x64u, 0u);
    ew_w32(ewram, actorAddr + 0x68u, 0u);
    calls->snapToPanel(ctx, actorAddr);
}

/* RS 0x080BF804 / BM 0x080BF810 (asm/code_07.s:33689)
 * Calls 0x080143CA(+0x14, +0x15), 0x08012F8C(0x40), 0x08012F82(1<<19), 0x080BF7E4. */
void RomGbaNaviRestorePanelAndFlagsCb(const u8 *ewram, u32 actorAddr,
                                      const struct RomGbaNaviRestorePanelAndFlagsCalls *calls, void *ctx) {
    if (!ewram || !calls || !calls->unreservePanel || !calls->clearStatusBits ||
        !calls->setStatusBits || !calls->finishRestore) return;
    if (!ew_ok(actorAddr + 0x14u, 2u, 1u)) return;
    calls->unreservePanel(ctx, ew_r8(ewram, actorAddr + 0x14u), ew_r8(ewram, actorAddr + 0x15u));
    calls->clearStatusBits(ctx, actorAddr, 0x40u);
    calls->setStatusBits(ctx, actorAddr, 1u << 19);
    calls->finishRestore(ctx, actorAddr);
}

/* RS 0x080BFDD4 / BM 0x080BFDE0 (asm/code_07.s:34467)
 * Calls 0x080B56A4 -> (col, row); if col == 0 uses actor's (+0x12, +0x13);
 * then calls 0x080BFF3E(col, row, 0, actorAddr, actorAddr + 0x78). */
void RomGbaNaviListTargetsCb(const u8 *ewram, u32 actorAddr,
                             const struct RomGbaNaviListTargetsCalls *calls, void *ctx) {
    u32 col = 0u, row = 0u;
    if (!ewram || !calls || !calls->pickTarget || !calls->listTargets) return;
    if (!ew_ok(actorAddr + 0x12u, 2u, 1u)) return;
    calls->pickTarget(ctx, actorAddr, &col, &row);
    if (col == 0u) {
        col = ew_r8(ewram, actorAddr + 0x12u);
        row = ew_r8(ewram, actorAddr + 0x13u);
    }
    calls->listTargets(ctx, col, row, 0u, actorAddr, actorAddr + 0x78u);
}
