/* HLE hooks: NPC script VM helpers and opcodes 0x00..0x20, 0x080A85BC..
 * 0x080A8E6E in code_06 (C-4 batch 2b). C: decomp/src/modern/core_npc_vm_rom.c.
 * One area of the hook table, joined in registry.c; the shared helpers and the
 * HleDef row format are in hle_util.h.
 *
 * Addresses are Red Sun's; Blue Moon's are 0x0C bytes later. Return addresses
 * the wrappers leave in lr are taken from the hooked address (c->r[15] on
 * entry), so they follow the ROM.
 *
 * Every wrapper checks all its inputs before it writes anything: a declined
 * call runs the asm from an untouched state. */
#include "hle_util.h"

/* Cycles per call: --hle probe medians (RS walk, BM battle; RS forced runs no
 * NPC script) for op 02 (72), op 04 (157, taken), op 08 (6), op 10 (47), op 14
 * (142), ops 16/18 (13), InitScript (14), Resume and Yield (6), ReadU16 (22) and
 * ReadU32 (48); the others are estimated from those. */
#define HLE_CYCLES_NPC_WAIT       18
#define HLE_CYCLES_NPC_IMM        6    /* movs; strb */
#define HLE_CYCLES_NPC_BYTE       13   /* a script byte or a constant word to the object */
#define HLE_CYCLES_NPC_OFFSET     30   /* op 0C: three ldrsb */
#define HLE_CYCLES_NPC_FIELD      16   /* ldr, orrs/ands, str */
#define HLE_CYCLES_NPC_PUSH       22   /* op 0F: push/pop */
#define HLE_CYCLES_NPC_BITS       35   /* ops 1D/1E */
#define HLE_CYCLES_NPC_END        25
#define HLE_CYCLES_NPC_WAIT0      47   /* op 10 */
#define HLE_CYCLES_NPC_MOVE       55   /* op 11 */
#define HLE_CYCLES_NPC_WALK       65   /* op 15 */
#define HLE_CYCLES_NPC_JUMP       72
#define HLE_CYCLES_NPC_FLAG_NOT   95
#define HLE_CYCLES_NPC_FLAG_TAKEN 157
#define HLE_CYCLES_NPC_FLAG_SET   90
#define HLE_CYCLES_NPC_SETPOS     142
#define HLE_CYCLES_NPC_SETMASK    85
#define HLE_CYCLES_NPC_INIT       14
#define HLE_CYCLES_NPC_RESUME     6
#define HLE_CYCLES_NPC_TALK       30
#define HLE_CYCLES_NPC_HIT        30
#define HLE_CYCLES_NPC_READ_U16   22
#define HLE_CYCLES_NPC_READ_U32   48

#define NPC_SIZE 0x98u
#define NPC_FLAG_BYTES 0x3E0u
#define NPC_FLAG_IDS (NPC_FLAG_BYTES * 8u)  /* the C ignores ids past this; the asm accesses them */
#define NPC_FRAME 16u                      /* dead stack below sp: at most two pushed words */

static bool npc_overlap(uint32_t a, uint32_t an, uint32_t b, uint32_t bn) { return a < b + bn && b < a + an; }

/* The NPC object at r5, or NULL: not RAM, not word aligned (the asm's ldr
 * rotates and its str aligns; the C works by bytes), or under the frame. */
static struct RomNpcObjRam* npc_at(Emu* emu, const EmuCpu* c) {
    uint32_t r5 = c->r[5];
    if ((r5 & 3) || npc_overlap(r5, NPC_SIZE, c->r[13] - NPC_FRAME, NPC_FRAME)) return NULL;
    return (struct RomNpcObjRam*) (void*) ram_ptr(emu, r5, NPC_SIZE);
}

static uint32_t npc_word(const struct RomNpcObjRam* n, uint32_t off) { return RomNpcReadU32(n->raw + off); }

/* ---- the opcodes: r5 = NPC, r6 = script pc, sl = toolkit ---- */

