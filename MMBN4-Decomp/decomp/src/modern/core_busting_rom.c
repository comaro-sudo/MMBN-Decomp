/*
 * core_busting_rom.c — ROM-traced Battle Mode Flags, Stats, Multi-Delete & Busting Level
 *
 * Directly translated from MMBN4 US (RS/BM) code_00.s & code_01.s:
 *   0x08007EEC  BattleGetModeFlags     (75-entry BN4_BATTLE_MODE_FLAGS at 0x08018787)
 *   0x08008020  BattleStatSet          (0x0203DC80, 2 sides x 8 bytes)
 *   0x0800802A  BattleStatGet
 *   0x08008034  BattleStatAdd          (saturating at 0xFF)
 *   0x08008048  BattleStatSub          (saturating at 0)
 *   0x0800805A  BattleStatClearAll     (zero 16 bytes)
 *   0x080081BC  BattleScoreBustingLevel (virus/boss/PvP scoring -> 1..11, 11=S)
 *   0x0800836C  MultiDeleteStep        (peak update, Double/Triple banner, 10f window)
 *   0x08008398  MultiDeleteRecordKill  (cur++, window = 10)
 *   0x080083E8  BattleFindBossIndex    (22-entry table at 0x0800840C)
 *   0x080084DC  BattleEval3RoundMatch  (+1 P0, -1 P1, 2 draw, 0 ongoing)
 *   0x08008558  BattleCalcBustingLevel (routes bgOrMode & modeFlags -> Score)
 *
 * Caller contract audit (mmbn-contract.exe):
 *   0 CPSR flag-branch callers across all 12 functions.
 */

#include <string.h>
#include "modern_api.h"

/* 0x08018787: BN4_BATTLE_MODE_FLAGS (75 modes, RS == BM).
 * Note: in the GBA ROM this table sits at odd address 0x08018787; ARM7TDMI
 * LDRH rotates unaligned halfwords so modes 1..74 read identically and mode 0
 * picks up 0x0106 whose low byte is still 0x06 (callers only test bits 0..7).
 */
static const u16 s_battleModeFlags[75] = {
    0x0006u, 0x000Eu, 0x0004u, 0x000Cu, 0x0002u,
    0x000Au, 0x0000u, 0x0008u, 0x0016u, 0x001Eu,
    0x0014u, 0x001Cu, 0x0012u, 0x001Au, 0x0010u,
    0x0008u, 0x0026u, 0x002Eu, 0x0024u, 0x002Cu,
    0x0022u, 0x002Au, 0x0020u, 0x0028u, 0x0036u,
    0x003Eu, 0x0034u, 0x003Cu, 0x0032u, 0x003Au,
    0x0030u, 0x0028u, 0x0007u, 0x000Fu, 0x0005u,
    0x000Du, 0x0003u, 0x000Bu, 0x0001u, 0x0009u,
    0x0017u, 0x001Fu, 0x0015u, 0x001Du, 0x0013u,
    0x001Bu, 0x0011u, 0x0009u, 0x0027u, 0x002Fu,
    0x0025u, 0x002Du, 0x0023u, 0x002Bu, 0x0021u,
    0x0029u, 0x0037u, 0x003Fu, 0x0035u, 0x003Du,
    0x0033u, 0x003Bu, 0x0031u, 0x0039u, 0x0031u,
    0x0031u, 0x0031u, 0x0031u, 0x00A9u, 0x0029u,
    0x00A3u, 0x00A1u, 0x00A1u, 0x00A3u, 0x00A1u
};

/* 0x0800833C: BCD MM:SS.CC time thresholds per category [0=virus, 1=boss, 2=PvP] */
static const u32 s_bustingTimeThresholds[3][3] = {
    { 0x00000500u, 0x00001200u, 0x00003600u },
    { 0x00003000u, 0x00004000u, 0x00005000u },
    { 0x00003000u, 0x00004500u, 0x00010000u }
};

/* 0x08008360: base time scores per category and tier (0..3) */
static const u8 s_bustingTimeScores[3][4] = {
    {  7u, 6u, 5u, 4u },
    { 10u, 8u, 6u, 4u },
    { 10u, 8u, 6u, 4u }
};

