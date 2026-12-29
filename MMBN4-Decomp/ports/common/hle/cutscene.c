/* HLE hooks: cutscene VM lifecycle 0x0802BD10..0x0802BDA2, opcodes 0x00..0x1B
 * that have C (0x0802C3C8..0x0802C5EC) and the wait bit helpers 0x0802D064..0x0802D084
 * (C-4 batch 2d); opcodes 1E, 1F, 22, 23 and 55 (N15 part 10, C in
 * core_map_script_vm_rom.c). C: decomp/src/modern/core_cutscene_vm_rom.c. One area of the hook
 * table, joined in registry.c; the shared helpers and the HleDef row format are in
 * hle_util.h.
 *
 * Addresses are Red Sun's; Blue Moon's are 4 bytes later. The idle script and the
 * init block that Start, End and op 0x12 store follow the running ROM (the C takes
 * isBlueMoon). Return addresses left in lr and on the stack are taken from the
 * hooked address (c->r[15] on entry).
 *
 * Not hooked: the frame stepper 0x0802CFF2. Its C runs 32 of the 103 opcodes and
 * takes the sub-VM 0x0802BE0C as a callback a wrapper cannot provide.
 *
 * Every wrapper checks all its inputs before it writes anything: a declined
 * call runs the asm from an untouched state. */
#include "hle_util.h"

/* Cycles per call: --hle probe medians where a corpus run reaches the function
 * (FinishIfEnded, IsActive, End, EndAndClearProgress); the others are estimated
 * from the instruction counts and the reader charges in map_script.c. */
#define HLE_CYCLES_CS_START       520  /* with ZeroFillByWord(0x84) = 440 */
#define HLE_CYCLES_CS_END_CLEAR   52
#define HLE_CYCLES_CS_END         39
#define HLE_CYCLES_CS_FINISH      18
#define HLE_CYCLES_CS_IS_ACTIVE   10
#define HLE_CYCLES_CS_WAIT_BIT    24
#define HLE_CYCLES_CS_OP_END      65  /* push, bl, the leaf, movs, pop */
#define HLE_CYCLES_CS_WAIT_POLL   80  /* a frame countdown that goes on */
#define HLE_CYCLES_CS_WAIT_SETUP  90  /* on top: the first call of a countdown */
#define HLE_CYCLES_CS_WAIT_DONE   50  /* on top: the last one */
#define HLE_CYCLES_CS_COND        20  /* op 08 */
#define HLE_CYCLES_CS_COND_READS  75  /* ops 09, 0A */
#define HLE_CYCLES_CS_FLAG        90  /* ops 0D, 0E */
#define HLE_CYCLES_CS_YIELD       2
#define HLE_CYCLES_CS_SPAWN       200
#define HLE_CYCLES_CS_KILL        55
#define HLE_CYCLES_CS_SKIP_SET    90
#define HLE_CYCLES_CS_JUMP        170
#define HLE_CYCLES_CS_TK_JUMP     130  /* ops 1E, 1F, 22, 23 */
#define HLE_CYCLES_CS_SWAP_SAVE   90   /* op 55, code[1] == 0 */
#define HLE_CYCLES_CS_SWAP_LOAD   60

#define CS_VM_SIZE    0x84u
#define CS_FLAG_BYTES 0x3E0u
#define CS_FLAG_IDS   (CS_FLAG_BYTES * 8u)  /* the C ignores ids past this; the asm reads them */
#define CS_ROM_BASE   0x08000000u
#define CS_ROM_SIZE   0x00800000u
#define CS_DEAD       0xC0u  /* the stack below sp that a call or its BIOS SWI may write */

static u8 cs_is_bm(const Emu* emu) {
    char code[16];
    emu_game_code(emu, code);
    return !strcmp(code, "AGB-B4BE");
}

static bool cs_overlap(uint32_t a, uint32_t alen, uint32_t b, uint32_t blen) {
    return a < b + blen && b < a + alen;
}

/* The VM at addr, if its first len bytes are aligned RAM clear of the dead stack. */
static struct RomCutsceneVmRam* cs_vm(Emu* emu, const EmuCpu* c, uint32_t addr, uint32_t len) {
    if ((addr & 3) || cs_overlap(addr, len, c->r[13] - CS_DEAD, CS_DEAD)) return NULL;
    return (struct RomCutsceneVmRam*) (void*) ram_ptr(emu, addr, len);
}

/* The VM at [sl+0x10] (also kept clear of the toolkit the wrappers read). */
static struct RomCutsceneVmRam* cs_tk_vm(Emu* emu, const EmuCpu* c, uint32_t len, uint32_t* addr) {
    uint32_t sl = c->r[10];
    if ((sl & 3) || !ram_ptr(emu, sl, 0x4C)) return NULL;
    *addr = emu_read32(emu, sl + 0x10);
    if (cs_overlap(*addr, len, sl, 0x4C)) return NULL;
    return cs_vm(emu, c, *addr, len);
}

/* ---- lifecycle ---- */

/* 0x0802BD10 BN4_START_CUTSCENE(r0 = script, r1 = arg): push {r5, lr}; push {r0, r1};
 * ZeroFillByWord(vm, 0x84); pop {r0, r1}; stores; pop {r5, pc}. lr is left as the
 * zero fill's own bl left it (0x0800094F, code_00 is not shifted). */
