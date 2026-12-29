/* HLE hooks: New Game+ backup/restore and the two flag-pair entry points (C2-B7).
 * One area of the hook table, joined in registry.c; the shared helpers and the
 * HleDef row format are in hle_util.h. The C is core_ngplus_rom.c.
 *
 * Contract of the 30 NG+ functions (code_00, 0x08000EC0..0x0800175F, the same
 * addresses in Blue Moon): push {r4,r5,r6,lr}; r7 = the buffer, advanced past
 * what was copied; each block is one CopyBytes(r0 = src, r1 = dst), so at the
 * end r0, r1 = the last copy's source and destination, r2 = 0, r3 = its first
 * byte, lr = the return address of the last bl. */
#include "hle_util.h"

#define EW_START 0x02000000u
#define EW_SIZE_ 0x40000u
#define TK_LEN   0x9Cu  /* the toolkit's pointer table at sl */

static bool in_ew(uint32_t a, uint32_t len) {
    return a >= EW_START && len <= EW_SIZE_ && a - EW_START <= EW_SIZE_ - len;
}
static bool apart(uint32_t a, uint32_t an, uint32_t b, uint32_t bn) { return a + an <= b || b + bn <= a; }

/* One CopyBytes of a pair: the game-side address is [sl+tk]+at, or at alone when tk is 0. */
typedef struct {
    uint8_t tk;
    uint32_t at, len;
} Blk;

static const Blk b_event[] = { { 0x54, 0xA0, 6 }, { 0x54, 0xB0, 6 }, { 0x54, 0x80, 6 }, { 0x54, 0xC0, 0xBD } };
static const Blk b_library[] = { { 0x48, 0x2D8, 0x40 }, { 0x48, 0x318, 0x40 }, { 0x48, 0x358, 0x40 } };
static const Blk b_pa[] = { { 0x48, 0x3D8, 8 } };
static const Blk b_navi[] = { { 0x78, 0, 0x200 },        { 0x7C, 0, 0x700 },       { 0, 0x02001610, 0x160 },
                              { 0, 0x02007230, 0x160 },  { 0, 0x020001E0, 0x58 },  { 0, 0x02006F50, 0x2E0 },
                              { 0, 0x02001BB0, 0x2E0 },  { 0, 0x02000000, 0x180 } };
static const Blk b_link[] = { { 0, 0x020008A0, 0xBC0 }, { 0, 0x02000520, 0xB8 }, { 0, 0x02001770, 0x20 } };
static const Blk b_shop[] = { { 0x5C, 0, 0x20 }, { 0x60, 0, 0xC8 }, { 0x64, 0, 0x10 }, { 0x68, 0, 1 },
                              { 0x6C, 0, 2 },    { 0x70, 0, 0x0E }, { 0, 0x02000190, 0x20 } };
static const Blk b_icons[] = { { 0, 0x02006F40, 0x0E }, { 0, 0x020014F0, 0x0E } };
static const Blk b_pool[] = { { 0, 0x020073A0, 0x30 } };
static const Blk b_mystery[] = { { 0x58, 0, 0xDC0 } };
static const Blk b_folders[] = { { 0x4C, 0, 0xB4 }, { 0x50, 0, 0xF00 }, { 0, 0x020073D0, 2 }, { 0, 0x02001E9C, 4 } };
static const Blk b_items[] = { { 0x48, 0x1A0, 0x80 }, { 0x74, 0, 0x800 } };
static const Blk b_keys[] = { { 0x48, 0, 0x20 } };
static const Blk b_extra[] = { { 0, 0x02000240, 0x190 }, { 0x80, 0, 0x190 }, { 0, 0x02000670, 0x200 },
                               { 0x84, 0, 0x200 },       { 0, 0x02000180, 4 }, { 0x8C, 0, 4 },
                               { 0, 0x02001E94, 4 },     { 0x90, 0, 4 },       { 0, 0x020019A0, 0x200 },
                               { 0x88, 0, 0x200 },       { 0, 0x020003D0, 0x100 }, { 0x94, 0, 0x100 },
                               { 0, 0x02001BA0, 4 },     { 0x98, 0, 4 } };

