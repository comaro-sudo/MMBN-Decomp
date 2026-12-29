/* HLE hooks: memory, BCD, lists and time (C-2 batch 3). One area of the hook table, joined in registry.c;
 * the shared helpers and the HleDef row format are in hle_util.h. */
#include "hle_util.h"

/* ---- memory, BCD, lists and time: 0x08000938..0x08000CD4 (core_input.c, core_util_rom.c) ---- */

/* 0x08000938 ZeroFillByWord(r0 = dst, r1 = bytes): BIOS CpuSet (fill, 32-bit) from a
 * zero word at sp-24; push {r0-r3, lr} ... pop {r0-r3, pc}: only lr and NZCV change. */
static int hle_zero_fill_by_word(Emu* emu, EmuCpu* c, void* user) {
    uint32_t dst = c->r[0], len = c->r[1], sp = c->r[13];
    if ((dst & 3) || len >= 0x400000u) return -1;  /* the BIOS aligns dst; the count field is 20 bits */
    uint8_t* host = (len >> 2) ? ram_span(emu, dst, len & ~3u) : NULL;
    if ((len >> 2) && !host) return -1;  /* VRAM, OAM, PRAM: not modelled */
    if (host) ZeroFillByWord(host, len);
    if (MUTATE(user) && host) host[0] ^= 1;
    const uint32_t w[6] = { 0, c->r[0], c->r[1], c->r[2], c->r[3], c->r[14] };
    push_words(emu, sp, w, 6);
    c->r[14] = 0x0800094Fu;
    c->cpsr = set_cv(nz(c->cpsr, 0), 0, 0);  /* adds r1, r0, #0; movs r0, #0 */
    c->r[15] = w[5];
    return 110 + 10 * (int) (len >> 2);  /* the wrapper and SWI path, then cmp/stm/blt per word (hle-bios.s CpuSet) */
}

/* 0x08000978 CopyBytes(r0 = src, r1 = dst, r2 = bytes): copies from the end down.
 * Ends with r2 = 0, r3 = src[0], subs r2, #1 = 0 (Z = C = 1). */
static int hle_copy_bytes(Emu* emu, EmuCpu* c, void* user) {
    uint32_t src = c->r[0], dst = c->r[1], len = c->r[2];
    static uint8_t buf[0x40000];
    uint8_t* d = ram_span(emu, dst, len);
    if (!d || len > sizeof buf) return -1;  /* len 0 loops over 4 GB */
    uint8_t* s = ram_span(emu, src, len);
    if (!s) {  /* ROM source */
        if (!read_src(emu, src, len, buf, sizeof buf)) return -1;
        s = buf;
    }
    CopyBytes(s, d, len);  /* in place: overlapping ranges behave as in the asm */
    if (MUTATE(user)) d[0] ^= 1;
    c->r[2] = 0;
    c->r[3] = (uint32_t) (s == buf ? buf[0] : (uint8_t) emu_read8(emu, src));
    c->cpsr = set_cv(nz(c->cpsr, 0), 1, 0);
    c->r[15] = c->r[14];
    return 15 * (int) len;  /* --hle probe: 15 cycles per byte (ROM source) */
}

/* 0x08000994 CopyWords(r0 = src, r1 = dst, r2 = bytes): BIOS CpuSet (copy, 32-bit);
 * push {r0-r3, lr} ... pop: lr, and NZC from lsrs/orrs (V kept). */
static int hle_copy_words(Emu* emu, EmuCpu* c, void* user) {
    uint32_t src = c->r[0], dst = c->r[1], len = c->r[2], sp = c->r[13];
    static uint8_t buf[0x40000];
    if (((src | dst) & 3) || len >= 0x400000u) return -1;
    uint32_t n = len & ~3u;
    if (n) {
        uint8_t* d = ram_span(emu, dst, n);
        if (!d || n > sizeof buf) return -1;
        uint8_t* s = ram_span(emu, src, n);
        if (!s) {
            if (!read_src(emu, src, n, buf, sizeof buf)) return -1;
            s = buf;
        }
        CopyWords(s, d, len);  /* forward, in place: overlap as in the BIOS */
        if (MUTATE(user)) d[0] ^= 1;
    }
    const uint32_t w[5] = { c->r[0], c->r[1], c->r[2], c->r[3], c->r[14] };
    push_words(emu, sp, w, 5);
    c->r[14] = 0x080009A1u;
    c->cpsr = set_cv(c->cpsr & ~(EMU_CPSR_N | EMU_CPSR_Z), (int) ((len >> 1) & 1), !!(c->cpsr & EMU_CPSR_V));
    c->r[15] = w[4];
    return 110 + 16 * (int) (len >> 2);  /* as ZeroFillByWord, plus the ldm per word */
}