static int hle_cs_start(Emu* emu, EmuCpu* c, void* user) {
    uint32_t addr, entry = c->r[15], sp = c->r[13];
    struct RomCutsceneVmRam* vm = cs_tk_vm(emu, c, CS_VM_SIZE, &addr);
    if (!vm) return -1;
    u8 bm = cs_is_bm(emu);
    /* the zero fill's frame (zero word, r0-r3, lr), then push {r0, r1} and push {r5, lr} */
    const uint32_t w[10] = { 0, addr, CS_VM_SIZE, c->r[2], c->r[3], entry + 0x11u,
                             c->r[0], c->r[1], c->r[5], c->r[14] };
    push_words(emu, sp, w, 10);
    RomCutsceneStart(vm, c->r[0], c->r[1], bm);
    if (MUTATE(user)) vm->raw[4] ^= 1;
    c->r[0] = 0x0802BD44u + (bm ? 4u : 0u);
    c->r[14] = 0x0800094Fu;
    c->cpsr = set_cv(nz(c->cpsr, 0), 0, 0);
    c->r[15] = w[9];
    return HLE_CYCLES_CS_START;
}

/* 0x0802BD74 and, with progress, 0x0802BD54: r0 = 0, r1 = the last pointer read */
static int hle_cs_end(Emu* emu, EmuCpu* c, void* user) {
    uint32_t addr;
    struct RomCutsceneVmRam* vm = cs_tk_vm(emu, c, 0x3C, &addr);
    if (!vm) return -1;
    RomCutsceneEnd(vm, cs_is_bm(emu));
    if (MUTATE(user)) vm->raw[0x1C] ^= 2;
    c->r[0] = 0;
    c->r[1] = addr;
    c->cpsr = nz(c->cpsr, 0);
    c->r[15] = c->r[14];
    return HLE_CYCLES_CS_END;
}

/* The progress struct at [sl+0x44] for the strh pair at +0x26/+0x28. */
static uint8_t* cs_progress(Emu* emu, const EmuCpu* c, uint32_t* addr) {
    *addr = emu_read32(emu, c->r[10] + 0x44);
    if ((*addr & 1) || cs_overlap(*addr + 0x26, 4, c->r[13] - CS_DEAD, CS_DEAD)) return NULL;
    return ram_ptr(emu, *addr, 0x2A);
}

static int hle_cs_end_clear(Emu* emu, EmuCpu* c, void* user) {
    uint32_t addr, pa;
    struct RomCutsceneVmRam* vm = cs_tk_vm(emu, c, 0x3C, &addr);
    if (!vm) return -1;
    uint8_t* progress = cs_progress(emu, c, &pa);
    if (!progress) return -1;
    RomCutsceneEndAndClearProgress(vm, progress, cs_is_bm(emu));
    if (MUTATE(user)) progress[0x26] ^= 1;
    c->r[0] = 0;
    c->r[1] = pa;
    c->cpsr = nz(c->cpsr, 0);
    c->r[15] = c->r[14];
    return HLE_CYCLES_CS_END_CLEAR;
}

/* 0x0802BD90: cmp [vm+0x1C], #1; r0 = 0 and two stores, or the word */
static int hle_cs_finish(Emu* emu, EmuCpu* c, void* user) {
    uint32_t addr;
    struct RomCutsceneVmRam* vm = cs_tk_vm(emu, c, 0x44, &addr);
    if (!vm) return -1;
    uint32_t v = emu_read32(emu, addr + 0x1C);
    RomCutsceneFinishIfEnded(vm);
    c->cpsr = flags_cmp(c->cpsr, v, 1);
    if (v == 1) c->cpsr = nz(c->cpsr, 0), v = 0;
    c->r[0] = MUTATE(user) ? v ^ 1 : v;
    c->r[1] = addr;
    c->r[15] = c->r[14];
    return HLE_CYCLES_CS_FINISH;
}

/* 0x0802BDA2: r0 = [vm+0x1C]; tst r0, r0 */
static int hle_cs_is_active(Emu* emu, EmuCpu* c, void* user) {
    uint32_t addr;
    struct RomCutsceneVmRam* vm = cs_tk_vm(emu, c, 0x20, &addr);
    if (!vm) return -1;
    uint32_t v = RomCutsceneIsActive(vm);
    if (MUTATE(user)) v ^= 1;
    c->r[0] = v;
    c->cpsr = nz(c->cpsr, v);
    c->r[15] = c->r[14];
    return HLE_CYCLES_CS_IS_ACTIVE;
}

/* ---- wait bits: push {r1}; 1 << r0; orrs/bics/tst with [r5+0x2C]; pop {r1} ----
 * The shift takes r0's low byte: 32 or more gives a zero mask (C = 1 only at 32);
 * a shift of 0 keeps C. */

enum { CS_BIT_SET, CS_BIT_CLEAR, CS_BIT_TEST };

/* The registers, flags and stack word of one call, the C applied to vm. */
static void cs_wait_bit(Emu* emu, EmuCpu* c, struct RomCutsceneVmRam* vm, uint32_t sp, uint32_t r0, int what) {
    uint32_t s = r0 & 0xFFu, mask = s < 32 ? 1u << s : 0;
    push_words(emu, sp, &c->r[1], 1);
    if (what == CS_BIT_SET) RomCutsceneSetWaitBit(vm, s);
    else if (what == CS_BIT_CLEAR) RomCutsceneClearWaitBit(vm, s);
    uint32_t word;
    memcpy(&word, vm->raw + 0x2C, 4);
    c->r[0] = word;
    uint32_t res = word;
    if (what == CS_BIT_TEST) res = RomCutsceneTestWaitBit(vm, s) ? word & mask : 0;
    if (s) c->cpsr = set_cv(c->cpsr, s == 32, !!(c->cpsr & EMU_CPSR_V));
    c->cpsr = nz(c->cpsr, res);
}

static int hle_cs_bit(Emu* emu, EmuCpu* c, void* user, int what) {
    struct RomCutsceneVmRam* vm = cs_vm(emu, c, c->r[5], 0x30);
    if (!vm) return -1;
    cs_wait_bit(emu, c, vm, c->r[13], c->r[0], what);
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[15] = c->r[14];
    return HLE_CYCLES_CS_WAIT_BIT;
}
static int hle_cs_set_bit(Emu* e, EmuCpu* c, void* u) { return hle_cs_bit(e, c, u, CS_BIT_SET); }
static int hle_cs_clear_bit(Emu* e, EmuCpu* c, void* u) { return hle_cs_bit(e, c, u, CS_BIT_CLEAR); }
static int hle_cs_test_bit(Emu* e, EmuCpu* c, void* u) { return hle_cs_bit(e, c, u, CS_BIT_TEST); }

