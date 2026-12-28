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

/* 0x0802D4D4 (BM +4, cprep9 C3, fixed cprep23 A5): RecalcMaxHp (pure EWRAM leaf;
 * keeps 32-bit width across maxHp + naviCust before signed compare, matching ARM7TDMI). */
void RomGbaRecalcMaxHp(u8 *ewram, u32 slAddr)
{
    u32 prog;
    u32 gs;
    u32 nc;
    u32 maxHp;
    if (!ewram || !ew_ok(slAddr + 0x6Cu, 4u, 4u)) {
        return;
    }
    prog = ew_r32(ewram, slAddr + 0x44u);
    gs = ew_r32(ewram, slAddr + 0x40u);
    nc = ew_r32(ewram, slAddr + 0x6Cu);
    if (!ew_ok(prog + 0x14u, 4u, 2u) || !ew_ok(gs + 0x20u, 4u, 2u) || !ew_ok(nc, 2u, 2u)) {
        return;
    }
    maxHp = (u32)ew_r16(ewram, prog + 0x16u);
    if (RomGbaNaviCustBugLevel(ewram, slAddr, 0x0Au) != 0u) {
        maxHp >>= 1;
        if (maxHp == 0u) {
            maxHp = 1u;
        }
    }
    maxHp += (u32)ew_r16(ewram, nc);
    ew_w16(ewram, gs + 0x22u, (u16)maxHp);
    if ((s32)maxHp < (s32)(u32)ew_r16(ewram, gs + 0x20u)) {
        ew_w16(ewram, gs + 0x20u, (u16)maxHp);
        ew_w16(ewram, prog + 0x14u, (u16)maxHp);
    }
}

/* ============================================================================
 * cprep21: Emotion/Mood callers, Full Synchro trigger & aura (EWRAM-only)
 *   Leaves (RS == BM):
 *     0x0800F59C  RomGbaNaviCustClearMoodVar0
 *     0x08007A12  RomGbaBattleIsNotActive
 *     0x08007A8C  RomGbaBattleGetState32
 *     0x08007CE6  RomGbaBattleCountEnemiesInIdRange
 *     0x08008020  RomGbaBattleSetSideFlag
 *     0x0800C67E  RomGbaClearAngerActionBuf
 *   Mood/Emotion callers & Full Synchro trigger (RS == BM):
 *     0x0800C5EA  RomGbaBattleCalmAnger
 *     0x0800C560  RomGbaBattleStepAngerMode
 *     0x0800EBC8  RomGbaBattleCheckDarkSoulAutoFlag
 *     0x080131E4  RomGbaBattleApplyHitMoodDelta  (THE Full Synchro trigger)
 *     0x08013318  RomGbaBattleCheckDarkHoleCleanse
 *     0x0800D836  RomGbaBattleInitActorMoodAndFlags
 *   Full Synchro aura (BM +0x0C):
 *     0x080CD276  RomGbaSynchroAuraSpawn
 *     0x080CD1E8  RomGbaSynchroAuraStep
 * ============================================================================ */

static u32 kr_side_emotion(const u8 *ewram, u32 side) {
    u32 naviAddr = 0x0203BEC0u + side * 0x40u;
    u32 aiSideAddr = 0x020358B0u + side * 0xC0u;
    u8 mood, form;
    u16 anger;
    if (!ew_ok(naviAddr, 0x40u, 2u) || !ew_ok(aiSideAddr + 0x2Eu, 2u, 2u)) {
        return ROM_EMOTION_NORMAL;
    }
    mood = (u8)ew_r8(ewram, naviAddr + 0x00u);
    form = (u8)ew_r8(ewram, naviAddr + 0x24u);
    anger = ew_r16(ewram, aiSideAddr + 0x2Eu);
    return RomBattleGetEmotion(mood, form, anger);
}

