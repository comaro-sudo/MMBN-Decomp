/* HLE hooks: map script VM operand readers and opcodes 0x0802A8D0..0x0802AFB4,
 * and the event flag range helpers 0x080250BA / 0x080250E4 / 0x08025138
 * (C-4 batch 2a). C: decomp/src/modern/core_map_script_vm_rom.c and
 * core_number_trader_rom.c. One area of the hook table, joined in registry.c;
 * the shared helpers and the HleDef row format are in hle_util.h.
 *
 * Addresses are Red Sun's; Blue Moon's are 4 bytes later. Return addresses the
 * wrappers leave in lr and on the stack are taken from the hooked address
 * (c->r[15] on entry), so they follow the ROM.
 *
 * Every wrapper checks all its inputs before it writes anything: a declined
 * call runs the asm from an untouched state. */
#include "hle_util.h"

/* Cycles per call: --hle probe medians (RS walk, BM battle, RS forced) where a
 * run reaches the function (End, U8, U16, U32, Jump, op 0x02 both ways, op 0x03
 * taken, op 0x1C, SetEventFlagRange); the others are estimated from those. */
#define HLE_CYCLES_MS_END        2
#define HLE_CYCLES_MS_READ_U8    13
#define HLE_CYCLES_MS_READ_S8    19
#define HLE_CYCLES_MS_READ_U16   26
#define HLE_CYCLES_MS_READ_S16   32
#define HLE_CYCLES_MS_READ_U32   52
#define HLE_CYCLES_MS_JUMP       78
#define HLE_CYCLES_MS_NOT_TAKEN  94
#define HLE_CYCLES_MS_TAKEN      160
#define HLE_CYCLES_MS_FLAG_TEST  50   /* a flag branch: on top of the two above */
#define HLE_CYCLES_MS_FLAG       138
#define HLE_CYCLES_MS_MEM        110
#define HLE_CYCLES_MS_LIST_BASE  100
#define HLE_CYCLES_MS_LIST_ITEM  50
#define HLE_CYCLES_RANGE_BASE    37
#define HLE_CYCLES_RANGE_BIT     35

#define MS_FLAG_BYTES 0x3E0u
#define MS_FLAG_IDS   (MS_FLAG_BYTES * 8u)  /* the C ignores ids past this; the asm writes them */
#define MS_VM_SIZE    0x34u
#define MS_LIST_MAX   64u

/* ---- the operand readers: push {r7, lr}; adds r7, r7, r6; ...; pop {r7, pc} ---- */

static int ms_reader(Emu* emu, EmuCpu* c, void* user, uint32_t width, bool sign, int cycles) {
    uint32_t addr = c->r[7] + c->r[6], sp = c->r[13];
    uint8_t b[4] = { 0 };
    if (!read_src(emu, addr, width, b, sizeof b)) return -1;
    if (addr + width > sp - 8u && addr < sp) return -1;  /* reads its own frame */
    const uint32_t pushed[2] = { c->r[7], c->r[14] };
    push_words(emu, sp, pushed, 2);
    uint32_t cpsr = flags_add(c->cpsr, c->r[7], c->r[6]), v;
    if (width == 1) {
        v = sign ? (uint32_t) (int32_t) RomMapScriptReadS8(b, 0) : RomMapScriptReadU8(b, 0);
    } else if (width == 2) {
        v = sign ? (uint32_t) (int32_t) RomMapScriptReadS16(b, 0) : RomMapScriptReadU16(b, 0);
    } else {
        v = RomMapScriptReadU32(b, 0);
    }
    if (width > 1 || sign) cpsr = nz(set_cv(cpsr, 0, !!(cpsr & EMU_CPSR_V)), v);  /* the shifts leave C = 0 */
    if (width > 1) c->r[6] = b[0];
    if (MUTATE(user)) v ^= 1;
    c->r[4] = v;
    c->cpsr = cpsr;
    c->r[15] = c->r[14];
    return cycles;
}

static int hle_ms_read_u8(Emu* e, EmuCpu* c, void* u) { return ms_reader(e, c, u, 1, false, HLE_CYCLES_MS_READ_U8); }
static int hle_ms_read_s8(Emu* e, EmuCpu* c, void* u) { return ms_reader(e, c, u, 1, true, HLE_CYCLES_MS_READ_S8); }
static int hle_ms_read_u16(Emu* e, EmuCpu* c, void* u) { return ms_reader(e, c, u, 2, false, HLE_CYCLES_MS_READ_U16); }
static int hle_ms_read_s16(Emu* e, EmuCpu* c, void* u) { return ms_reader(e, c, u, 2, true, HLE_CYCLES_MS_READ_S16); }
static int hle_ms_read_u32(Emu* e, EmuCpu* c, void* u) { return ms_reader(e, c, u, 4, false, HLE_CYCLES_MS_READ_U32); }

/* ---- the event flag range helpers ----
 * do { byte = base[id >> 3] op (0x80 >> (id & 7)); ++id; } while (--count > 0):
 * one pass for a count <= 0 (signed), as cprep4's RomGbaEventFlag*Range do.
 * Any id; declines a range whose bytes leave EWRAM (the C skips those bytes,
 * the asm writes them) and, as a harness limit, more than MS_FLAG_IDS passes. */

static uint8_t* ms_ewram(Emu* emu) { return ram_ptr(emu, 0x02000000u, 0x40000u); }

/* For the range opcodes 04/06/1E/1F and the flag lists, whose C still takes the
 * 0x3E0-byte struct (no EWRAM version yet): the flag bytes if [first, first +
 * count) is a range that C models (count > 0, ids below 0x1F00). */
static struct RomEventFlags* ms_flags(Emu* emu, uint32_t sl, uint32_t first, uint32_t count, uint32_t* base) {
    if ((int32_t) count <= 0 || first >= MS_FLAG_IDS || count > MS_FLAG_IDS - first) return NULL;
    *base = emu_read32(emu, sl + 0x48);
    return (struct RomEventFlags*) (void*) ram_ptr(emu, *base, MS_FLAG_BYTES);
}

/* The passes the loop makes, or 0 if the call is declined; *base = the flag bytes. */
static uint32_t ms_range(Emu* emu, uint32_t sl, uint32_t first, uint32_t count, uint32_t* base) {
    uint32_t passes = (int32_t) count <= 0 ? 1u : count;
    if (passes > MS_FLAG_IDS) return 0;
    *base = emu_read32(emu, sl + 0x48);
    uint32_t lo = *base + (first >> 3), hi = *base + ((first + passes - 1u) >> 3);
    if (first + passes - 1u < first) return 0;  /* the id wraps */
    if (lo < 0x02000000u || hi >= 0x02040000u || hi < lo) return 0;
    return passes;
}

