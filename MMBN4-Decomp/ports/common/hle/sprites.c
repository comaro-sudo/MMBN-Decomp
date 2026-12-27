/* HLE hooks: sprite setters (C-2 batch 4). One area of the hook table, joined in registry.c;
 * the shared helpers and the HleDef row format are in hle_util.h. */
#include "hle_util.h"

/* ---- sprite setters: 0x080028C4, 0x08002DEC..0x0800309C (core_oam_rom.c) ---- */

/* A SpriteObj is 0x38 bytes at obj + ((obj[2] >> 4) << 4). struct RomSpriteObj
 * matches it to +0x17; from +0x18 it holds host pointers, so the wrappers copy
 * the fields between GBA RAM and a host struct. */
#define SPRITE_SIZE 0x38u
_Static_assert(offsetof(struct RomSpriteObj, flags16) == 0x16, "RomSpriteObj layout");

static uint32_t rd32h(const uint8_t* h) { uint32_t v; memcpy(&v, h, 4); return v; }
static void wr32h(uint8_t* h, uint32_t v) { memcpy(h, &v, 4); }

static void sprite_load(const uint8_t* h, struct RomSpriteObj* s) {
    memcpy(s, h, 0x18);
    s->spriteData = (const u8*) (uintptr_t) rd32h(h + 0x18);
    s->curFrameTiles = (const u8*) (uintptr_t) rd32h(h + 0x1C);
    s->frameMeta[0] = rd32h(h + 0x20);
    s->frameMeta[1] = rd32h(h + 0x24);
    s->lastTileOffset = (s32) rd32h(h + 0x28);
    s->subOamMask = rd32h(h + 0x2C);
    s->field30 = rd32h(h + 0x30);
    s->customPalettePtr = (const u16*) (uintptr_t) rd32h(h + 0x34);
}

static void sprite_store(uint8_t* h, const struct RomSpriteObj* s) {
    memcpy(h, s, 0x18);
    wr32h(h + 0x18, (uint32_t) (uintptr_t) s->spriteData);
    wr32h(h + 0x1C, (uint32_t) (uintptr_t) s->curFrameTiles);
    wr32h(h + 0x20, s->frameMeta[0]);
    wr32h(h + 0x24, s->frameMeta[1]);
    wr32h(h + 0x28, (uint32_t) s->lastTileOffset);
    wr32h(h + 0x2C, s->subOamMask);
    wr32h(h + 0x30, s->field30);
    wr32h(h + 0x34, (uint32_t) (uintptr_t) s->customPalettePtr);
}

/* ldrb r3, [obj, #2]; lsrs/lsls #4; adds r3, r3, obj: r3 = the SpriteObj, NZCV of the add */
static uint8_t* sprite_begin(Emu* emu, EmuCpu* c, uint32_t obj, struct RomSpriteObj* s) {
    uint8_t* o = ram_ptr(emu, obj, 3);
    if (!o) return NULL;
    uint32_t off = o[2] & 0xF0u;
    uint8_t* h = ram_ptr(emu, obj + off, SPRITE_SIZE);
    if (!h) return NULL;
    sprite_load(h, s);
    c->r[3] = obj + off;
    c->cpsr = flags_add(c->cpsr, off, obj);
    return h;
}

static int sprite_end(EmuCpu* c, uint8_t* h, const struct RomSpriteObj* s, void* user) {
    sprite_store(h, s);
    if (MUTATE(user)) h[0x15] ^= 0x40u;
    c->r[15] = c->r[14];
    return 12;
}

/* the mosaic register shadow: halfword +2 of [sl+8] */
static uint16_t* mosaic_reg(Emu* emu, EmuCpu* c) {
    uint8_t* sl = ram_ptr(emu, c->r[10] + 8, 4);
    if (!sl) return NULL;
    uint32_t a = rd32h(sl) + 2;
    return (a & 1) ? NULL : (uint16_t*) (void*) ram_ptr(emu, a, 2);
}

/* 0x080028C4 SpriteObj_InitFromData(r5 = the SpriteObj itself, r0 = archive) */
static int hle_sprite_init(Emu* emu, EmuCpu* c, void* user) {
    uint8_t* h = c->r[0] ? ram_ptr(emu, c->r[5], SPRITE_SIZE) : NULL;
    if (!h) return -1;
    struct RomSpriteObj s;
    sprite_load(h, &s);
    RomSpriteObjInit(&s, (const u8*) (uintptr_t) c->r[0]);
    c->cpsr = nz(flags_add(c->cpsr, c->r[0], 4), 8);  /* adds r0, #4 ... movs r0, #8 */
    c->r[0] = 8;
    return sprite_end(c, h, &s, user) + 10;
}

