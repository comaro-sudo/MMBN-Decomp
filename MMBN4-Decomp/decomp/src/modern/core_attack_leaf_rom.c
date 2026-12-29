/*
 * core_attack_leaf_rom.c — EWRAM + callback ROM-traced battle-object helpers
 * for chip attacks, HUD banners/popups, and effect spawns (cprep84).
 *
 * Traced directly from MMBN4 US Red Sun / Blue Moon disassembly:
 *   0x08015ABC / 0x08015ABC  RomGbaHudPopupAllocCb
 *   0x0800D406 / 0x0800D406  RomGbaChipAttackCb
 *   0x080E2D26 / 0x080E2D32  RomGbaChipNaviStepCb
 *   0x080E33D4 / 0x080E33E0  RomGbaExplosionsSpawnCb
 *   0x080E69BC / 0x080E69C8  RomGbaWindEnd
 *   0x08044AEC / 0x08044AF4  RomGbaFreeTournamentIsActive
 *   0x080E2140 / 0x080E214C  RomGbaStatusFxSpawnCb
 *   0x080164B4 / 0x080164B4  RomGbaChipNameBannerOpenCb
 *   0x0801650C / 0x0801650C  RomGbaChipNameBannerSetupCb
 *   0x080167C0 / 0x080167C0  RomGbaHudCounterPopupAllocCb
 *   0x0800E328 / 0x0800E328  RomGbaBattleAiStepDispatchCb
 *   0x080CD81E / 0x080CD82A  RomGbaRegionSpawnFrozenCb
 *   0x080CCF34 / 0x080CCF40  RomGbaCompanionSpawnCb
 *   0x080E2DCC / 0x080E2DD8  RomGbaBattleObjFreezeAllCb
 *   0x080E5020 / 0x080E502C  RomGbaAttackFxSpawn28Cb
 */

#include "core_ewram_rom.h"

#define ROM_BASE_ADDR 0x08000000u

static inline int rom_ok(u32 addr, u32 len, u32 romSize) {
    return addr >= ROM_BASE_ADDR && len <= romSize && (addr - ROM_BASE_ADDR) <= romSize - len;
}

static inline u32 rom_r8(const u8 *rom, u32 addr) {
    return rom[addr - ROM_BASE_ADDR];
}

static inline u32 rom_r16(const u8 *rom, u32 addr) {
    u32 o = addr - ROM_BASE_ADDR;
    return (u32)rom[o] | ((u32)rom[o + 1u] << 8);
}

static inline u32 rom_r32(const u8 *rom, u32 addr) {
    u32 o = addr - ROM_BASE_ADDR;
    return (u32)rom[o] | ((u32)rom[o + 1u] << 8) | ((u32)rom[o + 2u] << 16) | ((u32)rom[o + 3u] << 24);
}

/* 0x08015ABC (RS/BM): HudPopupAlloc
 * Scans 3 x 0x14-byte slots at 0x0203DC90..0x0203DCCC for free slot (byte[0]&1==0).
 * Populates slot, calls sub_0801599C(4), returns 0; or returns 1 if full. */
u32 RomGbaHudPopupAllocCb(u8 *ewram, u32 arg0, u32 arg1, u32 r5,
                          const struct RomGbaHudPopupAllocCalls *calls, void *ctx) {
    u32 slot;
    if (!ewram || !calls || !calls->hudFlagSet || !ew_ok(r5, 0x26u, 2u)) {
        return 1u;
    }
    for (slot = 0x0203DC90u; slot != 0x0203DCCCu; slot += 0x14u) {
        if ((ew_r8(ewram, slot) & 1u) == 0u) {
            ew_w8(ewram, slot, 3u);
            ew_w32(ewram, slot + 8u, arg0);
            ew_w32(ewram, slot + 0x0Cu, arg1);
            ew_w8(ewram, slot + 1u, ew_r8(ewram, r5 + 0x0Fu));
            ew_w16(ewram, slot + 2u, ew_r16(ewram, r5 + 0x24u));
            ew_w32(ewram, slot + 0x10u, 0x0B0B0B0Bu);
            ew_w32(ewram, slot + 4u, r5);
            calls->hudFlagSet(ctx, 4u);
            return 0u;
        }
    }
    return 1u;
}

