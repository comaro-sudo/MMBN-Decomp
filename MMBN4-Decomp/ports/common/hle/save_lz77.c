/* HLE hooks: save checksum and LZ77 (C-2 batch 5). One area of the hook table, joined in registry.c;
 * the shared helpers and the HleDef row format are in hle_util.h. */
#include "hle_util.h"

/* ---- batch 5: New Game+, save checksum, LZ77 ---- */

/* The New Game+ backup/restore block (0x08000EC0..0x080016F0) has no C in
 * decomp/src/modern, so it is not hooked. */

#define SAVE_IMAGE_LEN 0x73D2u

/* [sl+0x44] + 0x34 as an offset into the save image, or 0 if the C cannot take it. */
static uint32_t checksum_field(Emu* emu, const EmuCpu* c, uint32_t* progress) {
    *progress = emu_read32(emu, c->r[10] + 0x44);
    uint32_t off = *progress + 0x34u - 0x02000000u;
    if ((*progress & 3) || *progress < 0x02000000u || off + 4u > SAVE_IMAGE_LEN) return 0;
    return off;
}

static uint8_t checksum_version(const Emu* emu) {
    char code[16];
    emu_game_code(emu, code);
    return !strcmp(code, "AGB-B4BE");
}

/* 0x08048960 ComputeSaveChecksum (BM +8): r7 = progress (not saved); zeroes
 * +0x34, adds up 0x02000000..0x020073D1 from the end down, adds the version
 * key and stores. r0 = sum, r1 = 0x02000000, r2 = -1, r3 = byte 0; flags of
 * the adds. */
static int hle_compute_checksum(Emu* emu, EmuCpu* c, void* user) {
    uint32_t progress, off = checksum_field(emu, c, &progress);
    uint8_t* image = ram_ptr(emu, 0x02000000u, SAVE_IMAGE_LEN);
    if (!off || !image) return -1;
    uint8_t ver = checksum_version(emu);
    uint32_t sum = RomSramComputeSaveChecksum(image, off, ver);
    uint32_t key = RomSaveChecksumKey(ver);
    c->cpsr = flags_add(c->cpsr, sum - key, key);
    if (MUTATE(user)) sum ^= 1, image[off] ^= 1;
    c->r[0] = sum;
    c->r[1] = 0x02000000u;
    c->r[2] = 0xFFFFFFFFu;
    c->r[3] = image[0];
    c->r[7] = progress;
    c->r[15] = c->r[14];
    return HLE_CYCLES_CHECKSUM;
}

/* 0x0804898E VerifySaveChecksum (BM +8): push {r4-r7, lr}; leaves +0x34 zeroed.
 * r0 = 0 (match) or 1, r1-r3 as above; C and V from cmp r0, r6, N and Z from
 * the movs. */
static int hle_verify_checksum(Emu* emu, EmuCpu* c, void* user) {
    uint32_t progress, off = checksum_field(emu, c, &progress);
    uint8_t* image = ram_ptr(emu, 0x02000000u, SAVE_IMAGE_LEN);
    if (!off || !image) return -1;
    uint32_t sp = c->r[13];
    const uint32_t pushed[5] = { c->r[4], c->r[5], c->r[6], c->r[7], c->r[14] };
    push_words(emu, sp, pushed, 5);
    uint32_t stored = emu_read32(emu, progress + 0x34);
    uint8_t ver = checksum_version(emu);
    uint32_t bad = RomSramVerifySaveChecksum(image, off, ver);
    uint32_t sum = RomSaveChecksumKey(ver);
    for (uint32_t i = 0; i < SAVE_IMAGE_LEN; ++i) sum += image[i];  /* for the cmp's C and V */
    if (MUTATE(user)) bad ^= 1;
    c->cpsr = nz(flags_cmp(c->cpsr, sum, stored), bad);
    c->r[0] = bad;
    c->r[1] = 0x02000000u;
    c->r[2] = 0xFFFFFFFFu;
    c->r[3] = image[0];
    c->r[15] = c->r[14];
    return HLE_CYCLES_CHECKSUM;
}