static int hle_sprite_set_palette(Emu* emu, EmuCpu* c, void* user) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    RomSpriteObjSetPaletteIndex(&s, (u8) c->r[0]);
    return sprite_end(c, h, &s, user);
}

static int hle_sprite_get_palette(Emu* emu, EmuCpu* c, void* user) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[0], &s);
    if (!h) return -1;
    c->r[0] = RomSpriteObjGetPaletteIndex(&s) ^ (MUTATE(user) ? 1u : 0u);
    return sprite_end(c, h, &s, NULL);
}

static int hle_sprite_set_anim(Emu* emu, EmuCpu* c, void* user) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    RomSpriteObjSetAnimIndex(&s, (u8) c->r[0]);
    return sprite_end(c, h, &s, user);
}

/* 0x08002E20 SetPaletteBank(r1 = bank bits; 0x08002E1C passes 0xF0). r1 is ORed in
 * unmasked: r0 is the whole 32-bit result, the byte store keeps its low 8 bits. */
static int sprite_bank(Emu* emu, EmuCpu* c, void* user, uint32_t bits) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    uint32_t kept = s.attr2Hi & 0x0Fu;
    RomSpriteObjSetPaletteBankRaw(&s, (u8) bits);
    c->r[0] = kept | bits, c->r[1] = bits, c->r[2] = 0xF0;
    c->cpsr = nz(c->cpsr, c->r[0]);
    return sprite_end(c, h, &s, user);
}
static int hle_sprite_bank_max(Emu* e, EmuCpu* c, void* u) { return sprite_bank(e, c, u, 0xF0u); }
static int hle_sprite_bank(Emu* e, EmuCpu* c, void* u) { return sprite_bank(e, c, u, c->r[1]); }

static int hle_sprite_get_bank(Emu* emu, EmuCpu* c, void* user) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[0], &s);
    if (!h) return -1;
    c->r[0] = s.attr2Hi;
    c->r[1] = RomSpriteObjGetPaletteBank(&s) ^ (MUTATE(user) ? 0x10u : 0u);
    c->cpsr = nz(c->cpsr, c->r[1]);
    return sprite_end(c, h, &s, NULL);
}

static int hle_sprite_clear_bank(Emu* emu, EmuCpu* c, void* user) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    RomSpriteObjClearPaletteBank(&s);
    c->r[0] = s.attr2Hi, c->r[1] = 0xF0;
    c->cpsr = nz(c->cpsr, c->r[0]);
    return sprite_end(c, h, &s, user);
}

/* r0 = status (bits 6-7 cleared while a delay runs), r1 = r2 = anim index; flags of cmp delay, #0 */
static int hle_sprite_frame_status(Emu* emu, EmuCpu* c, void* user) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    uint32_t v = RomSpriteObjGetAnimFrameStatus(&s) ^ (MUTATE(user) ? 1u : 0u);
    c->cpsr = flags_cmp(c->cpsr, s.animDelay, 0);
    if (s.animDelay) c->cpsr = nz(c->cpsr, v);
    c->r[0] = v, c->r[1] = c->r[2] = s.animIndex;
    return sprite_end(c, h, &s, NULL);
}

static int hle_sprite_priority(Emu* emu, EmuCpu* c, void* user) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    uint32_t v = c->r[0], kept = s.attr2Hi & ~0x0Cu;
    RomSpriteObjSetPriority(&s, (u8) v);
    c->r[0] = v << 2, c->r[1] = kept | (v << 2), c->r[2] = 0xC;
    c->cpsr = set_cv(nz(c->cpsr, c->r[1]), (v >> 30) & 1u, !!(c->cpsr & EMU_CPSR_V));  /* C of lsls r0, #2 */
    return sprite_end(c, h, &s, user);
}

static int sprite_anim_flags(Emu* emu, EmuCpu* c, void* user, bool pause) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    if (pause) RomSpriteObjPauseAnim(&s);
    else RomSpriteObjResumeAnim(&s);
    c->r[0] = s.flags, c->r[1] = 4;
    c->cpsr = nz(c->cpsr, c->r[0]);
    return sprite_end(c, h, &s, user);
}
static int hle_sprite_pause(Emu* e, EmuCpu* c, void* u) { return sprite_anim_flags(e, c, u, true); }
static int hle_sprite_resume(Emu* e, EmuCpu* c, void* u) { return sprite_anim_flags(e, c, u, false); }

