/*
 * core_oam_rom.c — ROM-traced SpriteObj (0x38B) & 8-slot SpriteCache (0x0200F720)
 *
 * Directly translated from MMBN4 US (RS/BM) code_00.s:
 *   0x080028C4  SpriteObj_InitFromData
 *   0x08002A18  SpriteCache_Init
 *   0x08002ACA  BN4_SPRITE_CACHED (SpriteCache_Lookup)
 *   0x08002DEC..0x0800309C  SpriteObj_* accessors (palette, anim, bank, priority,
 *               pause/resume, screen pos, flash color, mosaic, flip, sub-OAM mask)
 */

#include <string.h>
#include "core_ewram_rom.h"

/* 0x080028C4: SpriteObj_InitFromData
 * Clears only the fields the asm stores: animDelay/animStatus (+1/+2, the
 * sub-struct offset lives in +2's high nibble), vramTile, the screen position,
 * curFrameTiles and frameMeta[0] keep their values. */
void RomSpriteObjInit(struct RomSpriteObj *sp, const u8 *archiveBase) {
    if (!sp) {
        return;
    }
    sp->spriteData       = archiveBase ? (archiveBase + 4) : NULL;
    sp->flags            = 0u;
    sp->animIndex        = 0u;
    sp->frameMeta[1]     = 0u;
    sp->paletteIndex     = 0u;
    sp->pad0A            = 0u;
    sp->flashColor       = 0u;
    sp->subOamMask       = 0u;
    sp->attr0Lo          = 0u;
    sp->attr0Hi          = 0u;
    sp->attr1Lo          = 0u;
    sp->attr1Hi          = 0u;
    sp->attr2Lo          = 0u;
    sp->pad05            = 0u;
    sp->field30          = 0u;
    sp->customPalettePtr = NULL;
    sp->lastTileOffset   = -1;
    sp->attr2Hi          = 8u; /* default priority 2 (bits 2..3 = 2 << 2) */
    sp->flags16          = 8u;
}

/* 0x08002DEC / 0x08002DF8: palette index */
void RomSpriteObjSetPaletteIndex(struct RomSpriteObj *sp, u8 palIdx) {
    if (sp) {
        sp->paletteIndex = palIdx;
    }
}

u8 RomSpriteObjGetPaletteIndex(const struct RomSpriteObj *sp) {
    return sp ? sp->paletteIndex : 0u;
}

/* 0x08002E04: anim index */
void RomSpriteObjSetAnimIndex(struct RomSpriteObj *sp, u8 animIdx) {
    if (sp) {
        sp->animIndex = animIdx;
    }
}

/* 0x08002E1C / 0x08002E20 / 0x08002E34 / 0x08002E44 / 0x0800309C: OAM Attr2 palette bank.
 * Matches asm unmasked OR: SetPaletteBankIdx (0x0800309C) shifts r0 << 4 unmasked;
 * SetPaletteBankRaw (0x08002E20) ORs raw r1 unmasked. */
void RomSpriteObjSetPaletteBank(struct RomSpriteObj *sp, u8 bank0to15) {
    if (!sp) {
        return;
    }
    sp->attr2Hi = (u8)((sp->attr2Hi & 0x0Fu) | (u8)(bank0to15 << 4));
}

void RomSpriteObjSetPaletteBankRaw(struct RomSpriteObj *sp, u8 rawBits) {
    if (!sp) {
        return;
    }
    sp->attr2Hi = (u8)((sp->attr2Hi & 0x0Fu) | rawBits);
}

u8 RomSpriteObjGetPaletteBank(const struct RomSpriteObj *sp) {
    return sp ? (u8)(sp->attr2Hi & 0xF0u) : 0u;
}

void RomSpriteObjClearPaletteBank(struct RomSpriteObj *sp) {
    if (sp) {
        sp->attr2Hi = (u8)(sp->attr2Hi & 0x0Fu);
    }
}

/* 0x08002E56: SpriteObj_GetAnimFrameStatus */
u8 RomSpriteObjGetAnimFrameStatus(const struct RomSpriteObj *sp) {
    if (!sp) {
        return 0u;
    }
    if (sp->animDelay != 0u) {
        return (u8)(sp->animStatus & (u8)(~0xC0u));
    }
    return sp->animStatus;
}

