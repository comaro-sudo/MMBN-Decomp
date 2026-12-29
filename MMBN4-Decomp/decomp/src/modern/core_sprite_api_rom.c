/*
 * core_sprite_api_rom.c -- ROM-traced sprite-object API + ObjKind0/2_Delete
 *                          in callback form (cprep73).
 *
 * 32 functions (+ 2 _Raw entries: 0x08002C9E, 0x08002D8C):
 *   0x080027B8 (RS == BM) ObjInitAll                  -> RomGbaObjInitAllCb
 *   0x080027FC (RS == BM) FlushObjPaletteToHw         -> RomGbaFlushObjPaletteCb
 *   0x08002814 (RS == BM) LoadDefaultObjPalette       -> RomGbaLoadDefaultObjPaletteCb
 *   0x08002908 (RS == BM) BN4_MENU_SPRITE_SET         -> RomGbaMenuSpriteSetCb
 *   0x0800290C (RS == BM) MenuSprite_SetNoFlag        -> RomGbaMenuSpriteSetNoFlagCb
 *   0x08002934 (RS == BM) MenuSprite_SetMugshot       -> RomGbaMenuSpriteSetMugshotCb
 *   0x0800294C (RS == BM)                             -> RomGbaSpriteGlobalSet294C
 *   0x080029B0 (RS == BM)                             -> RomGbaSpriteGlobalClear29B0
 *   0x08002A04 (RS == BM)                             -> RomGbaSpriteGlobalRead2A04
 *   0x0800295C (RS == BM) SpriteCopyPaletteToShadow   -> RomGbaSpriteCopyPaletteCb
 *   0x080029B8 (RS == BM) SpriteObj_QueueTileUpload   -> RomGbaSpriteQueueTileUploadCb
 *   0x080029E0 (RS == BM) Oam_ResetObjects            -> RomGbaOamResetObjectsCb
 *   0x08002C90 (RS == BM) SpriteObj_SetAffineParams   -> RomGbaSpriteSetAffineParamsCb
 *   0x08002C9E (RS == BM) SpriteObj_SetAffineParams_Raw -> RomGbaSpriteSetAffineParamsRawCb
 *   0x08002CBE (RS == BM) SpriteObj_SetMode2Bits      -> RomGbaSpriteSetMode2Bits
 *   0x08002CD4 (RS == BM) SpriteObj_ClearModeBits     -> RomGbaSpriteClearModeBits
 *   0x08002D4C (RS == BM) SpriteObj_GetBlendState     -> RomGbaSpriteGetBlendState
 *   0x08002D62 (RS == BM) SpriteObj_IsSemiTransparent -> RomGbaSpriteIsSemiTransparent
 *   0x08002D80 (RS == BM) SpriteObj_AllocAffine       -> RomGbaSpriteAllocAffineCb
 *   0x08002D8C (RS == BM) SpriteObj_AllocAffine_Raw   -> RomGbaSpriteAllocAffineRawCb
 *   0x08025CA4 (BM 0x08025CA8)                        -> RomGbaOamAffinePoolAlloc
 *   0x08025CD6 (BM 0x08025CDA)                        -> RomGbaOamAffineSetMatrixCb
 *   0x08002E70 (RS == BM) SpriteObj_IsFlagBit3Set     -> RomGbaSpriteIsFlag3Bit3
 *   0x08002EC2 (RS == BM) SpriteObj_GetFrameTileCount -> RomGbaSpriteFrameTileCount
 *   0x08002ED0 (RS == BM) SpriteObj_GetScreenPos      -> RomGbaSpriteGetScreenPos
 *   0x08002EFE (RS == BM) SpriteObj_SetFlag16Bit1     -> RomGbaSpriteSetFlag16Bit1
 *   0x08002F10 (RS == BM) SpriteObj_ClearFlag16Bit1   -> RomGbaSpriteClearFlag16Bit1
 *   0x08003004 (RS == BM) SpriteObj_GetSubOamMask     -> RomGbaSpriteGetSubOamMask
 *   0x0800303E (RS == BM) SpriteObj_SetField30        -> RomGbaSpriteSetField30
 *   0x0800304C (RS == BM) SpriteObj_SetCustomPalettePtr -> RomGbaSpriteSetPalettePtr
 *   0x0800306A (RS == BM) SpriteObj_ClearFlag3Bit5    -> RomGbaSpriteClearFlag3Bit5
 *   0x0800307C (RS == BM) SpriteObj_SetFlag16Bits23   -> RomGbaSpriteSetFlag16Bits23
 *   0x0800390E (RS == BM) ObjectKind0_Delete          -> RomGbaObjKind0DeleteCb
 *   0x0800427A (RS == BM) ObjectKind2_Delete          -> RomGbaObjKind2DeleteCb
 */

