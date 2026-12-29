/*
 * core_tourney_calls_rom.c -- ROM-traced tournament callees in callback form
 *                             (cprep70).
 *
 * 12 functions:
 *   0x08044058 (BM 0x08044060) TournamentFillEntrants      -> RomGbaTourneyFillEntrantsCb
 *   0x080442EC (BM 0x080442F4) BN4_DRAW_BRACKET            -> RomGbaTourneyDrawBracketCb
 *   0x080445E4 (BM 0x080445EC)                             -> RomGbaTourneyAppendIfAbsent
 *   0x080448C0 (BM 0x080448C8) FreeTournamentSetup         -> RomGbaFreeTourneySetupCb
 *   0x080448A8 (BM 0x080448B0)                             -> RomGbaFreeTourneyClearCb
 *   0x08044974 (BM 0x0804497C) FreeTournamentSetSlot       -> RomGbaFreeTourneySetSlot
 *   0x0804489C (BM 0x080448A4)                             -> RomGbaFreeTourneyClear489CCb
 *   0x080057C8 (RS == BM)      BN4_OPEN_FREE_BRACKET       -> RomGbaOpenFreeBracketCb
 *   0x08043FE4 (BM 0x08043FEC) TournamentPickSoulPair      -> RomGbaTourneyPickSoulPairCb
 *   0x0804480C (BM 0x08044814) TournamentCheckSoulPairSwap -> RomGbaTourneySoulPairSwapCb
 *   0x08044640 (BM 0x08044648) BN4_ADVANCE_ROUND           -> RomGbaTourneyAdvanceRoundCb
 *   0x08044744 (BM 0x0804474C) BN4_NEXT_OPPONENT           -> RomGbaTourneyNextOpponentCb
 */

#include "modern_api.h"

#define TC_EWRAM_BASE 0x02000000u
#define TC_EWRAM_SIZE 0x00040000u
#define TC_ROM_BASE   0x08000000u

static int tc_ew_ok(u32 addr, u32 n) {
    if (addr < TC_EWRAM_BASE) return 0;
    {
        u32 off = addr - TC_EWRAM_BASE;
        return (off <= TC_EWRAM_SIZE && n <= TC_EWRAM_SIZE - off);
    }
}

static u8 tc_rd8(const u8 *ewram, u32 addr) {
    if (!ewram || !tc_ew_ok(addr, 1u)) return 0u;
    return ewram[addr - TC_EWRAM_BASE];
}

static u16 tc_rd16(const u8 *ewram, u32 addr) {
    u32 o;
    if (!ewram || !tc_ew_ok(addr, 2u)) return 0u;
    o = addr - TC_EWRAM_BASE;
    return (u16)((u16)ewram[o] | ((u16)ewram[o + 1u] << 8));
}

static u32 tc_rd32(const u8 *ewram, u32 addr) {
    u32 o;
    if (!ewram || !tc_ew_ok(addr, 4u)) return 0u;
    o = addr - TC_EWRAM_BASE;
    return (u32)ewram[o] | ((u32)ewram[o + 1u] << 8) |
           ((u32)ewram[o + 2u] << 16) | ((u32)ewram[o + 3u] << 24);
}

static void tc_wr8(u8 *ewram, u32 addr, u8 v) {
    if (!ewram || !tc_ew_ok(addr, 1u)) return;
    ewram[addr - TC_EWRAM_BASE] = v;
}

static void tc_wr16(u8 *ewram, u32 addr, u16 v) {
    u32 o;
    if (!ewram || !tc_ew_ok(addr, 2u)) return;
    o = addr - TC_EWRAM_BASE;
    ewram[o]      = (u8)(v & 0xFFu);
    ewram[o + 1u] = (u8)((v >> 8) & 0xFFu);
}

static void tc_wr32(u8 *ewram, u32 addr, u32 v) {
    u32 o;
    if (!ewram || !tc_ew_ok(addr, 4u)) return;
    o = addr - TC_EWRAM_BASE;
    ewram[o]      = (u8)(v & 0xFFu);
    ewram[o + 1u] = (u8)((v >> 8) & 0xFFu);
    ewram[o + 2u] = (u8)((v >> 16) & 0xFFu);
    ewram[o + 3u] = (u8)((v >> 24) & 0xFFu);
}

static u8 tc_rom_rd8(const u8 *rom, u32 romSize, u32 addr) {
    if (!rom || addr < TC_ROM_BASE) return 0u;
    {
        u32 off = addr - TC_ROM_BASE;
        if (off >= romSize) return 0u;
        return rom[off];
    }
}