/* 0x08002E80: SpriteObj_SetPriority (matches asm unmasked OR of r0 << 2) */
void RomSpriteObjSetPriority(struct RomSpriteObj *sp, u8 prio0to3) {
    if (!sp) {
        return;
    }
    sp->attr2Hi = (u8)((sp->attr2Hi & (u8)(~0x0Cu)) | (u8)(prio0to3 << 2));
}

/* 0x08002E96 / 0x08002EAC: pause/resume animation */
void RomSpriteObjPauseAnim(struct RomSpriteObj *sp) {
    if (sp) {
        sp->flags = (u8)((sp->flags | 0x01u) & (u8)(~0x04u));
    }
}

void RomSpriteObjResumeAnim(struct RomSpriteObj *sp) {
    if (sp) {
        sp->flags = (u8)(sp->flags & (u8)(~0x05u));
    }
}

/* 0x08002F22 / 0x08002F2E / 0x08002F3A: flash color */
void RomSpriteObjSetFlashColor(struct RomSpriteObj *sp, u16 rgb555) {
    if (sp) {
        sp->flashColor = rgb555;
    }
}

u16 RomSpriteObjGetFlashColor(const struct RomSpriteObj *sp) {
    return sp ? sp->flashColor : 0u;
}

/* 0x08002F54 / 0x08002F7E: OAM mosaic bit (0x10 in attr0Hi) */
void RomSpriteObjSetMosaic(struct RomSpriteObj *sp, u8 enable) {
    if (!sp) {
        return;
    }
    if (enable) {
        sp->attr0Hi = (u8)(sp->attr0Hi | 0x10u);
    } else {
        sp->attr0Hi = (u8)(sp->attr0Hi & (u8)(~0x10u));
    }
}

/* 0x08002F54: SpriteObj_EnableMosaic (0x08002F48 SetMosaicHV passes h | v << 4
 * and attrBits 0x10). With size or attrBits 0 it is DisableMosaic. Otherwise it
 * ORs attrBits into attr0Hi and puts size in the high byte of the mosaic
 * register shadow (`[sl+8]+2`, BG size in the low byte). */
void RomSpriteObjEnableMosaic(struct RomSpriteObj *sp, u16 *mosaicReg, u32 size, u32 attrBits) {
    if (!sp) {
        return;
    }
    if (attrBits == 0u || size == 0u) {
        RomSpriteObjSetMosaic(sp, 0u);
        return;
    }
    sp->attr0Hi = (u8)(sp->attr0Hi | attrBits);
    if (mosaicReg) {
        *mosaicReg = (u16)((*mosaicReg & 0x00FFu) | (size << 8));
    }
}

/* 0x08002F90: SpriteObj_GetMosaic: the sprite size (high byte of the register
 * shadow); *enabledOut = attr0Hi & 0x10 */
u8 RomSpriteObjGetMosaic(const struct RomSpriteObj *sp, const u16 *mosaicReg, u8 *enabledOut) {
    if (enabledOut) {
        *enabledOut = sp ? (u8)(sp->attr0Hi & 0x10u) : 0u;
    }
    return mosaicReg ? (u8)(*mosaicReg >> 8) : 0u;
}

/* 0x08002FAE / 0x08002FD0: 2-bit H/V flip (bits 4..5 of attr1Hi & flags16).
 * Matches asm (code_00.s:6472-6480): attr1Hi gets unmasked (flip << 4), then
 * r2 &= 0x30 before ORing into flags16 (+0x16). */
void RomSpriteObjSetFlip(struct RomSpriteObj *sp, u8 flip2bit) {
    u8 bits;

    if (!sp) {
        return;
    }
    bits = (u8)(flip2bit << 4);
    sp->attr1Hi = (u8)((sp->attr1Hi & (u8)(~0x30u)) | bits);
    sp->flags16 = (u16)((sp->flags16 & (u16)(~0x30u)) | (u16)(bits & 0x30u));
}

u8 RomSpriteObjGetFlip(const struct RomSpriteObj *sp) {
    return sp ? (u8)((sp->flags16 & 0x30u) >> 4) : 0u;
}

/* 0x08002FF8 / 0x08003010 / 0x08003026: sub-OAM visibility mask */
void RomSpriteObjSetSubOamBit(struct RomSpriteObj *sp, u32 bitIndex) {
    if (sp && bitIndex < 32u) {
        sp->subOamMask |= (0x80000000u >> bitIndex);
    }
}