#include "modern_api.h"

#define SA_EWRAM_BASE 0x02000000u
#define SA_EWRAM_SIZE 0x00040000u
#define SA_ROM_BASE   0x08000000u

static int sa_ew_ok(u32 addr, u32 n) {
    if (addr < SA_EWRAM_BASE) return 0;
    {
        u32 off = addr - SA_EWRAM_BASE;
        return (off <= SA_EWRAM_SIZE && n <= SA_EWRAM_SIZE - off);
    }
}

static u8 sa_rd8(const u8 *ewram, u32 addr) {
    if (!ewram || !sa_ew_ok(addr, 1u)) return 0u;
    return ewram[addr - SA_EWRAM_BASE];
}

static u16 sa_rd16(const u8 *ewram, u32 addr) {
    u32 o;
    if (!ewram || !sa_ew_ok(addr, 2u)) return 0u;
    o = addr - SA_EWRAM_BASE;
    return (u16)((u16)ewram[o] | ((u16)ewram[o + 1u] << 8));
}

static u32 sa_rd32(const u8 *ewram, u32 addr) {
    u32 o;
    if (!ewram || !sa_ew_ok(addr, 4u)) return 0u;
    o = addr - SA_EWRAM_BASE;
    return (u32)ewram[o] | ((u32)ewram[o + 1u] << 8) |
           ((u32)ewram[o + 2u] << 16) | ((u32)ewram[o + 3u] << 24);
}

static void sa_wr8(u8 *ewram, u32 addr, u8 v) {
    if (!ewram || !sa_ew_ok(addr, 1u)) return;
    ewram[addr - SA_EWRAM_BASE] = v;
}

static void sa_wr16(u8 *ewram, u32 addr, u16 v) {
    u32 o;
    if (!ewram || !sa_ew_ok(addr, 2u)) return;
    o = addr - SA_EWRAM_BASE;
    ewram[o]      = (u8)(v & 0xFFu);
    ewram[o + 1u] = (u8)((v >> 8) & 0xFFu);
}

static void sa_wr32(u8 *ewram, u32 addr, u32 v) {
    u32 o;
    if (!ewram || !sa_ew_ok(addr, 4u)) return;
    o = addr - SA_EWRAM_BASE;
    ewram[o]      = (u8)(v & 0xFFu);
    ewram[o + 1u] = (u8)((v >> 8) & 0xFFu);
    ewram[o + 2u] = (u8)((v >> 16) & 0xFFu);
    ewram[o + 3u] = (u8)((v >> 24) & 0xFFu);
}

static s16 sa_rom_rd16s(const u8 *rom, u32 romSize, u32 addr) {
    if (!rom || addr < SA_ROM_BASE) return 0;
    {
        u32 off = addr - SA_ROM_BASE;
        if (off > romSize || romSize - off < 2u) return 0;
        return (s16)((u16)rom[off] | ((u16)rom[off + 1u] << 8));
    }
}

