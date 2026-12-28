#include "core_ewram_rom.h"
#include <string.h>

/*
 * core_dialogue_open_rom.c
 *
 * ROM-traced C for OpenCustomDialogue (0x0804E3B4 RS / 0x0804E3BC BM)
 * and its two previously-missing callees:
 *   - 0x0804E660 RS / 0x0804E668 BM: RomGbaDialogueSetSubFlags ([r5 + 0x3E] |= r0)
 *   - 0x0805393C RS / 0x08053948 BM: RomGbaDialogueClearTextBuffers (+ Cb form)
 *   - 0x0804E3B4 RS / 0x0804E3BC BM: RomGbaOpenCustomDialogue (+ Cb form)
 *
 * EWRAM-only; ROM data pointers are caller-passed, and IWRAM/VRAM/DMA go
 * through callbacks.
 */

static u16 dlg_read_u16_any(const u8 *ewram, const u8 *rom, u32 romSize, u32 addr)
{
    if (ewram && ew_ok(addr, 2u, 2u)) {
        return ew_r16(ewram, addr);
    }
    if (rom && addr >= 0x08000000u && (addr - 0x08000000u) + 2u <= romSize) {
        u32 off = addr - 0x08000000u;
        return (u16)((u16)rom[off] | ((u16)rom[off + 1u] << 8));
    }
    return 0u;
}

/* 0x0804E660 RS / 0x0804E668 BM: pure EWRAM leaf ([dlgAddr + 0x3E] |= mask) */
void RomGbaDialogueSetSubFlags(u8 *ewram, u32 dlgAddr, u32 mask)
{
    if (!ewram || !ew_ok(dlgAddr + 0x3Eu, 2u, 2u)) {
        return;
    }
    ew_w16(ewram, dlgAddr + 0x3Eu, (u16)(ew_r16(ewram, dlgAddr + 0x3Eu) | (mask & 0xFFFFu)));
}

/* 0x0805393C RS / 0x08053948 BM: clear dialogue text buffers (plain form).
 * Zeroes [dlg+0x70]=0 (u32), [dlg+0x0F]=0 (u8), [dlg+0x7C]=0 (u32),
 * EWRAM 0x0200D920 (0x0F00 B), EWRAM 0x0200E820 (0x0F00 B), and invokes
 * vramZeroFn(ctx, 0x06015700, 0x0F00) if provided. */
void RomGbaDialogueClearTextBuffers(u8 *ewram, u32 dlgAddr,
                                    void (*vramZeroFn)(void *ctx, u32 dst, u32 size),
                                    void *ctx)
{
    if (!ewram || !ew_ok(dlgAddr, 0x80u, 4u)) {
        return;
    }
    ew_w32(ewram, dlgAddr + 0x70u, 0u);
    ew_w8(ewram, dlgAddr + 0x0Fu, 0u);
    ew_w32(ewram, dlgAddr + 0x7Cu, 0u);
    if (ew_ok(0x0200D920u, 0x0F00u, 4u)) {
        memset(ewram + (0x0200D920u - EW_BASE), 0, 0x0F00u);
    }
    if (ew_ok(0x0200E820u, 0x0F00u, 4u)) {
        memset(ewram + (0x0200E820u - EW_BASE), 0, 0x0F00u);
    }
    if (vramZeroFn) {
        vramZeroFn(ctx, 0x06015700u, 0x0F00u);
    }
}

/* 0x0805393C RS / 0x08053948 BM: callback form (all 3 ZeroFillByEightWords calls in asm order). */
void RomGbaDialogueClearTextBuffersCb(u8 *ewram, u32 dlgAddr,
                                      const struct RomGbaDialogueClearTextBuffersCalls *calls,
                                      void *ctx)
{
    if (!ewram || !ew_ok(dlgAddr, 0x80u, 4u)) {
        return;
    }
    ew_w32(ewram, dlgAddr + 0x70u, 0u);
    ew_w8(ewram, dlgAddr + 0x0Fu, 0u);
    ew_w32(ewram, dlgAddr + 0x7Cu, 0u);
    if (calls && calls->zeroFillByEightWords) {
        calls->zeroFillByEightWords(ctx, 0x0200D920u, 0x0F00u);
        calls->zeroFillByEightWords(ctx, 0x0200E820u, 0x0F00u);
        calls->zeroFillByEightWords(ctx, 0x06015700u, 0x0F00u);
    }
}

