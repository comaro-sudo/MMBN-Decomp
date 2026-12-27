/* HLE hooks: Custom Screen hand, deck and selection leaves, the Program Advance
 * matchers, the side countdown and CopyHalfwords (C-3 batch 2, "N5" in
 * plan/decomp/07-batch-survey.md). One area of the hook table, joined in
 * registry.c; the shared helpers and the HleDef row format are in hle_util.h.
 *
 * Functions that call others are modelled with the m_* helpers below: each does
 * what its function does to the registers, flags and stack, so a caller's stale
 * stack words come out as the asm leaves them. The RAM results come from the
 * decomp/src/modern/ C.
 *
 * Not hooked: 0x08020306 (BN4_PICK_GATE) calls the unhooked 0x080085F4 for every
 * chip but 0x1FF. */
#include "hle_util.h"

_Static_assert(sizeof(struct RomPaRecipe) == 14, "PA recipe");

#define DECK 0x0203BE80u
#define DARK_POOL 0x0203DB70u
#define HAND_STATE 0x02036440u   /* the custom state; also the "extra" pool */
#define SCRATCH_DECK 0x0203AC30u
#define USED_SOULS 0x0203BF88u
#define EXTRA_COUNT 0x0203F6D0u
#define DARK_COUNT 0x020364A8u
#define HAND_TILES 0x02036170u
#define PAL_MAP 0x020362F8u
#define BUTTON_MAP 0x02036384u
#define CHIP_TABLE 0x080197ECu
#define CHIP_IDS 0x400u

/* --hle-fuzz inputs of this batch: 0x02023000..0x020233FF */
#define N5_SCRATCH 0x02023000u

/* Cycles per call: --hle probe of the asm (BM battle and RS forced, 2026-12-26;
 * docs/tests/hle-c3-b2.md): medians, or the mean of the two runs where the median
 * is past the probe's 512-cycle buckets. "est." = no run reaches it. */
#define CYC_FILL 145
#define CYC_SOUL_BIT 30        /* est. */
#define CYC_REG_FLAG 30        /* est. */
#define CYC_CODE_TILE 29
#define CYC_DEAL 1600
#define CYC_HAND_HAS 160
#define CYC_PALETTES 970
#define CYC_NAME_BANK 38
#define CYC_SHUFFLE_UNPICKED 4000  /* est. */
#define CYC_PREPARE 6000           /* est. */
#define CYC_WRITE_BACK 800         /* est. */
#define CYC_RECOMPUTE 1470
#define CYC_SOUL_KIND 50
#define CYC_HAND_OR_SPECIAL 61
#define CYC_REFILL 40          /* est. */
#define CYC_SLOT_READ 35
#define CYC_CONSUME 250        /* est. */
#define CYC_SHIFT 200          /* est. */
#define CYC_COMPACT 250        /* est. */
#define CYC_SCAN 56
#define CYC_BUTTON 123
#define CYC_UNITE 420
#define CYC_ARROW 42
#define CYC_COUNT_DOWN 20      /* est. */
#define CYC_SCALE 30           /* est. */
#define CYC_PA_ROW 100         /* est. */
#define CYC_PA_LISTED 70       /* est. */
#define CYC_COPY_BASE 100
#define CYC_COPY_HALF 12

static uint32_t rd8(Emu* e, uint32_t a) { return emu_read8(e, a) & 0xFFu; }
static uint32_t rd16(Emu* e, uint32_t a) { return emu_read16(e, a) & 0xFFFFu; }
static uint32_t rd32(Emu* e, uint32_t a) { return emu_read32(e, a); }
static uint8_t* ewram_base(Emu* e) { return ram_ptr(e, 0x02000000u, 0x40000u); }
static bool in_ewram(uint32_t a, uint32_t len) { return a >= 0x02000000u && a < 0x02040000u && len <= 0x02040000u - a; }
static uint32_t nzcv(uint32_t cpsr, int n, int z, int c, int v) {
    cpsr &= ~0xF0000000u;
    if (n) cpsr |= EMU_CPSR_N;
    if (z) cpsr |= EMU_CPSR_Z;
    return set_cv(cpsr, c, v);
}
/* cmp of two equal values: Z and C */
static uint32_t flags_eq(uint32_t cpsr) { return nzcv(cpsr, 0, 1, 1, 0); }
/* push {regs.., lr} below *c's sp (sp itself is left alone) */
static void push_regs(Emu* e, const EmuCpu* c, unsigned mask, bool lr) {
    uint32_t w[9];
    int n = 0;
    for (int r = 0; r < 8; ++r)
        if (mask & (1u << r)) w[n++] = c->r[r];
    if (lr) w[n++] = c->r[14];
    push_words(e, c->r[13], w, n);
}
static const uint16_t* half_ptr(Emu* e, uint32_t a, uint32_t len) { return (const uint16_t*) (const void*) ram_ptr(e, a, len); }

/* ---- 0x0801EF4C: the chip of the slot at [r5 + r0] ---- */

/* r5 readable up to the slot's two bytes, and an even entry (ldrh at entry) */
static bool ef4c_ok(Emu* e, uint32_t r5, uint32_t off) {
    return off < 0x100u && ram_ptr(e, r5, off + 2) && !(rd8(e, r5 + off) & 1u);
}

static void m_ef4c(Emu* e, EmuCpu* c) {
    push_regs(e, c, 1u << 1 | 1u << 2 | 1u << 5, true);
    uint32_t r5 = c->r[5], off = c->r[0];
    u8 dark = 0;
    u16 chip = RomCustomSlotReadChip(ram_ptr(e, r5, off + 2), (u8) off, half_ptr(e, DECK, 0x100),
                                     half_ptr(e, DARK_POOL, 0x100), half_ptr(e, HAND_STATE, 0x100), &dark);
    c->r[0] = chip;
    c->cpsr = dark ? nzcv(c->cpsr, 0, 0, 1, 0) : flags_eq(c->cpsr);
}

static int hle_slot_read(Emu* e, EmuCpu* c, void* user) {
    uint32_t ret = c->r[14];
    if (!ef4c_ok(e, c->r[5], c->r[0])) return -1;
    m_ef4c(e, c);
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[15] = ret;
    return CYC_SLOT_READ;
}

/* ---- 0x0801FAB8: the chip of picked entry [r5 + r2] (below 0x20: special chip 0x160 + n) ---- */

static bool fab8_ok(Emu* e, uint32_t r5, uint32_t field) {
    if (field >= 0x100u || !ram_ptr(e, r5, field + 1)) return false;
    uint32_t v = rd8(e, r5 + field);
    return v < 0x20u || ef4c_ok(e, r5, v);
}

static void m_fab8(Emu* e, EmuCpu* c) {
    push_regs(e, c, 0, true);
    uint32_t r5 = c->r[5], field = c->r[2];
    uint32_t v = rd8(e, r5 + field);
    u16 chip = RomCustomReadHandOrSpecialChip(ram_ptr(e, r5, 0x102), (u8) field, half_ptr(e, DECK, 0x100),
                                              half_ptr(e, DARK_POOL, 0x100), half_ptr(e, HAND_STATE, 0x100), NULL);
    c->r[0] = v;
    if (v < 0x20u) {
        c->cpsr = flags_add(c->cpsr, v + 0x61u, 0xFFu);
    } else {
        EmuCpu in = *c;
        in.r[13] -= 4;
        in.r[14] = 0x0801FAC5u;
        m_ef4c(e, &in);
        c->cpsr = in.cpsr;
        c->r[14] = in.r[14];
    }
    c->r[0] = chip;
}

static int hle_hand_or_special(Emu* e, EmuCpu* c, void* user) {
    uint32_t ret = c->r[14];
    if (!fab8_ok(e, c->r[5], c->r[2])) return -1;
    m_fab8(e, c);
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[15] = ret;
    return CYC_HAND_OR_SPECIAL;
}

/* ---- 0x0801FACC: Z = chip r1 is a Soul's pseudo-chip (record byte 7 == 0x0F) ---- */

static void chip_record(Emu* e, uint32_t id, struct RomChipRecord44* rec) {
    uint8_t* p = (uint8_t*) rec;
    for (uint32_t i = 0; i < sizeof *rec; ++i) p[i] = (uint8_t) rd8(e, CHIP_TABLE + 0x2Cu * id + i);
}

static void m_facc(Emu* e, EmuCpu* c) {
    push_regs(e, c, 7u, true);
    struct RomChipRecord44 rec;
    chip_record(e, c->r[1], &rec);
    u32 soul = RomCustomChipIsSoulKind(&rec);
    c->cpsr = flags_cmp(c->cpsr, rec.subKind, 0x0Fu);
    c->cpsr = (c->cpsr & ~EMU_CPSR_Z) | (soul ? EMU_CPSR_Z : 0);
    c->r[14] = 0x0801FAD5u;
}

static int hle_soul_kind(Emu* e, EmuCpu* c, void* user) {
    uint32_t ret = c->r[14];
    if (c->r[1] >= CHIP_IDS) return -1;
    m_facc(e, c);
    if (MUTATE(user)) c->cpsr ^= EMU_CPSR_Z;
    c->r[15] = ret;
    return CYC_SOUL_KIND;
}

/* ---- 0x0801F9E0: grey out the hand slots that no longer fit the picked chips (r5) ---- */

