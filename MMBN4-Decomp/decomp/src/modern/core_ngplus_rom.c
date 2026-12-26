#include "core_ewram_rom.h"

/*
 * core_ngplus_rom.c
 *
 * ROM-traced New Game+ Backup & Restore pairs (0x08000EC0..0x0800175F, all 15 pairs /
 * 30 leaf functions) from MMBN4 (RS/BM) code_00.s, operating directly on an EWRAM image
 * (`ewram`, 0x02000000..0x0203FFFF) + GBA `slAddr` (eToolkit pointer) + `r7Scratch`.
 *
 * Every function returns the updated `r7` scratch GBA address.
 *
 * Pairs:
 *   1.  0x08000EC0 / 0x08000F0C: NgPlus_Backup/RestoreEventFlags
 *   2.  0x08000F68 / 0x08000FB0: NgPlus_Backup/RestoreTournamentFlags
 *   3.  0x08000FEE / 0x08001028: NgPlus_Backup/RestoreLibraryBits
 *   4.  0x0800107C / 0x08001092: NgPlus_Backup/RestorePaLibraryBits
 *   5.  0x080010B0 / 0x0800111A: NgPlus_Backup/RestoreNaviCustAndRecords
 *   6.  0x080011BC / 0x080011E4: NgPlus_Backup/RestoreLinkAndVsData
 *   7.  0x08001224 / 0x08001288: NgPlus_Backup/RestoreShopAndMailData
 *   8.  0x08001308 / 0x08001324: NgPlus_Backup/RestoreSoulIcons
 *   9.  0x08001350 / 0x0800136A: NgPlus_Backup/RestoreSoulPool (RS flag 0x18, BM flag 0x21)
 *   10. 0x0800138C / 0x0800139E: NgPlus_Backup/RestoreMysteryData
 *   11. 0x080013B4 / 0x080013EC: NgPlus_Backup/RestoreFoldersAndPack
 *   12. 0x0800143C / 0x08001460: NgPlus_Backup/RestoreItemsAndSubChips
 *   13. 0x08001490 / 0x080014A6: NgPlus_Backup/RestoreKeyItems
 *   14. 0x080014C4 / 0x0800158C: NgPlus_Backup/RestoreExtraSaveSlots
 *   15. 0x08001680 / 0x080016F0: NgPlus_Backup/RestoreCoreStats
 */

static void ew_copy(u8 *ew, u32 src, u32 dst, u32 len) {
    u32 i;
    if (!ew || !ew_ok(src, len, 1u) || !ew_ok(dst, len, 1u)) {
        return;
    }
    for (i = 0u; i < len; i++) {
        ew_w8(ew, dst + i, ew_r8(ew, src + i));
    }
}

static u32 tk_ptr(const u8 *ew, u32 slAddr, u32 off) {
    if (!ew || !ew_ok(slAddr + off, 4u, 4u)) {
        return 0u;
    }
    return ew_r32(ew, slAddr + off);
}

static u32 ew_flag_test(const u8 *ew, u32 efBase, u16 flag) {
    u32 addr = efBase + ((u32)flag >> 3);
    if (!ew || !ew_ok(addr, 1u, 1u)) {
        return 0u;
    }
    return (ew_r8(ew, addr) & (u8)(0x80u >> (flag & 7u))) != 0u ? 1u : 0u;
}

static void ew_flag_set(u8 *ew, u32 efBase, u16 flag) {
    u32 addr = efBase + ((u32)flag >> 3);
    if (!ew || !ew_ok(addr, 1u, 1u)) {
        return;
    }
    ew_w8(ew, addr, ew_r8(ew, addr) | (u8)(0x80u >> (flag & 7u)));
}

/* 1. 0x08000EC0 / 0x08000F0C: EventFlags ([sl+0x54] + 0xA0/0xB0/0x80/0xC0) */
u32 RomNgPlusBackupEventFlags(u8 *ewram, u32 slAddr, u32 r7) {
    u32 base = tk_ptr(ewram, slAddr, 0x54u);
    ew_copy(ewram, base + 0xA0u, r7, 6u);    r7 += 6u;
    ew_copy(ewram, base + 0xB0u, r7, 6u);    r7 += 6u;
    ew_copy(ewram, base + 0x80u, r7, 6u);    r7 += 6u;
    ew_copy(ewram, base + 0xC0u, r7, 0xBDu); r7 += 0xBDu;
    return r7;
}