/* script bytes the opcode reads, opcode byte included */
static uint32_t npc_op_len(int op) {
    switch (op) {
    case 0x02: case 0x1C: return 5;
    case 0x04: case 0x05: case 0x14: return 7;
    case 0x06: case 0x07: case 0x11: return 3;
    case 0x0A: case 0x0B: case 0x0F: case 0x10: case 0x16: case 0x18: case 0x1D: case 0x1E: return 2;
    case 0x0C: case 0x15: return 4;
    default: return 1;
    }
}

static int npc_op(Emu* emu, EmuCpu* c, void* user, int op) {
    uint32_t entry = c->r[15], sp = c->r[13], ret = c->r[14], pc = c->r[6], len = npc_op_len(op);
    struct RomNpcObjRam* npc = npc_at(emu, c);
    uint8_t code[8] = { 0 };
    if (!npc) return -1;
    code[0] = (uint8_t) op;
    if (len > 1) {
        if (!read_src(emu, pc + 1, len - 1, code + 1, sizeof code - 1)) return -1;
        /* operands under the frame or inside the object the opcode writes */
        if (npc_overlap(pc + 1, len - 1, sp - NPC_FRAME, NPC_FRAME) || npc_overlap(pc + 1, len - 1, c->r[5], NPC_SIZE))
            return -1;
    }

    struct RomNpcVmMemView mem = { 0 };
    uint32_t base = 0, id = 0;
    if (op >= 0x04 && op <= 0x07) {
        base = emu_read32(emu, c->r[10] + 0x48);
        mem.eventFlags = (struct RomEventFlags*) (void*) ram_ptr(emu, base, NPC_FLAG_BYTES);
        id = RomNpcReadU16(code + 1);
        if (!mem.eventFlags || id >= NPC_FLAG_IDS) return -1;
    }

    uint32_t cpsr = c->cpsr;

    if (op == 0x04 || op == 0x05) {
        /* the C runs with pc = 0: it returns 7 (not taken) or the target */
        u32 next = 0;
        if (RomNpcReadU32(code + 3) == 7) return -1;
        push_words(emu, sp, &ret, 1);
        RomNpcStepOpcode(npc, &mem, code, &next);
        bool taken = next != 7;
        if (taken) {
            c->r[0] = next;
            c->r[1] = code[3];
            c->r[2] = (uint32_t) code[4] << 8;
            c->r[3] = (uint32_t) code[5] << 16;
            c->r[14] = entry + 23;
            cpsr = nz(set_cv(cpsr, 0, 0), next);  /* adds r6, r0, #0 */
        } else {
            next = pc + 7;
            c->r[0] = emu_read8(emu, base + (id >> 3));
            c->r[1] = 0x80u >> (id & 7);
            c->r[3] = base + (id >> 3);
            c->r[14] = entry + 15;
            cpsr = flags_add(cpsr, pc, 7);
        }
        c->r[6] = MUTATE(user) ? next ^ 2 : next;
        c->cpsr = cpsr;
        c->r[15] = ret;
        return taken ? HLE_CYCLES_NPC_FLAG_TAKEN : HLE_CYCLES_NPC_FLAG_NOT;
    }

    bool pushes = op == 0x00 || op == 0x02 || op == 0x06 || op == 0x07 || op == 0x0F || op == 0x10 || op == 0x11 ||
                  op == 0x14 || op == 0x15 || op == 0x1C || op == 0x1D || op == 0x1E;
    if (pushes) push_words(emu, sp, &ret, 1);
    u32 next = pc;
    RomNpcStepOpcode(npc, &mem, code, &next);
    int cycles = HLE_CYCLES_NPC_BYTE;
    uint32_t yield_site = 0;  /* offset of the lr a nested bl leaves, for the yield callers */

    switch (op) {
    case 0x00:
        yield_site = 7;
        cycles = HLE_CYCLES_NPC_END;
        break;
    case 0x02:
        c->r[0] = next;
        c->r[1] = code[1];
        c->r[2] = (uint32_t) code[2] << 8;
        c->r[3] = (uint32_t) code[3] << 16;
        c->r[14] = entry + 9;
        cycles = HLE_CYCLES_NPC_JUMP;
        break;
    case 0x06: case 0x07:
        c->r[0] = emu_read8(emu, base + (id >> 3));
        c->r[1] = 0x80u >> (id & 7);
        c->r[3] = base + (id >> 3);
        c->r[14] = entry + 15;
        cycles = HLE_CYCLES_NPC_FLAG_SET;
        break;
    case 0x08: c->r[0] = 3; cycles = HLE_CYCLES_NPC_IMM; break;
    case 0x09: c->r[0] = 1; cycles = HLE_CYCLES_NPC_IMM; break;
    case 0x0A: case 0x0B: case 0x16: case 0x18: c->r[0] = code[1]; break;
    case 0x0F: c->r[0] = code[1]; cycles = HLE_CYCLES_NPC_PUSH; break;
    case 0x0C:
        c->r[0] = (uint32_t) (int32_t) (int8_t) code[3];
        c->r[1] = 3;
        cycles = HLE_CYCLES_NPC_OFFSET;
        break;
    case 0x0D: case 0x0E: case 0x12: case 0x13: case 0x1F: case 0x20:
        c->r[0] = op == 0x0D ? ~1u : op == 0x0E ? 1u : op == 0x12 ? ~2u : op == 0x13 ? 2u : op == 0x1F ? 4u : ~4u;
        c->r[1] = npc_word(npc, 0x60);
        cycles = HLE_CYCLES_NPC_FIELD;
        break;
    case 0x10: yield_site = 19; cycles = HLE_CYCLES_NPC_WAIT0; break;
    case 0x11: yield_site = 23; cycles = HLE_CYCLES_NPC_MOVE; break;
    case 0x15: yield_site = 27; c->r[2] = code[3]; cycles = HLE_CYCLES_NPC_WALK; break;
    case 0x14:
        c->r[0] = npc_word(npc, 0x2C);
        c->r[1] = code[5];
        c->r[14] = entry + 29;
        cycles = HLE_CYCLES_NPC_SETPOS;
        break;
    case 0x19: c->r[0] = 0; break;
    case 0x1A: c->r[0] = 2; break;
    case 0x1B: c->r[0] = 3; break;
    case 0x1C:
        c->r[0] = npc_word(npc, 0x68);
        c->r[1] = code[1];
        c->r[2] = (uint32_t) code[2] << 8;
        c->r[3] = (uint32_t) code[3] << 16;
        c->r[14] = entry + 9;
        cycles = HLE_CYCLES_NPC_SETMASK;
        break;
    case 0x1D: case 0x1E: {
        uint32_t bit = code[1] < 32 ? 0x80000000u >> code[1] : 0;
        c->r[0] = npc_word(npc, 0x68);
        c->r[1] = op == 0x1D ? bit : ~bit;
        cycles = HLE_CYCLES_NPC_BITS;
        break;
    }
    }
    if (yield_site) {  /* bl sub_080A8D74: push {lr}; movs r0, #1; strb; pop {pc} */
        uint32_t lr = entry + yield_site;
        push_words(emu, sp - 4, &lr, 1);
        c->r[14] = lr;
        c->r[0] = 1;
    }
    /* the last flag setter is the adds r6, #len; op 0x00's is the yield's movs r0, #1;
     * op 0x02's is adds r6, r0, #0 */
    if (op == 0x00) cpsr = nz(cpsr, 1);
    else if (op == 0x02) cpsr = nz(set_cv(cpsr, 0, 0), next);
    else cpsr = flags_add(cpsr, pc, len);
    c->r[6] = MUTATE(user) ? next ^ 2 : next;
    c->cpsr = cpsr;
    c->r[15] = ret;
    return cycles;
}

