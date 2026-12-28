/* HLE hooks: NPC script VM helpers and opcodes 0x00..0x20, 0x080A85BC..
 * 0x080A8E6E in code_06 (C-4 batch 2b), then the dispatchers, opcodes 0x17,
 * 0x22..0x4B and the collision push (C-4 batch 2c, the second half of this file).
 * C: decomp/src/modern/core_npc_vm_rom.c.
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
        id = RomNpcReadU16(code + 1);
        /* any id (cprep7 A1: RomGbaEventFlag* on EWRAM); the flag byte must be in EWRAM */
        mem.ewram = ram_ptr(emu, 0x02000000u, 0x40000u);
        mem.flagsBaseAddr = base;
        if (!mem.ewram || base < 0x02000000u || base + (id >> 3) >= 0x02040000u) return -1;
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

/* ---- opcodes 0x17, 0x22..0x4B (C-4 batch 2c) ----
 * The RAM effects come from RomGbaNpcStepOpcode (cprep7), which handles an
 * unaligned r5 as the asm does, so the object only has to be in EWRAM. The
 * wrapper rebuilds the registers, the flags and the pushed words. */

#define NPC_ROM_SIZE 0x800000u
#define NPC9_FRAME 32u  /* dead stack below sp: at most four words */
/* medians of --hle probe where a run reaches the function, else estimates */
#define HLE_CYCLES_NPC_STEP 65  /* a dispatcher's loop, per opcode (RunPrimary: 271 for ops 02 and 10) */
#define HLE_CYCLES_NPC_RUN  20  /* RunSecondary with no script: 20 */
#define HLE_CYCLES_NPC_PUSH_COL 165  /* 205 with CylinderCol_Push (40) */
#define HLE_CYCLES_NPC_NO_PUSH  20

/* The object for a RomGba* function: the whole of it in EWRAM. */
static bool npc_in_ewram(uint32_t a) { return a >= 0x02000000u && a <= 0x02040000u - NPC_SIZE - 4u; }

static uint8_t* ewram_ptr(Emu* emu) {
    size_t size = 0;
    uint8_t* p = emu_mem_ptr(emu, EMU_MEM_EWRAM, &size);
    return size >= 0x40000u ? p : NULL;
}

/* SpriteObj_PauseAnim / ResumeAnim for ops 22/23: the hooked sprite C on the
 * object's sprite state (r5 + ([r5+2] >> 4 << 4)). */
typedef struct {
    Emu* emu;
    uint32_t obj;
} NpcSpriteCtx;

static void npc_sprite_anim(void* ctx, bool pause) {
    const NpcSpriteCtx* s = ctx;
    uint32_t h = s->obj + (emu_read8(s->emu, s->obj + 2) & 0xF0u);
    uint8_t* p = ram_ptr(s->emu, h, 0x38);
    if (!p) return;
    struct RomSpriteObj sp;
    memset(&sp, 0, sizeof sp);
    memcpy(&sp, p, 0x18);
    if (pause) RomSpriteObjPauseAnim(&sp);
    else RomSpriteObjResumeAnim(&sp);
    memcpy(p, &sp, 0x18);
}
static void npc_sprite_pause(void* ctx) { npc_sprite_anim(ctx, true); }
static void npc_sprite_resume(void* ctx) { npc_sprite_anim(ctx, false); }
/* 0x03 and 0x21 call code with no hook: their callbacks stay NULL, so the C declines them */
static struct RomNpcExtCallbacks npc_ext(NpcSpriteCtx* s) {
    struct RomNpcExtCallbacks e = { 0 };
    e.ctx = s;
    e.spritePauseAnim = npc_sprite_pause;
    e.spriteResumeAnim = npc_sprite_resume;
    return e;
}

/* A host copy of the cartridge for the C's script and table reads. */
static const uint8_t* npc_rom(Emu* emu) {
    static uint8_t* rom;
    static const Emu* owner;
    if (owner != emu) {
        if (!rom) rom = malloc(NPC_ROM_SIZE);
        if (!rom) return NULL;
        for (uint32_t i = 0; i < NPC_ROM_SIZE; i += 4) {
            uint32_t v = emu_read32(emu, 0x08000000u + i);
            memcpy(rom + i, &v, 4);
        }
        owner = emu;
    }
    return rom;
}

static bool npc_is_bm(const Emu* emu) {
    char code[16];
    emu_game_code(emu, code);
    return !strcmp(code, "AGB-B4BE");
}

/* The C's view of the game for one opcode: only what that opcode needs, NULL
 * pointers for the rest. false if a toolkit pointer it needs is not RAM. */
