#include "core_ewram_rom.h"
#include <stddef.h>

#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
_Static_assert(offsetof(struct RomBattleHandQueueDmg, dmg) == 0x26u,
               "RomBattleHandQueueDmg.dmg must sit at +0x26 (chip + 0x24)");
#else
typedef char rom_hand_queue_dmg_offset_ok[(offsetof(struct RomBattleHandQueueDmg, dmg) == 0x26u) ? 1 : -1];
#endif

/*
 * core_soul_rules_rom.c
 *
 * ROM-traced DoubleSoul unite lookup, hand chip damage boosts (Number/Guts/Wind),
 * Soul counter helpers, Emotion 2x chip damage boost, and Light/Dark Chip karma
 * gates (470 on use, 480 on hold) from MMBN4 (RS/BM) code_00.s & code_01.s:
 *   - 0x0801FFC6 (in BN4_UNITE_CHECK 0x0801FF84): RomSoulUniteFindForKind (leaf)
 *   - 0x0800E194 (BattleBoostHandNull10):         RomSoulBoostHandNull10
 *   - 0x0800E1CA (BattleBoostHandNullBreak30):    RomSoulBoostHandNullBreak30
 *   - 0x0800E208 (BattleBoostHandWind10):         RomSoulBoostHandWind10
 *   - 0x0800E244 (sub_0800E244):                  RomSoulIsChargeCountReady (leaf)
 *   - 0x0800E256 (sub_0800E256):                  RomSoulArmTimer1 (leaf)
 *   - 0x0800E26E (sub_0800E26E):                  RomSoulIncChargeCount (leaf)
 *   - 0x0800D554..0x0800D588 (in BN4_CHIP_ATTACK):RomEmotionApplyChip2xRule (leaf)
 *   - 0x0800D5DC..0x0800D600 (in BN4_CHIP_ATTACK):RomChipCheckKarmaUse470 (leaf)
 *   - 0x0800D608 (BN4_CHIP_HELD_TEST):            RomChipCheckKarmaHeld480 (leaf)
 *   - 0x0800D98A (sub_0800D98A):                  RomEmotionCheckSynchroAura (leaf)
 *
 * Complements existing ROM-traced Soul/Emotion modules:
 *   - core_karma_rom.c (0x0800F49C BN4_EMOTION, 0x0800F4DE BN4_MOOD_SET, karma adjust)
 *   - core_navi_stats_rom.c (0x0800DA1C..0x0800DB1C Soul passive stat jump table)
 *   - core_soul_bonus_rom.c (0x0800C47A/C4C4 Thunder/Metal/Aqua/Proto chip bonuses)
 *   - core_custom_unite_rom.c (full 0x0801FF84 BN4_UNITE_CHECK with Custom Screen RAM)
 */

/* dat_08020008 (BN4_SOUL_KINDS): chip subKind (+0x07) per Soul 0..11 */
static const u8 s_soul_rule_kinds[12] = {
    0x04u, 0x08u, 0x0Au, 0x07u, 0x00u, 0x02u,
    0x06u, 0x05u, 0x0Bu, 0x09u, 0x01u, 0x03u
};

/* 0x0801FFC6..0x0801FFFA (core loop of BN4_UNITE_CHECK 0x0801FF84):
 * Pure leaf lookup given chipSubKind (+0x07), GBA eventFlags bitfield,
 * 12-byte soulFlags (RS / BM / Violet Eclipse), and usedSoulMask (0x0203BF88).
 * Returns 1..12 on match, 0 if none eligible. */
u8 RomSoulUniteFindForKind(u8 chipSubKind07,
                           const struct RomEventFlags *eventFlags,
                           const u8 soulFlags[12],
                           u32 usedSoulMask)
{
    s32 i;
    if (!eventFlags || !soulFlags) {
        return 0u;
    }
    for (i = 11; i >= 0; i--) {
        if (s_soul_rule_kinds[i] == chipSubKind07) {
            u8 flag = soulFlags[i];
            if (flag == 0xFFu) {
                return 0u;
            }
            if (RomEventFlagTest(eventFlags, (u16)flag) == 0u) {
                return 0u;
            }
            if ((usedSoulMask & (1u << (u32)i)) != 0u) {
                return 0u;
            }
            return (u8)(i + 1);
        }
    }
    return 0u;
}