static int hle_recompute(Emu* e, EmuCpu* c, void* user) {
    uint32_t r5 = c->r[5], sp = c->r[13], ret = c->r[14];
    uint8_t* st = ram_ptr(e, r5, 0x102);
    if (!st || sp - 0x80u < 0x03000000u) return -1;
    uint32_t pick = st[0x12];
    /* 5 picks: the asm reads two locals it never wrote (stale stack), the C does not */
    if (pick >= 5u) return -1;
    for (uint32_t i = 0; i < pick; ++i)
        if (!fab8_ok(e, r5, 0x48u + i)) return -1;
    for (uint32_t i = 0; i < 10; ++i)
        if (!ef4c_ok(e, r5, 0x20u + 2 * i)) return -1;

    /* the C's inputs, from the state before any write */
    u16 picked[5] = { 0 }, hand[10];
    u8 soul[5] = { 0 }, flags[10];
    for (uint32_t i = 0; i < pick; ++i) {
        picked[i] = RomCustomReadHandOrSpecialChip(st, (u8) (0x48u + i), half_ptr(e, DECK, 0x100),
                                                   half_ptr(e, DARK_POOL, 0x100), half_ptr(e, HAND_STATE, 0x100), NULL);
        struct RomChipRecord44 rec;
        chip_record(e, picked[i] & 0x1FFu, &rec);
        soul[i] = (u8) RomCustomChipIsSoulKind(&rec);
    }
    for (uint32_t i = 0; i < 10; ++i) {
        hand[i] = RomCustomSlotReadChip(st, (u8) (0x20u + 2 * i), half_ptr(e, DECK, 0x100),
                                        half_ptr(e, DARK_POOL, 0x100), half_ptr(e, HAND_STATE, 0x100), NULL);
        flags[i] = st[0x21u + 2 * i];
    }
    RomCustomRecomputeSelectable(picked, soul, pick, hand, flags);

    /* the asm's registers and frame: push {r4, r6, r7, lr}; sub sp, #0x10 */
    push_regs(e, c, 1u << 4 | 1u << 6 | 1u << 7, true);
    uint32_t f = sp - 32, mask = rd32(e, 0x0801FD7Cu);
    EmuCpu in = *c;
    in.r[13] = f;
    emu_write32(e, f + 8, 2);
    in.r[3] = pick;
    if (pick) {
        emu_write32(e, f + 8, 0);
        emu_write32(e, f + 0xC, 0);
        in.r[2] = 0x47u + pick;
        bool found = false;
        while (!found) {
            in.r[14] = 0x0801FA07u;
            m_fab8(e, &in);
            in.r[1] = mask & in.r[0];
            in.r[14] = 0x0801FA0Fu;
            m_facc(e, &in);
            if (!(in.cpsr & EMU_CPSR_Z)) found = true;
            else {
                --in.r[2];
                if (!--in.r[3]) {
                    emu_write32(e, f + 8, 2);
                    break;
                }
            }
        }
        if (found) {
            emu_write32(e, f, in.r[1]);
            emu_write32(e, f + 4, in.r[0] >> 9);
            while (--in.r[3]) {
                --in.r[2];
                in.r[14] = 0x0801FA2Du;
                m_fab8(e, &in);
                in.r[6] = in.r[0];
                in.r[1] = mask & in.r[0];
                in.r[14] = 0x0801FA37u;
                m_facc(e, &in);
                if (in.cpsr & EMU_CPSR_Z) continue;
                if (rd32(e, f) != in.r[1]) emu_write32(e, f + 8, 1);
                uint32_t code = in.r[6] >> 9, locked = rd32(e, f + 4);
                if (locked == 0x1Au) emu_write32(e, f + 4, code), locked = code;
                if (code != 0x1Au && locked != code) emu_write32(e, f + 0xC, 1);
                in.r[1] = code;
            }
        }
    }
    uint32_t state = rd32(e, f + 8), r0 = 0, r1 = 0;
    in.r[2] = mask;
    for (uint32_t off = 0x20u; off < 0x34u; off += 2) {
        in.r[0] = off;
        in.r[14] = 0x0801FA69u;
        m_ef4c(e, &in);
        uint32_t chip = in.r[0];
        r0 = chip;
        uint32_t fl = st[off + 1];
        if (fl & 8u) {
            r1 = 8;
        } else if (state == 2u) {
            r1 = 2;
        } else if (!state && (r0 & mask) == rd32(e, f)) {
            r0 &= mask, r1 = rd32(e, f);
        } else {
            if (!state) r0 &= mask;
            r1 = rd32(e, f + 0xC);
            if (!r1) r0 = chip >> 9, r1 = rd32(e, f + 4);
        }
        st[off + 1] = flags[(off - 0x20u) / 2];
        in.r[1] = r1;  /* 0x0801EF4C pushes it on the next pass */
    }
    if (MUTATE(user)) st[0x21] ^= 1;
    c->r[0] = r0;
    c->r[1] = r1;
    c->r[2] = mask;
    c->r[3] = 0x34u;
    c->r[14] = 0x0801FA69u;
    c->cpsr = flags_eq(c->cpsr);
    c->r[15] = ret;
    return CYC_RECOMPUTE;
}

/* ---- 0x080202A4: how many hand slots to refill (r5); may set bit 15 of [r5+0x20] ---- */

static bool refill_ok(Emu* e, const EmuCpu* c) {
    uint32_t r5 = c->r[5];
    if (!ram_ptr(e, r5, 0x22) || (r5 & 1u)) return false;
    uint32_t hand = rd8(e, r5 + 0x11), rem = rd8(e, r5 + 0x15);
    uint32_t avail = rem >= hand ? hand : rem;
    if (rd8(e, r5 + 0x12) > avail) return false;  /* the asm goes negative, the C returns 0 */
    return in_ewram(rd32(e, c->r[10] + 0x18u), 0x18);
}

static void m_202a4(Emu* e, EmuCpu* c) {
    push_regs(e, c, 0, true);
    uint32_t r5 = c->r[5];
    uint32_t hand = rd8(e, r5 + 0x11), rem = rd8(e, r5 + 0x15), picked = rd8(e, r5 + 0x12);
    uint32_t avail = rem >= hand ? hand : rem;
    uint32_t reg = rd8(e, rd32(e, c->r[10] + 0x18u) + 0x17u);
    uint32_t s0 = rd16(e, r5 + 0x20);
    u8 locked = 0;
    u32 count = RomCustomComputeRefillCount((u8) hand, (u8) rem, (u8) picked, (u8) reg, (s0 & 0x200u) != 0, &locked);
    if (locked) emu_write16(e, r5 + 0x20, (uint16_t) (s0 | 0x8000u));
    c->r[1] = picked;
    if (avail == picked) {
        c->cpsr = flags_eq(c->cpsr);
    } else {
        c->r[3] = reg;
        if (!reg) {
            c->cpsr = flags_eq(c->cpsr);
        } else {
            c->r[1] = s0;
            c->r[2] = 0x200u;
            if (s0 & 0x200u) {
                c->cpsr = nzcv(c->cpsr, 0, 0, 0, 0);
            } else {
                c->r[1] = s0 | 0x8000u;
                c->r[2] = 0x8000u;
                c->cpsr = flags_cmp(c->cpsr, avail - picked, 1);
            }
        }
    }
    c->r[0] = count;
}

static int hle_refill_count(Emu* e, EmuCpu* c, void* user) {
    uint32_t ret = c->r[14];
    if (!refill_ok(e, c)) return -1;
    m_202a4(e, c);
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[15] = ret;
    return CYC_REFILL;
}

/* ---- 0x08000982 CopyHalfwords(r0 = src, r1 = dst, r2 = bytes): BIOS CpuSet ---- */

static void copy_halves(Emu* e, uint32_t src, uint32_t dst, uint32_t n) {
    for (uint32_t i = 0; i < n; ++i) emu_write16(e, dst + 2 * i, (uint16_t) rd16(e, src + 2 * i));
}

static void m_copy_halfwords(Emu* e, EmuCpu* c) {
    push_regs(e, c, 0xFu, true);
    uint32_t len = c->r[2];
    copy_halves(e, c->r[0], c->r[1], len >> 1);
    uint32_t f = nz(c->cpsr, len >> 1);
    c->cpsr = set_cv(f, (int) (len & 1u), !!(f & EMU_CPSR_V));
    c->r[14] = 0x0800098Fu;
}

static int hle_copy_halfwords(Emu* e, EmuCpu* c, void* user) {
    uint32_t src = c->r[0], dst = c->r[1], len = c->r[2], sp = c->r[13], ret = c->r[14];
    uint32_t n = len >> 1;
    if (((src | dst) & 1u) || len >= 0x40000u) return -1;
    if (n) {
        if (!ram_ptr(e, dst, 2 * n)) return -1;  /* VRAM, OAM, PRAM: not modelled */
        bool rom = src >= 0x08000000u && src < 0x0A000000u - 2 * n;
        if (!rom && !ram_ptr(e, src, 2 * n)) return -1;
        if (dst < sp && dst + 2 * n > sp - 0x80u) return -1;  /* over the stack in use */
    }
    m_copy_halfwords(e, c);
    if (MUTATE(user)) {
        if (n) emu_write8(e, dst, (uint8_t) (rd8(e, dst) ^ 1));
        else c->r[0] ^= 1;
    }
    c->r[15] = ret;
    return CYC_COPY_BASE + CYC_COPY_HALF * (int) n;
}

/* ---- 0x0801ED30: fill a w x h rect of the screen's tilemap (r0 col, r1 row,
 * r2 tile, r3 w, r4 h, r5 == 1: column order). Restores all but r2. ---- */
static int hle_fill_rect(Emu* e, EmuCpu* c, void* user) {
    uint32_t col = c->r[0], row = c->r[1], tile = c->r[2], w = c->r[3], h = c->r[4], ret = c->r[14];
    if (!w || !h || w > 0x100u || h > 0x100u) return -1;  /* 0 loops 2^32 times */
    uint32_t at = HAND_TILES + row * 0x1Eu + (col << 1);
    uint32_t span = (h - 1) * 0x1Eu + 2 * w;
    if ((at & 1u) || !in_ewram(at, span)) return -1;
    push_regs(e, c, 0xFBu, true);
    uint8_t* ew = ewram_base(e);
    RomCustomTilemapFillRect(ew, col, row, (u16) tile, w, h, c->r[5]);
    if (MUTATE(user)) ew[at - 0x02000000u] ^= 1;
    uint32_t step = c->r[5] == 1u ? h : 1u;
    c->r[2] = step == 1u ? tile + w * h : tile + (h - 1) + w * step - step + 1;
    c->cpsr = flags_eq(c->cpsr);
    c->r[15] = ret;
    return CYC_FILL;
}