u32 RomNgPlusRestoreEventFlags(u8 *ewram, u32 slAddr, u32 r7) {
    u32 base = tk_ptr(ewram, slAddr, 0x54u);
    ew_copy(ewram, r7, base + 0xA0u, 6u);    r7 += 6u;
    ew_copy(ewram, r7, base + 0xB0u, 6u);    r7 += 6u;
    ew_copy(ewram, r7, base + 0x80u, 6u);    r7 += 6u;
    ew_copy(ewram, r7, base + 0xC0u, 0xBDu); r7 += 0xBDu;
    return r7;
}

/* 2. 0x08000F68 / 0x08000FB0: TournamentFlags (12 flags 0x15D0..0x15DB -> 0x75..0x80, plus 0x2D->0x81, 0x2E->0x82) */
u32 RomNgPlusBackupTournamentFlags(u8 *ewram, u32 slAddr, u32 r7) {
    u32 efBase = tk_ptr(ewram, slAddr, 0x48u);
    u32 i;
    for (i = 0u; i <= 0x0Bu; i++) {
        if (ew_ok(r7, 1u, 1u)) {
            ew_w8(ewram, r7, ew_flag_test(ewram, efBase, (u16)(0x15D0u + i)));
        }
        r7++;
    }
    if (ew_ok(r7, 1u, 1u)) {
        ew_w8(ewram, r7, ew_flag_test(ewram, efBase, 0x002Du));
    }
    r7++;
    if (ew_ok(r7, 1u, 1u)) {
        ew_w8(ewram, r7, ew_flag_test(ewram, efBase, 0x002Eu));
    }
    r7++;
    return r7;
}

u32 RomNgPlusRestoreTournamentFlags(u8 *ewram, u32 slAddr, u32 r7) {
    u32 efBase = tk_ptr(ewram, slAddr, 0x48u);
    u32 i;
    for (i = 0u; i <= 0x0Bu; i++) {
        if (ew_ok(r7, 1u, 1u) && ew_r8(ewram, r7) != 0u) {
            ew_flag_set(ewram, efBase, (u16)(0x0075u + i));
        }
        r7++;
    }
    if (ew_ok(r7, 1u, 1u) && ew_r8(ewram, r7) != 0u) {
        ew_flag_set(ewram, efBase, 0x0081u);
    }
    r7++;
    if (ew_ok(r7, 1u, 1u) && ew_r8(ewram, r7) != 0u) {
        ew_flag_set(ewram, efBase, 0x0082u);
    }
    r7++;
    return r7;
}

/* 3. 0x08000FEE / 0x08001028: LibraryBits ([sl+0x48] + 0x2D8/0x318/0x358, 0x40 each) */
u32 RomNgPlusBackupLibraryBits(u8 *ewram, u32 slAddr, u32 r7) {
    u32 base = tk_ptr(ewram, slAddr, 0x48u);
    ew_copy(ewram, base + 0x2D8u, r7, 0x40u); r7 += 0x40u;
    ew_copy(ewram, base + 0x318u, r7, 0x40u); r7 += 0x40u;
    ew_copy(ewram, base + 0x358u, r7, 0x40u); r7 += 0x40u;
    return r7;
}

u32 RomNgPlusRestoreLibraryBits(u8 *ewram, u32 slAddr, u32 r7) {
    u32 base = tk_ptr(ewram, slAddr, 0x48u);
    ew_copy(ewram, r7, base + 0x2D8u, 0x40u); r7 += 0x40u;
    ew_copy(ewram, r7, base + 0x318u, 0x40u); r7 += 0x40u;
    ew_copy(ewram, r7, base + 0x358u, 0x40u); r7 += 0x40u;
    return r7;
}

/* 4. 0x0800107C / 0x08001092: PaLibraryBits ([sl+0x48] + 0x3D8, 8B) */
u32 RomNgPlusBackupPaLibraryBits(u8 *ewram, u32 slAddr, u32 r7) {
    u32 base = tk_ptr(ewram, slAddr, 0x48u);
    ew_copy(ewram, base + 0x3D8u, r7, 8u);
    return r7 + 8u;
}

