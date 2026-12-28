/*
 * core_tournament_rom.c — ROM-traced Tournament Bracket, Soul Pair & Round Advancement
 *
 * Directly translated from MMBN4 US (RS/BM) code_03.s (0x080438C4..0x080447D0):
 *   0x080438C4  BN4_CLEAR_TOURNAMENTS  (fills 4x8 bracket with 0xFF, entered flags = 0)
 *   0x08043F4C  TournamentGetRound     (0..3 wins for MegaMan id=0x1E, 4 if not entered)
 *   0x08043FE4  TournamentPickSoulPair (RS: {0,1},{4,5},{8,9}; BM: {3,2},{6,7},{10,11})
 *   0x08044640  BN4_ADVANCE_ROUND      (settles active pairs: MegaMan > lower rank > id<0x14 > RNG)
 *   0x08044744  BN4_NEXT_OPPONENT      (returns MegaMan's current paired opponent id, or 0xFF)
 *
 * Caller contract audit (mmbn-contract.exe):
 *   0 CPSR flag-branch callers across all audited routines.
 */

#include <string.h>
#include "core_ewram_rom.h"

static const u8 s_soulPairsRS[3][2] = { { 0x00u, 0x01u }, { 0x04u, 0x05u }, { 0x08u, 0x09u } };
static const u8 s_soulPairsBM[3][2] = { { 0x03u, 0x02u }, { 0x06u, 0x07u }, { 0x0Au, 0x0Bu } };

/* 0x080438C4: BN4_CLEAR_TOURNAMENTS */
void RomTourneyClearAll(struct RomTourneyBracket *b) {
    if (!b) {
        return;
    }
    memset(b->entrants, 0xFF, sizeof(b->entrants));
    b->entered = 0u;
}

/* 0x08043F4C: TournamentGetRound (returns 0..3 rounds won by MegaMan, 4 if not entered) */
u32 RomTourneyGetMegaManRound(const struct RomTourneyBracket *b) {
    u32 i;

    if (!b || b->entered == 0u) {
        return 4u;
    }
    for (i = 0u; i < 8u; ++i) {
        if (b->entrants[i].id == 0x1Eu) {
            u8 wins = (u8)(b->entrants[i].flags & 0x0Fu);
            if (wins == 0u) {
                return 0u;
            }
            if ((wins & 4u) != 0u) {
                return 3u;
            }
            if ((wins & 2u) != 0u) {
                return 2u;
            }
            if ((wins & 1u) != 0u) {
                return 1u;
            }
            return 0u;
        }
    }
    return 0u;
}

/* 0x08043FE4: TournamentPickSoulPair */
void RomTourneyPickSoulPair(u8 poolPair[2], u32 tourneyId, u32 isBlueMoon,
                            u8 firstSoulAlreadyDone, u8 flag0x15Set, u32 rngVal) {
    const u8 (*pairs)[2];
    u8 a, b;

    if (!poolPair || tourneyId >= 3u) {
        return;
    }
    if (poolPair[0] != 0xFFu) {
        if (firstSoulAlreadyDone != 0u) {
            u8 tmp = poolPair[0];
            poolPair[0] = poolPair[1];
            poolPair[1] = tmp;
        }
        return;
    }
    pairs = (isBlueMoon != 0u) ? s_soulPairsBM : s_soulPairsRS;
    a = pairs[tourneyId][0];
    b = pairs[tourneyId][1];
    if (flag0x15Set != 0u && (rngVal & 1u) != 0u) {
        poolPair[0] = b;
        poolPair[1] = a;
    } else {
        poolPair[0] = a;
        poolPair[1] = b;
    }
}

static void mark_winner_loser(struct RomTourneyEntrant *win, struct RomTourneyEntrant *lose) {
    u8 wLow = (u8)(win->flags & 0x0Fu);
    u8 lLow = (u8)(lose->flags & 0x0Fu);

    lose->flags = (u8)(lLow | 0x80u);
    if (wLow == 0u) {
        wLow = 1u;
    } else {
        wLow = (u8)(wLow | (u8)(wLow << 1));
    }
    win->flags = (u8)(wLow | 0x40u);
}

/* 0x08044640: BN4_ADVANCE_ROUND */
void RomTourneyAdvanceRound(struct RomTourneyBracket *b, u32 rngBits) {
    u8 active[8];
    u32 count = 0u;
    u32 i;

    if (!b) {
        return;
    }
    for (i = 0u; i < 8u; ++i) {
        if ((b->entrants[i].flags & 0x40u) != 0u) {
            active[count++] = (u8)i;
        }
    }
    for (i = 0u; i + 1u < count; i += 2u) {
        struct RomTourneyEntrant *ea = &b->entrants[active[i]];
        struct RomTourneyEntrant *eb = &b->entrants[active[i + 1u]];
        u32 aWins;

        if (ea->id == 0x1Eu) {
            aWins = 1u;
        } else if (eb->id == 0x1Eu) {
            aWins = 0u;
        } else if (ea->rank < eb->rank) {
            aWins = 1u;
        } else if (ea->rank > eb->rank) {
            aWins = 0u;
        } else if (ea->id < 0x14u && eb->id >= 0x14u) {
            aWins = 1u;
        } else if (ea->id >= 0x14u && eb->id < 0x14u) {
            aWins = 0u;
        } else {
            aWins = (rngBits & 1u);
            rngBits >>= 1;
        }

        if (aWins != 0u) {
            mark_winner_loser(ea, eb);
        } else {
            mark_winner_loser(eb, ea);
        }
    }
}