/* The asm's digit loops (cmp r0, r1; bmi): subtract while v - d is not negative. */
static uint32_t digit_loop(uint32_t* v, uint32_t d) {
    uint32_t n = 0;
    while (!((*v - d) & 0x80000000u)) *v -= d, ++n;
    return n;
}

/* BcdConvert's registers after its return (r4, r7 are restored by its pop). */
static void bcd_regs(EmuCpu* c, uint32_t v, uint32_t result) {
    if (!((v - 0x05F5E0FFu) & 0x80000000u)) {  /* cmp r0, #99999999; bmi not taken */
        c->r[1] = 0x05F5E0FFu;
        c->cpsr = flags_cmp(c->cpsr, v, 0x05F5E0FFu);
    } else {
        c->r[1] = 1;  /* the last divisor */
        c->r[2] = result;
        c->r[3] = 0;
        c->cpsr = set_cv(nz(c->cpsr, result), 0, 0);  /* adds r0, r2, #0 */
    }
    c->r[0] = result;
}

/* 0x08000A38 BcdConvert(r0 = value): 8 BCD digits, or 0x99999999 */
static int hle_bcd_convert(Emu* emu, EmuCpu* c, void* user) {
    const uint32_t w[3] = { c->r[4], c->r[7], c->r[14] };
    push_words(emu, c->r[13], w, 3);
    u32 r = RomBcdConvert((s32) c->r[0]);
    if (MUTATE(user)) r ^= 1;
    bcd_regs(c, c->r[0], r);
    c->r[15] = w[2];
    return 200;
}

/* 0x08000BBC BcdTime(r0 = frames): hh mm ss in BCD << 8 | centiseconds (BcdConvert).
 * Its overflow path pops pc from the r4 slot (pop {pc} after push {r4, r7, lr}): declined. */
static int hle_bcd_time(Emu* emu, EmuCpu* c, void* user) {
    uint32_t v = c->r[0], sp = c->r[13], ret = c->r[14];
    if (!((v - 0x01499700u) & 0x80000000u)) return -1;
    uint32_t table = emu_read32(emu, 0x08000BFCu);
    uint32_t hms = 0, digit = 0;
    for (uint32_t i = 0; i < 6; ++i) digit = digit_loop(&v, emu_read32(emu, table + 4 * i)), hms = hms << 4 | digit;
    uint32_t centis = (v * 0x1AAAAu) >> 16;
    u32 r = RomBcdTime((s32) c->r[0]);
    if (MUTATE(user)) r ^= 1;
    /* sp-28 .. sp-4: BcdConvert's push {r4, r7, lr}, hms << 8, then r4, r7, lr */
    const uint32_t w[7] = { digit, table + 24, 0x08000BF5u, hms << 8, c->r[4], c->r[7], c->r[14] };
    push_words(emu, sp, w, 7);
    EmuCpu in = *c;
    bcd_regs(&in, centis, RomBcdConvert((s32) centis));
    c->r[0] = r;
    c->r[1] = in.r[1];
    c->r[2] = hms << 8;
    c->r[3] = in.r[3];
    c->r[14] = 0x08000BF5u;
    c->cpsr = nz(in.cpsr, r);  /* orrs r0, r2 */
    c->r[15] = ret;
    return 300;
}

/* 0x08000AAA.. Shuffle{Byte,Halfword}List_{Primary,Secondary}RNG(r0 = list, r1 = length,
 * r2 = swaps): per swap two GetPositiveSigned*RNG % length (BIOS Div). Ends with r2 = 0,
 * r3 = the last first index (x 2 for halfwords), subs r2 = 0 (Z = C = 1); r4-r7 kept. */