u32 RomNgPlusRestorePaLibraryBits(u8 *ewram, u32 slAddr, u32 r7) {
    u32 base = tk_ptr(ewram, slAddr, 0x48u);
    ew_copy(ewram, r7, base + 0x3D8u, 8u);
    return r7 + 8u;
}

/* 5. 0x080010B0 / 0x0800111A: NaviCustAndRecords (8 blocks) */
u32 RomNgPlusBackupNaviCustAndRecords(u8 *ewram, u32 slAddr, u32 r7) {
    ew_copy(ewram, tk_ptr(ewram, slAddr, 0x78u), r7, 0x200u); r7 += 0x200u;
    ew_copy(ewram, tk_ptr(ewram, slAddr, 0x7Cu), r7, 0x700u); r7 += 0x700u;
    ew_copy(ewram, 0x02001610u, r7, 0x160u); r7 += 0x160u;
    ew_copy(ewram, 0x02007230u, r7, 0x160u); r7 += 0x160u;
    ew_copy(ewram, 0x020001E0u, r7, 0x058u); r7 += 0x058u;
    ew_copy(ewram, 0x02006F50u, r7, 0x2E0u); r7 += 0x2E0u;
    ew_copy(ewram, 0x02001BB0u, r7, 0x2E0u); r7 += 0x2E0u;
    ew_copy(ewram, 0x02000000u, r7, 0x180u); r7 += 0x180u;
    return r7;
}

u32 RomNgPlusRestoreNaviCustAndRecords(u8 *ewram, u32 slAddr, u32 r7) {
    ew_copy(ewram, r7, tk_ptr(ewram, slAddr, 0x78u), 0x200u); r7 += 0x200u;
    ew_copy(ewram, r7, tk_ptr(ewram, slAddr, 0x7Cu), 0x700u); r7 += 0x700u;
    ew_copy(ewram, r7, 0x02001610u, 0x160u); r7 += 0x160u;
    ew_copy(ewram, r7, 0x02007230u, 0x160u); r7 += 0x160u;
    ew_copy(ewram, r7, 0x020001E0u, 0x058u); r7 += 0x058u;
    ew_copy(ewram, r7, 0x02006F50u, 0x2E0u); r7 += 0x2E0u;
    ew_copy(ewram, r7, 0x02001BB0u, 0x2E0u); r7 += 0x2E0u;
    ew_copy(ewram, r7, 0x02000000u, 0x180u); r7 += 0x180u;
    return r7;
}

/* 6. 0x080011BC / 0x080011E4: LinkAndVsData (3 fixed blocks) */
u32 RomNgPlusBackupLinkAndVsData(u8 *ewram, u32 r7) {
    ew_copy(ewram, 0x020008A0u, r7, 0xBC0u); r7 += 0xBC0u;
    ew_copy(ewram, 0x02000520u, r7, 0x0B8u); r7 += 0x0B8u;
    ew_copy(ewram, 0x02001770u, r7, 0x020u); r7 += 0x020u;
    return r7;
}

u32 RomNgPlusRestoreLinkAndVsData(u8 *ewram, u32 r7) {
    ew_copy(ewram, r7, 0x020008A0u, 0xBC0u); r7 += 0xBC0u;
    ew_copy(ewram, r7, 0x02000520u, 0x0B8u); r7 += 0x0B8u;
    ew_copy(ewram, r7, 0x02001770u, 0x020u); r7 += 0x020u;
    return r7;
}

/* 7. 0x08001224 / 0x08001288: ShopAndMailData (7 blocks) */
u32 RomNgPlusBackupShopAndMailData(u8 *ewram, u32 slAddr, u32 r7) {
    ew_copy(ewram, tk_ptr(ewram, slAddr, 0x5Cu), r7, 0x20u); r7 += 0x20u;
    ew_copy(ewram, tk_ptr(ewram, slAddr, 0x60u), r7, 0xC8u); r7 += 0xC8u;
    ew_copy(ewram, tk_ptr(ewram, slAddr, 0x64u), r7, 0x10u); r7 += 0x10u;
    ew_copy(ewram, tk_ptr(ewram, slAddr, 0x68u), r7, 0x01u); r7 += 0x01u;
    ew_copy(ewram, tk_ptr(ewram, slAddr, 0x6Cu), r7, 0x02u); r7 += 0x02u;
    ew_copy(ewram, tk_ptr(ewram, slAddr, 0x70u), r7, 0x0Eu); r7 += 0x0Eu;
    ew_copy(ewram, 0x02000190u, r7, 0x20u);                  r7 += 0x20u;
    return r7;
}

