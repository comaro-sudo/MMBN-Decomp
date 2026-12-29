/*
 * cprep90: code_06-code_10 object and effect helpers (15 rows).
 * EWRAM-only, ROM-traced C with callback structs for all callees and BIOS svc.
 */
#include "core_ewram_rom.h"

static u32 objh_rom_r8(const u8 *rom, u32 romSize, u32 addr) {
    if (rom && addr >= 0x08000000u) {
        u32 off = addr - 0x08000000u;
        if (off < romSize) {
            return rom[off];
        }
    }
    return 0u;
}

static u32 objh_rom_r16(const u8 *rom, u32 romSize, u32 addr) {
    if (rom && addr >= 0x08000000u && !(addr & 1u)) {
        u32 off = addr - 0x08000000u;
        if (off + 2u <= romSize) {
            return (u32)rom[off] | ((u32)rom[off + 1u] << 8);
        }
    }
    return 0u;
}

static u32 objh_rom_r32(const u8 *rom, u32 romSize, u32 addr) {
    if (rom && addr >= 0x08000000u && !(addr & 3u)) {
        u32 off = addr - 0x08000000u;
        if (off + 4u <= romSize) {
            return (u32)rom[off] | ((u32)rom[off + 1u] << 8) |
                   ((u32)rom[off + 2u] << 16) | ((u32)rom[off + 3u] << 24);
        }
    }
    return 0u;
}

/* RS 0x080B52E4 / BM 0x080B52F0 (sub_080B52E4, BN4_HELD_CHIP_TEST)
 * Sign-extends s16 [r5+0x2A] and returns value + 1 in r0 (0 when -1 / no held chip).
 */
u32 RomGbaHeldChipTest(const u8 *ewram, u32 r5) {
    s32 v;

    if (!ewram || !ew_ok(r5 + 0x2Au, 2u, 2u)) {
        return 0u;
    }
    v = (s32)(s16)ew_r16(ewram, r5 + 0x2Au);
    return (u32)(v + 1);
}

/* RS 0x080B54D0 / BM 0x080B54DC (sub_080B54D0)
 * Loads held chip descriptor via BN4_GET_CHIP (0x080190D0) and populates r0,r1,r2,r4,r6,r7.
 */
void RomGbaHeldChipLoadAttackRegsCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r5,
                                    struct RomGbaHeldChipAttackRegs *out,
                                    const struct RomGbaHeldChipLoadAttackRegsCalls *calls,
                                    void *ctx) {
    u32 chipId, chipAddr;

    if (!ewram || !out || !calls || !calls->getChip || !ew_ok(r5, 0x2Cu, 2u)) {
        return;
    }
    chipId = ew_r16(ewram, r5 + 0x2Au) & 0x1FFu;
    chipAddr = calls->getChip(ctx, chipId);
    out->r6 = (objh_rom_r16(rom, romSize, chipAddr + 0x0Au) << 16) +
              objh_rom_r16(rom, romSize, chipAddr + 0x1Au);
    out->r4 = objh_rom_r32(rom, romSize, chipAddr + 0x10u);
    out->r2 = objh_rom_r8(rom, romSize, chipAddr + 4u);
    out->r0 = ew_r8(ewram, r5 + 0x12u);
    out->r1 = ew_r8(ewram, r5 + 0x13u);
    out->r7 = ew_r16(ewram, r5 + 0x2Au) & 0x1FFu;
}

/* RS 0x080C502C / BM 0x080C5038 (sub_080C502C)
 * Calls sub_080E70D6(r3=0, r5, r6); if non-null, clears bit 4 (0x10) of [r0]. Returns r0.
 */
u32 RomGbaObjSpawn47ClearFlag4Cb(u8 *ewram, u32 r5, u32 r6,
                                 const struct RomGbaObjSpawn47ClearFlag4Calls *calls, void *ctx) {
    u32 spawned;

    if (!ewram || !calls || !calls->spawnE70D6) {
        return 0u;
    }
    spawned = calls->spawnE70D6(ctx, 0u, r5, r6);
    if (spawned != 0u && ew_ok(spawned, 1u, 1u)) {
        ew_w8(ewram, spawned, ew_r8(ewram, spawned) & ~0x10u);
    }
    return spawned;
}

