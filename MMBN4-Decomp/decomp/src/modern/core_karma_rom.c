/*
 * core_karma_rom.c — ROM-traced Emotion Window, Mood, Karma & DarkChip HP Drain
 *
 * Directly translated from MMBN4 US (RS/BM) code_00.s (0x0800F49C..0x0800F730):
 *   0x0800F49C  BN4_EMOTION            (0=Normal, 1=Anxious, 2=FullSynchro, 3=Anger, 4=Form, 5=Evil)
 *   0x0800F4DE  BN4_MOOD_SET           (no-op if mood==0 or locked)
 *   0x0800F4FA  MoodAddClampedFF       (saturating +delta up to 0xFF)
 *   0x0800F51E  MoodAddClampedFE       (saturating +delta up to 0xFE; preserves 0xFF)
 *   0x0800F546  MoodSubClamped1        (saturating -delta down to 1)
 *   0x0800F56A  KarmaToInitialMood     (karma 0..1000 -> initial mood byte)
 *   0x0800F5BC  KarmaPostBattleUpdate  (DarkChip / Soul / Light post-battle karma update, clamped 0..1000)
 *   0x0800F6C4  DarkChipDrainMaxHp     (permanent -1 base MaxHP if DarkChip used, cap 499 = 0x1F3)
 *
 * Caller contract audit (mmbn-contract.exe):
 *   0 CPSR flag-branch callers across all 12 functions in 0x0800F480..0x0800F6C4.
 */

#include "core_ewram_rom.h"

/* 0x0800F49C: BN4_EMOTION */
u32 RomBattleGetEmotion(u8 moodByte, u8 formId, u16 angerTimer) {
    if (formId != 0u && formId != 15u) {
        return ROM_EMOTION_FORM;
    }
    if (angerTimer != 0u) {
        return ROM_EMOTION_ANGER;
    }
    if (moodByte == 0u) {
        return ROM_EMOTION_EVIL;
    }
    if (moodByte == 0xFFu) {
        return ROM_EMOTION_FULL_SYNCHRO;
    }
    if (moodByte >= 0x41u) {
        return ROM_EMOTION_NORMAL;
    }
    return ROM_EMOTION_ANXIOUS;
}

/* 0x0800F4DE: BN4_MOOD_SET */
u8 RomMoodSet(u8 curMood, u8 newMood, u8 locked) {
    if (locked != 0u || curMood == 0u) {
        return curMood;
    }
    return newMood;
}

/* 0x0800F4FA: MoodAddClampedFF (asm: adds r1, r4; cmp r1, #0xFF; ble -> signed compare on full u32 r1) */
u8 RomMoodAddClampedFF(u8 curMood, u32 delta, u8 locked) {
    s32 v;

    if (locked != 0u || curMood == 0u) {
        return curMood;
    }
    v = (s32)((u32)curMood + delta);
    if (v > 0xFF) {
        v = 0xFF;
    }
    return (u8)v;
}

/* 0x0800F51E: MoodAddClampedFE (asm: adds r1, r4; cmp r1, #0xFE; ble -> signed compare on full u32 r1) */
u8 RomMoodAddClampedFE(u8 curMood, u32 delta, u8 locked) {
    s32 v;

    if (locked != 0u || curMood == 0u || curMood == 0xFFu) {
        return curMood;
    }
    v = (s32)((u32)curMood + delta);
    if (v > 0xFE) {
        v = 0xFE;
    }
    return (u8)v;
}

/* 0x0800F546: MoodSubClamped1 (asm: subs r1, r4; cmp r1, #1; bge -> signed compare on full u32 r1) */
u8 RomMoodSubClamped1(u8 curMood, u32 delta, u8 locked) {
    s32 v;

    if (locked != 0u || curMood == 0u) {
        return curMood;
    }
    v = (s32)((u32)curMood - delta);
    if (v < 1) {
        v = 1;
    }
    return (u8)v;
}

/* 0x0800F5A6 (RS == BM, cprep5 B2): read side's battle karma u16 at [0x0203BEC0 + side*0x40 + 0x36] */
u16 RomBattleGetSideKarma(const u8 *ewram, u32 side) {
    u32 addr = 0x0203BEC0u + side * 0x40u + 0x36u;
    if (!ewram || !ew_ok(addr, 2u, 2u)) {
        return 0u;
    }
    return ew_r16(ewram, addr);
}

/* 0x0800F5B0 (RS == BM, cprep5 B2): write side's battle karma u16 at [0x0203BEC0 + side*0x40 + 0x36] */
void RomBattleSetSideKarma(u8 *ewram, u32 side, u16 karma) {
    u32 addr = 0x0203BEC0u + side * 0x40u + 0x36u;
    if (!ewram || !ew_ok(addr, 2u, 2u)) {
        return;
    }
    ew_w16(ewram, addr, karma);
}

/* 0x080406A4 (BM 0x080406AC, cprep6 A3): tests event flag 0x1187 (TestEventFlagHL(0x11, 0x87)) */
u32 RomBattleIsDemoOrLockedFlag(const u8 *ewram, u32 flagsBaseAddr) {
    return RomGbaEventFlagTest(ewram, flagsBaseAddr, 0x1187u);
}