static int hle_sprite_set_flash(Emu* emu, EmuCpu* c, void* user) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    RomSpriteObjSetFlashColor(&s, (u16) c->r[0]);
    return sprite_end(c, h, &s, user);
}

static int hle_sprite_get_flash(Emu* emu, EmuCpu* c, void* user) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[0], &s);
    if (!h) return -1;
    c->r[0] = RomSpriteObjGetFlashColor(&s) ^ (MUTATE(user) ? 1u : 0u);
    return sprite_end(c, h, &s, NULL);
}

static int hle_sprite_clear_flash(Emu* emu, EmuCpu* c, void* user) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    RomSpriteObjSetFlashColor(&s, 0);
    c->r[0] = 0;
    c->cpsr = nz(c->cpsr, 0);
    return sprite_end(c, h, &s, user);
}

/* DisableMosaic's registers: r1 = attr0Hi, r0 = 0x10 */
static int sprite_mosaic_off(Emu* emu, EmuCpu* c, void* user) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    RomSpriteObjSetMosaic(&s, 0);
    c->r[0] = 0x10, c->r[1] = s.attr0Hi;
    c->cpsr = nz(c->cpsr, c->r[1]);
    return sprite_end(c, h, &s, user);
}

/* EnableMosaic(r0 = size, r2 = attr bits); 0 in either is DisableMosaic */
static int sprite_mosaic_on(Emu* emu, EmuCpu* c, void* user, uint32_t size, uint32_t bits) {
    if (!size || !bits) {
        c->r[0] = size;
        return sprite_mosaic_off(emu, c, user);
    }
    uint16_t* reg = mosaic_reg(emu, c);
    struct RomSpriteObj s;
    uint8_t* h = reg ? sprite_begin(emu, c, c->r[5], &s) : NULL;
    if (!h) return -1;
    uint16_t old = *reg;
    RomSpriteObjEnableMosaic(&s, reg, size, bits);
    if (MUTATE(user)) *reg ^= 0x100u;
    c->r[0] = size << 8;
    c->r[1] = (old & 0xFFu) | (size << 8);
    c->r[2] = 0xFF00;
    c->r[3] = rd32h(ram_ptr(emu, c->r[10] + 8, 4));
    c->cpsr = set_cv(nz(c->cpsr, c->r[1]), 0, !!(c->cpsr & EMU_CPSR_V));  /* lsls r2, #8: C = 0 */
    return sprite_end(c, h, &s, NULL) + 10;
}
static int hle_sprite_mosaic_on(Emu* e, EmuCpu* c, void* u) { return sprite_mosaic_on(e, c, u, c->r[0], c->r[2]); }
static int hle_sprite_mosaic_hv(Emu* e, EmuCpu* c, void* u) {
    c->r[1] <<= 4;  /* lsls r1, #4; orrs r0, r1; movs r2, #0x10 */
    c->r[2] = 0x10;
    return sprite_mosaic_on(e, c, u, c->r[0] | c->r[1], 0x10);
}
static int hle_sprite_mosaic_off(Emu* e, EmuCpu* c, void* u) { return sprite_mosaic_off(e, c, u); }

/* r0 = mosaic size (shadow >> 8), r2 = attr0Hi & 0x10, r1 = 0xFF, r3 = [sl+8] */
static int hle_sprite_get_mosaic(Emu* emu, EmuCpu* c, void* user) {
    uint16_t* reg = mosaic_reg(emu, c);
    struct RomSpriteObj s;
    uint8_t* h = reg ? sprite_begin(emu, c, c->r[0], &s) : NULL;
    if (!h) return -1;
    u8 en = 0;
    c->r[0] = RomSpriteObjGetMosaic(&s, reg, &en) ^ (MUTATE(user) ? 1u : 0u);
    c->r[1] = 0xFF, c->r[2] = en;
    c->r[3] = rd32h(ram_ptr(emu, c->r[10] + 8, 4));
    c->cpsr = set_cv(nz(c->cpsr, c->r[0]), 0, !!(c->cpsr & EMU_CPSR_V));
    return sprite_end(c, h, &s, NULL);
}

static int hle_sprite_set_flip(Emu* emu, EmuCpu* c, void* user) {
    /* above 3 the asm keeps only bits 4..5 in flags16 (ands r2, r1); the C does too since cprep3 A8 */
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    RomSpriteObjSetFlip(&s, (u8) c->r[0]);
    bool carry = (c->r[0] >> 28) & 1u;  /* lsls r0, r0, #4; the logical ops after it keep C */
    c->r[2] = (c->r[0] << 4) & 0x30u, c->r[0] = 0x30, c->r[1] = s.flags16 & 0xFFu;
    c->cpsr = set_cv(nz(c->cpsr, c->r[1]), carry, !!(c->cpsr & EMU_CPSR_V));
    return sprite_end(c, h, &s, user);
}