static void kr_mood_set_side(u8 *ewram, u32 flagsBaseAddr, u32 side, u8 newMood) {
    u32 naviAddr = 0x0203BEC0u + side * 0x40u;
    u8 cur, locked;
    if (!ew_ok(naviAddr, 1u, 1u)) { return; }
    cur = (u8)ew_r8(ewram, naviAddr);
    locked = (u8)RomBattleIsDemoOrLockedFlag(ewram, flagsBaseAddr);
    ew_w8(ewram, naviAddr, RomMoodSet(cur, newMood, locked));
}

/* 0x0800F59C (RS == BM): [[sl + 0x78] + 0] = 0 */
void RomGbaNaviCustClearMoodVar0(u8 *ewram, u32 slAddr) {
    u32 base;
    if (!ewram || !ew_ok(slAddr + 0x78u, 4u, 4u)) { return; }
    base = ew_r32(ewram, slAddr + 0x78u);
    if (ew_ok(base, 1u, 1u)) {
        ew_w8(ewram, base, 0u);
    }
}

/* 0x08007A12 (RS == BM): returns 0 iff battle active (bState[+0x12]!=0 && [+0x13]!=0 && [+0x0B]==0), else 1 */
u32 RomGbaBattleIsNotActive(const u8 *ewram, u32 slAddr) {
    u32 bState;
    if (!ewram || !ew_ok(slAddr + 0x18u, 4u, 4u)) { return 1u; }
    bState = ew_r32(ewram, slAddr + 0x18u);
    if (!ew_ok(bState, 0x14u, 1u)) { return 1u; }
    if (ew_r8(ewram, bState + 0x12u) == 0u) { return 1u; }
    if (ew_r8(ewram, bState + 0x13u) == 0u) { return 1u; }
    if (ew_r8(ewram, bState + 0x0Bu) != 0u) { return 1u; }
    return 0u;
}

/* 0x08007A8C (RS == BM): returns u16 [[sl + 0x18] + 0x32] */
u16 RomGbaBattleGetState32(const u8 *ewram, u32 slAddr) {
    u32 bState;
    if (!ewram || !ew_ok(slAddr + 0x18u, 4u, 4u)) { return 0u; }
    bState = ew_r32(ewram, slAddr + 0x18u);
    return ew_ok(bState + 0x32u, 2u, 2u) ? ew_r16(ewram, bState + 0x32u) : 0u;
}

/* 0x08007CE6 (RS == BM): counts active opponent actors in [bState+0x48..+0x57] with minId <= [actor+0xF] <= maxId */
u32 RomGbaBattleCountEnemiesInIdRange(const u8 *ewram, u32 slAddr, s32 minId, s32 maxId) {
    u32 bState, i, cnt = 0u;
    if (!ewram || !ew_ok(slAddr + 0x18u, 4u, 4u)) { return 0u; }
    bState = ew_r32(ewram, slAddr + 0x18u);
    if (!ew_ok(bState + 0x48u, 16u, 4u)) { return 0u; }
    for (i = 0u; i < 4u; i++) {
        u32 act = ew_r32(ewram, bState + 0x48u + (i << 2));
        if (act != 0u && ew_ok(act + 0x0Fu, 1u, 1u)) {
            s32 id = (s32)(u32)ew_r8(ewram, act + 0x0Fu);
            if (id >= minId && id <= maxId) {
                cnt++;
            }
        }
    }
    return cnt;
}

/* 0x08008020 (RS == BM): battle side flag write [0x0203DC80 + side*8 + flagIdx] = val */
void RomGbaBattleSetSideFlag(u8 *ewram, u32 side, u32 flagIdx, u8 val) {
    u32 addr = 0x0203DC80u + (side << 3) + flagIdx;
    if (!ewram || !ew_ok(addr, 1u, 1u)) { return; }
    ew_w8(ewram, addr, val);
}