u32 RomNgPlusRestoreShopAndMailData(u8 *ewram, u32 slAddr, u32 r7) {
    ew_copy(ewram, r7, tk_ptr(ewram, slAddr, 0x5Cu), 0x20u); r7 += 0x20u;
    ew_copy(ewram, r7, tk_ptr(ewram, slAddr, 0x60u), 0xC8u); r7 += 0xC8u;
    ew_copy(ewram, r7, tk_ptr(ewram, slAddr, 0x64u), 0x10u); r7 += 0x10u;
    ew_copy(ewram, r7, tk_ptr(ewram, slAddr, 0x68u), 0x01u); r7 += 0x01u;
    ew_copy(ewram, r7, tk_ptr(ewram, slAddr, 0x6Cu), 0x02u); r7 += 0x02u;
    ew_copy(ewram, r7, tk_ptr(ewram, slAddr, 0x70u), 0x0Eu); r7 += 0x0Eu;
    ew_copy(ewram, r7, 0x02000190u, 0x20u);                  r7 += 0x20u;
    return r7;
}

/* 8. 0x08001308 / 0x08001324: SoulIcons (0x02006F40 & 0x020014F0, 0x0E each) */
u32 RomNgPlusBackupSoulIcons(u8 *ewram, u32 r7) {
    ew_copy(ewram, 0x02006F40u, r7, 0x0Eu); r7 += 0x0Eu;
    ew_copy(ewram, 0x020014F0u, r7, 0x0Eu); r7 += 0x0Eu;
    return r7;
}

u32 RomNgPlusRestoreSoulIcons(u8 *ewram, u32 r7) {
    ew_copy(ewram, r7, 0x02006F40u, 0x0Eu); r7 += 0x0Eu;
    ew_copy(ewram, r7, 0x020014F0u, 0x0Eu); r7 += 0x0Eu;
    return r7;
}

/* 9. 0x08001350 / 0x0800136A: SoulPool (gated by NGPLUS_POOL_SOUL_FLAG: RS=0x18, BM=0x21) */
u32 RomNgPlusBackupSoulPool(u8 *ewram, u32 slAddr, u32 r7, u8 isBlueMoon) {
    u32 efBase = tk_ptr(ewram, slAddr, 0x48u);
    u16 flag = isBlueMoon ? 0x0021u : 0x0018u;
    if (ew_flag_test(ewram, efBase, flag) != 0u) {
        ew_copy(ewram, 0x020073A0u, r7, 0x30u);
        r7 += 0x30u;
    }
    return r7;
}

u32 RomNgPlusRestoreSoulPool(u8 *ewram, u32 slAddr, u32 r7, u8 isBlueMoon) {
    u32 efBase = tk_ptr(ewram, slAddr, 0x48u);
    u16 flag = isBlueMoon ? 0x0021u : 0x0018u;
    if (ew_flag_test(ewram, efBase, flag) != 0u) {
        ew_copy(ewram, r7, 0x020073A0u, 0x30u);
        r7 += 0x30u;
    }
    return r7;
}

/* 10. 0x0800138C / 0x0800139E: MysteryData ([sl+0x58], 0xDC0 B) */
u32 RomNgPlusBackupMysteryData(u8 *ewram, u32 slAddr, u32 r7) {
    ew_copy(ewram, tk_ptr(ewram, slAddr, 0x58u), r7, 0xDC0u);
    return r7 + 0xDC0u;
}

u32 RomNgPlusRestoreMysteryData(u8 *ewram, u32 slAddr, u32 r7) {
    ew_copy(ewram, r7, tk_ptr(ewram, slAddr, 0x58u), 0xDC0u);
    return r7 + 0xDC0u;
}