/* 0x0800840C: 22 boss/Navi encounter IDs (RS == BM) */
static const u8 s_bossEncounterIds[22] = {
    0x83u, 0x87u, 0x8Bu, 0x8Fu, 0x93u, 0x97u, 0x9Bu, 0x9Fu,
    0xA3u, 0xA7u, 0xABu, 0xAFu, 0xB3u, 0xB7u, 0xBBu, 0xBFu,
    0xC3u, 0xD3u, 0xD7u, 0xDBu, 0xE5u, 0xE3u
};

/* 0x08007EEC: BattleGetModeFlags */
u16 RomBattleGetModeFlags(u8 modeId) {
    if (modeId >= 75u) {
        return 0u;
    }
    return s_battleModeFlags[modeId];
}

/* 0x0800805A: BattleStatClearAll */
void RomBattleStatsClear(struct RomBattleStats *st) {
    if (!st) {
        return;
    }
    memset(st->stats, 0, sizeof(st->stats));
}

/* 0x08008020: BattleStatSet */
void RomBattleStatSet(struct RomBattleStats *st, u32 side, u32 statIdx, u8 value) {
    if (!st || side >= 2u || statIdx >= 8u) {
        return;
    }
    st->stats[side][statIdx] = value;
}

/* 0x0800802A: BattleStatGet */
u8 RomBattleStatGet(const struct RomBattleStats *st, u32 side, u32 statIdx) {
    if (!st || side >= 2u || statIdx >= 8u) {
        return 0u;
    }
    return st->stats[side][statIdx];
}

/* 0x08008034: BattleStatAdd (saturating at 0xFF) */
void RomBattleStatAdd(struct RomBattleStats *st, u32 side, u32 statIdx, u8 delta) {
    u32 sum;

    if (!st || side >= 2u || statIdx >= 8u) {
        return;
    }
    sum = (u32)st->stats[side][statIdx] + (u32)delta;
    if (sum > 0xFFu) {
        sum = 0xFFu;
    }
    st->stats[side][statIdx] = (u8)sum;
}

/* 0x08008048: BattleStatSub (saturating at 0) */
void RomBattleStatSub(struct RomBattleStats *st, u32 side, u32 statIdx, u8 delta) {
    s32 diff;

    if (!st || side >= 2u || statIdx >= 8u) {
        return;
    }
    diff = (s32)st->stats[side][statIdx] - (s32)delta;
    if (diff < 0) {
        diff = 0;
    }
    st->stats[side][statIdx] = (u8)diff;
}

/* 0x08008398: MultiDeleteRecordKill */
void RomMultiDeleteRecordKill(struct RomMultiDeleteState *md) {
    if (!md) {
        return;
    }
    md->curMultiDelete = (u8)(md->curMultiDelete + 1u);
    md->windowFrames = 10u;
}

/* 0x0800836C: MultiDeleteStep -> returns banner index (0=Double, 1=Triple) or -1 */
s32 RomMultiDeleteStep(struct RomMultiDeleteState *md) {
    s32 banner = -1;

    if (!md) {
        return -1;
    }
    if (md->curMultiDelete > md->maxMultiDelete) {
        md->maxMultiDelete = md->curMultiDelete;
        if (md->curMultiDelete >= 2u) {
            banner = (s32)md->curMultiDelete - 2;
        }
    }
    if (md->windowFrames != 0u) {
        md->windowFrames = (u8)(md->windowFrames - 1u);
    } else {
        md->curMultiDelete = 0u;
    }
    return banner;
}

/* 0x080083E8: BattleFindBossIndex */
u8 RomBattleFindBossIndex(u8 encounterId) {
    u32 i;

    for (i = 0u; i < 22u; ++i) {
        if (s_bossEncounterIds[i] == encounterId) {
            return (u8)i;
        }
    }
    return 0xFFu;
}

/* 0x080084DC: BattleEval3RoundMatch */
s32 RomBattleEval3RoundMatch(u8 p0Wins, u8 p1Wins, u8 roundsPlayed) {
    s32 rem = 3 - (s32)roundsPlayed;

    if ((s32)p0Wins > (s32)p1Wins + rem) {
        return 1;
    }
    if ((s32)p1Wins > (s32)p0Wins + rem) {
        return -1;
    }
    if (roundsPlayed >= 3u) {
        return 2;
    }
    return 0;
}