void RomSpriteObjClearSubOamBit(struct RomSpriteObj *sp, u32 bitIndex) {
    if (sp && bitIndex < 32u) {
        sp->subOamMask &= ~(0x80000000u >> bitIndex);
    }
}

/* 0x08002A18: SpriteCache_Init (8 slots at 0x0200F720) */
void RomSpriteCacheInit(struct RomSpriteCache *cache) {
    u32 i;

    if (!cache) {
        return;
    }
    cache->count = 0u;
    for (i = 0u; i < 8u; ++i) {
        cache->keys[i] = 0x7FFFu;
        cache->ptrs[i] = NULL;
    }
}

/* Insert an entry into the 8-slot sprite cache (key = (listOff << 8) | spriteNum). */
u32 RomSpriteCacheInsert(struct RomSpriteCache *cache, u16 key, const void *dataPtr) {
    u32 idx;

    if (!cache || cache->count >= 8u) {
        return 0u;
    }
    idx = cache->count;
    cache->keys[idx] = key;
    cache->ptrs[idx] = dataPtr;
    cache->count = (u8)(idx + 1u);
    return 1u;
}

/* 0x08002ACA: BN4_SPRITE_CACHED (linear scan of 8 keys) */
const void *RomSpriteCacheLookup(const struct RomSpriteCache *cache, u16 key) {
    u32 i;

    if (!cache) {
        return NULL;
    }
    for (i = 0u; i < 8u; ++i) {
        if (cache->keys[i] == key) {
            return cache->ptrs[i];
        }
    }
    return NULL;
}

/* 0x08002E10 (RS == BM, cprep11 C3): SpriteObj_SetAnimIndex_Alt (pure EWRAM leaf) */
void RomGbaSpriteObjSetAnimIndexAlt(u8 *ewram, u32 objAddr, u8 animIdx) {
    u32 sprOff;
    if (!ewram || !ew_ok(objAddr + 2u, 1u, 1u)) {
        return;
    }
    sprOff = (u32)ew_r8(ewram, objAddr + 2u) & 0xF0u;
    if (ew_ok(objAddr + sprOff, 1u, 1u)) {
        ew_w8(ewram, objAddr + sprOff, animIdx);
    }
}

/* ============================================================================
 * cprep16 Part C: NPC op 0x03 & 0x21 callees (all 4 are EWRAM + bus only;
 *                 ZERO VRAM, OAM, or I/O writes!)
 *   - 0x08002FE2 (RS == BM): SpriteObj_SetFlag3Bit2   -> RomGbaSpriteObjSetFlag3Bit2
 *   - 0x0800283C / 0x0800284E (RS == BM, IWRAM 0x0300632D / ROM 0x0821322C):
 *       IwramSpriteCall_632C_Obj / IwramSpriteCall_632C -> RomGbaIwramSpriteInitFrame[Obj]
 *   - 0x0800287C / 0x080028C4 (RS == BM):
 *       BN4_SPRITE_LOAD / SpriteObj_InitFromData -> RomGbaSpriteLoad / RomGbaSpriteObjInitFromData
 *       (calls RomGbaSpriteCacheLookup in core_sprite_cache_rom.c!)
 *   - 0x0800427A / 0x08002DBE / 0x08025CC6 (BM +4 for 0x08025CC6):
 *       ObjectKind2_Delete / SpriteObj_FreeAffine / OamAffinePoolFree
 * ============================================================================ */

static u32 oam_bus_ldr32_rot(RomGbaBusRead32Fn read32, u32 addr, void *ctx) {
    u32 word = read32(addr & ~3u, ctx);
    u32 rot = (addr & 3u) * 8u;
    return rot ? ((word >> rot) | (word << (32u - rot))) : word;
}

/* 0x08002FE2 (RS == BM): SpriteObj_SetFlag3Bit2 — sp[3] = (sp[3] | 4) & ~1 */
void RomGbaSpriteObjSetFlag3Bit2(u8 *ewram, u32 objAddr) {
    u32 sp;
    if (!ewram || !ew_ok(objAddr + 2u, 1u, 1u)) {
        return;
    }
    sp = objAddr + ((u32)ew_r8(ewram, objAddr + 2u) & 0xF0u);
    if (ew_ok(sp + 3u, 1u, 1u)) {
        ew_w8(ewram, sp + 3u, (u32)((ew_r8(ewram, sp + 3u) | 4u) & ~1u));
    }
}