/* ---- 0x0801F1FE: mark the Soul in r7 as used: [0x0203BF88] |= (1 << r7) >> 1 ---- */
static int hle_soul_bit(Emu* e, EmuCpu* c, void* user) {
    uint32_t n = c->r[7] & 0xFFu, ret = c->r[14];
    if (n >= 32u) return -1;  /* lsl by 32 or more gives 0; the C's shift is undefined there */
    push_regs(e, c, 7u, true);
    uint8_t* ew = ewram_base(e);
    RomCustomMarkUsedSoulBit(ew, c->r[7]);
    if (MUTATE(user)) ew[USED_SOULS - 0x02000000u] ^= 1;
    uint32_t r = rd32(e, USED_SOULS);
    if (MUTATE(user)) r ^= 1;
    uint32_t f = nz(c->cpsr, r);
    c->cpsr = set_cv(f, n == 0, !!(f & EMU_CPSR_V));
    c->r[15] = ret;
    return CYC_SOUL_BIT;
}

/* ---- 0x0801F210: use up the Regular chip flag; r4 = the queue ---- */
static int hle_reg_flag(Emu* e, EmuCpu* c, void* user) {
    uint32_t q = c->r[4], sl = c->r[10], ret = c->r[14];
    if (!in_ewram(sl + 0x18u, 4) || !in_ewram(q + 0x3Cu, 2) || (q & 1u)) return -1;
    uint32_t st = rd32(e, sl + 0x18u);
    if (!in_ewram(st, 0x18)) return -1;
    push_regs(e, c, 0xFu, true);
    uint32_t v = rd8(e, st + 0x17u);
    RomCustomConsumeRegChipFlag(ewram_base(e), sl, q);
    if (MUTATE(user)) emu_write8(e, q + 0x3C, (uint8_t) (rd8(e, q + 0x3C) ^ 1));
    c->cpsr = v ? nzcv(c->cpsr, 0, 0, 1, 0) : flags_eq(c->cpsr);
    c->r[15] = ret;
    return CYC_REG_FLAG;
}

/* ---- 0x0801F5CC: r0 = chip code -> its tile address ---- */
static int hle_code_tile(Emu* e, EmuCpu* c, void* user) {
    uint32_t code = c->r[0], ret = c->r[14];
    uint32_t table = rd32(e, 0x0801F5E4u), dark = rd32(e, 0x0801F5E8u);
    const uint32_t w[2] = { c->r[2], ret };
    push_words(e, c->r[13], w, 2);
    u32 r = RomCustomCodeTileAddr((s32) code, table, dark);
    if (code == 0x1Bu) {
        c->cpsr = flags_eq(c->cpsr);
    } else {
        uint32_t k = (int32_t) code > 0x1B ? 0x1Bu : code;
        c->cpsr = flags_add(c->cpsr, k << 6, table);
    }
    c->r[0] = MUTATE(user) ? r ^ 2 : r;
    c->r[15] = ret;
    return CYC_CODE_TILE;
}

/* ---- 0x0801F63C: is deck offset r1 already in a hand slot flagged r7? ---- */
static void m_f63c(Emu* e, EmuCpu* c) {
    push_regs(e, c, 1u << 2 | 1u << 3 | 1u << 5, true);
    u32 r = RomCustomHandHasDeckOff(ewram_base(e), c->r[1]);
    c->r[0] = r;
    c->cpsr = r ? nzcv(c->cpsr, 0, 0, 1, 0) : nzcv(c->cpsr, 0, 1, 0, 0);
}

static int hle_hand_has(Emu* e, EmuCpu* c, void* user) {
    uint32_t ret = c->r[14];
    /* the C fixes the mask at 0x200; with a hand of 0 the asm still reads one slot */
    if (c->r[7] != 0x200u || !rd8(e, HAND_STATE + 0x11)) return -1;
    m_f63c(e, c);
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[15] = ret;
    return CYC_HAND_HAS;
}

/* ---- 0x0801F5EC: deal the deck into the empty hand slots ---- */
static int hle_deal(Emu* e, EmuCpu* c, void* user) {
    uint32_t sp = c->r[13], ret = c->r[14];
    if (sp - 0x80u < 0x03000000u) return -1;
    uint32_t end = rd8(e, HAND_STATE + 0x11) << 1;
    push_regs(e, c, 0xF0u, true);
    if (!end) {
        c->r[3] = 0;
        c->cpsr = flags_eq(c->cpsr);
        if (MUTATE(user)) c->r[3] = 1;
        c->r[15] = ret;
        return 20;
    }
    /* the asm's walk (read only: what it writes never changes what it reads),
     * then the C's writes. push {r0}: that word becomes the deck step. */
    emu_write32(e, sp - 24, c->r[0]);
    uint32_t deck = 0, slot = 0, step = 0;
    EmuCpu in = *c;
    in.r[13] = sp - 24;
    bool called = false;
    for (;;) {
        step = 0;
        if (!(rd16(e, HAND_STATE + 0x20 + slot) & 0x200u)) {
            step = 2;
            emu_write32(e, sp - 24, step);
            if (rd16(e, DECK + deck) == 0xFFFFu) break;
            in.r[1] = deck, in.r[2] = slot, in.r[3] = end, in.r[5] = HAND_STATE + 0x20;
            in.r[14] = 0x0801F61Fu;
            m_f63c(e, &in);
            called = true;
            if (in.r[0]) {
                deck += step;
                if (deck == 0x3Cu) break;
                continue;
            }
        } else {
            emu_write32(e, sp - 24, step);
        }
        slot += 2;
        if (slot == end) break;
        deck += step;
        if (deck == 0x3Cu) break;
    }
    uint8_t* ew = ewram_base(e);
    RomCustomDealHandFromDeck(ew);
    if (MUTATE(user)) ew[HAND_STATE + 0x20 - 0x02000000u] ^= 1;
    c->r[0] = step;
    c->r[1] = deck;
    c->r[2] = slot;
    c->r[3] = end;
    if (called) c->r[14] = 0x0801F61Fu;
    c->cpsr = flags_eq(c->cpsr);
    c->r[15] = ret;
    return CYC_DEAL;
}

/* ---- 0x0801FAF8: palettes of the 10 hand icons (r5) ---- */
static int hle_palettes(Emu* e, EmuCpu* c, void* user) {
    uint32_t r5 = c->r[5], ret = c->r[14];
    if (!in_ewram(r5, 0x38) || (r5 & 3u)) return -1;
    push_regs(e, c, 1u << 4 | 1u << 5, true);
    uint32_t r0 = 0, r1 = 0, r2 = 0, r3, map = PAL_MAP;
    /* C, V: of adds r5, #0x21 at first, of cmp r3, #0x14 (lower) afterwards */
    uint32_t cv = flags_add(c->cpsr, r5, 0x21);
    bool broke = false;
    for (r3 = 0; r3 != 0x14u; r3 += 2) {
        if (r3) cv = nzcv(c->cpsr, 1, 0, 0, 0);
        r2 = 0;
        r0 = rd8(e, r5 + 0x21 + r3);
        r1 = 1;
        if (r0 & 1u) {
            r1 = 8;
            if (r0 & 8u) {
                broke = true;
                break;
            }
            uint32_t pal = 0xB000u;
            if (r0 & 4u) pal = 0xC000u;
            if (r0 & 2u) pal = 0x9000u;
            r2 = pal;
            r1 = 0x3FFu;
            r0 = (rd16(e, map + 0x20) & 0x3FFu) | pal;
        }
        map += 4;
        if (r3 == 8u) map += 0x46;
    }
    uint8_t* ew = ewram_base(e);
    RomCustomUpdateHandTilePalettes(ew, r5);
    if (MUTATE(user)) ew[PAL_MAP - 0x02000000u] ^= 1;
    c->r[0] = r0;
    c->r[1] = r1;
    c->r[2] = r2;
    c->r[3] = r3;
    c->cpsr = broke ? nzcv(c->cpsr, 0, 0, !!(cv & EMU_CPSR_C), !!(cv & EMU_CPSR_V)) : flags_eq(c->cpsr);
    c->r[15] = ret;
    return CYC_PALETTES;
}

/* ---- 0x0801FD80: r0 = chip -> r0 = its name bank, r1 = the index in it ---- */
static int hle_name_bank(Emu* e, EmuCpu* c, void* user) {
    uint32_t chip = c->r[0];
    uint32_t table = rd32(e, 0x0801FD98u);
    u32 idx = 0;
    u32 bank = RomCustomChipNameBank(chip, rd32(e, table), rd32(e, table + 4), &idx);
    uint32_t id = chip & 0x1FFu;
    c->cpsr = id <= 0xFFu ? flags_cmp(c->cpsr, id, 0xFFu) : nzcv(c->cpsr, 0, !(id & 0xFFu), 0, 0);
    c->r[0] = bank;
    c->r[1] = MUTATE(user) ? idx ^ 1 : idx;
    c->r[15] = c->r[14];
    return CYC_NAME_BANK;
}

/* ---- the deck shuffles: 0x080200F4, 0x0802019E, 0x08020232 ---- */

/* the return of ShuffleHalfwordList_SecondaryRNG's last bl: lr after it pops pc */
#define SHUFFLE_LR 0x08000B65u