/* 0x0800C67E (RS == BM): zero 0x300 B at 0x02039600; write 0xB3 to 0x02039600 and 0x02039780 */
void RomGbaClearAngerActionBuf(u8 *ewram) {
    u32 i;
    if (!ewram || !ew_ok(0x02039600u, 0x300u, 4u)) { return; }
    for (i = 0u; i < 0x300u; i += 4u) {
        ew_w32(ewram, 0x02039600u + i, 0u);
    }
    ew_w8(ewram, 0x02039600u, 0xB3u);
    ew_w8(ewram, 0x02039780u, 0xB3u);
}

/* 0x0800C5EA (RS == BM): BattleCalmAnger — end Anger state, clear anger buf, reset mood to 0x80 */
void RomGbaBattleCalmAnger(u8 *ewram, u32 flagsBaseAddr, u32 actorAddr) {
    u32 coll, ai;
    u8 side;
    if (!ewram || !ew_ok(actorAddr, 0x5Cu, 4u)) { return; }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    ai   = ew_r32(ewram, actorAddr + 0x58u);
    side = (u8)ew_r8(ewram, actorAddr + 0x16u);
    if (ew_ok(coll + 0x64u, 4u, 4u)) {
        ew_w32(ewram, coll + 0x64u, ew_r32(ewram, coll + 0x64u) & ~0x00200000u);
    }
    RomGbaClearAngerActionBuf(ewram);
    if (ew_ok(ai, 0x58u, 4u)) {
        ew_w16(ewram, ai + 0x2Eu, 0u);
        ew_w8(ewram, ai + 1u, 0u);
        ew_w8(ewram, ai + 2u, 0u);
        ew_w32(ewram, ai + 0x54u, 0u);
    }
    kr_mood_set_side(ewram, flagsBaseAddr, side, 0x80u);
}

/* 0x0800C560 (RS == BM): BattleStepAngerMode — trigger/tick/end 600-frame Anger mode */
void RomGbaBattleStepAngerMode(u8 *ewram, u32 flagsBaseAddr, u32 actorAddr) {
    u32 coll, ai, naviAddr;
    u8 side;
    if (!ewram || !ew_ok(actorAddr, 0x5Cu, 4u)) { return; }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    ai   = ew_r32(ewram, actorAddr + 0x58u);
    side = (u8)ew_r8(ewram, actorAddr + 0x16u);
    naviAddr = 0x0203BEC0u + (u32)side * 0x40u;
    if (!ew_ok(coll + 0x64u, 8u, 4u) || !ew_ok(ai, 0x58u, 4u) || !ew_ok(naviAddr, 0x40u, 2u)) {
        return;
    }
    if (ew_r8(ewram, naviAddr + 0x23u) != 0u ||
        ew_r8(ewram, naviAddr + 0x24u) != 0u ||
        kr_side_emotion(ewram, side) == ROM_EMOTION_EVIL ||
        ew_r8(ewram, actorAddr + 4u) != 0u) {
        ew_w32(ewram, coll + 0x68u, ew_r32(ewram, coll + 0x68u) & ~0x00000200u);
        ew_w32(ewram, coll + 0x64u, ew_r32(ewram, coll + 0x64u) & ~0x00200000u);
        return;
    }
    if ((ew_r32(ewram, coll + 0x64u) & 0x00200000u) == 0u) {
        if ((ew_r32(ewram, coll + 0x68u) & 0x00000200u) != 0u) {
            ew_w32(ewram, coll + 0x68u, ew_r32(ewram, coll + 0x68u) & ~0x00000200u);
            ew_w32(ewram, coll + 0x64u, ew_r32(ewram, coll + 0x64u) | 0x00200000u);
            ew_w16(ewram, ai + 0x2Eu, 0x0258u); /* 600 frames */
            kr_mood_set_side(ewram, flagsBaseAddr, side, 0x80u);
        }
    } else {
        u16 timer;
        ew_w32(ewram, coll + 0x68u, ew_r32(ewram, coll + 0x68u) & ~0x00000200u);
        timer = ew_r16(ewram, ai + 0x2Eu);
        if (timer == 0u) {
            RomGbaBattleCalmAnger(ewram, flagsBaseAddr, actorAddr);
        } else {
            timer = (u16)(timer - 1u);
            ew_w16(ewram, ai + 0x2Eu, timer);
            if ((s16)timer <= 0) {
                RomGbaBattleCalmAnger(ewram, flagsBaseAddr, actorAddr);
            }
        }
    }
}