#define N_OF(a) ((int) (sizeof a / sizeof a[0]))

/* The C functions that take no sl, in the common shape. */
static u32 c_link_backup(u8* ew, u32 sl, u32 r7) { (void) sl; return RomNgPlusBackupLinkAndVsData(ew, r7); }
static u32 c_link_restore(u8* ew, u32 sl, u32 r7) { (void) sl; return RomNgPlusRestoreLinkAndVsData(ew, r7); }
static u32 c_icons_backup(u8* ew, u32 sl, u32 r7) { (void) sl; return RomNgPlusBackupSoulIcons(ew, r7); }
static u32 c_icons_restore(u8* ew, u32 sl, u32 r7) { (void) sl; return RomNgPlusRestoreSoulIcons(ew, r7); }

/* The game-side addresses of a block list; false if a block or the buffer is not
 * in EWRAM, or overlaps the other or the toolkit (the C copies upwards, the asm
 * downwards, and the C leaves anything outside EWRAM alone). */
static bool ng_blocks(Emu* emu, uint32_t sl, const Blk* b, int n, uint32_t buf, uint32_t* addr, uint32_t* total) {
    if (!in_ew(sl, TK_LEN) || (sl & 3)) return false;
    uint32_t t = 0;
    for (int i = 0; i < n; ++i) t += b[i].len;
    if (!in_ew(buf, t) || !apart(buf, t, sl, TK_LEN)) return false;
    for (int i = 0; i < n; ++i) {
        uint32_t a = b[i].tk ? emu_read32(emu, sl + b[i].tk) + b[i].at : b[i].at;
        if (!in_ew(a, b[i].len) || !apart(a, b[i].len, buf, t) || !apart(a, b[i].len, sl, TK_LEN)) return false;
        addr[i] = a;
    }
    *total = t;
    return true;
}

/* Registers and flags after a CopyBytes: r0, r1 kept, r2 = 0, r3 = src[0]; Z = C = 1. */
static void after_copy(Emu* emu, EmuCpu* c, uint32_t src, uint32_t dst) {
    c->r[0] = src;
    c->r[1] = dst;
    c->r[2] = 0;
    c->r[3] = emu_read8(emu, src);
    c->cpsr = set_cv(nz(c->cpsr, 0), 1, 0);
}

static void ng_push(Emu* emu, const EmuCpu* c) {
    const uint32_t w[4] = { c->r[4], c->r[5], c->r[6], c->r[14] };
    push_words(emu, c->r[13], w, 4);
}

/* Cycles per call. The corpus makes no NG+ call, so these are the asm's
 * entry-to-return times on --hle-fuzz inputs, measured 2026-12-26 with a
 * temporary emu_cycles() print in check mode: 14 + 32 per block + 14 per byte
 * fits every plain function within 0.5%. */
static int ng_cycles(int blocks, uint32_t bytes) { return 14 + 32 * blocks + 14 * (int) bytes; }

/* A plain pair member. lr = the return address of the last bl; event = the two
 * EventFlags functions, which add 0xBD to r7 after that bl (so NZCV is that add's). */
static int ng_pair(Emu* emu, EmuCpu* c, void* user, const Blk* b, int n, bool restore,
                   u32 (*fn)(u8*, u32, u32), uint32_t lr, bool event) {
    uint32_t addr[16], total, buf = c->r[7], sl = c->r[10];
    uint8_t* ew = ram_ptr(emu, EW_START, EW_SIZE_);
    if (!ew || !ng_blocks(emu, sl, b, n, buf, addr, &total)) return -1;
    ng_push(emu, c);
    uint32_t end = fn(ew, sl, buf);
    uint32_t last = buf + total - b[n - 1].len;
    uint32_t src = restore ? last : addr[n - 1], dst = restore ? addr[n - 1] : last;
    if (MUTATE(user)) ew[(restore ? addr[0] : buf) - EW_START] ^= 1;
    after_copy(emu, c, src, dst);
    if (event) c->cpsr = flags_add(c->cpsr, last, b[n - 1].len);
    c->r[7] = end;
    c->r[14] = lr;
    c->r[15] = emu_read32(emu, c->r[13] - 4);
    return ng_cycles(n, total);
}