/* 0x08044744: BN4_NEXT_OPPONENT (returns MegaMan's paired opponent id, or 0xFF) */
u8 RomTourneyNextOpponent(const struct RomTourneyBracket *b) {
    u8 active[8];
    u32 count = 0u;
    u32 i;

    if (!b) {
        return 0xFFu;
    }
    for (i = 0u; i < 8u; ++i) {
        u8 fl = b->entrants[i].flags;
        if ((fl & 0x80u) == 0u && (fl & 0x40u) != 0u) {
            active[count++] = b->entrants[i].id;
        }
    }
    for (i = 0u; i + 1u < count; i += 2u) {
        if (active[i] == 0x1Eu) {
            return active[i + 1u];
        }
        if (active[i + 1u] == 0x1Eu) {
            return active[i];
        }
    }
    return 0xFFu;
}

/* ============================================================================
 * cprep60: BN4_START_TOURNAMENT (0x08043FA0 RS / 0x08043FA8 BM) & callees
 * All BM addresses = RS + 8 (verified against build/bm/bn4_bm.map).
 * ============================================================================ */

static u32 t60_rng_tert(const struct RomGbaTourneyCallbacks *cbs, void *ctx)
{
    return (cbs && cbs->getTertiaryRng) ? cbs->getTertiaryRng(ctx) : 0u;
}

static s32 t60_rng_pos(const struct RomGbaTourneyCallbacks *cbs, void *ctx)
{
    return (cbs && cbs->getPosSignedRng) ? cbs->getPosSignedRng(ctx) : 0;
}

static u32 t60_test_flag(const struct RomGbaTourneyCallbacks *cbs, void *ctx, u32 flag)
{
    return (cbs && cbs->testEventFlag) ? cbs->testEventFlag(ctx, flag) : 0u;
}

static u32 t60_test_flag_hl(const struct RomGbaTourneyCallbacks *cbs, void *ctx, u32 hi, u32 lo)
{
    return (cbs && cbs->testEventFlagHL) ? cbs->testEventFlagHL(ctx, hi, lo) : 0u;
}

static void t60_set_flag(const struct RomGbaTourneyCallbacks *cbs, void *ctx, u32 flag)
{
    if (cbs && cbs->setEventFlag) {
        cbs->setEventFlag(ctx, flag);
    }
}

/* 0x08043EEC RS / 0x08043EF4 BM: BN4_ENTRANT_IN
 * Initializes the 8 bracket slots for tid=[0x0200ACC5] at 0x02001460 + tid*0x20:
 * [slot+1] = dat_08043F20[i*2+1] (0x40), [slot+3] = 0. */
void RomGbaTourneyEntrantIn(u8 *ewram, const u8 *entrantInPairs16)
{
    u32 tid, dst, i;
    if (!ewram || !ew_ok(0x0200ACC5u, 1u, 1u)) {
        return;
    }
    tid = (u32)ew_r8(ewram, 0x0200ACC5u);
    dst = 0x02001460u + tid * 0x20u;
    if (!ew_ok(dst, 0x20u, 1u)) {
        return;
    }
    for (i = 0u; i < 8u; i++) {
        u8 fl = entrantInPairs16 ? entrantInPairs16[i * 2u + 1u] : 0x40u;
        ew_w8(ewram, dst + i * 4u + 1u, fl);
        ew_w8(ewram, dst + i * 4u + 3u, 0u);
    }
}

/* 0x08044618 RS / 0x08044620 BM: IsNaviTraded
 * Scans 7 pairs at 0x02006F40 (BN4_TRADED_NAVIS), returns match count for naviId. */
u32 RomGbaTourneyIsNaviTraded(const u8 *ewram, u8 naviId, u32 *outTotalTraded)
{
    u32 matched = 0u;
    u32 total = 0u;
    s32 i;
    if (outTotalTraded) {
        *outTotalTraded = 0u;
    }
    if (!ewram || !ew_ok(0x02006F40u, 14u, 1u)) {
        return 0u;
    }
    for (i = 6; i >= 0; i--) {
        u8 id = ew_r8(ewram, 0x02006F40u + (u32)i * 2u + 1u);
        if (id != 0xFFu) {
            total++;
            if (id == naviId) {
                matched++;
            }
        }
    }
    if (outTotalTraded) {
        *outTotalTraded = total;
    }
    return matched;
}

