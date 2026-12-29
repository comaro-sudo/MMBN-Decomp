/*
 * ROM-traced virus and object helpers, part 2 (code_07, cprep104).
 * EWRAM-only C with explicit callback structs for every composite call.
 */
#include "core_ewram_rom.h"

#define ROM_BASE 0x08000000u

static int rom_ok(u32 addr, u32 len, u32 romSize) {
    return addr >= ROM_BASE && len <= romSize && addr - ROM_BASE <= romSize - len;
}

static u32 rom_r8(const u8 *rom, u32 a) { return rom[a - ROM_BASE]; }
static u32 rom_r32(const u8 *rom, u32 a) {
    return rom_r8(rom, a) | (rom_r8(rom, a + 1u) << 8) |
           (rom_r8(rom, a + 2u) << 16) | (rom_r8(rom, a + 3u) << 24);
}

/* RS 0x080C04C0 / BM 0x080C04CC (asm/code_07.s:35464)
 * If [actorAddr+0x4C] == 0, calls sub_080CD6E0 with r4 = 0x1A00 | ([actorAddr+4]==3 ? 0x33 : 0x29),
 * r5 = actorAddr, r7 = actorAddr + 0x4C. */
void RomGbaNaviSpawnGuardOnceCb(const u8 *ewram, u32 actorAddr,
                                const struct RomGbaNaviSpawnGuardOnceCalls *calls, void *ctx) {
    u32 id, packed;
    if (!ewram || !calls || !calls->spawnGuard) return;
    if (!ew_ok(actorAddr + 4u, 1u, 1u) || !ew_ok(actorAddr + 0x4Cu, 4u, 4u)) return;
    id = (ew_r8(ewram, actorAddr + 4u) == 3u) ? 0x33u : 0x29u;
    packed = 0x1A00u | id;
    if (ew_r32(ewram, actorAddr + 0x4Cu) == 0u) {
        calls->spawnGuard(ctx, packed, actorAddr, actorAddr + 0x4Cu);
    }
}

/* RS 0x080C1AF0 / BM 0x080C1AFC (asm/code_07.s:38536)
 * Calls sub_080CD81E(r0, r1, 0, 0x00140000, 0x04050001, actorAddr, [actorAddr+0x2C], 3). */
void RomGbaObjSpawnShot31Cb(const u8 *ewram, u32 r0, u32 r1, u32 actorAddr,
                            const struct RomGbaObjSpawnShot31Calls *calls, void *ctx) {
    if (!ewram || !calls || !calls->spawnShot) return;
    if (!ew_ok(actorAddr + 0x2Cu, 4u, 4u)) return;
    calls->spawnShot(ctx, r0, r1, 0u, 0x00140000u, 0x04050001u,
                     actorAddr, ew_r32(ewram, actorAddr + 0x2Cu), 3u);
}

/* RS 0x080C1B1A / BM 0x080C1B26 (asm/code_07.s:38563)
 * Calls 0x08014620(0x10, x, y, z) then 0x080E18EE(x, y, z, 0x2E). */
void RomGbaObjSpawnBurstAtSelfCb(const u8 *ewram, u32 actorAddr,
                                 const struct RomGbaObjSpawnBurstAtSelfCalls *calls, void *ctx) {
    u32 x, y, z;
    if (!ewram || !calls || !calls->jitterXYZ || !calls->spawnEffect) return;
    if (!ew_ok(actorAddr + 0x34u, 0xCu, 4u)) return;
    x = ew_r32(ewram, actorAddr + 0x34u);
    y = ew_r32(ewram, actorAddr + 0x38u);
    z = ew_r32(ewram, actorAddr + 0x3Cu);
    calls->jitterXYZ(ctx, 0x10u, &x, &y, &z);
    calls->spawnEffect(ctx, x, y, z, 0x2Eu);
}

/* RS 0x080C1D8A / BM 0x080C1D96 (asm/code_07.s:38894)
 * Calls 0x0800F83C([actorAddr+0x12], [actorAddr+0x13], 0x30, 0x0F880080, offsetListAddr) -> (r0, r1). */