static int shuffle(Emu* emu, EmuCpu* c, void* user, uint32_t rng_addr, bool half, uint32_t lr) {
    uint32_t arr = c->r[0], len = c->r[1], swaps = c->r[2], sp = c->r[13], ret = c->r[14];
    if ((int32_t) len <= 0 || !swaps || swaps > 0x10000u) return -1;  /* Div by 0; negative indexes */
    uint8_t* host = (half && (arr & 1)) ? NULL : ram_span(emu, arr, len << (half ? 1 : 0));
    if (!host) return -1;
    u32 state = emu_read32(emu, rng_addr), replay = state;
    s32 a = 0;
    for (uint32_t n = 0; n < swaps; ++n) {
        a = StepPositiveSignedRNG(&replay) % (s32) len;
        (void) StepPositiveSignedRNG(&replay);
    }
    if (half) RomShuffleHalfwordList((u16*) (void*) host, (s32) len, swaps, &state);
    else RomShuffleByteList(host, (s32) len, swaps, &state);
    if (MUTATE(user)) host[0] ^= 1;
    emu_write32(emu, rng_addr, state);
    /* sp-32 .. sp-4: length, the last first index, list, 1 (the last r2), r4, r5, r6, lr;
     * below: the RNG's and the BIOS's scratch */
    const uint32_t w[8] = { len, (uint32_t) a, arr, 1, c->r[4], c->r[5], c->r[6], c->r[14] };
    push_words(emu, sp, w, 8);
    c->r[2] = 0;
    c->r[3] = (uint32_t) a << (half ? 1 : 0);
    c->r[14] = lr;
    c->cpsr = set_cv(nz(c->cpsr, 0), 1, 0);
    c->r[15] = ret;
    return 120 * (int) swaps;
}
static int hle_shuffle_bytes_1(Emu* e, EmuCpu* c, void* u) { return shuffle(e, c, u, RNG_ADDR, false, 0x08000AC5u); }
static int hle_shuffle_bytes_2(Emu* e, EmuCpu* c, void* u) { return shuffle(e, c, u, RNG2_ADDR, false, 0x08000AF9u); }
static int hle_shuffle_halves_1(Emu* e, EmuCpu* c, void* u) { return shuffle(e, c, u, RNG_ADDR, true, 0x08000B2Du); }
static int hle_shuffle_halves_2(Emu* e, EmuCpu* c, void* u) { return shuffle(e, c, u, RNG2_ADDR, true, 0x08000B65u); }

/* 0x08000B82 PickRandomByte_PrimaryRNG(r0 = list, r1 = length): list[rng % length].
 * push {r7, lr}; push {r1, r7}; bl GetPositiveSignedRNG; bl SWI_Div. NZCV are the RNG's. */
static int hle_pick_random_byte(Emu* emu, EmuCpu* c, void* user) {
    uint32_t arr = c->r[0], len = c->r[1], sp = c->r[13], ret = c->r[14];
    if ((int32_t) len <= 0) return -1;
    uint8_t buf[0x1000];
    if (!read_src(emu, arr, len, buf, sizeof buf)) return -1;
    u32 state = emu_read32(emu, RNG_ADDR);
    u8 v = RomPickRandomByte(buf, (s32) len, &state);
    if (MUTATE(user)) v ^= 1;
    EmuCpu t = *c;  /* the RNG call, as rng_step models it */
    t.r[7] = arr, t.r[13] = sp - 16, t.r[14] = 0x08000B8Du;
    rng_step(emu, &t, NULL, RNG_ADDR, true);
    emu_write32(emu, RNG_ADDR, state);
    uint32_t q, rem, aq;
    swi_div(t.r[0], len, &q, &rem, &aq);
    const uint32_t w[2] = { c->r[7], c->r[14] };
    push_words(emu, sp, w, 2);
    c->r[0] = v;
    c->r[1] = rem;
    c->r[2] = t.r[2];
    c->r[3] = aq;
    c->r[14] = 0x08000B93u;
    c->cpsr = t.cpsr;
    c->r[15] = ret;
    return 120;
}

/* 0x08000B96 SortByteArrayAscending(r0 = list, r1 = length): insertion through the
 * front. Ends with r2 = list[length - 1], r3 = length, cmp r3, r1 equal. */