/* 0x08044058 RS / 0x08044060 BM: TournamentFillEntrants
 * Filters BN4_TOURNAMENT_ENTRANTS[tid] (id<0x0C requires IsNaviTraded), shuffles
 * in 0x0200ACCC, partitions unmet/met into 0x0200ACD6, picks pool[2] & pool[3..]. */
void RomGbaTourneyFillEntrants(u8 *ewram, const u8 *entrantList, const u8 priorityPair[2],
                               const struct RomGbaTourneyCallbacks *cbs, void *ctx)
{
    u32 tid, pool, buf, part;
    u32 r2, count, last, r3;
    s32 iters;
    u8 chosen, prev2;
    u32 i;

    if (!ewram || !entrantList || !ew_ok(0x0200ACC0u, 0x40u, 1u)) {
        return;
    }
    tid = (u32)ew_r8(ewram, 0x0200ACC5u);
    pool = 0x020073A0u + tid * 0x0Cu;
    buf = 0x0200ACCCu;
    part = 0x0200ACD6u;
    if (!ew_ok(pool, 0x0Cu, 1u)) {
        return;
    }

    ew_w8(ewram, pool + 3u, 0xFFu);
    ew_w8(ewram, pool + 4u, 0xFFu);
    ew_w8(ewram, pool + 5u, 0xFFu);
    ew_w8(ewram, pool + 6u, 0xFFu);

    r2 = 0u;
    count = 0u;
    while (count < 10u) {
        u8 id = entrantList[r2];
        if (id == 0xFFu) {
            break;
        }
        if (id >= 0x0Cu || RomGbaTourneyIsNaviTraded(ewram, id, NULL) != 0u) {
            ew_w8(ewram, buf + count, id);
            count++;
        }
        r2++;
    }
    ew_w8(ewram, buf + count, 0xFFu);
    ew_w8(ewram, 0x0200ACC1u, (u8)count);

    /* Shuffle buf[0..count-1] (asm do-while: subs r4, #1; bgt) */
    last = (count > 0u) ? (count - 1u) : 0u;
    iters = (s32)(t60_rng_tert(cbs, ctx) & 3u);
    if (count > 0u) {
        do {
            u32 idx = (t60_rng_tert(cbs, ctx) & 7u) % (last + 1u);
            u32 nxt = (idx + 1u) & last;
            u8 a = ew_r8(ewram, buf + idx);
            u8 b = ew_r8(ewram, buf + nxt);
            ew_w8(ewram, buf + nxt, a);
            ew_w8(ewram, buf + idx, b);
            iters--;
        } while (iters > 0);
    }

    /* Partition unmet (part+0..) vs met (part+8..); HalfwordFill(part, 0x14, 0xFFFF) = 0x14 bytes */
    ew_w8(ewram, 0x0200ACC2u, 0u);
    ew_w8(ewram, 0x0200ACC3u, 8u);
    memset(ewram + (part - EW_BASE), 0xFF, 0x14u);

    for (i = 0u; i < 10u; i++) {
        u8 id = ew_r8(ewram, buf + i);
        if (id == 0xFFu) {
            break;
        }
        if (t60_test_flag(cbs, ctx, (u32)id + 1u) != 0u) {
            u8 c = ew_r8(ewram, 0x0200ACC3u);
            if (c < 0x14u) { ew_w8(ewram, part + c, id); }
            ew_w8(ewram, 0x0200ACC3u, (u8)(c + 1u));
        } else {
            u8 c = ew_r8(ewram, 0x0200ACC2u);
            if (c < 0x14u) { ew_w8(ewram, part + c, id); }
            ew_w8(ewram, 0x0200ACC2u, (u8)(c + 1u));
        }
    }

    /* Pick primary entrant into chosen (r0) */
    ew_w8(ewram, 0x0200ACC2u, 0u);
    ew_w8(ewram, 0x0200ACC3u, 8u);
    chosen = 0xFFu;
    r3 = 0u;
    for (;;) {
        u8 cand = (r3 < 0x14u) ? ew_r8(ewram, part + r3) : 0xFFu;
        if (cand == 0xFFu) {
            /* Fallback: first non-0xFF from part[0], or part[8] (skipping pool[2]) */
            u32 k = 0u;
            for (;;) {
                u8 c0 = (k < 0x14u) ? ew_r8(ewram, part + k) : 0xFFu;
                if (c0 != 0xFFu) {
                    chosen = c0;
                    break;
                }
                if (k == 0u) {
                    chosen = ew_r8(ewram, part + 8u);
                    if (chosen == ew_r8(ewram, pool + 2u)) {
                        chosen = ew_r8(ewram, part + 9u);
                    }
                    break;
                }
                k++;
                if (k >= 0x14u) { break; }
            }
            break;
        }
        if (priorityPair && (cand == priorityPair[0] || cand == priorityPair[1])) {
            chosen = cand;
            break;
        }
        r3++;
    }

    /* Preserve previous pool[2] at pool[count + 1] */
    r3 = (u32)ew_r8(ewram, 0x0200ACC1u);
    prev2 = ew_r8(ewram, pool + 2u);
    if (prev2 == 0xFFu) {
        prev2 = ew_r8(ewram, part + 1u);
    } else {
        u32 found = 0u;
        for (i = 0u; i < r3; i++) {
            if (prev2 == ew_r8(ewram, buf + i)) {
                found = 1u;
                break;
            }
        }
        if (!found) {
            prev2 = ew_r8(ewram, buf + 8u);
            if (prev2 == 0xFFu) {
                prev2 = ew_r8(ewram, part + 1u);
            }
        }
    }
    if (r3 + 1u < 0x0Cu) {
        ew_w8(ewram, pool + r3 + 1u, prev2);
    }
    ew_w8(ewram, pool + 2u, chosen);

    /* Fill pool[3..] with remaining entrants from buf */
    {
        u32 dstIdx = 3u;
        for (i = 0u; i < r3; i++) {
            u8 id = ew_r8(ewram, buf + i);
            if (id == chosen || id == prev2) {
                continue;
            }
            if (dstIdx < 0x0Cu) {
                ew_w8(ewram, pool + dstIdx, id);
            }
            dstIdx++;
        }
    }

    t60_set_flag(cbs, ctx, (u32)ew_r8(ewram, pool + 2u) + 1u);
}