static bool npc_mem(Emu* emu, const EmuCpu* c, int op, struct RomNpcVmMemView* m) {
    uint32_t sl = c->r[10];
    m->ewram = ewram_ptr(emu);
    m->isBlueMoon = npc_is_bm(emu);
    if (!m->ewram) return false;
    if (op == 0x3B) {
        m->gameState = ram_ptr(emu, emu_read32(emu, sl + 0x40), 8);
        return m->gameState != NULL;
    }
    if (op == 0x3C || op == 0x3D) {
        uint32_t base = emu_read32(emu, sl + 0x10);
        m->cutsceneRam = ram_ptr(emu, base, 0x100);
        return m->cutsceneRam && !npc_overlap(base, 0x100, c->r[13] - NPC9_FRAME, NPC9_FRAME);
    }
    if (op == 0x3F) {
        m->progress = ram_ptr(emu, emu_read32(emu, sl + 0x44), 0x10);
        return m->progress != NULL;
    }
    return true;
}

static uint32_t npc9_len(int op) {
    switch (op) {
    case 0x17: case 0x33: case 0x39: return 2;
    case 0x25: case 0x3C: case 0x3E: case 0x45: return 3;
    case 0x38: return 8;
    case 0x32: case 0x35: case 0x36: return 5;
    case 0x37: return 9;
    case 0x3B: case 0x3D: return 7;
    case 0x4B: return 6;
    default: return 1;  /* 0x3F reads its table entry apart */
    }
}

static bool npc9_has(int op) {
    return op == 0x17 || (op >= 0x22 && op <= 0x27) || (op >= 0x32 && op <= 0x41) || op == 0x45 || op == 0x4B;
}

#define NPC_U16(p) ((uint32_t) (p)[0] | (uint32_t) (p)[1] << 8)
#define NPC_U32(p) (NPC_U16(p) | NPC_U16((p) + 2) << 16)