static int hle_sprite_get_flip(Emu* emu, EmuCpu* c, void* user) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[0], &s);
    if (!h) return -1;
    c->r[0] = RomSpriteObjGetFlip(&s) ^ (MUTATE(user) ? 1u : 0u), c->r[1] = 0x30;
    c->cpsr = set_cv(nz(c->cpsr, c->r[0]), 0, !!(c->cpsr & EMU_CPSR_V));
    return sprite_end(c, h, &s, NULL);
}

static int sprite_suboam(Emu* emu, EmuCpu* c, void* user, bool set) {
    if (c->r[0] >= 32) return -1;
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    if (set) RomSpriteObjSetSubOamBit(&s, c->r[0]);
    else RomSpriteObjClearSubOamBit(&s, c->r[0]);
    c->r[1] = 0x80000000u >> c->r[0], c->r[0] = s.subOamMask;
    c->cpsr = set_cv(nz(c->cpsr, c->r[0]), 0, !!(c->cpsr & EMU_CPSR_V));
    return sprite_end(c, h, &s, user);
}
static int hle_sprite_suboam_set(Emu* e, EmuCpu* c, void* u) { return sprite_suboam(e, c, u, true); }
static int hle_sprite_suboam_clear(Emu* e, EmuCpu* c, void* u) { return sprite_suboam(e, c, u, false); }

/* 0x0800309C SetPaletteBankIdx(r0 = bank; r0 << 4 is ORed in unmasked) */
static int hle_sprite_bank_idx(Emu* emu, EmuCpu* c, void* user) {
    struct RomSpriteObj s;
    uint8_t* h = sprite_begin(emu, c, c->r[5], &s);
    if (!h) return -1;
    uint32_t v = c->r[0], kept = s.attr2Hi & 0x0Fu;
    RomSpriteObjSetPaletteBank(&s, (u8) v);
    c->r[0] = v << 4, c->r[1] = kept | (v << 4), c->r[2] = 0xF0;
    c->cpsr = set_cv(nz(c->cpsr, c->r[1]), (v >> 28) & 1u, !!(c->cpsr & EMU_CPSR_V));  /* C of lsls r0, #4 */
    return sprite_end(c, h, &s, user);
}