/* 0x0800EBC8 (RS == BM): BattleCheckDarkSoulAutoFlag — arms DarkSoul flag when Evil & eligible */
u32 RomGbaBattleCheckDarkSoulAutoFlag(u8 *ewram, u32 slAddr, u32 actorAddr) {
    u32 ai, naviAddr;
    u8 side;
    if (!ewram || !ew_ok(actorAddr, 0x5Cu, 4u)) { return 0u; }
    ai = ew_r32(ewram, actorAddr + 0x58u);
    side = (u8)ew_r8(ewram, actorAddr + 0x16u);
    naviAddr = 0x0203BEC0u + (u32)side * 0x40u;
    if (!ew_ok(ai + 0x1Bu, 1u, 1u) || !ew_ok(naviAddr, 0x40u, 2u)) { return 0u; }
    if (ew_r8(ewram, ai + 0x1Bu) != 0u) { return 0u; }
    if (kr_side_emotion(ewram, side) != ROM_EMOTION_EVIL) { return 0u; }
    if (ew_r8(ewram, naviAddr + 0x26u) != 0u) { return 0u; }
    if (ew_r8(ewram, naviAddr + 0x23u) != 0u) { return 0u; }
    if (RomGbaBattleCountEnemiesInIdRange(ewram, slAddr, 0xE0, 0xE3) != 0u) { return 0u; }
    RomGbaBattleSetSideFlag(ewram, side, 1u, 1u);
    ew_w8(ewram, ai + 0x1Bu, 1u);
    return 1u;
}

/* 0x080131E4 (RS == BM): BattleApplyHitMoodDelta — THE Full Synchro counter-hit trigger!
 * Reads attacker mood gain from [coll+0x38] (0xFF on counter hit -> MoodAddClampedFF on side^1)
 * and victim mood loss from [coll+0x36] (-> MoodSubClamped1 on side). */
void RomGbaBattleApplyHitMoodDelta(u8 *ewram, u32 slAddr, u32 flagsBaseAddr, u32 actorAddr) {
    u32 coll, atkSide, defSide, atkNavi, defNavi;
    u16 gain, loss;
    u8 locked;
    if (!ewram || !ew_ok(actorAddr, 0x58u, 4u)) { return; }
    if (RomGbaBattleIsNotActive(ewram, slAddr) != 0u) { return; }
    locked = (u8)RomBattleIsDemoOrLockedFlag(ewram, flagsBaseAddr);
    if (locked != 0u) { return; }
    coll = ew_r32(ewram, actorAddr + 0x54u);
    if (!ew_ok(coll + 0x36u, 4u, 2u)) { return; }
    defSide = (u32)ew_r8(ewram, actorAddr + 0x16u);
    atkSide = defSide ^ 1u;
    gain = ew_r16(ewram, coll + 0x38u);
    if (gain != 0u) {
        atkNavi = 0x0203BEC0u + atkSide * 0x40u;
        if (ew_ok(atkNavi, 1u, 1u)) {
            ew_w8(ewram, atkNavi, RomMoodAddClampedFF((u8)ew_r8(ewram, atkNavi), (u32)gain, 0u));
        }
    }
    loss = ew_r16(ewram, coll + 0x36u);
    defNavi = 0x0203BEC0u + defSide * 0x40u;
    if (ew_ok(defNavi, 1u, 1u)) {
        ew_w8(ewram, defNavi, RomMoodSubClamped1((u8)ew_r8(ewram, defNavi), (u32)loss, 0u));
    }
}

