#include "core_ewram_rom.h"

/*
 * core_preset_folder_rom.c (cprep63 Part B)
 *
 * ROM-traced preset-folder loader chain & chip-pack helpers:
 *   code_03.s (BM = RS + 8, verified against build/bm/bn4_bm.map):
 *     0x080430AC / 0x080430B4  RomGbaLoadPresetFolderCb
 *     0x08043128 / 0x08043130  RomGbaPresetFolderDecPackCb
 *     0x08043154 / 0x0804315C  RomGbaPresetFolderLoadSlotCb
 *     0x08043170 / 0x08043178  RomGbaPresetFolderCopySlotCb
 *     0x080431CC / 0x080431D4  RomGbaSub080431CC
 *   code_01.s (RS == BM, verified against build/bm/bn4_bm.map):
 *     0x0801917A / 0x0801917A  RomGbaChipPackAddWithFlagCb
 *     0x080191AA / 0x080191AA  RomGbaChipPackSlotAddClamped
 *     0x080192BC / 0x080192BC  RomGbaChipPackSlotAddrCb
 */

/* 0x080191AA (RS == BM): adds qty to *slotAddr clamped at 0x63; returns r3 (1=already 0x63, 0=ok, 2=clamped). */
u32 RomGbaChipPackSlotAddClamped(u8 *ewram, u32 slotAddr, u32 qty)
{
    u32 cur;
    if (!ewram || !ew_ok(slotAddr, 1u, 1u)) { return 0u; }
    cur = (u32)ew_r8(ewram, slotAddr);
    if (cur == 0x63u) {
        ew_w8(ewram, slotAddr, (u8)cur);
        return 1u;
    }
    cur += qty;
    if ((s32)cur > 0x63) {
        ew_w8(ewram, slotAddr, 0x63u);
        return 2u;
    }
    ew_w8(ewram, slotAddr, (u8)cur);
    return 0u;
}

/* 0x080192BC (RS == BM): resolves pack slot address [sl+0x50] + chipId*0x0C + codeSlot (via 0x080190D0). */
u32 RomGbaChipPackSlotAddrCb(const u8 *ewram, u32 slAddr, u32 chipId, u32 code,
                             const u8 *(*getChipCodesFn)(void *ctx, u32 chipId), void *ctx)
{
    const u8 *codes = getChipCodesFn ? getChipCodesFn(ctx, chipId) : NULL;
    u32 slot = 0u;
    if (codes) {
        u32 i;
        for (i = 0u; i < 4u; i++) {
            if ((u32)codes[i] == code) {
                slot = i;
                break;
            }
        }
    }
    if (!ewram || !ew_ok(slAddr + 0x50u, 4u, 4u)) { return 0u; }
    return ew_r32(ewram, slAddr + 0x50u) + chipId * 0x0Cu + slot;
}

/* 0x0801917A (RS == BM): WriteChipKey, SetEventFlag(chipId+0x16C0), ChipPackSlotAddr, ChipPackSlotAddClamped. */
u32 RomGbaChipPackAddWithFlagCb(u32 chipId, u32 code, u32 qty,
                                const struct RomGbaChipPackAddCalls *calls, void *ctx)
{
    u32 slotAddr;
    if (calls && calls->writeChipKey) {
        calls->writeChipKey(ctx, chipId, code);
    }
    if (qty == 0u) {
        return 0u;
    }
    if (calls && calls->setEventFlag) {
        calls->setEventFlag(ctx, chipId + 0x16C0u);
    }
    slotAddr = (calls && calls->getPackSlotAddr) ? calls->getPackSlotAddr(ctx, chipId, code) : 0u;
    return (calls && calls->addClamped) ? calls->addClamped(ctx, slotAddr, qty) : 0u;
}

/* 0x08043128 RS / 0x08043130 BM: decrements pack count for all 30 chips in folder (presetArg >> 4). */
void RomGbaPresetFolderDecPackCb(u8 *ewram, u32 slAddr, u8 presetArg,
                                 u32 (*getPackSlotAddrFn)(void *ctx, u32 chipId, u32 code), void *ctx)
{
    u32 group = (u32)(presetArg >> 4);
    u32 folderBase, i;
    if (!ewram || !ew_ok(slAddr + 0x4Cu, 4u, 4u)) { return; }
    folderBase = ew_r32(ewram, slAddr + 0x4Cu) + group * 0x3Cu;
    if (!ew_ok(folderBase, 0x3Cu, 2u)) { return; }
    for (i = 0u; i < 0x3Cu; i += 2u) {
        u16 packed = ew_r16(ewram, folderBase + i);
        u32 cid = (u32)(packed & 0x01FFu);
        u32 code = (u32)(packed >> 9);
        u32 slotAddr = getPackSlotAddrFn ? getPackSlotAddrFn(ctx, cid, code) : 0u;
        if (ew_ok(slotAddr, 1u, 1u)) {
            ew_w8(ewram, slotAddr, (u8)(ew_r8(ewram, slotAddr) - 1u));
        }
    }
}