#define PAIR(name, blocks, restore, cfn, lr, event) \
    static int hle_##name(Emu* emu, EmuCpu* c, void* user) { \
        return ng_pair(emu, c, user, blocks, N_OF(blocks), restore, cfn, lr, event); \
    }

PAIR(event_backup, b_event, false, RomNgPlusBackupEventFlags, 0x08000F09u, true)
PAIR(event_restore, b_event, true, RomNgPlusRestoreEventFlags, 0x08000F55u, true)
PAIR(library_backup, b_library, false, RomNgPlusBackupLibraryBits, 0x08001027u, false)
PAIR(library_restore, b_library, true, RomNgPlusRestoreLibraryBits, 0x08001061u, false)
PAIR(pa_backup, b_pa, false, RomNgPlusBackupPaLibraryBits, 0x08001091u, false)
PAIR(pa_restore, b_pa, true, RomNgPlusRestorePaLibraryBits, 0x080010A7u, false)
PAIR(navi_backup, b_navi, false, RomNgPlusBackupNaviCustAndRecords, 0x08001119u, false)
PAIR(navi_restore, b_navi, true, RomNgPlusRestoreNaviCustAndRecords, 0x08001183u, false)
PAIR(link_backup, b_link, false, c_link_backup, 0x080011E3u, false)
PAIR(link_restore, b_link, true, c_link_restore, 0x0800120Bu, false)
PAIR(shop_backup, b_shop, false, RomNgPlusBackupShopAndMailData, 0x08001287u, false)
PAIR(shop_restore, b_shop, true, RomNgPlusRestoreShopAndMailData, 0x080012EBu, false)
PAIR(icons_backup, b_icons, false, c_icons_backup, 0x08001323u, false)
PAIR(icons_restore, b_icons, true, c_icons_restore, 0x0800133Fu, false)
PAIR(mystery_backup, b_mystery, false, RomNgPlusBackupMysteryData, 0x0800139Du, false)
PAIR(mystery_restore, b_mystery, true, RomNgPlusRestoreMysteryData, 0x080013AFu, false)
PAIR(folders_backup, b_folders, false, RomNgPlusBackupFoldersAndPack, 0x080013EBu, false)
PAIR(folders_restore, b_folders, true, RomNgPlusRestoreFoldersAndPack, 0x08001423u, false)
PAIR(items_backup, b_items, false, RomNgPlusBackupItemsAndSubChips, 0x0800145Fu, false)
PAIR(items_restore, b_items, true, RomNgPlusRestoreItemsAndSubChips, 0x08001483u, false)
PAIR(keys_backup, b_keys, false, RomNgPlusBackupKeyItems, 0x080014A5u, false)
PAIR(keys_restore, b_keys, true, RomNgPlusRestoreKeyItems, 0x080014BBu, false)
PAIR(extra_backup, b_extra, false, RomNgPlusBackupExtraSaveSlots, 0x0800158Bu, false)
PAIR(extra_restore, b_extra, true, RomNgPlusRestoreExtraSaveSlots, 0x08001653u, false)

/* ---- SoulPool: 0x30 bytes, only with the pool Soul's flag ---- */

static bool blue_moon(const Emu* emu) {
    char code[16];
    emu_game_code(emu, code);
    return !strcmp(code, "AGB-B4BE");
}