static int npc9_op(Emu* emu, EmuCpu* c, void* user, int op) {
    uint32_t entry = c->r[15], sp = c->r[13], ret = c->r[14], pc = c->r[6], r5 = c->r[5];
    uint32_t len = npc9_len(op);
    static uint8_t code[1 + 255 * 4 + 4];
    if (!npc_in_ewram(r5)) return -1;
    /* op 23 loads +0x60 twice: at an unaligned r5 the asm rotates it twice, the C once */
    if (op == 0x23 && (r5 & 3)) return -1;

    struct RomNpcVmMemView mem = { 0 };
    if (!npc_mem(emu, c, op, &mem)) return -1;
    uint32_t idx = op == 0x3F ? (uint32_t) mem.progress[0x0C] << 2 : 0;
    code[0] = (uint8_t) op;
    uint32_t from = op == 0x3F ? 1 + idx : 1, n = op == 0x3F ? 4 : len - 1;
    if (n) {
        if (!read_src(emu, pc + from, n, code + from, n)) return -1;
        if (npc_overlap(pc + from, n, sp - NPC9_FRAME, NPC9_FRAME) || npc_overlap(pc + from, n, r5 & ~3u, NPC_SIZE + 4))
            return -1;
    }
    NpcSpriteCtx sprite = { emu, r5 };
    struct RomNpcExtCallbacks ext = npc_ext(&sprite);
    uint32_t spr = 0, tbl = 0, tbl_off = 0, tbl_byte = 0;
    if (op == 0x22 || op == 0x23) {
        mem.ext = &ext;
        spr = r5 + (emu_read8(emu, r5 + 2) & 0xF0u);
        if (!ram_ptr(emu, spr, 0x38)) return -1;
    }
    if (op == 0x17) {
        /* the asm's r2 and r3: the last table byte read and its offset */
        const uint8_t* rom = npc_rom(emu);
        if (!rom) return -1;
        mem.rom = rom, mem.romSize = NPC_ROM_SIZE;
        tbl = (mem.isBlueMoon ? 0x080A8068u : 0x080A805Cu) - 0x08000000u;
        while (tbl_off < 0x800u && (tbl_byte = rom[tbl + tbl_off]) != code[1] && tbl_byte != 0xFF) tbl_off += 3;
        if (tbl_off >= 0x800u) return -1;
    }

    /* the frame: push {lr} or {r7, lr}; a bl inside pushes one more word */
    bool pushes = op != 0x17 && op != 0x25 && op != 0x26 && op != 0x27 && op != 0x34 && op != 0x3A;
    uint32_t frame = 0;
    if (op == 0x3E || op == 0x45) {
        const uint32_t w[2] = { c->r[7], ret };
        push_words(emu, sp, w, 2);
        frame = 8;
    } else if (pushes) {
        push_words(emu, sp, &ret, 1);
        frame = 4;
    }

    u32 next = pc;
    if (!RomGbaNpcStepOpcode(mem.ewram, r5, &mem, code, &next)) return -1;
    uint8_t* obj = mem.ewram + (r5 - 0x02000000u);
    /* the word the str left (aligned): the register the asm stored */
    uint32_t word60 = NPC_U32(mem.ewram + ((r5 + 0x60u - 0x02000000u) & ~3u));

    uint32_t cpsr = c->cpsr, yield = 0, yield_lr = 0, b1 = code[1];
    int cycles = 20;
    /* the registers after a NpcReadU32 of the script bytes at p */
#define READ_U32(p, lr_off) \
    (c->r[0] = NPC_U32(p), c->r[1] = (p)[0], c->r[2] = (uint32_t) (p)[1] << 8, c->r[3] = (uint32_t) (p)[2] << 16, \
     c->r[14] = entry + (lr_off))
    /* "adds r6, r0, #0" after it: the jump */
#define JUMP_FLAGS() (cpsr = nz(set_cv(cpsr, 0, 0), next))
#define ADDS(a, b) (cpsr = flags_add(cpsr, (a), (b)))
    switch (op) {
    case 0x17: {
        bool found = tbl_byte == b1;
        c->r[0] = word60, c->r[1] = 0x80;
        c->r[2] = tbl_byte;
        c->r[3] = tbl_off + (found ? 2 : 0);
        ADDS(pc, 2);
        cycles = 90 + (int) (tbl_off / 3) * 12;
        break;
    }
    case 0x22: case 0x23:
        yield_lr = entry + (op == 0x22 ? 15 : 23);
        c->r[14] = yield_lr;
        c->r[3] = spr, c->r[1] = 4, c->r[0] = emu_read8(emu, spr + 3);
        ADDS(pc, 1);
        cycles = op == 0x22 ? 55 : 70;
        break;
    case 0x24: cycles = 10; break;
    case 0x25: c->r[0] = word60, c->r[1] = 0x80; ADDS(pc, 3); cycles = 24; break;
    case 0x26: c->r[0] = 8, c->r[1] = word60; ADDS(pc, 1); cycles = 16; break;
    case 0x27: c->r[0] = 0x10, c->r[1] = word60; ADDS(pc, 1); cycles = 16; break;
    case 0x32: READ_U32(code + 1, 9); ADDS(pc, 5); cycles = 85; break;
    case 0x33: c->r[0] = 1; ADDS(pc, 2); cycles = 30; break;
    case 0x34: c->r[0] = 0; cpsr = nz(cpsr, 0); cycles = 12; break;
    case 0x35: case 0x37: {
        const uint8_t* t = code + (op == 0x35 ? 1 : 5);
        READ_U32(t, op == 0x35 ? 15 : 33);
        yield = 1, yield_lr = entry + (op == 0x35 ? 43 : 61);
        c->r[1] = 0x90, c->r[2] = 0x8C, c->r[4] = 0x8C;
        ADDS(pc, op == 0x35 ? 5 : 9);
        cycles = op == 0x35 ? 180 : 210;
        break;
    }
    case 0x36: READ_U32(code + 1, 15); c->r[4] = 0x8C; JUMP_FLAGS(); cycles = 80; break;
    case 0x38: READ_U32(code + 4, 35); c->r[4] = 0x83; JUMP_FLAGS(); cycles = 115; break;
    case 0x39:
        yield = 1, yield_lr = entry + 41;
        c->r[2] = obj[0x83], c->r[4] = 0x83;
        ADDS(pc, 2);
        cycles = 75;
        break;
    case 0x3A: c->r[4] = 0x8C; cpsr = nz(cpsr, 0x8C); cycles = 10; break;
    case 0x3B: {
        uint32_t phase = mem.gameState[6];
        c->r[0] = phase, c->r[1] = b1;
        if (phase >= b1) c->r[2] = code[2];
        if (phase >= b1 && phase <= code[2]) {
            READ_U32(code + 3, 27);
            JUMP_FLAGS();
            cycles = 110;
        } else {
            ADDS(pc, 7);
            cycles = 29;
        }
        break;
    }
    case 0x3C:
        c->r[4] = emu_read32(emu, c->r[10] + 0x10);
        c->r[0] = b1, c->r[1] = code[2];
        ADDS(pc, 3);
        cycles = 30;
        break;
    case 0x3D: {
        uint32_t base = emu_read32(emu, c->r[10] + 0x10), got = mem.cutsceneRam[b1];
        c->r[4] = base, c->r[0] = got, c->r[1] = code[2];
        if (got == code[2]) {
            READ_U32(code + 3, 23);
            JUMP_FLAGS();
            cycles = 105;
        } else {
            ADDS(pc, 7);
            cycles = 40;
        }
        break;
    }
    case 0x3E:
        yield = 1, yield_lr = entry + 27;
        ADDS(pc, 3);
        cycles = 65;
        break;
    case 0x3F:
        READ_U32(code + 1 + idx, 21);
        JUMP_FLAGS();
        cycles = 95;
        break;
    case 0x40: case 0x41: c->r[0] = 0x200, c->r[1] = word60; ADDS(pc, 1); cycles = 22; break;
    case 0x45:
        yield = 1, yield_lr = entry + 25;
        c->r[1] = b1;
        ADDS(pc, 3);
        cycles = 85;
        break;
    case 0x4B:
        if (obj[0x14] == b1) {
            c->r[0] = b1, c->r[1] = obj[0x14];
            ADDS(pc, 6);
            cycles = 30;
        } else {
            READ_U32(code + 2, 23);
            JUMP_FLAGS();
            cycles = 100;
        }
        break;
    }
#undef READ_U32
#undef JUMP_FLAGS
#undef ADDS
    if (yield) {  /* bl NpcYieldScript: push {lr}; movs r0, #1; strb; pop {pc} */
        push_words(emu, sp - frame, &yield_lr, 1);
        c->r[14] = yield_lr;
        c->r[0] = 1;
    }
    c->r[6] = MUTATE(user) ? next ^ 2 : next;
    c->cpsr = cpsr;
    c->r[15] = ret;
    return cycles;
}

