/*
 * core_coll_work_rom.c -- ROM-traced collision work area & battle-object
 *                         leaves in callback form (cprep74).
 *
 * 22 functions (all RS == BM except 0x080A9038 / BM 0x080A9044):
 *   0x08012496 -> RomGbaCollWorkAllocCb
 *   0x080129AC -> RomGbaCollWorkSetupCb
 *   0x080129FC -> RomGbaCollWorkStampCb
 *   0x08012A98 -> RomGbaCollPanelHitCb
 *   0x08013058 -> RomGbaCollPanelElementCb
 *   0x08012F44 -> RomGbaHitEffectCb (BN4_HIT_EFFECT)
 *   0x08012F74 -> RomGbaCollSetEffect
 *   0x08012F7A -> RomGbaCollSetEffectFromObj
 *   0x08009E8C -> RomGbaObjPanelInBoundsCb
 *   0x0800C208 -> RomGbaNaviValueC208Cb
 *   0x0800C3FC -> RomGbaHitboxRowC3FCCb
 *   0x0800C1F2 -> RomGbaAiClearRequestBits
 *   0x08015988 -> RomGbaGlobalSetBits4C
 *   0x08015992 -> RomGbaGlobalClearBits4C
 *   0x080090B8 -> RomGbaDimChipStoreByteCb
 *   0x08007EFA -> RomGbaXorSideByte
 *   0x08007CB0 -> RomGbaStoreWordByIndex
 *   0x0800EB86 -> RomGbaAiFlagByteGet
 *   0x0800EB8E -> RomGbaAiFlagByteSet
 *   0x0800E8B6 -> RomGbaAiChargeCountCb
 *   0x0800B90A -> RomGbaBattleGetFormSprite (BattleGetFormSprite)
 *   0x080A9038 (BM 0x080A9044) -> RomGbaObjClearByte19
 */

#include "modern_api.h"

#define CW74_EWRAM_BASE 0x02000000u
#define CW74_EWRAM_SIZE 0x00040000u
#define CW74_ROM_BASE   0x08000000u

static int cw74_ew_ok(u32 addr, u32 n) {
    if (addr < CW74_EWRAM_BASE) return 0;
    {
        u32 off = addr - CW74_EWRAM_BASE;
        return (off <= CW74_EWRAM_SIZE && n <= CW74_EWRAM_SIZE - off);
    }
}

static u8 cw74_rd8(const u8 *ewram, u32 addr) {
    if (!ewram || !cw74_ew_ok(addr, 1u)) return 0u;
    return ewram[addr - CW74_EWRAM_BASE];
}

static u16 cw74_rd16(const u8 *ewram, u32 addr) {
    u32 o;
    if (!ewram || !cw74_ew_ok(addr, 2u)) return 0u;
    o = addr - CW74_EWRAM_BASE;
    return (u16)((u16)ewram[o] | ((u16)ewram[o + 1u] << 8));
}

static u32 cw74_rd32(const u8 *ewram, u32 addr) {
    u32 o;
    if (!ewram || !cw74_ew_ok(addr, 4u)) return 0u;
    o = addr - CW74_EWRAM_BASE;
    return (u32)ewram[o] | ((u32)ewram[o + 1u] << 8) |
           ((u32)ewram[o + 2u] << 16) | ((u32)ewram[o + 3u] << 24);
}

static void cw74_wr8(u8 *ewram, u32 addr, u8 v) {
    if (!ewram || !cw74_ew_ok(addr, 1u)) return;
    ewram[addr - CW74_EWRAM_BASE] = v;
}

static void cw74_wr16(u8 *ewram, u32 addr, u16 v) {
    u32 o;
    if (!ewram || !cw74_ew_ok(addr, 2u)) return;
    o = addr - CW74_EWRAM_BASE;
    ewram[o]      = (u8)(v & 0xFFu);
    ewram[o + 1u] = (u8)((v >> 8) & 0xFFu);
}

static void cw74_wr32(u8 *ewram, u32 addr, u32 v) {
    u32 o;
    if (!ewram || !cw74_ew_ok(addr, 4u)) return;
    o = addr - CW74_EWRAM_BASE;
    ewram[o]      = (u8)(v & 0xFFu);
    ewram[o + 1u] = (u8)((v >> 8) & 0xFFu);
    ewram[o + 2u] = (u8)((v >> 16) & 0xFFu);
    ewram[o + 3u] = (u8)((v >> 24) & 0xFFu);
}