u32 RomGbaObjPanelEffectACb(const u8 *ewram, u32 offsetListAddr, u32 actorAddr,
                            const struct RomGbaObjPanelSearchCalls *calls, void *ctx, u32 *outR1) {
    if (!ewram || !calls || !calls->panelSearch) {
        if (outR1) *outR1 = 0u;
        return 0u;
    }
    if (!ew_ok(actorAddr + 0x12u, 2u, 1u)) {
        if (outR1) *outR1 = 0u;
        return 0u;
    }
    return calls->panelSearch(ctx, ew_r8(ewram, actorAddr + 0x12u),
                              ew_r8(ewram, actorAddr + 0x13u),
                              0x00000030u, 0x0F880080u, offsetListAddr, outR1);
}

/* RS 0x080C1DC8 / BM 0x080C1DD4 (asm/code_07.s:38936)
 * Converts actor (x, y, z) to panel via 0x0800AB20, then tests via 0x08009EAC(col, row, 0x10, 0x03800000). */
u32 RomGbaObjPanelTestAtPositionCb(const u8 *ewram, u32 actorAddr,
                                   const struct RomGbaObjPanelTestAtPositionCalls *calls, void *ctx) {
    u32 col = 0u, row = 0u;
    if (!ewram || !calls || !calls->posToPanel || !calls->checkPanel) return 0u;
    if (!ew_ok(actorAddr + 0x34u, 0xCu, 4u)) return 0u;
    calls->posToPanel(ctx, ew_r32(ewram, actorAddr + 0x34u),
                      ew_r32(ewram, actorAddr + 0x38u),
                      ew_r32(ewram, actorAddr + 0x3Cu), &col, &row);
    return calls->checkPanel(ctx, col, row, 0x00000010u, 0x03800000u);
}

/* Shared body for:
 * - RS 0x080C1E2E / BM 0x080C1E3A (asm/code_07.s:38997)
 * - RS 0x080C1EAA / BM 0x080C1EB6 (asm/code_07.s:39067)
 * Calls 0x0800A192 -> (col, row), then 0x0800F83C(col, row, 0x10, 0x37880080, offsetListAddr) -> (r0, r1). */
u32 RomGbaObjPanelEffectBCCb(u32 offsetListAddr, u32 actorAddr,
                             const struct RomGbaObjPanelEffectBCCalls *calls, void *ctx, u32 *outR1) {
    u32 col = 0u, row = 0u;
    if (!calls || !calls->getEnemyPanel || !calls->panelSearch) {
        if (outR1) *outR1 = 0u;
        return 0u;
    }
    calls->getEnemyPanel(ctx, actorAddr, &col, &row);
    return calls->panelSearch(ctx, col, row, 0x00000010u, 0x37880080u, offsetListAddr, outR1);
}

/* RS 0x080C3C88 / BM 0x080C3C94 (asm/code_07.s:43191)
 * Sets target [targetObj+0x20/+0x48] from 0x080C3D38 and 0x0800AB3E, and velocity [+0x40/+0x44]
 * to +/- speedTableAddr[[actorAddr+4]] (or 0) toward target.
 * RS speedTableAddr = 0x080C3D74, BM = 0x080C3D80. */