#define NPC9_OPS(X) \
    X(17) X(22) X(23) X(24) X(25) X(26) X(27) X(32) X(33) X(34) X(35) X(36) X(37) X(38) X(39) X(3A) X(3B) X(3C) \
    X(3D) X(3E) X(3F) X(40) X(41) X(45) X(4B)
#define NPC9_OP_FN(h) \
    static int hle_npc_op_##h(Emu* e, EmuCpu* c, void* u) { return npc9_op(e, c, u, 0x##h); }
NPC9_OPS(NPC9_OP_FN)

/* ---- the dispatchers 0x080A857C / 0x080A8598 ----
 * push {lr}; while the object is not waiting: r6 = script pc, call the handler
 * of [r6] (r0 = op * 4, r7 = the table entry, lr = the str after the call), then
 * store r6. The whole run is one call. An opcode with no C here (01, 03, 21,
 * 28..31, 42..44, 46..4A, >= 4C) declines the call: the RAM is put back first.
 * With every script in ROM, the RAM effects are then taken from the C's own
 * dispatcher (RomGbaNpcRunPrimary / Secondary). */
#define NPC_MAX_STEPS 64
#define NPC_RUN_FRAME 48u  /* dead stack a run can write */

static int npc_run_op(Emu* emu, EmuCpu* c, int op) {
    switch (op) {
#define NPC_CASE(h) case 0x##h: return hle_npc_op_##h(emu, c, NULL);
    NPC_OPS(NPC_CASE)
    NPC9_OPS(NPC_CASE)
#undef NPC_CASE
    default: return -1;
    }
}

static int npc_run(Emu* emu, EmuCpu* c, void* user, bool primary) {
    static uint8_t saved[0x40000];
    uint32_t entry = c->r[15], sp = c->r[13], ret = c->r[14], r5 = c->r[5], sl = c->r[10];
    uint32_t wait_off = primary ? 0x19 : 0x1F, pc_off = primary ? 0x50 : 0x5C;
    uint32_t after = entry + (primary ? 0x16 : 0x1A), table = emu_read32(emu, entry + (primary ? 0x50 : 0x34));
    uint8_t* ew = ewram_ptr(emu);
    uint8_t* stack = ram_ptr(emu, sp - NPC_RUN_FRAME, NPC_RUN_FRAME);
    if (!ew || !stack || (r5 & 3) || !npc_in_ewram(r5)) return -1;
    uint8_t stack_saved[NPC_RUN_FRAME];
    memcpy(saved, ew, sizeof saved);
    memcpy(stack_saved, stack, sizeof stack_saved);

    EmuCpu in = *c;
    int cycles = HLE_CYCLES_NPC_RUN, steps = 0;
    bool rom_only = true, waited = false;
    push_words(emu, sp, &ret, 1);
    c->r[13] = sp - 4;
    for (;;) {
        uint32_t w = emu_read8(emu, r5 + wait_off);
        c->r[0] = w;
        c->cpsr = nz(c->cpsr, w);
        if (w) {
            if (!primary) {  /* bl NpcWaitTimerStep */
                c->r[14] = entry + 0x23;
                c->r[15] = entry + 0x24;
                int k = hle_npc_wait(emu, c, NULL);
                if (k < 0) goto decline;
                cycles += k;
                waited = true;
            }
            break;
        }
        uint32_t pc = emu_read32(emu, r5 + pc_off);
        c->r[6] = pc;
        if (!primary) {
            c->cpsr = nz(c->cpsr, pc);
            if (!pc) break;
        }
        uint8_t op;
        if (steps == NPC_MAX_STEPS || !read_src(emu, pc, 1, &op, 1) || !(op < 0x17 || npc9_has(op) || (op > 0x17 && op <= 0x20)))
            goto decline;
        if (pc < 0x08000000u || pc >= 0x08000000u + NPC_ROM_SIZE - 0x500u) rom_only = false;
        /* flags in IWRAM would not be put back by a later decline */
        if (op >= 0x04 && op <= 0x07 && (emu_read32(emu, sl + 0x48) >> 24) != 0x02) goto decline;
        uint32_t handler = emu_read32(emu, table + 4u * op);
        if (!(handler & 1)) goto decline;
        c->r[0] = 4u * op;
        c->r[7] = handler;
        c->r[14] = after;
        c->r[15] = handler & ~1u;
        c->cpsr = nz(set_cv(c->cpsr, 0, !!(c->cpsr & EMU_CPSR_V)), 4u * op);
        int k = npc_run_op(emu, c, op);
        if (k < 0) goto decline;
        cycles += k + HLE_CYCLES_NPC_STEP;
        emu_write32(emu, r5 + pc_off, c->r[6]);
        ++steps;
    }
    c->r[13] = sp;
    c->r[15] = ret;

    if (rom_only && !waited) {
        struct RomNpcVmMemView mem = { 0 };
        NpcSpriteCtx sprite = { emu, r5 };
        struct RomNpcExtCallbacks ext = npc_ext(&sprite);
        mem.rom = npc_rom(emu), mem.romSize = NPC_ROM_SIZE;
        mem.ewram = ew, mem.ext = &ext, mem.isBlueMoon = npc_is_bm(emu);
        mem.flagsBaseAddr = emu_read32(emu, sl + 0x48);
        mem.gameState = ram_ptr(emu, emu_read32(emu, sl + 0x40), 8);
        mem.progress = ram_ptr(emu, emu_read32(emu, sl + 0x44), 0x10);
        mem.cutsceneRam = ram_ptr(emu, emu_read32(emu, sl + 0x10), 0x100);
        if (mem.rom && steps) {
            u8 unhandled = 0;
            memcpy(ew, saved, sizeof saved);
            u32 ran = primary ? RomGbaNpcRunPrimary(ew, r5, &mem, (u32) steps, &unhandled)
                              : RomGbaNpcRunSecondary(ew, r5, &mem, (u32) steps, &unhandled);
            if (ran != (u32) steps || unhandled != 0xFF) c->r[0] ^= 0x80000000u;  /* shows as a mismatch */
        }
    }
    if (MUTATE(user)) c->r[0] ^= 1;
    return cycles;

decline:
    memcpy(ew, saved, sizeof saved);
    memcpy(stack, stack_saved, sizeof stack_saved);
    *c = in;
    return -1;
}
static int hle_npc_run_primary(Emu* e, EmuCpu* c, void* u) { return npc_run(e, c, u, true); }
static int hle_npc_run_secondary(Emu* e, EmuCpu* c, void* u) { return npc_run(e, c, u, false); }