/* 11. 0x080013B4 / 0x080013EC: FoldersAndPack (4 blocks) */
u32 RomNgPlusBackupFoldersAndPack(u8 *ewram, u32 slAddr, u32 r7) {
    ew_copy(ewram, tk_ptr(ewram, slAddr, 0x4Cu), r7, 0x0B4u); r7 += 0x0B4u;
    ew_copy(ewram, tk_ptr(ewram, slAddr, 0x50u), r7, 0xF00u); r7 += 0xF00u;
    ew_copy(ewram, 0x020073D0u, r7, 0x002u);                  r7 += 0x002u;
    ew_copy(ewram, 0x02001E9Cu, r7, 0x004u);                  r7 += 0x004u;
    return r7;
}

u32 RomNgPlusRestoreFoldersAndPack(u8 *ewram, u32 slAddr, u32 r7) {
    ew_copy(ewram, r7, tk_ptr(ewram, slAddr, 0x4Cu), 0x0B4u); r7 += 0x0B4u;
    ew_copy(ewram, r7, tk_ptr(ewram, slAddr, 0x50u), 0xF00u); r7 += 0xF00u;
    ew_copy(ewram, r7, 0x020073D0u, 0x002u);                  r7 += 0x002u;
    ew_copy(ewram, r7, 0x02001E9Cu, 0x004u);                  r7 += 0x004u;
    return r7;
}

/* 12. 0x0800143C / 0x08001460: ItemsAndSubChips ([sl+0x48]+0x1A0 0x80B, [sl+0x74] 0x800B) */
u32 RomNgPlusBackupItemsAndSubChips(u8 *ewram, u32 slAddr, u32 r7) {
    ew_copy(ewram, tk_ptr(ewram, slAddr, 0x48u) + 0x1A0u, r7, 0x080u); r7 += 0x080u;
    ew_copy(ewram, tk_ptr(ewram, slAddr, 0x74u), r7, 0x800u);          r7 += 0x800u;
    return r7;
}

u32 RomNgPlusRestoreItemsAndSubChips(u8 *ewram, u32 slAddr, u32 r7) {
    ew_copy(ewram, r7, tk_ptr(ewram, slAddr, 0x48u) + 0x1A0u, 0x080u); r7 += 0x080u;
    ew_copy(ewram, r7, tk_ptr(ewram, slAddr, 0x74u), 0x800u);          r7 += 0x800u;
    return r7;
}

/* 13. 0x08001490 / 0x080014A6: KeyItems ([sl+0x48]+0, 0x20B) */
u32 RomNgPlusBackupKeyItems(u8 *ewram, u32 slAddr, u32 r7) {
    ew_copy(ewram, tk_ptr(ewram, slAddr, 0x48u), r7, 0x20u);
    return r7 + 0x20u;
}

u32 RomNgPlusRestoreKeyItems(u8 *ewram, u32 slAddr, u32 r7) {
    ew_copy(ewram, r7, tk_ptr(ewram, slAddr, 0x48u), 0x20u);
    return r7 + 0x20u;
}

/* 14. 0x080014C4 / 0x0800158C: ExtraSaveSlots (14 anti-cheat shadow + key blocks) */
u32 RomNgPlusBackupExtraSaveSlots(u8 *ewram, u32 slAddr, u32 r7) {
    ew_copy(ewram, 0x02000240u,                  r7, 0x190u); r7 += 0x190u;
    ew_copy(ewram, tk_ptr(ewram, slAddr, 0x80u), r7, 0x190u); r7 += 0x190u;
    ew_copy(ewram, 0x02000670u,                  r7, 0x200u); r7 += 0x200u;
    ew_copy(ewram, tk_ptr(ewram, slAddr, 0x84u), r7, 0x200u); r7 += 0x200u;
    ew_copy(ewram, 0x02000180u,                  r7, 0x004u); r7 += 0x004u;
    ew_copy(ewram, tk_ptr(ewram, slAddr, 0x8Cu), r7, 0x004u); r7 += 0x004u;
    ew_copy(ewram, 0x02001E94u,                  r7, 0x004u); r7 += 0x004u;
    ew_copy(ewram, tk_ptr(ewram, slAddr, 0x90u), r7, 0x004u); r7 += 0x004u;
    ew_copy(ewram, 0x020019A0u,                  r7, 0x200u); r7 += 0x200u;
    ew_copy(ewram, tk_ptr(ewram, slAddr, 0x88u), r7, 0x200u); r7 += 0x200u;
    ew_copy(ewram, 0x020003D0u,                  r7, 0x100u); r7 += 0x100u;
    ew_copy(ewram, tk_ptr(ewram, slAddr, 0x94u), r7, 0x100u); r7 += 0x100u;
    ew_copy(ewram, 0x02001BA0u,                  r7, 0x004u); r7 += 0x004u;
    ew_copy(ewram, tk_ptr(ewram, slAddr, 0x98u), r7, 0x004u); r7 += 0x004u;
    return r7;
}