typedef struct {
    Emu* e;
    uint32_t sp;     /* sp at the bl to ShuffleHalfwordList_SecondaryRNG */
    uint32_t lr;
    uint32_t r4, r5, r6;
    uint32_t r3;     /* what the last shuffle leaves in r3 */
    bool ran;
} Shuffler;

/* ShuffleHalfwordList_SecondaryRNG, as its own hook models it (mem_bcd.c) */
static void shuffle_call(u32 addr, u32 len, u32 swaps, void* ctx) {
    Shuffler* s = ctx;
    uint16_t* list = (uint16_t*) (void*) ram_ptr(s->e, addr, len * 2);
    if (!list || !len || !swaps) return;
    u32 state = rd32(s->e, RNG2_ADDR), replay = state;
    s32 a = 0;
    for (u32 n = 0; n < swaps; ++n) {
        a = StepPositiveSignedRNG(&replay) % (s32) len;
        (void) StepPositiveSignedRNG(&replay);
    }
    RomShuffleHalfwordList(list, (s32) len, swaps, &state);
    emu_write32(s->e, RNG2_ADDR, state);
    const uint32_t w[8] = { len, (uint32_t) a, addr, 1, s->r4, s->r5, s->r6, s->lr };
    push_words(s->e, s->sp, w, 8);
    s->r3 = (uint32_t) a << 1;
    s->ran = true;
}

/* 0x080200F4: move the picked (and Regular) chips to the deck's head, shuffle the rest, put them back */
static int hle_shuffle_unpicked(Emu* e, EmuCpu* c, void* user) {
    uint32_t r5 = c->r[5], sp = c->r[13], ret = c->r[14], sl = c->r[10];
    if (!in_ewram(r5, 0x38) || (r5 & 3u) || !in_ewram(sl + 0x18u, 4) || sp - 0x80u < 0x03000000u) return -1;
    uint32_t st = rd32(e, sl + 0x18u);
    if (!in_ewram(st, 0x18)) return -1;
    uint32_t reg = rd8(e, st + 0x17u), s0 = rd16(e, r5 + 0x20);
    if (reg) s0 |= 0x8000u;
    if (reg && (s0 & 0x200u)) reg = 0;
    uint32_t locked = reg + rd8(e, r5 + 0x12), rem = rd8(e, r5 + 0x15);
    /* fewer chips left than locked ones: the asm shuffles a negative count */
    if (rem > 0x40u || rem < locked || locked > 10u) return -1;
    uint32_t flagged = 0;
    for (uint32_t off = 0x20; off <= 0x32u; off += 2) {
        uint32_t v = off == 0x20 ? s0 : rd16(e, r5 + off);
        if (v & 0x8200u) {
            if (v & 1u) return -1;  /* ldrh at an odd deck offset */
            ++flagged;
        }
    }
    if (flagged < locked) return -1;  /* the asm's loops would run past the slots */

    push_regs(e, c, 1u << 4 | 1u << 6 | 1u << 7, true);
    emu_write32(e, sp - 20, reg);
    uint32_t r2 = 0x1Eu;
    Shuffler s = { e, sp - 20, 0x0802015Fu, c->r[4], r5, c->r[6], 0, false };
    if (locked) {  /* what the two loops leave in the registers pushed by the shuffle */
        uint32_t off = 0x20, n = locked, dst = 0;
        while (n) {
            uint32_t v = off == 0x20 ? s0 : rd16(e, r5 + off);
            if (v & 0x8200u) s.r4 = v & 0xFFu, dst += 2, --n;
            off += 2;
        }
        s.r6 = dst;
        off = 0x32, n = locked;
        while (n) {
            if ((off == 0x20 ? s0 : rd16(e, r5 + off)) & 0x8200u) --n;
            off -= 2;
        }
        r2 = off;
    }
    s.r4 = reg;
    RomCustomShuffleUnpickedDeck(ewram_base(e), r5, sl, shuffle_call, &s);
    if (MUTATE(user)) emu_write8(e, r5 + 0x20, (uint8_t) (rd8(e, r5 + 0x20) ^ 1));
    uint32_t end = rd16(e, r5 + 0x20);
    c->r[0] = reg;
    c->r[1] = 0x8000u;
    c->r[2] = locked ? r2 : s.ran ? 0 : 0x1Eu;
    c->r[3] = 0;
    if (s.ran) c->r[14] = SHUFFLE_LR;
    c->cpsr = nzcv(c->cpsr, 0, !end, 0, 0);
    c->r[15] = ret;
    return CYC_SHUFFLE_UNPICKED;
}

/* The checks 0x0802019E and 0x08020232 share: *refill as 0x080202A4 returns it,
 * and *last = the index of the slot their copy loop stops on. */
static bool scratch_ok(Emu* e, const EmuCpu* c, uint32_t* refill, uint32_t* last) {
    uint32_t r5 = c->r[5], sl = c->r[10];
    if (!in_ewram(r5, 0x80) || (r5 & 3u) || !in_ewram(sl + 0x18u, 4) || c->r[13] - 0x80u < 0x03000000u) return false;
    if (!refill_ok(e, c)) return false;
    uint32_t hand = rd8(e, r5 + 0x11), rem = rd8(e, r5 + 0x15);
    if (hand > 30u || rem > 30u) return false;
    uint32_t avail = rem >= hand ? hand : rem, n = avail - rd8(e, r5 + 0x12), s0 = rd16(e, r5 + 0x20);
    if (n && rd8(e, rd32(e, sl + 0x18u) + 0x17u) && !(s0 & 0x200u)) s0 |= 0x8000u, --n;
    if (n > 11u) return false;  /* past the prefix table */
    *refill = n;
    *last = 0;
    uint32_t left = n;
    for (uint32_t i = 0; left; ++i) {
        if (i >= 32u) return false;
        if (!((i ? rd16(e, r5 + 0x20 + 2 * i) : s0) & 0x8200u)) --left, *last = i;
    }
    return true;
}

/* 0x0802019E: the unpicked chips -> 0x0203AC30, shuffled */
static int hle_prepare_scratch(Emu* e, EmuCpu* c, void* user) {
    uint32_t r5 = c->r[5], sp = c->r[13], ret = c->r[14], refill, last;
    if (!scratch_ok(e, c, &refill, &last)) return -1;
    push_regs(e, c, 1u << 4 | 1u << 6 | 1u << 7, true);
    EmuCpu in = *c;  /* bl 0x080202A4, after ZeroFillByWord(0x0203AC30, 0x3C) */
    in.r[13] = sp - 24, in.r[14] = 0x080201AFu, in.r[0] = SCRATCH_DECK, in.r[1] = 0x3Cu;
    for (uint32_t i = 0; i < 0x3Cu; i += 4) emu_write32(e, SCRATCH_DECK + i, 0);
    Shuffler s = { e, sp - 24, 0, 0, r5, DECK + 2 * last, 0, false };
    m_202a4(e, &in);
    /* m_202a4 has set bit 15 as 0x080202A4 does; the C's own count finds it set */
    if (refill) {
        static const uint8_t table[12] = { 0, 0, 0, 1, 1, 2, 2, 3, 3, 0, 0, 0 };
        emu_write32(e, sp - 24, table[refill]);
        emu_write32(e, sp - 20, refill);
        s.lr = 0x08020225u;
    }
    RomCustomPrepareShuffleScratch(ewram_base(e), r5, c->r[10], shuffle_call, &s);
    if (MUTATE(user)) emu_write8(e, SCRATCH_DECK, (uint8_t) (rd8(e, SCRATCH_DECK) ^ 1));
    if (refill) {
        uint32_t end = rd16(e, r5 + 0x20);
        c->r[0] = end;
        c->r[1] = 0x8000u;
        c->r[2] = 0;
        c->r[3] = s.r3;
        c->r[14] = SHUFFLE_LR;
        c->cpsr = nzcv(c->cpsr, 0, !end, 0, 0);
    } else {
        c->r[0] = 0;
        c->r[1] = in.r[1];
        c->r[2] = in.r[2];
        c->r[3] = in.r[3];
        c->r[14] = 0x080201AFu;
        c->cpsr = flags_eq(c->cpsr);
    }
    c->r[15] = ret;
    return CYC_PREPARE;
}

/* 0x08020232: the shuffled 0x0203AC30 back into the deck */
static int hle_write_back(Emu* e, EmuCpu* c, void* user) {
    uint32_t r5 = c->r[5], sp = c->r[13], ret = c->r[14], refill, last;
    if (!scratch_ok(e, c, &refill, &last)) return -1;
    push_regs(e, c, 1u << 4 | 1u << 6 | 1u << 7, true);
    EmuCpu in = *c;
    in.r[13] = sp - 20, in.r[14] = 0x0802023Bu;
    m_202a4(e, &in);
    if (refill) emu_write32(e, sp - 20, refill);
    uint32_t hand = rd8(e, r5 + 0x11), rem = rd8(e, r5 + 0x15);
    RomCustomWriteBackShuffledDeck(ewram_base(e), r5, c->r[10]);
    if (MUTATE(user)) emu_write8(e, DECK, (uint8_t) (rd8(e, DECK) ^ 1));
    if (!refill) {
        c->r[0] = 0;
        c->r[1] = in.r[1];
        c->r[2] = in.r[2];
        c->r[3] = in.r[3];
        c->r[14] = 0x0802023Bu;
        c->cpsr = flags_eq(c->cpsr);
    } else {
        uint32_t end = rd16(e, r5 + 0x20);
        c->r[2] = rem;
        c->r[3] = r5 + 0x20 + 2 * last;
        c->r[14] = 0x0802023Bu;
        if (rem > hand) {  /* CopyHalfwords' frame (the C did the copy) */
            const uint32_t w[5] = { SCRATCH_DECK + 2 * refill, DECK + 2 * hand, 2 * (rem - hand), c->r[3], 0x0802027Du };
            push_words(e, sp - 20, w, 5);
            c->r[2] = 2 * (rem - hand);
            c->r[14] = 0x0800098Fu;  /* CopyHalfwords' own bl */
        }
        c->r[0] = end;
        c->r[1] = 0x8000u;
        c->cpsr = nzcv(c->cpsr, 0, !end, 0, 0);
    }
    c->r[15] = ret;
    return CYC_WRITE_BACK;
}