static void tc_hw_fill(u8 *ewram, u32 dst, u32 size, u16 val,
                       void (*halfwordFill)(void *ctx, u32 dst, u32 size, u32 val),
                       void *ctx) {
    if (halfwordFill) {
        halfwordFill(ctx, dst, size, (u32)val);
        return;
    }
    {
        u32 i;
        for (i = 0u; i + 1u < size; i += 2u) {
            tc_wr16(ewram, dst + i, val);
        }
    }
}

static void tc_copy_bytes(u8 *ewram, u32 src, u32 dst, u32 len,
                          void (*copyBytes)(void *ctx, u32 src, u32 dst, u32 len),
                          void *ctx) {
    if (copyBytes) {
        copyBytes(ctx, src, dst, len);
        return;
    }
    {
        u32 i;
        for (i = 0u; i < len; i++) {
            tc_wr8(ewram, dst + i, tc_rd8(ewram, src + i));
        }
    }
}

/* 0x080445E4 (BM 0x080445EC): leaf.
 * Inputs: r0=id, r2=*ioCnt, r4=dstBuf, r7=checkBuf.
 * Scans checkBuf[0..7]; if id not found (ignoring 0xFF), stores id at dstBuf[*ioCnt] and increments *ioCnt. */
void RomGbaTourneyAppendIfAbsent(u8 *ewram, u8 id, u32 checkBuf, u32 dstBuf, u32 *ioCnt) {
    u32 i;
    if (!ioCnt) return;
    for (i = 0u; i < 8u; i++) {
        u8 cur = tc_rd8(ewram, checkBuf + i);
        if (cur != 0xFFu && cur == id) {
            return;
        }
    }
    tc_wr8(ewram, dstBuf + *ioCnt, id);
    *ioCnt += 1u;
}

