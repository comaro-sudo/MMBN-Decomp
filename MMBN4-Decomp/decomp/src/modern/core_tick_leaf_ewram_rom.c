/*
 * core_tick_leaf_ewram_rom.c — EWRAM + callback ROM-traced overlay, screen-effect,
 * cutscene-camera, battle record, mystery-data, reward and completion-star routines (cprep83).
 *
 * Traced directly from MMBN4 US Red Sun / Blue Moon disassembly:
 *   0x0800265A / 0x0800265A  RomGbaScreenFxUpdateCb
 *   0x0800389E / 0x0800389E  RomGbaOverlayTaskUpdateCb
 *   0x08003878 / 0x08003878  RomGbaOverlayTaskPause
 *   0x0800388E / 0x0800388E  RomGbaOverlayTaskResume
 *   0x08005B54 / 0x08005B54  RomGbaScreenFadeClearChannelCb
 *   0x0802C0F0 / 0x0802C0F4  RomGbaCsCamReadU8
 *   0x0802C104 / 0x0802C108  RomGbaCsCamReadU16
 *   0x0802C112 / 0x0802C116  RomGbaCsCamReadS16
 *   0x0802C124 / 0x0802C128  RomGbaCsCamReadU32
 *   0x0802BFA2 / 0x0802BFA6  RomGbaCutsceneCamEaseDelta
 *   0x080078D8 / 0x080078D8  RomGbaBattlePauseSet
 *   0x08007EEC / 0x08007EEC  RomGbaBattleGetModeFlags
 *   0x080083E8 / 0x080083E8  RomGbaBattleFindBossIndex
 *   0x080084DC / 0x080084DC  RomGbaBattleEval3RoundMatch
 *   0x0800B990 / 0x0800B990  RomGbaNaviPaletteBaseStepCb
 *   0x0800BD48 / 0x0800BD48  RomGbaBattleLoadFormLoadoutCb
 *   0x080ADE48 / 0x080ADE54  RomGbaMysteryDataGetSlot
 *   0x080ADF5C / 0x080ADF68  RomGbaMysteryDataContentByteOffsetCb
 *   0x080F5EC4 / 0x080F5ED0  RomGbaRewardRowForEncounterCb
 *   0x08000D28 / 0x08000D28  RomGbaGetCompletionStarsCb
 *   0x08002FF8 / 0x08002FF8  RomGbaSpriteObjSetSubOamBit
 */

#include "core_ewram_rom.h"

#define ROM_BASE_ADDR 0x08000000u

static inline int rom_ok(u32 addr, u32 len, u32 romSize) {
    return addr >= ROM_BASE_ADDR && len <= romSize && (addr - ROM_BASE_ADDR) <= romSize - len;
}

static inline u32 rom_r8(const u8 *rom, u32 addr) {
    return rom[addr - ROM_BASE_ADDR];
}

static inline u32 rom_r32(const u8 *rom, u32 addr) {
    u32 o = addr - ROM_BASE_ADDR;
    return (u32)rom[o] | ((u32)rom[o + 1u] << 8) | ((u32)rom[o + 2u] << 16) | ((u32)rom[o + 3u] << 24);
}

static inline int bus_r8(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr, u32 *out) {
    if (ewram && ew_ok(addr, 1u, 1u)) {
        *out = ew_r8(ewram, addr);
        return 1;
    }
    if (rom && rom_ok(addr, 1u, romSize)) {
        *out = rom_r8(rom, addr);
        return 1;
    }
    return 0;
}

/* 0x0800265A (RS/BM): ScreenEffect_Update
 * If *(u8*)0x0200AAC0 != 0, indirectly calls *(u32*)0x0200AAC4 with r5=0x0200AAC0. */
void RomGbaScreenFxUpdateCb(const u8 *ewram,
                            const struct RomGbaScreenFxUpdateCalls *calls, void *ctx) {
    u32 fnAddr;
    if (!ewram || !calls || !calls->indirectFn) {
        return;
    }
    if (ew_r8(ewram, 0x0200AAC0u) == 0u) {
        return;
    }
    fnAddr = ew_r32(ewram, 0x0200AAC4u);
    calls->indirectFn(ctx, fnAddr, 0x0200AAC0u);
}