/* ---- 0x0801EFC2: shift the list r3 left from byte r1, up to byte r6 or 0xFFFF ---- */
static bool shift_ok(Emu* e, uint32_t base, uint32_t off, uint32_t end) {
    return !((base | off | end) & 1u) && end <= 0x400u && off + 2 < end && ram_ptr(e, base, end);
}

/* the registers it leaves, read from the list before the shift */
static void shift_regs(Emu* e, EmuCpu* c, uint32_t base, uint32_t off, uint32_t end) {
    uint32_t r2 = off + 2, v;
    for (;;) {
        v = rd16(e, base + r2);
        off += 2, r2 += 2;
        if (r2 == end || v == 0xFFFFu) break;
    }
    c->r[0] = v;
    c->r[1] = off;
    c->r[2] = r2;
    c->r[4] = 0xFFFFu;
    c->cpsr = flags_eq(c->cpsr);
}

static int hle_shift_left(Emu* e, EmuCpu* c, void* user) {
    uint32_t base = c->r[3], off = c->r[1], end = c->r[6];
    if (!shift_ok(e, base, off, end)) return -1;
    shift_regs(e, c, base, off, end);
    RomDeckShiftLeft((u16*) (void*) ram_ptr(e, base, end), off, end);
    if (MUTATE(user)) emu_write8(e, base + off, (uint8_t) (rd8(e, base + off) ^ 1));
    c->r[15] = c->r[14];
    return CYC_SHIFT;
}

/* ---- 0x0801EF7C: take the picked chip of slot [r5 + r0] out of its list ---- */
static int hle_consume(Emu* e, EmuCpu* c, void* user) {
    uint32_t r5 = c->r[5], off = c->r[0], ret = c->r[14], sp = c->r[13];
    uint8_t* st = ram_ptr(e, r5, 0x222);
    if (!st || off >= 0x100u || (off & 1u) || sp - 0x80u < 0x03000000u) return -1;
    uint32_t entry = st[off], fl = st[off + 1];
    bool dark = (fl & 0x10u) != 0, extra = !dark && (fl & 0x20u);
    uint32_t end = 0x20u + ((uint32_t) st[0x11] << 1);
    if (dark && (entry & 1u)) return -1;
    if (!dark && !extra && ((entry & 1u) || entry >= 0x3Au || off + 2 > end)) return -1;
    push_regs(e, c, 0xDEu, true);
    uint32_t r0;
    if (dark) {
        r0 = 0;
        c->cpsr = nzcv(c->cpsr, 0, 1, 0, 0);
    } else if (extra) {
        r0 = 0x20u;
        c->cpsr = nzcv(c->cpsr, 0, 0, 0, 0);
    } else {
        EmuCpu in = *c;
        shift_regs(e, &in, DECK, entry, 0x3Cu);
        r0 = off + 2 < end ? (uint32_t) st[end - 2] - 2u : in.r[0];
        c->r[14] = 0x0801EFA5u;
        c->cpsr = flags_eq(c->cpsr);
    }
    u8 counter = (u8) rd8(e, EXTRA_COUNT);
    RomCustomSlotConsume(st, (u8) off, (u16*) (void*) ram_ptr(e, DECK, 0x100),
                         (u16*) (void*) ram_ptr(e, DARK_POOL, 0x100), &counter);
    if (extra) emu_write8(e, EXTRA_COUNT, counter);
    if (MUTATE(user)) r0 ^= 1;
    c->r[0] = r0;
    c->r[15] = ret;
    return CYC_CONSUME;
}

/* ---- 0x0801EFE8: drop the zeroed entries of the dark pool ---- */
static int hle_compact(Emu* e, EmuCpu* c, void* user) {
    uint32_t ret = c->r[14];
    uint16_t* pool = (uint16_t*) (void*) ram_ptr(e, DARK_POOL, 0x202);
    uint32_t zeros = 0, kept = 0, i;
    for (i = 0; i < 0x100u && pool[i] != 0xFFFFu; ++i) pool[i] ? ++kept : ++zeros;
    if (i == 0x100u) return -1;  /* no terminator */
    push_regs(e, c, 1u << 4 | 1u << 6 | 1u << 7, true);
    uint32_t r2 = 2 * kept, r3 = 2 * zeros;  /* the asm's offsets at the end: dst, then src - dst */
    if (r3 == 4) r2 += 2;
    u8 count = (u8) rd8(e, DARK_COUNT), old = count;
    u32 removed = RomDarkPoolCompact(pool, 0x101u, &count);
    if (zeros) emu_write8(e, DARK_COUNT, count);
    if (MUTATE(user)) pool[0] ^= 1;
    if (removed) {
        c->r[0] = (uint32_t) old - removed;
        c->r[1] = DARK_COUNT;
        c->cpsr = flags_cmp(c->cpsr, old, removed);
    } else {
        c->r[0] = 0xFFFFFFFFu;
        c->cpsr = flags_eq(c->cpsr);
    }
    c->r[2] = r2;
    c->r[3] = r3;
    c->r[15] = ret;
    return CYC_COMPACT;
}

/* ---- 0x0801FEE4: first enabled slot of the order list r3 (r5) ---- */
static int hle_scan(Emu* e, EmuCpu* c, void* user) {
    uint32_t r5 = c->r[5], list = c->r[3];
    uint8_t* st = ram_ptr(e, r5, 0x221);
    if (!st) return -1;
    u8 order[16];
    uint32_t i;
    for (i = 0; i < 16; ++i) {
        order[i] = (u8) rd8(e, list + i);
        if (order[i] == 0x0Fu || (st[0x21u + 2u * order[i]] & 1u)) break;
    }
    if (i == 16) return -1;  /* the C gives up after 16 entries */
    u32 r = RomCustomScanActiveSlot(st, order);
    c->r[3] = list + i;
    if (r == 0xFFFFFFFFu) {
        c->r[1] = 1;
        c->cpsr = nzcv(c->cpsr, 1, 0, 0, 0);
    } else {
        c->r[1] = r & 0x100u;
        c->cpsr = nzcv(c->cpsr, 0, !r, 0, 0);
    }
    c->r[0] = MUTATE(user) ? r ^ 1 : r;
    c->r[15] = c->r[14];
    return CYC_SCAN;
}

/* ---- 0x0801FF14: the OK / Unite button's tiles (r5) ---- */
static int hle_button(Emu* e, EmuCpu* c, void* user) {
    uint32_t r5 = c->r[5];
    if (!ram_ptr(e, r5, 0x0E)) return -1;
    uint32_t table = rd32(e, 0x0801FF50u);
    u16 rows[3][6];
    for (uint32_t v = 0; v < 3; ++v) {
        uint32_t p = rd32(e, table + 4 * v);
        for (uint32_t k = 0; k < 6; ++k) rows[v][k] = (u16) rd16(e, p + 2 * k);
    }
    u16* map = (u16*) (void*) ram_ptr(e, BUTTON_MAP, 0x24);
    u32 v = RomCustomSelectButtonState((u8) rd8(e, r5 + 0xC), (u8) rd8(e, r5 + 0xD), map, (const u16 (*)[6]) rows);
    if (MUTATE(user)) map[0] ^= 1;
    c->r[0] = rows[v][5];
    c->r[1] = BUTTON_MAP;
    c->r[2] = rd32(e, table + 4 * v);
    c->r[3] = table;
    c->cpsr = nzcv(c->cpsr, 0, !v, 0, 0);
    c->r[15] = c->r[14];
    return CYC_BUTTON;
}

/* ---- 0x0801FF84 (BN4_UNITE_CHECK): which Soul the last picked chip offers (r5) ---- */

static u32 unite_flag(const void* ctx, u16 flag) {
    return (u32) EventFlagTest((const struct Toolkit*) ctx, flag);
}

/* TestEventFlag's registers: r0 = the byte, r1 = the mask, r3 = the address */
static void m_test_flag(Emu* e, EmuCpu* c) {
    uint32_t id = c->r[0], base = rd32(e, c->r[10] + 0x48u), addr = base + (id >> 3), mask = 0x80u >> (id & 7);
    uint32_t f = flags_add(c->cpsr, base, id >> 3);
    f = set_cv(f, 0, !!(f & EMU_CPSR_V));
    c->r[0] = rd8(e, addr);
    c->r[1] = mask;
    c->r[3] = addr;
    c->cpsr = nz(f, c->r[0] & mask);
}

