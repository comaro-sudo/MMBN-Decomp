/*
 * cprep88: code_03 link/tournament screen functions (0x0803D344-0x0804131C).
 * EWRAM-only, ROM-traced C with callback structs for all callees.
 */
#include "core_ewram_rom.h"

/* RS 0x0803D344 / BM 0x0803D34C (sub_0803D344)
 * Returns validated EWRAM packet buffer address in r0, or 0xFF on mismatch.
 */
u32 RomGbaLinkPacketGetValidatedBufCb(u8 *ewram, u32 packetKind, u32 r5,
                                      const struct RomGbaLinkPacketGetValidatedBufCalls *calls,
                                      void *ctx) {
    static const u32 bufTable[8] = {
        0x02028000u, 0x02028800u,
        0x0201D000u, 0x0201D010u,
        0x0201D000u, 0x0201D010u,
        0x0201D000u, 0x0201D010u,
    };
    static const u32 typeTable[4] = {
        0x00000200u, 0x00000400u, 0x00000210u, 0x00004000u,
    };
    u32 role, bufAddr;

    if (!ewram || !calls || !calls->getLinkRole || packetKind >= 4u || !ew_ok(r5, 0x58u, 4u)) {
        return 0xFFu;
    }
    role = calls->getLinkRole(ctx);
    ew_w32(ewram, r5 + 0x54u, role);
    bufAddr = (role != 0u) ? bufTable[packetKind * 2u] : bufTable[packetKind * 2u + 1u];
    if (!ew_ok(bufAddr, 6u, 4u)) {
        return 0xFFu;
    }
    if (ew_r32(ewram, bufAddr) == 0x42345745u &&
        ew_r16(ewram, bufAddr + 4u) == typeTable[packetKind]) {
        return bufAddr;
    }
    return 0xFFu;
}

/* RS 0x0803D4E4 / BM 0x0803D4EC (sub_0803D4E4)
 * Writes link packet header to fixed EWRAM 0x0200B720. Leaves 0x42345745 in r0.
 */
void RomGbaLinkPacketWriteHeader(u8 *ewram, u32 field8, u32 field6, u32 field4) {
    if (!ewram) {
        return;
    }
    ew_w16(ewram, 0x0200B728u, field8);
    ew_w16(ewram, 0x0200B726u, field6);
    ew_w16(ewram, 0x0200B724u, field4);
    ew_w32(ewram, 0x0200B720u, 0x42345745u);
}

/* RS 0x0803E73C / BM 0x0803E744 (sub_0803E73C)
 * Steps link trade UI and refreshes sub-panels when [r5+0x0F] != 0.
 */
void RomGbaLinkTradeScreenRefreshCb(u8 *ewram, u32 r5,
                                    const struct RomGbaLinkTradeScreenRefreshCalls *calls,
                                    void *ctx) {
    if (!ewram || !calls || !ew_ok(r5 + 0x0Fu, 1u, 1u)) {
        return;
    }
    if (calls->step53FA8) {
        calls->step53FA8(ctx);
    }
    if (calls->step53FE4) {
        calls->step53FE4(ctx);
    }
    if (ew_r8(ewram, r5 + 0x0Fu) != 0u) {
        ew_w8(ewram, r5 + 0x0Fu, 0u);
        if (calls->refresh3E64C) {
            calls->refresh3E64C(ctx);
        }
        if (calls->refresh3E690) {
            calls->refresh3E690(ctx);
        }
        if (calls->refresh3E548) {
            calls->refresh3E548(ctx);
        }
    }
}

/* RS 0x0803E884 / BM 0x0803E88C (sub_0803E884)
 * Draws a link trade slot label/icon via sub_0805397C.
 * RS/BM ROM table addresses passed as parameters:
 *   emptyTableAddr (RS dat_086DEFFC), iconTableAddr (RS dat_086E7FC8), extraAddr (RS dat_0868DF5C).
 */