/* 0x0800389E (RS/BM): OverlayTask_Update
 * If *(u8*)0x020004D0 != 0 and bit 7 is clear, reads taskId at 0x020004D1,
 * indexes dat_0800377C (0x10-byte rows), and indirectly calls *(u32*)row with r5, r7. */
void RomGbaOverlayTaskUpdateCb(const u8 *ewram, const u8 *rom, u32 romSize,
                               const struct RomGbaOverlayTaskUpdateCalls *calls, void *ctx) {
    u32 flags, taskId, rowAddr, fnAddr;
    if (!ewram || !rom || !calls || !calls->indirectFn) {
        return;
    }
    flags = ew_r8(ewram, 0x020004D0u);
    if (flags == 0u || (flags & 0x80u) != 0u) {
        return;
    }
    taskId = ew_r8(ewram, 0x020004D1u);
    rowAddr = 0x0800377Cu + taskId * 0x10u;
    if (!rom_ok(rowAddr, 4u, romSize)) {
        return;
    }
    fnAddr = rom_r32(rom, rowAddr);
    calls->indirectFn(ctx, fnAddr, 0x020004D0u, rowAddr);
}

/* 0x08003878 (RS/BM): OverlayTask_Pause
 * If *(u8*)0x020004D0 != 0, sets bit 7 (0x80). */
void RomGbaOverlayTaskPause(u8 *ewram) {
    u32 v;
    if (!ewram) {
        return;
    }
    v = ew_r8(ewram, 0x020004D0u);
    if (v != 0u) {
        ew_w8(ewram, 0x020004D0u, v | 0x80u);
    }
}

/* 0x0800388E (RS/BM): OverlayTask_Resume
 * Clears bit 7 (& 0x7F) on *(u8*)0x020004D0. */
void RomGbaOverlayTaskResume(u8 *ewram) {
    if (!ewram) {
        return;
    }
    ew_w8(ewram, 0x020004D0u, ew_r8(ewram, 0x020004D0u) & 0x7Fu);
}

/* 0x08005B54 (RS/BM): ScreenFadeClearChannel (channel 0)
 * Branches to 0x08005B5E with r0=0, r5=0x0200A7A0; calls sub_08005BB4(0, 0x0200A7A0)
 * then ZeroFillByWord(0x0200A7A0, 0x20). */
void RomGbaScreenFadeClearChannelCb(const struct RomGbaScreenFadeClearChannelCalls *calls, void *ctx) {
    if (!calls || !calls->disableChannel || !calls->zeroFillByWord) {
        return;
    }
    calls->disableChannel(ctx, 0u, 0x0200A7A0u);
    calls->zeroFillByWord(ctx, 0x0200A7A0u, 0x20u);
}

/* 0x0802C0F0 (RS) / 0x0802C0F4 (BM): CsCamReadU8
 * Reads u8 at (baseAddr + off). Returns value in r0. */
u32 RomGbaCsCamReadU8(const u8 *ewram, const u8 *rom, u32 romSize, u32 off, u32 baseAddr) {
    u32 b0 = 0u;
    if (!bus_r8(ewram, rom, romSize, baseAddr + off, &b0)) {
        return 0u;
    }
    return b0;
}

/* 0x0802C104 (RS) / 0x0802C108 (BM): CsCamReadU16
 * Reads unaligned little-endian u16 at (baseAddr + off). Returns value in r0. */
u32 RomGbaCsCamReadU16(const u8 *ewram, const u8 *rom, u32 romSize, u32 off, u32 baseAddr) {
    u32 b0 = 0u, b1 = 0u;
    u32 addr = baseAddr + off;
    if (!bus_r8(ewram, rom, romSize, addr, &b0) ||
        !bus_r8(ewram, rom, romSize, addr + 1u, &b1)) {
        return 0u;
    }
    return b0 | (b1 << 8);
}

/* 0x0802C112 (RS) / 0x0802C116 (BM): CsCamReadS16
 * Reads unaligned little-endian s16 at (baseAddr + off). Returns sign-extended s32 in r0. */
s32 RomGbaCsCamReadS16(const u8 *ewram, const u8 *rom, u32 romSize, u32 off, u32 baseAddr) {
    u32 v = RomGbaCsCamReadU16(ewram, rom, romSize, off, baseAddr);
    return (s32)(s16)(u16)v;
}