static int hle_unite_check(Emu* e, EmuCpu* c, void* user) {
    uint32_t r5 = c->r[5], sp = c->r[13], ret = c->r[14], sl = c->r[10];
    uint8_t* st = ram_ptr(e, r5, 0x222);
    if (!st || sp - 0x80u < 0x03000000u) return -1;
    uint32_t phase = st[0x0C];
    if (phase != 1u) {
        push_regs(e, c, 1u << 4, true);
        c->r[0] = MUTATE(user) ? phase ^ 1 : phase;
        c->cpsr = flags_cmp(c->cpsr, phase, 1);
        c->r[15] = ret;
        return 20;
    }
    uint32_t bs = rd32(e, sl + 0x18u);
    if (!in_ewram(bs, 0x48)) return -1;
    uint32_t q = rd32(e, bs + 0x44u);
    if (!ram_ptr(e, q, 0x17)) return -1;
    uint32_t side = rd8(e, q + 0x16u), ai_base = rd32(e, 0x0800C158u), ai = ai_base + 0xC0u * side;
    if (!ram_ptr(e, ai, 0x19)) return -1;
    uint32_t lock = rd8(e, ai + 0x18u), flag17 = rd8(e, bs + 0x17u), pick = st[0x12], off = 0, id = 0;
    bool reads = false;
    if (lock != 0xFFu && pick) {
        if (0x47u + pick >= 0x200u) return -1;
        off = st[0x47u + pick];
        reads = !(off == 0x20u && flag17);
        if (reads && !ef4c_ok(e, r5, off)) return -1;
    }
    /* the ROM's two Soul tables are the ones the C has (a patched ROM may differ) */
    static const u8 kinds[12] = { 4, 8, 0x0A, 7, 0, 2, 6, 5, 0x0B, 9, 1, 3 };
    uint32_t kinds_at = rd32(e, 0x08020004u), flags_at = rd32(e, 0x08020014u);
    char code[16];
    emu_game_code(e, code);
    u8 version = !strcmp(code, "AGB-B4BE") ? 1 : 0;
    for (uint32_t i = 0; i < 12; ++i) {
        uint32_t want = (i < 6) == (version == 0) ? (version ? 0x1Du + i - 6 : 0x17u + i) : 0xFFu;
        if (rd8(e, kinds_at + i) != kinds[i] || rd8(e, flags_at + i) != want) return -1;
    }
    uint32_t flag_base = rd32(e, sl + 0x48u);
    uint8_t* events = ram_ptr(e, flag_base, 8);
    if (!events) return -1;

    static struct RomChipRecord44 chips[0x200];
    if (reads) {
        u16 packed = RomCustomSlotReadChip(st, (u8) off, half_ptr(e, DECK, 0x100), half_ptr(e, DARK_POOL, 0x100),
                                           half_ptr(e, HAND_STATE, 0x100), NULL);
        id = packed & 0x1FFu;
        chip_record(e, id, &chips[id]);
    }
    uint32_t used = rd32(e, USED_SOULS);
    struct Toolkit tk;
    memset(&tk, 0, sizeof tk);
    tk.eventFlags = events;

    push_regs(e, c, 1u << 4, true);
    u8 result = RomCustomCheckSoulUnite(st, (u8) lock, (u8) flag17, used, version, half_ptr(e, DECK, 0x100),
                                        half_ptr(e, DARK_POOL, 0x100), half_ptr(e, HAND_STATE, 0x100), chips, 0x200,
                                        unite_flag, &tk);
    if (MUTATE(user)) st[0x0D] ^= 1;

    EmuCpu in = *c;
    in.r[13] = sp - 8;
    in.r[0] = ai, in.r[1] = ai_base, in.r[14] = 0x0801FF99u;  /* bl BN4_AI_OF_SIDE */
    in.cpsr = flags_add(in.cpsr, 0xC0u * side, ai_base);
    if (lock == 0xFFu) {
        in.r[0] = lock;
        in.cpsr = flags_eq(in.cpsr);
    } else if (!pick) {
        in.r[0] = 0;
        in.cpsr = flags_eq(in.cpsr);
    } else if (!reads) {
        in.r[0] = 0;
        in.r[1] = flag17;
        in.cpsr = flags_eq(in.cpsr);
    } else {
        in.r[0] = off;
        if (off == 0x20u) in.r[1] = flag17;
        in.r[14] = 0x0801FFBBu;
        m_ef4c(e, &in);
        in.r[14] = 0x0801FFC3u;  /* bl BN4_GET_CHIP on the id */
        in.r[0] = CHIP_TABLE + 0x2Cu * id;
        in.r[1] = CHIP_TABLE;
        uint32_t kind = chips[id].subKind;
        in.r[2] = kind;
        in.r[1] = kinds_at;
        int32_t i = 11;
        for (; i >= 0; --i) {
            in.r[0] = kinds[i];
            if (kinds[i] == kind) break;
        }
        in.r[3] = (uint32_t) i;
        if (i >= 0) {
            in.r[1] = flags_at;
            in.r[0] = rd8(e, flags_at + (uint32_t) i);
            bool keep = false;
            if (in.r[0] != 0xFFu) {
                uint32_t r3 = in.r[3];
                emu_write32(e, sp - 12, r3);
                in.r[13] = sp - 12, in.r[14] = 0x0801FFE5u;
                m_test_flag(e, &in);
                in.r[3] = r3;
                if (!(in.cpsr & EMU_CPSR_Z)) {
                    in.r[0] = 1u << r3;
                    in.r[1] = used;
                    keep = !(in.r[0] & used);
                }
            }
            if (!keep) in.r[3] = 0xFFFFFFFFu;
        }
        in.cpsr = flags_add(in.cpsr, in.r[3], 1);
        ++in.r[3];
        (void) result;
    }
    c->r[0] = in.r[0];
    c->r[1] = in.r[1];
    c->r[2] = in.r[2];
    c->r[3] = in.r[3];
    c->r[14] = in.r[14];
    c->cpsr = in.cpsr;
    c->r[15] = ret;
    return CYC_UNITE;
}

/* ---- 0x08020028: a step of the Unite arrow (r0 = step, r1) ----
 * Only the hold and end steps: a drawing step either calls the unhooked IWRAM
 * tilemap copy (r1 == 0) or returns the tile pointer, where the C returns the
 * step (r1 != 0). */
static int hle_arrow(Emu* e, EmuCpu* c, void* user) {
    uint32_t step = c->r[0], ret = c->r[14];
    if (step >= 19u) return -1;
    uint32_t table = rd32(e, 0x08020074u), entry = rd32(e, table + 4 * step);
    if (entry > 1u) return -1;
    u32 r = RomCustomStepUniteArrowAnim(step, (u8) c->r[1], NULL, NULL);
    if (r != (entry ? step + 1 : 0)) return -1;  /* a patched table */
    push_regs(e, c, 1u << 4 | 1u << 5 | 1u << 6, true);
    c->r[0] = MUTATE(user) ? r ^ 1 : r;
    c->r[2] = table;
    c->cpsr = entry ? flags_add(c->cpsr, step, 1) : flags_eq(c->cpsr);
    c->r[15] = ret;
    return CYC_ARROW;
}

/* ---- 0x08007990: one fewer alive on r5's side ---- */
static int hle_count_down(Emu* e, EmuCpu* c, void* user) {
    uint32_t side = rd8(e, c->r[5] + 0x16u), bs = rd32(e, c->r[10] + 0x18u);
    if (side >= 2u || !in_ewram(bs, 8)) return -1;
    u8* counts = ram_ptr(e, bs + 4, 2);
    uint32_t v = counts[side];
    RomBattleSideCountDown(counts, side);
    if (MUTATE(user)) counts[side] ^= 1;
    c->r[0] = side + 4;
    c->r[1] = bs;
    c->r[2] = v - 1;
    c->cpsr = flags_cmp(c->cpsr, v, 1);
    c->r[15] = c->r[14];
    return CYC_COUNT_DOWN;
}

/* ---- 0x08007DC0: a record's value, 0x3C higher per playthrough (r0 = record) ---- */
static int hle_scale(Emu* e, EmuCpu* c, void* user) {
    uint32_t rec = c->r[0], ret = c->r[14];
    uint32_t prog = rd32(e, c->r[10] + 0x44u);
    if (!ram_ptr(e, prog, 0x0E)) return -1;
    uint32_t base = rd8(e, rec + 2), fl = rd8(e, rec + 6), p = rd8(e, prog + 0x0D);
    const uint32_t w[1] = { ret };
    push_words(e, c->r[13], w, 1);
    u32 r = RomBattleScaleByPlaythrough((u8) base, (u8) fl, (u8) p);
    if (MUTATE(user)) r ^= 1;
    if (fl & 0x80u) {
        c->r[1] = fl;
        c->r[2] = 0x80u;
    } else {
        c->r[1] = 0x3Cu * (p < 2 ? p : 2);
        c->r[2] = 0x3Cu;
    }
    c->r[0] = r;
    c->r[3] = r;
    c->cpsr = nzcv(c->cpsr, 0, !r, 0, 0);
    c->r[15] = ret;
    return CYC_SCALE;
}

/* ---- the Program Advance matchers: r3 = recipe, r4 = the hand (ids, codes at +0x30) ---- */

static bool recipe_read(Emu* e, uint32_t at, uint32_t min, struct RomPaRecipe* r) {
    if (at & 1u) return false;
    r->count = (u8) rd8(e, at);
    if (r->count < min || r->count > 5u) return false;  /* the C refuses these */
    r->kind = (u8) rd8(e, at + 1);
    r->resultChipId = (u16) rd16(e, at + 2);
    for (uint32_t i = 0; i < 5; ++i) r->chipIds[i] = (u16) rd16(e, at + 4 + 2 * i);
    return true;
}

/* 0x0801F46A: consecutive codes of one chip, '*' once */
static int hle_pa_row(Emu* e, EmuCpu* c, void* user) {
    uint32_t r3 = c->r[3], r4 = c->r[4], ret = c->r[14];
    struct RomPaRecipe rec;
    if ((r4 & 1u) || !recipe_read(e, r3, 2, &rec)) return -1;
    u16 ids[5] = { 0 }, codes[5] = { 0 };
    for (uint32_t i = 0; i < 5; ++i) ids[i] = (u16) rd16(e, r4 + 2 * i), codes[i] = (u16) rd16(e, r4 + 0x30 + 2 * i);
    const uint32_t w[3] = { c->r[6], c->r[7], ret };
    push_words(e, c->r[13], w, 3);
    u32 ok = RomPaCheckRow(ids, codes, &rec);
    uint32_t r1 = 0, r2 = 0, cpsr = c->cpsr;
    bool star = false;
    for (uint32_t i = 0; i < rec.count; ++i, r2 += 2) {
        if (ids[i] != rec.chipIds[0]) {
            r1 = ids[i];
            cpsr = flags_cmp(cpsr, rec.chipIds[0], ids[i]);
            cpsr = nz(cpsr, 0);
            break;
        }
        int32_t base = codes[0];
        if (base == 0x1A) base = codes[1] ? codes[1] - 1 : 0;
        r1 = (uint32_t) (codes[i] - base) << 1;
        if (r1 != r2) {
            if (codes[i] != 0x1Au) {
                cpsr = nz(flags_cmp(cpsr, codes[i], 0x1A), 0);
                break;
            }
            if (star) {
                cpsr = nz(flags_cmp(cpsr, 0x1A, 0), 0);
                break;
            }
            star = true;
        }
        if (i + 1 == rec.count) cpsr = nzcv(cpsr, 0, 0, 1, 0);
    }
    c->r[0] = MUTATE(user) ? ok ^ 1 : ok;
    c->r[1] = r1;
    c->r[2] = r2;
    c->cpsr = cpsr;
    c->r[15] = ret;
    return CYC_PA_ROW;
}