void RomGbaObjHomeVelocitySetCb(u8 *ewram, const u8 *rom, u32 romSize,
                                u32 r0, u32 actorAddr, u32 r7, u32 speedTableAddr,
                                const struct RomGbaObjHomeVelocitySetCalls *calls, void *ctx) {
    u32 speedOff, speed, targetObj, idx, col = 0u, row = 0u, tx = 0u, ty = 0u;
    s32 cx, cy;
    u32 vx, vy;
    if (!ewram || !rom || !calls || !calls->patternPanel || !calls->panelToPos) return;
    if (!ew_ok(actorAddr + 4u, 1u, 1u) || !ew_ok(r7, 4u, 4u) || !ew_ok(r7 + r0, 1u, 1u)) return;
    speedOff = speedTableAddr + (ew_r8(ewram, actorAddr + 4u) << 2);
    if (!rom_ok(speedOff, 4u, romSize)) return;
    speed = rom_r32(rom, speedOff);
    targetObj = ew_r32(ewram, r7);
    if (!ew_ok(targetObj, 0x4Cu, 4u)) return;
    idx = ew_r8(ewram, r7 + r0);
    calls->patternPanel(ctx, idx, targetObj, &col, &row);
    calls->panelToPos(ctx, col, row, &tx, &ty);
    ew_w32(ewram, targetObj + 0x20u, tx);
    ew_w32(ewram, targetObj + 0x48u, ty);
    cx = (s32)ew_r32(ewram, targetObj + 0x34u);
    vx = (cx == (s32)tx) ? 0u : ((cx < (s32)tx) ? speed : (u32)(-(s32)speed));
    ew_w32(ewram, targetObj + 0x40u, vx);
    cy = (s32)ew_r32(ewram, targetObj + 0x38u);
    vy = (cy == (s32)ty) ? 0u : ((cy < (s32)ty) ? speed : (u32)(-(s32)speed));
    ew_w32(ewram, targetObj + 0x44u, vy);
}

/* RS 0x080C3D38 / BM 0x080C3D44 (asm/code_07.s:43307)
 * Reads 2-byte entry idx from tableAddr (RS 0x080C3D58, BM 0x080C3D64):
 * col = byte0 (mirrored 7 - col when [actorAddr+0x16] == 0), row = byte1 & 0x7F.
 * Returns col (r0), writes row (r1) to *outRow. */
u32 RomGbaObjPatternPanel(const u8 *ewram, const u8 *rom, u32 romSize,
                          u32 idx, u32 actorAddr, u32 tableAddr, u32 *outRow) {
    u32 entry = tableAddr + (idx << 1);
    u32 col, row;
    if (!ewram || !rom || !ew_ok(actorAddr + 0x16u, 1u, 1u) || !rom_ok(entry, 2u, romSize)) {
        if (outRow) *outRow = 0u;
        return 0u;
    }
    col = rom_r8(rom, entry);
    if (ew_r8(ewram, actorAddr + 0x16u) == 0u) col = 7u - col;
    row = rom_r8(rom, entry + 1u) & 0x7Fu;
    if (outRow) *outRow = row;
    return col;
}

/* RS 0x080C419C / BM 0x080C41A8 (asm/code_07.s:43924)
 * Stores r0/r1 at aiAddr+4/+5, state=8, step=0, calls 0x080C4210, clears [aiAddr] and u16[aiAddr+2]. */