/* 0x0800F56A: KarmaToInitialMood */
u8 RomKarmaToInitialMood(s32 karma, u32 forceFullSynchro) {
    if (karma < 470) {
        return 0u;
    }
    if (karma < 250) {
        /* Matches ROM verbatim: 0x0800F57A compares against 0xFA (250). */
        return 0x40u;
    }
    if (forceFullSynchro == 1u) {
        return 0xFFu;
    }
    if (karma >= 1000) {
        return 0xBEu;
    }
    return (u8)((karma / 20) + 0x80);
}

/* 0x0800F5BC: KarmaPostBattleUpdate */
u16 RomKarmaPostBattleUpdate(const struct RomKarmaUpdateInput *in) {
    s32 karma;

    if (!in) {
        return 0u;
    }
    karma = (s32)in->curKarma;

    if ((in->recordFlags & 0x40u) == 0u && in->bgOrMode < 0x46u) {
        if (in->darkAttackUsed != 0u) {
            if (karma >= 500) {
                karma = 480;
            } else if (karma >= 470) {
                karma -= 10;
            } else {
                karma -= 1;
            }
        } else if (in->darkSupportUsed != 0u) {
            if (karma >= 500) {
                karma = 480;
            } else if (karma >= 470) {
                karma -= 4;
            } else {
                karma -= 1;
            }
        } else if (in->soulUsed == 0u) {
            if (karma >= 500) {
                if (in->lightBonusFlag != 0u) {
                    karma += 1;
                }
            } else if (karma >= 300) {
                karma += 1;
            }
        } else {
            s32 threshold = ((s32)in->baseMaxHp + 4) / 5;
            if (threshold > (s32)in->scaledBgOrMode) {
                karma += 1;
            } else {
                karma += 3;
            }
        }
    }

    if (karma < 0) {
        karma = 0;
    } else if (karma > 1000) {
        karma = 1000;
    }
    return (u16)karma;
}

/* 0x0800F6C4: DarkChipDrainMaxHp (returns 1 if drained, 0 otherwise) */
u32 RomDarkChipDrainMaxHp(u16 *baseMaxHp, u16 *darkHpDrained,
                          u8 recordFlags, u32 bgOrMode,
                          u8 darkAttackUsed, u8 darkSupportUsed) {
    if (!baseMaxHp || !darkHpDrained) {
        return 0u;
    }
    if ((recordFlags & 0x40u) != 0u || bgOrMode >= 0x46u) {
        return 0u;
    }
    if (darkAttackUsed == 0u && darkSupportUsed == 0u) {
        return 0u;
    }
    if (*darkHpDrained >= 0x1F3u || *baseMaxHp <= 1u) {
        return 0u;
    }
    *baseMaxHp = (u16)(*baseMaxHp - 1u);
    *darkHpDrained = (u16)(*darkHpDrained + 1u);
    return 1u;
}

/* 0x08047694 (cprep9 C3): NaviCust bug level lookup (pure EWRAM leaf: clamp([[sl+0x64] + bugId], 3)) */
u32 RomGbaNaviCustBugLevel(const u8 *ewram, u32 slAddr, u32 bugId)
{
    u32 base;
    u8 val;
    if (!ewram || !ew_ok(slAddr + 0x64u, 4u, 4u)) {
        return 0u;
    }
    base = ew_r32(ewram, slAddr + 0x64u);
    if (!ew_ok(base + bugId, 1u, 1u)) {
        return 0u;
    }
    val = ew_r8(ewram, base + bugId);
    return ((s32)(u32)val > 3) ? 3u : (u32)val;
}

/* 0x0802D4D4 (BM +4, cprep9 C3): RecalcMaxHp (pure EWRAM leaf; unblocks karma 0x0800F6C4) */
void RomGbaRecalcMaxHp(u8 *ewram, u32 slAddr)
{
    u32 prog;
    u32 gs;
    u32 nc;
    u16 maxHp;
    if (!ewram || !ew_ok(slAddr + 0x6Cu, 4u, 4u)) {
        return;
    }
    prog = ew_r32(ewram, slAddr + 0x44u);
    gs = ew_r32(ewram, slAddr + 0x40u);
    nc = ew_r32(ewram, slAddr + 0x6Cu);
    if (!ew_ok(prog + 0x14u, 4u, 2u) || !ew_ok(gs + 0x20u, 4u, 2u) || !ew_ok(nc, 2u, 2u)) {
        return;
    }
    maxHp = ew_r16(ewram, prog + 0x16u);
    if (RomGbaNaviCustBugLevel(ewram, slAddr, 0x0Au) != 0u) {
        maxHp = (u16)(maxHp >> 1);
        if (maxHp == 0u) {
            maxHp = 1u;
        }
    }
    maxHp = (u16)(maxHp + ew_r16(ewram, nc));
    ew_w16(ewram, gs + 0x22u, maxHp);
    if ((s32)(u32)maxHp < (s32)(u32)ew_r16(ewram, gs + 0x20u)) {
        ew_w16(ewram, gs + 0x20u, maxHp);
        ew_w16(ewram, prog + 0x14u, maxHp);
    }
}
