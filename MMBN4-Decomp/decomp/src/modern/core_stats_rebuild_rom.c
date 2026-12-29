#include "core_ewram_rom.h"

/*
 * core_stats_rebuild_rom.c (cprep64)
 *
 * ROM-traced save-stats rebuild 0x08035130 and all 14 callees:
 *   code_00.s (RS == BM):
 *     0x0800D67E  RomGbaSaveNaviStatsInitCb
 *     0x0800D6BE  RomGbaNaviStatsInitDefaultsCb
 *     0x0800D79A  RomGbaNaviStatSet16
 *   code_03.s (BM = RS + 8, verified against build/bm/bn4_bm.map):
 *     0x08035130 / 0x08035138  RomGbaSaveStatsRebuildCb
 *     0x08036CC0 / 0x08036CC8  RomGbaSaveStatsResetPreserve4Cb
 *     0x08041974 / 0x0804197C  RomGbaNaviCustApplyInstalledCb
 *     0x08041E50 / 0x08041E58  RomGbaModCardClearActive
 *     0x08041E5C / 0x08041E64  RomGbaModCardApplyActiveCb
 *     0x08041E6A / 0x08041E72  RomGbaModCardSetAndApplyCb
 *     0x08042A58 / 0x08042A60  RomGbaModCardApplyPostBugsCb
 *     0x08042A94 / 0x08042A9C  RomGbaModCardApplyPreBugsCb
 *     0x08042FC4 / 0x08042FCC  RomGbaHpBonusClear
 *     0x08046D9C / 0x08046DA4  RomGbaNaviCustGetProgramAddr
 *     0x08046DAC / 0x08046DB4  RomGbaNaviCustGetPlacedProgramAddr
 *     0x080477DC / 0x080477E4  RomGbaNaviCustClearBugTableCb
 */

static u8 sr_read_u8(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr)
{
    if (ewram && ew_ok(addr, 1u, 1u)) { return ew_r8(ewram, addr); }
    if (rom && addr >= 0x08000000u && (addr - 0x08000000u) < romSize) {
        return rom[addr - 0x08000000u];
    }
    return 0u;
}

/* 0x0800D79A (RS == BM): [[sl+0x78] + off] = (u16)val */
void RomGbaNaviStatSet16(u8 *ewram, u32 slAddr, u32 off, u16 val)
{
    u32 base;
    if (!ewram || !ew_ok(slAddr + 0x78u, 4u, 4u)) { return; }
    base = ew_r32(ewram, slAddr + 0x78u);
    if (ew_ok(base + off, 2u, 2u)) {
        ew_w16(ewram, base + off, val);
    }
}

/* 0x0800D6BE (RS == BM): ZeroFillByWord(statsAddr, 0x40) + NaviStats defaults */
void RomGbaNaviStatsInitDefaultsCb(u8 *ewram, u32 statsAddr,
                                   void (*zeroFillByWordFn)(void *ctx, u32 dstAddr, u32 size),
                                   void *ctx)
{
    if (!ewram || !ew_ok(statsAddr, 0x40u, 4u)) { return; }
    if (zeroFillByWordFn) {
        zeroFillByWordFn(ctx, statsAddr, 0x40u);
    }
    ew_w16(ewram, statsAddr + 0x36u, 500u);
    ew_w8(ewram, statsAddr + 0x0Au, 1u);
    ew_w8(ewram, statsAddr + 0x0Cu, 0xFFu);
    ew_w8(ewram, statsAddr + 0x0Eu, 0u);
    ew_w8(ewram, statsAddr + 0x0Fu, 0u);
    ew_w8(ewram, statsAddr + 0x0Du, 0u);
    ew_w8(ewram, statsAddr + 0x10u, 0x20u);
    ew_w8(ewram, statsAddr + 0x11u, 4u);
    ew_w8(ewram, statsAddr + 0x12u, 5u);
    ew_w8(ewram, statsAddr + 0x13u, 5u);
    ew_w8(ewram, statsAddr + 0x14u, 1u);
    ew_w8(ewram, statsAddr + 0x18u, 0u);
    ew_w8(ewram, statsAddr + 0x19u, 0u);
    ew_w8(ewram, statsAddr + 0x1Bu, 0xFFu);
    ew_w8(ewram, statsAddr + 0x20u, 1u);
    ew_w8(ewram, statsAddr + 0x17u, 0x1Fu);
    ew_w8(ewram, statsAddr + 0x15u, 0u);
    ew_w8(ewram, statsAddr + 0x2Au, 1u);
    ew_w8(ewram, statsAddr + 0x00u, 0x99u);
    ew_w16(ewram, statsAddr + 0x30u, 100u);
    ew_w16(ewram, statsAddr + 0x32u, 100u);
    ew_w16(ewram, statsAddr + 0x34u, 100u);
}