/* 0x0800D406 (RS/BM): BN4_CHIP_ATTACK
 * Writes chipId to r7[+0x14], looks up chip via sub_080190D0, copies attack
 * metadata into r7[+0x02..+0x0F], and returns chip[+0x0B] in r0. */
u32 RomGbaChipAttackCb(u8 *ewram, const u8 *rom, u32 romSize, u32 chipId, u32 r7,
                       const struct RomGbaChipAttackCalls *calls, void *ctx) {
    u32 chipAddr, b4;
    if (!ewram || !rom || !calls || !calls->getChip || !ew_ok(r7, 0x16u, 2u)) {
        return 0u;
    }
    ew_w16(ewram, r7 + 0x14u, chipId);
    chipAddr = calls->getChip(ctx, chipId);
    if (!rom_ok(chipAddr, 0x1Cu, romSize)) {
        return 0u;
    }
    ew_w32(ewram, r7 + 0x0Cu, rom_r32(rom, chipAddr + 0x10u));
    ew_w32(ewram, r7 + 8u, (rom_r8(rom, chipAddr + 0x0Au) << 16) + rom_r16(rom, chipAddr + 0x1Au));
    ew_w8(ewram, r7 + 5u, rom_r8(rom, chipAddr + 0x14u));
    ew_w16(ewram, r7 + 6u, 0u);
    ew_w8(ewram, r7 + 3u, rom_r8(rom, chipAddr + 0x0Cu));
    b4 = rom_r8(rom, chipAddr + 4u);
    ew_w8(ewram, r7 + 2u, b4);
    ew_w8(ewram, r7 + 4u, b4);
    return rom_r8(rom, chipAddr + 0x0Bu);
}

/* 0x080E2D26 (RS) / 0x080E2D32 (BM): BN4_CHIP_NAVI_STEP
 * Spawns kind-4 object type 0x0C via sub_08003344, assigns side/stepKind and
 * owner from sl[0x18]->[0x44 + xorBattleSide(side)*4]. Returns spawned addr in r0. */
u32 RomGbaChipNaviStepCb(u8 *ewram, u32 slAddr, u32 side, u32 stepKind, u32 r2, u32 r3, u32 r4,
                         const struct RomGbaChipNaviStepCalls *calls, void *ctx) {
    u32 obj, idx, btlPtr, owner;
    if (!ewram || !calls || !calls->spawnKind4 || !calls->xorBattleSide) {
        return 0u;
    }
    obj = calls->spawnKind4(ctx, 0x0Cu, stepKind, r2, r3, r4);
    if (obj == 0u || !ew_ok(obj, 0x50u, 4u)) {
        return obj;
    }
    ew_w8(ewram, obj + 0x16u, side);
    ew_w8(ewram, obj + 7u, stepKind);
    idx = calls->xorBattleSide(ctx, side);
    if (ew_ok(slAddr + 0x18u, 4u, 4u)) {
        btlPtr = ew_r32(ewram, slAddr + 0x18u);
        if (ew_ok(btlPtr + 0x44u + (idx << 2), 4u, 4u)) {
            owner = ew_r32(ewram, btlPtr + 0x44u + (idx << 2));
            ew_w32(ewram, obj + 0x4Cu, owner);
            if (ew_ok(owner + 4u, 1u, 1u)) {
                ew_w8(ewram, obj + 4u, ew_r8(ewram, owner + 4u));
            }
        }
    }
    return obj;
}

/* 0x080E33D4 (RS) / 0x080E33E0 (BM): BN4_EXPLOSIONS_SPAWN
 * Spawns kind-4 object type 0x11 via sub_08003344 and sets obj[+0x4C] = r5.
 * Returns spawned addr in r0. */
u32 RomGbaExplosionsSpawnCb(u8 *ewram, u32 r1, u32 r2, u32 r3, u32 r4, u32 r5,
                            const struct RomGbaKind4SpawnCalls *calls, void *ctx) {
    u32 obj;
    if (!ewram || !calls || !calls->spawnKind4) {
        return 0u;
    }
    obj = calls->spawnKind4(ctx, 0x11u, r1, r2, r3, r4);
    if (obj != 0u && ew_ok(obj + 0x4Cu, 4u, 4u)) {
        ew_w32(ewram, obj + 0x4Cu, r5);
    }
    return obj;
}