static int flag_range(Emu* emu, EmuCpu* c, void* user, bool set) {
    uint32_t first = c->r[0], count = c->r[2], base, sp = c->r[13];
    uint8_t* ew = ms_ewram(emu);
    uint32_t passes = ew ? ms_range(emu, c->r[10], first, count, &base) : 0;
    if (!passes) return -1;
    const uint32_t pushed[3] = { c->r[4], c->r[5], c->r[14] };
    push_words(emu, sp, pushed, 3);
    if (set) RomGbaEventFlagSetRange(ew, base, first, (s32) count);
    else RomGbaEventFlagClearRange(ew, base, first, (s32) count);
    uint32_t last = first + passes - 1u;
    if (MUTATE(user)) emu_write8(emu, base + (first >> 3), emu_read8(emu, base + (first >> 3)) ^ (0x80u >> (first & 7)));
    c->r[0] = emu_read8(emu, base + (last >> 3));
    c->r[1] = 0x80u >> (last & 7);
    c->r[2] = count - passes;
    c->r[3] = base + (last >> 3);
    c->cpsr = flags_cmp(c->cpsr, count - passes + 1u, 1);  /* the last subs r2, #1 */
    c->r[15] = c->r[14];
    return HLE_CYCLES_RANGE_BASE + HLE_CYCLES_RANGE_BIT * (int) passes;
}
static int hle_set_flag_range(Emu* e, EmuCpu* c, void* u) { return flag_range(e, c, u, true); }
static int hle_clear_flag_range(Emu* e, EmuCpu* c, void* u) { return flag_range(e, c, u, false); }

/* 0x08025138: r0 = 1 if the number set (r6) equals the count (r7); cmp r6, r7
 * then tst r0, r0 (N, Z from r0; C, V from the cmp). For a count <= 0 the one
 * pass leaves r6 = that flag's bit. */
static int hle_test_flag_range(Emu* emu, EmuCpu* c, void* user) {
    uint32_t first = c->r[0], count = c->r[2], base, sp = c->r[13];
    uint8_t* ew = ms_ewram(emu);
    uint32_t passes = ew ? ms_range(emu, c->r[10], first, count, &base) : 0;
    if (!passes) return -1;
    const uint32_t pushed[5] = { c->r[4], c->r[5], c->r[6], c->r[7], c->r[14] };
    push_words(emu, sp, pushed, 5);
    u32 all = RomGbaEventFlagTestRangeAll(ew, base, first, (s32) count);
    uint32_t r6 = (int32_t) count <= 0 ? RomGbaEventFlagTest(ew, base, first) : all ? count : 0;
    if (MUTATE(user)) all = !all;
    uint32_t last = first + passes - 1u;
    c->r[0] = all;
    c->r[1] = 0x80u >> (last & 7);
    c->r[2] = count - passes;
    c->r[3] = base + (last >> 3);
    c->cpsr = nz(flags_cmp(c->cpsr, r6, count), all);
    c->r[15] = c->r[14];
    return HLE_CYCLES_RANGE_BASE + HLE_CYCLES_RANGE_BIT * (int) passes;
}

/* ---- the opcodes: r5 = VM, r7 = script pc, sl = toolkit; r0 = 1 (go on) ----
 * push {lr}; operands through the readers above (each pushes {r7, lr} below);
 * every path but End leaves N = Z = C = V = 0 (the pc is a ROM or RAM address,
 * so adds r7, #n neither carries nor overflows). */

typedef struct {
    Emu* emu;
    EmuCpu* c;
    void* user;
    uint32_t entry;  /* the hooked address */
    uint32_t sp;     /* after push {lr} */
    uint32_t ret;    /* the caller's lr */
    uint32_t pc;     /* the script pc */
    uint8_t code[16];
} Ms;

/* Reads the operands; writes nothing. */
static bool ms_begin(Ms* m, Emu* emu, EmuCpu* c, void* user) {
    m->emu = emu, m->c = c, m->user = user;
    m->entry = c->r[15], m->sp = c->r[13] - 4u, m->ret = c->r[14], m->pc = c->r[7];
    if (!read_src(emu, m->pc, sizeof m->code, m->code, sizeof m->code)) return false;
    return !(m->pc + sizeof m->code > c->r[13] - 64u && m->pc < c->r[13]);
}

static void ms_push(Ms* m) { push_words(m->emu, m->c->r[13], &m->ret, 1); }

/* bl at entry + site: sets lr. */
static uint32_t ms_bl(Ms* m, uint32_t site) { return m->c->r[14] = m->entry + site + 5u; }

/* movs r6, #off; bl <reader>: width 1, 2 or 4 bytes (sign: the s16 reader) */
static uint32_t ms_read(Ms* m, uint32_t site, uint32_t off, uint32_t width, bool sign) {
    EmuCpu* c = m->c;
    const uint32_t pushed[2] = { c->r[7], ms_bl(m, site) };
    push_words(m->emu, m->sp, pushed, 2);
    uint32_t v;
    if (width == 1) v = RomMapScriptReadU8(m->code, off);
    else if (width == 2) v = sign ? (uint32_t) (int32_t) RomMapScriptReadS16(m->code, off) : RomMapScriptReadU16(m->code, off);
    else v = RomMapScriptReadU32(m->code, off);
    c->r[6] = width > 1 ? m->code[off] : off;
    c->r[4] = v;
    return v;
}

static int ms_end(Ms* m, uint32_t next, int cycles) {
    EmuCpu* c = m->c;
    if (MUTATE(m->user)) next ^= 2;
    c->r[0] = 1;
    c->r[7] = next;
    c->cpsr = nz(set_cv(c->cpsr, 0, 0), 1);
    c->r[15] = m->ret;
    return cycles;
}

/* 0x0802A8D0 op 0x00: movs r0, #0; mov pc, lr */
static int hle_ms_end_op(Emu* emu, EmuCpu* c, void* user) {
    (void) emu;
    u32 pc = c->r[7];
    u32 r = RomMsOp00_End(&pc);
    if (MUTATE(user)) r ^= 1;
    c->r[0] = r;
    c->cpsr = nz(c->cpsr, r);
    c->r[15] = c->r[14];
    return HLE_CYCLES_MS_END;
}

/* 0x0802A8D4 op 0x01 */
static int hle_ms_jump(Emu* emu, EmuCpu* c, void* user) {
    Ms m;
    if (!ms_begin(&m, emu, c, user)) return -1;
    u32 next = m.pc;
    RomMsOp01_Jump(m.code, &next);
    ms_push(&m);
    ms_read(&m, 4, 1, 4, false);
    return ms_end(&m, next, HLE_CYCLES_MS_JUMP);
}

