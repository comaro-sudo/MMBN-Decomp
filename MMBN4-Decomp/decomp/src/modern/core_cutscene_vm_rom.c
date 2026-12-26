#include "modern_api.h"

/*
 * core_cutscene_vm_rom.c
 *
 * ROM-traced 4-Thread Cutscene Script VM (0x0802BD10..0x0802D093, jump table
 * BN4_CUTSCENE_COMMANDS dat_0802C140: 103 entries 0x00..0x66) from MMBN4 (RS/BM) code_02.s.
 *
 * Pure leaf lifecycle & bit-flag helpers:
 *   - 0x0802BD10 (BN4_START_CUTSCENE): RomCutsceneStart (pure leaf; 0x84B state)
 *   - 0x0802BD54: RomCutsceneEndAndClearProgress (pure leaf)
 *   - 0x0802BD74: RomCutsceneEnd (pure leaf)
 *   - 0x0802BD90: RomCutsceneFinishIfEnded (pure leaf)
 *   - 0x0802BDA2: RomCutsceneIsActive (pure leaf; CPSR Z=1 when 0)
 *   - 0x0802D064: RomCutsceneSetWaitBit (pure leaf)
 *   - 0x0802D074: RomCutsceneClearWaitBit (pure leaf)
 *   - 0x0802D084: RomCutsceneTestWaitBit (pure leaf; CPSR Z)
 *   - 0x0802CFF2: RomCutsceneStepFrame (4-thread dispatcher loop)
 *
 * Opcode table dat_0802C140 (0x00..0x66):
 *   TRACED (32 pure/wait/thread/flag/RAM opcodes):
 *     0x00 0x0802C3C8 End (calls 0x0802BD74, returns 0)
 *     0x01 0x0802C3D2 EndClearProgress (calls 0x0802BD54, returns 0)
 *     0x02 0x0802C3DC WaitFramesU8 (per-thread +0x0C[tid], waitBit tid)
 *     0x03 0x0802C428 WaitFramesU16 (per-thread +0x14[tid*2], waitBit tid+4)
 *     0x08 0x0802C4DE WaitCamBusy13 (waits while +0x13 != 0)
 *     0x09 0x0802C4F0 WaitRegEq (waits until vm[b1] == b2)
 *     0x0A 0x0802C50E WaitThreadIdle (waits until *u32[vm+b1] == 0x10)
 *     0x0D 0x0802C54E WaitFlagSet (TestEventFlag)
 *     0x0E 0x0802C568 WaitFlagClear (TestEventFlag)
 *     0x10 0x0802C594 Yield (pure leaf, returns 0)
 *     0x11 0x0802C598 SpawnThread (sets thread pc + clears wait bits tid & tid+4)
 *     0x12 0x0802C5C4 KillThread (sets thread pc = dat_0802C2DC)
 *     0x13 0x0802C5DC SetSkipTarget38 (+0x38 = u32)
 *     0x14..0x1A: shared map-script ops 0x01..0x07 (Jump, ProgressRange, FlagSet/Clear/Range, MemEq)
 *     0x1B 0x0802C5EC JumpIfRegEq (vm[b1] == b2 -> u32[+3] else +7)
 *     0x25..0x30: shared map-script ops 0x1B..0x21, 0x24..0x28 (Gs12_13, Set/ClearFlag/Range/List, WriteMem, WriteGs, WriteProgress)
 *
 *   SKIPPED (71 opcodes calling external game subsystems):
 *     0x04..0x07 (dialogue/NPC/fade waits: 0x08053918, 0x080A6F4C, 0x080A6E38, 0x08005B7C)
 *     0x0B..0x0C, 0x0F (ScreenEffect/Camera/Overlay waits)
 *     0x1C..0x24 (Item/ChipPack/MapCollision/FadeStart)
 *     0x31..0x66 (TileAnim, Dialogue/TextArchive, NPC spawn/move, Sound/Music, Tournament, Shop, World, WriteChipKey)
 */

#define ROM_CUTSCENE_IDLE_ADDR 0x0802C2DCu