/* ---- 0x080A8D7C: push the NPC's cylinder if [r5] & 1, then [r5+0x54] = 0 ----
 * push {lr}; push {r5}; r8 = ~[+0x4C]; bl CylinderCol_Push(x, y, z, radius |
 * height << 8, [+0x60] & 4 ? 0 : mask, ~mask, r5 + 0x54); pop {r5}. r6, r7 and
 * r8 are not saved. */
typedef struct {
    Emu* emu;
    EmuCpu* c;
    uint32_t lr;
    int cycles;
} NpcPushCtx;

static void npc_cylinder(u32 x, u32 y, u32 z, u32 r3, u32 r4, u32 r5, u32 out, void* ctx) {
    NpcPushCtx* p = ctx;
    EmuCpu* c = p->c;
    c->r[0] = x, c->r[1] = y, c->r[2] = z, c->r[3] = r3;
    c->r[4] = r4, c->r[5] = r5, c->r[6] = out, c->r[8] = r5;
    c->r[14] = p->lr;
    p->cycles = hle_cylinder_push(p->emu, c, NULL);
}

static int hle_npc_push_collision(Emu* emu, EmuCpu* c, void* user) {
    uint32_t sp = c->r[13], ret = c->r[14], r5 = c->r[5], entry = c->r[15];
    uint8_t* ew = ewram_ptr(emu);
    if (!ew || !npc_in_ewram(r5)) return -1;
    uint32_t kind = emu_read8(emu, r5), count = emu_read32(emu, 0x0200B130u);
    if ((kind & 1) && count >= 32u && (int32_t) count < 0) return -1;  /* CylinderCol_Push declines it */

    push_words(emu, sp, &ret, 1);
    NpcPushCtx p = { emu, c, entry + 0x47, 0 };
    if (kind & 1) {
        push_words(emu, sp - 4, &r5, 1);
        c->r[13] = sp - 8;
        RomGbaNpcPushCollision(ew, r5, npc_cylinder, &p);
        if (p.cycles < 0) return -1;
        c->r[5] = r5;
        c->r[13] = sp;
    } else {
        RomGbaNpcPushCollision(ew, r5, npc_cylinder, &p);
        c->r[1] = 1;
    }
    c->r[0] = MUTATE(user) ? 1 : 0;
    c->cpsr = nz(c->cpsr, 0);
    c->r[15] = ret;
    return kind & 1 ? HLE_CYCLES_NPC_PUSH_COL + p.cycles : HLE_CYCLES_NPC_NO_PUSH;
}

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
    { "NpcRunPrimary", 0x080A857Cu, 0xC, 0x7E68B500u, hle_npc_run_primary, { 0x080A8596u }, false, true },
    { "NpcRunSecondary", 0x080A8598u, 0xC, 0x7FE8B500u, hle_npc_run_secondary, { 0x080A85BAu }, false, true },
    { "NpcOp17_SetCharSprite", 0x080A8880u, 0xC, 0x87A87870u, hle_npc_op_17, { 0x080A88B8u }, false, false },
    { "NpcOp22_SpritePause", 0x080A8946u, 0xC, 0x480AB500u, hle_npc_op_22, { 0x080A8956u }, false, false },
    { "NpcOp23_SpriteResume", 0x080A8958u, 0xC, 0x2080B500u, hle_npc_op_23, { 0x080A8970u }, false, false },
    { "NpcOp24_Nop", 0x080A897Cu, 0xC, 0xBD00B500u, hle_npc_op_24, { 0x080A897Eu }, false, false },
    { "NpcOp25_SetPropSprite", 0x080A8980u, 0xC, 0x87A87870u, hle_npc_op_25, { 0x080A8992u }, false, false },
    { "NpcOp26_ToggleFlag60Bit3", 0x080A8994u, 0xC, 0x6E292008u, hle_npc_op_26, { 0x080A899Eu }, false, false },
    { "NpcOp27_SetFlag60Bit4", 0x080A89A0u, 0xC, 0x6E292010u, hle_npc_op_27, { 0x080A89AAu }, false, false },
    { "NpcOp32_SetAuxScript", 0x080A8AD8u, 0xC, 0x1C70B500u, hle_npc_op_32, { 0x080A8AE4u }, false, false },
    { "NpcOp33_AuxWait", 0x080A8AE6u, 0xC, 0x2000B500u, hle_npc_op_33, { 0x080A8AF6u }, false, false },
    { "NpcOp34_AuxStop", 0x080A8AF8u, 0xC, 0x65E82000u, hle_npc_op_34, { 0x080A8B00u }, false, false },
    { "NpcOp35_CallState10", 0x080A8B02u, 0xC, 0x248CB500u, hle_npc_op_35, { 0x080A8B2Eu }, false, false },
    { "NpcOp36_Call", 0x080A8B30u, 0xC, 0x248CB500u, hle_npc_op_36, { 0x080A8B40u }, false, false },
    { "NpcOp37_CallWalk", 0x080A8B42u, 0xC, 0x248CB500u, hle_npc_op_37, { 0x080A8B80u }, false, false },
    { "NpcOp38_CallEx", 0x080A8B82u, 0xC, 0x248CB500u, hle_npc_op_38, { 0x080A8BA6u }, false, false },
    { "NpcOp39_WalkRel", 0x080A8BA8u, 0xC, 0x7870B500u, hle_npc_op_39, { 0x080A8BD2u }, false, false },
    { "NpcOp3A_Return", 0x080A8BD4u, 0xC, 0x592E248Cu, hle_npc_op_3A, { 0x080A8BD8u }, false, false },
    { "NpcOp3B_IfStoryPhase", 0x080A8BDAu, 0xC, 0x4650B500u, hle_npc_op_3B, { 0x080A8BFAu }, false, false },
    { "NpcOp3C_SetCsByte", 0x080A8BFCu, 0xC, 0x4654B500u, hle_npc_op_3C, { 0x080A8C0Au }, false, false },
    { "NpcOp3D_IfCsByte", 0x080A8C0Cu, 0xC, 0x4654B500u, hle_npc_op_3D, { 0x080A8C24u, 0x080A8C28u }, false, false },
    { "NpcOp3E_State14", 0x080A8C2Au, 0xC, 0x2014B580u, hle_npc_op_3E, { 0x080A8C46u }, false, false },
    { "NpcOp3F_Switch", 0x080A8C48u, 0xC, 0x3601B500u, hle_npc_op_3F, { 0x080A8C5Eu }, false, false },
    { "NpcOp40_ClearFlag60Bit9", 0x080A8C60u, 0xC, 0x2020B500u, hle_npc_op_40, { 0x080A8C6Eu }, false, false },
    { "NpcOp41_SetFlag60Bit9", 0x080A8C70u, 0xC, 0x2020B500u, hle_npc_op_41, { 0x080A8C7Eu }, false, false },
    { "NpcOp45_State18", 0x080A8CD4u, 0xC, 0x2018B580u, hle_npc_op_45, { 0x080A8CEEu }, false, false },
    { "NpcOp4B_IfFacingNe", 0x080A8D42u, 0xC, 0x7870B500u, hle_npc_op_4B, { 0x080A8D4Eu, 0x080A8D5Au }, false, false },
    { "NpcPushCollision", 0x080A8D7Cu, 0xC, 0x7828B500u, hle_npc_push_collision, { 0x080A8DC8u }, false, true },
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