/* 0x08111890 svc 0x12; bx lr (LZ77UnCompVram) and 0x08111894 svc 0x11; bx lr
 * (LZ77UnCompWram), BM +0x14. The port's BIOS is mGBA's HLE (bios.c _unLz77):
 * r0 = end of the source read, r1 = dst + size, r3 = 0; no flags. Its stall
 * loop runs as BIOS code, which pushes on the caller's and the SVC stack
 * (BIOS_SCRATCH in check mode). VRAM is written in halfwords: an odd last
 * byte is never stored.
 *
 * Declined: a bad type byte, a match reaching before dst or past the
 * size (the BIOS runs on), for VRAM a distance of 1 (it reads the halfword
 * still being built) or an odd dst, overlapping source and destination, a WRAM
 * unpack outside EWRAM/IWRAM, an ARM caller.
 *
 * Timing: _unLz77 does all its work at the svc, counting a fixed cost per step
 * plus each bus access; the BIOS code then burns that count, taking IRQs. The
 * hook does the same accesses in the same order (lz77_unpack, the writes with
 * the C's bytes) and hands the count to the same BIOS code
 * (emu_hle_bios_stall), so nothing is fitted. */
#define LZ77_MAX_OUT 0x40000u

/* Length of the source stream, or 0 if the C cannot model it. */
static uint32_t lz77_scan(Emu* emu, uint32_t src, uint32_t size, bool vram) {
    uint32_t pos = 4, out = 0;
    while (out < size) {
        uint32_t flags = emu_read8(emu, src + pos++);
        for (int bit = 0; bit < 8 && out < size; ++bit, flags <<= 1) {
            if (!(flags & 0x80)) {
                ++pos, ++out;
                continue;
            }
            uint32_t b1 = emu_read8(emu, src + pos), b2 = emu_read8(emu, src + pos + 1);
            uint32_t count = (b1 >> 4) + 3, disp = ((b1 & 0xF) << 8 | b2) + 1;
            if (disp > out || (vram && disp == 1) || out + count > size) return 0;
            pos += 2, out += count;
        }
    }
    return pos;
}

/* bios.c _unLz77 over a stream lz77_scan accepted: its bus accesses, writing
 * the bytes of out to dst. Returns the cycle count (biosStall). */
static int lz77_unpack(Emu* emu, uint32_t src, uint32_t dst, const uint8_t* out, uint32_t size, bool vram) {
    int cycles = 20;
    emu_timed_load(emu, src, 4, &cycles);
    uint32_t source = src + 4, i = 0, flags = 0;
    int blocks = 0;
    while (i < size) {
        cycles += 14;
        if (!blocks) {
            flags = emu_timed_load(emu, source++, 1, &cycles);
            blocks = 8;
            continue;
        }
        cycles += 18;
        bool match = flags & 0x80;
        uint32_t count = 1, from = 0;
        if (match) {
            uint32_t lo = emu_timed_load(emu, source + 1, 1, &cycles);
            uint32_t block = emu_timed_load(emu, source, 1, &cycles) << 8 | lo;
            source += 2;
            from = dst + i - (block & 0xFFF) - 1;
            count = (block >> 12) + 3;
        } else {
            emu_timed_load(emu, source++, 1, &cycles);
        }
        for (; count; --count, ++i, ++from) {
            if (match) {
                cycles += 10;
                emu_timed_load(emu, vram ? from & ~1u : from, vram ? 2 : 1, &cycles);
            }
            if (!vram) emu_timed_store(emu, dst + i, out[i], 1, &cycles);
            else if (i & 1) emu_timed_store(emu, dst + i - 1, (uint32_t) (out[i - 1] | out[i] << 8), 2, &cycles);
            if (match && vram) cycles += 4;
        }
        flags <<= 1;
        --blocks;
    }
    return cycles;
}

static int lz77_call(Emu* emu, EmuCpu* c, void* user, bool vram) {
    static uint8_t in[LZ77_MAX_OUT + LZ77_MAX_OUT / 8 + 8], out[LZ77_MAX_OUT];
    uint32_t src = c->r[0], dst = c->r[1];
    bool rom = src >= 0x08000000u && src < 0x0A000000u;
    if ((src & 3) || !(c->r[14] & 1) || (!rom && !ram_span(emu, src, 4))) return -1;
    uint32_t header = emu_read32(emu, src), size = header >> 8;
    if ((header & 0xFF) != 0x10 || size > LZ77_MAX_OUT) return -1;  /* size 0 happens in the game */
    uint32_t used = lz77_scan(emu, src, size, vram);
    if (!used || !read_src(emu, src, used, in, sizeof in)) return -1;
    bool in_vram = vram && dst >= 0x06000000u && dst < 0x06018000u && size <= 0x06018000u - dst;
    if ((!in_vram && !ram_span(emu, dst, size) && size) || (vram && (dst & 1))) return -1;
    if (!rom && src < dst + size && dst < src + used) return -1;  /* unpacking over itself */
    if (Lz77Decompress(in, used, out, size) != size) return -1;
    if (MUTATE(user) && size) out[0] ^= 1;
    emu_hle_bios_stall(emu, lz77_unpack(emu, src, dst, out, size, vram));
    c->r[0] = src + used;
    c->r[1] = dst + size;
    c->r[3] = 0;
    c->r[15] = c->r[14];  /* where check mode expects the call to end */
    return 0;
}

