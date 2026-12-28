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
#include "modern_tilemap_iwram.h"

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
    /* 5 picks (cprep7 D5): state 4, and each slot reads the locals [sp+4] and
     * [sp+0xC] that the asm never wrote; the Ex form takes them from the dead stack */
    if (pick > 5u) return -1;
    for (uint32_t i = 0; i < pick && pick < 5u; ++i)
        if (!fab8_ok(e, r5, 0x48u + i)) return -1;
    for (uint32_t i = 0; i < 10; ++i)
        if (!ef4c_ok(e, r5, 0x20u + 2 * i)) return -1;

    /* the C's inputs, from the state before any write */
    u16 picked[5] = { 0 }, hand[10];
    u8 soul[5] = { 0 }, flags[10];
    for (uint32_t i = 0; i < pick && pick < 5u; ++i) {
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
    if (pick == 5u)
        RomCustomRecomputeSelectableEx(picked, soul, 5u, hand, flags, rd32(e, sp - 28u), rd32(e, sp - 20u));
    else
        RomCustomRecomputeSelectable(picked, soul, pick, hand, flags);

    /* the asm's registers and frame: push {r4, r6, r7, lr}; sub sp, #0x10 */
    push_regs(e, c, 1u << 4 | 1u << 6 | 1u << 7, true);
    uint32_t f = sp - 32, mask = rd32(e, 0x0801FD7Cu);
    EmuCpu in = *c;
    in.r[13] = f;
    emu_write32(e, f + 8, pick == 5u ? 4u : 2u);
    in.r[3] = pick;
    if (pick && pick != 5u) {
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
    /* a negative count (picked > avail) runs on, in the asm and the C alike (cprep7 D4) */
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
    /* any r7: a shift of 32 or more gives 0, in the C too (cprep7 D2); C of the lsrs = bit 0 = (n == 0) */
    uint32_t n = c->r[7] & 0xFFu, ret = c->r[14];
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
    u32 r = RomCustomHandHasDeckOffEx(ewram_base(e), c->r[1], c->r[7]);
    c->r[0] = r;
    /* not found: Z from movs r0, #0, C from the last subs r3, #2 (no borrow only when the walk began at -2, a hand of 0) */
    c->cpsr = r ? nzcv(c->cpsr, 0, 0, 1, 0) : nzcv(c->cpsr, 0, 1, rd8(e, HAND_STATE + 0x11) == 0, 0);
}

static int hle_hand_has(Emu* e, EmuCpu* c, void* user) {
    uint32_t ret = c->r[14];
    /* any mask and a hand of 0 (cprep7 D3: the Ex form takes r7 and reads one slot, as the asm does) */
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
    in.r[7] = 0x200u;  /* ldr r7, =0x200 before the loop: the mask F63C tests */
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
    if (((base | off | end) & 1u) || end > 0x400u || end < 2u || off >= 0x400u) return false;
    if (off + 2 < end) return ram_ptr(e, base, end) != NULL;
    /* at or past the end (cprep7 D6): r2 never meets r6, so the asm (and the C)
     * copies on to the first 0xFFFF; accepted when one lies within 0x400 bytes */
    for (uint32_t r2 = off + 2; r2 < 0x400u; r2 += 2) {
        if (!ram_ptr(e, base, r2 + 2)) return false;
        if (rd16(e, base + r2) == 0xFFFFu) return true;
    }
    return false;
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

/* ---- N13 (C3-B2b): the draw path of the Custom Screen. Composite bodies are
 * written call by call over HleNest (hle_util.h): pushes, pops and the flags as
 * the asm's, RAM results from the decomp C (directly or in the callee's hook).
 * Literals are read from the ROM, as Blue Moon's graphics addresses differ. ---- */

static uint32_t n8(HleNest* n, uint32_t a) { return rd8(n->emu, a); }
static uint32_t n16(HleNest* n, uint32_t a) { return rd16(n->emu, a); }
static uint32_t n32(HleNest* n, uint32_t a) { return rd32(n->emu, a); }
static void n_w8(HleNest* n, uint32_t a, uint32_t v) { emu_write8(n->emu, a, (uint8_t) v); }
static bool need(HleNest* n, bool ok) {
    if (!ok) n->fail = true;
    return ok && !n->fail;
}
/* the custom state r5 points at: aligned EWRAM, len bytes */
static bool need_custom(HleNest* n, uint32_t len) {
    return need(n, in_ewram(n->c.r[5], len) && !(n->c.r[5] & 3u));
}
static uint8_t* iwram_base(Emu* e) { return ram_ptr(e, 0x03000000u, 0x8000u); }

#define DRAW_COUNT 0x03002038u

/* 0x080078A8 (r0-r3): one entry of the draw command queue */
static void b_draw_push(HleNest* n) {
    uint32_t count = n32(n, DRAW_COUNT);
    if (!need(n, count < 0x100u)) return;
    hle_push(n, 1u << 4 | 1u << 6 | 1u << 7, true);
    RomGbaDrawCmdQueuePush(iwram_base(n->emu), n->c.r[0], n->c.r[1], n->c.r[2], n->c.r[3]);
    hle_adds(n, count, 1);
    hle_pop(n, 1u << 4 | 1u << 6 | 1u << 7, true);
}

/* 0x08001DFC / 0x08001E18: push {r6, r7, lr}; mov lr, pc; bx the IWRAM routine
 * (0x030059E9 copy / 0x03005A5D fill; r0 = x, r1 = y, r2 = layer, r3 = source /
 * tile, r4 = width, r5 = height). The routine leaves r0 = x, r1 = y + h,
 * r4 = x + w, r5 = y + h, r2 = the last cell's offset or ~31 when it was off the
 * 32x32 map, r3 past the source (copy); Z and C of its last row compare. */
static void iwram_tilemap(HleNest* n, bool copy) {
    uint32_t x = n->c.r[0], y = n->c.r[1], layer = n->c.r[2], src = n->c.r[3], w = n->c.r[4], h = n->c.r[5];
    uint32_t sl = n->c.r[10];
    if (!need(n, w - 1u < 64u && h - 1u < 64u && layer < 4u && x + 64u < 192u && y + 64u < 192u &&
                     in_ewram(sl + 0x28u, 4) && !(sl & 3u)))
        return;
    /* the shadow map is in IWRAM, which the C of core_tilemap_rom.c does not write */
    uint32_t base = n32(n, sl + 0x28u) + (layer << 11);
    if (!need(n, !(base & 1u) && base >= 0x03000000u && base <= 0x03008000u - 0x800u)) return;
    const uint8_t* cells = NULL;
    if (copy) {
        if (src >= 0x08000000u && src < 0x08800000u - 2 * w * h) cells = hle_rom(n->emu) + (src - 0x08000000u);
        else if (in_ewram(src, 2 * w * h)) cells = ewram_base(n->emu) + (src - 0x02000000u);
        else if (src >= 0x03000000u && src <= 0x03008000u - 2 * w * h) /* rows built on the stack */
            cells = iwram_base(n->emu) + (src - 0x03000000u);
        if (!need(n, !(src & 1u) && cells)) return;
    }
    hle_push(n, 1u << 6 | 1u << 7, true);
    emu_write32(n->emu, n->c.r[13] - 4, x);
    uint8_t* map = iwram_base(n->emu) + (base - 0x03000000u);
    if (copy) {
        RomGbaBgShadowCopyRect(map, cells, (s32) x, (s32) y, (s32) w, (s32) h);
        n->c.r[3] = src + 2 * w * h;
    } else {
        RomGbaBgShadowFillRect(map, (s32) x, (s32) y, (u16) src, (s32) w, (s32) h);
    }
    uint32_t lx = x + w - 1, ly = y + h - 1;
    n->c.r[2] = ((lx | ly) & ~31u) ? ~31u : (ly << 6) + (lx << 1);
    n->c.r[1] = y + h;
    n->c.r[4] = x + w;
    n->c.r[5] = y + h;
    hle_cmp(n, y + h, y + h);
    n->c.r[14] = copy ? 0x08001E04u : 0x08001E20u;
    n->cyc += (int) (w * h) * (copy ? 22 : 18);
    hle_pop(n, 1u << 6 | 1u << 7, true);
}
static void b_bg_copy(HleNest* n) { iwram_tilemap(n, true); }
static void b_bg_fill(HleNest* n) { iwram_tilemap(n, false); }

/* 0x0801EEB8: the ADD button's cells cleared */
static void b_clear_add(HleNest* n) {
    hle_push(n, 1u << 4 | 1u << 5, true);
    n->c.r[0] = 0x0F, n->c.r[1] = 4, n->c.r[2] = 3, n->c.r[3] = 0, n->c.r[4] = 7, n->c.r[5] = 2;
    hle_nz(n, 2);
    hle_call(n, "BgFillRect", 0x0801EEC6u);
    hle_pop(n, 1u << 4 | 1u << 5, true);
}

/* 0x0801EE6C: blink the ADD button */
static void b_add_blink(HleNest* n) {
    if (!need_custom(n, 0x44)) return;
    hle_push(n, 1u << 4 | 1u << 5, true);
    hle_call(n, "BattleCanShowAddButton", 0x0801EE6Eu);
    if (n->fail) return;
    hle_cmp(n, n->c.r[0], 0);
    if (n->c.r[0]) {
        n->c.r[0] = n32(n, n->c.r[5] + 0x40u) & 0x1Fu;
        n->c.r[1] = 0x1F;
        hle_cmp(n, n->c.r[0], 0x1C);
        if (n->c.r[0] >= 0x1Cu) {
            hle_call(n, "CustomClearAddButtonTilemap", 0x0801EE80u);
        } else {
            n->c.r[0] = 0x0F, n->c.r[1] = 4, n->c.r[2] = 3, n->c.r[3] = n32(n, 0x0801EE98u);
            n->c.r[4] = 7, n->c.r[5] = 2;
            hle_nz(n, 2);
            hle_call(n, "IwramBgCopyTilemap1", 0x0801EE92u);
        }
    }
    hle_pop(n, 1u << 4 | 1u << 5, true);
}

/* 0x0801FAE0: the hand's palettes and tiles */
static void b_refresh_hand(HleNest* n) {
    hle_push(n, 1u << 4 | 1u << 5, true);
    hle_call(n, "CustomUpdateHandTilePalettes", 0x0801FAE2u);
    if (n->fail) return;
    n->c.r[0] = 0, n->c.r[1] = 0x0D, n->c.r[2] = 3, n->c.r[3] = n32(n, 0x0801FB60u), n->c.r[4] = 0x0F, n->c.r[5] = 6;
    hle_nz(n, 6);
    hle_call(n, "IwramBgCopyTilemap1", 0x0801FAF2u);
    hle_pop(n, 1u << 4 | 1u << 5, true);
}

/* 0x0801FB6E(r0 = picked slot, r1 = highlighted, r2 = skip the map copy) */
static void b_slot_frame(HleNest* n) {
    uint32_t slot = n->c.r[0], hl = n->c.r[1], skip = n->c.r[2], sl = n->c.r[10];
    if (!need(n, hl <= 1u && slot + 1u <= 12u && skip <= 1u)) return;
    uint32_t base = 0x02036170u + ((slot << 1) + 3u) * 0x1Eu + 0x16u;
    hle_push(n, 1u << 4 | 1u << 5 | 1u << 6, true);
    RomCustomDrawPickedSlotFrame(ewram_base(n->emu), sl, slot, hl, 1);
    n->c.r[0] = n16(n, base + 0x22u);
    n->c.r[1] = base;
    n->c.r[3] = 0x3FF;
    /* 0x08001DFC pushes r6: the last table offset (popped below) */
    n->c.r[6] = n16(n, n32(n, 0x0801FBD8u) + 12);
    hle_cmp(n, skip, 0);
    if (!skip) {
        n->c.r[0] = 0, n->c.r[1] = 3, n->c.r[2] = 3, n->c.r[3] = n32(n, 0x0801FBECu), n->c.r[4] = 0x0F, n->c.r[5] = 0x0A;
        hle_nz(n, 0x0A);
        hle_call(n, "IwramBgCopyTilemap1", 0x0801FBD0u);
    }
    hle_pop(n, 1u << 4 | 1u << 5 | 1u << 6, true);
}

/* 0x0801F898: redraw everything the selection changed; [r5+0x1F] = 1 */
static void b_refresh_all(HleNest* n) {
    if (!need_custom(n, 0x222)) return;
    uint32_t r5 = n->c.r[5];
    hle_push(n, 0, true);
    hle_call(n, "CustomRecomputeSelectable", 0x0801F89Au);
    hle_call(n, "CustomCheckSoulUnite", 0x0801F89Eu);
    hle_call(n, "CustomSelectButtonState", 0x0801F8A2u);
    hle_call(n, "CustomRefreshHandTilemap", 0x0801F8A6u);
    if (n->fail) return;
    uint32_t pick = n8(n, r5 + 0x12u);
    n->c.r[0] = pick - 1;
    hle_cmp(n, pick, 1);
    n->c.r[1] = 1;
    n->c.r[2] = 0;
    hle_nz(n, 0);
    hle_call(n, "CustomDrawPickedSlotFrame", 0x0801F8B2u);
    if (n->fail) return;
    n->c.r[0] = 1;
    hle_nz(n, 1);
    n_w8(n, r5 + 0x1Fu, 1);
    hle_pop(n, 0, true);
}

/* 0x0801EE38(r0 = x, r1 = y, r6 = frame table): the four cursor corners */
static void b_cursor_oam(HleNest* n) {
    uint32_t x = n->c.r[0], y = n->c.r[1], table = n->c.r[6], r5 = n->c.r[5];
    uint32_t count = n32(n, DRAW_COUNT);
    if (!need_custom(n, 0x44) || !need(n, count <= 0xFCu && table >= 0x08000000u && table < 0x087FFF00u && !(table & 3u)))
        return;
    uint32_t frame = (n32(n, r5 + 0x40u) >> 3) & 1u, at = ((x - 3u) << 16) + (y - 3u), tbl = table + (frame << 4);
    hle_push(n, 1u << 4 | 1u << 5, true);
    RomCustomPushCursorOam(ewram_base(n->emu), iwram_base(n->emu), hle_rom(n->emu), HLE_ROM_SIZE, r5, x, y, table);
    /* the frame of the last 0x080078A8 call: {r4, r6, r7, lr} */
    n->c.r[4] = at, n->c.r[6] = 0;
    n->c.r[14] = 0x0801EE63u;
    hle_push(n, 1u << 4 | 1u << 6 | 1u << 7, true);
    n->c.r[13] += 16;
    n->c.r[0] = n32(n, tbl) + at;
    n->c.r[1] = 0xD360u + frame;
    n->c.r[2] = 0, n->c.r[3] = 0;
    n->c.r[6] = 0xFFFFFFFCu;
    hle_cmp(n, 0, 4);
    hle_pop(n, 1u << 4 | 1u << 5, true);
    n->cyc += 4 * 40;
}

/* 0x0801ED74, 0x0801EDA4, 0x0801EDD4, 0x0801EE08: 0x0801EE38 with their table */
static void cursor_call(HleNest* n, uint32_t lit, uint32_t bl_addr, bool fixed) {
    hle_push(n, 1u << 6, true);
    if (fixed) {
        n->c.r[0] = 0x38, n->c.r[1] = 0x80;
        hle_nz(n, 0x80);
    }
    n->c.r[6] = n32(n, lit);
    hle_call(n, "CustomPushCursorOam", bl_addr);
    hle_pop(n, 1u << 6, true);
}
static void b_cursor_main(HleNest* n) { cursor_call(n, 0x0801ED80u, 0x0801ED78u, false); }
static void b_cursor_sub(HleNest* n) { cursor_call(n, 0x0801EDB0u, 0x0801EDA8u, false); }
static void b_cursor_main_at(HleNest* n) { cursor_call(n, 0x0801EDE4u, 0x0801EDDCu, true); }
static void b_cursor_sub_at(HleNest* n) { cursor_call(n, 0x0801EE14u, 0x0801EE0Cu, false); }

/* 0x0801EECC: the gauge's scroll-in sprite */
static void b_gauge(HleNest* n) {
    uint32_t sl = n->c.r[10];
    if (!need(n, in_ewram(sl + 8u, 4) && !(sl & 3u))) return;
    uint32_t p = n32(n, sl + 8u);
    if (!need(n, in_ewram(p + 0x18u, 2) && !(p & 1u))) return;
    hle_push(n, 0, true);
    uint32_t v = n16(n, p + 0x18u);
    n->c.r[1] = v;
    hle_cmp(n, v, 0x28);
    if (v <= 0x28u) {
        n->c.r[0] = (((0x18u - v) & 0x1FFu) << 16) + n32(n, 0x0801EEF4u);
        n->c.r[1] = n32(n, 0x0801EEF8u);
        n->c.r[2] = 0, n->c.r[3] = 0;
        hle_nz(n, 0);
        hle_call(n, "DrawCmdQueuePush", 0x0801EEECu);
    }
    hle_pop(n, 0, true);
}

/* 0x0801EF00: the OK button's sprite and, every 8th tick, its tiles */
static void b_ok_button(HleNest* n) {
    if (!need_custom(n, 0x44)) return;
    uint32_t r5 = n->c.r[5], state = n8(n, r5 + 2u);
    hle_push(n, 1u << 4 | 1u << 5 | 1u << 6, true);
    n->c.r[0] = state;
    hle_cmp(n, state, 0x18);
    if (state != 0x18u) hle_cmp(n, state, 0x1C);
    if (state != 0x18u && state != 0x1Cu) {
        uint32_t tick = n32(n, r5 + 0x40u);
        n->c.r[5] = tick;
        n->c.r[4] = tick & 7u;
        hle_nz(n, tick & 7u);
        hle_cmp(n, n->c.r[4], 1);
        if (n->c.r[4] == 1u) {
            n->c.r[3] = (tick & 8u) << 6;
            n->c.r[0] = n32(n, 0x0801EF40u) + n->c.r[3];
            n->c.r[1] = n32(n, 0x0801EF44u);
            n->c.r[2] = n32(n, 0x0801EF48u);
            hle_call(n, "DmaQueue_PushMode2", 0x0801EF24u);
        }
        n->c.r[0] = n32(n, 0x0801EF38u);
        n->c.r[1] = n32(n, 0x0801EF3Cu);
        n->c.r[2] = 0, n->c.r[3] = 0;
        hle_nz(n, 0);
        hle_call(n, "DrawCmdQueuePush", 0x0801EF30u);
    }
    hle_pop(n, 1u << 4 | 1u << 5 | 1u << 6, true);
}

/* 0x0801F59C(r0 = packed chip): its icon's address */
static void b_icon_addr(HleNest* n) {
    hle_push(n, 1u << 1 | 1u << 2, true);
    uint32_t raw = n->c.r[0], blank = n32(n, 0x0801F5B4u);
    u32 addr = RomCustomGetChipIconAddr(raw, hle_rom(n->emu), HLE_ROM_SIZE, CHIP_TABLE, blank);
    n->c.r[2] = 0x1FF;
    n->c.r[0] = raw & 0x1FFu;
    hle_cmp(n, n->c.r[0], 0x1FF);
    if (n->c.r[0] != 0x1FFu) hle_call(n, "GetChipRecord", 0x0801F5AAu);
    n->c.r[0] = addr;
    hle_pop(n, 1u << 1 | 1u << 2, true);
}

/* the C's DMA pushes, as bl 0x0800087C from bl_addr */
typedef struct { HleNest* n; uint32_t bl_addr, left; } DmaCtx;
static void dma_call(u32 src, u32 dst, u32 size, void* ctx) {
    DmaCtx* d = ctx;
    HleNest* n = d->n;
    n->c.r[0] = src, n->c.r[1] = dst, n->c.r[2] = size;
    hle_call(n, "DmaQueue_PushMode2", d->bl_addr);
}

/* 0x0801F58C(r0 = packed chip, r1 = VRAM): push the icon; r1 += 0x80 */
static void b_icon_dma(HleNest* n) {
    hle_push(n, 1u << 2 | 1u << 3, true);
    uint32_t raw = n->c.r[0], dst = n->c.r[1];
    hle_call(n, "CustomGetChipIconAddr", 0x0801F58Eu);
    if (n->fail) return;
    n->c.r[2] = 0x80;
    hle_nz(n, 0x80);
    DmaCtx d = { n, 0x0801F594u, 0 };
    RomCustomPushChipIconDma(raw, dst, hle_rom(n->emu), HLE_ROM_SIZE, CHIP_TABLE, n32(n, 0x0801F5B4u), dma_call, &d);
    hle_adds(n, n->c.r[1], 0x80);
    n->c.r[1] += 0x80;
    hle_pop(n, 1u << 2 | 1u << 3, true);
}

/* 0x0801F5BC(r0 = code, r1 = VRAM): push the code letter's tile; r1 += 0x40 */
static void b_code_dma(HleNest* n) {
    hle_push(n, 1u << 2 | 1u << 3, true);
    hle_call(n, "CustomCodeTileAddr", 0x0801F5BEu);
    if (n->fail) return;
    n->c.r[2] = 0x40;
    hle_nz(n, 0x40);
    hle_call(n, "DmaQueue_PushMode2", 0x0801F5C4u);
    if (n->fail) return;
    hle_adds(n, n->c.r[1], 0x40);
    n->c.r[1] += 0x40;
    hle_pop(n, 1u << 2 | 1u << 3, true);
}

/* ---- the chip pick gates: 0x08008592 (icon), 0x080085F4 (pick) ---- */

/* The first part both share: push {r1-r7, lr}; r6 = (battle mode >= 0x46) |
 * (battle flags & 0x10); push {r6}; then the Mega/Giga limit. false = the asm's
 * limit branch is taken. */
static bool gate_head(HleNest* n, uint32_t base, bool* over) {
    uint32_t sl = n->c.r[10], raw = n->c.r[0];
    if (!need(n, in_ewram(sl + 0x18u, 4) && !(sl & 3u) && in_ewram(sl + 0x84u, 4))) return false;
    uint32_t st = n32(n, sl + 0x18u), keys = n32(n, sl + 0x84u);
    if (!need(n, in_ewram(st, 0x34) && !(st & 3u) && in_ewram(keys, 0x200))) return false;
    hle_push(n, 0xFEu, true);
    n->c.r[4] = raw;
    n->c.r[6] = 0;
    n->c.r[0] = n8(n, st + 0x0Fu); /* 0x08007E46 */
    n->c.r[14] = (base + 6u + 4u) | 1u;
    hle_cmp(n, n->c.r[0], 0x46);
    if (n->c.r[0] >= 0x46u) n->c.r[6] = 1;
    n->c.r[14] = (base + 0x10u + 4u) | 1u; /* bl 0x08022DB0 */
    hle_push(n, 0, true);
    /* 0x08022DB0 sits 4 bytes later in Blue Moon: take its address from the bl */
    uint32_t hi = n16(n, base + 0x10u), lo = n16(n, base + 0x12u);
    uint32_t off = ((hi & 0x7FFu) << 12) | ((lo & 0x7FFu) << 1);
    if (off & 0x400000u) off -= 0x800000u;
    hle_call(n, "BattleFlagsGet", base + 0x14u + off + 2u);
    if (n->fail) return false;
    n->c.r[1] = 0x10;
    n->c.r[0] &= 0x10u;
    hle_nz(n, n->c.r[0]);
    hle_pop(n, 0, true);
    n->c.r[6] |= n->c.r[0];
    hle_nz(n, n->c.r[6]);
    hle_push(n, 1u << 6, false);
    n->c.r[0] = raw >> 9;
    hle_cmp(n, n->c.r[0], 0x1B);
    *over = false;
    if (n->c.r[0] == 0x1Bu) return true;
    n->c.r[0] = raw & 0x1FFu;
    hle_call(n, "GetChipRecord", base + 0x22u);
    if (n->fail) return false;
    uint32_t cls = n8(n, n->c.r[0] + 8u);
    n->c.r[6] = cls;
    hle_cmp(n, cls, 1);
    if (cls != 1u) hle_cmp(n, cls, 2);
    if (cls != 1u && cls != 2u) return true;
    n->c.r[0] = n8(n, st + 0x0Du);
    n->c.r[1] = 0x12u + cls;
    hle_adds(n, 0x12, cls);
    hle_call(n, "NaviByteSide", base + 0x3Au);
    if (n->fail) return false;
    n->c.r[1] = n8(n, n32(n, 0x080086F8u) + cls);
    hle_cmp(n, n->c.r[1], n->c.r[0]);
    *over = n->c.r[1] > n->c.r[0];
    return true;
}

/* 0x080063C8: Z = the chip's two key bytes agree. push {r1-r7, lr}, a leaf. */
static void chip_key_gate(HleNest* n, uint32_t bl_addr) {
    n->c.r[14] = (bl_addr + 4u) | 1u;
    hle_push(n, 0xFEu, true);
    uint32_t id = n->c.r[0], key = n16(n, 0x080063D4u) & 0xFFu;
    uint32_t a = n8(n, 0x02000670u + id) ^ key, b = n8(n, n32(n, n->c.r[10] + 0x84u) + id);
    hle_cmp(n, a, b);
    if (a != b) {
        n->c.r[0] = 1;
        hle_nz(n, 1);
    }
    hle_pop(n, 0xFEu, true);
}

static const struct RomChipRecord44* chip_table_of(Emu* e) {
    return (const struct RomChipRecord44*) (const void*) (hle_rom(e) + (CHIP_TABLE - 0x08000000u));
}
static bool is_bm(Emu* e) {
    char code[16];
    emu_game_code(e, code);
    return !strcmp(code, "AGB-B4BE");
}

/* Both gates take the C's verdict only when it agrees with the Z flag the asm
 * would leave: core_custom_pick_rom.c on this base has the two games' chip keys
 * swapped (fixed in Gemini's cprep23), so such calls are declined. */
/* 0x08008592(r0 = packed chip): r0 = r6, Z = the icon gate passes. Declined
 * when the Mega/Giga limit is exceeded: the asm passes it there (cmp r0, r0),
 * the C refuses it. */
static void b_gate_icon(HleNest* n) {
    uint32_t raw = n->c.r[0];
    bool over;
    if (!gate_head(n, 0x08008592u, &over) || !need(n, !over)) return;
    u32 passed = 0;
    u32 r6 = RomGbaPickGateCheckIcon(ewram_base(n->emu), n->c.r[10], (u16) raw, chip_table_of(n->emu), 0x400,
                                     is_bm(n->emu), &passed);
    n->c.r[0] = raw & 0x1FFu;
    n->c.r[1] = n32(n, 0x080086F4u);
    hle_cmp(n, n->c.r[0], n->c.r[1]);
    if (n->c.r[0] >= n->c.r[1]) {
        hle_cmp(n, n->c.r[0], n->c.r[0]);
    } else {
        chip_key_gate(n, 0x080085E8u);
    }
    if (!need(n, passed == !!(n->c.cpsr & EMU_CPSR_Z))) return;
    hle_pop(n, 1u << 0, false);
    n->c.r[0] = r6;
    hle_pop(n, 0xFEu, true);
}

/* 0x080085F4(r0 = packed chip): r0 = r6, Z = may be picked (limit, key, code) */
static void b_gate_pick(HleNest* n) {
    uint32_t raw = n->c.r[0];
    bool over;
    if (!gate_head(n, 0x080085F4u, &over)) return;
    u32 passed = 0;
    u32 r6 = RomGbaPickGateCheck(ewram_base(n->emu), n->c.r[10], (u16) raw, chip_table_of(n->emu), 0x400,
                                 is_bm(n->emu), &passed);
    if (over) {
        n->c.r[0] = 0;
        hle_cmp(n, 0, 1);
    } else {
        uint32_t id = raw & 0x1FFu, code = raw >> 9;
        n->c.r[1] = code;
        n->c.r[0] = id;
        hle_cmp(n, code, 0x1B);
        if (code == 0x1Bu) n->c.r[1] = 0xFF;
        n->c.r[2] = n32(n, 0x080086F4u);
        hle_cmp(n, id, n->c.r[2]);
        if (id >= n->c.r[2]) n->c.r[1] = 0xFF;
        /* bl 0x0800642C */
        n->c.r[14] = 0x08008659u;
        hle_push(n, 0xFEu, true);
        uint32_t want = n->c.r[1];
        n->c.r[7] = id;
        n->c.r[4] = want;
        chip_key_gate(n, 0x08006432u);
        uint32_t r0 = 1;
        if (n->c.cpsr & EMU_CPSR_Z) {
            hle_cmp(n, want, 0xFF);
            if (want == 0xFFu) {
                r0 = 0;
            } else {
                n->c.r[0] = id;
                hle_call(n, "GetChipRecord", 0x0800643Eu);
                if (n->fail) return;
                uint32_t rec = n->c.r[0];
                for (uint32_t i = 0; i < 4 && r0; ++i) {
                    n->c.r[3] = n8(n, rec + i);
                    hle_cmp(n, n->c.r[3], want);
                    if (n->c.r[3] == want) r0 = 0;
                }
            }
        }
        n->c.r[0] = r0;
        hle_nz(n, r0);
        hle_pop(n, 0xFEu, true);
    }
    if (!need(n, passed == !!(n->c.cpsr & EMU_CPSR_Z))) return;
    hle_pop(n, 1u << 0, false);
    n->c.r[0] = r6;
    hle_pop(n, 0xFEu, true);
}

/* 0x080202D6 (icon) and 0x08020306 (pick): r0 = the chip, or 0x3784 when the
 * gate refuses it and no dark-chip slot is under the cursor */
static void gate_wrap(HleNest* n, const char* gate, uint32_t bl_gate, uint32_t bl_slot) {
    uint32_t raw = n->c.r[0];
    hle_push(n, 0xFEu, true);
    n->c.r[4] = raw;
    n->c.r[1] = 0x1FF;
    hle_cmp(n, raw, 0x1FF);
    bool refuse = false;
    if (raw != 0x1FFu) {
        hle_call(n, gate, bl_gate);
        if (n->fail) return;
        if (!(n->c.cpsr & EMU_CPSR_Z)) {
            hle_cmp(n, n->c.r[0], 0);
            if (!n->c.r[0]) {
                refuse = true;
            } else {
                if (!need_custom(n, 0x38)) return;
                uint32_t r5 = n->c.r[5];
                n->c.r[1] = n8(n, r5 + 0x0Au);
                n->c.r[0] = (5u * n8(n, r5 + 0x0Bu) + n->c.r[1]) * 2u + 0x20u;
                hle_adds(n, n->c.r[0] - 0x20u, 0x20);
                hle_call(n, "CustomSlotReadChip", bl_slot);
                if (n->fail) return;
                refuse = !!(n->c.cpsr & EMU_CPSR_Z);
            }
        }
    }
    if (refuse) {
        n->c.r[0] = n32(n, 0x08020338u);
    } else {
        n->c.r[0] = raw;
        n->c.cpsr = set_cv(nz(n->c.cpsr, raw), 0, 0);
    }
    hle_pop(n, 0xFEu, true);
}
static void b_icon_gate(HleNest* n) { gate_wrap(n, "BattleCheckChipIcon", 0x080202E0u, 0x080202F8u); }
static void b_pick_gate(HleNest* n) { gate_wrap(n, "BattleCheckChipPickWithCode", 0x08020310u, 0x08020328u); }

/* 0x0801F580: the gated chip's icon */
static void b_gated_icon_dma(HleNest* n) {
    hle_push(n, 1u << 2 | 1u << 3, true);
    hle_call(n, "CustomIconGate", 0x0801F582u);
    hle_call(n, "CustomPushChipIconDma", 0x0801F586u);
    if (n->fail) return;
    hle_pop(n, 1u << 2 | 1u << 3, true);
}

/* 0x0801F728(r0 = chip, r1 = picked slot) */
static void b_picked_icon_dma(HleNest* n) {
    uint32_t slot = n->c.r[1];
    hle_push(n, 1u << 1 | 1u << 2, true);
    n->c.r[2] = 0x80u * slot;
    hle_nz(n, n->c.r[2]);
    n->c.r[1] = n32(n, 0x0801F738u);
    hle_adds(n, n->c.r[1], n->c.r[2]);
    n->c.r[1] += n->c.r[2];
    hle_call(n, "CustomGateAndPushChipIconDma", 0x0801F732u);
    if (n->fail) return;
    hle_pop(n, 1u << 1 | 1u << 2, true);
}

/* 0x0801F8BC: a Unite offer -> phase 2; r0 = 0 then, else 1 */
static void b_try_unite(HleNest* n) {
    if (!need_custom(n, 0x10)) return;
    uint32_t r5 = n->c.r[5], offer = n8(n, r5 + 0x0Du), phase = n8(n, r5 + 0x0Cu);
    hle_push(n, 0, true);
    u32 r = RomCustomTryActivateUnitePhase(ewram_base(n->emu), r5);
    n->c.r[0] = offer;
    hle_cmp(n, offer, 0);
    if (offer) {
        n->c.r[1] = phase;
        hle_cmp(n, phase, 2);
        if (phase != 2u) n->c.r[1] = 2;
    }
    n->c.r[0] = r;
    hle_nz(n, r);
    hle_pop(n, 0, true);
}

/* 0x08007ECA(r0 = bits): [[sl+0x18]+0x11] |= r0 */
static void b_set_flags11(HleNest* n) {
    uint32_t sl = n->c.r[10];
    if (!need(n, in_ewram(sl + 0x18u, 4) && !(sl & 3u) && in_ewram(n32(n, sl + 0x18u), 0x12))) return;
    uint32_t st = n32(n, sl + 0x18u);
    RomBattleStateSetFlags11(ewram_base(n->emu), sl, (u8) n->c.r[0]);
    n->c.r[1] = n8(n, st + 0x11u) | (n->c.r[0] & 0xFFu) | n->c.r[0];
    n->c.r[3] = st;
    hle_nz(n, n->c.r[1]);
}

/* 0x08020340: [r5+2] = [r5+0x18] and battle state bit 0 */
static void b_exit_restore(HleNest* n) {
    if (!need_custom(n, 0x1A)) return;
    uint32_t r5 = n->c.r[5];
    hle_push(n, 0, true);
    n->c.r[0] = n8(n, r5 + 0x18u);
    n_w8(n, r5 + 2u, n->c.r[0]);
    n->c.r[0] = 1;
    hle_nz(n, 1);
    hle_call(n, "BattleStateSetFlags11", 0x08020348u);
    if (n->fail) return;
    hle_pop(n, 0, true);
}

/* 0x0801E89C: after the fade, next phase (or wait: [r5] = 8). 0x08005B7C
 * (ScreenFadeIsBusy, a leaf) is modelled: r3 = 0, r1 = 1, r0 = the byte */
static void b_wait_fade(HleNest* n) {
    if (!need_custom(n, 0x54)) return;
    uint32_t r5 = n->c.r[5], fade = n32(n, 0x08005C30u);
    if (!need(n, fade + 3u - 0x02000000u < 0x40000u || fade + 3u - 0x03000000u < 0x8000u)) return;
    hle_push(n, 0, true);
    uint32_t busy = n8(n, fade + 3u);
    n->c.r[3] = 0;
    n->c.r[1] = 1;
    n->c.r[14] = 0x0801E8A3u;
    hle_adds(n, fade, 0);
    n->c.r[0] = busy;
    hle_cmp(n, busy, 1);
    hle_cmp(n, busy, 0);
    if (!busy) {
        uint32_t v = n32(n, r5 + 0x50u);
        n->c.r[0] = v;
        hle_cmp(n, v, 0x10);
        n->c.r[0] = v == 0x10u ? 0 : 8;
        hle_nz(n, n->c.r[0]);
    }
    RomCustomWaitFadeStep(ewram_base(n->emu), r5, busy);
    hle_pop(n, 0, true);
}

/* 0x0801EA9A(r0 = side, r1 = stat, r2 = default): the override of a navi stat */
static void b_clamp_stat(HleNest* n) {
    uint32_t side = n->c.r[0], stat = n->c.r[1], def = n->c.r[2];
    hle_push(n, 1u << 4 | 1u << 6 | 1u << 7, true);
    n->c.r[4] = side, n->c.r[6] = stat, n->c.r[7] = def;
    hle_cmp(n, stat, 0x12);
    if (stat != 0x12u) hle_cmp(n, stat, 0x0E);
    if (stat != 0x12u && stat != 0x0Eu) hle_cmp(n, stat, 0x0F);
    if (stat == 0x12u || stat == 0x0Eu || stat == 0x0Fu) {
        hle_call(n, "NaviByteSide", stat == 0x12u ? 0x0801EAD2u : stat == 0x0Eu ? 0x0801EAC0u : 0x0801EAAEu);
        if (n->fail) return;
        uint32_t cur = n->c.r[0];
        u32 r = RomCustomClampNaviStatOverride(ewram_base(n->emu), side, stat, def);
        if (stat == 0x12u) {
            hle_cmp(n, cur, 2);
        } else {
            hle_cmp(n, cur, 0);
            if (cur) hle_cmp(n, cur, stat == 0x0Eu ? 0x0A : 6);
        }
        n->c.r[7] = r;
        n->c.r[0] = side;
        n->c.r[1] = stat;
        n->c.r[2] = r;
        n->c.cpsr = set_cv(nz(n->c.cpsr, r), 0, 0);
    }
    hle_pop(n, 1u << 4 | 1u << 6 | 1u << 7, true);
}

/* 0x0801EB06: count the folder's chips per class at 0x02037BD8 */
static void b_count_classes(HleNest* n) {
    uint32_t len = 0;
    while (len < 0x40u && n16(n, 0x02037A42u + 2 * len) != 0xFFFFu) ++len;
    if (!need(n, len < 0x40u)) return;
    hle_push(n, 1u << 4 | 1u << 6 | 1u << 7, true);
    uint32_t counts[3] = { n8(n, 0x02037BD8u), n8(n, 0x02037BD9u), n8(n, 0x02037BDAu) };
    n->c.r[6] = 0xFFFF;
    n->c.r[7] = n32(n, 0x0801EB3Cu);
    for (uint32_t i = 0; i < len; ++i) {
        uint32_t v = n16(n, 0x02037A42u + 2 * i);
        n->c.r[4] = 0x02037A42u + 2 * i;
        n->c.r[0] = v;
        n->c.r[1] = v >> 9;
        if (v >> 9 == 0x1Bu) continue;
        n->c.r[0] = v & 0x1FFu;
        hle_call(n, "GetChipRecord", 0x0801EB22u);
        if (n->fail) return;
        uint32_t cls = n8(n, n->c.r[0] + 8u);
        n->c.r[0] = cls;
        if (cls <= 2u) {
            n->c.r[1] = counts[cls] + 1u; /* ldrb, adds: r1 is not cut to a byte */
            counts[cls] = n->c.r[1] & 0xFFu;
        }
    }
    RomCustomCountFolderChipClasses(ewram_base(n->emu), chip_table_of(n->emu), 0x400);
    n->c.r[0] = 0xFFFF;
    hle_cmp(n, 0xFFFF, 0xFFFF);
    n->cyc += (int) len * 20;
    hle_pop(n, 1u << 4 | 1u << 6 | 1u << 7, true);
}

/* 0x0801FDEC(r0 = src, r1 = VRAM, r3 = count): push the same 0x40 bytes count times */
static void repeat_call(u32 src, u32 dst, u32 size, void* ctx) {
    DmaCtx* d = ctx;
    HleNest* n = d->n;
    if (n->fail) return;
    n->c.r[0] = src, n->c.r[1] = dst, n->c.r[2] = size, n->c.r[4] = d->left;
    hle_call(n, "DmaQueue_PushMode2", d->bl_addr);
    if (n->fail) return;
    hle_adds(n, dst, size);
    n->c.r[1] = dst + size;
    hle_cmp(n, d->left, 1);
    --d->left;
}
static void b_repeat_dma(HleNest* n) {
    uint32_t count = n->c.r[3];
    if (!need(n, count - 1u < 32u)) return;
    hle_push(n, 0x1Fu, true);
    DmaCtx d = { n, 0x0801FDF2u, count };
    RomCustomPushDmaRepeat64(n->c.r[0], n->c.r[1], count, repeat_call, &d);
    if (n->fail) return;
    hle_pop(n, 0x1Fu, true);
}

/* one bl 0x0801FDEC with the literals at src_lit and dst_lit */
static void repeat_from(HleNest* n, uint32_t src_lit, uint32_t dst_lit, uint32_t count, uint32_t bl_addr) {
    n->c.r[1] = n32(n, dst_lit);
    n->c.r[0] = n32(n, src_lit);
    n->c.r[3] = count;
    hle_nz(n, count);
    hle_call(n, "CustomPushDmaRepeat64", bl_addr);
}
static void push_from(HleNest* n, uint32_t src, uint32_t dst_lit, uint32_t size, uint32_t bl_addr) {
    n->c.r[0] = src;
    n->c.r[1] = n32(n, dst_lit);
    n->c.r[2] = size;
    hle_call(n, "DmaQueue_PushMode2", bl_addr);
}

/* 0x0801FDFE: the chip window's frame preview */
static void b_preview_frame(HleNest* n) {
    if (!need_custom(n, 0x20)) return;
    uint32_t r5 = n->c.r[5];
    hle_push(n, 0, true);
    repeat_from(n, 0x0801FED8u, 0x0801FED4u, 8, 0x0801FE06u);
    if (n->fail) return;
    uint32_t pick = n8(n, r5 + 0x12u), off = pick ? 4 : 0;
    n->c.r[1] = pick;
    hle_cmp(n, pick, 0);
    if (pick) n->c.r[1] = 4, hle_nz(n, 4);
    else n->c.r[1] = 0;
    n->c.r[0] = n32(n, n32(n, 0x0801FE34u) + off);
    push_from(n, n->c.r[0], 0x0801FEBCu, n32(n, 0x0801FEC0u), 0x0801FE1Au);
    push_from(n, n32(n, 0x0801FE40u), 0x0801FEC8u, 0x20, 0x0801FE24u);
    if (n->fail) return;
    repeat_from(n, 0x0801FED0u, 0x0801FECCu, 4, 0x0801FE2Eu);
    if (n->fail) return;
    hle_pop(n, 0, true);
}

/* 0x0801FE44 (OK) and 0x0801FE78 (ADD) previews */
static void b_preview_ok(HleNest* n) {
    hle_push(n, 0, true);
    repeat_from(n, 0x0801FED8u, 0x0801FED4u, 8, 0x0801FE4Cu);
    push_from(n, n32(n, 0x0801FE70u), 0x0801FEBCu, n32(n, 0x0801FEC0u), 0x0801FE56u);
    push_from(n, n32(n, 0x0801FE74u), 0x0801FEC8u, 0x20, 0x0801FE60u);
    if (n->fail) return;
    repeat_from(n, 0x0801FED0u, 0x0801FECCu, 4, 0x0801FE6Au);
    if (n->fail) return;
    hle_pop(n, 0, true);
}
static void b_preview_add(HleNest* n) {
    if (!need_custom(n, 0x20)) return;
    uint32_t r5 = n->c.r[5];
    hle_push(n, 0, true);
    repeat_from(n, 0x0801FED8u, 0x0801FED4u, 8, 0x0801FE80u);
    push_from(n, n32(n, 0x0801FEB8u), 0x0801FEBCu, n32(n, 0x0801FEC0u), 0x0801FE8Au);
    push_from(n, n32(n, 0x0801FEC4u), 0x0801FEC8u, 0x20, 0x0801FE94u);
    if (n->fail) return;
    repeat_from(n, 0x0801FED0u, 0x0801FECCu, 3, 0x0801FE9Eu);
    if (n->fail) return;
    uint32_t digit = n8(n, r5 + 0x1Au);
    n->c.r[2] = n32(n, 0x0801FEDCu);
    n->c.r[0] = digit * 0x40u + n->c.r[2];
    hle_adds(n, digit * 0x40u, n->c.r[2]);
    push_from(n, n->c.r[0], 0x0801FEE0u, 0x40, 0x0801FEB0u);
    if (n->fail) return;
    hle_pop(n, 0, true);
}

HLE_FIXED(hle_draw_push, b_draw_push, 44, false)
HLE_BODY(hle_bg_copy, b_bg_copy, 20, false)
HLE_BODY(hle_bg_fill, b_bg_fill, 20, false)
HLE_BODY(hle_clear_add, b_clear_add, 30, false)
HLE_FIXED(hle_add_blink, b_add_blink, 119, false)
HLE_BODY(hle_refresh_hand, b_refresh_hand, 40, true)
HLE_BODY(hle_slot_frame, b_slot_frame, 250, false)
HLE_BODY(hle_refresh_all, b_refresh_all, 80, true)
HLE_FIXED(hle_cursor_oam, b_cursor_oam, 377, false)
HLE_FIXED(hle_cursor_main, b_cursor_main, 408, false)
HLE_FIXED(hle_cursor_sub, b_cursor_sub, 408, false)
HLE_FIXED(hle_cursor_main_at, b_cursor_main_at, 410, false)
HLE_FIXED(hle_cursor_sub_at, b_cursor_sub_at, 408, false)
HLE_FIXED(hle_gauge, b_gauge, 121, false)
HLE_FIXED(hle_ok_button, b_ok_button, 134, true)
HLE_BODY(hle_icon_addr, b_icon_addr, 30, false)
HLE_FIXED(hle_icon_dma, b_icon_dma, 195, true)
HLE_FIXED(hle_code_dma, b_code_dma, 161, true)
HLE_FIXED(hle_gate_icon, b_gate_icon, 245, true)
HLE_FIXED(hle_gate_pick, b_gate_pick, 372, true)
HLE_BODY(hle_icon_gate, b_icon_gate, 30, true)
HLE_FIXED(hle_pick_gate, b_pick_gate, 420, true)
HLE_BODY(hle_gated_icon_dma, b_gated_icon_dma, 20, true)
HLE_FIXED(hle_picked_icon_dma, b_picked_icon_dma, 300, true)
HLE_BODY(hle_try_unite, b_try_unite, 30, false)
HLE_FIXED(hle_set_flags11, b_set_flags11, 10, false)
HLE_FIXED(hle_exit_restore, b_exit_restore, 36, false)
HLE_BODY(hle_wait_fade, b_wait_fade, 40, false)
HLE_BODY(hle_clamp_stat, b_clamp_stat, 50, false)
HLE_BODY(hle_count_classes, b_count_classes, 60, false)
HLE_BODY(hle_repeat_dma, b_repeat_dma, 40, true)
HLE_BODY(hle_preview_frame, b_preview_frame, 50, true)
HLE_BODY(hle_preview_ok, b_preview_ok, 50, true)
HLE_BODY(hle_preview_add, b_preview_add, 60, true)

/* ---- N13, second part: the Custom Screen's input paths. ---- */

/* 0x080205B8: open the submenu */
static void b_open_submenu(HleNest* n) {
    if (!need_custom(n, 0x1A)) return;
    RomCustomOpenSubmenuState(ewram_base(n->emu), n->c.r[5]);
    n->c.r[0] = 0;
    hle_nz(n, 0);
}

/* 0x0801FDA4: the name bank of the chip under the cursor */
static void b_cursor_name(HleNest* n) {
    if (!need_custom(n, 0x38)) return;
    uint32_t r5 = n->c.r[5];
    hle_push(n, 0, true);
    n->c.r[1] = n8(n, r5 + 0x0Au);
    n->c.r[0] = (5u * n8(n, r5 + 0x0Bu) + n->c.r[1]) * 2u + 0x20u;
    hle_adds(n, n->c.r[0] - 0x20u, 0x20);
    hle_call(n, "CustomSlotReadChip", 0x0801FDB4u);
    hle_call(n, "CustomPickGate", 0x0801FDB8u);
    if (n->fail) return;
    uint32_t v = n->c.r[0], refused = n32(n, 0x0801FDE8u);
    hle_cmp(n, v, refused);
    if (v == refused) v -= 0x14u;
    uint32_t id = v & 0x1FFu, at = n32(n, 0x0801FDDCu);
    hle_cmp(n, id, 0xFF);
    if (id > 0xFFu) {
        at += 4;
        id &= 0xFFu;
        n->c.cpsr = set_cv(nz(n->c.cpsr, id), 0, 0);
    }
    n->c.r[1] = id;
    n->c.r[0] = n32(n, at);
    hle_pop(n, 0, true);
}

/* 0x08020350(r5 = custom state, r7 = keys): one frame of the pick screen's
 * input. Hooked: no key, SELECT (the submenu), and Up/Down that find no slot.
 * Every other key plays a sound, opens a dialogue or shuffles: declined. */
static void b_handle_input(HleNest* n) {
    uint32_t keys = n->c.r[7];
    if (!need_custom(n, 0x38) || !need(n, !(keys & 1u) && ram_ptr(n->emu, keys, 6))) return;
    uint32_t r5 = n->c.r[5], cursor = n16(n, r5 + 0x0Au);
    uint32_t now = n16(n, keys + 2), rep = n16(n, keys + 4);
    uint32_t r_mask = n32(n, 0x08020720u), l_mask = n32(n, 0x08020724u);
    if (!need(n, !(now & (1u | 2u | 8u | r_mask | l_mask)))) return;
    hle_push(n, 0, true);
    n->c.r[0] = cursor;
    hle_push(n, 1u << 0, false);
    if (now & 4u) {
        n->c.r[0] = now;
        n->c.r[1] = 4;
        hle_nz(n, 4);
        n->c.r[14] = 0x080203E3u;
        hle_call(n, "CustomOpenSubmenuState", 0x080203DEu);
    } else if (rep & 0xC0u) {
        uint32_t down = !(rep & 0x40u), at = n8(n, r5 + 0x0Au) + 5u * down;
        n->c.r[2] = down;
        n->c.r[0] = 5u * down;
        n->c.r[1] = at << 2;
        n->c.cpsr = set_cv(nz(n->c.cpsr, at << 2), 0, 0);
        uint32_t table = n32(n, 0x080204BCu);
        if (!need(n, table + (at << 2) - 0x08000000u < HLE_ROM_SIZE)) return;
        n->c.r[3] = n32(n, table + (at << 2));
        hle_call(n, "CustomScanActiveSlot", 0x08020406u);
        if (!need(n, n->c.r[0] == 0xFFFFFFFFu)) return;
        n->c.r[1] = 0xFFFFFFFFu;
        hle_cmp(n, n->c.r[0], n->c.r[1]);
    } else {
        if (!need(n, !(rep & 0x30u))) return;
        n->c.r[0] = rep;
        n->c.r[1] = 0x20;
        hle_nz(n, 0);
    }
    hle_pop(n, 1u << 0, false);
    hle_pop(n, 0, true);
}

/* 0x0801FC00: redraw the chip window. The chip preview (0x0801FC40) has no
 * hook: declined. */
static void b_preview(HleNest* n) {
    if (!need_custom(n, 0x20)) return;
    uint32_t r5 = n->c.r[5], phase = n8(n, r5 + 2u);
    hle_push(n, 0, true);
    n->c.r[0] = phase;
    hle_cmp(n, phase, 4);
    if (phase != 4u) hle_cmp(n, phase, 8);
    if (phase == 4u) {
        uint32_t unite = n8(n, r5 + 0x14u);
        n->c.r[0] = unite;
        hle_cmp(n, unite, 0);
        if (!need(n, unite != 0)) return;
        hle_call(n, "CustomPushPreviewAddDma", 0x0801FC18u);
    } else if (phase == 8u) {
        hle_call(n, "CustomPushPreviewFrameDma", 0x0801FC36u);
    } else {
        hle_call(n, "CustomPushPreviewOkDma", 0x0801FC0Cu);
    }
    if (n->fail) return;
    hle_pop(n, 0, true);
}

HLE_BODY(hle_open_submenu, b_open_submenu, 20, false)
HLE_BODY(hle_cursor_name, b_cursor_name, 50, true)
HLE_FIXED(hle_handle_input, b_handle_input, 144, true)
HLE_BODY(hle_preview, b_preview, 25, true)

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
    { "DrawCmdQueuePush", 0x080078A8u, 0, 0x4E07B5D0u, hle_draw_push, { 0x080078C2u }, false, true },
    { "IwramBgCopyTilemap1", 0x08001DFCu, 0, 0x4F04B5C0u, hle_bg_copy, { 0x08001E04u }, false, true },
    { "BgFillRect", 0x08001E18u, 0, 0x4F04B5C0u, hle_bg_fill, { 0x08001E20u }, false, true },
    { "CustomClearAddButtonTilemap", 0x0801EEB8u, 0, 0x200FB530u, hle_clear_add, { 0x0801EECAu }, false, false },
    { "CustomUpdateAddButtonBlink", 0x0801EE6Cu, 0, 0xF7E8B530u, hle_add_blink, { 0x0801EE96u }, false, true },
    { "CustomRefreshHandTilemap", 0x0801FAE0u, 0, 0xF000B530u, hle_refresh_hand, { 0x0801FAF6u }, false, true },
    { "CustomDrawPickedSlotFrame", 0x0801FB6Eu, 0, 0x2443B570u, hle_slot_frame, { 0x0801FBD4u }, false, true },
    { "CustomRefreshAllSelectionUi", 0x0801F898u, 0, 0xF000B500u, hle_refresh_all, { 0x0801F8BAu }, false, true },
    { "CustomPushCursorOam", 0x0801EE38u, 0, 0x6C2DB530u, hle_cursor_oam, { 0x0801EE66u }, false, true },
    { "CustomDrawCursorMain", 0x0801ED74u, 0, 0x4E02B540u, hle_cursor_main, { 0x0801ED7Cu }, false, true },
    { "CustomDrawCursorSub", 0x0801EDA4u, 0, 0x4E02B540u, hle_cursor_sub, { 0x0801EDACu }, false, false },
    { "CustomDrawCursorMainAt38_80", 0x0801EDD4u, 0, 0x2038B540u, hle_cursor_main_at, { 0x0801EDE0u }, false, false },
    { "CustomDrawCursorSubAt", 0x0801EE08u, 0, 0x4E02B540u, hle_cursor_sub_at, { 0x0801EE10u }, false, false },
    { "CustomDrawGaugeScroll", 0x0801EECCu, 0, 0x4651B500u, hle_gauge, { 0x0801EEF0u }, false, true },
    { "CustomDrawOkButton", 0x0801EF00u, 0, 0x78A8B570u, hle_ok_button, { 0x0801EF34u }, false, false },
    { "CustomGetChipIconAddr", 0x0801F59Cu, 0, 0x4A06B506u, hle_icon_addr, { 0x0801F5A8u, 0x0801F5B0u }, false, true },
    { "CustomPushChipIconDma", 0x0801F58Cu, 0, 0xF000B50Cu, hle_icon_dma, { 0x0801F59Au }, false, true },
    { "CustomPushChipCodeDma", 0x0801F5BCu, 0, 0xF000B50Cu, hle_code_dma, { 0x0801F5CAu }, false, true },
    { "BattleCheckChipIcon", 0x08008592u, 0, 0x1C04B5FEu, hle_gate_icon, { 0x080085F2u }, false, true },
    { "BattleCheckChipPickWithCode", 0x080085F4u, 0, 0x1C04B5FEu, hle_gate_pick, { 0x0800865Au }, false, true },
    { "CustomIconGate", 0x080202D6u, 0, 0x1C04B5FEu, hle_icon_gate, { 0x08020300u, 0x08020304u }, false, true },
    { "CustomPickGate", 0x08020306u, 0, 0x1C04B5FEu, hle_pick_gate, { 0x08020330u, 0x08020334u }, false, true },
    { "CustomGateAndPushChipIconDma", 0x0801F580u, 0, 0xF000B50Cu, hle_gated_icon_dma, { 0x0801F58Au }, false, true },
    { "CustomPushPickedSlotIconDma", 0x0801F728u, 0, 0x2280B506u, hle_picked_icon_dma, { 0x0801F736u }, false, true },
    { "CustomTryActivateUnitePhase", 0x0801F8BCu, 0, 0x7B68B500u, hle_try_unite, { 0x0801F8D0u, 0x0801F8D4u }, false, false },
    { "BattleStateSetFlags11", 0x08007ECAu, 0, 0x699B4653u, hle_set_flags11, { 0x08007ED4u }, false, true },
    { "CustomExitRestoreState", 0x08020340u, 0, 0x7E28B500u, hle_exit_restore, { 0x0802034Cu }, false, true },
    { "CustomWaitFadeStep", 0x0801E89Cu, 0, 0xF7E7B500u, hle_wait_fade, { 0x0801E8BAu }, false, false },
    { "CustomClampNaviStatOverride", 0x0801EA9Au, 0, 0x1C04B5D0u, hle_clamp_stat, { 0x0801EAE4u }, false, false },
    { "CustomCountFolderChipClasses", 0x0801EB06u, 0, 0x4C0BB5D0u, hle_count_classes, { 0x0801EB36u }, false, false },
    { "CustomPushDmaRepeat64", 0x0801FDECu, 0, 0x1C1CB51Fu, hle_repeat_dma, { 0x0801FDFCu }, false, true },
    { "CustomPushPreviewFrameDma", 0x0801FDFEu, 0, 0x4934B500u, hle_preview_frame, { 0x0801FE32u }, false, false },
    { "CustomPushPreviewOkDma", 0x0801FE44u, 0, 0x4923B500u, hle_preview_ok, { 0x0801FE6Eu }, false, false },
    { "CustomPushPreviewAddDma", 0x0801FE78u, 0, 0x4916B500u, hle_preview_add, { 0x0801FEB4u }, false, false },
    { "CustomOpenSubmenuState", 0x080205B8u, 0, 0x762878A8u, hle_open_submenu, { 0x080205C4u }, false, false },
    { "CustomCursorNameBank", 0x0801FDA4u, 0, 0x7AE9B500u, hle_cursor_name, { 0x0801FDD8u }, false, false },
    { "CustomHandleInput", 0x08020350u, 0, 0x8968B500u, hle_handle_input, { 0x080204A6u }, false, true },
    { "CustomRedrawChipWindow", 0x0801FC00u, 0, 0x78A8B500u, hle_preview, { 0x0801FC3Au }, false, true },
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

/* --hle-fuzz inputs of N13's rows, in 0x02024D00..0x02024FFF (zero in the corpus runs) */
#define N13_SCRATCH 0x02024D00u

static bool fuzz_n13(Emu* e, const char* n, EmuCpu* c, uint32_t sl) {
    static const char* const names[] = {
        "DrawCmdQueuePush",
        "IwramBgCopyTilemap1",
        "BgFillRect",
        "CustomClearAddButtonTilemap",
        "CustomUpdateAddButtonBlink",
        "CustomRefreshHandTilemap",
        "CustomDrawPickedSlotFrame",
        "CustomRefreshAllSelectionUi",
        "CustomPushCursorOam",
        "CustomDrawCursorMain",
        "CustomDrawCursorSub",
        "CustomDrawCursorMainAt38_80",
        "CustomDrawCursorSubAt",
        "CustomDrawGaugeScroll",
        "CustomDrawOkButton",
        "CustomGetChipIconAddr",
        "CustomPushChipIconDma",
        "CustomPushChipCodeDma",
        "BattleCheckChipIcon",
        "BattleCheckChipPickWithCode",
        "CustomIconGate",
        "CustomPickGate",
        "CustomGateAndPushChipIconDma",
        "CustomPushPickedSlotIconDma",
        "CustomTryActivateUnitePhase",
        "BattleStateSetFlags11",
        "CustomExitRestoreState",
        "CustomWaitFadeStep",
        "CustomClampNaviStatOverride",
        "CustomCountFolderChipClasses",
        "CustomPushDmaRepeat64",
        "CustomPushPreviewFrameDma",
        "CustomPushPreviewOkDma",
        "CustomPushPreviewAddDma",
        "CustomOpenSubmenuState",
        "CustomCursorNameBank",
        "CustomHandleInput",
        "CustomRedrawChipWindow",
    };
    bool mine = false;
    for (uint32_t i = 0; i < sizeof names / sizeof names[0]; ++i) mine |= !strcmp(n, names[i]);
    if (!mine) return false;
    const uint32_t st = N13_SCRATCH;
    uint32_t bs = emu_read32(e, sl + 0x18u);
    fuzz_lists(e);
    fuzz_state(e, st);
    for (uint32_t k = 0; k < 30; ++k) emu_write16(e, 0x02037A42u + 2 * k, frand() % 16 ? fuzz_chip(e) : 0xFFFFu);
    emu_write16(e, 0x02037A42u + 60, 0xFFFFu);
    emu_write32(e, st + 0x40, frand());
    emu_write32(e, st + 0x50, frand() % 2 ? 0x10 : frand() % 0x20);
    emu_write32(e, DRAW_COUNT, frand() % 0x40);
    c->r[5] = st;
    uint32_t vram = 0x06010000u + 0x20 * (frand() % 0x100);
    if (!strcmp(n, "DrawCmdQueuePush")) {
        c->r[0] = frand(), c->r[1] = frand(), c->r[2] = frand(), c->r[3] = frand();
    } else if (!strcmp(n, "IwramBgCopyTilemap1") || !strcmp(n, "BgFillRect")) {
        c->r[0] = frand() % 40 - 4, c->r[1] = frand() % 40 - 4, c->r[2] = frand() % 4;
        for (uint32_t k = 0x200; k < 0x2C0; k += 4) emu_write32(e, st + k, frand());
        c->r[3] = n[0] == 'B' ? frand() : frand() % 2 ? st + 0x200 : 0x08000000u + 2 * (frand() % 0x4000);
        c->r[4] = 1 + frand() % 12, c->r[5] = 1 + frand() % 8;
    } else if (!strcmp(n, "CustomDrawPickedSlotFrame")) {
        c->r[0] = frand() % 8 ? frand() % 6 : 0xFFFFFFFFu, c->r[1] = frand() % 2, c->r[2] = frand() % 2;
    } else if (!strcmp(n, "CustomRefreshAllSelectionUi") || !strcmp(n, "CustomRefreshHandTilemap")) {
        emu_write8(e, st + 0x12, (uint8_t) (frand() % 5));
        for (uint32_t k = 0; k < 0xC0; k += 4) emu_write32(e, PAL_MAP + k, frand());
    } else if (!strcmp(n, "CustomPushCursorOam")) {
        c->r[0] = frand() % 240, c->r[1] = frand() % 160, c->r[6] = emu_read32(e, 0x0801ED80u);
    } else if (!strncmp(n, "CustomDrawCursor", 16)) {
        c->r[0] = frand() % 240, c->r[1] = frand() % 160;
    } else if (!strcmp(n, "CustomDrawGaugeScroll")) {
        uint32_t p = emu_read32(e, sl + 8u);
        if (p - 0x02000000u < 0x3FF00u) emu_write16(e, p + 0x18, (uint16_t) (frand() % 0x60));
    } else if (!strcmp(n, "CustomDrawOkButton")) {
        emu_write8(e, st + 2, (uint8_t) (frand() % 4 ? frand() % 0x20 : frand() % 2 ? 0x18 : 0x1C));
    } else if (!strcmp(n, "CustomGetChipIconAddr") || !strcmp(n, "CustomPushChipIconDma")
               || !strncmp(n, "BattleCheckChip", 15) || !strcmp(n, "CustomIconGate") || !strcmp(n, "CustomPickGate")
               || !strcmp(n, "CustomGateAndPushChipIconDma") || !strcmp(n, "CustomPushPickedSlotIconDma")) {
        uint16_t chip = frand() % 16 ? fuzz_chip(e) : frand() % 2 ? 0x1FF : (uint16_t) (0x150 + frand() % 0x30);
        c->r[0] = chip;
        c->r[1] = !strcmp(n, "CustomPushPickedSlotIconDma") ? frand() % 6 : vram;
        uint32_t id = chip & 0x1FFu, keys = emu_read32(e, sl + 0x84u);
        if (id < 0x160 && keys - 0x02000000u < 0x3F000u) {
            uint32_t key = emu_read16(e, 0x080063D4u) & 0xFFu, v = frand() & 0xFF;
            emu_write8(e, 0x02000670u + id, (uint8_t) v);
            emu_write8(e, keys + id, (uint8_t) (frand() % 4 ? v ^ key : frand()));
        }
        emu_write8(e, bs + 0x0Fu, (uint8_t) (frand() % 4 ? frand() % 0x46 : 0x46 + frand() % 4));
        for (uint32_t k = 1; k <= 2; ++k) emu_write8(e, 0x02037BD8u + k, (uint8_t) (frand() % 4));
        emu_write8(e, st + 0x0A, (uint8_t) (frand() % 5));
        emu_write8(e, st + 0x0B, (uint8_t) (frand() % 2));
    } else if (!strcmp(n, "CustomPushChipCodeDma")) {
        c->r[0] = frand() % 4 ? frand() % 0x1C : frand(), c->r[1] = vram;
    } else if (!strcmp(n, "BattleStateSetFlags11")) {
        c->r[0] = frand();
    } else if (!strcmp(n, "CustomClampNaviStatOverride")) {
        static const uint32_t stats[5] = { 0x0E, 0x0F, 0x12, 0x0D, 0x20 };
        c->r[0] = frand() % 2, c->r[1] = stats[frand() % 5], c->r[2] = frand() % 16;
    } else if (!strcmp(n, "CustomPushDmaRepeat64")) {
        c->r[0] = 0x08000000u + 4 * (frand() % 0x4000), c->r[1] = vram, c->r[3] = 1 + frand() % 8;
    } else if (!strcmp(n, "CustomPushPreviewFrameDma")) {
        emu_write8(e, st + 0x12, (uint8_t) (frand() % 3));
    } else if (!strcmp(n, "CustomPushPreviewAddDma")) {
        emu_write8(e, st + 0x1A, (uint8_t) (frand() % 10));
    } else if (!strcmp(n, "CustomOpenSubmenuState") || !strcmp(n, "CustomRedrawChipWindow")) {
        static const uint8_t phases[4] = { 4, 8, 0, 12 };
        emu_write8(e, st + 2, phases[frand() % 4]);
        emu_write8(e, st + 0x14, (uint8_t) (frand() % 4 != 0));
        emu_write8(e, st + 0x12, (uint8_t) (frand() % 3));
        emu_write8(e, st + 0x1A, (uint8_t) (frand() % 10));
    } else if (!strcmp(n, "CustomCursorNameBank")) {
        emu_write8(e, st + 0x0A, (uint8_t) (frand() % 5));
        emu_write8(e, st + 0x0B, (uint8_t) (frand() % 2));
    } else if (!strcmp(n, "CustomHandleInput")) {
        /* declined keys run the asm: START only (A or B on a random state may not
         * return), and a phase whose redraw is a fixed preview */
        static const uint16_t fresh[4] = { 0, 0, 4, 8 };
        emu_write8(e, st + 2, 0);
        emu_write8(e, st + 0x14, 0);
        static const uint16_t held[5] = { 0, 0x40, 0x80, 0x40, 0x10 };
        emu_write8(e, st + 0x0A, (uint8_t) (frand() % 5));
        emu_write8(e, st + 0x0B, (uint8_t) (frand() % 2));
        for (uint32_t k = 0x20; k < 0x38; k += 2) emu_write16(e, st + k, (uint16_t) (frand() % 2 ? 0 : 0x100 | 2 * (frand() % 20)));
        emu_write16(e, st + 0x300 - 0x40 + 2, fresh[frand() % 4]);
        emu_write16(e, st + 0x300 - 0x40 + 4, held[frand() % 5]);
        c->r[7] = st + 0x300 - 0x40;
    }
    return true;
}

void hle_fuzz_custom_screen(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    if (fuzz_n13(emu, n, c, sl)) return;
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
        if (frand() % 4 == 0) {  /* start at or past the end: runs to the first 0xFFFF */
            c->r[1] = c->r[6] - 2 + 2 * (frand() % 3);
            emu_write16(emu, buf + 2 * (c->r[1] / 2 + 2 + frand() % 8), 0xFFFFu);
        }
    } else if (!strcmp(n, "DarkPoolCompact")) {
        uint32_t len = frand() % 12;
        for (uint32_t k = 0; k < len; ++k) emu_write16(emu, DARK_POOL + 2 * k, frand() % 3 ? (uint16_t) (1 + frand() % 0x7FFF) : 0);
        emu_write16(emu, DARK_POOL + 2 * len, 0xFFFFu);
        emu_write8(emu, DARK_COUNT, (uint8_t) frand());
    } else if (!strcmp(n, "CustomMarkUsedSoulBit")) {
        c->r[7] = frand() % 4 ? frand() % 32 : frand();  /* shifts of 32 and up: cprep7 D2 */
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
        c->r[7] = frand() % 4 ? 0x200 : frand() % 2 ? 0x100 : frand() & 0xFFFF;  /* other masks: cprep7 D3 */
        if (frand() % 4 == 0) emu_write8(emu, HAND_STATE + 0x11, 0);  /* a hand of 0 */
    } else if (!strcmp(n, "CustomRecomputeSelectable")) {
        emu_write8(emu, st + 0x12, (uint8_t) (frand() % 6));
        /* the two stale locals 5 picks read: [sp+0xC] (0 or not) and [sp+4] (a code) */
        emu_write32(emu, c->r[13] - 20u, frand() % 2 ? 0 : frand() % 3 ? 1 : frand());
        emu_write32(emu, c->r[13] - 28u, frand() % 4 ? 0x18 + frand() % 4 : frand());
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
        if (!strcmp(n, "CustomRefillCount") && frand() % 4 == 0) {  /* more picked than left: a negative count */
            picked = 1 + frand() % 6;
            rem = frand() % picked;
            emu_write8(emu, st + 0x12, (uint8_t) picked);
        }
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