/* C-4 batch 2c fuzz: a fake toolkit (sl) with its own cutscene RAM, game state
 * and progress block, scripts in the script area and, for the dispatchers, real
 * cartridge bytes that parse as a script. */
#define F_TK     0x020234A0u  /* 0x50 */
#define F_CS     0x02023600u  /* 0x100 */
#define F_GS     0x02023700u  /* 0x10 */
#define F_PROG   0x02023710u  /* 0x10 */

static const uint8_t g_fuzz_ops[] = { 0x02, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E,
                                      0x0F, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A,
                                      0x1C, 0x1D, 0x1F, 0x22, 0x23, 0x25, 0x26, 0x27, 0x32, 0x33, 0x34, 0x35,
                                      0x36, 0x37, 0x38, 0x39, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x40, 0x45, 0x4B };

static uint32_t fuzz_len(int op) { return npc9_has(op) ? npc9_len(op) : npc_op_len(op); }

/* A ROM address whose bytes run through at least two hooked opcodes to a yield
 * (or, for the aux script, a wait or stop), jumps not followed. 0 if none found. */
static uint32_t fuzz_rom_script(Emu* emu, bool primary) {
    for (int tries = 0; tries < 400; ++tries) {
        uint32_t at = 0x08000000u + frand() % 0x700000u, p = at;
        for (int k = 0; k < 8; ++k) {
            int op = (int) emu_read8(emu, p);
            bool end = primary ? op == 0x00 || op == 0x10 || op == 0x11 || op == 0x15 || op == 0x3E || op == 0x45
                               : op == 0x33 || op == 0x34;
            if (end) {
                if (k >= 1) return at;
                break;
            }
            if (!npc9_has(op) && !(op > 0 && op <= 0x20 && op != 3)) break;
            /* no jumps, returns or ops the asm would loop on (24 does not advance, 34 ends at pc 0) */
            if (op == 0x01 || op == 0x02 || op == 0x04 || op == 0x05 || op == 0x24 || op == 0x34 || op == 0x36 ||
                op == 0x38 || op == 0x3A || op == 0x3B || op == 0x3D || op == 0x3F || op == 0x4B)
                break;
            p += fuzz_len(op);
        }
    }
    return 0;
}

