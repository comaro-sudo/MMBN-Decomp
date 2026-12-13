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
#include "modern_api.h"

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