/* ---- opcodes 00, 01: push {lr}; bl End / EndAndClearProgress; movs r0, #0; pop {pc} ---- */

static int cs_op_end(Emu* emu, EmuCpu* c, void* user, bool clear) {
    uint32_t addr, pa = 0, entry = c->r[15], ret = c->r[14];
    struct RomCutsceneVmRam* vm = cs_tk_vm(emu, c, 0x3C, &addr);
    if (!vm) return -1;
    uint8_t* progress = NULL;
    if (clear && !(progress = cs_progress(emu, c, &pa))) return -1;
    push_words(emu, c->r[13], &ret, 1);
    u32 r = clear ? RomCsOp01_EndClearProgress(vm, progress, cs_is_bm(emu)) : RomCsOp00_End(vm, cs_is_bm(emu));
    c->r[0] = MUTATE(user) ? r ^ 1 : r;
    c->r[1] = clear ? pa : addr;
    c->r[14] = entry + 7u;
    c->cpsr = nz(c->cpsr, 0);
    c->r[15] = ret;
    return HLE_CYCLES_CS_OP_END;
}
static int hle_cs_op00(Emu* e, EmuCpu* c, void* u) { return cs_op_end(e, c, u, false); }
static int hle_cs_op01(Emu* e, EmuCpu* c, void* u) { return cs_op_end(e, c, u, true); }

/* ---- the other opcodes: r5 = VM, r7 = script pc; r0 = 1 (go on) or 0 (wait) ----
 * push {lr}; operands through the hooked readers (each pushes {r7, lr} below) and
 * the wait bit helpers (push {r1} in the same place). */

typedef struct {
    Emu* emu;
    EmuCpu* c;
    void* user;
    struct RomCutsceneVmRam* vm;
    uint32_t entry;  /* the hooked address */
    uint32_t sp;     /* after push {lr} */
    uint32_t ret;    /* the caller's lr */
    uint32_t pc;     /* the script pc */
    uint8_t code[8];
} Cs;

/* Reads the operands; writes nothing. Declines a script on the VM or the dead stack. */
static bool cs_begin(Cs* s, Emu* emu, EmuCpu* c, void* user) {
    s->emu = emu, s->c = c, s->user = user;
    s->entry = c->r[15], s->sp = c->r[13] - 4u, s->ret = c->r[14], s->pc = c->r[7];
    if (!(s->vm = cs_vm(emu, c, c->r[5], CS_VM_SIZE))) return false;
    if (cs_overlap(s->pc, sizeof s->code, c->r[5], CS_VM_SIZE) ||
        cs_overlap(s->pc, sizeof s->code, c->r[13] - CS_DEAD, CS_DEAD))
        return false;
    return read_src(emu, s->pc, sizeof s->code, s->code, sizeof s->code);
}

static void cs_push(Cs* s) { push_words(s->emu, s->c->r[13], &s->ret, 1); }

/* bl at entry + site: sets lr. */
static uint32_t cs_bl(Cs* s, uint32_t site) { return s->c->r[14] = s->entry + site + 5u; }

/* movs r6, #off; bl <reader of width bytes> */
static uint32_t cs_read(Cs* s, uint32_t site, uint32_t off, uint32_t width) {
    EmuCpu* c = s->c;
    const uint32_t pushed[2] = { c->r[7], cs_bl(s, site) };
    push_words(s->emu, s->sp, pushed, 2);
    uint32_t v = width == 1 ? RomMapScriptReadU8(s->code, off)
               : width == 2 ? RomMapScriptReadU16(s->code, off)
                            : RomMapScriptReadU32(s->code, off);
    c->r[6] = width > 1 ? s->code[off] : off;
    c->r[4] = v;
    return v;
}

/* bl <wait bit helper>: all that stays of the call is lr and its push {r1}; the
 * opcodes set every flag and register the helper touches again, and the C of the
 * opcode applies the bit itself. */
static void cs_bit_frame(Cs* s, uint32_t site) {
    cs_bl(s, site);
    push_words(s->emu, s->sp, &s->c->r[1], 1);
}

/* adds r7, #n (or adds r7, target, #0); movs r0, #1; pop {pc} */
static int cs_next(Cs* s, uint32_t base, uint32_t n, int cycles) {
    EmuCpu* c = s->c;
    c->r[7] = base + n;
    c->cpsr = nz(flags_add(c->cpsr, base, n), 1);
    c->r[0] = MUTATE(s->user) ? 0 : 1;
    c->r[15] = s->ret;
    return cycles;
}

/* movs r0, #0; pop {pc} */
static int cs_stay(Cs* s, int cycles) {
    EmuCpu* c = s->c;
    c->cpsr = nz(c->cpsr, 0);
    c->r[0] = MUTATE(s->user) ? 1 : 0;
    c->r[15] = s->ret;
    return cycles;
}

/* 0x0802C3DC op 02 (u8 frames, bit tid) and 0x0802C428 op 03 (u16 frames, bit tid + 4).
 * Both set the wait bit before they read the counter, and op 03's ldrh rotates on
 * an odd offset (cprep7 A3/A5, relax2). r4 keeps the full rotated word; the slot
 * keeps its low half. */