/* operands that keep the flag ids and the jump targets usable */
static void fuzz_operands(Emu* emu, uint32_t pc, int op, uint32_t sl) {
    uint32_t len = op == 0x3F ? 41 : fuzz_len(op);
    for (uint32_t i = 1; i < len; ++i) emu_write8(emu, pc + i, (uint8_t) (frand() % 4 ? frand() % 8 : frand()));
    emu_write8(emu, pc, (uint8_t) op);
    uint32_t target = F_SCRIPT + 0x80 + frand() % 0x60;
    if (op >= 0x04 && op <= 0x07) {
        uint32_t id = frand() % 0x400u;
        put(emu, pc + 1, id, 2);
        emu_write8(emu, emu_read32(emu, sl + 0x48) + (id >> 3), (uint8_t) frand());
    }
    if (op == 0x02 || op == 0x36) put(emu, pc + 1, target, 4);
    if (op == 0x04 || op == 0x05 || op == 0x3B || op == 0x3D) put(emu, pc + 3, target, 4);
    if (op == 0x38) put(emu, pc + 4, target, 4);
    if (op == 0x4B) put(emu, pc + 2, target, 4);
    if (op == 0x32 || op == 0x35) put(emu, pc + 1, target, 4);
    if (op == 0x37) put(emu, pc + 5, target, 4);
    if (op == 0x3F)
        for (int k = 0; k < 10; ++k) put(emu, pc + 1 + 4u * (uint32_t) k, F_SCRIPT + 0x80 + frand() % 0x60, 4);
    if (op == 0x17 && frand() % 4) {  /* a character id from the game's table */
        uint32_t tbl = npc_is_bm(emu) ? 0x080A8068u : 0x080A805Cu;
        emu_write8(emu, pc + 1, (uint8_t) emu_read8(emu, tbl + 3 * (frand() % 40)));
    }
}

