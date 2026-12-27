/*
 * core_pa_rom.c — ROM-traced Custom Screen Program Advance Matcher
 *
 * Directly translated from MMBN4 US (RS/BM) code_01.s (0x0801F390..0x0801F547):
 *   0x0801F390  BN4_PA_CHECK         (splits packed id|code<<9, scans start=0..n-3, collapses match)
 *   0x0801F46A  BN4_PA_CHECK_ROW     (sequential code PA; code 0x1A '*' allowed at most once,
 *                                     leading '*' infers base = max(code[1]-1, 0))
 *   0x0801F4B2  BN4_PA_CHECK_LISTED  (exact ordered chip-ID sequence, codes ignored)
 *   0x0801F4E4  PA library flag      (event flag 0x1800 + (resultChipId - 0x140) for 0x140..0x15F)
 *
 * Caller contract audit (mmbn-contract.exe):
 *   0 CPSR flag-branch callers across BN4_PA_CHECK, BN4_PA_CHECK_ROW, BN4_PA_CHECK_LISTED.
 */

#include "core_ewram_rom.h"

/* 0x0801F46A: BN4_PA_CHECK_ROW */
u32 RomPaCheckRow(const u16 *chipIds, const u16 *chipCodes,
                  const struct RomPaRecipe *recipe) {
    u32 i;
    u32 starUsed = 0u;

    if (!chipIds || !chipCodes || !recipe || recipe->count < 2u || recipe->count > 5u) {
        return 0u;
    }
    for (i = 0u; i < (u32)recipe->count; ++i) {
        u16 code;
        s32 base;

        if (chipIds[i] != recipe->chipIds[0]) {
            return 0u;
        }
        code = chipCodes[i];
        base = (s32)chipCodes[0];
        if (base == 0x1A) {
            base = (s32)chipCodes[1] - 1;
            if (base < 0) {
                base = 0;
            }
        }
        if ((s32)code - base != (s32)i) {
            if (code != 0x1Au || starUsed != 0u) {
                return 0u;
            }
            starUsed = 1u;
        }
    }
    return 1u;
}

/* 0x0801F4B2: BN4_PA_CHECK_LISTED */
u32 RomPaCheckListed(const u16 *chipIds, const struct RomPaRecipe *recipe) {
    u32 i;

    if (!chipIds || !recipe || recipe->count == 0u || recipe->count > 5u) {
        return 0u;
    }
    for (i = 0u; i < (u32)recipe->count; ++i) {
        if (chipIds[i] != recipe->chipIds[i]) {
            return 0u;
        }
    }
    return 1u;
}

/* 0x0801F4E4: PA library event flag (0x1800..0x181F), or 0xFFFF if out of range */
u16 RomPaLibraryEventFlag(u16 paChipId) {
    if (paChipId < 0x140u || paChipId >= 0x160u) {
        return 0xFFFFu;
    }
    return (u16)(0x1800u + (paChipId - 0x140u));
}

/* 0x0801F390: BN4_PA_CHECK */
u32 RomPaCheckHand(const u16 *packedHand, u32 handCount,
                   const struct RomPaRecipe *recipes, u32 recipeCount,
                   struct RomPaMatch *outMatch) {
    u16 ids[5];
    u16 codes[5];
    u32 n = 0u;
    u32 start;

    if (!packedHand || !recipes || !outMatch) {
        return 0u;
    }
    if (handCount > 5u) {
        handCount = 5u;
    }
    while (n < handCount && packedHand[n] != 0xFFFFu) {
        ids[n]   = (u16)(packedHand[n] & 0x01FFu);
        codes[n] = (u16)(packedHand[n] >> 9);
        n++;
    }
    if (n < 3u) {
        return 0u;
    }

    for (start = 0u; n - start >= 3u; ++start) {
        u32 rem = n - start;
        u32 r;

        for (r = 0u; r < recipeCount; ++r) {
            const struct RomPaRecipe *rec = &recipes[r];
            u32 matched;

            if (rem < (u32)rec->count) {
                continue;
            }
            if (rec->kind == 0u) {
                matched = RomPaCheckRow(&ids[start], &codes[start], rec);
            } else {
                matched = RomPaCheckListed(&ids[start], rec);
            }
            if (matched != 0u) {
                u32 dst = 0u;
                u32 i;

                outMatch->matchStart    = (u8)start;
                outMatch->matchLen      = rec->count;
                outMatch->resultChipId  = rec->resultChipId;
                outMatch->libraryFlag   = RomPaLibraryEventFlag(rec->resultChipId);

                for (i = 0u; i < start; ++i) {
                    outMatch->collapsedIds[dst++] = ids[i];
                }
                outMatch->collapsedIds[dst++] = rec->resultChipId;
                for (i = start + (u32)rec->count; i < n; ++i) {
                    outMatch->collapsedIds[dst++] = ids[i];
                }
                outMatch->collapsedCount = (u8)dst;
                while (dst < 5u) {
                    outMatch->collapsedIds[dst++] = 0xFFFFu;
                }
                return 1u;
            }
        }
    }
    return 0u;
}