/* 0x0804422C RS / 0x08044234 BM: TournamentFillGenericPoolA (pool+7/+8 from dat_08044278) */
void RomGbaTourneyFillGenericPoolA(u8 *ewram, const u8 *poolAList)
{
    u32 tid, pool, buf, count = 0u;
    u8 v0, v1;
    if (!ewram || !poolAList || !ew_ok(0x0200ACC0u, 0x20u, 1u)) {
        return;
    }
    tid = (u32)ew_r8(ewram, 0x0200ACC5u);
    pool = 0x020073A0u + tid * 0x0Cu;
    buf = 0x0200ACCCu;
    if (!ew_ok(pool, 0x0Cu, 1u)) {
        return;
    }
    while (count < 8u && poolAList[count] != 0xFFu) {
        ew_w8(ewram, buf + count, poolAList[count]);
        count++;
    }
    ew_w8(ewram, buf + count, 0xFFu);
    ew_w8(ewram, 0x0200ACC1u, (u8)count);
    v0 = ew_r8(ewram, buf + 0u);
    v1 = ew_r8(ewram, buf + 1u);
    if (v1 != 0xFFu) {
        ew_w8(ewram, pool + 8u, v1);
    }
    ew_w8(ewram, pool + 7u, v0);
}

/* 0x0804428C RS / 0x08044294 BM: TournamentFillGenericPoolB (pool+9/+10 from dat_080442D8) */
void RomGbaTourneyFillGenericPoolB(u8 *ewram, const u8 *poolBList)
{
    u32 tid, pool, buf, count = 0u;
    u8 v0, v1;
    if (!ewram || !poolBList || !ew_ok(0x0200ACC0u, 0x20u, 1u)) {
        return;
    }
    tid = (u32)ew_r8(ewram, 0x0200ACC5u);
    pool = 0x020073A0u + tid * 0x0Cu;
    buf = 0x0200ACCCu;
    if (!ew_ok(pool, 0x0Cu, 1u)) {
        return;
    }
    while (count < 8u && poolBList[count] != 0xFFu) {
        ew_w8(ewram, buf + count, poolBList[count]);
        count++;
    }
    ew_w8(ewram, buf + count, 0xFFu);
    ew_w8(ewram, 0x0200ACC1u, (u8)count);
    v0 = ew_r8(ewram, buf + 0u);
    v1 = ew_r8(ewram, buf + 1u);
    if (v1 != 0xFFu) {
        ew_w8(ewram, pool + 0x0Au, v1);
    }
    ew_w8(ewram, pool + 9u, v0);
}

/* Helper matching 0x080445E4: append id to scratch[0x14 + *ioCnt] if not in buf[0..7] */
static void t60_append_if_absent(u8 *ewram, u32 buf, u32 scratch, u8 id, u32 *ioCnt)
{
    u32 i;
    for (i = 0u; i < 8u; i++) {
        u8 cur = ew_r8(ewram, buf + i);
        if (cur != 0xFFu && cur == id) {
            return;
        }
    }
    ew_w8(ewram, scratch + *ioCnt, id);
    (*ioCnt)++;
}