/* RS 0x080A5150 / BM 0x080A515C (sub_080A5150)
 * Steps 0x08053FA8 and 0x08053FE4, then calls 0x0810CF7C([r5+8]>>8, flag) where flag is
 * cleared to 0 if ([r5+8]>>8) < 0x61.
 */
void RomGbaObjStepAndNotifyCF7CCb(const u8 *ewram, u32 flag, u32 r5,
                                  const struct RomGbaObjStepAndNotifyCF7CCalls *calls, void *ctx) {
    u32 val;

    if (!ewram || !calls || !ew_ok(r5 + 8u, 2u, 2u)) {
        return;
    }
    if (calls->step53FA8) {
        calls->step53FA8(ctx);
    }
    if (calls->step53FE4) {
        calls->step53FE4(ctx);
    }
    val = ew_r16(ewram, r5 + 8u) >> 8;
    if (flag != 0u && val < 0x61u) {
        flag = 0u;
    }
    if (calls->notifyCF7C) {
        calls->notifyCF7C(ctx, val, flag);
    }
}

/* RS 0x080A6C6C / BM 0x080A6C78 (sub_080A6C6C)
 * Clears [r5+0x0A]; writes newState to [r5+0x0B] if [r5+9] == 0x14, else to [r5+9].
 */
void RomGbaOverworldNpcSetStateOrPending(u8 *ewram, u32 newState, u32 r5) {
    if (!ewram || !ew_ok(r5 + 9u, 3u, 1u)) {
        return;
    }
    ew_w8(ewram, r5 + 0x0Au, 0u);
    if (ew_r8(ewram, r5 + 9u) == 0x14u) {
        ew_w8(ewram, r5 + 0x0Bu, newState);
    } else {
        ew_w8(ewram, r5 + 9u, newState);
    }
}

/* RS 0x080A6E64 / BM 0x080A6E70 (sub_080A6E64)
 * Clears byte [ [[sl+0x40]+0x28] + 0x0C ] to 0.
 */
void RomGbaPlayerNpcClearField0C(u8 *ewram, u32 slAddr) {
    u32 owState, npcPtr;

    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u)) {
        return;
    }
    owState = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(owState + 0x28u, 4u, 4u)) {
        return;
    }
    npcPtr = ew_r32(ewram, owState + 0x28u);
    if (!ew_ok(npcPtr + 0x0Cu, 1u, 1u)) {
        return;
    }
    ew_w8(ewram, npcPtr + 0x0Cu, 0u);
}

/* RS 0x080A6F7A / BM 0x080A6F86 (sub_080A6F7A)
 * Returns byte [[sl+0x40]+0x1A] in r0 (and sets Z flag via tst r0, r0).
 */
u32 RomGbaOverworldStateGetField1A(const u8 *ewram, u32 slAddr) {
    u32 owState;

    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u)) {
        return 0u;
    }
    owState = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(owState + 0x1Au, 1u, 1u)) {
        return 0u;
    }
    return ew_r8(ewram, owState + 0x1Au);
}

/* RS 0x080A8E92 / BM 0x080A8E9E (sub_080A8E92)
 * Searches 16 NPC slots at EWRAM 0x02006140 (stride 0xD8) for [slot+0x10] == targetId.
 * Returns matching slot EWRAM address in r0, or 0 if not found.
 */
u32 RomGbaOverworldNpcFindById(const u8 *ewram, u32 targetId) {
    u32 addr = 0x02006140u;
    u32 i;

    if (!ewram) {
        return 0u;
    }
    for (i = 0u; i < 16u; i++) {
        if (ew_r8(ewram, addr + 0x10u) == targetId) {
            return addr;
        }
        addr += 0xD8u;
    }
    return 0u;
}

/* RS 0x0809DE74 / BM 0x0809DE80 (sub_0809DE74)
 * Copies [r5+0x64] to [[sl+0x38]+4], copies two tilemaps via IwramBgCopyTilemap1, and
 * renders text/gfx via sub_0805397C.
 * RS ROM addresses: tilemap1Addr=dat_08701488, tilemap2Addr=dat_0809DB30, extraAddr=dat_0868DF5C.
 */