/* 0x0800284E (RS == BM) -> IWRAM 0x0300632D (Thumb, ROM 0x0821322C, 37 insns):
 * Initializes sprite animation frame pointers [sp+0x1C], [sp+0x20], [sp+1], [sp+2]
 * from sprite archive at [sp+0x18]. Pure EWRAM + bus reads; ZERO VRAM/OAM/I/O writes. */
void RomGbaIwramSpriteInitFrame(u8 *ewram, u32 spAddr,
                                RomGbaBusRead8Fn busRead8,
                                RomGbaBusRead32Fn busRead32,
                                void *ctx) {
    u8 flags3, anim;
    u32 arch, r3, r1;
    if (!ewram || !busRead8 || !busRead32 || !ew_ok(spAddr, 0x24u, 4u)) {
        return;
    }
    flags3 = (u8)ew_r8(ewram, spAddr + 3u);
    anim   = (u8)ew_r8(ewram, spAddr + 0u);
    arch   = ew_r32(ewram, spAddr + 0x18u);
    if ((flags3 & 0x80u) == 0u) {
        r3 = oam_bus_ldr32_rot(busRead32, arch, ctx) + arch;
        ew_w32(ewram, spAddr + 0x1Cu, r3);
        r1 = arch + oam_bus_ldr32_rot(busRead32, r3 + 8u, ctx);
        r1 = r1 + oam_bus_ldr32_rot(busRead32, r1 + ((u32)anim << 2), ctx);
        ew_w32(ewram, spAddr + 0x20u, r1);
        ew_w8(ewram, spAddr + 1u, busRead8(r1 + 1u, ctx));
        ew_w8(ewram, spAddr + 2u, busRead8(r1 + 2u, ctx));
    } else {
        r3 = oam_bus_ldr32_rot(busRead32, arch + ((u32)anim << 2), ctx) + arch;
        ew_w32(ewram, spAddr + 0x1Cu, r3);
        r1 = arch + oam_bus_ldr32_rot(busRead32, r3 + 8u, ctx);
        r1 = r1 + oam_bus_ldr32_rot(busRead32, r1, ctx);
        ew_w32(ewram, spAddr + 0x20u, r1);
        ew_w8(ewram, spAddr + 1u, busRead8(r3 + 0x10u, ctx));
        ew_w8(ewram, spAddr + 2u, busRead8(r3 + 0x12u, ctx));
    }
}

/* 0x0800283C (RS == BM): IwramSpriteCall_632C_Obj */
void RomGbaIwramSpriteInitFrameObj(u8 *ewram, u32 objAddr,
                                   RomGbaBusRead8Fn busRead8,
                                   RomGbaBusRead32Fn busRead32,
                                   void *ctx) {
    u32 sp;
    if (!ewram || !ew_ok(objAddr + 2u, 1u, 1u)) {
        return;
    }
    sp = objAddr + ((u32)ew_r8(ewram, objAddr + 2u) & 0xF0u);
    RomGbaIwramSpriteInitFrame(ewram, sp, busRead8, busRead32, ctx);
}

/* 0x080028C4 (RS == BM): SpriteObj_InitFromData (pure EWRAM leaf) */
void RomGbaSpriteObjInitFromData(u8 *ewram, u32 spAddr, u32 dataPtr) {
    if (!ewram || !ew_ok(spAddr, 0x38u, 4u)) {
        return;
    }
    ew_w32(ewram, spAddr + 0x18u, dataPtr + 4u);
    ew_w8(ewram,  spAddr + 0x03u, 0u);
    ew_w8(ewram,  spAddr + 0x00u, 0u);
    ew_w32(ewram, spAddr + 0x24u, 0u);
    ew_w8(ewram,  spAddr + 0x04u, 0u);
    ew_w16(ewram, spAddr + 0x0Au, 0u);
    ew_w16(ewram, spAddr + 0x06u, 0u);
    ew_w32(ewram, spAddr + 0x2Cu, 0u);
    ew_w16(ewram, spAddr + 0x10u, 0u);
    ew_w16(ewram, spAddr + 0x12u, 0u);
    ew_w8(ewram,  spAddr + 0x14u, 0u);
    ew_w8(ewram,  spAddr + 0x05u, 0u);
    ew_w32(ewram, spAddr + 0x30u, 0u);
    ew_w32(ewram, spAddr + 0x34u, 0u);
    ew_w32(ewram, spAddr + 0x28u, 0xFFFFFFFFu);
    ew_w8(ewram,  spAddr + 0x15u, 8u);
    ew_w16(ewram, spAddr + 0x16u, 8u);
}