/* 0x08044058 (BM 0x08044060): TournamentFillEntrants (callback form) */
void RomGbaTourneyFillEntrantsCb(u8 *ewram, const u8 *entrantList, const u8 priorityPair[2],
                                 const struct RomGbaTourneyFillCalls *calls, void *ctx) {
    u32 tid = (u32)tc_rd8(ewram, 0x0200ACC5u);
    u32 pool = 0x020073A0u + tid * 0x0Cu;
    u32 buf = 0x0200ACCCu;
    u32 part = 0x0200ACD6u;
    u32 r2 = 0u, count = 0u, last, r3, i;
    s32 iters;
    u8 chosen, prev2;

    if (!ewram || !entrantList) return;

    tc_wr8(ewram, pool + 3u, 0xFFu);
    tc_wr8(ewram, pool + 4u, 0xFFu);
    tc_wr8(ewram, pool + 5u, 0xFFu);
    tc_wr8(ewram, pool + 6u, 0xFFu);

    while (count < 10u) {
        u8 id = entrantList[r2];
        if (id == 0xFFu) break;
        if (id >= 0x0Cu || (calls && calls->isNaviTraded && calls->isNaviTraded(ctx, id) != 0u)) {
            tc_wr8(ewram, buf + count, id);
            count++;
        }
        r2++;
    }
    tc_wr8(ewram, buf + count, 0xFFu);
    tc_wr8(ewram, 0x0200ACC1u, (u8)count);

    last = (count > 0u) ? (count - 1u) : 0u;
    iters = (s32)(((calls && calls->getTertiaryRng) ? calls->getTertiaryRng(ctx) : 0u) & 3u);
    if (count > 0u) {
        do {
            u32 rng = (calls && calls->getTertiaryRng) ? calls->getTertiaryRng(ctx) : 0u;
            u32 idx = (rng & 7u) % (last + 1u);
            u32 nxt = (idx + 1u) & last;
            u8 a = tc_rd8(ewram, buf + idx);
            u8 b = tc_rd8(ewram, buf + nxt);
            tc_wr8(ewram, buf + nxt, a);
            tc_wr8(ewram, buf + idx, b);
            iters--;
        } while (iters > 0);
    }

    tc_wr8(ewram, 0x0200ACC2u, 0u);
    tc_wr8(ewram, 0x0200ACC3u, 8u);
    tc_hw_fill(ewram, part, 0x14u, 0xFFFFu, calls ? calls->halfwordFill : (void (*)(void *, u32, u32, u32))0, ctx);

    for (i = 0u; i < 10u; i++) {
        u8 id = tc_rd8(ewram, buf + i);
        u32 met;
        if (id == 0xFFu) break;
        met = (calls && calls->testEventFlag) ? calls->testEventFlag(ctx, (u32)id + 1u) : 0u;
        if (met != 0u) {
            u8 c = tc_rd8(ewram, 0x0200ACC3u);
            if (c < 0x14u) tc_wr8(ewram, part + c, id);
            tc_wr8(ewram, 0x0200ACC3u, (u8)(c + 1u));
        } else {
            u8 c = tc_rd8(ewram, 0x0200ACC2u);
            if (c < 0x14u) tc_wr8(ewram, part + c, id);
            tc_wr8(ewram, 0x0200ACC2u, (u8)(c + 1u));
        }
    }

    tc_wr8(ewram, 0x0200ACC2u, 0u);
    tc_wr8(ewram, 0x0200ACC3u, 8u);
    chosen = 0xFFu;
    r3 = 0u;
    for (;;) {
        u8 cand = (r3 < 0x14u) ? tc_rd8(ewram, part + r3) : 0xFFu;
        if (cand == 0xFFu) {
            u32 k = 0u;
            for (;;) {
                u8 c0 = (k < 0x14u) ? tc_rd8(ewram, part + k) : 0xFFu;
                if (c0 != 0xFFu) { chosen = c0; break; }
                if (k == 0u) {
                    chosen = tc_rd8(ewram, part + 8u);
                    if (chosen == tc_rd8(ewram, pool + 2u)) {
                        chosen = tc_rd8(ewram, part + 9u);
                    }
                    break;
                }
                k++;
                if (k >= 0x14u) break;
            }
            break;
        }
        if (priorityPair && (cand == priorityPair[0] || cand == priorityPair[1])) {
            chosen = cand;
            break;
        }
        r3++;
    }

    r3 = (u32)tc_rd8(ewram, 0x0200ACC1u);
    prev2 = tc_rd8(ewram, pool + 2u);
    if (prev2 == 0xFFu) {
        prev2 = tc_rd8(ewram, part + 1u);
    } else {
        u32 found = 0u;
        for (i = 0u; i < r3; i++) {
            if (prev2 == tc_rd8(ewram, buf + i)) { found = 1u; break; }
        }
        if (!found) {
            prev2 = tc_rd8(ewram, buf + 8u);
            if (prev2 == 0xFFu) prev2 = tc_rd8(ewram, part + 1u);
        }
    }
    if (r3 + 1u < 0x0Cu) tc_wr8(ewram, pool + r3 + 1u, prev2);
    tc_wr8(ewram, pool + 2u, chosen);

    {
        u32 dstIdx = 3u;
        for (i = 0u; i < r3; i++) {
            u8 id = tc_rd8(ewram, buf + i);
            if (id == chosen || id == prev2) continue;
            if (dstIdx < 0x0Cu) tc_wr8(ewram, pool + dstIdx, id);
            dstIdx++;
        }
    }
    if (calls && calls->setEventFlag) {
        calls->setEventFlag(ctx, (u32)tc_rd8(ewram, pool + 2u) + 1u);
    }
}