/* 0x0800D67E (RS == BM): init save NaviStats slot ([sl+0x78] + slot*0x40) via 0x0800D6BE */
void RomGbaSaveNaviStatsInitCb(const u8 *ewram, u32 slAddr, u32 slot,
                               void (*initDefaultsFn)(void *ctx, u32 statsAddr), void *ctx)
{
    u32 base;
    if (!ewram || !ew_ok(slAddr + 0x78u, 4u, 4u)) { return; }
    base = ew_r32(ewram, slAddr + 0x78u);
    if (initDefaultsFn) {
        initDefaultsFn(ctx, base + slot * 0x40u);
    }
}

/* 0x08036CC0 RS / 0x08036CC8 BM: saves 4 vars (0, 0x36, 0x20, 0x29), resets slot 0, restores them. */
void RomGbaSaveStatsResetPreserve4Cb(const struct RomGbaSaveStatsReset4Calls *calls, void *ctx)
{
    u32 v0, v36, v20, v29;
    if (!calls) { return; }
    v0  = calls->getVar8  ? calls->getVar8(ctx, 0x00u)  : 0u;
    v36 = calls->getVar16 ? calls->getVar16(ctx, 0x36u) : 0u;
    v20 = calls->getVar8  ? calls->getVar8(ctx, 0x20u)  : 0u;
    v29 = calls->getVar8  ? calls->getVar8(ctx, 0x29u)  : 0u;
    if (calls->saveNaviStatsInit) { calls->saveNaviStatsInit(ctx, 0u); }
    if (calls->setVar8)  { calls->setVar8(ctx, 0x00u, v0); }
    if (calls->setVar16) { calls->setVar16(ctx, 0x36u, (u16)v36); }
    if (calls->setVar8)  { calls->setVar8(ctx, 0x20u, v20); }
    if (calls->setVar8)  { calls->setVar8(ctx, 0x29u, v29); }
}

/* 0x08042FC4 RS / 0x08042FCC BM: [[sl+0x6C]] = 0 (u16 HP bonus) */
void RomGbaHpBonusClear(u8 *ewram, u32 slAddr)
{
    u32 p;
    if (!ewram || !ew_ok(slAddr + 0x6Cu, 4u, 4u)) { return; }
    p = ew_r32(ewram, slAddr + 0x6Cu);
    if (ew_ok(p, 2u, 2u)) { ew_w16(ewram, p, 0u); }
}

/* 0x08041E50 RS / 0x08041E58 BM: ModCardClearActive ([[sl+0x68]] = 0) */
void RomGbaModCardClearActive(u8 *ewram, u32 slAddr)
{
    u32 p;
    if (!ewram || !ew_ok(slAddr + 0x68u, 4u, 4u)) { return; }
    p = ew_r32(ewram, slAddr + 0x68u);
    if (ew_ok(p, 1u, 1u)) { ew_w8(ewram, p, 0u); }
}