static int ng_pool(Emu* emu, EmuCpu* c, void* user, bool restore) {
    uint32_t sl = c->r[10], buf = c->r[7], addr[1], total;
    uint8_t* ew = ram_ptr(emu, EW_START, EW_SIZE_);
    if (!ew || !in_ew(sl, TK_LEN) || (sl & 3)) return -1;
    bool bm = blue_moon(emu);
    uint32_t id = bm ? 0x21u : 0x18u, mask = 0x80u >> (id & 7);
    uint32_t base = emu_read32(emu, sl + 0x48), at = base + (id >> 3);
    if (!in_ew(at, 1)) return -1;
    uint32_t byte = emu_read8(emu, at);
    bool set = (byte & mask) != 0;
    if (set && !ng_blocks(emu, sl, b_pool, 1, buf, addr, &total)) return -1;
    ng_push(emu, c);
    uint32_t end = restore ? RomNgPlusRestoreSoulPool(ew, sl, buf, bm) : RomNgPlusBackupSoulPool(ew, sl, buf, bm);
    if (MUTATE(user)) {
        if (set) ew[(restore ? addr[0] : buf) - EW_START] ^= 1;
        else end += 1;
    }
    if (set) {
        after_copy(emu, c, restore ? buf : addr[0], restore ? addr[0] : buf);
        c->r[14] = restore ? 0x08001383u : 0x08001369u;
    } else {  /* TestEventFlagHL's leftovers: C = 0, V = 0 (its adds stays in EWRAM) */
        c->r[0] = byte;
        c->r[1] = mask;
        c->r[3] = at;
        c->cpsr = set_cv(nz(c->cpsr, byte & mask), 0, 0);
        c->r[14] = restore ? 0x08001375u : 0x0800135Bu;
    }
    c->r[7] = end;
    c->r[15] = emu_read32(emu, c->r[13] - 4);
    return set ? 779 : 57;
}
static int hle_pool_backup(Emu* emu, EmuCpu* c, void* user) { return ng_pool(emu, c, user, false); }
static int hle_pool_restore(Emu* emu, EmuCpu* c, void* user) { return ng_pool(emu, c, user, true); }

/* ---- TournamentFlags: 14 flag bytes, through TestEventFlag / SetEventFlag ---- */

#define TOUR_FLAG_BYTES 0x2BCu  /* the highest flag, 0x15DB, is in byte 0x2BB */

static bool ng_tour_ok(Emu* emu, uint32_t sl, uint32_t buf, uint32_t* base) {
    if (!in_ew(sl, TK_LEN) || (sl & 3) || !in_ew(buf, 14) || !apart(buf, 14, sl, TK_LEN)) return false;
    *base = emu_read32(emu, sl + 0x48);
    return in_ew(*base, TOUR_FLAG_BYTES) && apart(*base, TOUR_FLAG_BYTES, buf, 14) &&
           apart(*base, TOUR_FLAG_BYTES, sl, TK_LEN);
}

static int hle_tour_backup(Emu* emu, EmuCpu* c, void* user) {
    uint32_t buf = c->r[7], sl = c->r[10], base;
    uint8_t* ew = ram_ptr(emu, EW_START, EW_SIZE_);
    if (!ew || !ng_tour_ok(emu, sl, buf, &base)) return -1;
    ng_push(emu, c);
    uint32_t end = RomNgPlusBackupTournamentFlags(ew, sl, buf);
    if (MUTATE(user)) ew[buf - EW_START] ^= 1;
    /* the last call: TestEventFlagHL(0, 0x2E) */
    c->r[0] = emu_read8(emu, base + 5);
    c->r[1] = 0x80u >> 6;
    c->r[3] = base + 5;
    c->cpsr = flags_add(c->cpsr, buf + 13, 1);
    c->r[7] = end;
    c->r[14] = 0x08000FA3u;
    c->r[15] = emu_read32(emu, c->r[13] - 4);
    return 931;
}