/* 0x0802C124 (RS) / 0x0802C128 (BM): CsCamReadU32
 * Reads unaligned little-endian u32 at (baseAddr + off). Returns value in r0. */
u32 RomGbaCsCamReadU32(const u8 *ewram, const u8 *rom, u32 romSize, u32 off, u32 baseAddr) {
    u32 b0 = 0u, b1 = 0u, b2 = 0u, b3 = 0u;
    u32 addr = baseAddr + off;
    if (!bus_r8(ewram, rom, romSize, addr, &b0) ||
        !bus_r8(ewram, rom, romSize, addr + 1u, &b1) ||
        !bus_r8(ewram, rom, romSize, addr + 2u, &b2) ||
        !bus_r8(ewram, rom, romSize, addr + 3u, &b3)) {
        return 0u;
    }
    return b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
}

/* 0x0802BFA2 (RS) / 0x0802BFA6 (BM): CutsceneCamEaseDelta
 * Pure arithmetic on r3 (returns eased delta in r3). Delegates to RomCutsceneCamEaseDelta. */
s32 RomGbaCutsceneCamEaseDelta(s32 delta) {
    return RomCutsceneCamEaseDelta(delta);
}

/* 0x080078D8 (RS/BM): BattlePauseSet
 * Sets *(u8*)(sl[0x40] + 9) = 1. Leaves r0 = 1. */
u32 RomGbaBattlePauseSet(u8 *ewram, u32 slAddr) {
    u32 savePtr;
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u)) {
        return 1u;
    }
    savePtr = ew_r32(ewram, slAddr + 0x40u);
    if (ew_ok(savePtr + 9u, 1u, 1u)) {
        ew_w8(ewram, savePtr + 9u, 1u);
    }
    return 1u;
}

/* 0x08007EEC (RS/BM): BattleGetModeFlags
 * Reads mode = *(u8*)(sl[0x18] + 0x0F), returns dat_08018787[mode] in r0. */
u32 RomGbaBattleGetModeFlags(const u8 *ewram, u32 slAddr) {
    u32 btlPtr;
    if (!ewram || !ew_ok(slAddr + 0x18u, 4u, 4u)) {
        return 0u;
    }
    btlPtr = ew_r32(ewram, slAddr + 0x18u);
    if (!ew_ok(btlPtr + 0x0Fu, 1u, 1u)) {
        return 0u;
    }
    return (u32)RomBattleGetModeFlags((u8)ew_r8(ewram, btlPtr + 0x0Fu));
}

/* 0x080083E8 (RS/BM): BattleFindBossIndex
 * Reads enc = *(u8*)(sl[0x18] + 0x60), searches 22-byte dat_0800840C.
 * Returns index 0..21 or 0xFF in r0. */
u32 RomGbaBattleFindBossIndex(const u8 *ewram, u32 slAddr) {
    u32 btlPtr;
    if (!ewram || !ew_ok(slAddr + 0x18u, 4u, 4u)) {
        return 0xFFu;
    }
    btlPtr = ew_r32(ewram, slAddr + 0x18u);
    if (!ew_ok(btlPtr + 0x60u, 1u, 1u)) {
        return 0xFFu;
    }
    return (u32)RomBattleFindBossIndex((u8)ew_r8(ewram, btlPtr + 0x60u));
}

/* 0x080084DC (RS/BM): BattleEval3RoundMatch
 * Reads (p0Wins, p1Wins, rounds) from sl[0x18] + {0x18, 0x19, 0x1A}.
 * Returns 1 (p0), -1 (p1), 2 (draw), or 0 (in progress) in r0. */
s32 RomGbaBattleEval3RoundMatch(const u8 *ewram, u32 slAddr) {
    u32 btlPtr;
    if (!ewram || !ew_ok(slAddr + 0x18u, 4u, 4u)) {
        return 0;
    }
    btlPtr = ew_r32(ewram, slAddr + 0x18u);
    if (!ew_ok(btlPtr + 0x18u, 3u, 1u)) {
        return 0;
    }
    return RomBattleEval3RoundMatch((u8)ew_r8(ewram, btlPtr + 0x18u),
                                    (u8)ew_r8(ewram, btlPtr + 0x19u),
                                    (u8)ew_r8(ewram, btlPtr + 0x1Au));
}