static u32 sa_rom_or_ew_rd32(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr) {
    if (addr >= SA_ROM_BASE && rom) {
        u32 off = addr - SA_ROM_BASE;
        if (off <= romSize && romSize - off >= 4u) {
            return (u32)rom[off] | ((u32)rom[off + 1u] << 8) |
                   ((u32)rom[off + 2u] << 16) | ((u32)rom[off + 3u] << 24);
        }
        return 0u;
    }
    return sa_rd32(ewram, addr);
}

static u32 sa_sp_addr(const u8 *ewram, u32 objAddr) {
    u32 off = (u32)sa_rd8(ewram, objAddr + 2u) & 0xF0u;
    return objAddr + off;
}

/* 0x080027B8 (RS == BM): ObjInitAll */
void RomGbaObjInitAllCb(const struct RomGbaObjInitAllCalls *calls, void *ctx) {
    if (!calls) return;
    if (calls->zeroFillByEightWords) {
        calls->zeroFillByEightWords(ctx, 0x07000000u, 0x0400u);
        calls->zeroFillByEightWords(ctx, 0x06010000u, 0x8000u);
    }
    if (calls->loadDefaultObjPalette) calls->loadDefaultObjPalette(ctx);
    if (calls->init34A8) calls->init34A8(ctx);
    if (calls->init34D0) calls->init34D0(ctx);
    if (calls->init34DA) calls->init34DA(ctx);
    if (calls->oamResetObjects) calls->oamResetObjects(ctx);
    if (calls->zeroFillByByte) calls->zeroFillByByte(ctx, 0x02010BA0u, 7u);
}

/* 0x080027FC (RS == BM): FlushObjPaletteToHw */
void RomGbaFlushObjPaletteCb(void (*copyByEightWords)(void *ctx, u32 src, u32 dst, u32 size), void *ctx) {
    if (copyByEightWords) {
        copyByEightWords(ctx, 0x03002840u, 0x05000200u, 0x200u);
    }
}

/* 0x08002814 (RS == BM): LoadDefaultObjPalette */
void RomGbaLoadDefaultObjPaletteCb(void (*copyByEightWords)(void *ctx, u32 src, u32 dst, u32 size), void *ctx) {
    if (copyByEightWords) {
        copyByEightWords(ctx, 0x08002778u, 0x03002820u, 0x20u);
    }
}

/* Shared body for 0x08002908 (flag=0x80) and 0x0800290C (flag=0x00) */
static void sa_menu_sprite_set_common(u8 *ewram, const u8 *rom, u32 romSize,
                                      u32 objAddr, u32 id, u32 fallbackData, u8 flag3,
                                      u32 menuPtrTableAddr,
                                      void (*spriteObjInitFromData)(void *ctx, u32 spAddr, u32 dataPtr),
                                      void *ctx) {
    u32 spAddr = objAddr + 0x20u;
    u32 dataPtr = sa_rom_or_ew_rd32(ewram, rom, romSize, menuPtrTableAddr + (id << 2));
    if ((s32)dataPtr < 0) {
        dataPtr = fallbackData;
    }
    if (spriteObjInitFromData) {
        spriteObjInitFromData(ctx, spAddr, dataPtr);
    }
    sa_wr8(ewram, spAddr + 3u, flag3);
    sa_wr16(ewram, spAddr + 0x16u, 0x80u);
}

/* 0x08002908 (RS == BM): BN4_MENU_SPRITE_SET (flag3 = 0x80) */
void RomGbaMenuSpriteSetCb(u8 *ewram, const u8 *rom, u32 romSize,
                           u32 objAddr, u32 id, u32 fallbackData, u32 menuPtrTableAddr,
                           void (*spriteObjInitFromData)(void *ctx, u32 spAddr, u32 dataPtr),
                           void *ctx) {
    sa_menu_sprite_set_common(ewram, rom, romSize, objAddr, id, fallbackData, 0x80u,
                              menuPtrTableAddr, spriteObjInitFromData, ctx);
}