/* 0x080442EC RS / 0x080442F4 BM: BN4_DRAW_BRACKET */
void RomGbaTourneyDrawBracket(u8 *ewram, const u8 rankTable[11],
                              const struct RomGbaTourneyCallbacks *cbs, void *ctx)
{
    static const u8 kDefaultRanks[11] = { 0u, 1u, 0u, 1u, 2u, 3u, 4u, 0u, 1u, 0u, 1u };
    const u8 *ranks = rankTable ? rankTable : kDefaultRanks;
    u32 tid, buf, scratch, pool, dst;
    u8 r0, r2, r3, r4;
    u32 cnt, i, idx;
    u32 rng;

    if (!ewram || !ew_ok(0x0200ACC0u, 0x30u, 1u)) {
        return;
    }
    tid = (u32)ew_r8(ewram, 0x0200ACC5u);
    buf = 0x0200ACCCu;
    scratch = 0x0200ACD4u;
    pool = 0x020073A0u + tid * 0x0Cu;
    dst = 0x02001460u + tid * 0x20u;
    if (!ew_ok(pool, 0x0Cu, 1u) || !ew_ok(dst, 0x20u, 1u)) {
        return;
    }

    memset(ewram + (buf - EW_BASE), 0xFF, 0x14u);
    ew_w8(ewram, 0x0200ACC2u, 0u);
    ew_w8(ewram, 0x0200ACC3u, 4u);

    /* Place MegaMan (0x1E) at buf[0] */
    ew_w8(ewram, buf + 0u, 0x1Eu);
    ew_w8(ewram, 0x0200ACC2u, 1u);

    /* Deal pool[0], pool[2], pool[7], pool[9] */
    if (t60_test_flag_hl(cbs, ctx, 0u, 0x15u) == 0u) {
        if ((t60_rng_tert(cbs, ctx) & 1u) == 0u) {
            r2 = ew_r8(ewram, pool + 0u);
            r3 = ew_r8(ewram, pool + 2u);
            r4 = 0xFFu;
            r0 = ew_r8(ewram, pool + 9u);
        } else {
            r2 = ew_r8(ewram, pool + 0u);
            r3 = ew_r8(ewram, pool + 2u);
            r4 = 0xFFu;
            r0 = ew_r8(ewram, pool + 7u);
        }
    } else {
        u32 branch = t60_rng_tert(cbs, ctx) & 3u;
        u32 coin = t60_rng_tert(cbs, ctx) & 1u;
        if (branch == 0u) {
            r2 = ew_r8(ewram, pool + (coin ? 9u : 7u));
            r3 = ew_r8(ewram, pool + 0u);
            r4 = ew_r8(ewram, pool + (coin ? 7u : 9u));
            r0 = ew_r8(ewram, pool + 2u);
        } else if (branch == 1u) {
            r2 = ew_r8(ewram, pool + (coin ? 9u : 7u));
            r3 = ew_r8(ewram, pool + 2u);
            r4 = ew_r8(ewram, pool + (coin ? 7u : 9u));
            r0 = ew_r8(ewram, pool + 0u);
        } else if (branch == 2u) {
            r2 = ew_r8(ewram, pool + (coin ? 0u : 2u));
            r3 = ew_r8(ewram, pool + (coin ? 2u : 0u));
            r4 = 0xFFu;
            r0 = ew_r8(ewram, pool + 7u);
        } else {
            r2 = ew_r8(ewram, pool + (coin ? 0u : 2u));
            r3 = ew_r8(ewram, pool + (coin ? 2u : 0u));
            r4 = 0xFFu;
            r0 = ew_r8(ewram, pool + 9u);
        }
    }

    {
        u8 c2 = ew_r8(ewram, 0x0200ACC2u);
        u8 c3 = ew_r8(ewram, 0x0200ACC3u);
        ew_w8(ewram, buf + c2, r0);
        ew_w8(ewram, buf + c2 + 1u, r2);
        ew_w8(ewram, 0x0200ACC2u, (u8)(c2 + 2u));
        ew_w8(ewram, buf + c3, r3);
        c3++;
        if (r4 != 0xFFu) {
            ew_w8(ewram, buf + c3, r4);
            c3++;
        }
        ew_w8(ewram, 0x0200ACC3u, c3);
    }

    /* Candidate pool for buf[3] */
    cnt = 0u;
    ew_w8(ewram, scratch + cnt, ew_r8(ewram, pool + 1u));
    cnt++;
    for (i = 6u; i >= 3u; i--) {
        u8 v = ew_r8(ewram, pool + i);
        if (v != 0xFFu) {
            ew_w8(ewram, scratch + cnt, v);
            cnt++;
            break;
        }
    }
    for (i = 8u; i >= 7u; i--) {
        u8 v = ew_r8(ewram, pool + i);
        if (v != 0xFFu) {
            t60_append_if_absent(ewram, buf, scratch, v, &cnt);
            break;
        }
    }
    {
        u8 v = ew_r8(ewram, pool + 10u);
        if (v != 0xFFu) {
            t60_append_if_absent(ewram, buf, scratch, v, &cnt);
        }
    }
    {
        u32 maxIdx = (cnt > 0u) ? (cnt - 1u) : 0u;
        u32 pick = t60_rng_tert(cbs, ctx) & 7u;
        u8 c2 = ew_r8(ewram, 0x0200ACC2u);
        while (pick > maxIdx) {
            pick -= (maxIdx + 1u);
        }
        ew_w8(ewram, buf + c2, ew_r8(ewram, scratch + pick));
        ew_w8(ewram, 0x0200ACC2u, (u8)(c2 + 1u));
    }

    /* Collect remaining pool[0..10] not in buf[0..7] into scratch, shuffle 5 times */
    cnt = 0u;
    for (i = 0u; i <= 10u; i++) {
        u8 v = ew_r8(ewram, pool + i);
        if (v == 0xFFu) { continue; }
        t60_append_if_absent(ewram, buf, scratch, v, &cnt);
    }
    if (cnt > 0u) {
        u32 maxIdx = cnt - 1u;
        u32 sh;
        for (sh = 0u; sh < 5u; sh++) {
            u32 p0 = t60_rng_tert(cbs, ctx) & 7u;
            u32 p1;
            u8 a, b;
            while (p0 > maxIdx) { p0 -= (maxIdx + 1u); }
            p1 = p0 + 1u;
            if (p1 > maxIdx) { p1 -= (maxIdx + 1u); }
            a = ew_r8(ewram, scratch + p0);
            b = ew_r8(ewram, scratch + p1);
            ew_w8(ewram, scratch + p1, a);
            ew_w8(ewram, scratch + p0, b);
        }
        idx = t60_rng_tert(cbs, ctx) & 7u;
        while (idx > maxIdx) { idx -= (maxIdx + 1u); }
        {
            u32 c3 = (u32)ew_r8(ewram, 0x0200ACC3u);
            while (c3 < 8u) {
                ew_w8(ewram, buf + c3, ew_r8(ewram, scratch + idx));
                idx++;
                if (idx >= cnt) { idx = 0u; }
                c3++;
            }
        }
    }

    /* Flip each pair (0,1), (2,3), (4,5), (6,7) */
    rng = t60_rng_tert(cbs, ctx);
    for (i = 0u; i < 8u; i += 2u) {
        u8 a = ew_r8(ewram, buf + i);
        u8 b = ew_r8(ewram, buf + i + 1u);
        if ((rng & 1u) != 0u) {
            ew_w8(ewram, buf + i, b);
            ew_w8(ewram, buf + i + 1u, a);
        }
        rng >>= 4;
    }

    /* Swap pairs within each half and copy into scratch[0..7] */
    rng = t60_rng_tert(cbs, ctx);
    for (i = 0u; i < 2u; i++) {
        u32 h = buf + i * 4u;
        /* Note asm: first half checks rng&1 (swaps when == 0); second half always executes swap block! */
        if (i == 1u || (rng & 1u) == 0u) {
            u8 t0 = ew_r8(ewram, h + 0u), t2 = ew_r8(ewram, h + 2u);
            u8 t1 = ew_r8(ewram, h + 1u), t3 = ew_r8(ewram, h + 3u);
            ew_w8(ewram, h + 2u, t0); ew_w8(ewram, h + 0u, t2);
            ew_w8(ewram, h + 3u, t1); ew_w8(ewram, h + 1u, t3);
        }
        memcpy(ewram + (h + 8u - EW_BASE), ewram + (h - EW_BASE), 4u);
        rng >>= 4;
    }

    /* Swap halves when copying scratch[0..7] back into buf[0..7] */
    if ((t60_rng_tert(cbs, ctx) & 1u) != 0u) {
        memcpy(ewram + (buf - EW_BASE), ewram + (scratch - EW_BASE), 8u);
    } else {
        memcpy(ewram + (buf + 4u - EW_BASE), ewram + (scratch - EW_BASE), 4u);
        memcpy(ewram + (buf - EW_BASE), ewram + (scratch + 4u - EW_BASE), 4u);
    }

    /* Write 8 bracket slots at 0x02001460 + tid*0x20 */
    for (i = 0u; i < 8u; i++) {
        u8 id = ew_r8(ewram, buf + i);
        u8 rk = 0u;
        if (id != 0x1Eu) {
            u32 k;
            for (k = 0u; k <= 10u; k++) {
                if (ew_r8(ewram, pool + k) == id) {
                    rk = ranks[k];
                    break;
                }
            }
        }
        ew_w8(ewram, dst + i * 4u + 0u, id);
        ew_w8(ewram, dst + i * 4u + 2u, rk);
    }
}