static int hle_sort_bytes(Emu* emu, EmuCpu* c, void* user) {
    uint32_t arr = c->r[0], len = c->r[1], sp = c->r[13];
    const uint32_t w[3] = { c->r[4], c->r[6], c->r[14] };
    if ((len - 2u) & 0x80000000u) {  /* cmp r1, #2; bmi: nothing to sort */
        push_words(emu, sp, w, 3);
        c->cpsr = flags_cmp(c->cpsr, len, 2);
        c->r[15] = w[2];
        return 8;
    }
    uint8_t* host = len <= 0x1000u ? ram_span(emu, arr, len) : NULL;
    if (!host) return -1;
    RomSortByteArrayAscending(host, (s32) len);
    if (MUTATE(user)) host[0] ^= 1;
    push_words(emu, sp, w, 3);
    c->r[2] = host[len - 1];
    c->r[3] = len;
    c->cpsr = flags_cmp(c->cpsr, len, len);
    c->r[15] = w[2];
    return 10 * (int) (len * len / 2 + 1);
}

/* 0x08000C6A FramesToHoursMinutesSeconds(r0 = frames): r1 = hours, r2 = minutes,
 * r0 = r3 = seconds; the leftover frames go to r4, which the pop then restores. */
static int hle_frames_to_hms(Emu* emu, EmuCpu* c, void* user) {
    uint32_t sp = c->r[13], ret = c->r[14];
    s32 h = 0, m = 0, s = 0, f = 0;
    RomFramesToHms((s32) c->r[0], &h, &m, &s, &f);
    if (MUTATE(user)) s += 1;
    /* sp-16 .. sp-4: hours, minutes, r4, lr (BIOS scratch below) */
    const uint32_t w[4] = { (uint32_t) h, (uint32_t) m, c->r[4], c->r[14] };
    push_words(emu, sp, w, 4);
    c->r[0] = (uint32_t) s;
    c->r[1] = (uint32_t) h;
    c->r[2] = (uint32_t) m;
    c->r[3] = (uint32_t) s;
    c->r[14] = 0x08000C89u;
    c->cpsr = set_cv(nz(c->cpsr, (uint32_t) f), 0, 0);  /* adds r4, r1, #0 */
    c->r[15] = ret;
    return 150;
}

/* 0x08000CA0 WeightedRandomIndex(r0 = weights, r1 = count): (GetRNG & 0x3FF) % sum + 1,
 * then the first index whose running sum reaches it. r0 = r2 = index, r1 = target,
 * r3 = weights[index]; r4-r7 kept. */
static int hle_weighted_random_index(Emu* emu, EmuCpu* c, void* user) {
    uint32_t arr = c->r[0], n = c->r[1], sp = c->r[13], ret = c->r[14];
    uint8_t buf[0x1000];
    if ((int32_t) n <= 0 || !read_src(emu, arr, n, buf, sizeof buf)) return -1;
    uint32_t sum = 0;
    for (uint32_t i = 0; i < n; ++i) sum += buf[i];
    if (!sum) return -1;  /* Div by 0 */
    u32 state = emu_read32(emu, RNG_ADDR), model = state;
    u32 roll = StepRNG(&model) & 0x3FFu;
    u32 idx = RomWeightedRandomIndex(buf, (s32) n, &state);
    if (MUTATE(user)) idx ^= 1;
    emu_write32(emu, RNG_ADDR, state);
    uint32_t q, rem, aq;
    swi_div(roll, sum, &q, &rem, &aq);
    uint32_t i = 0, acc = 0;
    for (;; ++i) {
        acc += buf[i];
        if (!cond_lt(flags_cmp(0, acc, rem + 1))) break;
    }
    /* sp-28 .. sp-4: weights, count - 1, r4-r7, lr (the RNG's push and BIOS scratch below) */
    const uint32_t w[7] = { arr, n - 1, c->r[4], c->r[5], c->r[6], c->r[7], c->r[14] };
    push_words(emu, sp, w, 7);
    c->r[0] = idx;
    c->r[1] = rem + 1;
    c->r[2] = i;
    c->r[3] = buf[i];
    c->r[14] = 0x08000CA9u;
    c->cpsr = set_cv(nz(c->cpsr, idx), 0, 0);  /* adds r0, r2, #0 */
    c->r[15] = ret;
    return 200;
}