/* 0x0804E3B4 RS / 0x0804E3BC BM: OpenCustomDialogue (callback form).
 * Every bl in the asm goes through `calls` in exact asm order:
 *   1. ZeroFillByWord(dlg, 0xD4)
 *   2. CopyHalfwords(dat0804E4A8Addr, dlg + 0x68, 8)
 *   3. DialogueSetFlags(0x80)           (0x080538F8)
 *   4. DialogueClearTextBuffers(dlg)    (0x0805393C)
 *   5. DialogueSetSubFlags(dlg, 0x100)  (0x0804E660)
 *   6. DmaQueue_PushMode2(dat08756028Addr, 0x0600D580, 0x280)
 *   7. if ([gs+0] != 0x18): CopyByEightWords(dat087562A8Addr, 0x03002C30, 0x20)
 *   8. CopyByEightWords(dat0869F4BCAddr, 0x03002800, 0x20) */
void RomGbaOpenCustomDialogueCb(u8 *ewram, const u8 *rom, u32 romSize,
                                u32 slAddr, u32 textArcAddr, u32 msgIdx,
                                const struct RomGbaOpenCustomDialogueAddrs *addrs,
                                const struct RomGbaOpenCustomDialogueCalls *calls,
                                void *ctx)
{
    u32 dlg;
    u32 s4c, s50, s54, s58;
    u16 off16;
    u32 msgPtr;
    u32 gs;
    u8 gsMode0 = 0u;

    if (!ewram || !ew_ok(slAddr + 0x2Cu, 4u, 4u)) {
        return;
    }
    dlg = ew_r32(ewram, slAddr + 0x2Cu);
    if (!ew_ok(dlg, 0xD4u, 4u)) {
        return;
    }

    s4c = ew_r32(ewram, dlg + 0x4Cu);
    s50 = ew_r32(ewram, dlg + 0x50u);
    s54 = ew_r32(ewram, dlg + 0x54u);
    s58 = ew_r32(ewram, dlg + 0x58u);

    if (calls && calls->zeroFillByWord) {
        calls->zeroFillByWord(ctx, dlg, 0xD4u);
    }

    ew_w32(ewram, dlg + 0x4Cu, s4c);
    ew_w32(ewram, dlg + 0x50u, s50);
    ew_w32(ewram, dlg + 0x54u, s54);
    ew_w32(ewram, dlg + 0x58u, s58);

    ew_w32(ewram, dlg + 0x30u, textArcAddr);
    ew_w8(ewram, dlg + 0x01u, (u8)(msgIdx & 0xFFu));

    off16 = dlg_read_u16_any(ewram, rom, romSize, textArcAddr + (msgIdx << 1));
    msgPtr = textArcAddr + (u32)off16;
    ew_w32(ewram, dlg + 0x2Cu, msgPtr);
    ew_w32(ewram, dlg + 0x34u, msgPtr);

    ew_w8(ewram, dlg + 0x00u, 1u);
    ew_w8(ewram, dlg + 0x08u, 2u);
    ew_w32(ewram, dlg + 0x38u, 0x0200CF20u);
    ew_w8(ewram, dlg + 0x0Cu, 1u);
    ew_w32(ewram, dlg + 0x74u, 1u);
    ew_w8(ewram, dlg + 0x11u, 1u);
    ew_w32(ewram, dlg + 0x78u, 4u);

    if (calls && calls->copyHalfwords) {
        calls->copyHalfwords(ctx, addrs ? addrs->dat0804E4A8Addr : 0u, dlg + 0x68u, 8u);
    }

    ew_w8(ewram, dlg + 0x1Du, 0x0Cu);
    ew_w8(ewram, dlg + 0x1Eu, 0x1Eu);
    ew_w8(ewram, dlg + 0x1Fu, 0x08u);
    ew_w8(ewram, dlg + 0x1Au, 0xE2u);
    ew_w8(ewram, dlg + 0x1Bu, 0x8Du);
    ew_w8(ewram, dlg + 0x18u, 0x3Fu);
    ew_w8(ewram, dlg + 0x19u, 0x6Du);
    ew_w32(ewram, dlg + 0x84u, 0x19u);
    ew_w32(ewram, dlg + 0x88u, 0x80u);

    if (ew_ok(0x0200A600u, 4u, 4u)) {
        ew_w32(ewram, 0x0200A600u, 0u);
    }

    if (calls && calls->dialogueSetFlags) {
        calls->dialogueSetFlags(ctx, 0x80u);
    }
    if (calls && calls->dialogueClearTextBuffers) {
        calls->dialogueClearTextBuffers(ctx, dlg);
    }
    if (calls && calls->dialogueSetSubFlags) {
        calls->dialogueSetSubFlags(ctx, dlg, 0x0100u);
    }

    ew_w8(ewram, dlg + 0x94u, ew_r8(ewram, dlg + 0x18u));
    ew_w32(ewram, dlg + 0x90u, 0x0Du);

    if (calls && calls->dmaQueuePushMode2) {
        calls->dmaQueuePushMode2(ctx, addrs ? addrs->dat08756028Addr : 0u, 0x0600D580u, 0x0280u);
    }

    if (ew_ok(slAddr + 0x40u, 4u, 4u)) {
        gs = ew_r32(ewram, slAddr + 0x40u);
        if (ew_ok(gs, 1u, 1u)) {
            gsMode0 = ew_r8(ewram, gs);
        }
    }
    if (gsMode0 != 0x18u) {
        if (calls && calls->copyByEightWords) {
            calls->copyByEightWords(ctx, addrs ? addrs->dat087562A8Addr : 0u, 0x03002C30u, 0x20u);
        }
    }
    if (calls && calls->copyByEightWords) {
        calls->copyByEightWords(ctx, addrs ? addrs->dat0869F4BCAddr : 0u, 0x03002800u, 0x20u);
    }
}