/* 0x0800290C (RS == BM): MenuSprite_SetNoFlag (flag3 = 0x00) */
void RomGbaMenuSpriteSetNoFlagCb(u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 objAddr, u32 id, u32 fallbackData, u32 menuPtrTableAddr,
                                 void (*spriteObjInitFromData)(void *ctx, u32 spAddr, u32 dataPtr),
                                 void *ctx) {
    sa_menu_sprite_set_common(ewram, rom, romSize, objAddr, id, fallbackData, 0x00u,
                              menuPtrTableAddr, spriteObjInitFromData, ctx);
}

/* 0x08002934 (RS == BM): MenuSprite_SetMugshot */
void RomGbaMenuSpriteSetMugshotCb(u8 *ewram, const u8 *rom, u32 romSize,
                                  u32 objAddr, u32 id, u32 mugshotTableAddr,
                                  void (*spriteObjInitFromData)(void *ctx, u32 spAddr, u32 dataPtr),
                                  void *ctx) {
    u32 spAddr = objAddr + 0x20u;
    u32 dataPtr = sa_rom_or_ew_rd32(ewram, rom, romSize, mugshotTableAddr + (id << 2));
    if (spriteObjInitFromData) {
        spriteObjInitFromData(ctx, spAddr, dataPtr);
    }
    sa_wr16(ewram, spAddr + 0x16u, 0x80u);
}

/* 0x0800294C (RS == BM): leaf, [0x02010B90] = 1 */
void RomGbaSpriteGlobalSet294C(u8 *ewram) {
    sa_wr32(ewram, 0x02010B90u, 1u);
}

/* 0x080029B0 (RS == BM): leaf, [0x02010B80] = 0 */
void RomGbaSpriteGlobalClear29B0(u8 *ewram) {
    sa_wr32(ewram, 0x02010B80u, 0u);
}

/* 0x08002A04 (RS == BM): leaf, [0x02010BA1 + idx] = (u8)[0x02010B80] */
void RomGbaSpriteGlobalRead2A04(u8 *ewram, u32 idx) {
    u32 v = sa_rd32(ewram, 0x02010B80u);
    sa_wr8(ewram, 0x02010BA1u + idx, (u8)(v & 0xFFu));
}

/* 0x0800295C (RS == BM): SpriteCopyPaletteToShadow */
void RomGbaSpriteCopyPaletteCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 spAddr,
                               const struct RomGbaSpriteCopyPalCalls *calls, void *ctx) {
    u32 src = sa_rd32(ewram, spAddr + 0x34u);
    u32 palIdx, dstIwram, off;
    u16 flash;

    if (src == 0u) {
        u32 frameHdr = sa_rd32(ewram, spAddr + 0x1Cu);
        src = sa_rom_or_ew_rd32(ewram, rom, romSize, frameHdr + 4u) + 4u + sa_rd32(ewram, spAddr + 0x18u);
    }
    palIdx = (u32)sa_rd8(ewram, spAddr + 4u) + (u32)sa_rd8(ewram, spAddr + 5u);
    src += (palIdx << 5);
    dstIwram = 0x03002640u + (((u32)sa_rd8(ewram, spAddr + 0x15u) >> 4) << 5);

    for (off = 0u; off < 0x20u; off += 4u) {
        u32 w = sa_rom_or_ew_rd32(ewram, rom, romSize, src + off);
        if (calls && calls->writeIwram32) {
            calls->writeIwram32(ctx, dstIwram + off, w);
        }
    }
    flash = sa_rd16(ewram, spAddr + 6u);
    if (flash != 0u && calls && calls->indirectBlend) {
        u32 color = (u32)(flash & 0x7FFFu);
        u32 mode = ((u32)flash >> 15) << 2;
        calls->indirectBlend(ctx, 0x03005AC9u, color, mode, 0x20u, dstIwram);
    }
}