static int hle_tour_restore(Emu* emu, EmuCpu* c, void* user) {
    uint32_t buf = c->r[7], sl = c->r[10], base;
    uint8_t* ew = ram_ptr(emu, EW_START, EW_SIZE_);
    if (!ew || !ng_tour_ok(emu, sl, buf, &base)) return -1;
    ng_push(emu, c);
    uint32_t end = RomNgPlusRestoreTournamentFlags(ew, sl, buf);
    if (MUTATE(user)) ew[base + 0x0E - EW_START] ^= 1;
    uint32_t last = 0;
    int sets = 0;
    for (int i = 0; i < 14; ++i) {
        if (!emu_read8(emu, buf + (uint32_t) i)) continue;
        uint32_t id = i < 12 ? 0x75u + (uint32_t) i : 0x81u + (uint32_t) (i - 12);
        c->r[1] = 0x80u >> (id & 7);
        c->r[3] = base + (id >> 3);
        c->r[14] = i < 12 ? 0x08000FC3u : i == 12 ? 0x08000FDDu : 0x08000FEDu;
        ++sets;
        if (i == 13) last = emu_read8(emu, c->r[3]);
    }
    c->r[0] = last;  /* the last ldrb's 0, or SetEventFlag(0x82)'s byte */
    c->cpsr = set_cv(nz(c->cpsr, last), 0, 0);
    c->r[7] = end;
    c->r[15] = emu_read32(emu, c->r[13] - 4);
    return 364 + 30 * sets;
}

/* ---- CoreStats: GameState and ProgressState fields widened into the buffer ---- */

#define CORE_LEN 0x68u

static bool ng_core_ok(Emu* emu, uint32_t sl, uint32_t buf, uint32_t* pr) {
    if (!in_ew(sl, TK_LEN) || (sl & 3) || (buf & 3) || !in_ew(buf, CORE_LEN) || !apart(buf, CORE_LEN, sl, TK_LEN))
        return false;
    uint32_t gs = emu_read32(emu, sl + 0x40);
    *pr = emu_read32(emu, sl + 0x44);
    return !(gs & 3) && !(*pr & 3) && in_ew(gs, 0x7C) && in_ew(*pr, 0x90) && apart(gs, 0x7C, buf, CORE_LEN) &&
           apart(*pr, 0x90, buf, CORE_LEN) && apart(gs, 0x7C, sl, TK_LEN) && apart(*pr, 0x90, sl, TK_LEN);
}

static int ng_core(Emu* emu, EmuCpu* c, void* user, bool restore) {
    uint32_t buf = c->r[7], sl = c->r[10], pr;
    uint8_t* ew = ram_ptr(emu, EW_START, EW_SIZE_);
    if (!ew || !ng_core_ok(emu, sl, buf, &pr)) return -1;
    ng_push(emu, c);
    uint32_t end = restore ? RomNgPlusRestoreCoreStats(ew, sl, buf) : RomNgPlusBackupCoreStats(ew, sl, buf);
    if (MUTATE(user)) ew[(restore ? pr + 0x70 : buf) - EW_START] ^= 1;
    after_copy(emu, c, restore ? buf + 0x48 : pr + 0x70, restore ? pr + 0x70 : buf + 0x48);
    c->r[7] = end;
    c->r[14] = restore ? 0x0800175Fu : 0x080016EFu;
    c->r[15] = emu_read32(emu, c->r[13] - 4);
    return 648;
}
static int hle_core_backup(Emu* emu, EmuCpu* c, void* user) { return ng_core(emu, c, user, false); }
static int hle_core_restore(Emu* emu, EmuCpu* c, void* user) { return ng_core(emu, c, user, true); }

/* ---- 0x08025048 SetEventFlagHL, 0x08025064 ClearEventFlagHL, 0x0802509C
 * TestEventFlagHL: lsls r0, #8; orrs r0, r1; then into SetEventFlag /
 * ClearEventFlag / TestEventFlag (rng_flags.c) ---- */