#define NPC_OPS(X) \
    X(00) X(02) X(04) X(05) X(06) X(07) X(08) X(09) X(0A) X(0B) X(0C) X(0D) X(0E) X(0F) X(10) X(11) \
    X(12) X(13) X(14) X(15) X(16) X(18) X(19) X(1A) X(1B) X(1C) X(1D) X(1E) X(1F) X(20)
#define NPC_OP_FN(h) \
    static int hle_npc_op_##h(Emu* e, EmuCpu* c, void* u) { return npc_op(e, c, u, 0x##h); }
NPC_OPS(NPC_OP_FN)

/* ---- helpers ---- */

/* 0x080A85BC: --u16[r5+0x22]; at 0, [r5+0x1F] = 0. r0 = the old value - 1 */
static int hle_npc_wait(Emu* emu, EmuCpu* c, void* user) {
    struct RomNpcObjRam* npc = npc_at(emu, c);
    if (!npc) return -1;
    push_words(emu, c->r[13], &c->r[14], 1);
    uint32_t h = RomNpcReadU16(npc->raw + 0x22);
    RomNpcWaitTimerStep(npc);
    c->r[0] = MUTATE(user) ? (h - 1) ^ 1 : h - 1;
    c->cpsr = flags_cmp(c->cpsr, h, 1);  /* subs r0, #1; the movs r0, #0 path gives the same NZ */
    c->r[15] = c->r[14];
    return HLE_CYCLES_NPC_WAIT;
}