/* 0x080E69BC (RS) / 0x080E69C8 (BM): BN4_WIND_END
 * Sets obj[+8] = 8 and obj[+0x60] = 0. Leaves r0 = objAddr. */
void RomGbaWindEnd(u8 *ewram, u32 objAddr) {
    if (!ewram || !ew_ok(objAddr + 8u, 4u, 4u) || !ew_ok(objAddr + 0x60u, 4u, 4u)) {
        return;
    }
    ew_w32(ewram, objAddr + 8u, 8u);
    ew_w32(ewram, objAddr + 0x60u, 0u);
}

/* 0x08044AEC (RS) / 0x08044AF4 (BM): FreeTournamentIsActive
 * Returns *(u8*)0x020015E1 in r0 (and sets CPSR Z). */
u32 RomGbaFreeTournamentIsActive(const u8 *ewram) {
    if (!ewram) {
        return 0u;
    }
    return ew_r8(ewram, 0x020015E1u);
}

/* 0x080E2140 (RS) / 0x080E214C (BM): StatusFxSpawn
 * Spawns kind-4 object type 4 via sub_08003344, sets obj[+0x4C]=r5 and
 * obj[+0x16]=r5[+0x16]. Returns spawned addr in r0. */
u32 RomGbaStatusFxSpawnCb(u8 *ewram, u32 r1, u32 r2, u32 r3, u32 r4, u32 r5,
                          const struct RomGbaKind4SpawnCalls *calls, void *ctx) {
    u32 obj;
    if (!ewram || !calls || !calls->spawnKind4) {
        return 0u;
    }
    obj = calls->spawnKind4(ctx, 4u, r1, r2, r3, r4);
    if (obj != 0u && ew_ok(obj + 0x4Cu, 4u, 4u) && ew_ok(r5 + 0x16u, 1u, 1u)) {
        ew_w32(ewram, obj + 0x4Cu, r5);
        ew_w8(ewram, obj + 0x16u, ew_r8(ewram, r5 + 0x16u));
    }
    return obj;
}

/* 0x080164B4 (RS/BM): ChipNameBannerOpen
 * Clears existing 0x8000 banner if active, calls sub_0801650C on 0x02037CF0,
 * and enables HUD flags 0x8000 on success. Returns 0=ok, 1=failed in r0. */
u32 RomGbaChipNameBannerOpenCb(const u8 *ewram, const u8 *rom, u32 romSize,
                               u32 chipId, u32 dmg, u32 bonus, u32 sideIdx,
                               const struct RomGbaChipNameBannerOpenCalls *calls, void *ctx) {
    u32 sideSlot;
    if (!ewram || !calls || !calls->hudFlagClear || !calls->oamSlotFree ||
        !calls->bannerSetup || !calls->hudFlagSet || !calls->hudDirtySet) {
        return 1u;
    }
    if ((ew_r32(ewram, 0x020363F0u + 0x48u) & 0x8000u) != 0u) {
        calls->hudFlagClear(ctx, 0x8000u);
        if (ew_r8(ewram, 0x02037CF0u) != 0x0Cu) {
            calls->oamSlotFree(ctx, ew_r8(ewram, 0x02037CF6u));
        }
    }
    if (rom && rom_ok(0x08016508u + sideIdx, 1u, romSize)) {
        sideSlot = rom_r8(rom, 0x08016508u + sideIdx);
    } else {
        sideSlot = (sideIdx == 1u) ? 3u : 0u;
    }
    if (calls->bannerSetup(ctx, chipId, dmg, bonus, 1u, sideSlot, 0x02037CF0u) == 1u) {
        return 1u;
    }
    calls->hudFlagSet(ctx, 0x8000u);
    calls->hudDirtySet(ctx, 0x8000u);
    return 0u;
}

/* 0x0801650C (RS/BM): ChipNameBannerSetup
 * Initializes banner struct at r5, allocates OAM slot, renders chip name +
 * optional damage/bonus BCD digits, queues palette/tile DMAs. Returns 0=ok, 1=no OAM. */