static int hle_lz77_vram(Emu* emu, EmuCpu* c, void* user) { return lz77_call(emu, c, user, true); }
static int hle_lz77_wram(Emu* emu, EmuCpu* c, void* user) { return lz77_call(emu, c, user, false); }

const HleDef hle_defs_save_lz77[] = {
    { "ComputeSaveChecksum", 0x08048960u, 8, 0x6C7F4657u, hle_compute_checksum, { 0x0804897Au }, false, false },
    { "VerifySaveChecksum", 0x0804898Eu, 8, 0x4657B5F0u, hle_verify_checksum, { 0x080489B0u, 0x080489B4u }, false, true },
    { "LZ77UnCompVram", 0x08111890u, 0x14, 0x4770DF12u, hle_lz77_vram, { 0x08111892u }, true, true },
    { "LZ77UnCompWram", 0x08111894u, 0x14, 0x4770DF11u, hle_lz77_wram, { 0x08111896u }, true, true },
};
const int hle_n_save_lz77 = (int) (sizeof hle_defs_save_lz77 / sizeof hle_defs_save_lz77[0]);

/* --hle-fuzz inputs for this area's functions: n = the name, c = the registers
 * (r0-r7 random already), sl = the toolkit pointer of the last real call. */
void hle_fuzz_save_lz77(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    (void) emu, (void) n, (void) c, (void) sl;
    /* batch 5: save checksum and LZ77 (streams and output in FUZZ_SCRATCH + 0xC00 ..) */
    if (strstr(n, "SaveChecksum")) {
        uint32_t ps = emu_read32(emu, sl + 0x44);
        for (int k = 0; k < 16; ++k) {
            uint32_t a = 0x02000000u + frand() % 0x73D2;
            if (a - ps >= 0x80u) emu_write8(emu, a, (uint8_t) frand());
        }
        uint32_t sum = RomSaveChecksumKey(checksum_version(emu));
        emu_write32(emu, ps + 0x34, 0);
        for (uint32_t a = 0; a < SAVE_IMAGE_LEN; ++a) sum += emu_read8(emu, 0x02000000u + a);
        uint32_t k = frand() % 4;  /* matching, off by one, anything */
        emu_write32(emu, ps + 0x34, k < 2 ? sum : k == 2 ? sum + (frand() & 1 ? 1u : ~0u) : frand());
        return;
    }
    if (!strncmp(n, "LZ77", 4)) {
        bool vram = strstr(n, "Vram") != NULL;
        uint32_t src = FUZZ_SCRATCH + 0xC00, pos = src + 4, out = 0;
        if (frand() % 16 == 0) {  /* the ROM's bracket tiles, 0x26C4 bytes */
            c->r[0] = checksum_version(emu) ? 0x086C4984u : 0x086C4E40u;
            c->r[1] = vram ? 0x06008020u : 0x0202E000u;
            return;
        }
        uint32_t size = frand() % 8 ? 1 + frand() % 0x180 : frand() % 5, min = vram ? 2 : 1;
        emu_write32(emu, src, 0x10u | size << 8);
        while (out < size) {
            uint32_t at = pos++, flags = 0;
            for (int bit = 0; bit < 8 && out < size; ++bit) {
                if (out >= min && size - out >= 3 && frand() % 2) {
                    uint32_t count = 3 + frand() % 16;
                    if (count > size - out) count = size - out;
                    uint32_t disp = min + frand() % (frand() % 2 && out - min >= 4 ? 4 : out - min + 1);
                    emu_write8(emu, pos++, (uint8_t) ((count - 3) << 4 | (disp - 1) >> 8));
                    emu_write8(emu, pos++, (uint8_t) (disp - 1));
                    flags |= 0x80u >> bit;
                    out += count;
                } else {
                    emu_write8(emu, pos++, (uint8_t) frand());
                    ++out;
                }
            }
            emu_write8(emu, at, (uint8_t) flags);
        }
        c->r[0] = src;
        c->r[1] = vram && frand() % 2 ? 0x06010000u + 2 * (frand() % 0x1000)
                                      : FUZZ_SCRATCH + 0xE00 + (vram ? 2 : 1) * (frand() % 8);
        return;
    }
}