/* 0x080A8D5C: start the primary script at r0 */
static int hle_npc_init(Emu* emu, EmuCpu* c, void* user) {
    struct RomNpcObjRam* npc = npc_at(emu, c);
    if (!npc) return -1;
    push_words(emu, c->r[13], &c->r[14], 1);
    RomNpcInitScript(npc, MUTATE(user) ? c->r[0] ^ 1 : c->r[0]);
    c->r[0] = 0;
    c->cpsr = nz(c->cpsr, 0);
    c->r[15] = c->r[14];
    return HLE_CYCLES_NPC_INIT;
}

/* 0x080A8D6C resume (+0x19 = 0) and 0x080A8D74 yield (+0x19 = 1) */
static int npc_set_yield(Emu* emu, EmuCpu* c, void* user, bool yield) {
    struct RomNpcObjRam* npc = npc_at(emu, c);
    if (!npc) return -1;
    push_words(emu, c->r[13], &c->r[14], 1);
    if (yield) RomNpcYieldScript(npc);
    else RomNpcResumeScript(npc);
    c->r[0] = MUTATE(user) ? !yield : yield;
    c->cpsr = nz(c->cpsr, yield);
    c->r[15] = c->r[14];
    return HLE_CYCLES_NPC_RESUME;
}
static int hle_npc_resume(Emu* e, EmuCpu* c, void* u) { return npc_set_yield(e, c, u, false); }
static int hle_npc_yield(Emu* e, EmuCpu* c, void* u) { return npc_set_yield(e, c, u, true); }

/* 0x080A8E08: save action/substate, enter state 8 */
static int hle_npc_save_talk(Emu* emu, EmuCpu* c, void* user) {
    struct RomNpcObjRam* npc = npc_at(emu, c);
    if (!npc) return -1;
    push_words(emu, c->r[13], &c->r[14], 1);
    RomNpcSaveActionForTalk(npc);
    c->r[0] = MUTATE(user) ? 1 : 0;
    c->cpsr = nz(c->cpsr, 0);
    c->r[15] = c->r[14];
    return HLE_CYCLES_NPC_TALK;
}