/* Plain wrapper: performs EWRAM effects directly and forwards DMA/IWRAM/VRAM to `io`. */
struct DlgOpenPlainCtx {
    u8 *ewram;
    const u8 *rom;
    u32 romSize;
    const struct RomGbaOpenCustomDialogueIo *io;
    void *userCtx;
};

static void dlg_plain_zero_word(void *vctx, u32 dst, u32 size)
{
    struct DlgOpenPlainCtx *c = (struct DlgOpenPlainCtx *)vctx;
    if (c->ewram && ew_ok(dst, size, 4u)) {
        memset(c->ewram + (dst - EW_BASE), 0, size);
    }
}

static void dlg_plain_copy_hw(void *vctx, u32 src, u32 dst, u32 size)
{
    struct DlgOpenPlainCtx *c = (struct DlgOpenPlainCtx *)vctx;
    u32 i;
    if (!c->ewram || !ew_ok(dst, size, 2u)) {
        return;
    }
    for (i = 0u; i + 2u <= size; i += 2u) {
        ew_w16(c->ewram, dst + i, dlg_read_u16_any(c->ewram, c->rom, c->romSize, src + i));
    }
}

static void dlg_plain_set_flags(void *vctx, u32 mask)
{
    struct DlgOpenPlainCtx *c = (struct DlgOpenPlainCtx *)vctx;
    RomGbaDialogueSetFlags(c->ewram, mask);
}

static void dlg_plain_clear_bufs(void *vctx, u32 dlgAddr)
{
    struct DlgOpenPlainCtx *c = (struct DlgOpenPlainCtx *)vctx;
    RomGbaDialogueClearTextBuffers(c->ewram, dlgAddr,
                                   c->io ? c->io->vramZeroByEightWords : NULL,
                                   c->userCtx);
}

static void dlg_plain_set_subflags(void *vctx, u32 dlgAddr, u32 mask)
{
    struct DlgOpenPlainCtx *c = (struct DlgOpenPlainCtx *)vctx;
    RomGbaDialogueSetSubFlags(c->ewram, dlgAddr, mask);
}

static void dlg_plain_dma(void *vctx, u32 src, u32 dst, u32 size)
{
    struct DlgOpenPlainCtx *c = (struct DlgOpenPlainCtx *)vctx;
    if (c->io && c->io->dmaQueuePushMode2) {
        c->io->dmaQueuePushMode2(c->userCtx, src, dst, size);
    }
}

static void dlg_plain_copy8w(void *vctx, u32 src, u32 dst, u32 size)
{
    struct DlgOpenPlainCtx *c = (struct DlgOpenPlainCtx *)vctx;
    if (c->io && c->io->copyByEightWords) {
        c->io->copyByEightWords(c->userCtx, src, dst, size);
    }
}

/* 0x0804E3B4 RS / 0x0804E3BC BM: OpenCustomDialogue (plain EWRAM form). */
void RomGbaOpenCustomDialogue(u8 *ewram, const u8 *rom, u32 romSize,
                              u32 slAddr, u32 textArcAddr, u32 msgIdx,
                              const struct RomGbaOpenCustomDialogueAddrs *addrs,
                              const struct RomGbaOpenCustomDialogueIo *io,
                              void *ctx)
{
    struct DlgOpenPlainCtx pctx;
    struct RomGbaOpenCustomDialogueCalls calls;

    pctx.ewram = ewram;
    pctx.rom = rom;
    pctx.romSize = romSize;
    pctx.io = io;
    pctx.userCtx = ctx;

    calls.zeroFillByWord = dlg_plain_zero_word;
    calls.copyHalfwords = dlg_plain_copy_hw;
    calls.dialogueSetFlags = dlg_plain_set_flags;
    calls.dialogueClearTextBuffers = dlg_plain_clear_bufs;
    calls.dialogueSetSubFlags = dlg_plain_set_subflags;
    calls.dmaQueuePushMode2 = dlg_plain_dma;
    calls.copyByEightWords = dlg_plain_copy8w;

    RomGbaOpenCustomDialogueCb(ewram, rom, romSize, slAddr, textArcAddr, msgIdx,
                               addrs, &calls, &pctx);
}