void RomGbaCutsceneBoxDrawCb(u8 *ewram, u32 slAddr, u32 baseX, u32 r5,
                             u32 tilemap1Addr, u32 tilemap2Addr, u32 extraAddr,
                             const struct RomGbaCutsceneBoxDrawCalls *calls, void *ctx) {
    if (!ewram || !calls || !ew_ok(slAddr + 0x38u, 4u, 4u) || !ew_ok(r5 + 0x64u, 4u, 4u)) {
        return;
    }
    {
        u32 dst = ew_r32(ewram, slAddr + 0x38u);
        if (ew_ok(dst + 4u, 4u, 4u)) {
            ew_w32(ewram, dst + 4u, ew_r32(ewram, r5 + 0x64u));
        }
    }
    if (calls->bgCopyTilemap1) {
        calls->bgCopyTilemap1(ctx, baseX, 0u, 0u, tilemap1Addr, 9u, 5u);
        calls->bgCopyTilemap1(ctx, baseX + 1u, 2u, 0u, tilemap2Addr, 7u, 2u);
    }
    if (calls->renderTextOrGfx) {
        calls->renderTextOrGfx(ctx, 0x02033800u, 0x22u, 0x02010780u, 0x0600D800u,
                               7u, 1u, extraAddr, 4u);
    }
}

/* RS 0x0809F244 / BM 0x0809F250 (sub_0809F244)
 * Counts consecutive set event flags starting at 0x0436 (up to 4 or 5) and adds base[idx]
 * from dat_0809F0B4 ({0,3,6,9}). Asm returns the total in r4.
 */
u32 RomGbaEventFlagCountRange436Cb(const u8 *ewram, u32 slAddr,
                                   const struct RomGbaEventFlagCountCalls *calls, void *ctx) {
    static const u8 baseTbl[4] = { 0x00u, 0x03u, 0x06u, 0x09u };
    u32 owState, idx, limit, count;

    if (!ewram || !calls || !calls->testEventFlag || !ew_ok(slAddr + 0x40u, 4u, 4u)) {
        return 0u;
    }
    owState = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(owState + 5u, 1u, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, owState + 5u);
    if (idx >= 4u) {
        return 0u;
    }
    limit = (idx == 3u) ? 4u : 3u;
    count = 0u;
    for (;;) {
        if (calls->testEventFlag(ctx, 0x0436u + count) == 0u) {
            break;
        }
        count++;
        if (count > limit) {
            break;
        }
    }
    return count + (u32)baseTbl[idx];
}

/* RS 0x0809F278 / BM 0x0809F284 (sub_0809F278)
 * Counts consecutive set event flags starting at dat_0809F2A8[idx] up to dat_0809F2F4[idx],
 * then adds dat_0809F0B8[idx] ({0,4,9,15}). Asm returns the total in r4.
 */
u32 RomGbaEventFlagCountRange159Cb(const u8 *ewram, u32 slAddr,
                                   const struct RomGbaEventFlagCountCalls *calls, void *ctx) {
    static const u16 limTbl[4]  = { 4u, 5u, 6u, 12u };
    static const u16 flagTbl[4] = { 0x0159u, 0x015Du, 0x0162u, 0x0168u };
    static const u8  baseTbl[4] = { 0x00u, 0x04u, 0x09u, 0x0Fu };
    u32 owState, idx, count;

    if (!ewram || !calls || !calls->testEventFlag || !ew_ok(slAddr + 0x40u, 4u, 4u)) {
        return 0u;
    }
    owState = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(owState + 5u, 1u, 1u)) {
        return 0u;
    }
    idx = ew_r8(ewram, owState + 5u);
    if (idx >= 4u) {
        return 0u;
    }
    count = 0u;
    for (;;) {
        if (calls->testEventFlag(ctx, (u32)flagTbl[idx] + count) == 0u) {
            break;
        }
        count++;
        if (count >= (u32)limTbl[idx]) {
            break;
        }
    }
    return count + (u32)baseTbl[idx];
}

/* RS 0x08107F98 / BM 0x08107FA4 (sub_08107F98)
 * Halfway-lerp step from cur toward target when |target - cur| / 2 > 1; else returns cur.
 */