enum { FLAG_TEST, FLAG_SET, FLAG_CLEAR };
static int flag_pair(Emu* emu, EmuCpu* c, void* user, int op) {
    bool set = op != FLAG_TEST;
    uint32_t id = (c->r[0] << 8) | c->r[1];
    if (id > 0xFFFF) return -1;
    uint32_t base = emu_read32(emu, c->r[10] + 0x48), addr = base + (id >> 3), mask = 0x80u >> (id & 7);
    uint8_t* flags = ram_ptr(emu, base, (id >> 3) + 1);
    if (!flags) return -1;
    struct Toolkit tk;
    memset(&tk, 0, sizeof tk);
    tk.eventFlags = flags;
    uint32_t cpsr = flags_add(c->cpsr, base, id >> 3);  /* C is cleared by the shifts that follow */
    cpsr = set_cv(cpsr, 0, !!(cpsr & EMU_CPSR_V));
    if (set) {
        if (op == FLAG_SET) EventFlagSet(&tk, (u16) (MUTATE(user) ? id + 1 : id));
        else EventFlagClear(&tk, (u16) (MUTATE(user) ? id + 1 : id));
        uint32_t byte = emu_read8(emu, addr);
        c->r[0] = byte;
        c->cpsr = nz(cpsr, byte);
    } else {
        int on = EventFlagTest(&tk, (u16) id);
        if (MUTATE(user)) on = !on;
        c->r[0] = emu_read8(emu, addr);
        c->cpsr = nz(cpsr, on ? mask : 0);
    }
    c->r[1] = mask;
    c->r[3] = addr;
    c->r[15] = c->r[14];
    return set ? HLE_CYCLES_SET_EVENT_FLAG + 4 : HLE_CYCLES_TEST_EVENT_FLAG + 4;  /* --hle probe: 27 and 25 */
}
static int hle_set_flag_pair(Emu* emu, EmuCpu* c, void* user) { return flag_pair(emu, c, user, FLAG_SET); }
static int hle_clear_flag_pair(Emu* emu, EmuCpu* c, void* user) { return flag_pair(emu, c, user, FLAG_CLEAR); }
static int hle_test_flag_pair(Emu* emu, EmuCpu* c, void* user) { return flag_pair(emu, c, user, FLAG_TEST); }