/* 0x080448C0 RS / 0x080448C8 BM: FreeTournamentSetup */
void RomGbaFreeTourneySetup(u8 *ewram, const struct RomGbaTourneyCallbacks *cbs, void *ctx)
{
    u32 tmp = 0x0201A000u;
    u32 src = 0x020014F0u;
    u32 dst = 0x020014C0u;
    u32 off = 0u;
    u32 count, i, slot;

    if (!ewram || !ew_ok(0x020015E0u, 0x20u, 4u) || !ew_ok(tmp, 0x10u, 2u) ||
        !ew_ok(src, 14u, 2u) || !ew_ok(dst, 0x20u, 1u)) {
        return;
    }

    /* sub_080448A8: zero 0x020015E0 (0x20 B), set +2/+3 = 0xFF */
    memset(ewram + (0x020015E0u - EW_BASE), 0, 0x20u);
    ew_w8(ewram, 0x020015E2u, 0xFFu);
    ew_w8(ewram, 0x020015E3u, 0xFFu);

    /* Entry 0 = {rank=0, id=0x1E}, then non-0xFFFF halfwords from 0x020014F0 (7 entries) */
    ew_w8(ewram, tmp + 0u, 0u);
    ew_w8(ewram, tmp + 1u, 0x1Eu);
    off = 2u;
    for (i = 0u; i < 7u; i++) {
        u16 hw = ew_r16(ewram, src + i * 2u);
        if (hw != 0xFFFFu) {
            ew_w16(ewram, tmp + off, hw);
            off += 2u;
        }
    }

    /* Fisher-Yates shuffle if count > 1 */
    count = off >> 1;
    if (count > 1u) {
        s32 r5 = (s32)count - 1;
        s32 remBytes = (s32)off;
        while (remBytes > 0) {
            u32 j = (u32)(t60_rng_pos(cbs, ctx) % (s32)count);
            u16 a = ew_r16(ewram, tmp + j * 2u);
            u16 b = ew_r16(ewram, tmp + (u32)r5 * 2u);
            ew_w16(ewram, tmp + (u32)r5 * 2u, a);
            ew_w16(ewram, tmp + j * 2u, b);
            r5--;
            remBytes -= 2;
        }
    }

    /* Pad up to 8 entries with alternating {0, 0x14} and {0, 0x15} */
    while (off < 0x10u) {
        ew_w8(ewram, tmp + off, 0u);
        ew_w8(ewram, tmp + off + 1u, 0x14u);
        off += 2u;
        if (off >= 0x10u) { break; }
        ew_w8(ewram, tmp + off, 0u);
        ew_w8(ewram, tmp + off + 1u, 0x15u);
        off += 2u;
    }

    /* Write slots 0, 2, 4, 6, 1, 3, 5, 7 via sub_08044974 */
    slot = 0u;
    for (i = 0u; i < 8u; i++) {
        u8 rk = ew_r8(ewram, tmp + i * 2u);
        u8 id = ew_r8(ewram, tmp + i * 2u + 1u);
        ew_w8(ewram, dst + slot * 4u + 0u, id);
        ew_w8(ewram, dst + slot * 4u + 1u, 0x40u);
        ew_w8(ewram, dst + slot * 4u + 2u, rk);
        slot += 2u;
        if (slot >= 8u) {
            slot = 1u;
        }
    }
}