static u8 cw74_rom_rd8(const u8 *rom, u32 romSize, u32 addr) {
    if (!rom || addr < CW74_ROM_BASE) return 0u;
    {
        u32 off = addr - CW74_ROM_BASE;
        if (off >= romSize) return 0u;
        return rom[off];
    }
}

static u32 cw74_rom_rd32(const u8 *rom, u32 romSize, u32 addr) {
    if (!rom || addr < CW74_ROM_BASE) return 0u;
    {
        u32 off = addr - CW74_ROM_BASE;
        if (off > romSize || romSize - off < 4u) return 0u;
        return (u32)rom[off] | ((u32)rom[off + 1u] << 8) |
               ((u32)rom[off + 2u] << 16) | ((u32)rom[off + 3u] << 24);
    }
}

/* 0x08012496 (RS == BM): CollWorkAlloc; stores [r5+0x54], returns slot addr or 0 when full */
u32 RomGbaCollWorkAllocCb(u8 *ewram, u32 slAddr, u32 r5,
                          void (*zeroFillByWord)(void *ctx, u32 dst, u32 size),
                          void *ctx) {
    u32 slot = cw74_rd32(ewram, slAddr + 0x30u);
    u32 mask = cw74_rd32(ewram, 0x020364ACu);
    u32 bit = 0x80000000u;

    while (bit != 0u) {
        if ((mask & bit) == 0u) {
            cw74_wr32(ewram, 0x020364ACu, mask | bit);
            if (zeroFillByWord) zeroFillByWord(ctx, slot, 0x78u);
            cw74_wr8(ewram, slot, 1u);
            cw74_wr32(ewram, r5 + 0x54u, slot);
            return slot;
        }
        slot += 0x90u;
        bit >>= 1;
    }
    return 0u;
}

/* 0x080129AC (RS == BM): CollWorkSetup */
void RomGbaCollWorkSetupCb(u8 *ewram, u32 workAddr, u32 r1, u32 r2, u32 r3, u32 r5,
                           const struct RomGbaCollWorkSetupCalls *calls, void *ctx) {
    u32 side;
    u32 m1, m2;

    cw74_wr32(ewram, workAddr + 0x60u, r5);
    cw74_wr8(ewram, workAddr + 0x0Cu, (u8)(r3 & 0xFFu));
    cw74_wr8(ewram, workAddr + 2u, cw74_rd8(ewram, r5 + 0x17u));
    side = (u32)cw74_rd8(ewram, r5 + 0x16u);
    cw74_wr8(ewram, workAddr + 3u, (u8)side);
    cw74_wr16(ewram, workAddr + 8u, cw74_rd16(ewram, r5 + 0x12u));
    cw74_wr8(ewram, workAddr + 1u, 1u);
    cw74_wr8(ewram, workAddr + 5u, (u8)(cw74_rd16(ewram, r5 + 0x2Eu) & 0xFFu));
    cw74_wr16(ewram, workAddr + 0x1Eu, cw74_rd16(ewram, r5 + 0x2Cu));

    m1 = (calls && calls->buildMask12EF6) ? calls->buildMask12EF6(ctx, side, r1) : 0u;
    cw74_wr32(ewram, workAddr + 0x58u, m1);
    if (calls && calls->timeStop && calls->timeStop(ctx) != 0u) {
        cw74_wr32(ewram, workAddr + 0x58u, cw74_rd32(ewram, workAddr + 0x58u) | 0x00010000u);
    }
    side = (u32)cw74_rd8(ewram, r5 + 0x16u);
    m2 = (calls && calls->buildMask12EF6) ? calls->buildMask12EF6(ctx, side, r2) : 0u;
    cw74_wr32(ewram, workAddr + 0x5Cu, m2);
    if (calls && calls->finalize12860) {
        calls->finalize12860(ctx, workAddr);
    }
}