/* 0x080063B4 (RS == BM, cprep8 A3, fixed cprep23 A1): WriteChipKey (pure EWRAM leaf; unblocks 0x0801F4E4).
 * SAVE_XOR_KEY_1 is 0x64 in Red Sun and 0x47 in Blue Moon (include/macros.inc). */
void RomGbaWriteChipKey(u8 *ewram, u32 slAddr, u32 chipId, u8 isBlueMoon)
{
    u32 keyBuf;
    u8 xorKey = (isBlueMoon != 0u) ? 0x47u : 0x64u;
    if (!ewram || !ew_ok(slAddr + 0x84u, 4u, 4u)) {
        return;
    }
    keyBuf = ew_r32(ewram, slAddr + 0x84u);
    if (!ew_ok(0x02000670u + chipId, 1u, 1u) || !ew_ok(keyBuf + chipId, 1u, 1u)) {
        return;
    }
    ew_w8(ewram, keyBuf + chipId, (u8)(ew_r8(ewram, 0x02000670u + chipId) ^ xorKey));
}

/* --- cprep9 Part C2: 0x08019348 BN4_CHIP_POWER & its 9 unique dynamic handlers (51 entries) --- */

/* 0x0801944C (entry 0): max enemy/opponent HP capped at 500 */
u32 RomGbaChipPower_MaxHp500(const u8 *ewram, u32 slAddr, u32 side, u32 oppActorAddr)
{
    u32 best = 0u;
    if (!ewram) {
        return 0u;
    }
    if (RomBattleGetMode(ewram, slAddr) < 0x46u) {
        if (ew_ok(slAddr + 0x18u, 4u, 4u)) {
            u32 st = ew_r32(ewram, slAddr + 0x18u);
            s32 count = 3 - (s32)(side << 1);
            u32 p = st + 0x48u;
            do {
                if (ew_ok(p, 4u, 4u)) {
                    u32 act = ew_r32(ewram, p);
                    if (act != 0u && ew_ok(act + 0x24u, 2u, 2u)) {
                        u32 hp = (u32)ew_r16(ewram, act + 0x24u);
                        if ((s32)hp >= (s32)best) { best = hp; }
                    }
                }
                p += 4u;
                count--;
            } while (count > 0);
        }
    } else if (oppActorAddr != 0u && ew_ok(oppActorAddr + 0x24u, 2u, 2u)) {
        best = (u32)ew_r16(ewram, oppActorAddr + 0x24u);
    }
    return ((s32)best > 500) ? 500u : best;
}

/* 0x0801949E (entries 1..22): BN4_SP_POWER — best boss delete time -> 11-tier damage table dat_08018B48 */
u32 RomGbaChipPower_SpPower(const u8 *ewram, const u8 *rom, u32 romSize,
                            u32 flagsBaseAddr, u32 side, u16 rawPower, u32 dsTableAddr)
{
    static const u32 s_bcdThresholds[10] = {
        0x1000u, 0x1200u, 0x1400u, 0x1600u, 0x1800u,
        0x2000u, 0x2200u, 0x2400u, 0x2600u, 0x2800u
    };
    u32 idx = (u32)rawPower - 0x03E9u;
    u32 tier = 5u;
    u32 off;

    if (!ewram || !rom) {
        return 0u;
    }
    if (RomBattleIsDemoOrLockedFlag(ewram, flagsBaseAddr) == 0u) {
        u32 recAddr = 0x02037C80u + side * 0x2Cu + (idx << 1);
        u32 frames = ew_ok(recAddr, 2u, 2u) ? (u32)ew_r16(ewram, recAddr) : 0u;
        u32 bcd = RomBcdTime((s32)frames);
        tier = 0u;
        while (tier < 10u && (s32)bcd > (s32)s_bcdThresholds[tier]) {
            tier++;
        }
    }
    off = (dsTableAddr - 0x08000000u) + idx * 0x16u + (tier << 1);
    if (dsTableAddr >= 0x08000000u && off + 1u < romSize) {
        return (u32)((u16)rom[off] | ((u16)rom[off + 1u] << 8));
    }
    return 0u;
}