/* A conditional jump's C runs with pc = 0: it returns n (not taken) or the
 * target. false if the two cannot be told apart. */
static bool ms_taken(const Ms* m, u32 c_pc, uint32_t n, uint32_t target_off, bool* taken) {
    if (RomMapScriptReadU32(m->code, target_off) == n) return false;
    *taken = c_pc != n;
    return true;
}

/* the tail both branches share: taken reads the target at +off (bl at site) */
static int ms_branch(Ms* m, bool taken, uint32_t site, uint32_t off, uint32_t n, int extra) {
    uint32_t next = taken ? ms_read(m, site, off, 4, false) : m->pc + n;
    return ms_end(m, next, extra + (taken ? HLE_CYCLES_MS_TAKEN : HLE_CYCLES_MS_NOT_TAKEN));
}

/* 0x0802A8E2 op 0x02 (gs+6 in range) and 0x0802ABEA op 0x16 (progress+0x0D in range) */
static int ms_in_range(Emu* emu, EmuCpu* c, void* user, uint32_t tk_off, uint32_t field,
                       u32 (*op)(const u8*, u8, u32*)) {
    Ms m;
    if (!ms_begin(&m, emu, c, user)) return -1;
    const uint8_t* p = ram_ptr(emu, emu_read32(emu, c->r[10] + tk_off) + field, 1);
    if (!p) return -1;
    u32 next = 0;
    bool taken;
    op(m.code, *p, &next);
    if (!ms_taken(&m, next, 7, 3, &taken)) return -1;
    ms_push(&m);
    uint32_t val = *p;
    c->r[1] = ms_read(&m, 10, 1, 1, false);
    ms_read(&m, 18, 2, 1, false);
    c->r[0] = val;
    return ms_branch(&m, taken, 32, 3, 7, 0);
}
static int hle_ms_progress_range(Emu* e, EmuCpu* c, void* u) {
    return ms_in_range(e, c, u, 0x40, 6, RomMsOp02_JumpIfProgressInRange);
}
static int hle_ms_playthrough_range(Emu* e, EmuCpu* c, void* u) {
    return ms_in_range(e, c, u, 0x44, 0x0D, RomMsOp16_JumpIfPlaythroughInRange);
}

/* The flag id of ops 0x03/0x05/0x1C/0x1D: operand +1 = 0xFF, an immediate at +2;
 * else ldrh [r5, +1], any offset (cprep4's RomGbaVmReadRegU16 reads past the VM
 * and rotates at an odd address, as ldrh does). Declines a register outside
 * EWRAM or on the dead stack, and a flag byte outside EWRAM; *base = the flags. */
static bool ms_flag_id(const Ms* m, uint32_t* id, uint32_t* base) {
    uint32_t reg = m->code[1], r5 = m->c->r[5];
    const uint8_t* ew = ms_ewram(m->emu);
    if (!ew) return false;
    if (reg == 0xFF) {
        *id = RomMapScriptReadU16(m->code, 2);
    } else {
        uint32_t at = (r5 + reg) & ~1u;
        if (at < 0x02000000u || at > 0x02040000u - 2u) return false;
        if (at + 2u > m->c->r[13] - 64u && at < m->c->r[13]) return false;
        *id = RomGbaVmReadRegU16(ew, r5, (u8) reg);
    }
    *base = emu_read32(m->emu, m->c->r[10] + 0x48);
    uint32_t byte = *base + (*id >> 3);
    return byte >= 0x02000000u && byte < 0x02040000u;
}

/* readers and registers up to the bl of the flag routine */
static void ms_flag_args(Ms* m, uint32_t id) {
    ms_read(m, 4, 1, 1, false);
    if (m->code[1] == 0xFF) ms_read(m, 18, 2, 2, false);
    else m->c->r[4] = id;
    ms_bl(m, 24);
}
static void ms_flag_regs(Ms* m, uint32_t base, uint32_t id) {
    m->c->r[1] = 0x80u >> (id & 7);
    m->c->r[3] = base + (id >> 3);
}

/* 0x0802A912 op 0x03 and 0x0802A96E op 0x05 */
static int ms_if_flag(Emu* emu, EmuCpu* c, void* user,
                      u32 (*op)(const u8*, const u8*, u32, u32, u32*)) {
    Ms m;
    uint32_t id, base;
    if (!ms_begin(&m, emu, c, user) || !ms_flag_id(&m, &id, &base)) return -1;
    u32 next = 0;
    bool taken;
    op(m.code, ms_ewram(emu), c->r[5], base, &next);
    if (!ms_taken(&m, next, 8, 4, &taken)) return -1;
    ms_push(&m);
    ms_flag_args(&m, id);
    ms_flag_regs(&m, base, id);
    return ms_branch(&m, taken, 32, 4, 8, HLE_CYCLES_MS_FLAG_TEST);
}
static int hle_ms_if_flag_set(Emu* e, EmuCpu* c, void* u) { return ms_if_flag(e, c, u, RomGbaMsOp03_JumpIfFlagSet); }
static int hle_ms_if_flag_clear(Emu* e, EmuCpu* c, void* u) { return ms_if_flag(e, c, u, RomGbaMsOp05_JumpIfFlagClear); }

/* 0x0802A942 op 0x04 and 0x0802A99E op 0x06: count at +1, first flag at +2 */
static int ms_if_range(Emu* emu, EmuCpu* c, void* user, u32 (*op)(const u8*, const struct RomEventFlags*, u32*)) {
    Ms m;
    uint32_t base;
    if (!ms_begin(&m, emu, c, user)) return -1;
    uint32_t count = m.code[1], first = RomMapScriptReadU16(m.code, 2);
    const struct RomEventFlags* ef = ms_flags(emu, c->r[10], first, count, &base);
    if (!ef) return -1;
    u32 next = 0;
    bool taken;
    op(m.code, ef, &next);
    if (!ms_taken(&m, next, 8, 4, &taken)) return -1;
    ms_push(&m);
    ms_read(&m, 4, 1, 1, false);
    ms_read(&m, 12, 2, 2, false);
    const uint32_t pushed[5] = { c->r[4], c->r[5], c->r[6], c->r[7], ms_bl(&m, 20) };
    push_words(emu, m.sp, pushed, 5);
    ms_flag_regs(&m, base, first + count - 1);
    c->r[2] = 0;
    return ms_branch(&m, taken, 28, 4, 8, HLE_CYCLES_MS_FLAG_TEST + HLE_CYCLES_RANGE_BIT * (int) count);
}
static int hle_ms_if_range_set(Emu* e, EmuCpu* c, void* u) { return ms_if_range(e, c, u, RomMsOp04_JumpIfFlagRangeAllSet); }
static int hle_ms_if_range_not(Emu* e, EmuCpu* c, void* u) { return ms_if_range(e, c, u, RomMsOp06_JumpIfFlagRangeNotAllSet); }