/* 0x080129FC (RS == BM): CollWorkStamp */
void RomGbaCollWorkStampCb(const u8 *ewram, const u8 *rom, u32 romSize,
                           u32 r5, u32 patternTableAddr,
                           const struct RomGbaCollWorkStampCalls *calls, void *ctx) {
    u32 work = cw74_rd32(ewram, r5 + 0x54u);
    u8 pat = cw74_rd8(ewram, work + 1u);
    if (!calls) return;

    if ((pat & 0x80u) == 0u) {
        u32 listPtr = cw74_rom_rd32(rom, romSize, patternTableAddr + ((u32)pat << 2));
        s32 dir = calls->sideToDir0AB8A ? calls->sideToDir0AB8A(ctx, (u32)cw74_rd8(ewram, work + 3u)) : 1;
        u32 guard;
        for (guard = 0u; guard < 64u; guard++, listPtr += 2u) {
            s32 dx = (s32)(s8)cw74_rom_rd8(rom, romSize, listPtr);
            s32 dy;
            u32 x, y;
            if (dx == 0x7F) break;
            dy = (s32)(s8)cw74_rom_rd8(rom, romSize, listPtr + 1u);
            x = (u32)(dx * dir + (s32)cw74_rd8(ewram, work + 8u));
            y = (u32)(dy + (s32)cw74_rd8(ewram, work + 9u));
            if (calls->stamp12980) (void)calls->stamp12980(ctx, x, y, work);
            if (calls->mark09ADC) calls->mark09ADC(ctx, x, y);
            if (calls->panelHit12A98) calls->panelHit12A98(ctx, x, y, work);
            if (calls->panelElem13058) calls->panelElem13058(ctx, x, y, work);
        }
    } else {
        u32 y, x;
        for (y = 1u; y <= 3u; y++) {
            for (x = 1u; x <= 6u; x++) {
                u32 ok = calls->stamp12980 ? calls->stamp12980(ctx, x, y, work) : 0u;
                if (ok != 0u) {
                    if (calls->mark09ADC) calls->mark09ADC(ctx, x, y);
                    if (calls->panelHit12A98) calls->panelHit12A98(ctx, x, y, work);
                    if (calls->panelElem13058) calls->panelElem13058(ctx, x, y, work);
                }
            }
        }
    }
}

/* 0x08012A98 (RS == BM): CollPanelHit */
void RomGbaCollPanelHitCb(u8 *ewram, u32 slAddr, u32 x, u32 y, u32 workAddr,
                          void (*pairCheck12AE0)(void *ctx, u32 a, u32 b), void *ctx) {
    u32 bits = cw74_rd32(ewram, 0x020360C0u + (((y << 3) + x) << 2));
    u32 other = cw74_rd32(ewram, slAddr + 0x30u);

    while (bits != 0u) {
        u32 top = bits & 0x80000000u;
        bits <<= 1;
        if (top != 0u) {
            u32 wMask = cw74_rd32(ewram, workAddr + 0x4Cu);
            u32 oBit = cw74_rd32(ewram, other + 0x78u);
            if ((wMask & oBit) == 0u) {
                cw74_wr32(ewram, workAddr + 0x4Cu, wMask | oBit);
                cw74_wr32(ewram, other + 0x4Cu, cw74_rd32(ewram, other + 0x4Cu) | cw74_rd32(ewram, workAddr + 0x78u));
                if (pairCheck12AE0) {
                    pairCheck12AE0(ctx, workAddr, other);
                    pairCheck12AE0(ctx, other, workAddr);
                }
            }
        }
        other += 0x90u;
    }
}

/* 0x08013058 (RS == BM): CollPanelElement */
void RomGbaCollPanelElementCb(const u8 *ewram, u32 x, u32 y, u32 workAddr,
                              const struct RomGbaCollPanelElemCalls *calls, void *ctx) {
    u32 panelPtr;
    u8 ptype, elem;

    if (!calls || !calls->panelGetPtr) return;
    panelPtr = calls->panelGetPtr(ctx, x, y);
    if (panelPtr == 0u) return;
    if ((cw74_rd32(ewram, workAddr + 0x58u) & 0x0C000000u) != 0u) return;
    ptype = cw74_rd8(ewram, panelPtr);
    elem = cw74_rd8(ewram, workAddr + 2u);
    if ((ptype == 6u && elem == 1u) || (ptype == 8u && elem == 2u)) {
        if (calls->setPanelType) calls->setPanelType(ctx, x, y, 2u);
    }
}