u32 RomNgPlusRestoreExtraSaveSlots(u8 *ewram, u32 slAddr, u32 r7) {
    ew_copy(ewram, r7, 0x02000240u,                  0x190u); r7 += 0x190u;
    ew_copy(ewram, r7, tk_ptr(ewram, slAddr, 0x80u), 0x190u); r7 += 0x190u;
    ew_copy(ewram, r7, 0x02000670u,                  0x200u); r7 += 0x200u;
    ew_copy(ewram, r7, tk_ptr(ewram, slAddr, 0x84u), 0x200u); r7 += 0x200u;
    ew_copy(ewram, r7, 0x02000180u,                  0x004u); r7 += 0x004u;
    ew_copy(ewram, r7, tk_ptr(ewram, slAddr, 0x8Cu), 0x004u); r7 += 0x004u;
    ew_copy(ewram, r7, 0x02001E94u,                  0x004u); r7 += 0x004u;
    ew_copy(ewram, r7, tk_ptr(ewram, slAddr, 0x90u), 0x004u); r7 += 0x004u;
    ew_copy(ewram, r7, 0x020019A0u,                  0x200u); r7 += 0x200u;
    ew_copy(ewram, r7, tk_ptr(ewram, slAddr, 0x88u), 0x200u); r7 += 0x200u;
    ew_copy(ewram, r7, 0x020003D0u,                  0x100u); r7 += 0x100u;
    ew_copy(ewram, r7, tk_ptr(ewram, slAddr, 0x94u), 0x100u); r7 += 0x100u;
    ew_copy(ewram, r7, 0x02001BA0u,                  0x004u); r7 += 0x004u;
    ew_copy(ewram, r7, tk_ptr(ewram, slAddr, 0x98u), 0x004u); r7 += 0x004u;
    return r7;
}

/* 15. 0x08001680 / 0x080016F0: CoreStats (GameState [sl+0x40] 0x20B + Progress [sl+0x44] 0x28B + 0x20B) */
u32 RomNgPlusBackupCoreStats(u8 *ewram, u32 slAddr, u32 r7) {
    u32 gs = tk_ptr(ewram, slAddr, 0x40u);
    u32 pr = tk_ptr(ewram, slAddr, 0x44u);
    if (!ewram || !ew_ok(gs, 0x7Cu, 4u) || !ew_ok(pr, 0x90u, 4u) || !ew_ok(r7, 0x68u, 4u)) {
        return r7;
    }
    ew_w32(ewram, r7 + 0x00u, ew_r32(ewram, gs + 0x74u));
    ew_w32(ewram, r7 + 0x04u, ew_r32(ewram, gs + 0x78u));
    ew_w32(ewram, r7 + 0x08u, ew_r16(ewram, gs + 0x22u));
    ew_w32(ewram, r7 + 0x0Cu, ew_r16(ewram, gs + 0x20u));
    ew_w32(ewram, r7 + 0x10u, ew_r8(ewram, gs + 0x02u));
    ew_w8(ewram,  r7 + 0x14u, ew_r8(ewram, gs + 0x1Cu));
    ew_w8(ewram,  r7 + 0x15u, ew_r8(ewram, gs + 0x1Du));
    ew_w8(ewram,  r7 + 0x16u, ew_r8(ewram, gs + 0x1Eu));
    ew_w8(ewram,  r7 + 0x17u, ew_r8(ewram, gs + 0x1Fu));
    ew_w32(ewram, r7 + 0x18u, ew_r8(ewram, gs + 0x18u));
    ew_w32(ewram, r7 + 0x1Cu, ew_r8(ewram, gs + 0x14u));
    r7 += 0x20u;

    ew_w32(ewram, r7 + 0x00u, ew_r32(ewram, pr + 0x2Cu));
    ew_w32(ewram, r7 + 0x04u, ew_r16(ewram, pr + 0x1Cu));
    ew_w32(ewram, r7 + 0x08u, ew_r16(ewram, pr + 0x1Eu));
    ew_w32(ewram, r7 + 0x0Cu, ew_r16(ewram, pr + 0x20u));
    ew_w32(ewram, r7 + 0x10u, ew_r16(ewram, pr + 0x22u));
    ew_w32(ewram, r7 + 0x14u, ew_r16(ewram, pr + 0x24u));
    ew_w32(ewram, r7 + 0x18u, ew_r8(ewram,  pr + 0x0Du));
    ew_w32(ewram, r7 + 0x1Cu, ew_r16(ewram, pr + 0x16u));
    ew_w32(ewram, r7 + 0x20u, ew_r16(ewram, pr + 0x14u));
    ew_w32(ewram, r7 + 0x24u, ew_r8(ewram,  pr + 0x06u));
    r7 += 0x28u;

    ew_copy(ewram, pr + 0x70u, r7, 0x20u);
    r7 += 0x20u;
    return r7;
}