/* A load the hook can repeat and get the same value: ROM, RAM, palette, VRAM, OAM.
 * Not IO: VCOUNT, DISPSTAT and the timers change between the C's read and the
 * asm's (the fuzz caught it). */
static bool ms_load_ok(Emu* emu, uint32_t a, uint32_t w, uint8_t* buf) {
    if (read_src(emu, a, w, buf, 4)) return true;
    bool vid = (a >= 0x05000000u && a + w <= 0x05000400u) ||
              (a >= 0x06000000u && a + w <= 0x06018000u) || (a >= 0x07000000u && a + w <= 0x07000400u);
    if (!vid) return false;
    for (uint32_t i = 0; i < w; ++i) buf[i] = (uint8_t) emu_read8(emu, a + i);
    return true;
}

/* 0x0802A9CA op 0x07: size at +1, address at +2, target at +6, value at +0x0A.
 * The aligned unit is read through a copy (ROM, RAM, IO, PRAM, VRAM, OAM);
 * the C rotates an unaligned ldrh/ldr as the ARM does (relax2). */
static int hle_ms_if_mem_eq(Emu* emu, EmuCpu* c, void* user) {
    Ms m;
    if (!ms_begin(&m, emu, c, user)) return -1;
    uint32_t mode = m.code[1], w = mode == 1 ? 2 : mode == 2 ? 4 : 1;
    uint32_t addr = RomMapScriptReadU32(m.code, 2), target = RomMapScriptReadU32(m.code, 6);
    uint32_t n = w == 2 ? 0x0C : w == 4 ? 0x0E : 0x0B;
    uint8_t val[4] = { 0 }, code[16];
    uint32_t al = addr & ~(w - 1);
    if (!ms_load_ok(emu, al, w, val)) return -1;
    if (al + w > c->r[13] - 64u && al < c->r[13]) return -1;
    memcpy(code, m.code, sizeof code);
    code[2] = (uint8_t) (addr & (w - 1)), code[3] = 0, code[4] = 0, code[5] = 0x02;  /* 0x02000000 = val */
    struct RomMapScriptMemView mem = { 0 };
    mem.ewram = val;
    u32 next = 0;
    bool taken;
    RomMsOp07_JumpIfMemEq(code, &mem, &next);
    if (!ms_taken(&m, next, n, 6, &taken)) return -1;
    ms_push(&m);
    ms_read(&m, 4, 2, 4, false);
    c->r[1] = ms_read(&m, 12, 6, 4, false);
    ms_read(&m, 20, 1, 1, false);
    ms_read(&m, w == 2 ? 50 : w == 4 ? 66 : 34, 0x0A, w, false);
    if (!taken) c->r[4] = n;
    return ms_end(&m, taken ? target : m.pc + n, taken ? HLE_CYCLES_MS_TAKEN + 60 : HLE_CYCLES_MS_NOT_TAKEN + 60);
}

/* 0x0802AB0A op 0x0E and 0x0802AB2E op 0x0F: gs+0x0E against the byte at +1 */
static int ms_if_result(Emu* emu, EmuCpu* c, void* user, u32 (*op)(const u8*, u8, u32*)) {
    Ms m;
    if (!ms_begin(&m, emu, c, user)) return -1;
    const uint8_t* p = ram_ptr(emu, emu_read32(emu, c->r[10] + 0x40) + 0x0E, 1);
    if (!p) return -1;
    u32 next = 0;
    bool taken;
    op(m.code, *p, &next);
    if (!ms_taken(&m, next, 6, 2, &taken)) return -1;
    ms_push(&m);
    uint32_t val = *p;
    ms_read(&m, 10, 1, 1, false);
    c->r[0] = val;
    return ms_branch(&m, taken, 20, 2, 6, 0);
}
static int hle_ms_if_result_eq(Emu* e, EmuCpu* c, void* u) { return ms_if_result(e, c, u, RomMsOp0E_JumpIfBattleResultEq); }
static int hle_ms_if_result_ne(Emu* e, EmuCpu* c, void* u) { return ms_if_result(e, c, u, RomMsOp0F_JumpIfBattleResultNe); }

static bool ms_word(Emu* emu, uint32_t addr, uint32_t* v) {
    if ((addr & 3) || !ram_ptr(emu, addr, 4)) return false;
    *v = emu_read32(emu, addr);
    return true;
}

/* 0x0802AB52 op 0x12 and 0x0802AB7A op 0x13: the integer part of the player's Z,
 * word +0x2C of the object at gs+0x28, against the s16 at +1 */
static int ms_if_player_z(Emu* emu, EmuCpu* c, void* user, u32 (*op)(const u8*, s32, u32*)) {
    Ms m;
    uint32_t obj, z;
    if (!ms_begin(&m, emu, c, user)) return -1;
    if (!ms_word(emu, emu_read32(emu, c->r[10] + 0x40) + 0x28, &obj) || !ms_word(emu, obj + 0x2C, &z)) return -1;
    u32 next = 0;
    bool taken;
    op(m.code, (s32) z, &next);
    if (!ms_taken(&m, next, 7, 3, &taken)) return -1;
    ms_push(&m);
    ms_read(&m, 14, 1, 2, true);
    c->r[0] = (uint32_t) ((int32_t) z >> 16);
    return ms_branch(&m, taken, 24, 3, 7, 0);
}
static int hle_ms_if_z_eq(Emu* e, EmuCpu* c, void* u) { return ms_if_player_z(e, c, u, RomMsOp12_JumpIfPlayerZEq); }
static int hle_ms_if_z_ne(Emu* e, EmuCpu* c, void* u) { return ms_if_player_z(e, c, u, RomMsOp13_JumpIfPlayerZNe); }