/* 0x08013318 (RS == BM): BattleCheckDarkHoleCleanse — cleanses Dark Hole panel (0x0B -> 2)
 * when karma > 499 (0x1F3). Preserves ROM quirk: `movs r0,#5; beq` after BN4_EMOTION is never taken. */
u32 RomGbaBattleCheckDarkHoleCleanse(u8 *ewram, u32 actorAddr, u32 targetObjAddr, u8 timeStop) {
    u8 side, col, row;
    u32 naviAddr, panelAddr;
    u16 karma;
    if (!ewram || timeStop != 0u || !ew_ok(actorAddr, 0x18u, 1u) || !ew_ok(targetObjAddr, 0x0Au, 1u)) {
        return 0u;
    }
    side = (u8)ew_r8(ewram, actorAddr + 0x16u);
    naviAddr = 0x0203BEC0u + (u32)side * 0x40u;
    if (!ew_ok(naviAddr + 0x26u, 1u, 1u) || ew_r8(ewram, naviAddr + 0x26u) == 2u) { return 0u; }
    col = (u8)ew_r8(ewram, actorAddr + 0x12u);
    row = (u8)ew_r8(ewram, actorAddr + 0x13u);
    if (col < 1u || col > 6u || row < 1u || row > 3u) { return 0u; }
    panelAddr = 0x0203AC70u + (((u32)row << 3) + (u32)col) * 0x20u;
    if (!ew_ok(panelAddr, 1u, 1u) || ew_r8(ewram, panelAddr) != 0x0Bu) { return 0u; }
    karma = RomBattleGetSideKarma(ewram, side);
    if ((s32)(u32)karma <= 0x1F3) { return 0u; }
    {
        u8 tCol = (u8)ew_r8(ewram, targetObjAddr + 8u);
        u8 tRow = (u8)ew_r8(ewram, targetObjAddr + 9u);
        if (tCol >= 1u && tCol <= 6u && tRow >= 1u && tRow <= 3u) {
            u32 tPanel = 0x0203AC70u + (((u32)tRow << 3) + (u32)tCol) * 0x20u;
            if (ew_ok(tPanel, 0x14u, 1u)) {
                ew_w8(ewram, tPanel, 2u);
                return 1u;
            }
        }
    }
    return 0u;
}

/* 0x0800D836 (RS == BM): BattleInitActorMoodAndFlags — initializes actor's starting mood from karma,
 * spawns FstBarr (via callback if navi[+0x21]!=0), and sets coll[+0x12]=0x2D0 if navi[+0x0D]==0xFF. */
void RomGbaBattleInitActorMoodAndFlags(u8 *ewram, u32 actorAddr,
                                       u8 battleMode, u16 battleModeFlags,
                                       void (*altInitFn)(void *ctx),
                                       void (*barrierSpawnFn)(u8 barrierKind, u32 actorAddr, void *ctx),
                                       void *ctx) {
    u8 side, barKind;
    u32 naviAddr;
    if (!ewram || !ew_ok(actorAddr, 0x5Cu, 4u)) { return; }
    side = (u8)ew_r8(ewram, actorAddr + 0x16u);
    naviAddr = 0x0203BEC0u + (u32)side * 0x40u;
    if (!ew_ok(naviAddr, 0x40u, 2u)) { return; }
    if (ew_r8(ewram, naviAddr + 0x26u) == 2u) {
        if (altInitFn) { altInitFn(ctx); }
        return;
    }
    ew_w16(ewram, actorAddr + 0x2Eu, 0x000Au);
    if (battleMode >= 0x46u || (battleModeFlags & 8u) != 0u || ew_r8(ewram, naviAddr) != 0xFFu) {
        u16 karma = ew_r16(ewram, naviAddr + 0x36u);
        u8 forceFs = (u8)ew_r8(ewram, naviAddr + 0x1Fu);
        ew_w8(ewram, naviAddr, RomKarmaToInitialMood((s32)(u32)karma, (u32)forceFs));
    }
    barKind = (u8)ew_r8(ewram, naviAddr + 0x21u);
    if (barKind != 0u && barrierSpawnFn) {
        barrierSpawnFn(barKind, actorAddr, ctx);
    }
    if (ew_r8(ewram, naviAddr + 0x0Du) == 0xFFu) {
        u32 coll = ew_r32(ewram, actorAddr + 0x54u);
        if (ew_ok(coll + 0x12u, 2u, 2u)) {
            ew_w16(ewram, coll + 0x12u, 0x02D0u);
        }
    }
}