u32 RomNgPlusRestoreCoreStats(u8 *ewram, u32 slAddr, u32 r7) {
    u32 gs = tk_ptr(ewram, slAddr, 0x40u);
    u32 pr = tk_ptr(ewram, slAddr, 0x44u);
    if (!ewram || !ew_ok(gs, 0x7Cu, 4u) || !ew_ok(pr, 0x90u, 4u) || !ew_ok(r7, 0x68u, 4u)) {
        return r7;
    }
    ew_w32(ewram, gs + 0x74u, ew_r32(ewram, r7 + 0x00u));
    ew_w32(ewram, gs + 0x78u, ew_r32(ewram, r7 + 0x04u));
    ew_w16(ewram, gs + 0x22u, ew_r32(ewram, r7 + 0x08u));
    ew_w16(ewram, gs + 0x20u, ew_r32(ewram, r7 + 0x0Cu));
    ew_w8(ewram,  gs + 0x02u, ew_r32(ewram, r7 + 0x10u));
    ew_w8(ewram,  gs + 0x1Cu, ew_r8(ewram,  r7 + 0x14u));
    ew_w8(ewram,  gs + 0x1Du, ew_r8(ewram,  r7 + 0x15u));
    ew_w8(ewram,  gs + 0x1Eu, ew_r8(ewram,  r7 + 0x16u));
    ew_w8(ewram,  gs + 0x1Fu, ew_r8(ewram,  r7 + 0x17u));
    ew_w8(ewram,  gs + 0x18u, ew_r32(ewram, r7 + 0x18u));
    ew_w8(ewram,  gs + 0x14u, ew_r32(ewram, r7 + 0x1Cu));
    r7 += 0x20u;

    ew_w32(ewram, pr + 0x2Cu, ew_r32(ewram, r7 + 0x00u));
    ew_w16(ewram, pr + 0x1Cu, ew_r32(ewram, r7 + 0x04u));
    ew_w16(ewram, pr + 0x1Eu, ew_r32(ewram, r7 + 0x08u));
    ew_w16(ewram, pr + 0x20u, ew_r32(ewram, r7 + 0x0Cu));
    ew_w16(ewram, pr + 0x22u, ew_r32(ewram, r7 + 0x10u));
    ew_w16(ewram, pr + 0x24u, ew_r32(ewram, r7 + 0x14u));
    ew_w8(ewram,  pr + 0x0Du, ew_r32(ewram, r7 + 0x18u));
    ew_w16(ewram, pr + 0x16u, ew_r32(ewram, r7 + 0x1Cu));
    ew_w16(ewram, pr + 0x14u, ew_r32(ewram, r7 + 0x20u));
    ew_w8(ewram,  pr + 0x06u, ew_r32(ewram, r7 + 0x24u));
    r7 += 0x28u;

    ew_copy(ewram, r7, pr + 0x70u, 0x20u);
    r7 += 0x20u;
    return r7;
}