/* 0x0800090C ZeroFillByByte(r0 = dst, r1 = bytes): push {r0-r2, lr}; zeroes from
 * the end down (cprep62's C); pop {r0-r2, pc}. Ends on subs r1, #1 = 0: Z = C = 1,
 * N = V = 0. A size of 0 wraps (4 GB): declined, as is a range outside EWRAM
 * (the C's). ByteFill 0x080009BC has no row: its loop branches back to its own
 * entry, so a hook there fires on every byte (7 million declined calls in a
 * 1,300-frame run). Its callers make the fill themselves (b_kind2_spawn). */
static int hle_zero_fill_by_byte(Emu* emu, EmuCpu* c, void* user) {
    size_t ews = 0;
    uint8_t* ew = emu_mem_ptr(emu, EMU_MEM_EWRAM, &ews);
    uint32_t dst = c->r[0], len = c->r[1];
    if (!ew || !len || !RomGbaZeroFillByByte(ew, dst, len)) return -1;
    if (MUTATE(user)) emu_write8(emu, dst, (uint8_t) (emu_read8(emu, dst) ^ 1u));
    const uint32_t w[4] = { c->r[0], c->r[1], c->r[2], c->r[14] };
    push_words(emu, c->r[13], w, 4);
    c->cpsr = set_cv(nz(c->cpsr, 0), 1, 0);
    c->r[15] = c->r[14];
    return 12 + 6 * (int) len;  /* estimate: subs, strb, bne per byte */
}

const HleDef hle_defs_mem_bcd[] = {
    { "ZeroFillByByte", 0x0800090Cu, 0, 0x2200B507u, hle_zero_fill_by_byte, { 0x08000916u }, false, false },
    { "ZeroFillByWord", 0x08000938u, 0, 0x4A06B50Fu, hle_zero_fill_by_word, { 0x08000950u }, true, true },
    { "CopyBytes", 0x08000978u, 0, 0x5C833A01u, hle_copy_bytes, { 0x08000980u }, false, true },
    { "CopyWords", 0x08000994u, 0, 0x4B03B50Fu, hle_copy_words, { 0x080009A0u }, true, true },
    { "BcdConvert", 0x08000A38u, 0, 0x4914B590u, hle_bcd_convert, { 0x08000A64u }, false, false },
    { "ShuffleByteList_PrimaryRNG", 0x08000AAAu, 0, 0xB405B570u, hle_shuffle_bytes_1, { 0x08000ADCu }, true, false },
    { "ShuffleByteList_SecondaryRNG", 0x08000ADEu, 0, 0xB405B570u, hle_shuffle_bytes_2, { 0x08000B10u }, true, false },
    { "ShuffleHalfwordList_PrimaryRNG", 0x08000B12u, 0, 0xB405B570u, hle_shuffle_halves_1, { 0x08000B48u }, true, true },
    { "ShuffleHalfwordList_SecondaryRNG", 0x08000B4Au, 0, 0xB405B570u, hle_shuffle_halves_2, { 0x08000B80u }, true, true },
    { "PickRandomByte_PrimaryRNG", 0x08000B82u, 0, 0x1C07B580u, hle_pick_random_byte, { 0x08000B94u }, true, false },
    { "SortByteArrayAscending", 0x08000B96u, 0, 0x2902B550u, hle_sort_bytes, { 0x08000BBAu }, false, false },
    { "BcdTime", 0x08000BBCu, 0, 0x4918B590u, hle_bcd_time, { 0x08000BC6u, 0x08000BF8u }, false, false },
    { "FramesToHoursMinutesSeconds", 0x08000C6Au, 0, 0xB082B510u, hle_frames_to_hms, { 0x08000C92u }, true, false },
    { "WeightedRandomIndex", 0x08000CA0u, 0, 0xB403B5F0u, hle_weighted_random_index, { 0x08000CD4u }, true, true },
};
const int hle_n_mem_bcd = (int) (sizeof hle_defs_mem_bcd / sizeof hle_defs_mem_bcd[0]);

/* --hle-fuzz inputs for this area's functions: n = the name, c = the registers
 * (r0-r7 random already), sl = the toolkit pointer of the last real call. */