/* 0x0800287C (RS == BM): BN4_SPRITE_LOAD
 * Calls RomGbaSpriteCacheLookup (0x08002ACA, in core_sprite_cache_rom.c) first;
 * on miss, reads spriteListsTableAddr[listOff][spriteIdx] (fallbackCompressedPtr if bit 31 set),
 * then calls RomGbaSpriteObjInitFromData (0x080028C4) and writes sp[3] = flags0. */
void RomGbaSpriteLoad(u8 *ewram, u32 objAddr, u8 flags0,
                      u32 listOff, u32 spriteIdx,
                      u32 spriteListsTableAddr, u32 fallbackCompressedPtr,
                      RomGbaBusRead32Fn busRead32, void *ctx) {
    u32 sp;
    u32 key;
    u32 dataPtr = 0u;
    if (!ewram || !ew_ok(objAddr, 4u, 1u)) {
        return;
    }
    ew_w8(ewram, objAddr, (u32)(ew_r8(ewram, objAddr) & ~8u));
    sp = objAddr + ((u32)ew_r8(ewram, objAddr + 2u) & 0xF0u);
    key = ((listOff << 8) | spriteIdx) & 0xFFFFu;
    RomGbaSpriteCacheLookup(ewram, 0x0200F720u, key, &dataPtr, NULL);
    if (dataPtr == 0u) {
        if (!busRead32) {
            return;
        }
        {
            u32 subTable = oam_bus_ldr32_rot(busRead32, spriteListsTableAddr + listOff, ctx);
            u32 entry = oam_bus_ldr32_rot(busRead32, subTable + (spriteIdx << 2), ctx);
            dataPtr = ((s32)entry < 0) ? fallbackCompressedPtr : entry;
        }
    }
    RomGbaSpriteObjInitFromData(ewram, sp, dataPtr);
    if (ew_ok(sp + 3u, 1u, 1u)) {
        ew_w8(ewram, sp + 3u, flags0);
    }
}

/* 0x08025CC6 (BM 0x08025CCA): OamAffinePoolFree — clears bit (0x80000000 >> slot) in [0x0200A42C] */
void RomGbaOamAffinePoolFree(u8 *ewram, u32 slot) {
    if (!ewram || !ew_ok(0x0200A42Cu, 4u, 4u)) {
        return;
    }
    if (slot < 32u) {
        ew_w32(ewram, 0x0200A42Cu, ew_r32(ewram, 0x0200A42Cu) & ~(0x80000000u >> slot));
    }
}

/* 0x08002DBE (RS == BM): SpriteObj_FreeAffine (pure EWRAM leaf via 0x08025CC6) */
void RomGbaSpriteObjFreeAffine(u8 *ewram, u32 objAddr) {
    u32 sp;
    u8 b11, b13;
    if (!ewram || !ew_ok(objAddr + 2u, 1u, 1u)) {
        return;
    }
    sp = objAddr + ((u32)ew_r8(ewram, objAddr + 2u) & 0xF0u);
    if (!ew_ok(sp, 0x14u, 1u)) {
        return;
    }
    b11 = (u8)ew_r8(ewram, sp + 0x11u);
    if ((b11 & 3u) == 0u) {
        return;
    }
    ew_w8(ewram, sp + 0x11u, (u32)(b11 & ~3u));
    b13 = (u8)ew_r8(ewram, sp + 0x13u);
    ew_w8(ewram, sp + 0x13u, (u32)(b13 & ~0x3Eu));
    RomGbaOamAffinePoolFree(ewram, (u32)((b13 & 0x3Eu) >> 1));
}

/* 0x0800427A (RS == BM): ObjectKind2_Delete — clears alloc bit in [0x020015D0], [obj]=0, frees affine */
void RomGbaObjectKind2Delete(u8 *ewram, u32 objAddr) {
    u32 slot;
    if (!ewram || !ew_ok(objAddr, 4u, 1u) || !ew_ok(0x020015D0u, 4u, 4u)) {
        return;
    }
    slot = ew_r8(ewram, objAddr + 3u);
    if (slot < 32u) {
        ew_w32(ewram, 0x020015D0u, ew_r32(ewram, 0x020015D0u) & ~(0x80000000u >> slot));
    }
    ew_w8(ewram, objAddr, 0u);
    RomGbaSpriteObjFreeAffine(ewram, objAddr);
}