/* 0x080A8E44: r0 = u32[+0x58] & (~u32[+0x4C] >> 16 << 16 | 1) != 0; r1, r2 the two operands */
static int hle_npc_hit(Emu* emu, EmuCpu* c, void* user) {
    struct RomNpcObjRam* npc = npc_at(emu, c);
    if (!npc) return -1;
    push_words(emu, c->r[13], &c->r[14], 1);
    uint32_t hit = RomNpcCheckInteractHit(npc);
    c->r[1] = npc_word(npc, 0x58);
    c->r[2] = (~npc_word(npc, 0x4C) & 0xFFFF0000u) | 1u;
    c->r[0] = MUTATE(user) ? !hit : hit;
    c->cpsr = nz(set_cv(c->cpsr, 0, !!(c->cpsr & EMU_CPSR_V)), hit);  /* lsls r1, #16 leaves C = 0 */
    c->r[15] = c->r[14];
    return HLE_CYCLES_NPC_HIT;
}

/* 0x080A8E64 / 0x080A8E6E: the unaligned readers, r0 = address (byte loads) */
static int npc_reader(Emu* emu, EmuCpu* c, void* user, uint32_t width, int cycles) {
    uint8_t b[4] = { 0 };
    if (!read_src(emu, c->r[0], width, b, sizeof b)) return -1;
    uint32_t v = width == 2 ? RomNpcReadU16(b) : RomNpcReadU32(b);
    c->cpsr = nz(set_cv(c->cpsr, 0, !!(c->cpsr & EMU_CPSR_V)), v);  /* the lsls leave C = 0 */
    c->r[1] = b[0];
    if (width == 4) c->r[2] = (uint32_t) b[1] << 8, c->r[3] = (uint32_t) b[2] << 16;
    c->r[0] = MUTATE(user) ? v ^ 1 : v;
    c->r[15] = c->r[14];
    return cycles;
}
static int hle_npc_read_u16(Emu* e, EmuCpu* c, void* u) { return npc_reader(e, c, u, 2, HLE_CYCLES_NPC_READ_U16); }
static int hle_npc_read_u32(Emu* e, EmuCpu* c, void* u) { return npc_reader(e, c, u, 4, HLE_CYCLES_NPC_READ_U32); }