/* 0x080442EC (BM 0x080442F4): BN4_DRAW_BRACKET (callback form) */
void RomGbaTourneyDrawBracketCb(u8 *ewram, const u8 rankTable[11],
                                const struct RomGbaTourneyDrawCalls *calls, void *ctx) {
    static const u8 kDefaultRanks[11] = { 0u, 1u, 0u, 1u, 2u, 3u, 4u, 0u, 1u, 0u, 1u };
    const u8 *ranks = rankTable ? rankTable : kDefaultRanks;
    u32 tid = (u32)tc_rd8(ewram, 0x0200ACC5u);
    u32 buf = 0x0200ACCCu;
    u32 scratch = 0x0200ACD4u;
    u32 pool = 0x020073A0u + tid * 0x0Cu;
    u32 dst = 0x02001460u + tid * 0x20u;
    u8 r0, r2, r3, r4;
    u32 cnt, i, idx, rng;

    if (!ewram) return;

    tc_hw_fill(ewram, buf, 0x14u, 0xFFFFu, calls ? calls->halfwordFill : (void (*)(void *, u32, u32, u32))0, ctx);
    tc_wr8(ewram, 0x0200ACC2u, 0u);
    tc_wr8(ewram, 0x0200ACC3u, 4u);
    tc_wr8(ewram, buf + 0u, 0x1Eu);
    tc_wr8(ewram, 0x0200ACC2u, 1u);

    if (((calls && calls->testEventFlagHL) ? calls->testEventFlagHL(ctx, 0u, 0x15u) : 0u) == 0u) {
        u32 coin = ((calls && calls->getTertiaryRng) ? calls->getTertiaryRng(ctx) : 0u) & 1u;
        r2 = tc_rd8(ewram, pool + 0u);
        r3 = tc_rd8(ewram, pool + 2u);
        r4 = 0xFFu;
        r0 = tc_rd8(ewram, pool + (coin ? 7u : 9u));
    } else {
        u32 branch = ((calls && calls->getTertiaryRng) ? calls->getTertiaryRng(ctx) : 0u) & 3u;
        u32 coin = ((calls && calls->getTertiaryRng) ? calls->getTertiaryRng(ctx) : 0u) & 1u;
        if (branch == 0u) {
            r2 = tc_rd8(ewram, pool + (coin ? 9u : 7u));
            r3 = tc_rd8(ewram, pool + 0u);
            r4 = tc_rd8(ewram, pool + (coin ? 7u : 9u));
            r0 = tc_rd8(ewram, pool + 2u);
        } else if (branch == 1u) {
            r2 = tc_rd8(ewram, pool + (coin ? 9u : 7u));
            r3 = tc_rd8(ewram, pool + 2u);
            r4 = tc_rd8(ewram, pool + (coin ? 7u : 9u));
            r0 = tc_rd8(ewram, pool + 0u);
        } else if (branch == 2u) {
            r2 = tc_rd8(ewram, pool + (coin ? 0u : 2u));
            r3 = tc_rd8(ewram, pool + (coin ? 2u : 0u));
            r4 = 0xFFu;
            r0 = tc_rd8(ewram, pool + 7u);
        } else {
            r2 = tc_rd8(ewram, pool + (coin ? 0u : 2u));
            r3 = tc_rd8(ewram, pool + (coin ? 2u : 0u));
            r4 = 0xFFu;
            r0 = tc_rd8(ewram, pool + 9u);
        }
    }

    {
        u8 c2 = tc_rd8(ewram, 0x0200ACC2u);
        u8 c3 = tc_rd8(ewram, 0x0200ACC3u);
        tc_wr8(ewram, buf + c2, r0);
        tc_wr8(ewram, buf + c2 + 1u, r2);
        tc_wr8(ewram, 0x0200ACC2u, (u8)(c2 + 2u));
        tc_wr8(ewram, buf + c3, r3);
        c3++;
        if (r4 != 0xFFu) {
            tc_wr8(ewram, buf + c3, r4);
            c3++;
        }
        tc_wr8(ewram, 0x0200ACC3u, c3);
    }

    cnt = 0u;
    tc_wr8(ewram, scratch + cnt, tc_rd8(ewram, pool + 1u));
    cnt++;
    for (i = 6u; i >= 3u; i--) {
        u8 v = tc_rd8(ewram, pool + i);
        if (v != 0xFFu) { tc_wr8(ewram, scratch + cnt, v); cnt++; break; }
    }
    for (i = 8u; i >= 7u; i--) {
        u8 v = tc_rd8(ewram, pool + i);
        if (v != 0xFFu) {
            if (calls && calls->appendIfAbsent) calls->appendIfAbsent(ctx, v, buf, scratch, &cnt);
            else RomGbaTourneyAppendIfAbsent(ewram, v, buf, scratch, &cnt);
            break;
        }
    }
    {
        u8 v = tc_rd8(ewram, pool + 10u);
        if (v != 0xFFu) {
            if (calls && calls->appendIfAbsent) calls->appendIfAbsent(ctx, v, buf, scratch, &cnt);
            else RomGbaTourneyAppendIfAbsent(ewram, v, buf, scratch, &cnt);
        }
    }
    {
        u32 maxIdx = (cnt > 0u) ? (cnt - 1u) : 0u;
        u32 pick = ((calls && calls->getTertiaryRng) ? calls->getTertiaryRng(ctx) : 0u) & 7u;
        u8 c2 = tc_rd8(ewram, 0x0200ACC2u);
        while (pick > maxIdx) pick -= (maxIdx + 1u);
        tc_wr8(ewram, buf + c2, tc_rd8(ewram, scratch + pick));
        tc_wr8(ewram, 0x0200ACC2u, (u8)(c2 + 1u));
    }

    cnt = 0u;
    for (i = 0u; i <= 10u; i++) {
        u8 v = tc_rd8(ewram, pool + i);
        if (v == 0xFFu) continue;
        RomGbaTourneyAppendIfAbsent(ewram, v, buf, scratch, &cnt);
    }
    if (cnt > 0u) {
        u32 maxIdx = cnt - 1u;
        u32 sh;
        for (sh = 0u; sh < 5u; sh++) {
            u32 p0 = ((calls && calls->getTertiaryRng) ? calls->getTertiaryRng(ctx) : 0u) & 7u;
            u32 p1;
            u8 a, b;
            while (p0 > maxIdx) p0 -= (maxIdx + 1u);
            p1 = p0 + 1u;
            if (p1 > maxIdx) p1 -= (maxIdx + 1u);
            a = tc_rd8(ewram, scratch + p0);
            b = tc_rd8(ewram, scratch + p1);
            tc_wr8(ewram, scratch + p1, a);
            tc_wr8(ewram, scratch + p0, b);
        }
        idx = ((calls && calls->getTertiaryRng) ? calls->getTertiaryRng(ctx) : 0u) & 7u;
        while (idx > maxIdx) idx -= (maxIdx + 1u);
        {
            u32 c3 = (u32)tc_rd8(ewram, 0x0200ACC3u);
            while (c3 < 8u) {
                tc_wr8(ewram, buf + c3, tc_rd8(ewram, scratch + idx));
                idx++;
                if (idx >= cnt) idx = 0u;
                c3++;
            }
        }
    }

    rng = (calls && calls->getTertiaryRng) ? calls->getTertiaryRng(ctx) : 0u;
    for (i = 0u; i < 8u; i += 2u) {
        u8 a = tc_rd8(ewram, buf + i);
        u8 b = tc_rd8(ewram, buf + i + 1u);
        if ((rng & 1u) != 0u) {
            tc_wr8(ewram, buf + i, b);
            tc_wr8(ewram, buf + i + 1u, a);
        }
        rng >>= 4;
    }

    rng = (calls && calls->getTertiaryRng) ? calls->getTertiaryRng(ctx) : 0u;
    for (i = 0u; i < 2u; i++) {
        u32 h = buf + i * 4u;
        if (i == 1u || (rng & 1u) == 0u) {
            u8 t0 = tc_rd8(ewram, h + 0u), t2 = tc_rd8(ewram, h + 2u);
            u8 t1 = tc_rd8(ewram, h + 1u), t3 = tc_rd8(ewram, h + 3u);
            tc_wr8(ewram, h + 2u, t0); tc_wr8(ewram, h + 0u, t2);
            tc_wr8(ewram, h + 3u, t1); tc_wr8(ewram, h + 1u, t3);
        }
        tc_copy_bytes(ewram, h, h + 8u, 4u, calls ? calls->copyBytes : (void (*)(void *, u32, u32, u32))0, ctx);
        rng >>= 4;
    }

    if ((((calls && calls->getTertiaryRng) ? calls->getTertiaryRng(ctx) : 0u) & 1u) != 0u) {
        tc_copy_bytes(ewram, scratch, buf, 8u, calls ? calls->copyBytes : (void (*)(void *, u32, u32, u32))0, ctx);
    } else {
        tc_copy_bytes(ewram, scratch, buf + 4u, 4u, calls ? calls->copyBytes : (void (*)(void *, u32, u32, u32))0, ctx);
        tc_copy_bytes(ewram, scratch + 4u, buf, 4u, calls ? calls->copyBytes : (void (*)(void *, u32, u32, u32))0, ctx);
    }

    for (i = 0u; i < 8u; i++) {
        u8 id = tc_rd8(ewram, buf + i);
        u8 rk = 0u;
        if (id != 0x1Eu) {
            u32 k;
            for (k = 0u; k <= 10u; k++) {
                if (tc_rd8(ewram, pool + k) == id) { rk = ranks[k]; break; }
            }
        }
        tc_wr8(ewram, dst + i * 4u + 0u, id);
        tc_wr8(ewram, dst + i * 4u + 2u, rk);
    }
}