static int cs_wait_frames(Emu* emu, EmuCpu* c, void* user, bool wide) {
    Cs s;
    if (!cs_begin(&s, emu, c, user)) return -1;
    uint32_t tid = s.vm->raw[0x12];
    if (tid > 3) return -1;
    uint32_t bit = wide ? tid + 4 : tid, slot = wide ? 0x14 + 2 * tid : 0x0C + tid, reg = s.code[1];
    bool setup = !RomCutsceneTestWaitBit(s.vm, bit);
    uint32_t w = wide ? 2 : 1, al = reg & ~(w - 1);
    if (setup && reg != 0xFF && al + w > CS_VM_SIZE) return -1;
    uint32_t val = 0;  /* the count the first call loads (r4) */
    if (setup) {
        if (reg == 0xFF) val = wide ? RomMapScriptReadU16(s.code, 2) : s.code[2];
        else {
            struct RomCutsceneVmRam t = *s.vm;  /* the VM once the wait bit is set */
            RomCutsceneSetWaitBit(&t, bit);
            val = wide ? (uint32_t) t.raw[al] | (uint32_t) t.raw[al + 1] << 8 : t.raw[reg];
            if (wide && (reg & 1)) val = (val & 0xFFu) << 24 | val >> 8;  /* ldrh, odd address */
        }
    }
    uint32_t old = setup ? val & (wide ? 0xFFFFu : 0xFFu)  /* the slot, reloaded after the store */
                 : wide ? (uint32_t) s.vm->raw[slot] | (uint32_t) s.vm->raw[slot + 1] << 8
                        : s.vm->raw[slot];

    cs_push(&s);
    cs_bit_frame(&s, 6);  /* TestWaitBit */
    if (setup) {
        cs_bit_frame(&s, 16);  /* SetWaitBit */
        cs_read(&s, 22, 1, 1);
        if (reg != 0xFF) c->r[4] = val;
        else cs_read(&s, 36, 2, wide ? 2 : 1);
    }
    u32 next = 0;
    u32 done = wide ? RomCsOp03_WaitFramesU16(s.vm, s.code, &next) : RomCsOp02_WaitFramesU8(s.vm, s.code, &next);
    c->r[1] = slot;
    int cycles = HLE_CYCLES_CS_WAIT_POLL + (setup ? HLE_CYCLES_CS_WAIT_SETUP : 0);
    if (!done) {
        c->cpsr = flags_cmp(c->cpsr, old, 1);  /* subs r0, #1 */
        return cs_stay(&s, cycles);
    }
    cs_bit_frame(&s, wide ? 66 : 62);  /* ClearWaitBit */
    return cs_next(&s, s.pc, next, cycles + HLE_CYCLES_CS_WAIT_DONE);
}
static int hle_cs_op02(Emu* e, EmuCpu* c, void* u) { return cs_wait_frames(e, c, u, false); }
static int hle_cs_op03(Emu* e, EmuCpu* c, void* u) { return cs_wait_frames(e, c, u, true); }

/* 0x0802C4DE op 08: wait while the byte at vm+0x13 is set (tst keeps C and V) */
static int hle_cs_op08(Emu* emu, EmuCpu* c, void* user) {
    Cs s;
    if (!cs_begin(&s, emu, c, user)) return -1;
    cs_push(&s);
    u32 next = 0;
    if (!RomCsOp08_WaitCamBusy13(s.vm, &next)) return cs_stay(&s, HLE_CYCLES_CS_COND);
    return cs_next(&s, s.pc, next, HLE_CYCLES_CS_COND);
}

static uint8_t* cs_ewram(Emu* emu) { return ram_ptr(emu, 0x02000000u, 0x40000u); }
/* r5 + off is an EWRAM byte, off any (cprep7 A4: RomGbaCsOp09 / 1B read past the VM) */
static bool cs_reg_byte(Emu* emu, const EmuCpu* c, uint32_t off) {
    uint32_t a = c->r[5] + off;
    return cs_ewram(emu) && a >= 0x02000000u && a < 0x02040000u && !cs_overlap(a, 1, c->r[13] - CS_DEAD, CS_DEAD);
}

/* 0x0802C4F0 op 09: wait until vm[code[1]] == code[2], any offset in EWRAM */
static int hle_cs_op09(Emu* emu, EmuCpu* c, void* user) {
    Cs s;
    if (!cs_begin(&s, emu, c, user) || !cs_reg_byte(emu, c, s.code[1])) return -1;
    uint32_t v = emu_read8(emu, c->r[5] + s.code[1]);
    cs_push(&s);
    cs_read(&s, 4, 1, 1);
    cs_read(&s, 12, 2, 1);
    u32 next = 0;
    u32 done = RomGbaCsOp09_WaitRegEq(cs_ewram(emu), c->r[5], s.code, &next);
    c->r[0] = v;
    if (!done) {
        c->cpsr = flags_cmp(c->cpsr, v, s.code[2]);
        return cs_stay(&s, HLE_CYCLES_CS_COND_READS);
    }
    return cs_next(&s, s.pc, next, HLE_CYCLES_CS_COND_READS);
}

/* 0x0802C50E op 0A: wait until the thread whose pc is at vm+code[1] points at a
 * yield (0x10). The C reads the ROM and RAM (cprep7 A6, relax2). Declined: a pc
 * below RAM (1 for an ended thread 0: the CPU reads open bus in the BIOS) or past
 * it, on the dead stack, or an unaligned slot (ldr rotates, the C aligns). */