void RomGbaLinkTradeDrawLabelCb(u32 entryId, u32 slot,
                                u32 emptyTableAddr, u32 iconTableAddr, u32 extraAddr,
                                const struct RomGbaLinkTradeDrawLabelCalls *calls, void *ctx) {
    static const u32 ewramDsts[2] = { 0x02018200u, 0x02018400u };
    static const u32 vramDsts[2]  = { 0x06008200u, 0x06008400u };
    u32 srcTable, idx;

    if (!calls || !calls->renderTextOrGfx || slot >= 2u) {
        return;
    }
    if (entryId == 0u || entryId == 0xFFFFu) {
        srcTable = emptyTableAddr;
        idx = 0xB1u;
    } else {
        srcTable = iconTableAddr;
        idx = (entryId - 0xC0u) >> 2;
    }
    calls->renderTextOrGfx(ctx, srcTable, idx, ewramDsts[slot], vramDsts[slot],
                           8u, 1u, extraAddr, 0u);
}

static void link_msg_open_tourney_cb(const u8 *ewram, u32 slAddr, u32 msgIndex,
                                     u32 defaultTableAddr, u32 altTableAddr,
                                     const struct RomGbaLinkMsgOpenCalls *calls, void *ctx) {
    u32 tableAddr = defaultTableAddr;

    if (!ewram || !calls || !calls->testEventFlagHL || !calls->openMsg) {
        return;
    }
    if (calls->testEventFlagHL(ctx, 0x11u, 0x7Du) == 0u) {
        if (ew_ok(slAddr + 0x40u, 4u, 4u)) {
            u32 ptr = ew_r32(ewram, slAddr + 0x40u);
            if (ew_ok(ptr + 4u, 1u, 1u) && ew_r8(ewram, ptr + 4u) < 0x80u) {
                tableAddr = altTableAddr;
            }
        }
    }
    calls->openMsg(ctx, tableAddr, msgIndex);
}

/* RS 0x0803F904 / BM 0x0803F90C (sub_0803F904)
 * Opens tournament link message from defaultTableAddr (RS dat_086DEFFC) or altTableAddr (RS dat_086E16BC).
 */
void RomGbaLinkMsgOpenTourneyACb(const u8 *ewram, u32 slAddr, u32 msgIndex,
                                 u32 defaultTableAddr, u32 altTableAddr,
                                 const struct RomGbaLinkMsgOpenCalls *calls, void *ctx) {
    link_msg_open_tourney_cb(ewram, slAddr, msgIndex, defaultTableAddr, altTableAddr, calls, ctx);
}

/* RS 0x08040518 / BM 0x08040520 (sub_08040518)
 * Identical logic to sub_0803F904 in a second link screen module.
 */
void RomGbaLinkMsgOpenTourneyBCb(const u8 *ewram, u32 slAddr, u32 msgIndex,
                                 u32 defaultTableAddr, u32 altTableAddr,
                                 const struct RomGbaLinkMsgOpenCalls *calls, void *ctx) {
    link_msg_open_tourney_cb(ewram, slAddr, msgIndex, defaultTableAddr, altTableAddr, calls, ctx);
}

/* RS 0x080411DC / BM 0x080411E4 (sub_080411DC)
 * Copies 28x9 tilemap (RS dat_086D7A24) to BG3 at (1, 11) via IwramBgCopyTilemap1.
 */
void RomGbaLinkCopyTourneyTilemapACb(u32 tilemapSrcAddr,
                                     const struct RomGbaScreen03bTilemap1Calls *calls, void *ctx) {
    if (!calls || !calls->bgCopyTilemap1) {
        return;
    }
    calls->bgCopyTilemap1(ctx, 1u, 0xBu, 3u, tilemapSrcAddr, 0x1Cu, 9u);
}