void hle_fuzz_mem_bcd(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    (void) emu, (void) n, (void) c, (void) sl;
    /* batch 3: lists and copies in FUZZ_SCRATCH + 0x400 .. + 0xC00 */
    uint32_t buf = FUZZ_SCRATCH + 0x400;
    if (!strcmp(n, "ZeroFillByByte")) {
        for (uint32_t k = 0; k < 0x200; k += 4) emu_write32(emu, buf + k, frand());
        c->r[0] = buf + frand() % 64, c->r[1] = frand() % 16 ? 1 + frand() % 0x180 : 0;
        return;
    }
    if (!strcmp(n, "ZeroFillByWord")) {
        for (uint32_t k = 0; k < 0x200; k += 4) emu_write32(emu, buf + k, frand());
        c->r[0] = buf + 4 * (frand() % 16), c->r[1] = frand() % 0x180;
        return;
    }
    if (!strncmp(n, "Copy", 4)) {
        for (uint32_t k = 0; k < 0x400; k += 4) emu_write32(emu, buf + k, frand());
        uint32_t k = frand() % 4, len = 1 + frand() % 0x100;
        c->r[0] = k == 0 ? 0x08000000u + 4 * (frand() % 0x4000) : buf + 4 * (frand() % 64);
        c->r[1] = k == 1 ? c->r[0] + 4 * (frand() % 8) : k == 2 ? c->r[0] - 4 * (frand() % 8) : buf + 0x200 + 4 * (frand() % 64);
        if (k == 1 || k == 2) c->r[0] = buf + 0x100, c->r[1] = buf + 0x100 + (k == 1 ? 4 : -4) * (int32_t) (frand() % 8);
        if (n[4] == 'W') len = frand() % 0x101;
        c->r[2] = len;
        return;
    }
    if (!strcmp(n, "BcdConvert") || !strcmp(n, "BcdTime")) {
        uint32_t k = frand() % 4, lim = n[3] == 'T' ? 0x01499700u : 0x05F5E0FFu;
        c->r[0] = k == 0 ? frand() : k == 1 ? lim - 2 + frand() % 4 : k == 2 ? frand() % 1000 : frand() % lim;
        if (n[3] == 'T' && !((c->r[0] - lim) & 0x80000000u)) c->r[0] = frand() % lim;  /* the asm's overflow path crashes */
        return;
    }
    if (!strncmp(n, "Shuffle", 7) || !strncmp(n, "PickRandom", 10) || !strncmp(n, "Sort", 4) || !strncmp(n, "Weighted", 8)) {
        bool half = strstr(n, "Halfword") != NULL;
        bool sort = n[0] == 'S' && n[1] == 'o';  /* the others divide by len (or the weight sum): never 0 in the game */
        uint32_t len = frand() % 8 ? 1 + frand() % 40 : sort ? frand() % 3 : 1 + frand() % 2;
        for (uint32_t k = 0; k < 0x100; k += 4) emu_write32(emu, buf + k, frand());
        if (n[0] == 'W') {
            uint32_t z = frand() % 3;  /* zero weights, small, full bytes */
            for (uint32_t k = 0; k < len; ++k) emu_write8(emu, buf + k, (uint8_t) (z == 0 ? (frand() % 3 ? 0 : frand()) : z == 1 ? frand() % 8 : frand()));
            emu_write8(emu, buf + frand() % len, (uint8_t) (1 + frand() % 255));
        }
        if (sort && frand() % 4 == 0)
            for (uint32_t k = 0; k < len; ++k) emu_write8(emu, buf + k, (uint8_t) (frand() % 4));  /* duplicates */
        c->r[0] = n[0] == 'W' ? buf : buf + (half ? 2 : 1) * (frand() % 8);
        c->r[1] = len;
        c->r[2] = 1 + frand() % 16;  /* 0 swaps loops 2^32 times */
        uint32_t a = strstr(n, "Secondary") ? RNG2_ADDR : RNG_ADDR;
        emu_write32(emu, a, frand() % 4 ? frand() : frand() % 8);
        return;
    }
    if (!strcmp(n, "FramesToHoursMinutesSeconds")) {
        uint32_t k = frand() % 3;
        c->r[0] = k == 0 ? frand() : k == 1 ? frand() % 0x01499700u : frand() % 4000;
        return;
    }
}