static int hle_cs_op0a(Emu* emu, EmuCpu* c, void* user) {
    static u8 rom[CS_ROM_SIZE];  /* a sparse ROM view: only the byte at the thread's pc is filled */
    Cs s;
    if (!cs_begin(&s, emu, c, user)) return -1;
    uint32_t off = s.code[1];
    if ((off & 3) || off + 4 > CS_VM_SIZE) return -1;
    uint32_t tpc = emu_read32(emu, c->r[5] + off);
    bool in_rom = tpc >= CS_ROM_BASE && tpc - CS_ROM_BASE < CS_ROM_SIZE;
    if (!in_rom && !ram_ptr(emu, tpc, 1)) return -1;
    if (!in_rom && tpc >= c->r[13] - CS_DEAD && tpc < c->r[13]) return -1;
    u8 byte = (u8) emu_read8(emu, tpc);
    size_t size;
    struct RomMapScriptMemView mem = { 0 };
    if (in_rom) rom[tpc - CS_ROM_BASE] = byte;
    mem.rom = rom;
    mem.romSize = CS_ROM_SIZE;
    mem.ewram = emu_mem_ptr(emu, EMU_MEM_EWRAM, &size);
    mem.iwram = emu_mem_ptr(emu, EMU_MEM_IWRAM, &size);
    cs_push(&s);
    cs_read(&s, 4, 1, 1);
    u32 next = 0;
    u32 done = RomCsOp0A_WaitThreadIdle(s.vm, &mem, s.code, &next, cs_is_bm(emu));
    c->r[0] = byte;
    if (!done) {
        c->cpsr = flags_cmp(c->cpsr, byte, 0x10);
        return cs_stay(&s, HLE_CYCLES_CS_COND_READS);
    }
    return cs_next(&s, s.pc, next, HLE_CYCLES_CS_COND_READS);
}

/* 0x0802C54E op 0D and 0x0802C568 op 0E: the event flag at code[1..2], through
 * TestEventFlag (0x080250A0, mov pc, lr: it leaves r1 = mask, r3 = address,
 * C = V = 0) */
static int cs_wait_flag(Emu* emu, EmuCpu* c, void* user, bool set) {
    Cs s;
    if (!cs_begin(&s, emu, c, user)) return -1;
    uint32_t id = RomMapScriptReadU16(s.code, 1);  /* any id (cprep7 A1: RomGbaCsOp0D/0E on EWRAM) */
    if ((c->r[10] & 3) || !ram_ptr(emu, c->r[10] + 0x48, 4)) return -1;
    uint32_t base = emu_read32(emu, c->r[10] + 0x48), at = base + (id >> 3);
    uint8_t* ew = cs_ewram(emu);
    if (!ew || base < 0x02000000u || at >= 0x02040000u || cs_overlap(at, 1, c->r[13] - CS_DEAD, CS_DEAD)) return -1;
    cs_push(&s);
    cs_read(&s, 4, 1, 2);
    cs_bl(&s, 10);
    u32 next = 0;
    u32 done = set ? RomGbaCsOp0D_WaitFlagSet(ew, base, s.code, &next) : RomGbaCsOp0E_WaitFlagClear(ew, base, s.code, &next);
    c->r[0] = emu_read8(emu, at);
    c->r[1] = 0x80u >> (id & 7);
    c->r[3] = base + (id >> 3);
    c->cpsr = set_cv(c->cpsr, 0, 0);
    if (!done) return cs_stay(&s, HLE_CYCLES_CS_FLAG);
    return cs_next(&s, s.pc, next, HLE_CYCLES_CS_FLAG);
}
static int hle_cs_op0d(Emu* e, EmuCpu* c, void* u) { return cs_wait_flag(e, c, u, true); }
static int hle_cs_op0e(Emu* e, EmuCpu* c, void* u) { return cs_wait_flag(e, c, u, false); }

/* 0x0802C594 op 10: movs r0, #0; mov pc, lr */
static int hle_cs_op10(Emu* emu, EmuCpu* c, void* user) {
    (void) emu;
    u32 r = RomCsOp10_Yield();
    c->cpsr = nz(c->cpsr, r);
    c->r[0] = MUTATE(user) ? r ^ 1 : r;
    c->r[15] = c->r[14];
    return HLE_CYCLES_CS_YIELD;
}

/* A thread slot operand inside the VM; str aligns it, in the asm and the C (cprep7 A8). */
static bool cs_slot(uint32_t off) { return (off & ~3u) + 4 <= CS_VM_SIZE; }

/* 0x0802C598 op 11: pc of thread slot code[1] = u32 at code[2]; clears the thread's
 * two wait bits. Below slot 0x1C the shift takes the low byte of a huge thread
 * number (slot 0x0C clears bit 0), in the asm and the C (cprep7 A7, relax2). */
static int hle_cs_op11(Emu* emu, EmuCpu* c, void* user) {
    Cs s;
    if (!cs_begin(&s, emu, c, user)) return -1;
    uint32_t off = s.code[1], tid = (off - 0x1C) >> 2;
    if (!cs_slot(off)) return -1;
    cs_push(&s);
    c->r[0] = cs_read(&s, 4, 2, 4);
    cs_read(&s, 12, 1, 1);
    u32 next = 0;
    RomCsOp11_SpawnThread(s.vm, s.code, &next);
    c->r[4] = tid;
    cs_bit_frame(&s, 26);  /* ClearWaitBit(tid), then (tid + 4) */
    cs_bit_frame(&s, 34);
    return cs_next(&s, s.pc, next, HLE_CYCLES_CS_SPAWN);
}

/* 0x0802C5C4 op 12: thread slot code[1] = the idle script */
static int hle_cs_op12(Emu* emu, EmuCpu* c, void* user) {
    Cs s;
    if (!cs_begin(&s, emu, c, user) || !cs_slot(s.code[1])) return -1;
    cs_push(&s);
    cs_read(&s, 6, 1, 1);
    u32 next = 0;
    RomCsOp12_KillThread(s.vm, s.code, &next, cs_is_bm(emu));
    return cs_next(&s, s.pc, next, HLE_CYCLES_CS_KILL);
}

/* 0x0802C5DC op 13: vm+0x38 (the skip target) = u32 at code[1] */
static int hle_cs_op13(Emu* emu, EmuCpu* c, void* user) {
    Cs s;
    if (!cs_begin(&s, emu, c, user)) return -1;
    cs_push(&s);
    cs_read(&s, 4, 1, 4);
    u32 next = 0;
    RomCsOp13_SetSkipTarget38(s.vm, s.code, &next);
    return cs_next(&s, s.pc, next, HLE_CYCLES_CS_SKIP_SET);
}