void RomGbaNaviActionBeginC4Cb(u8 *ewram, u32 r0, u32 r1, u32 actorAddr, u32 aiAddr,
                                const struct RomGbaNaviActionBeginC4Calls *calls, void *ctx) {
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

/* RS 0x080C54F8 / BM 0x080C5504 (asm/code_07.s:46594)
 * End of drop attack: decrements u16[actorAddr+0x20]; when 0, clears status 0x40, sets 1<<19,
 * calls 0x080DBC96([+0x60]), tests [aiAddr+4/+5] via 0x08009EAC(0x10, 0x07800000);
 * if blocked smashes & returns home, else moves to [aiAddr+4/+5]. */
void RomGbaNaviDropEndStepCb(u8 *ewram, u32 actorAddr, u32 aiAddr,
                             const struct RomGbaNaviDropEndStepCalls *calls, void *ctx) {
    u32 t, tc, tr;
    if (!ewram || !calls || !calls->clearStatusBits || !calls->setStatusBits ||
        !calls->clearShadow || !calls->checkPanel || !calls->spawnEffect ||
        !calls->unreservePanel || !calls->snapToPanel || !calls->refreshCollision ||
        !calls->deleteGuard || !calls->setVisFlag) return;
    if (!ew_ok(actorAddr, 0x64u, 4u) || !ew_ok(aiAddr + 4u, 2u, 1u)) return;
    t = ew_r16(ewram, actorAddr + 0x20u) - 1u;
    ew_w16(ewram, actorAddr + 0x20u, t);
    if (t != 0u) return;
    calls->clearStatusBits(ctx, actorAddr, 0x40u);
    calls->setStatusBits(ctx, actorAddr, 1u << 19);
    calls->clearShadow(ctx, ew_r32(ewram, actorAddr + 0x60u));
    tc = ew_r8(ewram, aiAddr + 4u);
    tr = ew_r8(ewram, aiAddr + 5u);
    if (calls->checkPanel(ctx, tc, tr, 0x00000010u, 0x07800000u) == 0u) {
        u32 hc, hr, guard;
        calls->spawnEffect(ctx, ew_r32(ewram, actorAddr + 0x34u),
                           ew_r32(ewram, actorAddr + 0x38u),
                           ew_r32(ewram, actorAddr + 0x3Cu) + 0x00100000u, 0x13u);
        hc = ew_r8(ewram, actorAddr + 0x14u);
        hr = ew_r8(ewram, actorAddr + 0x15u);
        ew_w8(ewram, actorAddr + 0x12u, hc);
        ew_w8(ewram, actorAddr + 0x13u, hr);
        calls->unreservePanel(ctx, hc, hr);
        calls->snapToPanel(ctx, actorAddr);
        calls->refreshCollision(ctx, actorAddr);
        guard = ew_r32(ewram, actorAddr + 0x4Cu);
        if (guard != 0u) {
            calls->deleteGuard(ctx, guard);
            ew_w32(ewram, actorAddr + 0x4Cu, 0u);
        }
        ew_w8(ewram, actorAddr + 0x10u, 0u);
        calls->setVisFlag(ctx, actorAddr, 1u);
        calls->refreshCollision(ctx, actorAddr);
        ew_w16(ewram, actorAddr + 0x20u, 0x14u);
        ew_w8(ewram, actorAddr + 9u, 7u);
        ew_w16(ewram, actorAddr + 0xAu, 0u);
    } else {
        ew_w8(ewram, actorAddr + 0x12u, tc);
        ew_w8(ewram, actorAddr + 0x13u, tr);
        calls->snapToPanel(ctx, actorAddr);
        calls->setVisFlag(ctx, actorAddr, 1u);
        calls->refreshCollision(ctx, actorAddr);
    }
}

/* RS 0x080C5D64 / BM 0x080C5D70 (asm/code_07.s:47698): [[actorAddr+0x58]+0x8A] = 0x5B. */
void RomGbaActorSetRecordByte1A_5B(u8 *ewram, u32 actorAddr) {
    u32 rec;
    if (!ewram || !ew_ok(actorAddr + 0x58u, 4u, 4u)) return;
    rec = ew_r32(ewram, actorAddr + 0x58u) + 0x70u;
    if (!ew_ok(rec + 0x1Au, 1u, 1u)) return;
    ew_w8(ewram, rec + 0x1Au, 0x5Bu);
}

/* RS 0x080C5D68 / BM 0x080C5D74 (asm/code_07.s:47704): [[actorAddr+0x58]+0x8A] = 7. */
void RomGbaActorSetRecordByte1A_07(u8 *ewram, u32 actorAddr) {
    u32 rec;
    if (!ewram || !ew_ok(actorAddr + 0x58u, 4u, 4u)) return;
    rec = ew_r32(ewram, actorAddr + 0x58u) + 0x70u;
    if (!ew_ok(rec + 0x1Au, 1u, 1u)) return;
    ew_w8(ewram, rec + 0x1Au, 7u);
}

/* RS 0x080C5F58 / BM 0x080C5F64 (asm/code_07.s:47974)
 * Checks 0x0800AD54, status & 0xE000 == 0, gets enemy row via 0x0800A17A,
 * tests col (side!=0 ? 4 : 3) with sideTableAddr (RS 0x080C6048, BM 0x080C6054),
 * reserves panel via 0x080143A8. Returns non-zero iff Z clear (panel reserved). */
u32 RomGbaNaviTargetRearPanelCb(u8 *ewram, const u8 *rom, u32 romSize,
                                u32 actorAddr, u32 sideTableAddr,
                                const struct RomGbaNaviTargetRearPanelCalls *calls, void *ctx) {
    u32 side, col, row, maskA, maskB, entry;
    if (!ewram || !rom || !calls || !calls->canMoveKin || !calls->statusGetBits ||
        !calls->enemyPlayerRow || !calls->checkPanel || !calls->reservePanel) return 0u;
    if (!ew_ok(actorAddr + 0x14u, 3u, 1u)) return 0u;
    if (calls->canMoveKin(ctx, actorAddr) == 0u) return 0u;
    if ((calls->statusGetBits(ctx, actorAddr) & 0xE000u) != 0u) return 0u;
    row = calls->enemyPlayerRow(ctx, actorAddr);
    ew_w8(ewram, actorAddr + 0x15u, row);
    side = ew_r8(ewram, actorAddr + 0x16u);
    entry = sideTableAddr + (side << 3);
    if (!rom_ok(entry, 8u, romSize)) return 0u;
    col = (side != 0u) ? 4u : 3u;
    maskA = rom_r32(rom, entry);
    maskB = rom_r32(rom, entry + 4u);
    ew_w8(ewram, actorAddr + 0x14u, col);
    if (calls->checkPanel(ctx, col, ew_r8(ewram, actorAddr + 0x15u), maskA, maskB) == 0u) return 0u;
    return calls->reservePanel(ctx, ew_r8(ewram, actorAddr + 0x14u), ew_r8(ewram, actorAddr + 0x15u));
}

/* RS 0x080C934C / BM 0x080C9358 (asm/code_07.s:55205)
 * Picks a retreat panel on the back column (1 or 6), alternating row delta at [actorAddr+0x72],
 * then falling back to a random passing panel of the back column or own panel; reserves it and returns 1 (0 if canMove==0).
 * RS sideTableAddr = 0x080C95D8, BM = 0x080C95E4. */
u32 RomGbaNaviPickRetreatPanelCb(u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 actorAddr, u32 sideTableAddr,
                                 const struct RomGbaNaviPickRetreatPanelCalls *calls, void *ctx) {
    u32 side, entry, col, maskA, maskB, tries, found = 0u;
    if (!ewram || !rom || !calls || !calls->canMove || !calls->checkPanel ||
        !calls->listPanelsCol || !calls->getPosRng || !calls->reservePanel) return 0u;
    if (!ew_ok(actorAddr, 0x74u, 4u)) return 0u;
    if (calls->canMove(ctx, actorAddr) == 0u) return 0u;
    if ((ew_r8(ewram, actorAddr + 0x13u) & 1u) != 0u) {
        ew_w8(ewram, actorAddr + 0x72u, (u32)(-(s32)(s8)ew_r8(ewram, actorAddr + 0x72u)));
    }
    for (tries = 0u; tries < 2u; tries++) {
        u32 row;
        side = ew_r8(ewram, actorAddr + 0x16u);
        col = (side == 0u) ? 1u : 6u;
        entry = sideTableAddr + (side << 3);
        if (!rom_ok(entry, 8u, romSize)) return 0u;
        row = (ew_r8(ewram, actorAddr + 0x13u) + (u32)(s32)(s8)ew_r8(ewram, actorAddr + 0x72u)) & 0xFFu;
        ew_w8(ewram, actorAddr + 0x14u, col);
        ew_w8(ewram, actorAddr + 0x15u, row);
        maskA = rom_r32(rom, entry);
        maskB = rom_r32(rom, entry + 4u);
        if (calls->checkPanel(ctx, col, row, maskA, maskB) != 0u) {
            found = 1u;
            break;
        }
        if (tries == 0u) {
            ew_w8(ewram, actorAddr + 0x72u, (u32)(-(s32)(s8)ew_r8(ewram, actorAddr + 0x72u)));
        }
    }
    if (!found) {
        u32 backCol;
        side = ew_r8(ewram, actorAddr + 0x16u);
        backCol = (side == 0u) ? 1u : 6u;
        if (ew_r8(ewram, actorAddr + 0x12u) != backCol) {
            u8 buf[24];
            u32 cnt;
            entry = sideTableAddr + (side << 3);
            if (!rom_ok(entry, 8u, romSize)) return 0u;
            maskA = rom_r32(rom, entry);
            maskB = rom_r32(rom, entry + 4u);
            cnt = calls->listPanelsCol(ctx, backCol, maskA, maskB, buf, 24u);
            if (cnt != 0u) {
                s32 rng = calls->getPosRng(ctx);
                u32 idx = (u32)(rng % (s32)cnt);
                u8 packed = (idx < 24u) ? buf[idx] : 0u;
                ew_w8(ewram, actorAddr + 0x14u, packed & 7u);
                ew_w8(ewram, actorAddr + 0x15u, packed >> 4);
                found = 1u;
            }
        }
        if (!found) {
            ew_w8(ewram, actorAddr + 0x14u, ew_r8(ewram, actorAddr + 0x12u));
            ew_w8(ewram, actorAddr + 0x15u, ew_r8(ewram, actorAddr + 0x13u));
        }
    }
    calls->reservePanel(ctx, ew_r8(ewram, actorAddr + 0x14u), ew_r8(ewram, actorAddr + 0x15u));
    return 1u;
}

/* RS 0x080C9D20 / BM 0x080C9D2C (asm/code_07.s:56592)
 * Picks target via 0x080BB8A0 unless status bit 14 is set; resets counter if status & 0xA000;
 * sets state=8, step=0, calls 0x080C9F00, and stores counter at [aiAddr+8]. */
void RomGbaNaviActionBeginC9Cb(u8 *ewram, u32 actorAddr, u32 aiAddr,
                                const struct RomGbaNaviActionBeginC9Calls *calls, void *ctx) {
    u32 cnt, bits, col = 0u, row = 0u;
    if (!ewram || !calls || !calls->statusGetBits || !calls->pickTarget || !calls->actionFn) return;
    if (!ew_ok(actorAddr + 8u, 0xCu, 2u) || !ew_ok(aiAddr + 4u, 5u, 1u)) return;
    cnt = (ew_r8(ewram, aiAddr + 8u) + 1u) & 0xFFu;
    bits = calls->statusGetBits(ctx, actorAddr);
    if ((bits & (1u << 14)) == 0u) {
        if ((bits & 0xA000u) != 0u) cnt = 0u;
        calls->pickTarget(ctx, actorAddr, &col, &row);
    }
    if (col == 0u) {
        col = ew_r8(ewram, actorAddr + 0x12u);
        row = ew_r8(ewram, actorAddr + 0x13u);
    }
    ew_w8(ewram, aiAddr + 4u, col);
    ew_w8(ewram, aiAddr + 5u, row);
    ew_w8(ewram, actorAddr + 9u, 8u);
    ew_w16(ewram, actorAddr + 0xAu, 0u);
    calls->actionFn(ctx, actorAddr, aiAddr);
    ew_w8(ewram, aiAddr + 8u, cnt);
}

/* RS 0x080CA2BA / BM 0x080CA2C6 (asm/code_07.s:57361)
 * If (0x08009A86(col, row) & 0x03800000) == 0, calls 0x080E0B18(col, row, 2, 0). */
void RomGbaPanelSparkIfMatchCb(u32 col, u32 row,
                               const struct RomGbaPanelSparkIfMatchCalls *calls, void *ctx) {
    if (!calls || !calls->getPanelFlags || !calls->spawnSpark) return;
    if ((calls->getPanelFlags(ctx, col, row) & 0x03800000u) == 0u) {
        calls->spawnSpark(ctx, col, row, 2u, 0u);
    }
}

/* RS 0x080CB2FA / BM 0x080CB306 (asm/code_07.s:59667)
 * Packs (((2*r0 - 1) & 0xFF) << 8) | 0x00020002 and calls 0x080DBA4C at actor's panel. */
void RomGbaSpawnBombPackedCb(const u8 *ewram, u32 r0, u32 actorAddr,
                             const struct RomGbaSpawnBombPackedCalls *calls, void *ctx) {
    u32 v, packed;
    if (!ewram || !calls || !calls->spawnBomb) return;
    if (!ew_ok(actorAddr + 0x12u, 2u, 1u) || !ew_ok(actorAddr + 0x2Cu, 4u, 4u)) return;
    v = ((r0 << 1) - 1u) & 0xFFu;
    packed = 0x00020002u | (v << 8);
    calls->spawnBomb(ctx, ew_r8(ewram, actorAddr + 0x12u), ew_r8(ewram, actorAddr + 0x13u),
                     0u, 0u, packed, actorAddr, ew_r32(ewram, actorAddr + 0x2Cu));
}

/* RS 0x080CB992 / BM 0x080CB99E (asm/code_07.s:60578)
 * Calls fnAddr(a, b) for a = r0, r0+1 and b = 3, 2, 1. */
void RomGbaLoopCall2x3Cb(u32 r0, u32 fnAddr,
                         const struct RomGbaLoopCall2x3Calls *calls, void *ctx) {
    u32 i, b;
    if (!calls || !calls->indirectFn) return;
    for (i = 0u; i < 2u; i++) {
        for (b = 3u; b > 0u; b--) {
            calls->indirectFn(ctx, fnAddr, r0 + i, b);
        }
    }
}

/* Shared body for:
 * - RS 0x080CC614 / BM 0x080CC620 (asm/code_07.s:62320)
 * - RS 0x080CCF54 / BM 0x080CCF60 (asm/code_07.s:63564)
 * Stores u32 8 into [objAddr + 8]. */
void RomGbaObjSetState8(u8 *ewram, u32 objAddr) {
    if (!ewram || !ew_ok(objAddr + 8u, 4u, 4u)) return;
    ew_w32(ewram, objAddr + 8u, 8u);
}

/* RS 0x080CD45A / BM 0x080CD466 (asm/code_07.s:64189)
 * Spawns kind 3 type 0 via 0x080032F0; if non-zero initializes +0x12/+0x13/+0x22/+0x2C/+0x16. Returns objAddr. */
u32 RomGbaSpawnObj00Cb(u8 *ewram, u32 col, u32 row, u32 timer, u32 actorAddr, u32 dmgWord,
                       const struct RomGbaSpawnObj3Calls *calls, void *ctx) {
    u32 obj;
    if (!ewram || !calls || !calls->spawn3) return 0u;
    if (!ew_ok(actorAddr + 0x16u, 1u, 1u)) return 0u;
    obj = calls->spawn3(ctx, 0u);
    if (obj != 0u && ew_ok(obj, 0x30u, 4u)) {
        ew_w8(ewram, obj + 0x12u, col);
        ew_w8(ewram, obj + 0x13u, row);
        ew_w16(ewram, obj + 0x22u, timer);
        ew_w32(ewram, obj + 0x2Cu, dmgWord);
        ew_w8(ewram, obj + 0x16u, ew_r8(ewram, actorAddr + 0x16u));
    }
    return obj;
}

/* RS 0x080CFD2A / BM 0x080CFD36 (asm/code_07.s:69384)
 * Spawns kind 3 type 0x16 via 0x080032F0; if non-zero initializes +0x12/+0x13/+0x2C/+0x16. Returns objAddr. */
u32 RomGbaSpawnObj16Cb(u8 *ewram, u32 col, u32 row, u32 actorAddr, u32 dmgWord,
                       const struct RomGbaSpawnObj3Calls *calls, void *ctx) {
    u32 obj;
    if (!ewram || !calls || !calls->spawn3) return 0u;
    if (!ew_ok(actorAddr + 0x16u, 1u, 1u)) return 0u;
    obj = calls->spawn3(ctx, 0x16u);
    if (obj != 0u && ew_ok(obj, 0x30u, 4u)) {
        ew_w8(ewram, obj + 0x12u, col);
        ew_w8(ewram, obj + 0x13u, row);
        ew_w32(ewram, obj + 0x2Cu, dmgWord);
        ew_w8(ewram, obj + 0x16u, ew_r8(ewram, actorAddr + 0x16u));
    }
    return obj;
}