#define ROW(name, addr, first, fn, exit) { name, addr##u, 0, first##u, fn, { exit##u }, false, false }
const HleDef hle_defs_ngplus[] = {
    ROW("NgPlusBackupEventFlags", 0x08000EC0, 0x4825B570, hle_event_backup, 0x08000F0A),
    ROW("NgPlusRestoreEventFlags", 0x08000F0C, 0x1C38B570, hle_event_restore, 0x08000F56),
    ROW("NgPlusBackupTournamentFlags", 0x08000F68, 0x2400B570, hle_tour_backup, 0x08000FAA),
    ROW("NgPlusRestoreTournamentFlags", 0x08000FB0, 0x2400B570, hle_tour_restore, 0x08000FEC),
    ROW("NgPlusBackupLibraryBits", 0x08000FEE, 0x481CB570, hle_library_backup, 0x08001026),
    ROW("NgPlusRestoreLibraryBits", 0x08001028, 0x1C38B570, hle_library_restore, 0x08001060),
    ROW("NgPlusBackupPaLibraryBits", 0x0800107C, 0x480AB570, hle_pa_backup, 0x08001090),
    ROW("NgPlusRestorePaLibraryBits", 0x08001092, 0x1C38B570, hle_pa_restore, 0x080010A6),
    ROW("NgPlusBackupNaviCustAndRecords", 0x080010B0, 0x4650B570, hle_navi_backup, 0x08001118),
    ROW("NgPlusRestoreNaviCustAndRecords", 0x0800111A, 0x1C38B570, hle_navi_restore, 0x08001182),
    ROW("NgPlusBackupLinkAndVsData", 0x080011BC, 0x4813B570, hle_link_backup, 0x080011E2),
    ROW("NgPlusRestoreLinkAndVsData", 0x080011E4, 0x1C38B570, hle_link_restore, 0x0800120A),
    ROW("NgPlusBackupShopAndMailData", 0x08001224, 0x4650B570, hle_shop_backup, 0x08001286),
    ROW("NgPlusRestoreShopAndMailData", 0x08001288, 0x1C38B570, hle_shop_restore, 0x080012EA),
    ROW("NgPlusBackupSoulIcons", 0x08001308, 0x480DB570, hle_icons_backup, 0x08001322),
    ROW("NgPlusRestoreSoulIcons", 0x08001324, 0x1C38B570, hle_icons_restore, 0x0800133E),
    ROW("NgPlusBackupSoulPool", 0x08001350, 0x2000B570, hle_pool_backup, 0x08001368),
    ROW("NgPlusRestoreSoulPool", 0x0800136A, 0x2000B570, hle_pool_restore, 0x08001382),
    ROW("NgPlusBackupMysteryData", 0x0800138C, 0x4650B570, hle_mystery_backup, 0x0800139C),
    ROW("NgPlusRestoreMysteryData", 0x0800139E, 0x1C38B570, hle_mystery_restore, 0x080013AE),
    ROW("NgPlusBackupFoldersAndPack", 0x080013B4, 0x4650B570, hle_folders_backup, 0x080013EA),
    ROW("NgPlusRestoreFoldersAndPack", 0x080013EC, 0x1C38B570, hle_folders_restore, 0x08001422),
    ROW("NgPlusBackupItemsAndSubChips", 0x0800143C, 0x4811B570, hle_items_backup, 0x0800145E),
    ROW("NgPlusRestoreItemsAndSubChips", 0x08001460, 0x1C38B570, hle_items_restore, 0x08001482),
    ROW("NgPlusBackupKeyItems", 0x08001490, 0x480AB570, hle_keys_backup, 0x080014A4),
    ROW("NgPlusRestoreKeyItems", 0x080014A6, 0x1C38B570, hle_keys_restore, 0x080014BA),
    ROW("NgPlusBackupExtraSaveSlots", 0x080014C4, 0x4863B570, hle_extra_backup, 0x0800158A),
    ROW("NgPlusRestoreExtraSaveSlots", 0x0800158C, 0x1C38B570, hle_extra_restore, 0x08001652),
    ROW("NgPlusBackupCoreStats", 0x08001680, 0x4654B570, hle_core_backup, 0x080016EE),
    ROW("NgPlusRestoreCoreStats", 0x080016F0, 0x4654B570, hle_core_restore, 0x0800175E),
    /* the returns are those of SetEventFlag / TestEventFlag */
    { "SetEventFlagHL", 0x08025048u, 4, 0x43080200u, hle_set_flag_pair, { 0x08025062u }, false, true },
    { "ClearEventFlagHL", 0x08025064u, 4, 0x43080200u, hle_clear_flag_pair, { 0x0802507Eu }, false, false },
    { "TestEventFlagHL", 0x0802509Cu, 4, 0x43080200u, hle_test_flag_pair, { 0x080250B4u }, false, true },
};
const int hle_n_ngplus = (int) (sizeof hle_defs_ngplus / sizeof hle_defs_ngplus[0]);

/* ---- --hle-fuzz inputs ----
 * The buffer is in 0x02020800..0x02021FFF; the game side is the run's own save
 * blocks. Check mode logs at most 1,024 changed bytes per call, so both sides of
 * a copy start equal and differ in about one byte in FUZZ_SPARSE, and in the
 * first and last byte of every block. One call in eight gets an input the
 * wrapper must decline. */

#define NG_FUZZ_LO 0x02020800u
#define FUZZ_SPARSE 8u

static const struct {
    const char* name;  /* after "NgPlusBackup" / "NgPlusRestore" */
    const Blk* b;
    int n;
} fuzz_pairs[] = {
#define FP(name, b) { name, b, N_OF(b) }
    FP("EventFlags", b_event),       FP("LibraryBits", b_library),      FP("PaLibraryBits", b_pa),
    FP("NaviCustAndRecords", b_navi), FP("LinkAndVsData", b_link),      FP("ShopAndMailData", b_shop),
    FP("SoulIcons", b_icons),        FP("SoulPool", b_pool),            FP("MysteryData", b_mystery),
    FP("FoldersAndPack", b_folders), FP("ItemsAndSubChips", b_items),   FP("KeyItems", b_keys),
    FP("ExtraSaveSlots", b_extra),
};