/* 0x08012F44 (RS == BM): BN4_HIT_EFFECT */
void RomGbaHitEffectCb(const u8 *ewram, u32 r5,
                       const struct RomGbaHitEffectCalls *calls, void *ctx) {
    u32 work = cw74_rd32(ewram, r5 + 0x54u);
    u32 flags = cw74_rd32(ewram, work + 0x54u);
    u8 fx;

    if ((flags & 0x3F800000u) == 0u || (flags & 1u) != 0u) return;
    fx = cw74_rd8(ewram, work + 7u);
    if (fx == 0xFFu) return;
    if (calls && calls->spawnHit14620) {
        calls->spawnHit14620(ctx, 0x0Fu,
                             cw74_rd32(ewram, r5 + 0x34u),
                             cw74_rd32(ewram, r5 + 0x38u),
                             cw74_rd32(ewram, r5 + 0x3Cu),
                             (u32)fx);
    }
    if (calls && calls->postEffectE2140) {
        calls->postEffectE2140(ctx);
    }
}

/* 0x08012F74 (RS == BM): leaf */
void RomGbaCollSetEffect(u8 *ewram, u32 r5, u32 val) {
    u32 work = cw74_rd32(ewram, r5 + 0x54u);
    cw74_wr8(ewram, work + 7u, (u8)(val & 0xFFu));
}

/* 0x08012F7A (RS == BM): leaf */
void RomGbaCollSetEffectFromObj(u8 *ewram, u32 r5) {
    u32 work = cw74_rd32(ewram, r5 + 0x54u);
    cw74_wr8(ewram, work + 7u, cw74_rd8(ewram, r5 + 0x17u));
}

/* 0x08009E8C (RS == BM): ObjPanelInBounds */
u32 RomGbaObjPanelInBoundsCb(const u8 *ewram, u32 r5,
                             u32 (*panelInBounds)(void *ctx, u32 x, u32 y), void *ctx) {
    u32 x = (u32)cw74_rd8(ewram, r5 + 0x12u);
    u32 y = (u32)cw74_rd8(ewram, r5 + 0x13u);
    return panelInBounds ? panelInBounds(ctx, x, y) : 0u;
}

/* 0x0800C208 (RS == BM): NaviValueC208 */
u32 RomGbaNaviValueC208Cb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r5,
                          u32 waitTableAddr, u32 flatTableAddr,
                          const struct RomGbaNaviValueC208Calls *calls, void *ctx) {
    u32 r4;
    if (!calls) return 0u;
    r4 = calls->naviByte ? calls->naviByte(ctx, r5, 0x23u) : 0u;
    if (calls->isFlat406A4 && calls->isFlat406A4(ctx, r5) != 0u) {
        return (u32)cw74_rom_rd8(rom, romSize, flatTableAddr + r4);
    }
    {
        u32 base = waitTableAddr + (u32)cw74_rd8(ewram, r5 + 4u) * 0x8Fu;
        u32 r0 = calls->naviByte ? calls->naviByte(ctx, r5, 0x25u) : 0u;
        return (u32)cw74_rom_rd8(rom, romSize, base + r4 * 0x0Bu + r0);
    }
}

/* 0x0800C3FC (RS == BM): HitboxRowC3FC; returns r2, r3 in out[0], out[1] */
void RomGbaHitboxRowC3FCCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r5,
                           u32 tableAddr, u32 out[2],
                           u32 (*getStatusBits12F96)(void *ctx, u32 r5), void *ctx) {
    u32 st = getStatusBits12F96 ? getStatusBits12F96(ctx, r5) : 0u;
    u32 row = tableAddr + ((st & 0x10u) ? 0x10u : 0u) + ((u32)cw74_rd8(ewram, r5 + 0x16u) << 3);
    if (out) {
        out[0] = cw74_rom_rd32(rom, romSize, row);
        out[1] = cw74_rom_rd32(rom, romSize, row + 4u);
    }
}

/* 0x0800C1F2 (RS == BM): leaf */
void RomGbaAiClearRequestBits(u8 *ewram, u32 r5, u32 mask) {
    u32 ai = cw74_rd32(ewram, r5 + 0x58u);
    cw74_wr32(ewram, ai + 0x4Cu, cw74_rd32(ewram, ai + 0x4Cu) & ~mask);
}