/* 0x0800B990 (RS/BM): NaviPaletteBaseStep
 * Calls sub_0800D7CA(r5, 0x23) for naviId, returns dat_0800B9B1[naviId] in r0. */
u32 RomGbaNaviPaletteBaseStepCb(const u8 *rom, u32 romSize, u32 r5,
                                const struct RomGbaNaviPaletteBaseStepCalls *calls, void *ctx) {
    u32 naviId;
    if (!calls || !calls->getNaviStatU8) {
        return 0u;
    }
    naviId = calls->getNaviStatU8(ctx, r5, 0x23u);
    if (rom && rom_ok(0x0800B9B1u + naviId, 1u, romSize)) {
        return rom_r8(rom, 0x0800B9B1u + naviId);
    }
    return (u32)RomNaviGetPaletteNumber((u8)naviId);
}

/* 0x0800BD48 (RS/BM): BattleLoadFormLoadout
 * Reads r4 = *(u32*)(r5 + 0x58), calls sub_0800D7CA(r5, 0x24) for form.
 * If form != 0: writes *(u32*)(dat_080184F0 + form*4) to *(u32*)(r4 + 0x0C).
 * If form == 0: calls sub_0800D7CA for offsets 9, 0x0A, 0x0C and populates r4. */
void RomGbaBattleLoadFormLoadoutCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r5,
                                   const struct RomGbaBattleLoadFormLoadoutCalls *calls, void *ctx) {
    u32 aiPtr, form;
    if (!ewram || !calls || !calls->getNaviStatU8 || !ew_ok(r5 + 0x58u, 4u, 4u)) {
        return;
    }
    aiPtr = ew_r32(ewram, r5 + 0x58u);
    if (!ew_ok(aiPtr, 0x10u, 4u)) {
        return;
    }
    form = calls->getNaviStatU8(ctx, r5, 0x24u);
    if (form != 0u) {
        u32 tblAddr = 0x080184F0u + (form << 2);
        if (rom && rom_ok(tblAddr, 4u, romSize)) {
            ew_w32(ewram, aiPtr + 0x0Cu, rom_r32(rom, tblAddr));
        }
        return;
    }
    ew_w8(ewram, aiPtr + 0x0Du, calls->getNaviStatU8(ctx, r5, 9u));
    ew_w8(ewram, aiPtr + 0x0Fu, calls->getNaviStatU8(ctx, r5, 0x0Au));
    ew_w8(ewram, aiPtr + 0x0Cu, 0xFFu);
    ew_w8(ewram, aiPtr + 0x0Eu, 0xFFu);
    ew_w8(ewram, aiPtr + 0x00u, calls->getNaviStatU8(ctx, r5, 0x0Cu));
}

/* 0x080ADE48 (RS) / 0x080ADE54 (BM): MysteryDataGetSlot
 * Returns sl[0x74] + (flagId - 0x0D00) * 2 in r0. */
u32 RomGbaMysteryDataGetSlot(const u8 *ewram, u32 slAddr, u32 flagId) {
    u32 base;
    if (!ewram || !ew_ok(slAddr + 0x74u, 4u, 4u)) {
        return 0u;
    }
    base = ew_r32(ewram, slAddr + 0x74u);
    return base + ((flagId - 0x0D00u) * 2u);
}

/* 0x080ADF5C (RS) / 0x080ADF68 (BM): MysteryDataGetContentTable
 * If kind == 5, calls GetPlaythrough (0x08000C44), clamps to 2, and returns
 * tableBaseAddr + pt * 68; else returns tableBaseAddr in r0. */
u32 RomGbaMysteryDataContentByteOffsetCb(u32 kind, u32 tableBaseAddr,
                                         const struct RomGbaMysteryDataContentTableCalls *calls, void *ctx) {
    s32 pt;
    if (kind != 5u) {
        return tableBaseAddr;
    }
    if (!calls || !calls->getPlaythrough) {
        return tableBaseAddr;
    }
    pt = (s32)calls->getPlaythrough(ctx);
    if (pt > 2) {
        pt = 2;
    }
    return tableBaseAddr + (u32)pt * 68u;
}