/* 0x080029B8 (RS == BM): SpriteObj_QueueTileUpload */
void RomGbaSpriteQueueTileUploadCb(u8 *ewram, const u8 *rom, u32 romSize, u32 spAddr,
                                   void (*dmaQueuePushMode2)(void *ctx, u32 src, u32 dst, u32 size),
                                   void *ctx) {
    u32 prev = sa_rd32(ewram, spAddr + 0x24u);
    u32 frameHdr = sa_rd32(ewram, spAddr + 0x1Cu);
    u32 tileHdr = sa_rom_or_ew_rd32(ewram, rom, romSize, frameHdr) + sa_rd32(ewram, spAddr + 0x18u);
    if (tileHdr == prev) return;
    sa_wr32(ewram, spAddr + 0x24u, tileHdr);
    if (dmaQueuePushMode2) {
        u32 size = sa_rom_or_ew_rd32(ewram, rom, romSize, tileHdr);
        u32 dst = 0x06010000u + ((u32)sa_rd16(ewram, spAddr + 8u) << 5);
        dmaQueuePushMode2(ctx, tileHdr + 4u, dst, size);
    }
}

/* 0x080029E0 (RS == BM): Oam_ResetObjects */
void RomGbaOamResetObjectsCb(u8 *ewram,
                             void (*wordFill)(void *ctx, u32 dst, u32 size, u32 val),
                             void *ctx) {
    sa_wr32(ewram, 0x02009E64u, 0u);
    if (wordFill) {
        wordFill(ctx, 0x0200AE50u, 0x02C8u, 0xFFFFFFFFu);
    }
}

/* 0x08002C9E (RS == BM): SpriteObj_SetAffineParams_Raw */
void RomGbaSpriteSetAffineParamsRawCb(const u8 *ewram, u32 spAddr,
                                      u32 angle, u32 scaleX, u32 scaleY,
                                      void (*oamAffineSetMatrix)(void *ctx, u32 angle, u32 scaleX, u32 scaleY, u32 slot),
                                      void *ctx) {
    if ((sa_rd8(ewram, spAddr + 0x11u) & 3u) == 0u) return;
    {
        u32 slot = ((u32)sa_rd8(ewram, spAddr + 0x13u) & 0x3Eu) >> 1;
        if (oamAffineSetMatrix) {
            oamAffineSetMatrix(ctx, angle, scaleX, scaleY, slot);
        }
    }
}

/* 0x08002C90 (RS == BM): SpriteObj_SetAffineParams */
void RomGbaSpriteSetAffineParamsCb(const u8 *ewram, u32 objAddr,
                                   u32 angle, u32 scaleX, u32 scaleY,
                                   void (*oamAffineSetMatrix)(void *ctx, u32 angle, u32 scaleX, u32 scaleY, u32 slot),
                                   void *ctx) {
    RomGbaSpriteSetAffineParamsRawCb(ewram, sa_sp_addr(ewram, objAddr), angle, scaleX, scaleY, oamAffineSetMatrix, ctx);
}

/* 0x08002CBE (RS == BM): SpriteObj_SetMode2Bits (leaf) */
void RomGbaSpriteSetMode2Bits(u8 *ewram, u32 objAddr) {
    u32 sp = sa_sp_addr(ewram, objAddr);
    u8 v = (u8)((sa_rd8(ewram, sp + 0x11u) & ~0x0Cu) | 8u);
    sa_wr8(ewram, sp + 0x11u, v);
}

/* 0x08002CD4 (RS == BM): SpriteObj_ClearModeBits (leaf) */
void RomGbaSpriteClearModeBits(u8 *ewram, u32 objAddr) {
    u32 sp = sa_sp_addr(ewram, objAddr);
    u8 v = (u8)(sa_rd8(ewram, sp + 0x11u) & ~0x0Cu);
    sa_wr8(ewram, sp + 0x11u, v);
}