/* 0x080CD276 (BM 0x080CD282): BN4_SYNCHRO_AURA — spawns kind-1 obj 0x5E and links parent/slot */
u32 RomGbaSynchroAuraSpawn(u8 *ewram, u32 actorAddr, u32 slotPtrAddr,
                           u32 (*spawnObj1Fn)(u8 kindId, void *ctx), void *ctx) {
    u32 auraAddr;
    if (!ewram || !spawnObj1Fn || !ew_ok(actorAddr + 0x16u, 1u, 1u) || !ew_ok(slotPtrAddr, 4u, 4u)) {
        return 0u;
    }
    auraAddr = spawnObj1Fn(0x5Eu, ctx);
    if (auraAddr == 0u || !ew_ok(auraAddr, 0x68u, 4u)) {
        return 0u;
    }
    ew_w8(ewram, auraAddr + 0x16u, ew_r8(ewram, actorAddr + 0x16u));
    ew_w32(ewram, auraAddr + 0x4Cu, actorAddr);
    ew_w32(ewram, auraAddr + 0x64u, slotPtrAddr);
    ew_w32(ewram, slotPtrAddr, auraAddr);
    ew_w8(ewram, auraAddr + 0x0Cu, 1u);
    return auraAddr;
}

/* 0x080CD1E8 (BM 0x080CD1F4): FullSynchroAura_Step — state-4 tick of full_synchro_aura.code */
u32 RomGbaSynchroAuraStep(u8 *ewram, u32 slAddr, u32 auraAddr,
                          u32 oppFlagOk, u8 pausedBlinkHide,
                          void (*deleteObjFn)(u32 objAddr, void *ctx), void *ctx) {
    u32 parentAddr, slotPtrAddr;
    u8 flags0, side;
    if (!ewram || !ew_ok(auraAddr, 0x68u, 4u)) { return 0u; }
    flags0 = (u8)(ew_r8(ewram, auraAddr) | 2u);
    if (oppFlagOk == 0u) {
        flags0 = (u8)(flags0 & ~2u);
    } else {
        flags0 = (u8)(flags0 | 2u);
        if (ew_r8(ewram, auraAddr + 0x0Cu) == 0u) {
            flags0 = (u8)(flags0 & ~2u);
        }
    }
    if (pausedBlinkHide != 0u) {
        flags0 = (u8)(flags0 & ~2u);
    }
    if ((RomGbaBattleGetState32(ewram, slAddr) & 1u) != 0u) {
        flags0 = (u8)(flags0 & ~4u);
    }
    parentAddr = ew_r32(ewram, auraAddr + 0x4Cu);
    if (ew_ok(parentAddr + 0x54u, 4u, 4u)) {
        u32 pColl = ew_r32(ewram, parentAddr + 0x54u);
        if (ew_ok(pColl + 0x64u, 4u, 4u) && (ew_r32(ewram, pColl + 0x64u) & 4u) != 0u) {
            flags0 = (u8)(flags0 & ~2u);
        }
    }
    ew_w8(ewram, auraAddr, flags0);
    if (ew_ok(parentAddr + 0x34u, 12u, 4u)) {
        ew_w32(ewram, auraAddr + 0x34u, ew_r32(ewram, parentAddr + 0x34u));
        ew_w32(ewram, auraAddr + 0x38u, ew_r32(ewram, parentAddr + 0x38u));
        ew_w32(ewram, auraAddr + 0x3Cu, ew_r32(ewram, parentAddr + 0x3Cu));
    }
    slotPtrAddr = ew_r32(ewram, auraAddr + 0x64u);
    if (!ew_ok(slotPtrAddr, 4u, 4u) || ew_r32(ewram, slotPtrAddr) == 0u) {
        if (deleteObjFn) { deleteObjFn(auraAddr, ctx); }
        return 1u;
    }
    side = (u8)ew_r8(ewram, auraAddr + 0x16u);
    if (kr_side_emotion(ewram, side) != ROM_EMOTION_FULL_SYNCHRO) {
        ew_w32(ewram, slotPtrAddr, 0u);
        if (deleteObjFn) { deleteObjFn(auraAddr, ctx); }
        return 1u;
    }
    return 0u;
}