/* 0x080F5EC4 (RS) / 0x080F5ED0 (BM): BN4_REWARD_ROW_OF
 * Calls findBossIndex (0x080083E8); if valid boss (not 0xFF/0x14/0x15),
 * checks getKarmaOrTimer(0) <= 0x1D5 or checkBattleCond(0, 1) != 0 or
 * checkBattleCond(0, 2) != 0 to return bossIdx + 0x100, else defaultRow. */
u32 RomGbaRewardRowForEncounterCb(u32 defaultRow,
                                  const struct RomGbaRewardRowForEncounterCalls *calls, void *ctx) {
    u32 bossIdx;
    if (!calls || !calls->findBossIndex || !calls->getKarmaOrTimer || !calls->checkBattleCond) {
        return defaultRow;
    }
    bossIdx = calls->findBossIndex(ctx);
    if (bossIdx == 0xFFu || bossIdx == 0x14u || bossIdx == 0x15u) {
        return defaultRow;
    }
    if (calls->getKarmaOrTimer(ctx, 0u) <= 0x1D5) {
        return bossIdx + 0x100u;
    }
    if (calls->checkBattleCond(ctx, 0u, 1u) != 0u) {
        return bossIdx + 0x100u;
    }
    if (calls->checkBattleCond(ctx, 0u, 2u) != 0u) {
        return bossIdx + 0x100u;
    }
    return defaultRow;
}

/* 0x08000D28 (RS/BM): GetCompletionStars
 * Uses dat_08000DB4: RS soul flags 0x17..0x1C, BM soul flags 0x1D..0x22.
 * Returns count in r0 and writes bitmask (r1) to *outMask if non-NULL. */
u32 RomGbaGetCompletionStarsCb(u8 isBlueMoon, u32 *outMask,
                               const struct RomGbaGetCompletionStarsCalls *calls, void *ctx) {
    u32 count = 0u;
    u32 mask = 0u;
    u32 soulBase = (isBlueMoon != 0u) ? 0x1Du : 0x17u;
    u32 soulCount = 0u;
    u32 i;
    if (!calls || !calls->testEventFlagHL || !calls->testEventFlag ||
        !calls->getLibraryCountStandard || !calls->getLibraryCountMega ||
        !calls->getLibraryCountGiga || !calls->getLibraryCountPA) {
        if (outMask) {
            *outMask = 0u;
        }
        return 0u;
    }
    if (calls->testEventFlagHL(ctx, 5u, 0u) != 0u) {
        count++;
        mask |= 0x80u;
    }
    for (i = 0u; i < 6u; i++) {
        if (calls->testEventFlag(ctx, soulBase + i) != 0u) {
            soulCount++;
        }
    }
    if (soulCount == 6u) {
        count++;
        mask |= 0x40u;
    }
    if (calls->getLibraryCountStandard(ctx) == 0x96u) {
        count++;
        mask |= 0x20u;
    }
    if (calls->getLibraryCountMega(ctx) == 0x3Cu) {
        count++;
        mask |= 0x10u;
    }
    if (calls->getLibraryCountGiga(ctx) == 5u) {
        count++;
        mask |= 0x08u;
    }
    if (calls->getLibraryCountPA(ctx) == 0x1Eu) {
        count++;
        mask |= 0x04u;
    }
    if (calls->testEventFlagHL(ctx, 0u, 0x6Fu) != 0u) {
        count++;
        mask |= 0x02u;
    }
    if (outMask) {
        *outMask = mask;
    }
    return count;
}

/* 0x08002FF8 (RS/BM): SpriteObj_SetSubOamMask
 * Computes sub = r5 + (ew_r8(r5 + 2) & 0xF0), writes mask to *(u32*)(sub + 0x2C). */
void RomGbaSpriteObjSetSubOamBit(u8 *ewram, u32 mask, u32 r5) {
    u32 sub;
    if (!ewram || !ew_ok(r5 + 2u, 1u, 1u)) {
        return;
    }
    sub = r5 + (ew_r8(ewram, r5 + 2u) & 0xF0u);
    if (ew_ok(sub + 0x2Cu, 4u, 4u)) {
        ew_w32(ewram, sub + 0x2Cu, mask);
    }
}