/* 0x08002D4C (RS == BM): SpriteObj_GetBlendState (leaf); returns r0 (eva) and *outModeBits (r2) */
u32 RomGbaSpriteGetBlendState(const u8 *ewram, u32 slAddr, u32 objAddr, u32 *outModeBits) {
    u32 sp = sa_sp_addr(ewram, objAddr);
    u32 modeBits = (u32)sa_rd8(ewram, sp + 0x11u) & 0x0Cu;
    u32 bld = sa_rd32(ewram, slAddr + 0x20u);
    if (outModeBits) *outModeBits = modeBits;
    return (u32)sa_rd8(ewram, bld + 2u);
}

/* 0x08002D62 (RS == BM): SpriteObj_IsSemiTransparent (leaf) */
u32 RomGbaSpriteIsSemiTransparent(const u8 *ewram, u32 objAddr) {
    u32 sp = sa_sp_addr(ewram, objAddr);
    return (u32)sa_rd8(ewram, sp + 0x11u) & 4u;
}

/* 0x08002D8C (RS == BM): SpriteObj_AllocAffine_Raw */
u32 RomGbaSpriteAllocAffineRawCb(u8 *ewram, u32 spAddr,
                                 u32 (*oamAffinePoolAlloc)(void *ctx), void *ctx) {
    u32 slot;
    if ((sa_rd8(ewram, spAddr + 0x11u) & 3u) != 0u) return 0u;
    slot = oamAffinePoolAlloc ? oamAffinePoolAlloc(ctx) : 0xFFu;
    if (slot == 0xFFu) return 0u;
    sa_wr8(ewram, spAddr + 0x11u, (u8)(sa_rd8(ewram, spAddr + 0x11u) | 3u));
    sa_wr8(ewram, spAddr + 0x13u, (u8)((sa_rd8(ewram, spAddr + 0x13u) & ~0x3Eu) | ((slot << 1) & 0xFFu)));
    return 1u;
}

/* 0x08002D80 (RS == BM): SpriteObj_AllocAffine */
u32 RomGbaSpriteAllocAffineCb(u8 *ewram, u32 objAddr,
                              u32 (*oamAffinePoolAlloc)(void *ctx), void *ctx) {
    return RomGbaSpriteAllocAffineRawCb(ewram, sa_sp_addr(ewram, objAddr), oamAffinePoolAlloc, ctx);
}

/* 0x08025CA4 (BM 0x08025CA8): OamAffinePoolAlloc (leaf); returns slot 0..15 or 0xFF */
u32 RomGbaOamAffinePoolAlloc(u8 *ewram) {
    u32 mask = sa_rd32(ewram, 0x0200A42Cu);
    u32 bit = 0x80000000u;
    u32 slot;
    for (slot = 0u; slot < 16u; slot++, bit >>= 1) {
        if ((mask & bit) == 0u) {
            sa_wr32(ewram, 0x0200A42Cu, mask | bit);
            return slot;
        }
    }
    return 0xFFu;
}