/* RS 0x080412C0 / BM 0x080412C8 (sub_080412C0)
 * Copies 8x6 tilemap (RS dat_0804055C) to BG2 at (17, 3) via IwramBgCopyTilemap1.
 */
void RomGbaLinkCopyTourneyTilemapBCb(u32 tilemapSrcAddr,
                                     const struct RomGbaScreen03bTilemap1Calls *calls, void *ctx) {
    if (!calls || !calls->bgCopyTilemap1) {
        return;
    }
    calls->bgCopyTilemap1(ctx, 0x11u, 3u, 2u, tilemapSrcAddr, 8u, 6u);
}

/* RS 0x080412D8 / BM 0x080412E0 (sub_080412D8)
 * Draws link menu cursor at x=0x78, y=[r5+0x19]*0x10+0x18 and updates [r5+0x0E] from r2.
 */
void RomGbaLinkDrawCursorCb(u8 *ewram, u32 r5,
                            const struct RomGbaLinkDrawCursorCalls *calls, void *ctx) {
    u32 y, anim, newAnim;

    if (!ewram || !calls || !calls->drawCursor || !ew_ok(r5, 0x1Au, 1u)) {
        return;
    }
    y = (ew_r8(ewram, r5 + 0x19u) * 0x10u) + 0x18u;
    anim = ew_r8(ewram, r5 + 0x0Eu);
    newAnim = calls->drawCursor(ctx, 0x78u, y, anim, 0u);
    ew_w8(ewram, r5 + 0x0Eu, newAnim);
}

/* RS 0x08041304 / BM 0x0804130C (sub_08041304)
 * Opens message msgId from EWRAM 0x02028000 via sub_0804E0B0 if msgId != [r5+0x0F].
 */
void RomGbaLinkOpenMsgIfChangedCb(u8 *ewram, u32 msgId, u32 r5,
                                  const struct RomGbaLinkOpenMsgIfChangedCalls *calls, void *ctx) {
    if (!ewram || !calls || !calls->openMsg || !ew_ok(r5 + 0x0Fu, 1u, 1u)) {
        return;
    }
    if (msgId != ew_r8(ewram, r5 + 0x0Fu)) {
        ew_w8(ewram, r5 + 0x0Fu, msgId);
        calls->openMsg(ctx, 0x02028000u, msgId);
    }
}

/* RS 0x0804131C / BM 0x08041324 (sub_0804131C)
 * Polls 4-player link status; returns r6 (0 => Z=1 ready, 0xFF => Z=0 not ready).
 */
u32 RomGbaLinkPoll4PlayerReadyCb(u8 *ewram, u32 r5,
                                 const struct RomGbaLinkPoll4PlayerReadyCalls *calls, void *ctx) {
    u32 res = 0xFFu;
    u32 status;

    if (!ewram || !calls || !calls->pollLinkStatus || !calls->getValidatedBuf ||
        !calls->getPlayerState || !ew_ok(r5, 0x48u, 4u)) {
        return 0xFFu;
    }
    status = calls->pollLinkStatus(ctx);
    ew_w32(ewram, r5 + 0x44u, status);
    if (status == 2u) {
        u32 buf = calls->getValidatedBuf(ctx, 3u);
        if (buf == 0xFFu) {
            ew_w8(ewram, r5 + 0x1Cu, 1u);
        } else {
            u32 count = 0u;
            u32 i;
            for (i = 0u; i < 4u; i++) {
                u32 st = calls->getPlayerState(ctx, i);
                ew_w8(ewram, r5 + 0x10u + i, st);
                if (st == 2u) {
                    if (i == 1u || i == 2u) {
                        count++;
                        res = 0u;
                    }
                } else if (st == 1u) {
                    if (i == 0u || i == 3u) {
                        count++;
                    }
                }
            }
            if (count != ((ew_r32(ewram, 0x0200A3D0u + 0x48u) & 0x1Cu) >> 2)) {
                res = 0xFFu;
            }
        }
    }
    return res;
}