/* 0x0802ABA2 op 0x14 and 0x0802ABC6 op 0x15: the word at gs+0x58 against the u16 at +1 */
static int ms_if_gs58(Emu* emu, EmuCpu* c, void* user, u32 (*op)(const u8*, u32, u32*)) {
    Ms m;
    uint32_t v;
    if (!ms_begin(&m, emu, c, user)) return -1;
    if (!ms_word(emu, emu_read32(emu, c->r[10] + 0x40) + 0x58, &v)) return -1;
    u32 next = 0;
    bool taken;
    op(m.code, v, &next);
    if (!ms_taken(&m, next, 7, 3, &taken)) return -1;
    ms_push(&m);
    ms_read(&m, 10, 1, 2, false);
    c->r[0] = v;
    return ms_branch(&m, taken, 20, 3, 7, 0);
}
static int hle_ms_if_gs58_eq(Emu* e, EmuCpu* c, void* u) { return ms_if_gs58(e, c, u, RomMsOp14_JumpIfGs58Eq); }
static int hle_ms_if_gs58_ne(Emu* e, EmuCpu* c, void* u) { return ms_if_gs58(e, c, u, RomMsOp15_JumpIfGs58Ne); }

/* 0x0802AC98 op 0x1B: the bytes at +1, +2 to gs+0x12, +0x13; r1 = gs */
static int hle_ms_set_gs12(Emu* emu, EmuCpu* c, void* user) {
    Ms m;
    if (!ms_begin(&m, emu, c, user)) return -1;
    uint32_t gs = emu_read32(emu, c->r[10] + 0x40);
    uint8_t* p = ram_ptr(emu, gs, 0x14);
    if (!p || (gs + 0x14 > m.pc && gs + 0x12 < m.pc + 3)) return -1;  /* writes its own operands */
    ms_push(&m);
    u32 next = m.pc;
    RomMsOp1B_SetGs12_13(m.code, p, &next);
    ms_read(&m, 8, 1, 1, false);
    ms_read(&m, 16, 2, 1, false);
    c->r[1] = gs;
    return ms_end(&m, next, HLE_CYCLES_MS_MEM);
}

/* 0x0802ACB4 op 0x1C and 0x0802ACD6 op 0x1D */
static int ms_change_flag(Emu* emu, EmuCpu* c, void* user,
                          u32 (*op)(const u8*, u8*, u32, u32, u32*)) {
    Ms m;
    uint32_t id, base;
    if (!ms_begin(&m, emu, c, user) || !ms_flag_id(&m, &id, &base)) return -1;
    ms_push(&m);
    u32 next = m.pc;
    op(m.code, ms_ewram(emu), c->r[5], base, &next);
    ms_flag_args(&m, id);
    ms_flag_regs(&m, base, id);
    return ms_end(&m, next, HLE_CYCLES_MS_FLAG);
}
static int hle_ms_set_flag(Emu* e, EmuCpu* c, void* u) { return ms_change_flag(e, c, u, RomGbaMsOp1C_SetFlag); }
static int hle_ms_clear_flag(Emu* e, EmuCpu* c, void* u) { return ms_change_flag(e, c, u, RomGbaMsOp1D_ClearFlag); }

/* 0x0802ACF8 op 0x1E and 0x0802AD16 op 0x1F: count at +1, first flag at +2 */
static int ms_change_range(Emu* emu, EmuCpu* c, void* user, u32 (*op)(const u8*, struct RomEventFlags*, u32*)) {
    Ms m;
    uint32_t base;
    if (!ms_begin(&m, emu, c, user)) return -1;
    uint32_t count = m.code[1], first = RomMapScriptReadU16(m.code, 2);
    struct RomEventFlags* ef = ms_flags(emu, c->r[10], first, count, &base);
    if (!ef) return -1;
    ms_push(&m);
    u32 next = m.pc;
    op(m.code, ef, &next);
    ms_read(&m, 4, 1, 1, false);
    ms_read(&m, 12, 2, 2, false);
    const uint32_t pushed[3] = { c->r[4], c->r[5], ms_bl(&m, 20) };
    push_words(emu, m.sp, pushed, 3);
    ms_flag_regs(&m, base, first + count - 1);
    c->r[2] = 0;
    return ms_end(&m, next, HLE_CYCLES_MS_FLAG + HLE_CYCLES_RANGE_BIT * (int) count);
}
static int hle_ms_set_range(Emu* e, EmuCpu* c, void* u) { return ms_change_range(e, c, u, RomMsOp1E_SetFlagRange); }
static int hle_ms_clear_range(Emu* e, EmuCpu* c, void* u) { return ms_change_range(e, c, u, RomMsOp1F_ClearFlagRange); }

/* 0x0802AD34 op 0x20 and 0x0802AD54 op 0x21: the s16 flag list at the address
 * at +1, up to the first negative one. The C walks a copy of the list. Declines
 * an odd address, more than MS_LIST_MAX flags, a flag past the flag bytes and a
 * list inside them. r4 = the terminator's address, r1 = 0, r3 = the last flag's byte. */
static int ms_flag_list(Emu* emu, EmuCpu* c, void* user,
                        u32 (*op)(const u8*, const struct RomMapScriptMemView*, u32*)) {
    Ms m;
    uint32_t base;
    if (!ms_begin(&m, emu, c, user)) return -1;
    uint32_t list = RomMapScriptReadU32(m.code, 1), n = 0, last = 0;
    uint8_t copy[2 * (MS_LIST_MAX + 1)], code[16];
    struct RomEventFlags* ef = ms_flags(emu, c->r[10], 0, 1, &base);
    if (!ef || (list & 1)) return -1;
    for (;;) {
        if (n > MS_LIST_MAX || !read_src(emu, list + 2 * n, 2, copy + 2 * n, 2)) return -1;
        uint32_t v = (uint32_t) copy[2 * n] | (uint32_t) copy[2 * n + 1] << 8;
        if (v & 0x8000u) break;
        if (v >= MS_FLAG_IDS || n == MS_LIST_MAX) return -1;
        last = v, ++n;
    }
    uint32_t end = list + 2 * n + 2;
    if ((end > base && list < base + MS_FLAG_BYTES) || (end > c->r[13] - 64u && list < c->r[13])) return -1;
    memcpy(code, m.code, sizeof code);
    code[1] = 0, code[2] = 0, code[3] = 0, code[4] = 0x02;  /* 0x02000000 = copy */
    struct RomMapScriptMemView mem = { 0 };
    mem.ewram = copy;
    mem.eventFlags = ef;
    ms_push(&m);
    u32 next = m.pc;
    op(code, &mem, &next);
    ms_read(&m, 4, 1, 4, false);
    c->r[1] = 0;
    c->r[4] = list + 2 * n;
    if (n) {
        ms_bl(&m, 18);
        c->r[3] = base + (last >> 3);
    }
    return ms_end(&m, next, HLE_CYCLES_MS_LIST_BASE + HLE_CYCLES_MS_LIST_ITEM * (int) n);
}
static int hle_ms_set_list(Emu* e, EmuCpu* c, void* u) { return ms_flag_list(e, c, u, RomMsOp20_SetFlagList); }
static int hle_ms_clear_list(Emu* e, EmuCpu* c, void* u) { return ms_flag_list(e, c, u, RomMsOp21_ClearFlagList); }