/* 0x0802C5EC op 1B: jump to u32 at code[3] if vm[code[1]] == code[2]. The C runs
 * with pc = 0 and returns 7 (not taken) or the target. */
static int hle_cs_op1b(Emu* emu, EmuCpu* c, void* user) {
    Cs s;
    if (!cs_begin(&s, emu, c, user) || !cs_reg_byte(emu, c, s.code[1])) return -1;
    if (RomMapScriptReadU32(s.code, 3) == 7) return -1;
    u32 next = 0;
    RomGbaCsOp1B_JumpIfRegEq(cs_ewram(emu), c->r[5], s.code, &next);
    uint32_t v = emu_read8(emu, c->r[5] + s.code[1]);
    cs_push(&s);
    cs_read(&s, 4, 1, 1);
    cs_read(&s, 12, 2, 1);
    c->r[0] = v;
    if (next == 7) return cs_next(&s, s.pc, 7, HLE_CYCLES_CS_JUMP);
    cs_read(&s, 22, 3, 4);
    return cs_next(&s, next, 0, HLE_CYCLES_CS_JUMP);
}

/* The byte at [[sl + slot] + off]: sl aligned RAM, both reads in RAM and clear of
 * the dead stack (the reader's frame is pushed before the asm loads them). */
static bool cs_tk_ptr(Emu* emu, const EmuCpu* c, uint32_t slot, uint32_t* out) {
    uint32_t sl = c->r[10];
    if ((sl & 3) || !ram_ptr(emu, sl + slot, 4) || cs_overlap(sl + slot, 4, c->r[13] - CS_DEAD, CS_DEAD))
        return false;
    *out = emu_read32(emu, sl + slot);
    return true;
}
static bool cs_tk_byte(Emu* emu, const EmuCpu* c, uint32_t slot, uint32_t off, uint32_t* v) {
    uint32_t p;
    if (!cs_tk_ptr(emu, c, slot, &p) || !ram_ptr(emu, p + off, 1) || cs_overlap(p + off, 1, c->r[13] - CS_DEAD, CS_DEAD))
        return false;
    *v = emu_read8(emu, p + off);
    return true;
}

/* 0x0802C612 op 1E, 0x0802C636 op 1F, 0x0802C65A op 22, 0x0802C67E op 23: jump to
 * the u32 at code[2] if [[sl + slot] + off] ==/!= code[1], else pc += 6. The C
 * (cprep63, RomMsOp0A/0B/10/11) runs with pc = 0: 6 is "not taken". */
static int cs_jump_tk(Emu* emu, EmuCpu* c, void* user, uint32_t slot, uint32_t off,
                      u32 (*op)(const u8*, u8, u32*)) {
    Cs s;
    uint32_t v;
    if (!cs_begin(&s, emu, c, user) || !cs_tk_byte(emu, c, slot, off, &v)) return -1;
    if (RomMapScriptReadU32(s.code, 2) == 6) return -1;
    u32 next = 0;
    op(s.code, (u8) v, &next);
    cs_push(&s);
    cs_read(&s, 4, 1, 1);
    c->r[0] = v;
    if (next == 6) return cs_next(&s, s.pc, 6, HLE_CYCLES_CS_TK_JUMP);
    cs_read(&s, 20, 2, 4);
    return cs_next(&s, next, 0, HLE_CYCLES_CS_TK_JUMP);
}
static int hle_cs_op1e(Emu* e, EmuCpu* c, void* u) { return cs_jump_tk(e, c, u, 0x40, 0x10, RomMsOp0A_JumpIfGs10Eq); }
static int hle_cs_op1f(Emu* e, EmuCpu* c, void* u) { return cs_jump_tk(e, c, u, 0x40, 0x10, RomMsOp0B_JumpIfGs10Ne); }
static int hle_cs_op22(Emu* e, EmuCpu* c, void* u) { return cs_jump_tk(e, c, u, 0x40, 0x0A, RomMsOp10_JumpIfGs0AEq); }
static int hle_cs_op23(Emu* e, EmuCpu* c, void* u) { return cs_jump_tk(e, c, u, 0x44, 0x0A, RomMsOp11_JumpIfProgress0ANe); }

/* 0x0802CE6E op 55: code[1] == 0 saves gs[6..7] in progress[0xE..0xF] and loads
 * gs[6..7] from the opponent table at 2 * progress[0xA]; else restores them. It
 * leaves r2 = gs, r3 = progress and, for mode 0, r1 = the table entry. Declined:
 * either span outside RAM or on the dead stack, or the two overlapping. */
static int hle_cs_op55(Emu* emu, EmuCpu* c, void* user) {
    Cs s;
    uint32_t gs, pr;
    if (!cs_begin(&s, emu, c, user) || !cs_tk_ptr(emu, c, 0x40, &gs) || !cs_tk_ptr(emu, c, 0x44, &pr)) return -1;
    uint32_t dead = c->r[13] - CS_DEAD;
    u8* g = ram_ptr(emu, gs, 8);
    u8* p = ram_ptr(emu, pr, 0x10);
    if (!g || !p || cs_overlap(gs + 6, 2, dead, CS_DEAD) || cs_overlap(pr + 0x0A, 6, dead, CS_DEAD) ||
        cs_overlap(gs + 6, 2, pr + 0x0A, 6))
        return -1;
    u8 bm = cs_is_bm(emu);
    uint32_t mode = s.code[1], tbl = (bm ? 0x0802C2E1u : 0x0802C2DDu) + 2u * p[0x0A];
    struct RomMapScriptMemView mem = { 0 };
    mem.rom = hle_rom(emu);
    mem.romSize = HLE_ROM_SIZE;
    mem.gameState = g;
    mem.progress = p;
    mem.isBlueMoon = bm;
    u32 next = 0;
    cs_push(&s);
    cs_read(&s, 10, 1, 1);
    RomMsOp33_SwapOpponentProgress(s.code, &mem, &next);
    c->r[2] = gs, c->r[3] = pr;
    if (mode == 0) c->r[1] = tbl;
    if (MUTATE(user)) g[6] ^= 1;
    return cs_next(&s, s.pc, next, mode == 0 ? HLE_CYCLES_CS_SWAP_SAVE : HLE_CYCLES_CS_SWAP_LOAD);
}