/* 0x08041E5C RS / 0x08041E64 BM: ModCardApplyActive (when [[sl+0x68]] != 0, branches to _08041E72) */
void RomGbaModCardApplyActiveCb(const u8 *ewram, u32 slAddr,
                                const u32 *modCardTable, u32 tableLen,
                                const struct RomGbaModCardApplyCalls *calls, void *ctx)
{
    u32 p;
    u8 id;
    if (!ewram || !ew_ok(slAddr + 0x68u, 4u, 4u)) { return; }
    p = ew_r32(ewram, slAddr + 0x68u);
    if (!ew_ok(p, 1u, 1u)) { return; }
    id = ew_r8(ewram, p);
    if (id == 0u) { return; }
    if (modCardTable && (u32)id < tableLen && calls && calls->indirectHandler) {
        calls->indirectHandler(ctx, modCardTable[id], (u32)id);
    }
    if (calls && calls->applyHpBonus) { calls->applyHpBonus(ctx); }
    if (calls && calls->clampStats)   { calls->clampStats(ctx); }
}

/* 0x08041E6A RS / 0x08041E72 BM: ModCardSetAndApply ([[sl+0x68]] = id, indirect, 08042FD0, 08042F60) */
void RomGbaModCardSetAndApplyCb(u8 *ewram, u32 slAddr, u8 cardId,
                                const u32 *modCardTable, u32 tableLen,
                                const struct RomGbaModCardApplyCalls *calls, void *ctx)
{
    u32 p;
    if (!ewram || !ew_ok(slAddr + 0x68u, 4u, 4u)) { return; }
    p = ew_r32(ewram, slAddr + 0x68u);
    if (ew_ok(p, 1u, 1u)) { ew_w8(ewram, p, cardId); }
    if (modCardTable && (u32)cardId < tableLen && calls && calls->indirectHandler) {
        calls->indirectHandler(ctx, modCardTable[cardId], (u32)cardId);
    }
    if (calls && calls->applyHpBonus) { calls->applyHpBonus(ctx); }
    if (calls && calls->clampStats)   { calls->clampStats(ctx); }
}

/* 0x080477DC RS / 0x080477E4 BM: ZeroFillByByte([sl+0x64], 0x10) */
void RomGbaNaviCustClearBugTableCb(const u8 *ewram, u32 slAddr,
                                   void (*zeroFillByByteFn)(void *ctx, u32 dstAddr, u32 size),
                                   void *ctx)
{
    if (!ewram || !ew_ok(slAddr + 0x64u, 4u, 4u)) { return; }
    if (zeroFillByByteFn) {
        zeroFillByByteFn(ctx, ew_r32(ewram, slAddr + 0x64u), 0x10u);
    }
}

/* 0x08042A58 RS / 0x08042A60 BM: post-ModCard bug apply (flag 0x1183, dat_08042B18) */
void RomGbaModCardApplyPostBugsCb(const u32 *bugHandlerTable, u32 tableLen,
                                  const struct RomGbaBugApplyCalls *calls, void *ctx)
{
    u32 bugId;
    if (!calls) { return; }
    if (calls->clearEventFlagHL) { calls->clearEventFlagHL(ctx, 0x11u, 0x83u); }
    for (bugId = 1u; bugId < 0x10u; bugId++) {
        u32 lvl = calls->getBugLevel ? calls->getBugLevel(ctx, bugId) : 0u;
        if (lvl != 0u) {
            u32 idx = (bugId << 2) + lvl;
            if (bugHandlerTable && idx < tableLen && bugHandlerTable[idx] != 0u) {
                if (calls->indirectBugHandler) {
                    calls->indirectBugHandler(ctx, bugHandlerTable[idx], 0u, 0u);
                }
                if (calls->setEventFlagPair) { calls->setEventFlagPair(ctx, 0x11u, 0x83u); }
            }
        }
    }
}