/* 0x0802ADAA/ADC2/ADDA ops 0x24..0x26: store the value at +5 to the address at
 * +1; strh/str align it, in the asm and the C (relax2). Declines a target outside
 * RAM (check mode can undo only RAM) or on the dead stack. */
static int ms_write_mem(Emu* emu, EmuCpu* c, void* user, uint32_t w,
                        u32 (*op)(const u8*, const struct RomMapScriptMemView*, u32*)) {
    Ms m;
    if (!ms_begin(&m, emu, c, user)) return -1;
    uint32_t addr = RomMapScriptReadU32(m.code, 1) & ~(w - 1);
    if (!ram_ptr(emu, addr, w)) return -1;
    if (addr + w > c->r[13] - 64u && addr < c->r[13]) return -1;
    size_t size;
    struct RomMapScriptMemView mem = { 0 };
    mem.ewram = emu_mem_ptr(emu, EMU_MEM_EWRAM, &size);
    mem.iwram = emu_mem_ptr(emu, EMU_MEM_IWRAM, &size);
    ms_push(&m);
    u32 next = m.pc;
    op(m.code, &mem, &next);
    ms_read(&m, 4, 1, 4, false);
    ms_read(&m, 12, 5, w, false);
    return ms_end(&m, next, HLE_CYCLES_MS_MEM);
}
static int hle_ms_write_u8(Emu* e, EmuCpu* c, void* u) { return ms_write_mem(e, c, u, 1, RomMsOp24_WriteMemU8); }
static int hle_ms_write_u16(Emu* e, EmuCpu* c, void* u) { return ms_write_mem(e, c, u, 2, RomMsOp25_WriteMemU16); }
static int hle_ms_write_u32(Emu* e, EmuCpu* c, void* u) { return ms_write_mem(e, c, u, 4, RomMsOp26_WriteMemU32); }

/* 0x0802ADF2 op 0x27 (game state) and 0x0802AE0E op 0x28 (progress): byte at +2 to base[+1] */
static int ms_write_field(Emu* emu, EmuCpu* c, void* user, uint32_t tk_off, u32 (*op)(const u8*, u8*, u32*)) {
    Ms m;
    if (!ms_begin(&m, emu, c, user)) return -1;
    uint32_t base = emu_read32(emu, c->r[10] + tk_off), off = m.code[1];
    uint8_t* p = ram_ptr(emu, base, off + 1);
    if (!p || (base + off >= m.pc && base + off < m.pc + 3)) return -1;  /* writes its own operands */
    ms_push(&m);
    u32 next = m.pc;
    op(m.code, p, &next);
    ms_read(&m, 8, 1, 1, false);
    ms_read(&m, 16, 2, 1, false);
    return ms_end(&m, next, HLE_CYCLES_MS_MEM);
}
static int hle_ms_write_gs(Emu* e, EmuCpu* c, void* u) { return ms_write_field(e, c, u, 0x40, RomMsOp27_WriteGsU8); }
static int hle_ms_write_progress(Emu* e, EmuCpu* c, void* u) {
    return ms_write_field(e, c, u, 0x44, RomMsOp28_WriteProgressU8);
}

/* 0x0802AEA2 op 0x36: VM+0x10 = 0 (mode byte 1) or the u32 at +2 */
static int hle_ms_set_secondary(Emu* emu, EmuCpu* c, void* user) {
    Ms m;
    if (!ms_begin(&m, emu, c, user)) return -1;
    uint32_t r5 = c->r[5];
    uint8_t* vm = ram_ptr(emu, r5, MS_VM_SIZE);
    if (!vm || (r5 & 3) || (r5 + MS_VM_SIZE > c->r[13] - 64u && r5 < c->r[13])) return -1;
    if (r5 + 0x14 > m.pc && r5 + 0x10 < m.pc + 6) return -1;  /* writes its own operands */
    ms_push(&m);
    u32 next = m.pc;
    RomMsOp36_SetSecondaryScript(m.code, (struct RomMapScriptVmRam*) (void*) vm, &next);
    ms_read(&m, 4, 1, 1, false);
    if (m.code[1] == 1) c->r[0] = 0;
    else ms_read(&m, 14, 2, 4, false);
    return ms_end(&m, next, HLE_CYCLES_MS_MEM);
}