static void fill_random(Emu* emu, uint32_t a, uint32_t len) {
    for (uint32_t i = 0; i < len; ++i) emu_write8(emu, a + i, (uint8_t) frand());
}

void hle_fuzz_ngplus(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    if (strstr(n, "EventFlagHL")) {
        c->r[0] = frand() % 0x40u;
        c->r[1] = frand() % 8 ? frand() % 0x100u : frand() % 0x1000u;
        if (n[0] == 'T' && !(frand() % 16)) c->r[0] = 0x100u + frand() % 0x100u;  /* id above 0xFFFF */
        return;
    }
    bool restore = strstr(n, "Restore") != NULL;
    const char* kind = n + (restore ? strlen("NgPlusRestore") : strlen("NgPlusBackup"));
    bool bad = !(frand() % 8);
    c->r[7] = NG_FUZZ_LO + frand() % 0x4A0u;  /* the longest buffer, 0x1352, still fits */
    if (!strcmp(kind, "TournamentFlags")) {
        uint32_t base = emu_read32(emu, sl + 0x48);
        emu_write8(emu, base + 0x2BA, (uint8_t) frand());
        emu_write8(emu, base + 0x2BB, (uint8_t) frand());
        emu_write8(emu, base + 5, (uint8_t) frand());
        for (uint32_t i = 0x0E; i <= 0x10; ++i) emu_write8(emu, base + i, (uint8_t) (frand() & frand()));
        uint32_t some = frand() % 4;  /* 0: no flag at all */
        for (uint32_t i = 0; i < 14; ++i)
            emu_write8(emu, c->r[7] + i, (uint8_t) (some && !(frand() % (some + 1)) ? 1 + frand() % 255 : 0));
        if (bad) c->r[7] = restore ? 0x08100000u + frand() % 0x1000u : base + 0x100u;
        return;
    }
    if (!strcmp(kind, "CoreStats")) {
        c->r[7] &= ~3u;
        fill_random(emu, emu_read32(emu, sl + 0x40), 0x7C);
        fill_random(emu, emu_read32(emu, sl + 0x44), 0x90);
        fill_random(emu, c->r[7], CORE_LEN);
        if (bad) c->r[7] = frand() & 1 ? c->r[7] + 1 + frand() % 3 : 0x08100000u + (frand() % 0x400u) * 4;
        return;
    }
    if (!strcmp(kind, "SoulPool")) {
        uint32_t base = emu_read32(emu, sl + 0x48);
        emu_write8(emu, base + 3, (uint8_t) frand());
        emu_write8(emu, base + 4, (uint8_t) frand());
    }
    for (size_t p = 0; p < sizeof fuzz_pairs / sizeof fuzz_pairs[0]; ++p) {
        if (strcmp(kind, fuzz_pairs[p].name)) continue;
        uint32_t off = 0;
        for (int i = 0; i < fuzz_pairs[p].n; ++i) {
            const Blk* b = &fuzz_pairs[p].b[i];
            uint32_t game = b->tk ? emu_read32(emu, sl + b->tk) + b->at : b->at;
            for (uint32_t k = 0; k < b->len; ++k) {
                uint32_t from = (restore ? c->r[7] + off : game) + k, to = (restore ? game : c->r[7] + off) + k;
                bool differ = !(frand() % FUZZ_SPARSE) || k == 0 || k == b->len - 1;
                uint8_t v = (uint8_t) frand();
                emu_write8(emu, to, v);
                emu_write8(emu, from, differ ? (uint8_t) (v ^ (1 + frand() % 255)) : v);
            }
            off += b->len;
        }
        if (bad) c->r[7] = frand() & 1 ? 0x08100000u + frand() % 0x1000u
                                       : (fuzz_pairs[p].b[0].tk ? emu_read32(emu, sl + fuzz_pairs[p].b[0].tk) : 0u) +
                                             fuzz_pairs[p].b[0].at + 4;
        return;
    }
}