/* 0x08042A94 RS / 0x08042A9C BM: pre-ModCard bug apply (flag 0x1180; var 0x1D==1 clears bug table) */
void RomGbaModCardApplyPreBugsCb(const u32 *bugHandlerTable, u32 tableLen,
                                 const struct RomGbaBugApplyCalls *calls, void *ctx)
{
    u32 bugId;
    if (!calls) { return; }
    if (calls->clearEventFlagHL) { calls->clearEventFlagHL(ctx, 0x11u, 0x80u); }
    if (calls->getVar8 && calls->getVar8(ctx, 0x1Du) == 1u) {
        if (calls->clearBugTable) { calls->clearBugTable(ctx); }
        return;
    }
    for (bugId = 1u; bugId < 0x10u; bugId++) {
        u32 lvl = calls->getBugLevel ? calls->getBugLevel(ctx, bugId) : 0u;
        if (lvl != 0u) {
            u32 idx = (bugId << 2) + lvl;
            if (bugHandlerTable && idx < tableLen && bugHandlerTable[idx] != 0u) {
                if (calls->indirectBugHandler) {
                    calls->indirectBugHandler(ctx, bugHandlerTable[idx], 0u, 0u);
                }
                if (calls->setEventFlagPair) { calls->setEventFlagPair(ctx, 0x11u, 0x80u); }
            }
        }
    }
}

/* 0x08046D9C RS / 0x08046DA4 BM: NaviCustGetProgram (returns tableBase + progId*0x10 in r7) */
u32 RomGbaNaviCustGetProgramAddr(u32 programTableBase, u32 progId)
{
    return programTableBase + progId * 0x10u;
}

/* 0x08046DAC RS / 0x08046DB4 BM: NaviCustGetPlacedProgram (returns [sl+0x60] + idx*8 in r7) */
u32 RomGbaNaviCustGetPlacedProgramAddr(const u8 *ewram, u32 slAddr, u32 idx)
{
    if (!ewram || !ew_ok(slAddr + 0x60u, 4u, 4u)) { return 0u; }
    return ew_r32(ewram, slAddr + 0x60u) + idx * 8u;
}

/* 0x08041974 RS / 0x0804197C BM: callback form of NaviCust apply installed programs */
void RomGbaNaviCustApplyInstalledCb(u8 *ewram, const u8 *rom, u32 romSize,
                                    const u32 *handlerTable, u32 handlerTableLen,
                                    const struct RomGbaNaviCustApplyCalls *calls, void *ctx)
{
    const u32 dedupBuf = 0x0200780Cu;
    u32 listAddr;
    s32 i;

    if (!ewram || !calls || !ew_ok(dedupBuf, 5u, 1u)) { return; }
    if (calls->zeroFillByByte) { calls->zeroFillByByte(ctx, dedupBuf, 5u); }

    /* Pass 1: 5 command-line slots (4 down to 0) with duplicate-group dedup */
    listAddr = calls->getCmdLineList ? calls->getCmdLineList(ctx) : 0u;
    for (i = 4; i >= 0; i--) {
        u8 slotIdx = ew_ok(listAddr + (u32)i, 1u, 1u) ? ew_r8(ewram, listAddr + (u32)i) : 0u;
        u32 placedAddr;
        u8 progId;
        if (slotIdx == 0u) { continue; }
        placedAddr = calls->getPlacedProgram ? calls->getPlacedProgram(ctx, (u32)(slotIdx - 1u)) : 0u;
        progId = ew_ok(placedAddr, 1u, 1u) ? ew_r8(ewram, placedAddr) : 0u;
        if (progId == 0u) { continue; }
        {
            u32 progDesc = calls->getProgram ? calls->getProgram(ctx, (u32)progId) : 0u;
            u8 grp = sr_read_u8(ewram, rom, romSize, progDesc);
            if (grp != 0u) {
                s32 k;
                u32 dup = 0u;
                ew_w8(ewram, dedupBuf + (u32)i, grp);
                if (i != 4) {
                    for (k = i + 1; k < 5; k++) {
                        if (ew_r8(ewram, dedupBuf + (u32)k) == grp) {
                            dup = 1u;
                            break;
                        }
                    }
                }
                if (dup) { continue; }
            }
        }
        {
            u32 hIdx = (u32)(progId >> 2);
            if (handlerTable && hIdx < handlerTableLen && calls->indirectHandler) {
                calls->indirectHandler(ctx, handlerTable[hIdx], (u32)progId);
            }
        }
    }

    /* Pass 2: 25 slots from 0x08047684 */
    listAddr = calls->getNonCmdListA ? calls->getNonCmdListA(ctx) : 0u;
    for (i = 0; i < 0x19; i++) {
        u8 slotIdx = ew_ok(listAddr + (u32)i, 1u, 1u) ? ew_r8(ewram, listAddr + (u32)i) : 0u;
        u32 placedAddr;
        u8 progId;
        if (slotIdx == 0u) { continue; }
        placedAddr = calls->getPlacedProgram ? calls->getPlacedProgram(ctx, (u32)(slotIdx - 1u)) : 0u;
        progId = ew_ok(placedAddr, 1u, 1u) ? ew_r8(ewram, placedAddr) : 0u;
        if (progId == 0u) { continue; }
        {
            u32 hIdx = (u32)(progId >> 2);
            if (handlerTable && hIdx < handlerTableLen && calls->indirectHandler) {
                calls->indirectHandler(ctx, handlerTable[hIdx], (u32)progId);
            }
        }
    }

    /* Pass 3: 25 slots from 0x08047688 */
    listAddr = calls->getNonCmdListB ? calls->getNonCmdListB(ctx) : 0u;
    for (i = 0; i < 0x19; i++) {
        u8 slotIdx = ew_ok(listAddr + (u32)i, 1u, 1u) ? ew_r8(ewram, listAddr + (u32)i) : 0u;
        u32 placedAddr;
        u8 progId;
        if (slotIdx == 0u) { continue; }
        placedAddr = calls->getPlacedProgram ? calls->getPlacedProgram(ctx, (u32)(slotIdx - 1u)) : 0u;
        progId = ew_ok(placedAddr, 1u, 1u) ? ew_r8(ewram, placedAddr) : 0u;
        if (progId == 0u) { continue; }
        {
            u32 hIdx = (u32)(progId >> 2);
            if (handlerTable && hIdx < handlerTableLen && calls->indirectHandler) {
                calls->indirectHandler(ctx, handlerTable[hIdx], (u32)progId);
            }
        }
    }

    if (calls->applyHpBonus) { calls->applyHpBonus(ctx); }
    if (calls->clampStats)   { calls->clampStats(ctx); }
}