u32 RomGbaChipNameBannerSetupCb(u8 *ewram, const u8 *rom, u32 romSize,
                                u32 chipId, u32 dmg, u32 bonus, u32 sideFlag, u32 bannerKind, u32 r5,
                                const struct RomGbaChipNameBannerSetupCalls *calls, void *ctx) {
    u32 oamSlot, namePtr, ewBuf = 0u, vramDst = 0u, fontAddr, palSrc, chipAddr, total, x;
    if (!ewram || !rom || !calls || !calls->oamSlotAlloc || !calls->oamSlotInit ||
        !calls->getChipNamePtr || !calls->getBannerVramBufs || !calls->drawBannerText ||
        !calls->getChip || !calls->bcdConvert || !calls->countBcdDigits ||
        !calls->drawBannerDigits || !calls->dmaPushMode2 || !calls->dmaPushListMode2 ||
        !ew_ok(r5, 0x10u, 4u)) {
        return 1u;
    }
    ew_w8(ewram, r5 + 8u, bannerKind);
    ew_w8(ewram, r5 + 7u, 0u);
    ew_w8(ewram, r5 + 0u, 0u);
    ew_w8(ewram, r5 + 1u, 0u);
    ew_w16(ewram, r5 + 0x0Au, 0u);
    ew_w8(ewram, r5 + 0x0Cu, 0u);
    ew_w8(ewram, r5 + 3u, 0x20u);
    ew_w16(ewram, r5 + 4u, chipId);

    oamSlot = calls->oamSlotAlloc(ctx);
    if (oamSlot == 0xFFu) {
        return 1u;
    }
    ew_w8(ewram, r5 + 6u, oamSlot);
    calls->oamSlotInit(ctx, 0u, 0x40u, 0xD0u, oamSlot);
    namePtr = calls->getChipNamePtr(ctx, chipId);
    calls->getBannerVramBufs(ctx, sideFlag, &ewBuf, &vramDst);
    fontAddr = rom_ok(0x08016670u, 4u, romSize) ? rom_r32(rom, 0x08016670u) : 0x0868DF5Cu;
    ew_w8(ewram, r5 + 9u, calls->drawBannerText(ctx, namePtr, ewBuf, vramDst, 8u, 1u, fontAddr, 0u));

    chipAddr = calls->getChip(ctx, chipId);
    if (rom_ok(chipAddr + 9u, 1u, romSize) && (rom_r8(rom, chipAddr + 9u) & 2u) != 0u) {
        if ((dmg & 0x8000u) != 0u) {
            dmg &= ~0x8000u;
            ew_w8(ewram, r5 + 0x0Cu, 1u);
        }
        dmg &= ~0x4000u;
        if (dmg != 0u) {
            u32 bcd1 = calls->bcdConvert(ctx, dmg);
            u32 d1 = calls->countBcdDigits(ctx, bcd1);
            u32 packed1 = bcd1 | (0x0000AAAAu << (d1 << 2));
            u32 vram1 = (sideFlag == 1u) ? 0x060172E0u : 0x06016E60u;
            ew_w8(ewram, r5 + 0x0Au, d1);
            calls->drawBannerDigits(ctx, packed1, vram1);
            if (bonus != 0u) {
                u32 bcd2 = calls->bcdConvert(ctx, bonus);
                u32 d2 = calls->countBcdDigits(ctx, bcd2);
                u32 packed2 = bcd2 | (0x0000AAABu << (d2 << 2));
                u32 vram2 = (sideFlag == 1u) ? 0x060173E0u : 0x06016F60u;
                ew_w8(ewram, r5 + 0x0Bu, d2 + 1u);
                calls->drawBannerDigits(ctx, packed2, vram2);
            }
        }
    }

    total = ew_r8(ewram, r5 + 9u) + ew_r8(ewram, r5 + 0x0Au) + ew_r8(ewram, r5 + 0x0Bu);
    x = ((0x0Fu - total) << 2) + sideFlag * 0x78u - ((ew_r8(ewram, r5 + 0x0Cu) << 4) * sideFlag);
    ew_w8(ewram, r5 + 2u, x & 0xFFu);

    palSrc = rom_ok(0x08016660u, 4u, romSize) ? rom_r32(rom, 0x08016660u) : 0x08750E80u;
    calls->dmaPushMode2(ctx, palSrc, 0x030027A0u, 0x20u);
    calls->dmaPushListMode2(ctx, 0x08016680u);
    return 0u;
}