/* 0x0804489C (BM 0x080448A4): ZeroFillByEightWords(0x020015E0, 0x20) */
void RomGbaFreeTourneyClear489CCb(void (*zeroFillByEightWords)(void *ctx, u32 dst, u32 size),
                                  void *ctx) {
    if (zeroFillByEightWords) {
        zeroFillByEightWords(ctx, 0x020015E0u, 0x20u);
    }
}

/* 0x080448A8 (BM 0x080448B0): ZeroFillByEightWords(0x020015E0, 0x20), +2/+3 = 0xFF */
void RomGbaFreeTourneyClearCb(u8 *ewram,
                              void (*zeroFillByEightWords)(void *ctx, u32 dst, u32 size),
                              void *ctx) {
    if (zeroFillByEightWords) {
        zeroFillByEightWords(ctx, 0x020015E0u, 0x20u);
    }
    tc_wr8(ewram, 0x020015E2u, 0xFFu);
    tc_wr8(ewram, 0x020015E3u, 0xFFu);
}

/* 0x08044974 (BM 0x0804497C): FreeTournamentSetSlot (leaf) */
void RomGbaFreeTourneySetSlot(u8 *ewram, u32 id, u32 rank, u32 slotIdx) {
    u32 base = 0x020014C0u + slotIdx * 4u;
    tc_wr8(ewram, base + 0u, (u8)(id & 0xFFu));
    tc_wr8(ewram, base + 1u, 0x40u);
    tc_wr8(ewram, base + 2u, (u8)(rank & 0xFFu));
}