/* 0x08025CD6 (BM 0x08025CDA): OamAffineSetMatrix (callback form for 0x08025D6C x2) */
void RomGbaOamAffineSetMatrixCb(u8 *ewram, const u8 *rom, u32 romSize,
                                u32 angle, u32 scaleX, u32 scaleY, u32 slot,
                                u32 sinTableAddr, u32 cosTableAddr,
                                u32 (*div256Fn)(void *ctx, u32 denom), void *ctx) {
    u32 sx = scaleX >> 2;
    u32 sy = scaleY >> 2;
    u32 dst0 = 0x0200AB30u + slot * 0x0Cu;
    u32 dst1 = 0x0200AB30u + (slot + 0x10u) * 0x0Cu;
    u32 angOff = (angle & 0xFFu) << 1;
    u32 invX, invY;
    s32 c0, cA, s0, sA;

    sa_wr8(ewram, dst1 + 8u, 0u);
    sa_wr8(ewram, dst0 + 8u, (u8)(angle & 0xFFu));

    invX = div256Fn ? div256Fn(ctx, sx) : (sx ? (256u / sx) : 0u);
    sa_wr8(ewram, dst0 + 9u, (u8)(invX & 0xFFu));
    c0 = (s32)sa_rom_rd16s(rom, romSize, cosTableAddr);
    cA = (s32)sa_rom_rd16s(rom, romSize, cosTableAddr + angOff);
    s0 = (s32)sa_rom_rd16s(rom, romSize, sinTableAddr);
    sA = (s32)sa_rom_rd16s(rom, romSize, sinTableAddr + angOff);
    sa_wr16(ewram, dst1 + 0u, (u16)(((u32)(c0 * (s32)sx)) >> 4));
    sa_wr16(ewram, dst0 + 0u, (u16)(((u32)(cA * (s32)sx)) >> 4));
    sa_wr16(ewram, dst1 + 2u, (u16)(((u32)(s0 * (s32)sx)) >> 4));
    sa_wr16(ewram, dst0 + 2u, (u16)(((u32)(sA * (s32)sx)) >> 4));

    invY = div256Fn ? div256Fn(ctx, sy) : (sy ? (256u / sy) : 0u);
    sa_wr8(ewram, dst0 + 0x0Au, (u8)(invY & 0xFFu));
    sa_wr16(ewram, dst1 + 6u, (u16)(((u32)(c0 * (s32)sy)) >> 4));
    sa_wr16(ewram, dst0 + 6u, (u16)(((u32)(cA * (s32)sy)) >> 4));
    sa_wr16(ewram, dst1 + 4u, (u16)(((u32)((-s0) * (s32)sy)) >> 4));
    sa_wr16(ewram, dst0 + 4u, (u16)(((u32)((-sA) * (s32)sy)) >> 4));
}

/* 0x08002E70 (RS == BM): SpriteObj_IsFlagBit3Set (leaf) */
u32 RomGbaSpriteIsFlag3Bit3(const u8 *ewram, u32 objAddr) {
    u32 sp = sa_sp_addr(ewram, objAddr);
    return (u32)sa_rd8(ewram, sp + 3u) & 8u;
}

/* 0x08002EC2 (RS == BM): SpriteObj_GetFrameTileCount (leaf) */
u32 RomGbaSpriteFrameTileCount(const u8 *ewram, const u8 *rom, u32 romSize, u32 spAddr) {
    u32 frameHdr = sa_rd32(ewram, spAddr + 0x1Cu);
    u32 tileHdr = sa_rom_or_ew_rd32(ewram, rom, romSize, frameHdr) + sa_rd32(ewram, spAddr + 0x18u);
    return sa_rom_or_ew_rd32(ewram, rom, romSize, tileHdr) >> 5;
}

/* 0x08002ED0 (RS == BM): SpriteObj_GetScreenPos (leaf); out[0]=active, out[1]=x&0x1FF, out[2]=y&0xFF */
void RomGbaSpriteGetScreenPos(const u8 *ewram, u32 objAddr, u32 out[3]) {
    if (!out) return;
    if (sa_rd8(ewram, objAddr) == 0u) {
        out[0] = 0u; out[1] = 0u; out[2] = 0u;
        return;
    }
    {
        u32 sp = sa_sp_addr(ewram, objAddr);
        s32 x = (s32)(s16)sa_rd16(ewram, sp + 0x0Cu);
        s32 y = (s32)(s8)sa_rd8(ewram, sp + 0x0Eu);
        out[0] = 1u;
        out[1] = (u32)x & 0x1FFu;
        out[2] = (u32)y & 0xFFu;
    }
}

/* 0x08002EFE (RS == BM): SpriteObj_SetFlag16Bit1 (leaf) */
void RomGbaSpriteSetFlag16Bit1(u8 *ewram, u32 objAddr) {
    u32 sp = sa_sp_addr(ewram, objAddr);
    sa_wr8(ewram, sp + 0x16u, (u8)(sa_rd8(ewram, sp + 0x16u) | 2u));
}