/* 0x080167C0 (RS/BM): HudCounterPopupAlloc
 * Scans 3 x 0x10-byte slots at 0x0203BE40 for byte[0]==0, computes offset from
 * sub_08011878(r5[+0x0F]) and sub_0800AB88(r5). Both paths leave r0 = 1. */
u32 RomGbaHudCounterPopupAllocCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r5,
                                 const struct RomGbaHudCounterPopupAllocCalls *calls, void *ctx) {
    u32 i, slot = 0x0203BE40u;
    if (!ewram || !rom || !calls || !calls->getActorMeta || !calls->getSideDir || !ew_ok(r5 + 0x0Fu, 1u, 1u)) {
        return 1u;
    }
    for (i = 0u; i < 3u; i++, slot += 0x10u) {
        if (ew_r8(ewram, slot) == 0u) {
            u32 metaAddr = calls->getActorMeta(ctx, ew_r8(ewram, r5 + 0x0Fu));
            s32 dir = calls->getSideDir(ctx, r5);
            if (rom_ok(metaAddr + 8u, 2u, romSize)) {
                s32 xOff = (s32)(s8)rom_r8(rom, metaAddr + 8u) * dir - 8;
                s32 yOff = -(s32)rom_r8(rom, metaAddr + 9u);
                ew_w32(ewram, slot + 4u, (u32)xOff);
                ew_w32(ewram, slot + 8u, (u32)yOff);
            }
            ew_w32(ewram, slot + 0x0Cu, r5);
            ew_w8(ewram, slot, 1u);
            return 1u;
        }
    }
    return 1u;
}

/* 0x0800E328 (RS/BM): BattleAiStepDispatch
 * Loads r6=r5[+0x58], r7=r6[+0x50], idx=r7[+1], indirectly calls dat_0800E340[idx]. */
void RomGbaBattleAiStepDispatchCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r5,
                                  const struct RomGbaBattleAiStepDispatchCalls *calls, void *ctx) {
    u32 r6, r7, idx, target;
    if (!ewram || !rom || !calls || !calls->indirectFn || !ew_ok(r5 + 0x58u, 4u, 4u)) {
        return;
    }
    r6 = ew_r32(ewram, r5 + 0x58u);
    if (!ew_ok(r6 + 0x50u, 4u, 4u)) {
        return;
    }
    r7 = ew_r32(ewram, r6 + 0x50u);
    if (!ew_ok(r7 + 1u, 1u, 1u)) {
        return;
    }
    idx = ew_r8(ewram, r7 + 1u);
    if (!rom_ok(0x0800E340u + idx, 4u, romSize)) {
        return;
    }
    target = rom_r32(rom, 0x0800E340u + idx);
    calls->indirectFn(ctx, target, r5, r6, r7);
}

/* 0x080CD81E (RS) / 0x080CD82A (BM): BN4_REGION_SPAWN_FROZEN
 * Calls sub_080CD7E2; if non-zero, sets bit 4 (0x10) on obj[0]. Returns obj in r0. */
u32 RomGbaRegionSpawnFrozenCb(u8 *ewram, u32 r0, u32 r1, u32 r2, u32 r3, u32 r4, u32 r5, u32 r6, u32 r7,
                              const struct RomGbaRegionSpawnFrozenCalls *calls, void *ctx) {
    u32 obj;
    if (!ewram || !calls || !calls->spawnRegion) {
        return 0u;
    }
    obj = calls->spawnRegion(ctx, r0, r1, r2, r3, r4, r5, r6, r7);
    if (obj != 0u && ew_ok(obj, 1u, 1u)) {
        ew_w8(ewram, obj, ew_r8(ewram, obj) | 0x10u);
    }
    return obj;
}

/* 0x080CCF34 (RS) / 0x080CCF40 (BM): BN4_COMPANION_SPAWN
 * Spawns kind-1 object type 0x5C via sub_080032B8; if non-zero, copies owner/side
 * and sets bit 2 (0x04) on obj[0]. Returns obj in r0. */