static u16 CsReadU16(const struct RomCutsceneVmRam *vm, u32 off)
{
    return (u16)((u16)vm->raw[off] | ((u16)vm->raw[off + 1u] << 8));
}

static void CsWriteU16(struct RomCutsceneVmRam *vm, u32 off, u16 val)
{
    vm->raw[off]      = (u8)(val & 0xFFu);
    vm->raw[off + 1u] = (u8)((val >> 8) & 0xFFu);
}

static u32 CsReadU32(const struct RomCutsceneVmRam *vm, u32 off)
{
    return ((u32)vm->raw[off]) |
           ((u32)vm->raw[off + 1u] << 8) |
           ((u32)vm->raw[off + 2u] << 16) |
           ((u32)vm->raw[off + 3u] << 24);
}

static void CsWriteU32(struct RomCutsceneVmRam *vm, u32 off, u32 val)
{
    vm->raw[off]      = (u8)(val & 0xFFu);
    vm->raw[off + 1u] = (u8)((val >> 8) & 0xFFu);
    vm->raw[off + 2u] = (u8)((val >> 16) & 0xFFu);
    vm->raw[off + 3u] = (u8)((val >> 24) & 0xFFu);
}

static const u8 *CsResolveRom(const struct RomMapScriptMemView *mem, u32 gbaAddr)
{
    static const u8 s_idle_bytecode[1] = { 0x10u }; /* dat_0802C2DC: 0x10 Yield */
    if (gbaAddr == ROM_CUTSCENE_IDLE_ADDR) {
        return s_idle_bytecode;
    }
    if (!mem || !mem->rom || gbaAddr < 0x08000000u) {
        return 0;
    }
    if ((gbaAddr - 0x08000000u) >= mem->romSize) {
        return 0;
    }
    return &mem->rom[gbaAddr - 0x08000000u];
}

/* 0x0802BD10 (BN4_START_CUTSCENE): zero 0x84B state and arm thread 0 */
void RomCutsceneStart(struct RomCutsceneVmRam *vm, u32 scriptAddr, u32 arg)
{
    u32 i;
    if (!vm) {
        return;
    }
    for (i = 0u; i < 0x84u; i++) {
        vm->raw[i] = 0u;
    }
    CsWriteU32(vm, 0x1Cu, scriptAddr);
    CsWriteU32(vm, 0x40u, scriptAddr);
    CsWriteU32(vm, 0x04u, arg);
    CsWriteU32(vm, 0x20u, ROM_CUTSCENE_IDLE_ADDR);
    CsWriteU32(vm, 0x24u, ROM_CUTSCENE_IDLE_ADDR);
    CsWriteU32(vm, 0x28u, ROM_CUTSCENE_IDLE_ADDR);
    CsWriteU32(vm, 0x30u, 0x02030000u);
    CsWriteU32(vm, 0x34u, 0x0802BD44u);
}

/* 0x0802BD74: end cutscene (thread 0 = 1, threads 1..3 = idle, skipTarget38 = 0) */
void RomCutsceneEnd(struct RomCutsceneVmRam *vm)
{
    if (!vm) {
        return;
    }
    CsWriteU32(vm, 0x1Cu, 1u);
    CsWriteU32(vm, 0x20u, ROM_CUTSCENE_IDLE_ADDR);
    CsWriteU32(vm, 0x24u, ROM_CUTSCENE_IDLE_ADDR);
    CsWriteU32(vm, 0x28u, ROM_CUTSCENE_IDLE_ADDR);
    CsWriteU32(vm, 0x38u, 0u);
}

/* 0x0802BD54: end cutscene and zero progress[+0x26] & progress[+0x28] (u16 each) */
void RomCutsceneEndAndClearProgress(struct RomCutsceneVmRam *vm, u8 *progress)
{
    RomCutsceneEnd(vm);
    if (progress) {
        progress[0x26] = 0u;
        progress[0x27] = 0u;
        progress[0x28] = 0u;
        progress[0x29] = 0u;
    }
}