/* 0x080448C0 (BM 0x080448C8): FreeTournamentSetup (callback form) */
void RomGbaFreeTourneySetupCb(u8 *ewram, const struct RomGbaFreeTourneySetupCalls *calls, void *ctx) {
    u32 tmp = 0x0201A000u;
    u32 src = 0x020014F0u;
    u32 off = 2u;
    u32 count, i, slot;

    if (calls && calls->clear48A8) calls->clear48A8(ctx);
    tc_wr8(ewram, tmp + 0u, 0u);
    tc_wr8(ewram, tmp + 1u, 0x1Eu);
    for (i = 0u; i < 7u; i++) {
        u16 hw = tc_rd16(ewram, src + i * 2u);
        if (hw != 0xFFFFu) {
            tc_wr16(ewram, tmp + off, hw);
            off += 2u;
        }
    }
    count = off >> 1;
    if (count > 1u) {
        s32 r5 = (s32)count - 1;
        s32 remBytes = (s32)off;
        while (remBytes > 0) {
            s32 rng = (calls && calls->getPositiveSignedRng) ? calls->getPositiveSignedRng(ctx) : 0;
            u32 j = (calls && calls->biosDivRem) ? (u32)calls->biosDivRem(ctx, rng, (s32)count)
                                                 : (u32)(rng % (s32)count);
            u16 a = tc_rd16(ewram, tmp + j * 2u);
            u16 b = tc_rd16(ewram, tmp + (u32)r5 * 2u);
            tc_wr16(ewram, tmp + (u32)r5 * 2u, a);
            tc_wr16(ewram, tmp + j * 2u, b);
            r5--;
            remBytes -= 2;
        }
    }
    while (off < 0x10u) {
        tc_wr8(ewram, tmp + off, 0u);
        tc_wr8(ewram, tmp + off + 1u, 0x14u);
        off += 2u;
        if (off >= 0x10u) break;
        tc_wr8(ewram, tmp + off, 0u);
        tc_wr8(ewram, tmp + off + 1u, 0x15u);
        off += 2u;
    }
    slot = 0u;
    for (i = 0u; i < 0x10u; i += 2u) {
        u8 rank = tc_rd8(ewram, tmp + i);
        u8 id = tc_rd8(ewram, tmp + i + 1u);
        if (calls && calls->setSlot) calls->setSlot(ctx, id, rank, slot);
        else RomGbaFreeTourneySetSlot(ewram, id, rank, slot);
        slot += 2u;
        if (slot >= 8u) slot = 1u;
    }
}

/* 0x080057C8 (RS == BM): BN4_OPEN_FREE_BRACKET
 * Returns 0 (Z=1) if all 7 waiting-room entries are 0xFF; else returns 1 (Z=0). */