/* RS/BM 0x0800C560: BattleStepAngerMode (callback form for HLE hooking, cprep53 Part B).
 * Every bl in the asm goes through calls->*, in exact asm order; only [aux+0x2E] stores
 * are made directly. Keeps aux (r4) in a local across calls. */
void RomGbaBattleStepAngerModeCb(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaBattleStepAngerModeCalls *calls, void *ctx) {
    u32 aux;
    u8 side;

    if (!ewram || !calls || !ew_ok(actorAddr, 0x5Cu, 4u)) { return; }
    aux = ew_r32(ewram, actorAddr + 0x58u);
    if (!ew_ok(aux, 0x30u, 2u)) { return; }

    if ((calls->naviByte && calls->naviByte(ctx, actorAddr, 0x23u) != 0u) ||
        (calls->naviByte && calls->naviByte(ctx, actorAddr, 0x24u) != 0u)) {
        if (calls->statusClearAilmentBits) calls->statusClearAilmentBits(ctx, actorAddr, 1u << 9);
        if (calls->statusClearBits) calls->statusClearBits(ctx, actorAddr, 1u << 21);
        return;
    }
    side = ew_r8(ewram, actorAddr + 0x16u);
    if ((calls->battleGetEmotion && calls->battleGetEmotion(ctx, side) == 5u) ||
        ew_r8(ewram, actorAddr + 4u) != 0u) {
        if (calls->statusClearAilmentBits) calls->statusClearAilmentBits(ctx, actorAddr, 1u << 9);
        if (calls->statusClearBits) calls->statusClearBits(ctx, actorAddr, 1u << 21);
        return;
    }

    if (!calls->statusGetBits || (calls->statusGetBits(ctx, actorAddr) & (1u << 21)) == 0u) {
        if (calls->statusGetAilmentBits && (calls->statusGetAilmentBits(ctx, actorAddr) & (1u << 9)) != 0u) {
            if (calls->statusClearAilmentBits) calls->statusClearAilmentBits(ctx, actorAddr, 1u << 9);
            if (calls->statusSetBits) calls->statusSetBits(ctx, actorAddr, 1u << 21);
            ew_w16(ewram, aux + 0x2Eu, 0x0258u); /* 600 frames */
            if (calls->moodSet) calls->moodSet(ctx, ew_r8(ewram, actorAddr + 0x16u), 0x80u);
        }
    } else {
        u16 t;
        if (calls->statusClearAilmentBits) calls->statusClearAilmentBits(ctx, actorAddr, 1u << 9);
        t = ew_r16(ewram, aux + 0x2Eu);
        if (t != 0u) {
            s32 next = (s32)t - 1;
            ew_w16(ewram, aux + 0x2Eu, (u16)next);
            if (next > 0) {
                return;
            }
        }
        if (calls->clearAngerState) calls->clearAngerState(ctx, actorAddr);
    }
}