const HleDef hle_defs_npc_vm[] = {
    { "NpcWaitTimerStep", 0x080A85BCu, 0xC, 0x8C68B500u, hle_npc_wait, { 0x080A85CAu }, false, false },
    { "NpcOp00_End", 0x080A8700u, 0xC, 0xF000B500u, hle_npc_op_00, { 0x080A8706u }, false, false },
    { "NpcOp02_Jump", 0x080A8708u, 0xC, 0x1C70B500u, hle_npc_op_02, { 0x080A8712u }, false, true },
    { "NpcOp04_IfFlagSet", 0x080A8732u, 0xC, 0x1C70B500u, hle_npc_op_04, { 0x080A874Au, 0x080A874Eu }, false, false },
    { "NpcOp05_IfFlagClear", 0x080A8750u, 0xC, 0x1C70B500u, hle_npc_op_05, { 0x080A8768u, 0x080A876Cu }, false, false },
    { "NpcOp06_SetFlag", 0x080A876Eu, 0xC, 0x1C70B500u, hle_npc_op_06, { 0x080A877Eu }, false, false },
    { "NpcOp07_ClearFlag", 0x080A8780u, 0xC, 0x1C70B500u, hle_npc_op_07, { 0x080A8790u }, false, false },
    { "NpcOp08_Show", 0x080A8792u, 0xC, 0x70282003u, hle_npc_op_08, { 0x080A8798u }, false, false },
    { "NpcOp09_Hide", 0x080A879Au, 0xC, 0x70282001u, hle_npc_op_09, { 0x080A87A0u }, false, false },
    { "NpcOp0A_SetColRadius", 0x080A87A2u, 0xC, 0x73287870u, hle_npc_op_0A, { 0x080A87A8u }, false, false },
    { "NpcOp0B_SetColHeight", 0x080A87AAu, 0xC, 0x73687870u, hle_npc_op_0B, { 0x080A87B0u }, false, false },
    { "NpcOp0C_SetColOffset", 0x080A87B2u, 0xC, 0x56702101u, hle_npc_op_0C, { 0x080A87C6u }, false, false },
    { "NpcOp0D_ClearFlag60Bit0", 0x080A87C8u, 0xC, 0x43C02001u, hle_npc_op_0D, { 0x080A87D4u }, false, false },
    { "NpcOp0E_SetFlag60Bit0", 0x080A87D6u, 0xC, 0x6E292001u, hle_npc_op_0E, { 0x080A87E0u }, false, false },
    { "NpcOp0F_SetPalette", 0x080A87E2u, 0xC, 0x7870B500u, hle_npc_op_0F, { 0x080A87EAu }, false, false },
    { "NpcOp10_Wait", 0x080A87ECu, 0xC, 0x2000B500u, hle_npc_op_10, { 0x080A8800u }, false, true },
    { "NpcOp11_MoveState8", 0x080A8802u, 0xC, 0x7870B500u, hle_npc_op_11, { 0x080A881Au }, false, false },
    { "NpcOp12_ClearFlag60Bit1", 0x080A881Cu, 0xC, 0x43C02002u, hle_npc_op_12, { 0x080A8828u }, false, false },
    { "NpcOp13_SetFlag60Bit1", 0x080A882Au, 0xC, 0x6E292002u, hle_npc_op_13, { 0x080A8834u }, false, false },
    { "NpcOp14_SetPos", 0x080A8836u, 0xC, 0x1C70B500u, hle_npc_op_14, { 0x080A8858u }, false, false },
    { "NpcOp15_WalkState4", 0x080A885Au, 0xC, 0x7872B500u, hle_npc_op_15, { 0x080A8876u }, false, false },
    { "NpcOp16_SetFacing", 0x080A8878u, 0xC, 0x75287870u, hle_npc_op_16, { 0x080A887Eu }, false, false },
    { "NpcOp18_SetTalkIdx", 0x080A88C0u, 0xC, 0x77287870u, hle_npc_op_18, { 0x080A88C6u }, false, false },
    { "NpcOp19_InteractMode0", 0x080A88C8u, 0xC, 0x66682000u, hle_npc_op_19, { 0x080A88CEu }, false, false },
    { "NpcOp1A_InteractMode2", 0x080A88D0u, 0xC, 0x66682002u, hle_npc_op_1A, { 0x080A88D6u }, false, false },
    { "NpcOp1B_InteractMode3", 0x080A88D8u, 0xC, 0x66682003u, hle_npc_op_1B, { 0x080A88DEu }, false, false },
    { "NpcOp1C_SetMask68", 0x080A88E0u, 0xC, 0x1C70B500u, hle_npc_op_1C, { 0x080A88ECu }, false, false },
    { "NpcOp1D_SetBit68", 0x080A88EEu, 0xC, 0x7870B500u, hle_npc_op_1D, { 0x080A8900u }, false, false },
    { "NpcOp1E_ClearBit68", 0x080A8902u, 0xC, 0x7870B500u, hle_npc_op_1E, { 0x080A8918u }, false, false },
    { "NpcOp1F_SetFlag60Bit2", 0x080A891Au, 0xC, 0x6E292004u, hle_npc_op_1F, { 0x080A8924u }, false, false },
    { "NpcOp20_ClearFlag60Bit2", 0x080A8926u, 0xC, 0x43C02004u, hle_npc_op_20, { 0x080A8932u }, false, false },
    { "NpcInitScript", 0x080A8D5Cu, 0xC, 0x6528B500u, hle_npc_init, { 0x080A8D6Au }, false, false },
    { "NpcResumeScript", 0x080A8D6Cu, 0xC, 0x2000B500u, hle_npc_resume, { 0x080A8D72u }, false, true },
    { "NpcYieldScript", 0x080A8D74u, 0xC, 0x2001B500u, hle_npc_yield, { 0x080A8D7Au }, false, true },
    { "NpcSaveActionForTalk", 0x080A8E08u, 0xC, 0x7A68B500u, hle_npc_save_talk, { 0x080A8E1Cu }, false, false },
    { "NpcCheckInteractHit", 0x080A8E44u, 0xC, 0x2000B500u, hle_npc_hit, { 0x080A8E5Cu }, false, false },
    { "NpcReadU16", 0x080A8E64u, 0xC, 0x78407801u, hle_npc_read_u16, { 0x080A8E6Cu }, false, false },
    { "NpcReadU32", 0x080A8E6Eu, 0xC, 0x78427801u, hle_npc_read_u32, { 0x080A8E82u }, false, true },
};
const int hle_n_npc_vm = (int) (sizeof hle_defs_npc_vm / sizeof hle_defs_npc_vm[0]);