/* 0x08043FA0 RS / 0x08043FA8 BM: BN4_START_TOURNAMENT (callback form) */
void RomGbaStartTournamentCb(u8 *ewram, u32 tourneyId,
                             const struct RomGbaStartTournamentCalls *calls, void *ctx)
{
    if (!ewram || !ew_ok(0x0200ACC5u, 1u, 1u)) {
        return;
    }
    ew_w8(ewram, 0x0200ACC5u, (u8)(tourneyId & 0xFFu));
    if (tourneyId == 3u) {
        if (calls && calls->freeTournamentSetup) { calls->freeTournamentSetup(ctx); }
    } else {
        if (calls && calls->pickSoulPair)     { calls->pickSoulPair(ctx); }
        if (calls && calls->fillEntrants)     { calls->fillEntrants(ctx); }
        if (calls && calls->fillGenericPoolA) { calls->fillGenericPoolA(ctx); }
        if (calls && calls->fillGenericPoolB) { calls->fillGenericPoolB(ctx); }
        if (calls && calls->drawBracket)      { calls->drawBracket(ctx); }
    }
    if (calls && calls->entrantIn) { calls->entrantIn(ctx); }
    if (ew_r8(ewram, 0x0200ACC5u) != 3u) {
        if (calls && calls->nextOpponent) { (void)calls->nextOpponent(ctx); }
    }
}

/* Plain wrapper for BN4_START_TOURNAMENT */
struct T60PlainCtx {
    u8 *ewram;
    u32 slAddr;
    u32 isBlueMoon;
    const struct RomGbaStartTournamentTables *tables;
    const struct RomGbaTourneyCallbacks *cbs;
    void *userCtx;
};