static u16 hq_read_u16(const u8 *p)
{
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static void hq_write_u16(u8 *p, u16 v)
{
    p[0] = (u8)(v & 0xFFu);
    p[1] = (u8)(v >> 8);
}

/* 0x0800E194 (BattleBoostHandNull10 — NumberSoul, cprep20 6-slot bound):
 * Walks hand queue from cursor until 0xFFFF sentinel (bounded at the 6 hand slots of
 * struct RomBattleHandQueueDmg; the HLE wrapper declines unterminated hands).
 * Adds +10 (0x0A) to u16 at chip+0x24 for every chip with (flags09 & 2) && subKind == 0x0C. */
u32 RomSoulBoostHandNull10(struct RomBattleHandQueueDmg *hq,
                           const struct RomChipRecord44 *chipTable,
                           u32 chipCount)
{
    u32 boosted = 0u;
    u32 idx;
    u8 *base;
    if (!hq || !chipTable) {
        return 0u;
    }
    base = (u8 *)hq;
    for (idx = (u32)hq->cursor; idx < 6u; idx++) {
        u8 *p = base + 2u + (idx << 1);
        u16 chipId = hq_read_u16(p);
        const struct RomChipRecord44 *rec;
        if (chipId == 0xFFFFu) {
            break;
        }
        rec = RomGetChipRecord(chipTable, chipCount, chipId);
        if (rec && (rec->flags09 & 0x02u) != 0u && rec->subKind == 0x0Cu) {
            hq_write_u16(p + 0x24u, (u16)(hq_read_u16(p + 0x24u) + 0x0Au));
            boosted++;
        }
    }
    return boosted;
}

/* 0x0800E1CA (BattleBoostHandNullBreak30 — GutsSoul, cprep20 6-slot bound):
 * Walks until 0xFFFF sentinel (bounded at the 6 hand slots of struct RomBattleHandQueueDmg;
 * the HLE wrapper declines unterminated hands). Adds +30 (0x1E) to u16 at chip+0x24
 * for every hand chip with (flags09 & 2) and subKind == 0x0C (Null) OR 0x08 (Break). */
u32 RomSoulBoostHandNullBreak30(struct RomBattleHandQueueDmg *hq,
                                const struct RomChipRecord44 *chipTable,
                                u32 chipCount)
{
    u32 boosted = 0u;
    u32 idx;
    u8 *base;
    if (!hq || !chipTable) {
        return 0u;
    }
    base = (u8 *)hq;
    for (idx = (u32)hq->cursor; idx < 6u; idx++) {
        u8 *p = base + 2u + (idx << 1);
        u16 chipId = hq_read_u16(p);
        const struct RomChipRecord44 *rec;
        if (chipId == 0xFFFFu) {
            break;
        }
        rec = RomGetChipRecord(chipTable, chipCount, chipId);
        if (rec && (rec->flags09 & 0x02u) != 0u &&
            (rec->subKind == 0x0Cu || rec->subKind == 0x08u)) {
            hq_write_u16(p + 0x24u, (u16)(hq_read_u16(p + 0x24u) + 0x1Eu));
            boosted++;
        }
    }
    return boosted;
}

/* 0x0800E208 (BattleBoostHandWind10 — WindSoul, cprep20 6-slot bound):
 * Walks until 0xFFFF sentinel (bounded at the 6 hand slots of struct RomBattleHandQueueDmg;
 * the HLE wrapper declines unterminated hands). Adds +10 (0x0A) to u16 at chip+0x24
 * for every hand chip with (flags09 & 2) && subKind == 0x0A. */
u32 RomSoulBoostHandWind10(struct RomBattleHandQueueDmg *hq,
                           const struct RomChipRecord44 *chipTable,
                           u32 chipCount)
{
    u32 boosted = 0u;
    u32 idx;
    u8 *base;
    if (!hq || !chipTable) {
        return 0u;
    }
    base = (u8 *)hq;
    for (idx = (u32)hq->cursor; idx < 6u; idx++) {
        u8 *p = base + 2u + (idx << 1);
        u16 chipId = hq_read_u16(p);
        const struct RomChipRecord44 *rec;
        if (chipId == 0xFFFFu) {
            break;
        }
        rec = RomGetChipRecord(chipTable, chipCount, chipId);
        if (rec && (rec->flags09 & 0x02u) != 0u && rec->subKind == 0x0Au) {
            hq_write_u16(p + 0x24u, (u16)(hq_read_u16(p + 0x24u) + 0x0Au));
            boosted++;
        }
    }
    return boosted;
}

/* 0x0800E244: pure leaf — returns 1 if AI[+0x05] >= 5, else 0 */
u32 RomSoulIsChargeCountReady(u8 aiField05)
{
    return (aiField05 >= 5u) ? 1u : 0u;
}

/* 0x0800E256: pure leaf — if form != 0 && form != 0x0F, sets AI[+0x2C] = 1 */
void RomSoulArmTimer1(u8 curForm24, s16 *ioAiTimer2C)
{
    if (curForm24 != 0u && curForm24 != 0x0Fu && ioAiTimer2C) {
        *ioAiTimer2C = 1;
    }
}

/* 0x0800E26E: pure leaf — if form != 0 && form != 0x0F && AI[+0x05] < 5, ++AI[+0x05] */
void RomSoulIncChargeCount(u8 curForm24, u8 *ioAiField05)
{
    if (curForm24 != 0u && curForm24 != 0x0Fu && ioAiField05 && *ioAiField05 < 5u) {
        (*ioAiField05)++;
    }
}

/* 0x0800D554..0x0800D588 (in BN4_CHIP_ATTACK):
 * Applies Full Synchro (emotion 2) / Anger (emotion 3) 2x damage bit (0x8000)
 * when (chipFlags09 & 0x02) != 0.
 * Returns: 2 if Full Synchro triggered (mood -> 0x99, play SFX 0x1BB),
 *          1 if Anger triggered (*outClearAnger = 1),
 *          0 otherwise. */
u8 RomEmotionApplyChip2xRule(u8 chipFlags09,
                             u8 emotion,
                             u16 *ioDamage08,
                             u8 *ioMood,
                             u8 *outClearAnger)
{
    if (outClearAnger) {
        *outClearAnger = 0u;
    }
    if ((chipFlags09 & 0x02u) == 0u) {
        return 0u;
    }
    if (emotion == 2u) { /* Full Synchro */
        if (ioMood && *ioMood != 0u) {
            *ioMood = 0x99u;
        }
        if (ioDamage08) {
            *ioDamage08 = (u16)(*ioDamage08 | 0x8000u);
        }
        return 2u;
    }
    if (emotion == 3u) { /* Anger */
        if (outClearAnger) {
            *outClearAnger = 1u;
        }
        if (ioDamage08) {
            *ioDamage08 = (u16)(*ioDamage08 | 0x8000u);
        }
        return 1u;
    }
    return 0u;
}

/* 0x0800D5DC..0x0800D600 (in BN4_CHIP_ATTACK):
 * Light/Dark chip karma gate on use (threshold = 0xEB * 2 = 470).
 * chipAlign15: 0 = neutral, 1 = Light (needs karma >= 470), >=2 = Dark (needs karma < 470).
 * Returns chipFamily0B if allowed, or 0x20 (fizzle) with *outFailed = 1 if blocked. */
u8 RomChipCheckKarmaUse470(s32 karma,
                           u8 chipAlign15,
                           u8 chipFamily0B,
                           u8 *outFailed)
{
    if (outFailed) {
        *outFailed = 0u;
    }
    if (chipAlign15 == 0u) {
        return chipFamily0B;
    }
    if (chipAlign15 == 1u) {
        if (karma >= 470) {
            return chipFamily0B;
        }
    } else {
        if (karma < 470) {
            return chipFamily0B;
        }
    }
    if (outFailed) {
        *outFailed = 1u;
    }
    return 0x20u;
}

/* 0x0800D608 (BN4_CHIP_HELD_TEST):
 * Pure leaf Light/Dark chip karma gate on hold (threshold = 0xF0 * 2 = 480).
 * Returns 1 if usable, 0 if blocked. */
u32 RomChipCheckKarmaHeld480(s32 karma, u8 chipAlign15)
{
    if (chipAlign15 == 0u) {
        return 1u;
    }
    if (chipAlign15 == 1u) {
        return (karma >= 480) ? 1u : 0u;
    }
    return (karma < 480) ? 1u : 0u;
}

/* 0x0800D98A: pure leaf FullSynchro aura & Undershirt status gate.
 * Updates *outSynchroStat22 (1 or 0) and *ioStatusBits (sets bit 0 if undershirtStat28 != 0).
 * Returns 1 if Synchro aura should be spawned (synchro active && auraObj60 == 0). */
u8 RomEmotionCheckSynchroAura(u8 naviId23,
                              u8 form24,
                              u8 version04,
                              u16 hp24,
                              u8 emotion,
                              u8 undershirtStat28,
                              u32 auraObj60,
                              u8 *outSynchroStat22,
                              u32 *ioStatusBits)
{
    u8 spawnAura = 0u;
    if (naviId23 == 0u && form24 == 0u && version04 == 0u) {
        if (hp24 == 0u) {
            return 0u; /* ROM branches straight to pop {pc} when hp == 0 */
        }
        if (emotion == 2u) {
            if (outSynchroStat22) {
                *outSynchroStat22 = 1u;
            }
            if (auraObj60 == 0u) {
                spawnAura = 1u;
            }
        } else if (outSynchroStat22) {
            *outSynchroStat22 = 0u;
        }
    } else if (outSynchroStat22) {
        *outSynchroStat22 = 0u;
    }
    if (undershirtStat28 != 0u && ioStatusBits) {
        *ioStatusBits |= 1u;
    }
    return spawnAura;
}

/* 0x0800E240 (RS == BM, cprep8 B2): pure leaf returning 0 */
u32 RomSoulStubReturnZero(void)
{
    return 0u;
}

/* 0x0800D4B4 (RS == BM, cprep8 B2, fixed cprep23 A4): BN4_CHIP_ATTACK full port.
 * Hand is at 0x02035CB0 + side*0x50 (sub_0800BFEA). Encounter flags [[st+0x3C]+6] are read
 * from ROM when enc >= 0x08000000 (or EWRAM if in EWRAM). */
u8 RomGbaChipAttackResolveEx(u8 *ewram, const u8 *rom, u32 romSize,
                             u32 slAddr, u32 actorAddr, u32 atkOutAddr,
                             u8 useFlagR0,
                             const struct RomChipRecord44 *chipTable, u32 chipCount,
                             const struct RomChipAttackExtCallbacks *ext)
{
    u32 side;
    u32 handAddr;
    u32 cur;
    u32 slotAddr;
    u16 chipId;
    u16 dmg;
    const struct RomChipRecord44 *rec;
    u8 form24;
    u16 bonus;
    u8 emotion;
    u8 clearAnger = 0u;
    u8 karmaFailed = 0u;
    s32 karma;
    u8 resultFamily;

    if (!ewram || !ew_ok(actorAddr + 0x17u, 1u, 1u) || !ew_ok(atkOutAddr + 0x16u, 1u, 1u)) {
        return 0u;
    }
    ew_w8(ewram, atkOutAddr + 4u, useFlagR0);
    side = (u32)ew_r8(ewram, actorAddr + 0x16u);
    handAddr = 0x02035CB0u + side * 0x50u; /* sub_0800BFEA */
    cur = (u32)ew_r8(ewram, handAddr);
    slotAddr = handAddr + 2u + (cur << 1);
    chipId = ew_r16(ewram, slotAddr);
    ew_w16(ewram, atkOutAddr + 0x14u, chipId);

    if (chipId == 0xBCu && ext && ext->chipPower) {
        dmg = (u16)ext->chipPower(chipId, side, ext->ctx);
    } else {
        dmg = ew_r16(ewram, slotAddr + 0x0Cu);
    }
    ew_w16(ewram, atkOutAddr + 8u, dmg);
    ew_w16(ewram, atkOutAddr + 6u, (u16)(ew_r16(ewram, slotAddr + 0x18u) + ew_r16(ewram, slotAddr + 0x24u)));

    if (ext && ext->onChipSelectEC68) {
        ext->onChipSelectEC68(chipId, ew_r8(ewram, handAddr + cur + 0x44u), ew_r8(ewram, handAddr + cur + 0x3Eu), ext->ctx);
    }

    rec = RomGetChipRecord(chipTable, chipCount, chipId);
    if (!rec) {
        return 0u;
    }
    ew_w16(ewram, atkOutAddr + 0x0Au, (u16)rec->mb);
    ew_w8(ewram, atkOutAddr + 2u, rec->element);
    ew_w8(ewram, atkOutAddr + 3u, (u8)(rec->power & 0xFFu));
    ew_w32(ewram, atkOutAddr + 0x0Cu,
           ((u32)rec->rest[0]) | ((u32)rec->rest[1] << 8) | ((u32)rec->rest[2] << 16) | ((u32)rec->rest[3] << 24));
    ew_w8(ewram, atkOutAddr + 5u, rec->rest[4]);

    form24 = RomGbaNaviStatGetU8(ewram, 0x0203BEC0u, side, 0x24u);
    bonus = 0u;
    if (useFlagR0 != 0u) {
        if (ext && ext->soulBonusC47A) {
            bonus = (u16)ext->soulBonusC47A(chipId, form24, ext->ctx);
        }
        if ((bonus & 0x8000u) != 0u && ext && ext->playSfx) {
            ext->playSfx(0x1BBu, ext->ctx);
        }
    } else if (ext && ext->soulBonusC4C4) {
        bonus = (u16)ext->soulBonusC4C4(chipId, form24, ext->ctx);
    }
    dmg = (u16)(ew_r16(ewram, atkOutAddr + 8u) + bonus);
    ew_w16(ewram, atkOutAddr + 8u, dmg);

    emotion = (ext && ext->getEmotionF49C) ? (u8)ext->getEmotionF49C(side, ext->ctx) : 0u;
    {
        u8 mood = emotion;
        u8 playSfx2x = RomEmotionApplyChip2xRule(rec->flags09, emotion, &dmg, &mood, &clearAnger);
        ew_w16(ewram, atkOutAddr + 8u, dmg);
        if (playSfx2x != 0u) {
            if (ext && ext->setEmotionF4DE) { ext->setEmotionF4DE(side, 0x99u, ext->ctx); }
            if (ext && ext->playSfx) { ext->playSfx(0x1BBu, ext->ctx); }
        } else if (clearAnger != 0u && ext && ext->clearAngerC5EA) {
            ext->clearAngerC5EA(ext->ctx);
        }
    }

    if ((rec->flags09 & 4u) != 0u) {
        RomBattleSideCounterAddSat(ewram, side, 6u, 1u);
    }
    if ((ew_r8(ewram, handAddr + cur + 0x44u) & 2u) == 0u && (rec->flags09 & 0x20u) != 0u) {
        if (ext && ext->incCounter8020) { ext->incCounter8020(side, 2u, 1u, ext->ctx); }
        if (ew_ok(slAddr + 0x18u, 4u, 4u)) {
            u32 st = ew_r32(ewram, slAddr + 0x18u);
            u32 enc = ew_ok(st + 0x3Cu, 4u, 4u) ? ew_r32(ewram, st + 0x3Cu) : 0u;
            u8 encFlags = 0u;
            u32 haveEnc = 0u;
            if (rom && enc >= 0x08000000u && (enc - 0x08000000u) + 7u <= romSize) {
                encFlags = rom[(enc - 0x08000000u) + 6u];
                haveEnc = 1u;
            } else if (ew_ok(enc + 6u, 1u, 1u)) {
                encFlags = ew_r8(ewram, enc + 6u);
                haveEnc = 1u;
            }
            if (haveEnc != 0u && (encFlags & 0x40u) == 0u) {
                if (ext && ext->setEmotionF4DE) { ext->setEmotionF4DE(side, 0u, ext->ctx); }
                if (ext && ext->clearAngerC5EA) { ext->clearAngerC5EA(ext->ctx); }
            }
        }
    }

    if (ext && ext->onChipFinishECFE) {
        ext->onChipFinishECFE(chipId, ext->ctx);
    }

    karma = (s32)RomBattleGetSideKarma(ewram, side);
    resultFamily = RomChipCheckKarmaUse470(karma, rec->rest[5], rec->unk0B, &karmaFailed);
    if (karmaFailed != 0u) {
        ew_w8(ewram, atkOutAddr + 3u, 4u);
    }
    return resultFamily;
}

u8 RomGbaChipAttackResolve(u8 *ewram, u32 slAddr, u32 actorAddr, u32 atkOutAddr,
                           u8 useFlagR0,
                           const struct RomChipRecord44 *chipTable, u32 chipCount,
                           const struct RomChipAttackExtCallbacks *ext)
{
    return RomGbaChipAttackResolveEx(ewram, (const u8 *)0, 0u,
                                     slAddr, actorAddr, atkOutAddr,
                                     useFlagR0, chipTable, chipCount, ext);
}

/* --- cprep9 Part C1: BN4_CHIP_ATTACK leaf callees (RS == BM) --- */

/* 0x0800C47A: pure leaf — returns 0x8000 for Metal(9)/Aqua(11)/Proto(7) Soul matching chip subKind */
u32 RomSoulChipBonus2xFlag(const struct RomChipRecord44 *rec, u8 form24)
{
    if (!rec) {
        return 0u;
    }
    if (form24 == 9u && (rec->subKind == 0x0Bu || rec->subKind == 0x0Cu)) {
        return 0x8000u;
    }
    if (form24 == 0x0Bu && rec->subKind == 1u) {
        return 0x8000u;
    }
    if (form24 == 7u && rec->subKind == 6u) {
        return 0x8000u;
    }
    return 0u;
}

/* 0x0800C4C4: pure leaf — returns 0x4000 for Thunder(6) Soul matching non-dimming Elec/Wind chip */
u32 RomSoulChipBonusChargeFlag(const struct RomChipRecord44 *rec, u8 form24)
{
    if (!rec || form24 != 6u) {
        return 0u;
    }
    if ((rec->flags09 & 2u) == 0u || (rec->flags09 & 1u) != 0u) {
        return 0u;
    }
    if (rec->subKind == 0x0Cu || rec->subKind == 2u) {
        return 0x4000u;
    }
    return 0u;
}

/* 0x0800C67E: pure EWRAM leaf — clears 0x300B at 0x02039600 and writes 0xB3 sentinels */
void RomGbaResetEmotionHistBuf(u8 *ewram)
{
    u32 i;
    if (!ewram || !ew_ok(0x02039600u, 0x300u, 4u)) {
        return;
    }
    for (i = 0u; i < 0x300u; i += 4u) {
        ew_w32(ewram, 0x02039600u + i, 0u);
    }
    ew_w8(ewram, 0x02039600u, 0xB3u);
    ew_w8(ewram, 0x02039780u, 0xB3u);
}

/* 0x0800C5EA: ClearAngerState — clears status bit 0x200000, resets 0x02039600, clears AI anger fields */
void RomGbaClearAngerState(u8 *ewram, u32 actorAddr,
                           void (*setEmotionFn)(u32 side, u32 mood, void *ctx), void *ctx)
{
    u32 coll;
    u32 ai;
    if (!ewram || !ew_ok(actorAddr + 0x5Cu, 4u, 4u)) {
        return;
    }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (ew_ok(coll + 0x64u, 4u, 4u)) {
        ew_w32(ewram, coll + 0x64u, ew_r32(ewram, coll + 0x64u) & ~(1u << 21));
    }
    RomGbaResetEmotionHistBuf(ewram);
    ai = ew_r32(ewram, actorAddr + 0x58u);
    if (ew_ok(ai, 0x58u, 4u)) {
        ew_w16(ewram, ai + 0x2Eu, 0u);
        ew_w8(ewram, ai + 1u, 0u);
        ew_w8(ewram, ai + 2u, 0u);
        ew_w32(ewram, ai + 0x54u, 0u);
    }
    if (setEmotionFn) {
        setEmotionFn((u32)ew_r8(ewram, actorAddr + 0x16u), 0x80u, ctx);
    }
}

/* 0x0800ECE6 / 0x0800ECF2 / 0x0800EC68: pure EWRAM leaf — records chip usage counts at 0x02001BB0 & 0x02006F50 */
void RomGbaChipUsageRecord(u8 *ewram, u32 slAddr, u32 actorAddr,
                           u16 chipId, u8 handFlag44, u8 handFlag3E,
                           const struct RomChipRecord44 *chipTable, u32 chipCount)
{
    u32 st;
    const struct RomChipRecord44 *rec;
    u16 delta1 = 0u;
    u16 delta2 = 0u;
    u32 addr1;
    u32 addr2;

    if (!ewram || !ew_ok(slAddr + 0x18u, 4u, 4u) || !ew_ok(actorAddr + 0x17u, 1u, 1u)) {
        return;
    }
    st = ew_r32(ewram, slAddr + 0x18u);
    if (!ew_ok(st + 0x0Eu, 1u, 1u)) {
        return;
    }
    if ((ew_r8(ewram, st + 0x0Du) ^ ew_r8(ewram, actorAddr + 0x16u)) != 0u) {
        return;
    }
    rec = RomGetChipRecord(chipTable, chipCount, chipId);
    if (!rec || (rec->libraryNum & 4u) == 0u) {
        return;
    }
    /* Note: asm checks cmp r2, #1 (r2 = 4 from `movs r2, #4` right above!) -> always > 1, so delta1 = 0!
     * Wait: preserve exact asm quirk: r2 is 4 after `movs r2, #4; tst r1, r2`, so `cmp r2, #1; bgt` ALWAYS skips! */
    (void)handFlag44;
    addr1 = 0x02001BB0u + ((u32)chipId << 1);
    if (ew_ok(addr1, 2u, 2u)) {
        ew_w16(ewram, addr1, (u16)(ew_r16(ewram, addr1) + delta1));
    }
    if (rec->chipClass == 0u || rec->chipClass == 1u) {
        delta2 = ((s32)(u32)handFlag3E <= 1) ? 1u : 3u;
    } else if (rec->chipClass == 2u || rec->chipClass == 4u) {
        delta2 = 1u;
    } else {
        return;
    }
    addr2 = 0x02006F50u + ((u32)chipId << 1);
    if (ew_ok(addr2, 2u, 2u)) {
        ew_w16(ewram, addr2, (u16)(ew_r16(ewram, addr2) + delta2));
    }
}

/* 0x0800ECFE: ChipComboHistPush — pushes chipId into 0x02037C60 + side*0x10; calls flushFn (0x0800ED46) on tile change/non-trackable */
void RomGbaChipComboHistPush(u8 *ewram, u32 actorAddr, u16 chipId,
                             const struct RomChipRecord44 *chipTable, u32 chipCount,
                             void (*flushFn)(void *ctx), void *ctx)
{
    const struct RomChipRecord44 *rec = RomGetChipRecord(chipTable, chipCount, chipId);
    u32 side;
    u32 hist;
    u8 cnt;
    u16 curTile;

    if (!ewram || !ew_ok(actorAddr + 0x17u, 1u, 1u)) {
        return;
    }
    if (!rec || (rec->libraryNum & 4u) == 0u) {
        if (flushFn) { flushFn(ctx); }
        return;
    }
    side = (u32)ew_r8(ewram, actorAddr + 0x16u);
    hist = 0x02037C60u + side * 0x10u;
    if (!ew_ok(hist, 0x10u, 2u)) {
        return;
    }
    cnt = ew_r8(ewram, hist);
    curTile = ew_r16(ewram, actorAddr + 0x12u);
    if (cnt != 0u) {
        if (curTile != ew_r16(ewram, hist + 2u)) {
            if (flushFn) { flushFn(ctx); }
            ew_w16(ewram, hist + 2u, curTile);
        }
    } else {
        ew_w16(ewram, hist + 2u, curTile);
    }
    cnt = ew_r8(ewram, hist);
    if (ew_ok(hist + 4u + ((u32)cnt << 1), 2u, 2u)) {
        ew_w16(ewram, hist + 4u + ((u32)cnt << 1), chipId);
    }
    ew_w8(ewram, hist, (u8)(cnt + 1u));
    ew_w8(ewram, hist + 1u, 0x1Eu);
}