/* 0x08043154 RS / 0x0804315C BM: loads preset (presetArg & 0xF) from presetFoldersAddr into folder (presetArg >> 4). */
void RomGbaPresetFolderLoadSlotCb(u32 presetFoldersAddr, u8 presetArg,
                                  void (*loadFolderFn)(void *ctx, u32 srcAddr, u32 dstFolderSlot), void *ctx)
{
    u32 srcAddr = presetFoldersAddr + (u32)(presetArg & 0x0Fu) * 0x3Cu;
    u32 dstSlot = (u32)(presetArg >> 4);
    if (loadFolderFn) {
        loadFolderFn(ctx, srcAddr, dstSlot);
    }
}

/* 0x08043170 RS / 0x08043178 BM: CopyWords(foldersBase + srcSlot*0x3C, foldersBase + dstSlot*0x3C, 0x3C). */
void RomGbaPresetFolderCopySlotCb(const u8 *ewram, u32 slAddr, u32 srcSlot, u32 dstSlot,
                                  void (*copyWordsFn)(void *ctx, u32 srcAddr, u32 dstAddr, u32 size), void *ctx)
{
    u32 base;
    if (!ewram || !ew_ok(slAddr + 0x4Cu, 4u, 4u)) { return; }
    base = ew_r32(ewram, slAddr + 0x4Cu);
    if (copyWordsFn) {
        copyWordsFn(ctx, base + srcSlot * 0x3Cu, base + dstSlot * 0x3Cu, 0x3Cu);
    }
}

/* 0x080430AC RS / 0x080430B4 BM: callback form of RomGbaLoadPresetFolder. */
void RomGbaLoadPresetFolderCb(u8 *ewram, u32 slAddr, u8 presetArg,
                              const struct RomGbaLoadPresetFolderCalls *calls, void *ctx)
{
    u32 group = (u32)(presetArg >> 4);
    u32 emptySlot = 0xFFu;
    u32 i;

    if (!ewram || !ew_ok(0x02001E9Cu, 3u, 1u)) { return; }
    for (i = 0u; i < 3u; i++) {
        u8 cur = ew_r8(ewram, 0x02001E9Cu + i);
        if (cur == 0xFFu && emptySlot == 0xFFu) {
            emptySlot = i;
        }
        if ((u32)(cur >> 4) == group) {
            if (calls && calls->decPack)  { calls->decPack(ctx, presetArg); }
            ew_w8(ewram, 0x02001E9Cu + i, presetArg);
            if (calls && calls->loadSlot) { calls->loadSlot(ctx, presetArg); }
            if (group != i && calls && calls->copySlot) {
                calls->copySlot(ctx, group, i);
            }
            return;
        }
    }
    if (emptySlot == 0xFFu) {
        return;
    }
    if (group == 1u) {
        u8 prev1 = ew_r8(ewram, 0x02001E9Cu + 1u);
        ew_w8(ewram, 0x02001E9Cu + 1u, presetArg);
        if (emptySlot != 1u) {
            ew_w8(ewram, 0x02001E9Cu + emptySlot, prev1);
        }
        emptySlot = 1u;
    } else {
        ew_w8(ewram, 0x02001E9Cu + emptySlot, presetArg);
    }
    if (calls && calls->loadSlot) { calls->loadSlot(ctx, presetArg); }
    if (group != emptySlot && calls && calls->copySlot) {
        calls->copySlot(ctx, group, emptySlot);
    }
    if (ew_ok(slAddr + 0x44u, 4u, 4u)) {
        u32 prog = ew_r32(ewram, slAddr + 0x44u);
        if (ew_ok(prog + 6u, 1u, 1u)) {
            ew_w8(ewram, prog + 6u, (u8)(ew_r8(ewram, prog + 6u) + 1u));
        }
    }
}

/* 0x080431CC RS / 0x080431D4 BM (under 0x08019130):
 * Stores u16 [0x020073D0] into [r0 + r1 + 4] and decrements [0x020073D0]. */
void RomGbaSub080431CC(u8 *ewram, u32 r0, u32 r1)
{
    u16 cur;
    u32 dst;
    if (!ewram || !ew_ok(0x020073D0u, 2u, 2u)) { return; }
    cur = ew_r16(ewram, 0x020073D0u);
    dst = (r0 - r1) + (r1 << 1) + 4u;
    if (ew_ok(dst, 2u, 2u)) {
        ew_w16(ewram, dst, cur);
    }
    ew_w16(ewram, 0x020073D0u, (u16)(cur - 1u));
}