u32 RomGbaOpenFreeBracketCb(u8 *ewram, u32 slAddr,
                            void (*clear489C)(void *ctx), void *ctx) {
    u32 i;
    u8 first = 0xFFu;
    u32 gs, pl;

    for (i = 0u; i < 7u; i++) {
        u8 v = tc_rd8(ewram, 0x020014F0u + i * 2u);
        if (v != 0xFFu) { first = v; break; }
    }
    if (first == 0xFFu) {
        return 0u;
    }
    tc_wr8(ewram, 0x02006130u + first, 1u);
    if (clear489C) clear489C(ctx);
    tc_wr8(ewram, 0x0200ACC5u, 3u);
    tc_wr8(ewram, 0x0200ACC6u, 0u);
    tc_wr8(ewram, 0x0200ACC7u, 3u);

    gs = tc_rd32(ewram, slAddr + 0x40u);
    pl = tc_rd32(ewram, gs + 0x28u);
    tc_wr32(ewram, gs + 0x38u, tc_rd32(ewram, pl + 0x24u));
    tc_wr32(ewram, gs + 0x3Cu, tc_rd32(ewram, pl + 0x28u));
    tc_wr32(ewram, gs + 0x40u, tc_rd32(ewram, pl + 0x2Cu));
    tc_wr32(ewram, gs + 0x44u, (u32)tc_rd8(ewram, pl + 0x10u));
    tc_wr8(ewram, gs + 0x00u, 0x2Cu);
    return 1u;
}

/* 0x0804480C (BM 0x08044814): TournamentCheckSoulPairSwap
 * Returns r4 (0 -> Z=1, 1 -> Z=0). */
u32 RomGbaTourneySoulPairSwapCb(const u8 *ewram, u32 slAddr, u32 tourneyId,
                                const struct RomGbaTourneySoulSwapCalls *calls, void *ctx) {
    u32 prog;
    if (tourneyId == 0u || !calls) return 0u;
    if (calls->testEventFlagHL && calls->testEventFlagHL(ctx, 0u, 0x9Bu) != 0u) return 0u;
    prog = tc_rd32(ewram, slAddr + 0x44u);
    if (tc_rd8(ewram, prog + 0x0Du) != 1u) return 0u;
    if (tourneyId != 2u) {
        s32 rng = calls->getPositiveSignedRng ? calls->getPositiveSignedRng(ctx) : 0;
        if (((u32)rng & 1u) == 0u) return 0u;
    }
    if (calls->setEventFlagPair) calls->setEventFlagPair(ctx, 0u, 0x9Bu);
    return 1u;
}

/* 0x08043FE4 (BM 0x08043FEC): TournamentPickSoulPair
 * Soul pair table differs RS vs BM (selected by isBlueMoon). */
void RomGbaTourneyPickSoulPairCb(u8 *ewram, u8 isBlueMoon,
                                 const struct RomGbaTourneyPickSoulCalls *calls, void *ctx) {
    static const u8 kPairsRS[3][2] = { { 0x00u, 0x01u }, { 0x04u, 0x05u }, { 0x08u, 0x09u } };
    static const u8 kPairsBM[3][2] = { { 0x03u, 0x02u }, { 0x06u, 0x07u }, { 0x0Au, 0x0Bu } };
    u32 tid = (u32)tc_rd8(ewram, 0x0200ACC5u);
    u32 pool = 0x020073A0u + tid * 0x0Cu;
    u8 cur0 = tc_rd8(ewram, pool);

    if (cur0 != 0xFFu) {
        u32 swapped = (calls && calls->checkSoulPairSwap) ? calls->checkSoulPairSwap(ctx, tid) : 0u;
        if (swapped == 0u) {
            u8 cur1 = tc_rd8(ewram, pool + 1u);
            tc_wr8(ewram, pool + 1u, cur0);
            tc_wr8(ewram, pool + 0u, cur1);
        }
        return;
    }
    if (tid < 3u) {
        const u8 *pair = isBlueMoon ? kPairsBM[tid] : kPairsRS[tid];
        u32 flag = (calls && calls->testEventFlagHL) ? calls->testEventFlagHL(ctx, 0u, 0x15u) : 0u;
        u32 flip = 0u;
        if (flag != 0u) {
            flip = ((calls && calls->getTertiaryRng) ? calls->getTertiaryRng(ctx) : 0u) & 1u;
        }
        if (flip != 0u) {
            tc_wr8(ewram, pool + 0u, pair[1]);
            tc_wr8(ewram, pool + 1u, pair[0]);
        } else {
            tc_wr8(ewram, pool + 0u, pair[0]);
            tc_wr8(ewram, pool + 1u, pair[1]);
        }
    }
}