/* 0x0802BD90: finalize ended cutscene (if thread0 == 1, clear thread0 & rootScript40) */
void RomCutsceneFinishIfEnded(struct RomCutsceneVmRam *vm)
{
    if (!vm) {
        return;
    }
    if (CsReadU32(vm, 0x1Cu) == 1u) {
        CsWriteU32(vm, 0x1Cu, 0u);
        CsWriteU32(vm, 0x40u, 0u);
    }
}

/* 0x0802BDA2: returns thread0 PC (nonzero if active; CPSR Z=1 when 0) */
u32 RomCutsceneIsActive(const struct RomCutsceneVmRam *vm)
{
    return vm ? CsReadU32(vm, 0x1Cu) : 0u;
}

/* 0x0802D064: pure leaf set wait bit in u32[+0x2C] */
void RomCutsceneSetWaitBit(struct RomCutsceneVmRam *vm, u32 bit)
{
    if (vm && bit < 32u) {
        CsWriteU32(vm, 0x2Cu, CsReadU32(vm, 0x2Cu) | (1u << bit));
    }
}

/* 0x0802D074: pure leaf clear wait bit in u32[+0x2C] */
void RomCutsceneClearWaitBit(struct RomCutsceneVmRam *vm, u32 bit)
{
    if (vm && bit < 32u) {
        CsWriteU32(vm, 0x2Cu, CsReadU32(vm, 0x2Cu) & ~(1u << bit));
    }
}

/* 0x0802D084: pure leaf test wait bit in u32[+0x2C] */
u32 RomCutsceneTestWaitBit(const struct RomCutsceneVmRam *vm, u32 bit)
{
    if (!vm || bit >= 32u) {
        return 0u;
    }
    return ((CsReadU32(vm, 0x2Cu) & (1u << bit)) != 0u) ? 1u : 0u;
}

/* 0x0802C3DC: op 0x02 WaitFramesU8 (signed countdown, completes when < 0) */
u32 RomCsOp02_WaitFramesU8(struct RomCutsceneVmRam *vm, const u8 *code, u32 *ioPc)
{
    u8 tid = vm->raw[0x12];
    s32 rem;
    if (RomCutsceneTestWaitBit(vm, tid) == 0u) {
        u8 regOff = RomMapScriptReadU8(code, 1u);
        u8 val = (regOff == 0xFFu) ? RomMapScriptReadU8(code, 2u) : vm->raw[regOff];
        RomCutsceneSetWaitBit(vm, tid);
        vm->raw[0x0Cu + tid] = val;
    }
    rem = (s32)(u32)vm->raw[0x0Cu + tid] - 1;
    vm->raw[0x0Cu + tid] = (u8)rem;
    if (rem >= 0) {
        return 0u;
    }
    RomCutsceneClearWaitBit(vm, tid);
    *ioPc += 3u;
    return 1u;
}

/* 0x0802C428: op 0x03 WaitFramesU16 (signed countdown, completes when < 0) */
u32 RomCsOp03_WaitFramesU16(struct RomCutsceneVmRam *vm, const u8 *code, u32 *ioPc)
{
    u8 tid = vm->raw[0x12];
    u32 slotOff = 0x14u + ((u32)tid << 1);
    s32 rem;
    if (RomCutsceneTestWaitBit(vm, (u32)tid + 4u) == 0u) {
        u8 regOff = RomMapScriptReadU8(code, 1u);
        u16 val = (regOff == 0xFFu) ? RomMapScriptReadU16(code, 2u) : CsReadU16(vm, regOff);
        RomCutsceneSetWaitBit(vm, (u32)tid + 4u);
        CsWriteU16(vm, slotOff, val);
    }
    rem = (s32)(u32)CsReadU16(vm, slotOff) - 1;
    CsWriteU16(vm, slotOff, (u16)rem);
    if (rem >= 0) {
        return 0u;
    }
    RomCutsceneClearWaitBit(vm, (u32)tid + 4u);
    *ioPc += 4u;
    return 1u;
}