/* 0x0801F4B2: the recipe's chips in its order */
static int hle_pa_listed(Emu* e, EmuCpu* c, void* user) {
    uint32_t r3 = c->r[3], r4 = c->r[4], ret = c->r[14];
    struct RomPaRecipe rec;
    if ((r4 & 1u) || !recipe_read(e, r3, 1, &rec)) return -1;
    u16 ids[5] = { 0 };
    for (uint32_t i = 0; i < 5; ++i) ids[i] = (u16) rd16(e, r4 + 2 * i);
    const uint32_t w[3] = { r3, c->r[6], ret };
    push_words(e, c->r[13], w, 3);
    u32 ok = RomPaCheckListed(ids, &rec);
    uint32_t i = 0, cpsr = c->cpsr;
    for (; i < rec.count; ++i)
        if (ids[i] != rec.chipIds[i]) break;
    if (i < rec.count) {
        c->r[1] = ids[i];
        cpsr = nz(flags_cmp(cpsr, rec.chipIds[i], ids[i]), 0);
    } else {
        c->r[1] = ids[i - 1];
        cpsr = nzcv(cpsr, 0, 0, 1, 0);
    }
    c->r[0] = MUTATE(user) ? ok ^ 1 : ok;
    c->r[2] = 2 * i;
    c->cpsr = cpsr;
    c->r[15] = ret;
    return CYC_PA_LISTED;
}

const HleDef hle_defs_custom_screen[] = {
    { "CopyHalfwords", 0x08000982u, 0, 0x4B02B50Fu, hle_copy_halfwords, { 0x0800098Eu }, true, true },
    { "BattleSideCountDown", 0x08007990u, 0, 0x30047DA8u, hle_count_down, { 0x0800799Eu }, false, false },
    { "BattleScaleByPlaythrough", 0x08007DC0u, 0, 0x7883B500u, hle_scale, { 0x08007DE6u }, false, false },
    { "CustomTilemapFillRect", 0x0801ED30u, 0, 0x2601B5FBu, hle_fill_rect, { 0x0801ED6Eu }, false, true },
    { "CustomSlotReadChip", 0x0801EF4Cu, 0, 0x5C29B526u, hle_slot_read, { 0x0801EF66u }, false, true },
    { "CustomSlotConsume", 0x0801EF7Cu, 0, 0x1C87B5DEu, hle_consume, { 0x0801EFB8u }, false, false },
    { "DeckShiftLeft", 0x0801EFC2u, 0, 0x24001C8Au, hle_shift_left, { 0x0801EFDAu, 0x0801EFDEu }, false, false },
    { "DarkPoolCompact", 0x0801EFE8u, 0, 0x2600B5D0u, hle_compact, { 0x0801F028u }, false, false },
    { "CustomMarkUsedSoulBit", 0x0801F1FEu, 0, 0x4960B507u, hle_soul_bit, { 0x0801F20Eu }, false, false },
    { "CustomConsumeRegChipFlag", 0x0801F210u, 0, 0x4653B50Fu, hle_reg_flag, { 0x0801F224u }, false, false },
    { "PaCheckRow", 0x0801F46Au, 0, 0x2200B5C0u, hle_pa_row, { 0x0801F4ACu, 0x0801F4B0u }, false, false },
    { "PaCheckListed", 0x0801F4B2u, 0, 0x781EB548u, hle_pa_listed, { 0x0801F4CCu, 0x0801F4D0u }, false, false },
    { "CustomCodeTileAddr", 0x0801F5CCu, 0, 0x281BB504u, hle_code_tile, { 0x0801F5DCu, 0x0801F5E0u }, false, true },
    { "CustomDealHandFromDeck", 0x0801F5ECu, 0, 0x4D1DB5F0u, hle_deal, { 0x0801F63Au }, false, true },
    { "CustomHandHasDeckOff", 0x0801F63Cu, 0, 0x4D09B52Cu, hle_hand_has, { 0x0801F65Cu }, false, true },
    { "CustomRecomputeSelectable", 0x0801F9E0u, 0, 0xB084B5D0u, hle_recompute, { 0x0801FAB6u }, false, true },
    { "CustomReadHandOrSpecialChip", 0x0801FAB8u, 0, 0x5CA8B500u, hle_hand_or_special, { 0x0801FAC4u, 0x0801FACAu }, false, true },
    { "CustomChipIsSoulKind", 0x0801FACCu, 0, 0x1C08B507u, hle_soul_kind, { 0x0801FAD8u }, false, true },
    { "CustomUpdateHandTilePalettes", 0x0801FAF8u, 0, 0x4C17B530u, hle_palettes, { 0x0801FB54u }, false, true },
    { "CustomChipNameBank", 0x0801FD80u, 0, 0x05C91C01u, hle_name_bank, { 0x0801FD94u }, false, true },
    { "CustomScanActiveSlot", 0x0801FEE4u, 0, 0x78182101u, hle_scan, { 0x0801FF00u, 0x0801FF12u }, false, true },
    { "CustomSelectButtonState", 0x0801FF14u, 0, 0x7B282202u, hle_button, { 0x0801FF4Au }, false, true },
    { "CustomCheckSoulUnite", 0x0801FF84u, 0, 0x7B28B510u, hle_unite_check, { 0x0801FFFCu }, false, true },
    { "CustomStepUniteArrow", 0x08020028u, 0, 0x1C06B570u, hle_arrow, { 0x0802006Au }, false, true },
    { "CustomShuffleUnpickedDeck", 0x080200F4u, 0, 0x4653B5D0u, hle_shuffle_unpicked, { 0x0802019Cu }, true, false },
    { "CustomPrepareShuffleScratch", 0x0802019Eu, 0, 0xB082B5D0u, hle_prepare_scratch, { 0x08020230u }, true, false },
    { "CustomWriteBackShuffledDeck", 0x08020232u, 0, 0xB081B5D0u, hle_write_back, { 0x08020288u }, true, false },
    { "CustomRefillCount", 0x080202A4u, 0, 0x7C68B500u, hle_refill_count, { 0x080202D4u }, false, false },
};
const int hle_n_custom_screen = (int) (sizeof hle_defs_custom_screen / sizeof hle_defs_custom_screen[0]);

/* ---- --hle-fuzz inputs ---- */

static uint32_t soul_chip_id(Emu* e) {
    static uint32_t ids[64], n;
    if (!n)
        for (uint32_t id = 1; id < 0x200 && n < 64; ++id)
            if (rd8(e, CHIP_TABLE + 0x2C * id + 7) == 0x0F) ids[n++] = id;
    return n ? ids[frand() % n] : 1;
}

/* a packed chip from a small pool (so ids and codes repeat), a Soul's now and then */
static uint16_t fuzz_chip(Emu* e) {
    uint32_t id = frand() % 8 == 0 ? soul_chip_id(e) : frand() % 4 ? 1 + frand() % 4 : frand() % 0x180;
    uint32_t code = frand() % 8 == 0 ? 0x1A : frand() % 8 == 0 ? 0x1B : frand() % 3;
    return (uint16_t) (id | code << 9);
}

static void fuzz_lists(Emu* e) {
    for (uint32_t k = 0; k < 30; ++k) emu_write16(e, DECK + 2 * k, frand() % 24 ? fuzz_chip(e) : 0xFFFFu);
    emu_write16(e, DECK + 60, 0xFFFFu);
    for (uint32_t k = 0; k < 0x20; ++k) emu_write16(e, DARK_POOL + 2 * k, fuzz_chip(e));
}

/* a custom state at p: hand size, picked count, deck left, 10+ slots, the picked list */
static void fuzz_state(Emu* e, uint32_t p) {
    for (uint32_t k = 0; k < 0x60; k += 4) emu_write32(e, p + k, frand());
    emu_write8(e, p + 0x0C, (uint8_t) (frand() % 3));
    emu_write8(e, p + 0x0D, (uint8_t) (frand() % 3 ? 0 : 1 + frand() % 12));
    uint32_t hand = frand() % 16 ? 1 + frand() % 10 : 0;
    emu_write8(e, p + 0x11, (uint8_t) hand);
    emu_write8(e, p + 0x12, (uint8_t) (frand() % 6));
    emu_write8(e, p + 0x15, (uint8_t) (frand() % 4 ? 10 + frand() % 21 : frand() % 11));
    for (uint32_t k = 0; k < 12; ++k) {
        uint32_t fl = frand() % 4 == 0 ? 0x10 : frand() % 4 == 0 ? 0x20 : 0;
        fl |= (frand() % 4 != 0) | (frand() % 8 == 0 ? 8 : 0) | (frand() % 4 == 0 ? 2 : 0) | (frand() % 4 == 0 ? 4 : 0)
              | (frand() % 8 == 0 ? 0x80 : 0);
        emu_write16(e, p + 0x20 + 2 * k, (uint16_t) (2 * (frand() % 29) | fl << 8));
    }
    for (uint32_t k = 0; k < 8; ++k)
        emu_write8(e, p + 0x48 + k, (uint8_t) (frand() % 6 ? 0x20 + 2 * (frand() % 10) : frand() % 0x20));
}