/* 0x08019518 (entries 23..44): BN4_DS_POWER — hole-panel count -> dat_08018B48 */
u32 RomGbaChipPower_DsPower(const u8 *rom, u32 romSize, u32 totalHolePanels, u16 rawPower, u32 dsTableAddr)
{
    s32 n = (s32)totalHolePanels;
    u32 idx = (u32)rawPower - 0x03FFu;
    u32 tier;
    u32 off;

    if (!rom || dsTableAddr < 0x08000000u) {
        return 0u;
    }
    if (n > 10) { n = 10; }
    tier = (u32)(10 - n);
    off = (dsTableAddr - 0x08000000u) + idx * 0x16u + (tier << 1);
    if (off + 1u < romSize) {
        return (u32)((u16)rom[off] | ((u16)rom[off + 1u] << 8));
    }
    return 0u;
}

/* 0x0801955A (entry 45): piecewise linear scaling from bug/custom gauge value */
u32 RomGbaChipPower_Entry45(u32 rawVal)
{
    u32 x = rawVal >> 7;
    if ((s32)x >= 0x80) { return 0u; }
    if ((s32)x <= 0x40) { return (u32)(((s32)x * 0x16) / 0x40 + 0x0A); }
    if ((s32)x <= 0x70) { return (u32)((((s32)x - 0x40) * 0x60) / 0x30 + 0x20); }
    return (u32)((((s32)x - 0x70) * 0x80) / 0x0F + 0x80);
}

/* 0x080195AE (entry 46): missing HP (maxHp - curHp), capped at 999 */
u32 RomGbaChipPower_MissingHp(const u8 *ewram, u32 selfActorAddr)
{
    s32 diff;
    if (!ewram || selfActorAddr == 0u || !ew_ok(selfActorAddr + 0x24u, 4u, 2u)) {
        return 0u;
    }
    diff = (s32)(u32)ew_r16(ewram, selfActorAddr + 0x26u) - (s32)(u32)ew_r16(ewram, selfActorAddr + 0x24u);
    if (diff > 999) { diff = 999; }
    return (u32)diff;
}

/* 0x080195CE (entry 47) & 0x08019606 (entry 48): base (100 or 200) + (clamped(counter, 100)/10)*40 */
u32 RomGbaChipPower_CounterTier(const u8 *ewram, u32 flagsBaseAddr, u32 side, u32 baseVal)
{
    s32 v;
    if (!ewram) {
        return baseVal;
    }
    if (RomBattleIsDemoOrLockedFlag(ewram, flagsBaseAddr) != 0u) {
        return baseVal + 200u;
    }
    v = ew_ok(0x0203BE70u + side * 8u + 2u, 2u, 2u) ? (s32)(s16)ew_r16(ewram, 0x0203BE70u + side * 8u + 2u) : 0;
    if (v <= 9) {
        return baseVal;
    }
    if (v > 100) {
        v = 100;
    }
    return baseVal + (u32)((v / 10) * 40);
}

/* 0x0801963E (entry 49): curHp % 100 */
u32 RomGbaChipPower_HpMod100(const u8 *ewram, u32 selfActorAddr)
{
    if (!ewram || selfActorAddr == 0u || !ew_ok(selfActorAddr + 0x24u, 2u, 2u)) {
        return 0u;
    }
    return (u32)((s32)(u32)ew_r16(ewram, selfActorAddr + 0x24u) % 100);
}