/* 0x08035130 RS / 0x08035138 BM: full save-stats rebuild (callback form, exact asm call order). */
void RomGbaSaveStatsRebuildCb(u8 *ewram, u32 slAddr,
                              const struct RomGbaSaveStatsRebuildCalls *calls, void *ctx)
{
    u32 cardsBase;
    s32 slot;

    if (!ewram || !calls) { return; }
    if (calls->compileBugs)        { calls->compileBugs(ctx); }
    if (calls->resetPreserve4)     { calls->resetPreserve4(ctx); }
    if (calls->hpBonusClear)       { calls->hpBonusClear(ctx); }
    if (calls->clearEventFlagHL)   { calls->clearEventFlagHL(ctx, 0x0Cu, 0x49u); }
    if (calls->applyInstalled)     { calls->applyInstalled(ctx); }
    if (calls->applyPreBugs)       { calls->applyPreBugs(ctx); }
    if (calls->modCardClearActive) { calls->modCardClearActive(ctx); }

    if (ew_ok(slAddr + 0x70u, 4u, 4u)) {
        cardsBase = ew_r32(ewram, slAddr + 0x70u);
        if (ew_ok(cardsBase, 7u, 1u)) {
            for (slot = 6; slot >= 0; slot--) {
                u8 cardId = ew_r8(ewram, cardsBase + (u32)slot);
                if (cardId == 0xFFu) { continue; }
                if (calls->checkCardRefused && calls->checkCardRefused(ctx, cardId) != 0u) {
                    ew_w8(ewram, cardsBase + (u32)slot, 0xFFu);
                } else if (calls->modCardSetAndApply) {
                    calls->modCardSetAndApply(ctx, cardId);
                }
            }
        }
    }

    if (calls->applyPostBugs)    { calls->applyPostBugs(ctx); }
    if (calls->setEventFlagPair) { calls->setEventFlagPair(ctx, 0x00u, 0x2Cu); }
}