const HleDef hle_defs_cutscene[] = {
    { "CsStart", 0x0802BD10u, 4, 0x4655B520u, hle_cs_start, { 0x0802BD38u }, true, false },
    { "CsEndAndClearProgress", 0x0802BD54u, 4, 0x69094651u, hle_cs_end_clear, { 0x0802BD72u }, false, true },
    { "CsEnd", 0x0802BD74u, 4, 0x69094651u, hle_cs_end, { 0x0802BD88u }, false, true },
    { "CsFinishIfEnded", 0x0802BD90u, 4, 0x69094651u, hle_cs_finish, { 0x0802BDA0u }, false, true },
    { "CsIsActive", 0x0802BDA2u, 4, 0x69004650u, hle_cs_is_active, { 0x0802BDAAu }, false, true },
    { "CsOp00_End", 0x0802C3C8u, 4, 0xF7FFB500u, hle_cs_op00, { 0x0802C3D0u }, false, false },
    { "CsOp01_EndClearProgress", 0x0802C3D2u, 4, 0xF7FFB500u, hle_cs_op01, { 0x0802C3DAu }, false, false },
    { "CsOp02_WaitFramesU8", 0x0802C3DCu, 4, 0x7CA8B500u, hle_cs_op02, { 0x0802C422u, 0x0802C426u }, false, false },
    { "CsOp03_WaitFramesU16", 0x0802C428u, 4, 0x7CA8B500u, hle_cs_op03, { 0x0802C472u, 0x0802C476u }, false, false },
    { "CsOp08_WaitCamBusy", 0x0802C4DEu, 4, 0x7CE8B500u, hle_cs_op08, { 0x0802C4EAu, 0x0802C4EEu }, false, false },
    { "CsOp09_WaitRegEq", 0x0802C4F0u, 4, 0x2601B500u, hle_cs_op09, { 0x0802C508u, 0x0802C50Cu }, false, false },
    { "CsOp0A_WaitThreadIdle", 0x0802C50Eu, 4, 0x2601B500u, hle_cs_op0a, { 0x0802C522u, 0x0802C526u }, false, false },
    { "CsOp0D_WaitFlagSet", 0x0802C54Eu, 4, 0x2601B500u, hle_cs_op0d, { 0x0802C562u, 0x0802C566u }, false, false },
    { "CsOp0E_WaitFlagClear", 0x0802C568u, 4, 0x2601B500u, hle_cs_op0e, { 0x0802C57Cu, 0x0802C580u }, false, false },
    { "CsOp10_Yield", 0x0802C594u, 4, 0x46F72000u, hle_cs_op10, { 0x0802C596u }, false, false },
    { "CsOp11_SpawnThread", 0x0802C598u, 4, 0x2602B500u, hle_cs_op11, { 0x0802C5C2u }, false, false },
    { "CsOp12_KillThread", 0x0802C5C4u, 4, 0x4804B500u, hle_cs_op12, { 0x0802C5D4u }, false, false },
    { "CsOp13_SetSkipTarget", 0x0802C5DCu, 4, 0x2601B500u, hle_cs_op13, { 0x0802C5EAu }, false, false },
    { "CsOp1B_JumpIfRegEq", 0x0802C5ECu, 4, 0x2601B500u, hle_cs_op1b, { 0x0802C60Au, 0x0802C610u }, false, false },
    { "CsOp1E_JumpIfGs10Eq", 0x0802C612u, 4, 0x2601B500u, hle_cs_op1e, { 0x0802C62Eu, 0x0802C634u }, false, false },
    { "CsOp1F_JumpIfGs10Ne", 0x0802C636u, 4, 0x2601B500u, hle_cs_op1f, { 0x0802C652u, 0x0802C658u }, false, false },
    { "CsOp22_JumpIfGs0AEq", 0x0802C65Au, 4, 0x2601B500u, hle_cs_op22, { 0x0802C676u, 0x0802C67Cu }, false, false },
    { "CsOp23_JumpIfProgress0ANe", 0x0802C67Eu, 4, 0x2601B500u, hle_cs_op23, { 0x0802C69Au, 0x0802C6A0u }, false, false },
    { "CsOp55_SwapOpponentProgress", 0x0802CE6Eu, 4, 0x4653B500u, hle_cs_op55, { 0x0802CEA8u }, false, false },
    { "CsSetWaitBit", 0x0802D064u, 4, 0x2101B402u, hle_cs_set_bit, { 0x0802D072u }, false, false },
    { "CsClearWaitBit", 0x0802D074u, 4, 0x2101B402u, hle_cs_clear_bit, { 0x0802D082u }, false, false },
    { "CsTestWaitBit", 0x0802D084u, 4, 0x2101B402u, hle_cs_test_bit, { 0x0802D090u }, false, false },
};
const int hle_n_cutscene = (int) (sizeof hle_defs_cutscene / sizeof hle_defs_cutscene[0]);

/* --hle-fuzz inputs, all in 0x02023C00..0x02023FFF, plus the game's own event flags
 * (read by ops 0D/0E): a script, a VM, a progress struct and a stand-in toolkit (sl),
 * so no real pointer is changed. Interrupts are off during fuzz calls. */
#define F_SCRIPT   0x02023C00u  /* 0x40 */
#define F_VM       0x02023C80u  /* 0x84 */
#define F_PROGRESS 0x02023D40u  /* 0x40 */
#define F_TK       0x02023E00u  /* +0x10, +0x40, +0x44, +0x48 */
#define F_GS       0x02023F00u  /* 0x20: the game state ops 1E/1F/22/55 read */

