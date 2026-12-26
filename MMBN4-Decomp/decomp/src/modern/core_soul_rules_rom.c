#include "modern_api.h"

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

/* 0x0800E194 (BattleBoostHandNull10 — NumberSoul):
 * Walks hand queue from cursor to 0xFFFF sentinel; adds +10 (0x0A) to dmg[k]
 * (+0x24 relative to chip slot) for every chip with (flags09 & 2) && subKind == 0x0C. */
u32 RomSoulBoostHandNull10(struct RomBattleHandQueueDmg *hq,
                           const struct RomChipRecord44 *chipTable,
                           u32 chipCount)
{
    u32 boosted = 0u;
    u32 idx;
    if (!hq || !chipTable) {
        return 0u;
    }
    for (idx = (u32)hq->cursor; idx < 6u; idx++) {
        u16 chipId = hq->chips[idx];
        const struct RomChipRecord44 *rec;
        if (chipId == 0xFFFFu) {
            break;
        }
        rec = RomGetChipRecord(chipTable, chipCount, chipId);
        if (rec && (rec->flags09 & 0x02u) != 0u && rec->subKind == 0x0Cu) {
            hq->dmg[idx] = (u16)(hq->dmg[idx] + 0x0Au);
            boosted++;
        }
    }
    return boosted;
}

/* 0x0800E1CA (BattleBoostHandNullBreak30 — GutsSoul):
 * Adds +30 (0x1E) to dmg[k] for every hand chip with (flags09 & 2)
 * and subKind == 0x0C (Null) OR subKind == 0x08 (Break). */
u32 RomSoulBoostHandNullBreak30(struct RomBattleHandQueueDmg *hq,
                                const struct RomChipRecord44 *chipTable,
                                u32 chipCount)
{
    u32 boosted = 0u;
    u32 idx;
    if (!hq || !chipTable) {
        return 0u;
    }
    for (idx = (u32)hq->cursor; idx < 6u; idx++) {
        u16 chipId = hq->chips[idx];
        const struct RomChipRecord44 *rec;
        if (chipId == 0xFFFFu) {
            break;
        }
        rec = RomGetChipRecord(chipTable, chipCount, chipId);
        if (rec && (rec->flags09 & 0x02u) != 0u &&
            (rec->subKind == 0x0Cu || rec->subKind == 0x08u)) {
            hq->dmg[idx] = (u16)(hq->dmg[idx] + 0x1Eu);
            boosted++;
        }
    }
    return boosted;
}

/* 0x0800E208 (BattleBoostHandWind10 — WindSoul):
 * Adds +10 (0x0A) to dmg[k] for every hand chip with (flags09 & 2) && subKind == 0x0A. */
u32 RomSoulBoostHandWind10(struct RomBattleHandQueueDmg *hq,
                           const struct RomChipRecord44 *chipTable,
                           u32 chipCount)
{
    u32 boosted = 0u;
    u32 idx;
    if (!hq || !chipTable) {
        return 0u;
    }
    for (idx = (u32)hq->cursor; idx < 6u; idx++) {
        u16 chipId = hq->chips[idx];
        const struct RomChipRecord44 *rec;
        if (chipId == 0xFFFFu) {
            break;
        }
        rec = RomGetChipRecord(chipTable, chipCount, chipId);
        if (rec && (rec->flags09 & 0x02u) != 0u && rec->subKind == 0x0Au) {
            hq->dmg[idx] = (u16)(hq->dmg[idx] + 0x0Au);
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