/* 0x0802CFF2: 4-thread cutscene VM frame stepper.
 * Runs threads 0..3 (+0x1C..+0x28). If skipPressed != 0 and skipTarget38 != 0,
 * jumps thread 0 to skipTarget38 and clears skipTarget38.
 * Returns total traced opcodes executed; *outUnhandledOp = 0xFF if clean. */
u32 RomCutsceneStepFrame(struct RomCutsceneVmRam *vm,
                         const struct RomMapScriptMemView *mem,
                         u8 skipPressed,
                         u32 maxStepsPerThread,
                         u8 *outUnhandledOp)
{
    u32 totalSteps = 0u;
    u32 tid;

    if (outUnhandledOp) {
        *outUnhandledOp = 0xFFu;
    }
    if (!vm || !mem) {
        return 0u;
    }

    for (tid = 0u; tid < 4u; tid++) {
        u32 slotOff = 0x1Cu + (tid << 2);
        u32 pc = CsReadU32(vm, slotOff);
        u32 steps = 0u;

        vm->raw[0x12] = (u8)tid;
        if (pc == 0u || pc == 1u) {
            continue;
        }

        while (steps < maxStepsPerThread) {
            const u8 *code = CsResolveRom(mem, pc);
            u8 op;
            u32 cont = 0u;

            if (!code) {
                break;
            }
            op = code[0];
            steps++;
            totalSteps++;

            switch (op) {
            case 0x00u: /* 0x0802C3C8: End */
                RomCutsceneEnd(vm);
                cont = 0u;
                break;
            case 0x01u: /* 0x0802C3D2: EndClearProgress */
                RomCutsceneEndAndClearProgress(vm, mem->progress);
                cont = 0u;
                break;
            case 0x02u: cont = RomCsOp02_WaitFramesU8(vm, code, &pc); break;
            case 0x03u: cont = RomCsOp03_WaitFramesU16(vm, code, &pc); break;
            case 0x08u: /* 0x0802C4DE: WaitCamBusy13 */
                if (vm->raw[0x13] == 0u) { pc += 1u; cont = 1u; } else { cont = 0u; }
                break;
            case 0x09u: /* 0x0802C4F0: WaitRegEq */
                if (vm->raw[RomMapScriptReadU8(code, 1u)] == RomMapScriptReadU8(code, 2u)) {
                    pc += 3u; cont = 1u;
                } else {
                    cont = 0u;
                }
                break;
            case 0x0Au: { /* 0x0802C50E: WaitThreadIdle */
                u32 tpc = CsReadU32(vm, RomMapScriptReadU8(code, 1u));
                const u8 *tc = CsResolveRom(mem, tpc);
                if (tc && tc[0] == 0x10u) { pc += 2u; cont = 1u; } else { cont = 0u; }
                break;
            }
            case 0x0Du: /* 0x0802C54E: WaitFlagSet */
                if (mem->eventFlags && RomEventFlagTest(mem->eventFlags, RomMapScriptReadU16(code, 1u)) != 0u) {
                    pc += 3u; cont = 1u;
                } else {
                    cont = 0u;
                }
                break;
            case 0x0Eu: /* 0x0802C568: WaitFlagClear */
                if (!mem->eventFlags || RomEventFlagTest(mem->eventFlags, RomMapScriptReadU16(code, 1u)) == 0u) {
                    pc += 3u; cont = 1u;
                } else {
                    cont = 0u;
                }
                break;
            case 0x10u: /* 0x0802C594: Yield */
                cont = 0u;
                break;
            case 0x11u: { /* 0x0802C598: SpawnThread */
                u8 tOff = RomMapScriptReadU8(code, 1u);
                u32 newPc = RomMapScriptReadU32(code, 2u);
                u32 childTid = ((u32)tOff - 0x1Cu) >> 2;
                CsWriteU32(vm, tOff, newPc);
                RomCutsceneClearWaitBit(vm, childTid);
                RomCutsceneClearWaitBit(vm, childTid + 4u);
                pc += 6u;
                cont = 1u;
                break;
            }
            case 0x12u: /* 0x0802C5C4: KillThread */
                CsWriteU32(vm, RomMapScriptReadU8(code, 1u), ROM_CUTSCENE_IDLE_ADDR);
                pc += 2u;
                cont = 1u;
                break;
            case 0x13u: /* 0x0802C5DC: SetSkipTarget38 */
                CsWriteU32(vm, 0x38u, RomMapScriptReadU32(code, 1u));
                pc += 5u;
                cont = 1u;
                break;
            case 0x14u: cont = RomMsOp01_Jump(code, &pc); break;
            case 0x15u: cont = RomMsOp02_JumpIfProgressInRange(code, mem->gameState ? mem->gameState[0x06] : 0u, &pc); break;
            case 0x16u: cont = RomMsOp03_JumpIfFlagSet(code, (const struct RomMapScriptVmRam *)vm, mem->eventFlags, &pc); break;
            case 0x17u: cont = RomMsOp04_JumpIfFlagRangeAllSet(code, mem->eventFlags, &pc); break;
            case 0x18u: cont = RomMsOp05_JumpIfFlagClear(code, (const struct RomMapScriptVmRam *)vm, mem->eventFlags, &pc); break;
            case 0x19u: cont = RomMsOp06_JumpIfFlagRangeNotAllSet(code, mem->eventFlags, &pc); break;
            case 0x1Au: cont = RomMsOp07_JumpIfMemEq(code, mem, &pc); break;
            case 0x1Bu: /* 0x0802C5EC: JumpIfRegEq */
                if (vm->raw[RomMapScriptReadU8(code, 1u)] == RomMapScriptReadU8(code, 2u)) {
                    pc = RomMapScriptReadU32(code, 3u);
                } else {
                    pc += 7u;
                }
                cont = 1u;
                break;
            case 0x25u: cont = RomMsOp1B_SetGs12_13(code, mem->gameState, &pc); break;
            case 0x26u: cont = RomMsOp1C_SetFlag(code, (const struct RomMapScriptVmRam *)vm, mem->eventFlags, &pc); break;
            case 0x27u: cont = RomMsOp1D_ClearFlag(code, (const struct RomMapScriptVmRam *)vm, mem->eventFlags, &pc); break;
            case 0x28u: cont = RomMsOp1E_SetFlagRange(code, mem->eventFlags, &pc); break;
            case 0x29u: cont = RomMsOp1F_ClearFlagRange(code, mem->eventFlags, &pc); break;
            case 0x2Au: cont = RomMsOp20_SetFlagList(code, mem, &pc); break;
            case 0x2Bu: cont = RomMsOp21_ClearFlagList(code, mem, &pc); break;
            case 0x2Cu: cont = RomMsOp24_WriteMemU8(code, mem, &pc); break;
            case 0x2Du: cont = RomMsOp25_WriteMemU16(code, mem, &pc); break;
            case 0x2Eu: cont = RomMsOp26_WriteMemU32(code, mem, &pc); break;
            case 0x2Fu: cont = RomMsOp27_WriteGsU8(code, mem->gameState, &pc); break;
            case 0x30u: cont = RomMsOp28_WriteProgressU8(code, mem->progress, &pc); break;
            default:
                if (outUnhandledOp) {
                    *outUnhandledOp = op;
                }
                cont = 0u;
                break;
            }

            if (cont == 0u) {
                break;
            }
        }

        /* ROM: only write back pc if slot was not set to 1 (ended) */
        if (CsReadU32(vm, slotOff) != 1u) {
            CsWriteU32(vm, slotOff, pc);
        }
    }

    /* ROM: if skip button (SELECT, bit 2) pressed and skipTarget38 != 0 */
    if (skipPressed != 0u) {
        u32 skipTarget = CsReadU32(vm, 0x38u);
        if (skipTarget != 0u) {
            CsWriteU32(vm, 0x1Cu, skipTarget);
            CsWriteU32(vm, 0x38u, 0u);
        }
    }

    return totalSteps;
}