/* 0x08019654 (entry 50): half of max enemy/opponent maxHP, capped at 999 */
u32 RomGbaChipPower_HalfMaxHp(const u8 *ewram, u32 slAddr, u32 oppActorAddr)
{
    u32 best = 0u;
    if (!ewram) {
        return 0u;
    }
    if (RomBattleGetMode(ewram, slAddr) < 0x46u) {
        if (ew_ok(slAddr + 0x18u, 4u, 4u)) {
            u32 st = ew_r32(ewram, slAddr + 0x18u);
            u32 i;
            for (i = 0u; i < 3u; i++) {
                u32 act = ew_ok(st + 0x48u + (i << 2), 4u, 4u) ? ew_r32(ewram, st + 0x48u + (i << 2)) : 0u;
                if (act != 0u && ew_ok(act + 0x26u, 2u, 2u)) {
                    u32 mhp = (u32)ew_r16(ewram, act + 0x26u);
                    if ((s32)mhp >= (s32)best) { best = mhp; }
                }
            }
        }
    } else {
        if (oppActorAddr == 0u || !ew_ok(oppActorAddr + 0x26u, 2u, 2u)) {
            return 0u;
        }
        best = (u32)ew_r16(ewram, oppActorAddr + 0x26u);
    }
    best >>= 1;
    return ((s32)best > 999) ? 999u : best;
}

/* 0x08019348 (RS == BM, cprep9 C2): BN4_CHIP_POWER full dispatcher (0..50 dynamic table).
 * Returns chip attack power; for entries needing external lookups (hole count, actor lookup, entry 45),
 * uses optional callbacks in ext (zero-init returns 0 for those). */
u32 RomGbaChipPowerResolve(const u8 *ewram, const u8 *rom, u32 romSize,
                           u32 slAddr, u32 flagsBaseAddr, u32 dsTableAddr,
                           u16 chipId, u32 side,
                           const struct RomChipRecord44 *chipTable, u32 chipCount,
                           const struct RomChipPowerExtCallbacks *ext)
{
    const struct RomChipRecord44 *rec;
    u16 rawPower;
    u32 idx;

    if (chipId == 0xFFFFu) {
        return 0u;
    }
    rec = RomGetChipRecord(chipTable, chipCount, chipId);
    if (!rec) {
        return 0u;
    }
    /* Note: in struct RomChipRecord44, +0x1A is rest[0x0A..0x0B] (LE u16) */
    rawPower = (u16)((u16)rec->rest[0x0A] | ((u16)rec->rest[0x0B] << 8));
    if ((s32)(u32)rawPower < 1000) {
        return (u32)rawPower;
    }
    idx = (u32)rawPower - 1000u;
    if (idx == 0u) {
        u32 opp = (ext && ext->findPlayer) ? ext->findPlayer(side ^ 1u, ext->ctx) : 0u;
        return RomGbaChipPower_MaxHp500(ewram, slAddr, side, opp);
    }
    if (idx >= 1u && idx <= 22u) {
        return RomGbaChipPower_SpPower(ewram, rom, romSize, flagsBaseAddr, side, rawPower, dsTableAddr);
    }
    if (idx >= 23u && idx <= 44u) {
        u32 holes = (ext && ext->countHolePanels) ? ext->countHolePanels(ext->ctx) : 0u;
        return RomGbaChipPower_DsPower(rom, romSize, holes, rawPower, dsTableAddr);
    }
    if (idx == 45u) {
        u32 raw45 = (ext && ext->getEntry45Val) ? ext->getEntry45Val(side, ext->ctx) : 0u;
        return RomGbaChipPower_Entry45(raw45);
    }
    if (idx == 46u) {
        u32 selfAct = (ext && ext->findPlayer) ? ext->findPlayer(side, ext->ctx) : 0u;
        return RomGbaChipPower_MissingHp(ewram, selfAct);
    }
    if (idx == 47u) {
        return RomGbaChipPower_CounterTier(ewram, flagsBaseAddr, side, 100u);
    }
    if (idx == 48u) {
        return RomGbaChipPower_CounterTier(ewram, flagsBaseAddr, side, 200u);
    }
    if (idx == 49u) {
        u32 selfAct = (ext && ext->findPlayer) ? ext->findPlayer(side, ext->ctx) : 0u;
        return RomGbaChipPower_HpMod100(ewram, selfAct);
    }
    if (idx == 50u) {
        u32 opp = (ext && ext->findPlayer) ? ext->findPlayer(side ^ 1u, ext->ctx) : 0u;
        return RomGbaChipPower_HalfMaxHp(ewram, slAddr, opp);
    }
    return 0u;
}
