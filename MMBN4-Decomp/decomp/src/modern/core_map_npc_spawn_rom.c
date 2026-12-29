#include "core_ewram_rom.h"

/*
 * core_map_npc_spawn_rom.c
 *
 * ROM-traced C for code_02.s map NPC spawn & key-flag walk (cprep58 Part B):
 *   - 0x0802A3D2 RS / 0x0802A3D6 BM: MapSpawnNPCs (RomGbaMapSpawnNpcsCb)
 *   - 0x0802A4C8 RS / 0x0802A4CC BM: Key-flag walk (RomGbaApplyKeyFlagsCb)
 *
 * All ROM tables (BN4_RW_MAP_NPCS, BN4_CW_MAP_NPCS, BN4_KEY_FLAGS) are
 * caller-passed; zero ROM bytes committed.
 */

static u32 mns_rom_u32(const u8 *rom, u32 romSize, u32 gbaAddr)
{
    if (!rom || gbaAddr < 0x08000000u) { return 0u; }
    {
        u32 off = gbaAddr - 0x08000000u;
        if (off + 4u > romSize) { return 0u; }
        return ((u32)rom[off]) |
               ((u32)rom[off + 1u] << 8) |
               ((u32)rom[off + 2u] << 16) |
               ((u32)rom[off + 3u] << 24);
    }
}

/* 0x0802A3D2 RS / 0x0802A3D6 BM: MapSpawnNPCs (callback form).
 * Tests flag (0x11, 0x81); if clear, looks up (group, map) in RW (group<0x80)
 * or CW (group>=0x80, group-0x80) table and calls sub_08026748(listPtr).
 * Always clears flag (0x11, 0x81). */
void RomGbaMapSpawnNpcsCb(const u8 *ewram, const u8 *rom, u32 romSize,
                          u32 slAddr, u32 rwTableAddr, u32 cwTableAddr,
                          const struct RomGbaMapSpawnNpcsCalls *calls, void *ctx)
{
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u)) { return; }

    if (!calls || !calls->testEventFlagHL || calls->testEventFlagHL(ctx, 0x11u, 0x81u) == 0u) {
        u32 gs = ew_r32(ewram, slAddr + 0x40u);
        if (ew_ok(gs + 4u, 2u, 1u)) {
            u32 group = (u32)ew_r8(ewram, gs + 4u);
            u32 map = (u32)ew_r8(ewram, gs + 5u);
            u32 baseTbl;
            if (group < 0x80u) {
                baseTbl = rwTableAddr;
            } else {
                baseTbl = cwTableAddr;
                group -= 0x80u;
            }
            {
                u32 groupPtr = mns_rom_u32(rom, romSize, baseTbl + (group << 2));
                u32 listPtr = mns_rom_u32(rom, romSize, groupPtr + (map << 2));
                if (calls && calls->spawnNpcList) {
                    calls->spawnNpcList(ctx, listPtr);
                }
            }
        }
    }

    if (calls && calls->clearEventFlagHL) {
        calls->clearEventFlagHL(ctx, 0x11u, 0x81u);
    }
}

/* 0x0802A4C8 RS / 0x0802A4CC BM: walks BN4_KEY_FLAGS ({u16 key, u16 flag}, 0xFF ends),
 * calling SetEventFlag (0x0802504C) for every matching key. */
u32 RomGbaApplyKeyFlagsCb(u32 key, const struct RomKeyFlagEntry *table, u32 maxEntries,
                          void (*setEventFlagFn)(void *ctx, u32 flag), void *ctx)
{
    u32 count = 0u;
    u32 i;
    if (!table) { return 0u; }
    for (i = 0u; i < maxEntries; i++) {
        u16 k = table[i].key;
        if (k == 0x00FFu) {
            break;
        }
        if (key == (u32)k) {
            if (setEventFlagFn) {
                setEventFlagFn(ctx, (u32)table[i].flag);
            }
            count++;
        }
    }
    return count;
}