void hle_fuzz_custom_screen(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    uint32_t st = N5_SCRATCH, buf = N5_SCRATCH + 0x300;
    uint32_t bs = emu_read32(emu, sl + 0x18u);
    fuzz_lists(emu);
    fuzz_state(emu, st);
    emu_write8(emu, bs + 0x17u, (uint8_t) (frand() % 2 ? 0 : 1));
    c->r[5] = st;

    if (!strcmp(n, "CopyHalfwords")) {
        for (uint32_t k = 0; k < 0x100; k += 4) emu_write32(emu, buf + k, frand());
        uint32_t k = frand() % 4;
        c->r[0] = k == 0 ? 0x08000000u + 2 * (frand() % 0x4000) : buf + 2 * (frand() % 32);
        c->r[1] = k == 1 ? c->r[0] + 2 * (frand() % 8) : buf + 0x80 + 2 * (frand() % 32);
        c->r[2] = frand() % 0x41;
    } else if (!strcmp(n, "BattleSideCountDown")) {
        emu_write8(emu, st + 0x16, (uint8_t) (frand() % 2));
        emu_write16(emu, bs + 4, (uint16_t) (frand() % 4 ? frand() % 0x404 : frand()));
    } else if (!strcmp(n, "BattleScaleByPlaythrough")) {
        emu_write32(emu, buf, frand());
        emu_write32(emu, buf + 4, frand());
        emu_write8(emu, emu_read32(emu, sl + 0x44u) + 0x0D, (uint8_t) (frand() % 4));
        c->r[0] = buf;
    } else if (!strcmp(n, "CustomTilemapFillRect")) {
        c->r[0] = frand() % 12, c->r[1] = frand() % 12, c->r[3] = 1 + frand() % 6, c->r[4] = 1 + frand() % 6;
        if (frand() % 8 == 0) c->r[2] = 0xFFFF - frand() % 8;
        c->r[5] = frand() % 2;
    } else if (!strcmp(n, "CustomSlotReadChip")) {
        c->r[0] = 0x20 + 2 * (frand() % 12);
    } else if (!strcmp(n, "CustomReadHandOrSpecialChip")) {
        c->r[2] = 0x48 + frand() % 8;
    } else if (!strcmp(n, "CustomChipIsSoulKind")) {
        c->r[1] = frand() % 2 ? soul_chip_id(emu) : frand() % 0x200;
    } else if (!strcmp(n, "CustomSlotConsume")) {
        uint32_t hand = 5 + frand() % 6;
        emu_write8(emu, st + 0x11, (uint8_t) hand);
        /* a slot inside the hand: past it the asm's offset loop never ends */
        c->r[0] = 0x20 + 2 * (frand() % hand);
    } else if (!strcmp(n, "DeckShiftLeft")) {
        for (uint32_t k = 0; k < 32; ++k) emu_write16(emu, buf + 2 * k, frand() % 6 ? (uint16_t) frand() : 0xFFFFu);
        c->r[3] = buf, c->r[6] = 2 * (2 + frand() % 30);
        c->r[1] = 2 * (frand() % (c->r[6] / 2 - 1));
    } else if (!strcmp(n, "DarkPoolCompact")) {
        uint32_t len = frand() % 12;
        for (uint32_t k = 0; k < len; ++k) emu_write16(emu, DARK_POOL + 2 * k, frand() % 3 ? (uint16_t) (1 + frand() % 0x7FFF) : 0);
        emu_write16(emu, DARK_POOL + 2 * len, 0xFFFFu);
        emu_write8(emu, DARK_COUNT, (uint8_t) frand());
    } else if (!strcmp(n, "CustomMarkUsedSoulBit")) {
        c->r[7] = frand() % 33;
        emu_write32(emu, USED_SOULS, frand() % 2 ? 0 : frand());
    } else if (!strcmp(n, "CustomConsumeRegChipFlag")) {
        c->r[4] = buf;
        emu_write16(emu, buf + 0x3C, (uint16_t) frand());
    } else if (!strcmp(n, "PaCheckRow") || !strcmp(n, "PaCheckListed")) {
        uint32_t count = 2 + frand() % 4, id = 1 + frand() % 3, code = frand() % 8;
        bool row = n[7] == 'R';
        emu_write8(emu, buf, (uint8_t) count);
        emu_write8(emu, buf + 1, (uint8_t) !row);
        emu_write16(emu, buf + 2, 0x140);
        for (uint32_t k = 0; k < 5; ++k) {
            uint32_t want = row ? id : id + k;
            emu_write16(emu, buf + 4 + 2 * k, (uint16_t) want);
            uint32_t got = frand() % 10 ? want : frand() % 6;
            emu_write16(emu, buf + 0x40 + 2 * k, (uint16_t) got);
            uint32_t cd = frand() % 6 == 0 ? 0x1A : frand() % 8 ? code + k : frand() % 0x1C;
            emu_write16(emu, buf + 0x70 + 2 * k, (uint16_t) cd);
        }
        c->r[3] = buf, c->r[4] = buf + 0x40;
    } else if (!strcmp(n, "CustomCodeTileAddr")) {
        uint32_t k = frand() % 4;
        c->r[0] = k == 0 ? 0x1B : k == 1 ? frand() : k == 2 ? fsmall(40) : frand() % 0x1C;
    } else if (!strcmp(n, "CustomDealHandFromDeck") || !strcmp(n, "CustomHandHasDeckOff")) {
        fuzz_state(emu, HAND_STATE);
        for (uint32_t k = 0; k < 10; ++k) {
            uint32_t fl = frand() % 2 ? 0 : frand() % 2 ? 3 : 1;
            emu_write16(emu, HAND_STATE + 0x20 + 2 * k, (uint16_t) (2 * (frand() % 8) | fl << 8));
        }
        c->r[1] = 2 * (frand() % 10);
        c->r[7] = 0x200;
    } else if (!strcmp(n, "CustomRecomputeSelectable")) {
        emu_write8(emu, st + 0x12, (uint8_t) (frand() % 5));
    } else if (!strcmp(n, "CustomUpdateHandTilePalettes")) {
        for (uint32_t k = 0; k < 0xC0; k += 4) emu_write32(emu, PAL_MAP + k, frand());
    } else if (!strcmp(n, "CustomChipNameBank")) {
        c->r[0] = frand() % 4 ? frand() % 0x10000 : 0x100 * (frand() % 3) + fsmall(1);
    } else if (!strcmp(n, "CustomScanActiveSlot")) {
        uint32_t len = frand() % 12;
        for (uint32_t k = 0; k < len; ++k) emu_write8(emu, buf + k, (uint8_t) (frand() % 12));
        emu_write8(emu, buf + len, 0x0F);
        c->r[3] = buf;
    } else if (!strcmp(n, "CustomCheckSoulUnite")) {
        uint32_t q = N5_SCRATCH + 0x300;  /* the walk has no battle object there */
        emu_write32(emu, bs + 0x44u, q);
        uint32_t side = frand() % 2;
        emu_write8(emu, q + 0x16u, (uint8_t) side);
        uint32_t ai = emu_read32(emu, 0x0800C158u) + 0xC0 * side;
        emu_write8(emu, ai + 0x18, (uint8_t) (frand() % 8 ? frand() % 12 : 0xFF));
        emu_write8(emu, st + 0x0C, (uint8_t) (frand() % 8 ? 1 : frand()));
        emu_write8(emu, st + 0x12, (uint8_t) (frand() % 8 ? 1 + frand() % 5 : 0));
        uint32_t flags = emu_read32(emu, sl + 0x48u);
        for (uint32_t k = 2; k <= 4; ++k) emu_write8(emu, flags + k, (uint8_t) (frand() % 4 ? 0xFF : frand()));
        emu_write32(emu, USED_SOULS, frand() % 2 ? 0 : frand() & 0xFFF);
        for (uint32_t k = 0; k < 30; ++k) emu_write16(emu, DECK + 2 * k, (uint16_t) (1 + frand() % 0x80));
        for (uint32_t k = 0; k < 0x20; ++k) emu_write16(emu, DARK_POOL + 2 * k, (uint16_t) (1 + frand() % 0x80));
    } else if (!strcmp(n, "CustomStepUniteArrow")) {
        c->r[0] = frand() % 19;
        c->r[1] = frand() % 2;
    } else if (!strcmp(n, "CustomShuffleUnpickedDeck") || !strcmp(n, "CustomPrepareShuffleScratch")
               || !strcmp(n, "CustomWriteBackShuffledDeck") || !strcmp(n, "CustomRefillCount")) {
        uint32_t hand = 5 + frand() % 6, picked = frand() % 8 ? frand() % 4 : frand() % (hand + 1);
        uint32_t rem = frand() % 4 ? hand + frand() % (31 - hand) : picked + frand() % (hand - picked + 1);
        emu_write8(emu, st + 0x11, (uint8_t) hand);
        emu_write8(emu, st + 0x12, (uint8_t) picked);
        emu_write8(emu, st + 0x15, (uint8_t) rem);
        for (uint32_t k = 0; k < 12; ++k) {
            /* at least the picked ones are flagged 0x200; even deck offsets */
            uint32_t fl = k < picked ? 3 : frand() % 8 == 0 ? 3 : 1;
            emu_write16(emu, st + 0x20 + 2 * k, (uint16_t) (2 * k | fl << 8));
        }
        for (uint32_t k = 0; k < 40; ++k) emu_write16(emu, SCRATCH_DECK + 2 * k, (uint16_t) frand());
        emu_write32(emu, RNG2_ADDR, frand());
    }
}