/* 0x08002F10 (RS == BM): SpriteObj_ClearFlag16Bit1 (leaf) */
void RomGbaSpriteClearFlag16Bit1(u8 *ewram, u32 objAddr) {
    u32 sp = sa_sp_addr(ewram, objAddr);
    sa_wr8(ewram, sp + 0x16u, (u8)(sa_rd8(ewram, sp + 0x16u) & ~2u));
}

/* 0x08003004 (RS == BM): SpriteObj_GetSubOamMask (leaf) */
u32 RomGbaSpriteGetSubOamMask(const u8 *ewram, u32 objAddr) {
    u32 sp = sa_sp_addr(ewram, objAddr);
    return sa_rd32(ewram, sp + 0x2Cu);
}

/* 0x0800303E (RS == BM): SpriteObj_SetField30 (leaf) */
void RomGbaSpriteSetField30(u8 *ewram, u32 objAddr, u32 val) {
    u32 sp = sa_sp_addr(ewram, objAddr);
    sa_wr32(ewram, sp + 0x30u, val);
}

/* 0x0800304C (RS == BM): SpriteObj_SetCustomPalettePtr (leaf) */
void RomGbaSpriteSetPalettePtr(u8 *ewram, u32 objAddr, u32 val) {
    u32 sp = sa_sp_addr(ewram, objAddr);
    sa_wr32(ewram, sp + 0x34u, val);
}

/* 0x0800306A (RS == BM): SpriteObj_ClearFlag3Bit5 (leaf) */
void RomGbaSpriteClearFlag3Bit5(u8 *ewram, u32 objAddr) {
    u32 sp = sa_sp_addr(ewram, objAddr);
    sa_wr8(ewram, sp + 3u, (u8)(sa_rd8(ewram, sp + 3u) & ~0x20u));
}

/* 0x0800307C (RS == BM): SpriteObj_SetFlag16Bits23 (leaf) */
void RomGbaSpriteSetFlag16Bits23(u8 *ewram, u32 objAddr, u32 val) {
    u32 sp = sa_sp_addr(ewram, objAddr);
    u8 f16 = (u8)((sa_rd8(ewram, sp + 0x16u) & ~0x0Cu) | ((val << 2) & 0xFFu));
    sa_wr8(ewram, sp + 0x16u, f16);
    sa_wr8(ewram, sp + 3u, (u8)(sa_rd8(ewram, sp + 3u) | 0x40u));
}

/* 0x0800390E (RS == BM): ObjectKind0_Delete (mask word 0x0200A5FC) */
void RomGbaObjKind0DeleteCb(u8 *ewram, u32 objAddr,
                            void (*spriteObjFreeAffine)(void *ctx, u32 objAddr), void *ctx) {
    u32 slot = (u32)sa_rd8(ewram, objAddr + 3u);
    u32 bit = (slot < 32u) ? (0x80000000u >> slot) : 0u;
    sa_wr32(ewram, 0x0200A5FCu, sa_rd32(ewram, 0x0200A5FCu) & ~bit);
    sa_wr8(ewram, objAddr, 0u);
    if (spriteObjFreeAffine) spriteObjFreeAffine(ctx, objAddr);
}

/* 0x0800427A (RS == BM): ObjectKind2_Delete (mask word 0x020015D0) */
void RomGbaObjKind2DeleteCb(u8 *ewram, u32 objAddr,
                            void (*spriteObjFreeAffine)(void *ctx, u32 objAddr), void *ctx) {
    u32 slot = (u32)sa_rd8(ewram, objAddr + 3u);
    u32 bit = (slot < 32u) ? (0x80000000u >> slot) : 0u;
    sa_wr32(ewram, 0x020015D0u, sa_rd32(ewram, 0x020015D0u) & ~bit);
    sa_wr8(ewram, objAddr, 0u);
    if (spriteObjFreeAffine) spriteObjFreeAffine(ctx, objAddr);
}