const HleDef hle_defs_map_script[] = {
    { "MsReadU8", 0x0802AF80u, 4, 0x19BFB580u, hle_ms_read_u8, { 0x0802AF86u }, false, true },
    { "MsReadS8", 0x0802AF88u, 4, 0x19BFB580u, hle_ms_read_s8, { 0x0802AF92u }, false, false },
    { "MsReadU16", 0x0802AF94u, 4, 0x19BFB580u, hle_ms_read_u16, { 0x0802AFA0u }, false, true },
    { "MsReadS16", 0x0802AFA2u, 4, 0x19BFB580u, hle_ms_read_s16, { 0x0802AFB2u }, false, false },
    { "MsReadU32", 0x0802AFB4u, 4, 0x19BFB580u, hle_ms_read_u32, { 0x0802AFCCu }, false, true },
    { "SetEventFlagRange", 0x080250BAu, 4, 0x4654B530u, hle_set_flag_range, { 0x080250DEu }, false, true },
    { "ClearEventFlagRange", 0x080250E4u, 4, 0x4654B530u, hle_clear_flag_range, { 0x08025108u }, false, false },
    { "TestEventFlagRangeAll", 0x08025138u, 4, 0x1C17B5F0u, hle_test_flag_range, { 0x0802516Cu }, false, false },
    { "MsOp00_End", 0x0802A8D0u, 4, 0x46F72000u, hle_ms_end_op, { 0x0802A8D2u }, false, true },
    { "MsOp01_Jump", 0x0802A8D4u, 4, 0x2601B500u, hle_ms_jump, { 0x0802A8E0u }, false, false },
    { "MsOp02_IfProgressInRange", 0x0802A8E2u, 4, 0x4650B500u, hle_ms_progress_range,
      { 0x0802A90Au, 0x0802A910u }, false, true },
    { "MsOp03_IfFlagSet", 0x0802A912u, 4, 0x2601B500u, hle_ms_if_flag_set, { 0x0802A93Au, 0x0802A940u }, false, true },
    { "MsOp04_IfFlagRangeSet", 0x0802A942u, 4, 0x2601B500u, hle_ms_if_range_set,
      { 0x0802A966u, 0x0802A96Cu }, false, false },
    { "MsOp05_IfFlagClear", 0x0802A96Eu, 4, 0x2601B500u, hle_ms_if_flag_clear,
      { 0x0802A996u, 0x0802A99Cu }, false, false },
    { "MsOp06_IfFlagRangeNotSet", 0x0802A99Eu, 4, 0x2601B500u, hle_ms_if_range_not,
      { 0x0802A9C2u, 0x0802A9C8u }, false, false },
    { "MsOp07_IfMemEq", 0x0802A9CAu, 4, 0x2602B500u, hle_ms_if_mem_eq, { 0x0802AA1Cu, 0x0802AA22u }, false, false },
    { "MsOp0E_IfBattleResultEq", 0x0802AB0Au, 4, 0x4650B500u, hle_ms_if_result_eq,
      { 0x0802AB26u, 0x0802AB2Cu }, false, false },
    { "MsOp0F_IfBattleResultNe", 0x0802AB2Eu, 4, 0x4650B500u, hle_ms_if_result_ne,
      { 0x0802AB4Au, 0x0802AB50u }, false, false },
    { "MsOp12_IfPlayerZEq", 0x0802AB52u, 4, 0x4650B500u, hle_ms_if_z_eq, { 0x0802AB72u, 0x0802AB78u }, false, false },
    { "MsOp13_IfPlayerZNe", 0x0802AB7Au, 4, 0x4650B500u, hle_ms_if_z_ne, { 0x0802AB9Au, 0x0802ABA0u }, false, false },
    { "MsOp14_IfGs58Eq", 0x0802ABA2u, 4, 0x4650B500u, hle_ms_if_gs58_eq, { 0x0802ABBEu, 0x0802ABC4u }, false, false },
    { "MsOp15_IfGs58Ne", 0x0802ABC6u, 4, 0x4650B500u, hle_ms_if_gs58_ne, { 0x0802ABE2u, 0x0802ABE8u }, false, false },
    { "MsOp16_IfPlaythroughInRange", 0x0802ABEAu, 4, 0x4650B500u, hle_ms_playthrough_range,
      { 0x0802AC12u, 0x0802AC18u }, false, false },
    { "MsOp1B_SetGs12_13", 0x0802AC98u, 4, 0x4651B500u, hle_ms_set_gs12, { 0x0802ACB2u }, false, false },
    { "MsOp1C_SetFlag", 0x0802ACB4u, 4, 0x2601B500u, hle_ms_set_flag, { 0x0802ACD4u }, false, false },
    { "MsOp1D_ClearFlag", 0x0802ACD6u, 4, 0x2601B500u, hle_ms_clear_flag, { 0x0802ACF6u }, false, false },
    { "MsOp1E_SetFlagRange", 0x0802ACF8u, 4, 0x2601B500u, hle_ms_set_range, { 0x0802AD14u }, false, false },
    { "MsOp1F_ClearFlagRange", 0x0802AD16u, 4, 0x2601B500u, hle_ms_clear_range, { 0x0802AD32u }, false, false },
    { "MsOp20_SetFlagList", 0x0802AD34u, 4, 0x2601B500u, hle_ms_set_list, { 0x0802AD52u }, false, false },
    { "MsOp21_ClearFlagList", 0x0802AD54u, 4, 0x2601B500u, hle_ms_clear_list, { 0x0802AD72u }, false, false },
    { "MsOp24_WriteMemU8", 0x0802ADAAu, 4, 0x2601B500u, hle_ms_write_u8, { 0x0802ADC0u }, false, false },
    { "MsOp25_WriteMemU16", 0x0802ADC2u, 4, 0x2601B500u, hle_ms_write_u16, { 0x0802ADD8u }, false, false },
    { "MsOp26_WriteMemU32", 0x0802ADDAu, 4, 0x2601B500u, hle_ms_write_u32, { 0x0802ADF0u }, false, false },
    { "MsOp27_WriteGsU8", 0x0802ADF2u, 4, 0x4650B500u, hle_ms_write_gs, { 0x0802AE0Cu }, false, false },
    { "MsOp28_WriteProgressU8", 0x0802AE0Eu, 4, 0x4650B500u, hle_ms_write_progress, { 0x0802AE28u }, false, false },
    { "MsOp36_SetSecondaryScript", 0x0802AEA2u, 4, 0x2601B500u, hle_ms_set_secondary,
      { 0x0802AEBAu, 0x0802AEC4u }, false, false },
};
const int hle_n_map_script = (int) (sizeof hle_defs_map_script / sizeof hle_defs_map_script[0]);

/* --hle-fuzz inputs, all in 0x02022C00..0x02022FFF, plus the game's own event
 * flags: a script, a VM, memory targets, a flag list, and a stand-in toolkit
 * (sl) with its game state and progress structs, so no real pointer is changed.
 * Interrupts are off during fuzz calls. */
#define F_SCRIPT   0x02022C00u  /* 0x40 */
#define F_VM       0x02022C40u  /* 0x34 */
#define F_MEM      0x02022C80u  /* 0x20 */
#define F_LIST     0x02022CA0u  /* 0x60 */
#define F_GS       0x02022D00u  /* 0x100 */
#define F_TK       0x02022E00u  /* +0x40, +0x44, +0x48 */
#define F_OBJ      0x02022E80u  /* +0x2C */
#define F_PROGRESS 0x02022F00u  /* 0x100 */

static void put(Emu* emu, uint32_t a, uint32_t v, int n) {
    for (int i = 0; i < n; ++i) emu_write8(emu, a + (uint32_t) i, (uint8_t) (v >> (8 * i)));
}

/* a flag id: small mostly (the story flags), sometimes past the flag bytes */
/* mostly the story flags; one in four past the flag bytes (accepted since cprep4) */
static uint32_t fuzz_flag(void) { return frand() % 4 ? (frand() % 4 ? frand() % 0x400u : frand() % MS_FLAG_IDS) : MS_FLAG_IDS + frand() % 0x2000u; }

/* sets the flags of [first, first + count) in the game's flag bytes, mostly all */
static void fuzz_flag_bytes(Emu* emu, uint32_t sl, uint32_t first, uint32_t count) {
    uint32_t base = emu_read32(emu, sl + 0x48), lo = first >> 3, hi = (first + count) >> 3, m = frand() % 3;
    for (uint32_t i = lo; i <= hi && i < MS_FLAG_BYTES; ++i)
        emu_write8(emu, base + i, (uint8_t) (m == 0 ? 0xFF : m == 1 ? frand() : 0));
}