s32 RomGbaLerpHalfStep(s32 cur, s32 target) {
    s32 diff = target - cur;
    if (diff >= 0) {
        u32 half = (u32)diff >> 1;
        if (half <= 1u) {
            return cur;
        }
        return cur + (s32)half;
    } else {
        u32 absHalf = (u32)(-diff) >> 1;
        if (absHalf <= 1u) {
            return cur;
        }
        return cur + (diff >> 1);
    }
}

/* RS 0x081093B8 / BM 0x081093C4 (sub_081093B8)
 * One-shot 3-digit sub-OAM mask setup using BIOS Div (svc #6) and SpriteObj_SetSubOamMask.
 */
void RomGbaSpriteSet3DigitSubOamMaskCb(u8 *ewram, s32 value, u32 r5,
                                       const struct RomGbaSpriteSet3DigitSubOamMaskCalls *calls,
                                       void *ctx) {
    s32 hundreds = 0, rem100 = 0, tens = 0, ones = 0;
    u32 mask;

    if (!ewram || !calls || !calls->biosDivRem || !calls->setSubOamMask ||
        !ew_ok(r5 + 0x0Cu, 4u, 4u)) {
        return;
    }
    if (ew_r32(ewram, r5 + 0x0Cu) != 0u) {
        return;
    }
    ew_w32(ewram, r5 + 0x0Cu, 1u);
    calls->biosDivRem(ctx, value, 100, &hundreds, &rem100);
    calls->biosDivRem(ctx, rem100, 10, &tens, &ones);
    mask = 0xFFFFFFFFu;
    if ((u32)hundreds < 32u) {
        mask &= ~(0x80000000u >> (u32)hundreds);
    }
    if (tens != 0 || hundreds != 0) {
        u32 sh = (u32)tens + 3u;
        if (sh < 32u) {
            mask &= ~(0x80000000u >> sh);
        }
    }
    {
        u32 sh = (u32)ones + 13u;
        if (sh < 32u) {
            mask &= ~(0x80000000u >> sh);
        }
    }
    calls->setSubOamMask(ctx, mask);
}

/* RS 0x0810C420 / BM 0x0810C434 (sub_0810C420)
 * Calls 0x08002E10, 0x0800283C, 0x08002FE2, sets [r7+8] = 0x80 + dat_0810C454[[r5+4]-8],
 * clears [r7+0x0A], then calls 0x08002E80(1).
 */
void RomGbaObjInitSpriteRowCb(u8 *ewram, u32 r5, u32 r7,
                              const struct RomGbaObjInitSpriteRowCalls *calls, void *ctx) {
    static const u16 rowOffsets[8] = {
        0x00u, 0x10u, 0x20u, 0x30u, 0x40u, 0x50u, 0x60u, 0x70u,
    };
    u32 idx;

    if (!ewram || !calls || !ew_ok(r5 + 4u, 1u, 1u) || !ew_ok(r7 + 8u, 3u, 2u)) {
        return;
    }
    if (calls->call2E10) {
        calls->call2E10(ctx);
    }
    if (calls->call283C) {
        calls->call283C(ctx);
    }
    if (calls->call2FE2) {
        calls->call2FE2(ctx);
    }
    idx = (ew_r8(ewram, r5 + 4u) - 8u) & 0xFFu;
    if (idx < 8u) {
        ew_w16(ewram, r7 + 8u, 0x80u + (u32)rowOffsets[idx]);
    }
    ew_w8(ewram, r7 + 0x0Au, 0u);
    if (calls->call2E80) {
        calls->call2E80(ctx, 1u);
    }
}

/* RS 0x0810CD98 / BM 0x0810CDAC (sub_0810CD98)
 * Reads byte at fixed EWRAM 0x020014C0 + idx * 4 + 1 and returns it in r0.
 */
u32 RomGbaSlotTable14C0GetByte1(const u8 *ewram, u32 idx) {
    u32 addr = 0x020014C0u + (idx * 4u) + 1u;

    if (!ewram || !ew_ok(addr, 1u, 1u)) {
        return 0u;
    }
    return ew_r8(ewram, addr);
}