static void cs_put(Emu* emu, uint32_t a, uint32_t v, int n) {
    for (int i = 0; i < n; ++i) emu_write8(emu, a + (uint32_t) i, (uint8_t) (v >> (8 * i)));
}

void hle_fuzz_cutscene(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    uint8_t bm = cs_is_bm(emu);
    for (uint32_t i = 0; i < 0x40; i += 4) emu_write32(emu, F_SCRIPT + i, frand());
    for (uint32_t i = 0; i < CS_VM_SIZE; i += 4) emu_write32(emu, F_VM + i, frand() % 4 ? frand() : 0);
    for (uint32_t i = 0; i < 0x40; i += 4) emu_write32(emu, F_PROGRESS + i, frand());
    emu_write32(emu, F_TK + 0x10, F_VM);
    emu_write32(emu, F_TK + 0x44, F_PROGRESS);
    emu_write32(emu, F_TK + 0x48, emu_read32(emu, sl + 0x48));
    c->r[10] = F_TK;
    c->r[5] = frand() % 32 ? F_VM : F_VM + 1 + frand() % 3;
    uint32_t pc = F_SCRIPT + frand() % 8;
    c->r[7] = pc;
    bool match = frand() % 2;
    if (strstr(n, "_JumpIfGs") || strstr(n, "_JumpIfProgress") || strstr(n, "Op55")) {
        /* ops 1E/1F/22/23/55 read [sl+0x40] (gs) and [sl+0x44] (progress) */
        for (uint32_t i = 0; i < 0x20; i += 4) emu_write32(emu, F_GS + i, frand());
        emu_write32(emu, F_TK + 0x40, F_GS);
        if (strstr(n, "Op55")) {
            cs_put(emu, pc + 1, match ? 0 : frand() % 4 ? 1 : frand(), 1);
        } else if (match) {
            bool prog = strstr(n, "Progress") != NULL;
            uint32_t a = prog ? F_PROGRESS + 0x0A : F_GS + (strstr(n, "Gs10") ? 0x10 : 0x0A);
            cs_put(emu, pc + 1, emu_read8(emu, a), 1);
        }
    } else if (!strncmp(n, "CsEnd", 5) || !strcmp(n, "CsFinishIfEnded") || !strcmp(n, "CsIsActive")) {
        if (match) emu_write32(emu, F_VM + 0x1C, frand() % 2);  /* ended or idle */
    } else if (strstr(n, "WaitBit")) {
        c->r[0] = frand() % 4 ? frand() % 34 : frand() % 2 ? frand() % 0x100 : frand();
    } else if (strstr(n, "Op02") || strstr(n, "Op03")) {
        bool wide = strstr(n, "Op03") != NULL;
        uint32_t tid = frand() % 16 ? frand() % 4 : frand() % 8;
        emu_write8(emu, F_VM + 0x12, (uint8_t) tid);
        uint32_t reg = match ? 0xFF : frand() % 8 ? frand() % CS_VM_SIZE : frand() & 0xFF;  /* odd, wait bits: relax2 */
        if (frand() % 8 == 0) reg = 0x2C + frand() % 4;
        cs_put(emu, pc + 1, reg, 1);
        uint32_t val = frand() % 4 ? frand() % 3 : frand();
        if (reg == 0xFF) cs_put(emu, pc + 2, val, wide ? 2 : 1);
        else if (reg < CS_VM_SIZE - 1) cs_put(emu, F_VM + reg, val, wide ? 2 : 1);
        if (tid < 4) cs_put(emu, F_VM + (wide ? 0x14 + 2 * tid : 0x0C + tid), frand() % 3, wide ? 2 : 1);
    } else if (strstr(n, "Op08")) {
        emu_write8(emu, F_VM + 0x13, (uint8_t) (match ? 0 : frand()));
    } else if (strstr(n, "Op09") || strstr(n, "Op1B")) {
        uint32_t off = frand() % 4 ? frand() % CS_VM_SIZE : frand() & 0xFF;  /* past the VM: cprep7 A4 */
        cs_put(emu, pc + 1, off, 1);
        if (match) cs_put(emu, pc + 2, emu_read8(emu, F_VM + off), 1);
    } else if (strstr(n, "Op0A")) {
        uint32_t off = frand() % 8 ? 0x1C + 4 * (frand() % 4) : frand() & 0x7F;
        uint32_t idle = 0x0802C2DCu + (bm ? 4u : 0u);
        uint32_t tpc = match ? idle : frand() % 4 ? CS_ROM_BASE + frand() % CS_ROM_SIZE
                             : frand() % 3 == 0 ? 1 : F_SCRIPT + frand() % 16;  /* RAM: relax2 */
        cs_put(emu, pc + 1, off, 1);
        if (!(off & 3) && off + 4 <= CS_VM_SIZE) emu_write32(emu, F_VM + off, tpc);
    } else if (strstr(n, "Op0D") || strstr(n, "Op0E")) {
        /* one in four past the flag bytes (accepted since cprep7 A1) */
        uint32_t id = frand() % 4 ? (frand() % 4 ? frand() % 0x400u : frand() % CS_FLAG_IDS) : CS_FLAG_IDS + frand() % (0x10000u - CS_FLAG_IDS);
        cs_put(emu, pc + 1, id, 2);
        uint32_t base = emu_read32(emu, sl + 0x48), m = frand() % 3;
        if (id < CS_FLAG_IDS)
            emu_write8(emu, base + (id >> 3), (uint8_t) (m == 0 ? 0xFF : m == 1 ? frand() : 0));
    } else if (strstr(n, "Op11") || strstr(n, "Op12")) {
        uint32_t off = frand() % 4 ? 0x1C + 4 * (frand() % 4) : frand() % 4 ? frand() % CS_VM_SIZE : frand() & 0xFF;
        cs_put(emu, pc + 1, off, 1);
    }
}