const HleDef hle_defs_sprites[] = {
    { "SpriteObj_InitFromData", 0x080028C4u, 0, 0x61A83004u, hle_sprite_init, { 0x080028F0u }, false, true },
    { "SpriteObj_SetPaletteIndex", 0x08002DECu, 0, 0x091B78ABu, hle_sprite_set_palette, { 0x08002DF6u }, false, true },
    { "SpriteObj_GetPaletteIndex", 0x08002DF8u, 0, 0x091B7883u, hle_sprite_get_palette, { 0x08002E02u }, false, false },
    { "SpriteObj_SetAnimIndex", 0x08002E04u, 0, 0x091B78ABu, hle_sprite_set_anim, { 0x08002E0Eu }, false, false },
    { "SpriteObj_SetAnimIndex_Alt", 0x08002E10u, 0, 0x091B78ABu, hle_sprite_set_anim, { 0x08002E1Au }, false, true },
    { "SpriteObj_SetPaletteBankMax", 0x08002E1Cu, 0, 0xE7FF21F0u, hle_sprite_bank_max, { 0x08002E32u }, false, false },
    { "SpriteObj_SetPaletteBank", 0x08002E20u, 0, 0x091B78ABu, hle_sprite_bank, { 0x08002E32u }, false, false },
    { "SpriteObj_GetPaletteBank", 0x08002E34u, 0, 0x091B7883u, hle_sprite_get_bank, { 0x08002E42u }, false, false },
    { "SpriteObj_ClearPaletteBank", 0x08002E44u, 0, 0x091B78ABu, hle_sprite_clear_bank, { 0x08002E54u }, false, false },
    { "SpriteObj_GetAnimFrameStatus", 0x08002E56u, 0, 0x091B78ABu, hle_sprite_frame_status, { 0x08002E6Eu }, false, false },
    { "SpriteObj_SetPriority", 0x08002E80u, 0, 0x091B78ABu, hle_sprite_priority, { 0x08002E94u }, false, true },
    { "SpriteObj_PauseAnim", 0x08002E96u, 0, 0x091B78ABu, hle_sprite_pause, { 0x08002EAAu }, false, true },
    { "SpriteObj_ResumeAnim", 0x08002EACu, 0, 0x091B78ABu, hle_sprite_resume, { 0x08002EC0u }, false, false },
    { "SpriteObj_SetFlashColor", 0x08002F22u, 0, 0x091B78ABu, hle_sprite_set_flash, { 0x08002F2Cu }, false, false },
    { "SpriteObj_GetFlashColor", 0x08002F2Eu, 0, 0x091B7883u, hle_sprite_get_flash, { 0x08002F38u }, false, false },
    { "SpriteObj_ClearFlashColor", 0x08002F3Au, 0, 0x091B78ABu, hle_sprite_clear_flash, { 0x08002F46u }, false, true },
    { "SpriteObj_SetMosaicHV", 0x08002F48u, 0, 0x43080109u, hle_sprite_mosaic_hv, { 0x08002F7Cu, 0x08002F8Eu }, false, true },
    { "SpriteObj_EnableMosaic", 0x08002F54u, 0, 0xD0124212u, hle_sprite_mosaic_on, { 0x08002F7Cu, 0x08002F8Eu }, false, false },
    { "SpriteObj_DisableMosaic", 0x08002F7Eu, 0, 0x091B78ABu, hle_sprite_mosaic_off, { 0x08002F8Eu }, false, false },
    { "SpriteObj_GetMosaic", 0x08002F90u, 0, 0x091B7883u, hle_sprite_get_mosaic, { 0x08002FAAu }, false, false },
    { "SpriteObj_SetFlip", 0x08002FAEu, 0, 0x091B78ABu, hle_sprite_set_flip, { 0x08002FCEu }, false, true },
    { "SpriteObj_GetFlip", 0x08002FD0u, 0, 0x091B7883u, hle_sprite_get_flip, { 0x08002FE0u }, false, false },
    { "SpriteObj_SetSubOamBit", 0x08003010u, 0, 0x091B78ABu, hle_sprite_suboam_set, { 0x08003024u }, false, false },
    { "SpriteObj_ClearSubOamBit", 0x08003026u, 0, 0x091B78ABu, hle_sprite_suboam_clear, { 0x0800303Au }, false, false },
    { "SpriteObj_SetPaletteBankIdx", 0x0800309Cu, 0, 0x091B78ABu, hle_sprite_bank_idx, { 0x080030B0u }, false, false },
};
const int hle_n_sprites = (int) (sizeof hle_defs_sprites / sizeof hle_defs_sprites[0]);

/* --hle-fuzz inputs for this area's functions: n = the name, c = the registers
 * (r0-r7 random already), sl = the toolkit pointer of the last real call. */
void hle_fuzz_sprites(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    (void) emu, (void) n, (void) c, (void) sl;
    /* batch 4: a SpriteObj at FUZZ_SCRATCH + 0x600 (+ 0..0xF0 by its offset nibble) */
    if (!strncmp(n, "SpriteObj_", 10)) {
        uint32_t obj = FUZZ_SCRATCH + 0x600;
        for (uint32_t k = 0; k < 0x140; k += 4) emu_write32(emu, obj + k, frand());
        if (frand() & 1) emu_write8(emu, obj + 2, (uint8_t) (emu_read8(emu, obj + 2) & 0x0F));  /* offset 0 */
        c->r[5] = obj;
        uint32_t k = frand() % 4;
        if (strstr(n, "Get")) {
            c->r[0] = obj;
            return;
        }
        /* one in four out of range, half of those any 32-bit value */
        if (strstr(n, "Priority") || strstr(n, "Flip")) c->r[0] = k ? frand() % 4 : frand() & 1 ? frand() : frand() % 8;
        if (strstr(n, "BankIdx")) c->r[0] = k ? frand() % 16 : frand() & 1 ? frand() : frand() % 32;
        if (!strcmp(n, "SpriteObj_SetPaletteBank")) c->r[1] = k ? (frand() % 16) << 4 : frand() & 1 ? frand() : frand() & 0x1FF;
        if (strstr(n, "SubOam")) c->r[0] = k ? frand() % 32 : frand() % 64;
        if (strstr(n, "Mosaic") && !strstr(n, "Get")) {
            c->r[0] = k == 0 ? 0 : frand() % 16;
            c->r[1] = frand() % 16;
            c->r[2] = k == 1 ? 0 : k == 2 ? 0x10 : frand();
        }
        if (strstr(n, "Init")) c->r[0] = k ? 0x08000000u + (frand() & 0x7FFFFCu) : 0;
        return;
    }
}