/* --hle-fuzz inputs, all in 0x02023400..0x020237FF, plus the game's own event
 * flag bytes (sl is the real one). Interrupts are off during fuzz calls. */
#define F_NPC    0x02023400u  /* 0x98 */
#define F_SCRIPT 0x02023500u  /* 0x40 */

static void put(Emu* emu, uint32_t a, uint32_t v, int n) {
    for (int i = 0; i < n; ++i) emu_write8(emu, a + (uint32_t) i, (uint8_t) (v >> (8 * i)));
}

static uint32_t fuzz_read_ptr(void) {
    return frand() % 4 ? F_SCRIPT + frand() % 32 : 0x08000000u + frand() % 0x700000u;
}

void hle_fuzz_npc_vm(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    for (uint32_t i = 0; i < NPC_SIZE; i += 4) emu_write32(emu, F_NPC + i, frand());
    for (uint32_t i = 0; i < 0x40; i += 4) emu_write32(emu, F_SCRIPT + i, frand());
    c->r[5] = F_NPC;
    if (frand() % 32 == 0) c->r[5] = F_NPC + 1 + frand() % 3;  /* declined */
    if (!strncmp(n, "NpcRead", 7)) {
        c->r[0] = fuzz_read_ptr();
        if (frand() % 8 == 0) put(emu, F_SCRIPT, 0, 4), c->r[0] = F_SCRIPT;  /* a zero value */
        return;
    }
    if (!strcmp(n, "NpcWaitTimerStep")) {
        if (frand() % 2) put(emu, F_NPC + 0x22, frand() % 3, 2);
        return;
    }
    if (!strcmp(n, "NpcCheckInteractHit")) {
        if (frand() % 2) put(emu, F_NPC + 0x58, frand() % 2 ? 0 : 1u << (frand() % 32), 4);
        if (frand() % 4 == 0) put(emu, F_NPC + 0x4C, frand() % 2 ? 0xFFFFFFFFu : 0, 4);
        return;
    }
    if (strncmp(n, "NpcOp", 5)) return;  /* init, resume, yield, save: the random object is enough */
    uint32_t pc = frand() % 8 ? F_SCRIPT + frand() % 16 : 0x08000000u + frand() % 0x700000u;
    c->r[6] = pc;
    if (pc >= 0x08000000u) return;
    if (!strncmp(n, "NpcOp04", 7) || !strncmp(n, "NpcOp05", 7) || !strncmp(n, "NpcOp06", 7) ||
        !strncmp(n, "NpcOp07", 7)) {
        /* a flag id: small mostly (the story flags), sometimes past the flag bytes */
        uint32_t id = frand() % 16 ? frand() % 0x400u : frand() % 2 ? frand() % NPC_FLAG_IDS : frand() & 0xFFFFu;
        put(emu, pc + 1, id, 2);
        if (id < NPC_FLAG_IDS)
            emu_write8(emu, emu_read32(emu, sl + 0x48) + (id >> 3), (uint8_t) (frand() % 2 ? frand() : frand() % 2 ? 0xFF : 0));
    }
    if ((!strncmp(n, "NpcOp1D", 7) || !strncmp(n, "NpcOp1E", 7)) && frand() % 4) put(emu, pc + 1, frand() % 40, 1);
}