/* 0x080081BC: BattleScoreBustingLevel */
u32 RomBattleScoreBustingLevel(const struct RomBattleStats *stats,
                               const struct RomBustingInput *in) {
    u32 cat;
    u32 mask;
    s32 score = 0;

    if (!stats || !in || in->category >= 3u) {
        return 1u;
    }
    cat = in->category;
    mask = (cat == 2u) ? 0x71u : 0x0Fu;

    /* Bit 0 (0x01): battle duration in BCD MM:SS.CC */
    if ((mask & 0x01u) != 0u) {
        u32 bcd = RomBcdTime(in->elapsedFrames);
        u32 tier;

        for (tier = 0u; tier < 3u; ++tier) {
            if ((s32)bcd <= (s32)s_bustingTimeThresholds[cat][tier]) {
                break;
            }
        }
        score = (s32)s_bustingTimeScores[cat][tier];
    }

    /* Bit 1 (0x02): hits taken (stat 3) */
    if ((mask & 0x02u) != 0u) {
        u8 hits = RomBattleStatGet(stats, in->side, 3u);
        if (hits < 4u) {
            score += (1 - (s32)hits);
        } else {
            score -= 3;
        }
    }

    /* Bit 2 (0x04): steps moved (stat 4) */
    if ((mask & 0x04u) != 0u) {
        u8 steps = RomBattleStatGet(stats, in->side, 4u);
        if (steps <= 2u) {
            score += 1;
        }
    }

    /* Bit 3 (0x08): peak simultaneous deletes */
    if ((mask & 0x08u) != 0u) {
        score += ((s32)in->maxMultiDelete - 1) * 2;
    }

    /* Bit 4 (0x10): PvP remaining HP ratio */
    if ((mask & 0x10u) != 0u && in->hasSelfActor != 0u) {
        u32 hp = (u32)in->selfHp;
        u32 maxHp = (u32)in->selfMaxHp;
        s32 hpBonus = 0;

        if (hp >= (maxHp >> 1)) {
            hpBonus = 1;
            if (hp >= ((maxHp >> 2) + (maxHp >> 1))) {
                hpBonus = 2;
                if (hp >= maxHp) {
                    hpBonus = 3;
                }
            }
        }
        score += hpBonus;
    }

    /* Bit 5 (0x20): PvP stat 5 penalty */
    if ((mask & 0x20u) != 0u) {
        u32 v = (u32)RomBattleStatGet(stats, in->side, 5u);
        s32 pen = 0;

        if (v == 1u) {
            pen = -1;
        } else if (v >= 2u) {
            if (v >= 4u) {
                v = 3u;
            }
            pen = -(s32)((v - 1u) * 2u);
        }
        score += pen;
    }

    /* Bit 6 (0x40): PvP MaxHP handicap (underdog bonus / overdog penalty) */
    if ((mask & 0x40u) != 0u && in->hasSelfActor != 0u && in->hasOppActor != 0u) {
        s32 diff = (s32)in->selfMaxHp - (s32)in->oppMaxHp;
        u32 underdog = 0u;
        s32 adj;

        if (diff < 0) {
            underdog = 1u;
            diff = -diff;
        }
        adj = diff / 100;
        if (adj > 1) {
            adj = (adj & ~1);
            if (adj > 4) {
                adj = 4;
            }
        }
        if (underdog == 0u) {
            adj = -adj;
        }
        score += adj;
    }

    if (score <= 0) {
        score = 1;
    } else if (score > 11) {
        score = 11;
    }
    return (u32)score;
}

/* 0x08008558: BattleCalcBustingLevel */
u32 RomBattleCalcBustingLevel(const struct RomBattleStats *stats,
                              const struct RomBustingInput *baseIn,
                              u32 bgOrMode, u8 modeId,
                              u8 localSide, u8 matchWinnerFlag) {
    struct RomBustingInput in;

    if (!stats || !baseIn) {
        return 1u;
    }
    in = *baseIn;
    if (bgOrMode < 0x46u) {
        u16 flags = RomBattleGetModeFlags(modeId);
        in.category = ((flags & 8u) != 0u) ? 1u : 0u;
        in.side = 0u;
    } else {
        in.category = 2u;
        in.side = (matchWinnerFlag == 1u) ? (u32)localSide : ((u32)localSide ^ 1u);
    }
    return RomBattleScoreBustingLevel(stats, &in);
}