void hle_fuzz_map_script(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    for (uint32_t i = 0; i < 0x80; i += 4) emu_write32(emu, F_SCRIPT + i, frand());  /* script and VM */
    for (uint32_t i = 0; i < 0x20; i += 4) emu_write32(emu, F_MEM + i, frand());
    if (strstr(n, "FlagRange") && strstr(n, "EventFlag")) {  /* the helpers: real sl */
        /* one in four: a count of 0 or negative (one pass, cprep4) or a long range */
        uint32_t first = fuzz_flag(), count = frand() % 4 ? 1 + frand() % 40 : frand() % 3 == 0 ? 0 : frand() % 2 ? 0u - (1u + frand() % 8u) : fsmall(0x300);
        c->r[0] = first, c->r[2] = count;
        if (first < MS_FLAG_IDS) fuzz_flag_bytes(emu, sl, first, count < 0x100 ? count : 8);
        return;
    }
    if (!strncmp(n, "MsRead", 6)) {
        c->r[7] = frand() % 4 ? F_SCRIPT + frand() % 16 : 0x08000000u + frand() % 0x700000u;
        c->r[6] = frand() % 32;
        if (frand() % 8 == 0) c->r[7] = F_SCRIPT + 40, c->r[6] = 0u - frand() % 32;  /* carry and overflow paths */
        return;
    }
    c->r[10] = F_TK;
    emu_write32(emu, F_TK + 0x40, F_GS);
    emu_write32(emu, F_TK + 0x44, F_PROGRESS);
    emu_write32(emu, F_TK + 0x48, emu_read32(emu, sl + 0x48));
    for (uint32_t i = 0; i < 0x100; i += 4) emu_write32(emu, F_GS + i, frand()), emu_write32(emu, F_PROGRESS + i, frand());
    emu_write32(emu, F_GS + 0x28, F_OBJ);
    uint32_t pc = F_SCRIPT + frand() % 8;
    c->r[5] = F_VM;
    c->r[7] = pc;
    bool match = frand() % 2;
    if (strstr(n, "Op02") || strstr(n, "Op16")) {
        uint32_t v = frand() % 16, lo = frand() % 16, hi = match ? lo + frand() % 16 : frand() % 16;
        emu_write8(emu, strstr(n, "Op02") ? F_GS + 6 : F_PROGRESS + 0x0D, (uint8_t) v);
        put(emu, pc + 1, lo | hi << 8, 2);
    } else if (strstr(n, "Op03") || strstr(n, "Op05") || strstr(n, "Op1C") || strstr(n, "Op1D")) {
        uint32_t id = fuzz_flag(), reg = match ? 0xFF : frand() % 4 ? 2 * (frand() % 25) : frand() % 0x40;  /* past the VM, odd */
        put(emu, pc + 1, reg, 1);
        if (reg == 0xFF) put(emu, pc + 2, id, 2);
        else put(emu, F_VM + reg, id, 2);
        if (id < MS_FLAG_IDS) fuzz_flag_bytes(emu, sl, id, 1);
    } else if (strstr(n, "Op04") || strstr(n, "Op06") || strstr(n, "Op1E") || strstr(n, "Op1F")) {
        uint32_t id = fuzz_flag() & 0xFFFF, count = frand() % 8 ? 1 + frand() % 40 : frand() % 256;
        put(emu, pc + 1, count, 1);
        put(emu, pc + 2, id, 2);
        if (id < MS_FLAG_IDS) fuzz_flag_bytes(emu, sl, id, count);
    } else if (strstr(n, "Op07")) {
        uint32_t mode = frand() % 4, w = mode == 1 ? 2 : mode == 2 ? 4 : 1;
        uint32_t addr = frand() % 4 ? F_MEM + (frand() % 0x18 & ~(w - 1)) : 0x08000000u + (frand() % 0x1000 & ~(w - 1));
        if (frand() % 6 == 0) addr = F_MEM + 1 + (frand() % 3) + 4 * (frand() % 4);  /* unaligned */
        if (frand() % 12 == 0) {
            static const uint32_t far[] = { 0x04000004u, 0x05000000u, 0x06000000u, 0x07000000u };  /* IO: declined */
            addr = far[frand() % 4] + (frand() % 0x10);
        }
        put(emu, pc + 1, mode, 1);
        put(emu, pc + 2, addr, 4);
        if (match)
            for (uint32_t i = 0; i < w; ++i) emu_write8(emu, pc + 0x0A + i, (uint8_t) emu_read8(emu, addr + i));
    } else if (strstr(n, "Op0E") || strstr(n, "Op0F")) {
        uint32_t v = frand() & 0xFF;
        emu_write8(emu, F_GS + 0x0E, (uint8_t) v);
        if (match) put(emu, pc + 1, v, 1);
    } else if (strstr(n, "Op12") || strstr(n, "Op13")) {
        uint32_t z = frand() % 2 ? frand() : fsmall(0x200) << 16 | (frand() & 0xFFFF);
        emu_write32(emu, F_OBJ + 0x2C, z);
        if (match) put(emu, pc + 1, z >> 16, 2);
    } else if (strstr(n, "Op14") || strstr(n, "Op15")) {
        uint32_t v = frand() % 2 ? frand() & 0xFFFF : frand();
        emu_write32(emu, F_GS + 0x58, v);
        if (match) put(emu, pc + 1, v, 2);
    } else if (strstr(n, "Op20") || strstr(n, "Op21")) {
        uint32_t len = frand() % 16 ? frand() % 8 : frand() % 40, list = F_LIST;
        for (uint32_t i = 0; i < len && i < 40; ++i) put(emu, list + 2 * i, frand() % 32 ? frand() % 0x400 : fuzz_flag() & 0x7FFF, 2);
        put(emu, list + 2 * len, 0x8000u | frand(), 2);
        put(emu, pc + 1, list + (frand() % 16 == 0), 4);
        fuzz_flag_bytes(emu, sl, 0, 0x400);
    } else if (strstr(n, "Op24") || strstr(n, "Op25") || strstr(n, "Op26")) {
        uint32_t w = strstr(n, "Op25") ? 2 : strstr(n, "Op26") ? 4 : 1;
        uint32_t addr = F_MEM + (frand() % 0x18 & ~(w - 1));
        if (frand() % 4 == 0) addr += 1 + frand() % 3;  /* unaligned: strh/str align it */
        put(emu, pc + 1, addr, 4);
    } else if (strstr(n, "Op36")) {
        if (match) put(emu, pc + 1, 1, 1);
    }
}