u32 RomGbaCompanionSpawnCb(u8 *ewram, u32 r1, u32 r2, u32 r3, u32 r4, u32 r5,
                           const struct RomGbaCompanionSpawnCalls *calls, void *ctx) {
    u32 obj;
    if (!ewram || !calls || !calls->spawnKind1) {
        return 0u;
    }
    obj = calls->spawnKind1(ctx, 0x5Cu, r1, r2, r3, r4);
    if (obj != 0u && ew_ok(obj, 0x50u, 4u) && ew_ok(r5 + 0x16u, 1u, 1u)) {
        ew_w32(ewram, obj + 0x4Cu, r5);
        ew_w8(ewram, obj + 0x16u, ew_r8(ewram, r5 + 0x16u));
        ew_w8(ewram, obj, ew_r8(ewram, obj) | 4u);
    }
    return obj;
}

/* 0x080E2DCC (RS) / 0x080E2DD8 (BM): BattleObjFreezeAll
 * Sets freeze bit (0x02) on obj and its sub-objects, calls sub-freeze helpers
 * (0x080E2656, 0x08007EFA, 0x08015E78, 0x080E22B2, 0x080CD2A2) in asm order. */
void RomGbaBattleObjFreezeAllCb(u8 *ewram, u32 objAddr,
                                const struct RomGbaBattleObjFreezeAllCalls *calls, void *ctx) {
    u32 p54, p50, p6c, p70, p58, sub58, sub60;
    if (!ewram || !calls || !calls->freezeSub50 || !calls->xorBattleSide ||
        !calls->hudDirtySet || !calls->freezeSub58 || !calls->freezeSub60 ||
        !ew_ok(objAddr, 0x5Cu, 4u)) {
        return;
    }
    p54 = ew_r32(ewram, objAddr + 0x54u);
    ew_w8(ewram, objAddr, ew_r8(ewram, objAddr) | 2u);
    p50 = ew_r32(ewram, objAddr + 0x50u);
    if (p50 != 0u) {
        calls->freezeSub50(ctx, p50);
    }
    if (ew_ok(p54 + 0x6Cu, 8u, 4u)) {
        p6c = ew_r32(ewram, p54 + 0x6Cu);
        if (p6c != 0u && ew_ok(p6c, 1u, 1u)) {
            ew_w8(ewram, p6c, ew_r8(ewram, p6c) | 2u);
        }
        p70 = ew_r32(ewram, p54 + 0x70u);
        if (p70 != 0u && ew_ok(p70, 1u, 1u)) {
            ew_w8(ewram, p70, ew_r8(ewram, p70) | 2u);
        }
    }
    if (calls->xorBattleSide(ctx, ew_r8(ewram, objAddr + 0x16u)) != 1u) {
        calls->hudDirtySet(ctx, 8u);
    }
    p58 = ew_r32(ewram, objAddr + 0x58u);
    if (ew_ok(p58 + 0x58u, 0x0Cu, 4u)) {
        sub58 = ew_r32(ewram, p58 + 0x58u);
        if (sub58 != 0u) {
            calls->freezeSub58(ctx, sub58);
        }
        sub60 = ew_r32(ewram, p58 + 0x60u);
        if (sub60 != 0u) {
            calls->freezeSub60(ctx, sub60);
        }
    }
}

/* 0x080E5020 (RS) / 0x080E502C (BM): AttackFxSpawn28
 * Spawns kind-4 object type 0x28 via sub_08003344; if non-zero, stores r5/r6/r7
 * at +0x4C/+0x60/+0x64 and copies side from r5[+0x16]. Returns obj in r0. */
u32 RomGbaAttackFxSpawn28Cb(u8 *ewram, u32 r1, u32 r2, u32 r3, u32 r4, u32 r5, u32 r6, u32 r7,
                            const struct RomGbaKind4SpawnCalls *calls, void *ctx) {
    u32 obj;
    if (!ewram || !calls || !calls->spawnKind4) {
        return 0u;
    }
    obj = calls->spawnKind4(ctx, 0x28u, r1, r2, r3, r4);
    if (obj != 0u && ew_ok(obj, 0x68u, 4u) && ew_ok(r5 + 0x16u, 1u, 1u)) {
        ew_w32(ewram, obj + 0x4Cu, r5);
        ew_w32(ewram, obj + 0x60u, r6);
        ew_w32(ewram, obj + 0x64u, r7);
        ew_w8(ewram, obj + 0x16u, ew_r8(ewram, r5 + 0x16u));
    }
    return obj;
}