/* 0x08044640 (BM 0x08044648): BN4_ADVANCE_ROUND (EWRAM callback form) */
void RomGbaTourneyAdvanceRoundCb(u8 *ewram, u32 tourneyId,
                                 const struct RomGbaTourneyAdvanceCalls *calls, void *ctx) {
    u32 bracket = 0x02001460u + tourneyId * 0x20u;
    u32 list = 0x0200ACCCu;
    u32 i, cnt = 0u, pos = 0u;

    tc_hw_fill(ewram, list, 0x10u, 0xFFFFu, calls ? calls->halfwordFill : (void (*)(void *, u32, u32, u32))0, ctx);
    for (i = 0u; i < 8u; i++) {
        if ((tc_rd8(ewram, bracket + i * 4u + 1u) & 0x40u) != 0u) {
            tc_wr8(ewram, list + cnt, (u8)i);
            cnt++;
        }
    }

    while (pos < 8u) {
        u8 idxA = tc_rd8(ewram, list + pos);
        u8 idxB;
        u32 entA, entB, winEnt, loseEnt;
        u8 idA, idB, rkA, rkB;
        int aWins;

        if (idxA == 0xFFu) break;
        idxB = tc_rd8(ewram, list + pos + 1u);
        entA = bracket + (u32)idxA * 4u;
        entB = bracket + (u32)idxB * 4u;
        idA = tc_rd8(ewram, entA);
        idB = tc_rd8(ewram, entB);
        rkA = tc_rd8(ewram, entA + 2u);
        rkB = tc_rd8(ewram, entB + 2u);

        if (idA == 0x1Eu) aWins = 1;
        else if (idB == 0x1Eu) aWins = 0;
        else if ((s32)rkA < (s32)rkB) aWins = 1;
        else if (rkA != rkB) aWins = 0;
        else if (idA < 0x14u && idB >= 0x14u) aWins = 1;
        else if (idA >= 0x14u && idB < 0x14u) aWins = 0;
        else {
            u32 rng = (calls && calls->getTertiaryRng) ? calls->getTertiaryRng(ctx) : 0u;
            aWins = ((rng & 1u) != 0u);
        }

        winEnt = aWins ? entA : entB;
        loseEnt = aWins ? entB : entA;
        {
            u8 lf = (u8)((tc_rd8(ewram, loseEnt + 1u) & 0x0Fu) | 0x80u);
            u8 wf = (u8)(tc_rd8(ewram, winEnt + 1u) & 0x0Fu);
            wf = (wf == 0u) ? 1u : (u8)((wf << 1) | wf);
            wf = (u8)(wf | 0x40u);
            tc_wr8(ewram, loseEnt + 1u, lf);
            tc_wr8(ewram, winEnt + 1u, wf);
        }
        pos += 2u;
    }
}

/* 0x08044744 (BM 0x0804474C): BN4_NEXT_OPPONENT (EWRAM callback form) */
u32 RomGbaTourneyNextOpponentCb(u8 *ewram, u32 slAddr, const u8 *rom, u32 romSize,
                                u32 battleTableAddr,
                                u32 (*getPlaythrough)(void *ctx), void *ctx) {
    u32 tid = (u32)tc_rd8(ewram, 0x0200ACC5u);
    u32 bracket = 0x02001460u + tid * 0x20u;
    u32 i = 0u;
    u32 oppId = 0xFFu;
    u32 result = 0xFFu;
    u32 prog;

    while (i < 8u) {
        u8 idA = 0xFFu, idB = 0xFFu;
        while (i < 8u) {
            u8 fl = tc_rd8(ewram, bracket + i * 4u + 1u);
            if ((fl & 0x80u) == 0u && (fl & 0x40u) != 0u) {
                idA = tc_rd8(ewram, bracket + i * 4u);
                i++;
                break;
            }
            i++;
        }
        if (idA == 0xFFu) break;
        while (i < 8u) {
            u8 fl = tc_rd8(ewram, bracket + i * 4u + 1u);
            if ((fl & 0x80u) == 0u && (fl & 0x40u) != 0u) {
                idB = tc_rd8(ewram, bracket + i * 4u);
                i++;
                break;
            }
            i++;
        }
        if (idB == 0xFFu) break;
        if (idA == 0x1Eu) { oppId = idB; break; }
        if (idB == 0x1Eu) { oppId = idA; break; }
    }

    if (oppId != 0xFFu) {
        u32 pt = getPlaythrough ? getPlaythrough(ctx) : 0u;
        u32 add = (pt == 0u) ? 0u : ((pt == 1u) ? 1u : 2u);
        u8 baseBattle = tc_rom_rd8(rom, romSize, battleTableAddr + oppId);
        result = (u32)baseBattle + add;
    }
    prog = tc_rd32(ewram, slAddr + 0x44u);
    tc_wr8(ewram, prog + 0x0Au, (u8)(result & 0xFFu));
    return result;
}