static void t60_plain_free(void *v) {
    struct T60PlainCtx *c = (struct T60PlainCtx *)v;
    RomGbaFreeTourneySetup(c->ewram, c->cbs, c->userCtx);
}
static void t60_plain_pick_soul(void *v) {
    struct T60PlainCtx *c = (struct T60PlainCtx *)v;
    u32 tid = (u32)ew_r8(c->ewram, 0x0200ACC5u);
    u32 pool = 0x020073A0u + tid * 0x0Cu;
    u8 pair[2];
    u8 swap = 0u, f15 = 0u;
    u32 rng = 0u;
    if (tid >= 3u || !ew_ok(pool, 2u, 1u)) { return; }
    pair[0] = ew_r8(c->ewram, pool);
    pair[1] = ew_r8(c->ewram, pool + 1u);
    if (pair[0] != 0xFFu) {
        /* 0x0804480C TournamentCheckSoulPairSwap */
        if (tid != 0u && t60_test_flag_hl(c->cbs, c->userCtx, 0u, 0x9Bu) == 0u &&
            ew_ok(c->slAddr + 0x44u, 4u, 4u)) {
            u32 prog = ew_r32(c->ewram, c->slAddr + 0x44u);
            if (ew_ok(prog + 0x0Du, 1u, 1u) && ew_r8(c->ewram, prog + 0x0Du) == 1u) {
                if (tid == 2u || (t60_rng_pos(c->cbs, c->userCtx) & 1) != 0) {
                    if (c->cbs && c->cbs->setEventFlagPair) { c->cbs->setEventFlagPair(c->userCtx, 0u, 0x9Bu); }
                    swap = 1u;
                }
            }
        }
    } else {
        f15 = (t60_test_flag_hl(c->cbs, c->userCtx, 0u, 0x15u) != 0u) ? 1u : 0u;
        if (f15) { rng = t60_rng_tert(c->cbs, c->userCtx); }
    }
    RomTourneyPickSoulPair(pair, tid, c->isBlueMoon, swap, f15, rng);
    ew_w8(c->ewram, pool, pair[0]);
    ew_w8(c->ewram, pool + 1u, pair[1]);
}
static void t60_plain_fill_entrants(void *v) {
    struct T60PlainCtx *c = (struct T60PlainCtx *)v;
    u32 tid = (u32)ew_r8(c->ewram, 0x0200ACC5u);
    if (tid < 3u && c->tables) {
        RomGbaTourneyFillEntrants(c->ewram, c->tables->entrantLists[tid],
                                  c->tables->priorityPairs[tid], c->cbs, c->userCtx);
    }
}
static void t60_plain_fill_a(void *v) {
    struct T60PlainCtx *c = (struct T60PlainCtx *)v;
    u32 tid = (u32)ew_r8(c->ewram, 0x0200ACC5u);
    if (tid < 3u && c->tables) {
        RomGbaTourneyFillGenericPoolA(c->ewram, c->tables->poolALists[tid]);
    }
}
static void t60_plain_fill_b(void *v) {
    struct T60PlainCtx *c = (struct T60PlainCtx *)v;
    u32 tid = (u32)ew_r8(c->ewram, 0x0200ACC5u);
    if (tid < 3u && c->tables) {
        RomGbaTourneyFillGenericPoolB(c->ewram, c->tables->poolBLists[tid]);
    }
}
static void t60_plain_draw(void *v) {
    struct T60PlainCtx *c = (struct T60PlainCtx *)v;
    RomGbaTourneyDrawBracket(c->ewram, c->tables ? c->tables->rankTable : NULL, c->cbs, c->userCtx);
}
static void t60_plain_in(void *v) {
    struct T60PlainCtx *c = (struct T60PlainCtx *)v;
    RomGbaTourneyEntrantIn(c->ewram, c->tables ? c->tables->entrantInPairs : NULL);
}
static u32 t60_plain_next(void *v) {
    struct T60PlainCtx *c = (struct T60PlainCtx *)v;
    u32 tid = (u32)ew_r8(c->ewram, 0x0200ACC5u);
    u32 dst = 0x02001460u + tid * 0x20u;
    struct RomTourneyBracket b;
    u32 i;
    if (!ew_ok(dst, 0x20u, 1u)) { return 0xFFu; }
    memset(&b, 0, sizeof(b));
    for (i = 0u; i < 8u; i++) {
        b.entrants[i].id = ew_r8(c->ewram, dst + i * 4u + 0u);
        b.entrants[i].flags = ew_r8(c->ewram, dst + i * 4u + 1u);
        b.entrants[i].rank = ew_r8(c->ewram, dst + i * 4u + 2u);
        b.entrants[i].pad = ew_r8(c->ewram, dst + i * 4u + 3u);
    }
    return (u32)RomTourneyNextOpponent(&b);
}

/* 0x08043FA0 RS / 0x08043FA8 BM: BN4_START_TOURNAMENT (plain form) */
void RomGbaStartTournament(u8 *ewram, u32 slAddr, u32 tourneyId, u32 isBlueMoon,
                           const struct RomGbaStartTournamentTables *tables,
                           const struct RomGbaTourneyCallbacks *cbs, void *ctx)
{
    struct T60PlainCtx p;
    struct RomGbaStartTournamentCalls calls;

    p.ewram = ewram;
    p.slAddr = slAddr;
    p.isBlueMoon = isBlueMoon;
    p.tables = tables;
    p.cbs = cbs;
    p.userCtx = ctx;

    calls.freeTournamentSetup = t60_plain_free;
    calls.pickSoulPair = t60_plain_pick_soul;
    calls.fillEntrants = t60_plain_fill_entrants;
    calls.fillGenericPoolA = t60_plain_fill_a;
    calls.fillGenericPoolB = t60_plain_fill_b;
    calls.drawBracket = t60_plain_draw;
    calls.entrantIn = t60_plain_in;
    calls.nextOpponent = t60_plain_next;

    RomGbaStartTournamentCb(ewram, tourneyId, &calls, &p);
}
