#include "core_ewram_rom.h"

/*
 * core_npc_list_rom.c (cprep62 Part C, code_02.s, BM = RS + 4 for all 4 functions)
 *
 * Callback forms for NPC spawn list & map-group dispatch:
 *   - 0x08026748 RS / 0x0802674C BM: NpcSpawnList   (Object_DeleteKindsByMask(4) + NpcSpawnEntry loop)
 *   - 0x08026774 RS / 0x08026778 BM: NpcSpawnEntry  (ObjectKind2_Spawn(0) + [r5+0x10]=idx, [r5+0x60]=scriptPtr)
 *   - 0x0802A410 RS / 0x0802A414 BM: MapGroupDispatch (indirect call through dat_08029CAC / dat_08029E68)
 *   - 0x0802A438 RS / 0x0802A43C BM: NpcClearList   (calls NpcSpawnList(dat_0802A448))
 */

static u32 nl_read_u32(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr)
{
    if (ewram && ew_ok(addr, 4u, 4u)) {
        return ew_r32(ewram, addr);
    }
    if (rom && addr >= 0x08000000u && (addr - 0x08000000u) + 4u <= romSize) {
        u32 off = addr - 0x08000000u;
        return ((u32)rom[off]) |
               ((u32)rom[off + 1u] << 8) |
               ((u32)rom[off + 2u] << 16) |
               ((u32)rom[off + 3u] << 24);
    }
    return 0xFFu;
}

/* 0x08026774 RS / 0x08026778 BM: NpcSpawnEntry (callback form; returns spawned r5, preserves r0/r1/r2). */
u32 RomGbaNpcSpawnEntryCb(u8 *ewram, u32 idx, u32 scriptPtr,
                          u32 (*objKind2SpawnFn)(void *ctx, u32 r0), void *ctx)
{
    u32 obj = objKind2SpawnFn ? objKind2SpawnFn(ctx, 0u) : 0u;
    if (obj != 0u && ewram && ew_ok(obj, 0x64u, 4u)) {
        ew_w8(ewram, obj + 0x10u, (u8)(idx & 0xFFu));
        ew_w32(ewram, obj + 0x60u, scriptPtr);
    }
    return obj;
}

/* 0x08026748 RS / 0x0802674C BM: NpcSpawnList (callback form; returns number of entries spawned). */
u32 RomGbaNpcSpawnListCb(u8 *ewram, const u8 *rom, u32 romSize,
                         u32 slAddr, u32 listAddr, u32 maxEntries,
                         const struct RomGbaNpcSpawnListCalls *calls, void *ctx)
{
    u32 gs, idx, ptr;
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u)) {
        return 0u;
    }
    gs = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(gs + 0x34u, 4u, 4u)) {
        return 0u;
    }
    if (ew_r32(ewram, gs + 0x34u) == listAddr) {
        return 0u;
    }
    ew_w32(ewram, gs + 0x34u, listAddr);
    if (calls && calls->objectDeleteKindsByMask) {
        calls->objectDeleteKindsByMask(ctx, 4u);
    }
    ptr = listAddr;
    for (idx = 0u; idx < maxEntries; idx++) {
        u32 entry = nl_read_u32(ewram, rom, romSize, ptr);
        if (entry == 0xFFu) {
            break;
        }
        if (calls && calls->npcSpawnEntry) {
            (void)calls->npcSpawnEntry(ctx, ptr, idx, entry);
        }
        ptr += 4u;
    }
    return idx;
}

/* 0x0802A410 RS / 0x0802A414 BM: indirect map-group dispatch through dat_08029CAC (RW) / dat_08029E68 (CW). */
u32 RomGbaMapGroupDispatchCb(const u8 *ewram, u32 slAddr,
                             const u32 *rwTable, u32 rwLen,
                             const u32 *cwTable, u32 cwLen,
                             void (*indirectFn)(void *ctx, u32 target, u32 groupByteOff),
                             void *ctx)
{
    u32 gs, grp, target = 0u;
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u)) {
        return 0u;
    }
    gs = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(gs + 4u, 1u, 1u)) {
        return 0u;
    }
    grp = (u32)ew_r8(ewram, gs + 4u);
    if (grp < 0x80u) {
        if (!rwTable || grp >= rwLen) { return 0u; }
        target = rwTable[grp];
    } else {
        grp -= 0x80u;
        if (!cwTable || grp >= cwLen) { return 0u; }
        target = cwTable[grp];
    }
    if (indirectFn) {
        indirectFn(ctx, target, grp << 2);
    }
    return target;
}

/* 0x0802A438 RS / 0x0802A43C BM: calls NpcSpawnList(dat_0802A448) (0x0802A448 RS / 0x0802A44C BM). */
void RomGbaNpcClearListCb(u32 emptyListAddr,
                          void (*npcSpawnListFn)(void *ctx, u32 listAddr), void *ctx)
{
    if (npcSpawnListFn) {
        npcSpawnListFn(ctx, emptyListAddr);
    }
}