/* 0x08015988 (RS == BM): leaf */
void RomGbaGlobalSetBits4C(u8 *ewram, u32 mask) {
    cw74_wr32(ewram, 0x020363F0u + 0x4Cu, cw74_rd32(ewram, 0x020363F0u + 0x4Cu) | mask);
}

/* 0x08015992 (RS == BM): leaf */
void RomGbaGlobalClearBits4C(u8 *ewram, u32 mask) {
    cw74_wr32(ewram, 0x020363F0u + 0x4Cu, cw74_rd32(ewram, 0x020363F0u + 0x4Cu) & ~mask);
}

/* 0x080090B8 (RS == BM): DimChipStoreByte */
void RomGbaDimChipStoreByteCb(u8 *ewram, u32 r0, u32 r1, u32 r2,
                              const struct RomGbaDimChipStoreCalls *calls, void *ctx) {
    if (calls && calls->timeFreezeSlotGet) {
        u32 s0 = calls->timeFreezeSlotGet(ctx, 0u);
        u32 s1;
        cw74_wr8(ewram, s0 + 3u, (u8)(r0 & 0xFFu));
        s1 = calls->timeFreezeSlotGet(ctx, 1u);
        cw74_wr8(ewram, s1 + 3u, (u8)(r0 & 0xFFu));
    }
    if (calls && calls->tail90D4) {
        calls->tail90D4(ctx, r0, r1, r2);
    }
}

/* 0x08007EFA (RS == BM): leaf; flags from eors */
u32 RomGbaXorSideByte(const u8 *ewram, u32 slAddr, u32 r0) {
    u32 b = cw74_rd32(ewram, slAddr + 0x18u);
    return r0 ^ (u32)cw74_rd8(ewram, b + 0x0Du);
}

/* 0x08007CB0 (RS == BM): leaf */
void RomGbaStoreWordByIndex(u8 *ewram, u32 idx, u32 val) {
    cw74_wr32(ewram, 0x0200A120u + (idx << 2), val);
}

/* 0x0800EB86 (RS == BM): leaf */
u32 RomGbaAiFlagByteGet(const u8 *ewram, u32 r5) {
    u32 ai = cw74_rd32(ewram, r5 + 0x58u);
    u32 p = cw74_rd32(ewram, ai + 0x50u);
    return (u32)cw74_rd8(ewram, p);
}

/* 0x0800EB8E (RS == BM): leaf */
void RomGbaAiFlagByteSet(u8 *ewram, u32 r5) {
    u32 ai = cw74_rd32(ewram, r5 + 0x58u);
    u32 p = cw74_rd32(ewram, ai + 0x50u);
    cw74_wr8(ewram, p, 1u);
}

/* 0x0800E8B6 (RS == BM): AiChargeCount; returns new count (r1 stored to [[r5+0x58]+0x17]) */
u32 RomGbaAiChargeCountCb(u8 *ewram, u32 r5,
                          u32 (*battleGetMode)(void *ctx), void *ctx) {
    s32 cap = 1;
    u32 ai;
    s32 val;

    if (battleGetMode && (s32)battleGetMode(ctx) < 0x46 && cw74_rd8(ewram, r5 + 0x16u) == 0u) {
        cap = 4;
    }
    ai = cw74_rd32(ewram, r5 + 0x58u);
    val = (s32)cw74_rd8(ewram, ai + 0x17u) + 1;
    if (val > cap) val = 0;
    cw74_wr8(ewram, ai + 0x17u, (u8)val);
    return (u32)val;
}

/* 0x0800B90A (RS == BM): BattleGetFormSprite (leaf); returns r1, r2 in out[0], out[1] */
void RomGbaBattleGetFormSprite(const u8 *rom, u32 romSize, u32 formId, u32 r1,
                               u32 spriteTableAddr, u32 out[2]) {
    u32 p = spriteTableAddr + (formId << 1);
    u32 add = (formId == 0u && r1 != 0x0Fu) ? r1 : 0u;
    if (out) {
        out[0] = (u32)cw74_rom_rd8(rom, romSize, p);
        out[1] = (u32)cw74_rom_rd8(rom, romSize, p + 1u) + add;
    }
}

/* 0x080A9038 (BM 0x080A9044): leaf */
void RomGbaObjClearByte19(u8 *ewram, u32 r5) {
    cw74_wr8(ewram, r5 + 0x19u, 0u);
}
