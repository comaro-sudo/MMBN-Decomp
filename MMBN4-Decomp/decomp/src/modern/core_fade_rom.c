/*
 * core_fade_rom.c — ROM-traced 2-channel Screen Fade engine (0x0200A7A0)
 *
 * Directly traced to MMBN4 US Red Sun / Blue Moon (`code_00.s`):
 *   - 0x08005AFC  StartScreenFadeCh0   (185 ROM callers, 0 CPSR-flag callers)
 *   - 0x08005B00  StartScreenFadeCh1   (1 ROM caller)
 *   - 0x08005B54  ClearScreenFadeCh0
 *   - 0x08005B5A  ClearScreenFadeCh1
 *   - 0x08005B70  ClearAllScreenFades
 *   - 0x08005B7C  IsScreenFadeBusyCh0  (183 ROM callers; 155/183 branch on CPSR Z-flag: Z=1 when busy==1!)
 *   - 0x08005B80  IsScreenFadeBusyCh1
 *   - 0x08005BB4  StopScreenFadeChannel
 *   - 0x08005BDE  StepScreenFadeIn     (decrements alpha -> targetAlpha, packs BGR555 gray)
 *   - 0x08005C34  StepScreenFadeOut    (increments alpha -> targetAlpha, clears busy on clamp)
 */

#include <string.h>
#include "modern_api.h"

static u16 pack_gray_bgr555(u16 alphaQ4) {
    u16 v = (u16)((alphaQ4 >> 4) & 0x1Fu);
    return (u16)(v | (u16)(v << 5) | (u16)(v << 10));
}

/* 0x08005BB4: stops channel (0 or 1), disables its 2 palette-effect slots (0x12+2*ch, 0x13+2*ch) */
void RomScreenFadeStopChannel(struct RomScreenFadeState *st, u8 ch) {
    struct RomScreenFadeChannel *c;

    if (!st || ch >= 2u) {
        return;
    }
    c = &st->ch[ch];
    c->slotBase = (u8)(ch * 2u);
    c->busy = 0u;
    c->active = 0u;
    c->started = 0u;
    c->unk0D = 0u;
}

/* 0x08005B54 / 0x08005B5A / 0x08005B70 */
void RomScreenFadeClearChannel(struct RomScreenFadeState *st, u8 ch) {
    if (!st || ch >= 2u) {
        return;
    }
    RomScreenFadeStopChannel(st, ch);
    memset(&st->ch[ch], 0, sizeof(st->ch[ch]));
}

void RomScreenFadeClearAll(struct RomScreenFadeState *st) {
    RomScreenFadeClearChannel(st, 0u);
    RomScreenFadeClearChannel(st, 1u);
}

/* 0x08005AFC / 0x08005B00: starts a fade on channel 0 or 1 from a descriptor */
void RomScreenFadeStart(struct RomScreenFadeState *st,
                        u8 ch,
                        u8 mode,
                        u8 speed,
                        const struct RomScreenFadeDesc *desc) {
    struct RomScreenFadeChannel *c;

    if (!st || ch >= 2u || mode == 0xFFu || !desc) {
        return;
    }
    RomScreenFadeStopChannel(st, ch);
    c = &st->ch[ch];
    c->mode = mode;
    c->palMask0 = desc->palMask0;
    c->palMask1 = desc->palMask1;
    c->param18 = desc->param18;
    c->param1C = desc->param1C;
    c->blendOp = desc->blendOp;
    c->targetAlpha = (u16)((u16)desc->targetAlpha5 << 4);
    c->active = 1u;
    c->busy = 1u;
    c->started = 0u;
    c->step = (speed == 0xFFu) ? 0x0100u : (u16)speed;
}

/* 0x08005B7C / 0x08005B80: returns 1 if channel is busy (ROM sets CPSR Z=1 on busy==1) */
u32 RomScreenFadeIsBusy(const struct RomScreenFadeState *st, u8 ch) {
    if (!st || ch >= 2u) {
        return 0u;
    }
    return (st->ch[ch].busy == 1u) ? 1u : 0u;
}

/* 0x08005BDE: StepScreenFadeIn — decrements alpha toward targetAlpha; stops channel when < targetAlpha */
u32 RomScreenFadeStepIn(struct RomScreenFadeState *st, u8 ch, u16 *outGrayBgr555) {
    struct RomScreenFadeChannel *c;
    s32 alpha;

    if (!st || ch >= 2u) {
        return 0u;
    }
    c = &st->ch[ch];
    alpha = (s32)c->alpha;
    if (c->started != 0u) {
        alpha -= (s32)c->step;
    }
    c->started = 1u;
    if (alpha < (s32)c->targetAlpha) {
        RomScreenFadeStopChannel(st, ch);
        if (outGrayBgr555) {
            *outGrayBgr555 = 0u;
        }
        return 0u;
    }
    c->alpha = (u16)alpha;
    if (outGrayBgr555) {
        *outGrayBgr555 = pack_gray_bgr555(c->alpha);
    }
    return 1u;
}

/* 0x08005C34: StepScreenFadeOut — increments alpha toward targetAlpha; clears busy on clamp */
u32 RomScreenFadeStepOut(struct RomScreenFadeState *st, u8 ch, u16 *outGrayBgr555) {
    struct RomScreenFadeChannel *c;
    s32 alpha;

    if (!st || ch >= 2u) {
        return 0u;
    }
    c = &st->ch[ch];
    alpha = (s32)c->alpha + (s32)c->step;
    if (alpha >= (s32)c->targetAlpha) {
        c->busy = 0u;
        alpha = (s32)c->targetAlpha;
    }
    c->alpha = (u16)alpha;
    if (outGrayBgr555) {
        *outGrayBgr555 = pack_gray_bgr555(c->alpha);
    }
    return (c->busy != 0u) ? 1u : 0u;
}