/* true: the name was one of this half's and its inputs are set */
static bool fuzz_npc9(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    bool run = !strncmp(n, "NpcRun", 6), push = !strcmp(n, "NpcPushCollision");
    int op = -1;
    if (!strncmp(n, "NpcOp", 5)) op = (int) strtol(n + 5, NULL, 16);
    if (!run && !push && !(op >= 0 && npc9_has(op))) return false;

    /* the fake toolkit: cutscene RAM, game state, progress, the real flags */
    for (uint32_t i = 0; i < 0x50; i += 4) emu_write32(emu, F_TK + i, 0);
    emu_write32(emu, F_TK + 0x10, F_CS);
    emu_write32(emu, F_TK + 0x40, F_GS);
    emu_write32(emu, F_TK + 0x44, F_PROG);
    emu_write32(emu, F_TK + 0x48, emu_read32(emu, sl + 0x48));
    for (uint32_t i = 0; i < 0x100; i += 4) emu_write32(emu, F_CS + i, frand() & 0x07070707u);
    for (uint32_t i = 0; i < 0x20; i += 4) emu_write32(emu, F_GS + i, frand() & 0x07070707u);
    for (uint32_t i = 0x40; i < 0x100; i += 4) emu_write32(emu, F_SCRIPT + i, frand());
    c->r[10] = F_TK;

    if (push) {
        if (frand() % 4) emu_write8(emu, F_NPC, (uint8_t) (frand() | 1));
        emu_write32(emu, 0x0200B130u, frand() % 8 ? frand() % 34 : frand());
        if (frand() % 16 == 0) c->r[5] = F_NPC + 1 + frand() % 3;
        return true;
    }
    if (run) {
        bool primary = !strcmp(n, "NpcRunPrimary");
        uint32_t wait = primary ? F_NPC + 0x19 : F_NPC + 0x1F, start = F_SCRIPT;
        emu_write8(emu, wait, frand() % 16 ? 0 : (uint8_t) (1 + frand() % 3));
        put(emu, F_NPC + 0x22, 1 + frand() % 3, 2);
        emu_write8(emu, F_NPC + 2, (uint8_t) (16 * (frand() % 7)));  /* the sprite state inside the object */
        /* the script area: a few opcodes over a fill of ends, which the jump targets
         * hit too. Nothing the asm would loop on: a declined call must return. */
        uint8_t end = primary ? 0x00 : 0x34;
        for (uint32_t i = 0; i < 0x100; ++i) emu_write8(emu, F_SCRIPT + i, end);
        uint32_t pc = F_SCRIPT;
        for (int k = (int) (frand() % 5); k > 0 && pc < F_SCRIPT + 0x40; --k) {
            int o = g_fuzz_ops[frand() % sizeof g_fuzz_ops];
            if (o == 0x3F || (primary && o == 0x34)) o = 0x08;
            if (!primary && (o == 0x10 || o == 0x11 || o == 0x15 || o == 0x35 || o == 0x37 || o == 0x39)) o = 0x26;
            fuzz_operands(emu, pc, o, sl);
            pc += fuzz_len(o);
        }
        if (frand() % 16 == 0) {  /* an opcode with no C (IfTournamentRound): declined */
            for (uint32_t i = 1; i < 7; ++i) emu_write8(emu, pc + i, end);
            emu_write8(emu, pc, 0x42);
        }
        if (frand() % 2) {
            uint32_t rom = fuzz_rom_script(emu, primary);
            if (rom) start = rom;
        }
        if (!primary && frand() % 16 == 0) start = 0;
        put(emu, F_NPC + (primary ? 0x50 : 0x5C), start, 4);
        if (frand() % 32 == 0) c->r[5] = F_NPC + 1 + frand() % 3;  /* declined */
        return true;
    }
    if (frand() % 8 == 0) c->r[5] = F_NPC + 1 + frand() % 3;  /* unaligned: the RomGba forms rotate as the asm */
    uint32_t pc = F_SCRIPT + frand() % 16;
    fuzz_operands(emu, pc, op, sl);
    if (frand() % 16 == 0 && op != 0x3F) pc = 0x08000000u + frand() % 0x700000u;
    c->r[6] = pc;
    if (op == 0x3F) emu_write8(emu, F_PROG + 0x0C, (uint8_t) (frand() % 10));
    if (op == 0x3B && frand() % 2) {
        uint32_t lo = frand() % 6;
        emu_write8(emu, pc + 1, (uint8_t) lo);
        emu_write8(emu, pc + 2, (uint8_t) (lo + frand() % 4));
        emu_write8(emu, F_GS + 6, (uint8_t) (frand() % 10));
    }
    if (op == 0x3D && frand() % 2) emu_write8(emu, F_CS + emu_read8(emu, pc + 1), (uint8_t) emu_read8(emu, pc + 2));
    if (op == 0x4B && frand() % 2) emu_write8(emu, c->r[5] + 0x14, (uint8_t) emu_read8(emu, pc + 1));
    return true;
}

void hle_fuzz_npc_vm(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    for (uint32_t i = 0; i < NPC_SIZE; i += 4) emu_write32(emu, F_NPC + i, frand());
    for (uint32_t i = 0; i < 0x40; i += 4) emu_write32(emu, F_SCRIPT + i, frand());
    c->r[5] = F_NPC;
    if (fuzz_npc9(emu, n, c, sl)) return;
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
        /* a flag id: small mostly (the story flags); one in four past the flag bytes (declined before cprep7 A1) */
        bool writes = !strncmp(n, "NpcOp06", 7) || !strncmp(n, "NpcOp07", 7);  /* writers: stay within 0x400 bytes */
        uint32_t id = frand() % 4 ? (frand() % 4 ? frand() % 0x400u : frand() % NPC_FLAG_IDS)
                                  : NPC_FLAG_IDS + frand() % (writes ? 0x2000u : 0x10000u - NPC_FLAG_IDS);
        put(emu, pc + 1, id, 2);
        if (id < NPC_FLAG_IDS)
            emu_write8(emu, emu_read32(emu, sl + 0x48) + (id >> 3), (uint8_t) (frand() % 2 ? frand() : frand() % 2 ? 0xFF : 0));
    }
    if ((!strncmp(n, "NpcOp1D", 7) || !strncmp(n, "NpcOp1E", 7)) && frand() % 4) put(emu, pc + 1, frand() % 40, 1);
}
