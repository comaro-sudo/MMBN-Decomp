#include "core_ewram_rom.h"
#include <string.h>

/*
 * core_cutscene_vm_rom.c
 *
 * ROM-traced 4-Thread Cutscene Script VM (0x0802BD10..0x0802D093, jump table
 * BN4_CUTSCENE_COMMANDS dat_0802C140: 103 entries 0x00..0x66) from MMBN4 (RS/BM) code_02.s.
 *
 * Pure leaf lifecycle & bit-flag helpers (BM addresses = RS + 4):
 *   - 0x0802BD10 (BN4_START_CUTSCENE): RomCutsceneStart (pure leaf; 0x84B state; RS/BM)
 *   - 0x0802BD54: RomCutsceneEndAndClearProgress (pure leaf; RS/BM)
 *   - 0x0802BD74: RomCutsceneEnd (pure leaf; RS/BM)
 *   - 0x0802BD90: RomCutsceneFinishIfEnded (pure leaf)
 *   - 0x0802BDA2: RomCutsceneIsActive (pure leaf; CPSR Z=1 when 0)
 *   - 0x0802D064: RomCutsceneSetWaitBit (pure leaf)
 *   - 0x0802D074: RomCutsceneClearWaitBit (pure leaf)
 *   - 0x0802D084: RomCutsceneTestWaitBit (pure leaf; CPSR Z)
 *   - 0x0802CFF2: RomCutsceneStepFrame (4-thread dispatcher loop + optional 0x0802BE0C callback)
 *
 * Standalone factored opcode handlers (cprep3 A2):
 *   - 0x0802C3C8  RomCsOp00_End
 *   - 0x0802C3D2  RomCsOp01_EndClearProgress
 *   - 0x0802C3DC  RomCsOp02_WaitFramesU8
 *   - 0x0802C428  RomCsOp03_WaitFramesU16
 *   - 0x0802C4DE  RomCsOp08_WaitCamBusy13
 *   - 0x0802C4F0  RomCsOp09_WaitRegEq
 *   - 0x0802C50E  RomCsOp0A_WaitThreadIdle
 *   - 0x0802C54E  RomCsOp0D_WaitFlagSet
 *   - 0x0802C568  RomCsOp0E_WaitFlagClear
 *   - 0x0802C594  RomCsOp10_Yield
 *   - 0x0802C598  RomCsOp11_SpawnThread
 *   - 0x0802C5C4  RomCsOp12_KillThread
 *   - 0x0802C5DC  RomCsOp13_SetSkipTarget38
 *   - 0x0802C5EC  RomCsOp1B_JumpIfRegEq
 */

#define ROM_CUTSCENE_IDLE_ADDR_RS   0x0802C2DCu
#define ROM_CUTSCENE_IDLE_ADDR_BM   0x0802C2E0u
#define ROM_CUTSCENE_INIT34_ADDR_RS 0x0802BD44u
#define ROM_CUTSCENE_INIT34_ADDR_BM 0x0802BD48u

static u32 CsIdleAddr(u8 isBlueMoon)
{
    return (isBlueMoon != 0u) ? ROM_CUTSCENE_IDLE_ADDR_BM : ROM_CUTSCENE_IDLE_ADDR_RS;
}

static u32 CsInit34Addr(u8 isBlueMoon)
{
    return (isBlueMoon != 0u) ? ROM_CUTSCENE_INIT34_ADDR_BM : ROM_CUTSCENE_INIT34_ADDR_RS;
}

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

static u16 CsArmLdrhVm(const struct RomCutsceneVmRam *vm, u8 off)
{
    u32 aligned = (u32)off & ~1u;
    u16 hw;
    if (!vm || aligned + 1u >= 0x84u) {
        return 0u;
    }
    hw = (u16)((u16)vm->raw[aligned] | ((u16)vm->raw[aligned + 1u] << 8));
    if ((off & 1u) != 0u) {
        u32 rot = (((u32)(hw & 0xFFu)) << 24) | ((u32)hw >> 8);
        return (u16)(rot & 0xFFFFu);
    }
    return hw;
}

static u32 CsReadByteAny(const struct RomMapScriptMemView *mem, u32 gbaAddr, u8 isBlueMoon, u8 *outByte)
{
    if (gbaAddr == CsIdleAddr(isBlueMoon)) {
        *outByte = 0x10u;
        return 1u;
    }
    if (!mem) {
        return 0u;
    }
    if (mem->busRead8) {
        *outByte = mem->busRead8(gbaAddr, mem->busCtx);
        return 1u;
    }
    if (gbaAddr >= 0x08000000u && mem->rom && (gbaAddr - 0x08000000u) < mem->romSize) {
        *outByte = mem->rom[gbaAddr - 0x08000000u];
        return 1u;
    }
    if (gbaAddr >= 0x02000000u && gbaAddr < 0x02040000u && mem->ewram) {
        *outByte = mem->ewram[gbaAddr - 0x02000000u];
        return 1u;
    }
    if (gbaAddr >= 0x03000000u && gbaAddr < 0x03008000u && mem->iwram) {
        *outByte = mem->iwram[gbaAddr - 0x03000000u];
        return 1u;
    }
    return 0u;
}

static const u8 *CsResolveRom(const struct RomMapScriptMemView *mem, u32 gbaAddr, u8 isBlueMoon)
{
    static const u8 s_idle_bytecode[1] = { 0x10u }; /* dat_0802C2DC / 0x0802C2E0: 0x10 Yield */
    if (gbaAddr == CsIdleAddr(isBlueMoon)) {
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
void RomCutsceneStart(struct RomCutsceneVmRam *vm, u32 scriptAddr, u32 arg, u8 isBlueMoon)
{
    u32 i;
    u32 idle = CsIdleAddr(isBlueMoon);
    if (!vm) {
        return;
    }
    for (i = 0u; i < 0x84u; i++) {
        vm->raw[i] = 0u;
    }
    CsWriteU32(vm, 0x1Cu, scriptAddr);
    CsWriteU32(vm, 0x40u, scriptAddr);
    CsWriteU32(vm, 0x04u, arg);
    CsWriteU32(vm, 0x20u, idle);
    CsWriteU32(vm, 0x24u, idle);
    CsWriteU32(vm, 0x28u, idle);
    CsWriteU32(vm, 0x30u, 0x02030000u);
    CsWriteU32(vm, 0x34u, CsInit34Addr(isBlueMoon));
}

/* 0x0802BD74: end cutscene (thread 0 = 1, threads 1..3 = idle, skipTarget38 = 0) */
void RomCutsceneEnd(struct RomCutsceneVmRam *vm, u8 isBlueMoon)
{
    u32 idle = CsIdleAddr(isBlueMoon);
    if (!vm) {
        return;
    }
    CsWriteU32(vm, 0x1Cu, 1u);
    CsWriteU32(vm, 0x20u, idle);
    CsWriteU32(vm, 0x24u, idle);
    CsWriteU32(vm, 0x28u, idle);
    CsWriteU32(vm, 0x38u, 0u);
}

/* 0x0802BD54: end cutscene and zero progress[+0x26] & progress[+0x28] (u16 each) */
void RomCutsceneEndAndClearProgress(struct RomCutsceneVmRam *vm, u8 *progress, u8 isBlueMoon)
{
    RomCutsceneEnd(vm, isBlueMoon);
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

/* 0x0802D064: pure leaf set wait bit in u32[+0x2C] (ARM register shift uses low byte) */
void RomCutsceneSetWaitBit(struct RomCutsceneVmRam *vm, u32 bit)
{
    u32 sh = bit & 0xFFu;
    u32 mask = (sh < 32u) ? (1u << sh) : 0u;
    if (vm) {
        CsWriteU32(vm, 0x2Cu, CsReadU32(vm, 0x2Cu) | mask);
    }
}

/* 0x0802D074: pure leaf clear wait bit in u32[+0x2C] (ARM register shift uses low byte) */
void RomCutsceneClearWaitBit(struct RomCutsceneVmRam *vm, u32 bit)
{
    u32 sh = bit & 0xFFu;
    u32 mask = (sh < 32u) ? (1u << sh) : 0u;
    if (vm) {
        CsWriteU32(vm, 0x2Cu, CsReadU32(vm, 0x2Cu) & ~mask);
    }
}

/* 0x0802D084: pure leaf test wait bit in u32[+0x2C] (ARM register shift uses low byte) */
u32 RomCutsceneTestWaitBit(const struct RomCutsceneVmRam *vm, u32 bit)
{
    u32 sh = bit & 0xFFu;
    u32 mask = (sh < 32u) ? (1u << sh) : 0u;
    if (!vm) {
        return 0u;
    }
    return ((CsReadU32(vm, 0x2Cu) & mask) != 0u) ? 1u : 0u;
}

/* 0x0802C3C8: op 0x00 End */
u32 RomCsOp00_End(struct RomCutsceneVmRam *vm, u8 isBlueMoon)
{
    RomCutsceneEnd(vm, isBlueMoon);
    return 0u;
}

/* 0x0802C3D2: op 0x01 EndClearProgress */
u32 RomCsOp01_EndClearProgress(struct RomCutsceneVmRam *vm, u8 *progress, u8 isBlueMoon)
{
    RomCutsceneEndAndClearProgress(vm, progress, isBlueMoon);
    return 0u;
}

/* 0x0802C3DC: op 0x02 WaitFramesU8 (signed countdown, completes when < 0; A3: SetWaitBit before reading regOff) */
u32 RomCsOp02_WaitFramesU8(struct RomCutsceneVmRam *vm, const u8 *code, u32 *ioPc)
{
    u8 tid = vm->raw[0x12];
    s32 rem;
    if (RomCutsceneTestWaitBit(vm, tid) == 0u) {
        u8 regOff;
        u8 val;
        RomCutsceneSetWaitBit(vm, tid);
        regOff = RomMapScriptReadU8(code, 1u);
        val = (regOff == 0xFFu) ? RomMapScriptReadU8(code, 2u) : vm->raw[regOff];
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

/* 0x0802C428: op 0x03 WaitFramesU16 (A3: SetWaitBit before read; A5: rotated ldrh at odd regOff) */
u32 RomCsOp03_WaitFramesU16(struct RomCutsceneVmRam *vm, const u8 *code, u32 *ioPc)
{
    u8 tid = vm->raw[0x12];
    u32 slotOff = 0x14u + ((u32)tid << 1);
    s32 rem;
    if (RomCutsceneTestWaitBit(vm, (u32)tid + 4u) == 0u) {
        u8 regOff;
        u16 val;
        RomCutsceneSetWaitBit(vm, (u32)tid + 4u);
        regOff = RomMapScriptReadU8(code, 1u);
        val = (regOff == 0xFFu) ? RomMapScriptReadU16(code, 2u) : CsArmLdrhVm(vm, regOff);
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

/* 0x0802C4DE: op 0x08 WaitCamBusy13 */
u32 RomCsOp08_WaitCamBusy13(const struct RomCutsceneVmRam *vm, u32 *ioPc)
{
    if (vm->raw[0x13] == 0u) {
        *ioPc += 1u;
        return 1u;
    }
    return 0u;
}

/* 0x0802C4F0: op 0x09 WaitRegEq */
u32 RomCsOp09_WaitRegEq(const struct RomCutsceneVmRam *vm, const u8 *code, u32 *ioPc)
{
    if (vm->raw[RomMapScriptReadU8(code, 1u)] == RomMapScriptReadU8(code, 2u)) {
        *ioPc += 3u;
        return 1u;
    }
    return 0u;
}

/* 0x0802C50E: op 0x0A WaitThreadIdle (A6: reads any address via busRead8 / ROM / RAM / idle) */
u32 RomCsOp0A_WaitThreadIdle(const struct RomCutsceneVmRam *vm,
                             const struct RomMapScriptMemView *mem,
                             const u8 *code, u32 *ioPc, u8 isBlueMoon)
{
    u32 tpc = CsReadU32(vm, RomMapScriptReadU8(code, 1u) & ~3u);
    u8 firstByte = 0u;
    if (CsReadByteAny(mem, tpc, isBlueMoon, &firstByte) != 0u && firstByte == 0x10u) {
        *ioPc += 2u;
        return 1u;
    }
    return 0u;
}

/* 0x0802C54E: op 0x0D WaitFlagSet */
u32 RomCsOp0D_WaitFlagSet(const struct RomEventFlags *eventFlags, const u8 *code, u32 *ioPc)
{
    if (eventFlags && RomEventFlagTest(eventFlags, RomMapScriptReadU16(code, 1u)) != 0u) {
        *ioPc += 3u;
        return 1u;
    }
    return 0u;
}

/* 0x0802C568: op 0x0E WaitFlagClear */
u32 RomCsOp0E_WaitFlagClear(const struct RomEventFlags *eventFlags, const u8 *code, u32 *ioPc)
{
    if (!eventFlags || RomEventFlagTest(eventFlags, RomMapScriptReadU16(code, 1u)) == 0u) {
        *ioPc += 3u;
        return 1u;
    }
    return 0u;
}

/* 0x0802C594: op 0x10 Yield */
u32 RomCsOp10_Yield(void)
{
    return 0u;
}

/* 0x0802C598: op 0x11 SpawnThread (A7: ARM register shift low byte; A8: str aligns tOff & ~3) */
u32 RomCsOp11_SpawnThread(struct RomCutsceneVmRam *vm, const u8 *code, u32 *ioPc)
{
    u8 tOff = RomMapScriptReadU8(code, 1u);
    u32 newPc = RomMapScriptReadU32(code, 2u);
    u32 childTid = ((u32)tOff - 0x1Cu) >> 2;
    CsWriteU32(vm, (u32)tOff & ~3u, newPc);
    RomCutsceneClearWaitBit(vm, childTid);
    RomCutsceneClearWaitBit(vm, childTid + 4u);
    *ioPc += 6u;
    return 1u;
}

/* 0x0802C5C4: op 0x12 KillThread (A8: str aligns tOff & ~3) */
u32 RomCsOp12_KillThread(struct RomCutsceneVmRam *vm, const u8 *code, u32 *ioPc, u8 isBlueMoon)
{
    CsWriteU32(vm, (u32)RomMapScriptReadU8(code, 1u) & ~3u, CsIdleAddr(isBlueMoon));
    *ioPc += 2u;
    return 1u;
}

/* 0x0802C5DC: op 0x13 SetSkipTarget38 */
u32 RomCsOp13_SetSkipTarget38(struct RomCutsceneVmRam *vm, const u8 *code, u32 *ioPc)
{
    CsWriteU32(vm, 0x38u, RomMapScriptReadU32(code, 1u));
    *ioPc += 5u;
    return 1u;
}

/* 0x0802C5EC: op 0x1B JumpIfRegEq */
u32 RomCsOp1B_JumpIfRegEq(const struct RomCutsceneVmRam *vm, const u8 *code, u32 *ioPc)
{
    if (vm->raw[RomMapScriptReadU8(code, 1u)] == RomMapScriptReadU8(code, 2u)) {
        *ioPc = RomMapScriptReadU32(code, 3u);
    } else {
        *ioPc += 7u;
    }
    return 1u;
}

/* --- GBA EWRAM variants (cprep7 A1/A3/A4/A5: read past 0x84B VM, rotated ldrh, flags >= 0x1F00) --- */
static u32 CsGbaTestWaitBit(const u8 *ewram, u32 vmAddr, u32 bit)
{
    u32 sh = bit & 0xFFu;
    u32 mask = (sh < 32u) ? (1u << sh) : 0u;
    if (!ewram || !ew_ok(vmAddr + 0x2Cu, 4u, 4u)) {
        return 0u;
    }
    return ((ew_r32(ewram, vmAddr + 0x2Cu) & mask) != 0u) ? 1u : 0u;
}

static void CsGbaSetWaitBit(u8 *ewram, u32 vmAddr, u32 bit)
{
    u32 sh = bit & 0xFFu;
    u32 mask = (sh < 32u) ? (1u << sh) : 0u;
    if (ewram && ew_ok(vmAddr + 0x2Cu, 4u, 4u)) {
        ew_w32(ewram, vmAddr + 0x2Cu, ew_r32(ewram, vmAddr + 0x2Cu) | mask);
    }
}

static void CsGbaClearWaitBit(u8 *ewram, u32 vmAddr, u32 bit)
{
    u32 sh = bit & 0xFFu;
    u32 mask = (sh < 32u) ? (1u << sh) : 0u;
    if (ewram && ew_ok(vmAddr + 0x2Cu, 4u, 4u)) {
        ew_w32(ewram, vmAddr + 0x2Cu, ew_r32(ewram, vmAddr + 0x2Cu) & ~mask);
    }
}

/* 0x0802C3DC (GBA EWRAM, A3/A4) */
u32 RomGbaCsOp02_WaitFramesU8(u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc)
{
    u8 tid;
    s32 rem;
    if (!ewram || !code || !ioPc || !ew_ok(vmAddr + 0x12u, 1u, 1u)) {
        return 0u;
    }
    tid = ew_r8(ewram, vmAddr + 0x12u);
    if (CsGbaTestWaitBit(ewram, vmAddr, tid) == 0u) {
        u8 regOff;
        u8 val = 0u;
        CsGbaSetWaitBit(ewram, vmAddr, tid);
        regOff = RomMapScriptReadU8(code, 1u);
        if (regOff == 0xFFu) {
            val = RomMapScriptReadU8(code, 2u);
        } else if (ew_ok(vmAddr + (u32)regOff, 1u, 1u)) {
            val = ew_r8(ewram, vmAddr + (u32)regOff);
        }
        if (ew_ok(vmAddr + 0x0Cu + (u32)tid, 1u, 1u)) {
            ew_w8(ewram, vmAddr + 0x0Cu + (u32)tid, val);
        }
    }
    rem = ew_ok(vmAddr + 0x0Cu + (u32)tid, 1u, 1u) ? ((s32)(u32)ew_r8(ewram, vmAddr + 0x0Cu + (u32)tid) - 1) : -1;
    if (ew_ok(vmAddr + 0x0Cu + (u32)tid, 1u, 1u)) {
        ew_w8(ewram, vmAddr + 0x0Cu + (u32)tid, (u8)rem);
    }
    if (rem >= 0) {
        return 0u;
    }
    CsGbaClearWaitBit(ewram, vmAddr, tid);
    *ioPc += 3u;
    return 1u;
}

/* 0x0802C428 (GBA EWRAM, A3/A4/A5) */
u32 RomGbaCsOp03_WaitFramesU16(u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc)
{
    u8 tid;
    u32 slotAddr;
    s32 rem;
    if (!ewram || !code || !ioPc || !ew_ok(vmAddr + 0x12u, 1u, 1u)) {
        return 0u;
    }
    tid = ew_r8(ewram, vmAddr + 0x12u);
    slotAddr = (vmAddr + 0x14u + ((u32)tid << 1)) & ~1u;
    if (CsGbaTestWaitBit(ewram, vmAddr, (u32)tid + 4u) == 0u) {
        u8 regOff;
        u16 val;
        CsGbaSetWaitBit(ewram, vmAddr, (u32)tid + 4u);
        regOff = RomMapScriptReadU8(code, 1u);
        val = (regOff == 0xFFu) ? RomMapScriptReadU16(code, 2u) : (u16)(RomGbaVmReadRegU16(ewram, vmAddr, regOff) & 0xFFFFu);
        if (ew_ok(slotAddr, 2u, 2u)) {
            ew_w16(ewram, slotAddr, val);
        }
    }
    rem = ew_ok(slotAddr, 2u, 2u) ? ((s32)(u32)ew_r16(ewram, slotAddr) - 1) : -1;
    if (ew_ok(slotAddr, 2u, 2u)) {
        ew_w16(ewram, slotAddr, (u16)rem);
    }
    if (rem >= 0) {
        return 0u;
    }
    CsGbaClearWaitBit(ewram, vmAddr, (u32)tid + 4u);
    *ioPc += 4u;
    return 1u;
}

/* 0x0802C4F0 (GBA EWRAM, A4) */
u32 RomGbaCsOp09_WaitRegEq(const u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc)
{
    u32 addr;
    if (!ewram || !code || !ioPc) {
        return 0u;
    }
    addr = vmAddr + (u32)RomMapScriptReadU8(code, 1u);
    if (ew_ok(addr, 1u, 1u) && ew_r8(ewram, addr) == RomMapScriptReadU8(code, 2u)) {
        *ioPc += 3u;
        return 1u;
    }
    return 0u;
}

/* 0x0802C54E (GBA EWRAM, A1: unbounded flag id) */
u32 RomGbaCsOp0D_WaitFlagSet(const u8 *ewram, u32 flagsBaseAddr, const u8 *code, u32 *ioPc)
{
    if (ewram && code && ioPc && RomGbaEventFlagTest(ewram, flagsBaseAddr, (u32)RomMapScriptReadU16(code, 1u)) != 0u) {
        *ioPc += 3u;
        return 1u;
    }
    return 0u;
}

/* 0x0802C568 (GBA EWRAM, A1: unbounded flag id) */
u32 RomGbaCsOp0E_WaitFlagClear(const u8 *ewram, u32 flagsBaseAddr, const u8 *code, u32 *ioPc)
{
    if (!ewram || !code || !ioPc) {
        return 0u;
    }
    if (RomGbaEventFlagTest(ewram, flagsBaseAddr, (u32)RomMapScriptReadU16(code, 1u)) == 0u) {
        *ioPc += 3u;
        return 1u;
    }
    return 0u;
}

/* 0x0802C5EC (GBA EWRAM, A4) */
u32 RomGbaCsOp1B_JumpIfRegEq(const u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc)
{
    u32 addr;
    if (!ewram || !code || !ioPc) {
        return 0u;
    }
    addr = vmAddr + (u32)RomMapScriptReadU8(code, 1u);
    if (ew_ok(addr, 1u, 1u) && ew_r8(ewram, addr) == RomMapScriptReadU8(code, 2u)) {
        *ioPc = RomMapScriptReadU32(code, 3u);
    } else {
        *ioPc += 7u;
    }
    return 1u;
}

/* 0x0802CFF2 (BM +4): 4-thread cutscene VM frame stepper (full 103-opcode table 0x00..0x66).
 * Runs threads 0..3 (+0x1C..+0x28), leaves vm->raw[0x12] == 4 (matching asm),
 * invokes auxFn (0x0802BE0C) when [vm+0x3C] != 0 and stores low byte at [vm+0x13],
 * and handles skipTarget38. Any callback/EWRAM-backed opcode whose required pointer
 * in `calls` is NULL stops with *outUnhandledOp = op. */
u32 RomCutsceneStepFrameEx(struct RomCutsceneVmRam *vm,
                           const struct RomMapScriptMemView *mem,
                           u8 skipPressed,
                           u8 isBlueMoon,
                           u32 maxStepsPerThread,
                           RomCutsceneAuxFn auxFn,
                           void *auxCtx,
                           const struct RomCutsceneStepCalls *calls,
                           u8 *outUnhandledOp)
{
    u32 totalSteps = 0u;
    u32 tid;
    const struct RomMapScriptExtCallbacks *msExt = calls ? calls->msExt : NULL;

    if (outUnhandledOp) {
        *outUnhandledOp = 0xFFu;
    }
    if (!vm || !mem) {
        return 0u;
    }

    vm->raw[0x12] = 0u;
    for (tid = 0u; tid < 4u; tid++) {
        u32 slotOff = 0x1Cu + (tid << 2);
        u32 pc = CsReadU32(vm, slotOff);
        u32 steps = 0u;

        while (steps < maxStepsPerThread) {
            const u8 *code = CsResolveRom(mem, pc, isBlueMoon);
            u8 op;
            u32 cont = 0u;

            if (!code) {
                break;
            }
            op = code[0];
            steps++;
            totalSteps++;

            switch (op) {
            case 0x00u: cont = RomCsOp00_End(vm, isBlueMoon); break;
            case 0x01u: cont = RomCsOp01_EndClearProgress(vm, mem->progress, isBlueMoon); break;
            case 0x02u: cont = RomCsOp02_WaitFramesU8(vm, code, &pc); break;
            case 0x03u: cont = RomCsOp03_WaitFramesU16(vm, code, &pc); break;
            case 0x04u:
                if (!calls || !calls->ewram) { goto cs_unhandled; }
                cont = RomGbaCsOp04_WaitDialogueMask(calls->ewram, code, &pc);
                break;
            case 0x05u:
                if (!calls || !calls->pollSubA6F4C) { goto cs_unhandled; }
                cont = RomCsOp05_WaitSubA6F4CEq(code, calls->pollSubA6F4C(calls->ctx), &pc);
                break;
            case 0x06u:
                if (!calls || !calls->pollSubA6E38) { goto cs_unhandled; }
                cont = RomCsOp06_WaitSubA6E38Zero(calls->pollSubA6E38(calls->ctx), &pc);
                break;
            case 0x07u:
                if (calls && calls->pollFadeNotBusy) {
                    cont = RomCsOp07_WaitFadeDone(calls->pollFadeNotBusy(calls->ctx), &pc);
                } else if (calls && calls->ewram) {
                    cont = RomCsOp07_WaitFadeDone(RomGbaScreenFadeIsBusyCh0(calls->ewram) == 0u ? 1u : 0u, &pc);
                } else {
                    goto cs_unhandled;
                }
                break;
            case 0x08u: cont = RomCsOp08_WaitCamBusy13(vm, &pc); break;
            case 0x09u: cont = RomCsOp09_WaitRegEq(vm, code, &pc); break;
            case 0x0Au: cont = RomCsOp0A_WaitThreadIdle(vm, mem, code, &pc, isBlueMoon); break;
            case 0x0Bu:
                if (!calls || !calls->pollScreenEffect) { goto cs_unhandled; }
                cont = RomCsOp0B_WaitScreenEffectDone(calls->pollScreenEffect(calls->ctx), &pc);
                break;
            case 0x0Cu:
                if (!calls || !calls->pollCam2DA1C) { goto cs_unhandled; }
                cont = RomCsOp0C_WaitCam2DA1C(calls->pollCam2DA1C(calls->ctx), &pc);
                break;
            case 0x0Du: cont = RomCsOp0D_WaitFlagSet(mem->eventFlags, code, &pc); break;
            case 0x0Eu: cont = RomCsOp0E_WaitFlagClear(mem->eventFlags, code, &pc); break;
            case 0x0Fu:
                if (!calls || !calls->pollOverlayTask) { goto cs_unhandled; }
                cont = RomCsOp0F_WaitOverlayTaskDone(calls->pollOverlayTask(calls->ctx), &pc);
                break;
            case 0x10u: cont = RomCsOp10_Yield(); break;
            case 0x11u: cont = RomCsOp11_SpawnThread(vm, code, &pc); break;
            case 0x12u: cont = RomCsOp12_KillThread(vm, code, &pc, isBlueMoon); break;
            case 0x13u: cont = RomCsOp13_SetSkipTarget38(vm, code, &pc); break;
            case 0x14u: cont = RomMsOp01_Jump(code, &pc); break;
            case 0x15u: cont = RomMsOp02_JumpIfProgressInRange(code, mem->gameState ? mem->gameState[0x06] : 0u, &pc); break;
            case 0x16u: cont = RomMsOp03_JumpIfFlagSet(code, (const struct RomMapScriptVmRam *)vm, mem->eventFlags, &pc); break;
            case 0x17u: cont = RomMsOp04_JumpIfFlagRangeAllSet(code, mem->eventFlags, &pc); break;
            case 0x18u: cont = RomMsOp05_JumpIfFlagClear(code, (const struct RomMapScriptVmRam *)vm, mem->eventFlags, &pc); break;
            case 0x19u: cont = RomMsOp06_JumpIfFlagRangeNotAllSet(code, mem->eventFlags, &pc); break;
            case 0x1Au: cont = RomMsOp07_JumpIfMemEq(code, mem, &pc); break;
            case 0x1Bu: cont = RomCsOp1B_JumpIfRegEq(vm, code, &pc); break;
            case 0x1Cu:
                if (!msExt || !msExt->getItemCount) { goto cs_unhandled; }
                cont = RomMsOp08_JumpIfItemCountInRange(code, msExt, &pc);
                break;
            case 0x1Du:
                if (!msExt || (RomMapScriptReadU8(code, 3u) == 0xFFu ? !msExt->chipPackCountById : !msExt->chipPackCount)) {
                    goto cs_unhandled;
                }
                cont = RomMsOp09_JumpIfChipPackCountInRange(code, msExt, &pc);
                break;
            case 0x1Eu: cont = RomMsOp0A_JumpIfGs10Eq(code, mem->gameState ? mem->gameState[0x10] : 0u, &pc); break;
            case 0x1Fu: cont = RomMsOp0B_JumpIfGs10Ne(code, mem->gameState ? mem->gameState[0x10] : 0u, &pc); break;
            case 0x20u:
                if (!msExt || !msExt->queryMapCol) { goto cs_unhandled; }
                cont = RomMsOp0C_JumpIfMapColEq(code, msExt, &pc);
                break;
            case 0x21u:
                if (!msExt || !msExt->queryMapCol) { goto cs_unhandled; }
                cont = RomMsOp0D_JumpIfMapColNe(code, msExt, &pc);
                break;
            case 0x22u: cont = RomMsOp10_JumpIfGs0AEq(code, mem->gameState ? mem->gameState[0x0A] : 0u, &pc); break;
            case 0x23u: cont = RomMsOp11_JumpIfProgress0ANe(code, mem->progress ? mem->progress[0x0A] : 0u, &pc); break;
            case 0x24u:
                if (!msExt || !msExt->screenFadeStart) { goto cs_unhandled; }
                cont = RomMsOp1A_StartScreenFade(code, (const struct RomMapScriptVmRam *)vm, msExt, &pc);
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
            case 0x31u:
                if (!calls || !calls->ewram) { goto cs_unhandled; }
                cont = RomCsOp34_WriteNpcPtrByte(calls->ewram, calls->vmAddr, code, &pc);
                break;
            case 0x32u:
                if (!calls || !calls->ewram) { goto cs_unhandled; }
                cont = RomCsOp35_WriteVmByte(calls->ewram, calls->vmAddr, code, &pc);
                break;
            case 0x33u:
                if (!msExt || !msExt->tileAnimStart) { goto cs_unhandled; }
                cont = RomMsOp29_TileAnimStart(code, msExt, &pc);
                break;
            case 0x34u:
                if (!msExt || !msExt->tileAnimStartList) { goto cs_unhandled; }
                cont = RomMsOp2A_TileAnimStartList(code, msExt, &pc);
                break;
            case 0x35u:
                if (!msExt || !msExt->tileAnimStop) { goto cs_unhandled; }
                cont = RomMsOp2B_TileAnimStop(code, msExt, &pc);
                break;
            case 0x36u:
                if (!calls || !calls->openDialogueFn) { goto cs_unhandled; }
                cont = RomCsOp36_OpenDialogue(vm, code, &pc, calls->openDialogueFn, calls->ctx);
                break;
            case 0x37u:
                if (!calls || !calls->ewram) { goto cs_unhandled; }
                cont = RomGbaCsOp37_CloseDialogue(calls->ewram, calls->slAddr, &pc);
                break;
            case 0x38u:
                if (!calls || !calls->ewram) { goto cs_unhandled; }
                cont = RomGbaCsOp38_DialogueFlag(calls->ewram, code, &pc);
                break;
            case 0x39u:
                if (!calls || !calls->ewram) { goto cs_unhandled; }
                cont = RomGbaCsOp39_JumpChoice(calls->ewram, code, &pc);
                break;
            case 0x3Au:
                if ((RomMapScriptReadU32(code, 1u) & 0x80000000u) != 0u && (!calls || !calls->lz77Fn)) {
                    goto cs_unhandled;
                }
                cont = RomCsOp3A_LoadTextArchive(vm, code, &pc, calls ? calls->lz77Fn : NULL, calls ? calls->ctx : NULL);
                break;
            case 0x3Bu:
                if (calls && calls->npcAction15Fn) {
                    cont = RomCsOp3B_NpcActionTable15(code, &pc, calls->npcAction15Fn, calls->ctx);
                } else if (calls && calls->ewram) {
                    cont = RomGbaCsOp3B_NpcActionTable15Full(calls->ewram, calls->slAddr, calls->flagsBaseAddr,
                                                             calls->moveStepsTableAddr, code, &pc, NULL, NULL);
                } else {
                    goto cs_unhandled;
                }
                break;
            case 0x3Cu:
                if (calls && calls->npcParam4Fn) {
                    cont = RomCsOp3C_NpcParamTable4(vm, code, &pc, calls->npcParam4Fn, calls->ctx);
                } else if (calls && calls->ewram) {
                    cont = RomGbaCsOp3C_NpcParamTable4Full(calls->ewram, calls->slAddr, vm, code, &pc, NULL, NULL);
                } else {
                    goto cs_unhandled;
                }
                break;
            case 0x3Du:
                if (!calls || !calls->ewram) { goto cs_unhandled; }
                cont = RomGbaCsOp3D_MoveOrSetPos(vm, calls->ewram, calls->slAddr, code, &pc);
                break;
            case 0x3Eu:
                if (!calls || !calls->ewram) { goto cs_unhandled; }
                cont = RomGbaCsOp3E_MoveAlongFacing(vm, calls->ewram, calls->slAddr, code, &pc);
                break;
            case 0x3Fu:
                if (!calls || !calls->ewram) { goto cs_unhandled; }
                cont = RomGbaCsOp3F_SetMoveStepsSpeed(vm, calls->ewram, code, &pc);
                break;
            case 0x40u:
                if (!calls || !calls->ewram) { goto cs_unhandled; }
                cont = RomGbaCsOp40_SetMoveStepsPtr(calls->ewram, code, &pc);
                break;
            case 0x41u:
                if (!calls || !calls->ewram) { goto cs_unhandled; }
                cont = RomGbaCsOp41_PlayerScaleAffine(vm, calls->ewram, code, &pc);
                break;
            case 0x42u:
                if (!calls || !calls->ewram) { goto cs_unhandled; }
                cont = RomGbaCsOp42_PlayerFlashTimer(calls->ewram, code, &pc);
                break;
            case 0x43u:
                if (!calls || !calls->ewram) { goto cs_unhandled; }
                cont = RomGbaCsOp_SetPlayerFacing(vm, calls->ewram, calls->slAddr, calls->flagsBaseAddr, code, &pc);
                break;
            case 0x44u:
                if (!calls || !calls->ewram) { goto cs_unhandled; }
                cont = RomGbaCsOp_CopyNpcPosToPlayer(calls->ewram, calls->slAddr, calls->flagsBaseAddr, code, &pc);
                break;
            case 0x45u: {
                u32 sub = (u32)(RomMapScriptReadU8(code, 1u) >> 4);
                if (!calls ||
                    (sub == 0u && !calls->obj5SpawnFn) ||
                    (sub == 1u && !calls->obj5SpawnRelFn) ||
                    (sub == 2u && !calls->obj5SpawnSlotFn) ||
                    (sub == 3u && !calls->obj5DelFn) ||
                    (sub == 4u && !calls->obj5DelAllFn)) {
                    goto cs_unhandled;
                }
                cont = RomCsOp_ObjKind5Dispatch(code, &pc,
                                                calls->obj5SpawnFn, calls->obj5SpawnRelFn,
                                                calls->obj5SpawnSlotFn, calls->obj5DelFn,
                                                calls->obj5DelAllFn, calls->ctx);
                break;
            }
            case 0x46u:
                if (!calls || !calls->reloadFn) { goto cs_unhandled; }
                cont = RomCsOp49_SceneOrMapReload(code, &pc, calls->reloadFn, calls->ctx);
                break;
            case 0x47u:
                if (!calls || !calls->callNativeFn) { goto cs_unhandled; }
                cont = RomCsOp48_CallNative(code, &pc, calls->callNativeFn, calls->ctx);
                break;
            case 0x48u:
                if (!calls || !calls->warpFn) { goto cs_unhandled; }
                cont = RomCsOp4A_Warp(code, &pc, calls->warpFn, calls->ctx);
                break;
            case 0x49u:
                if (!msExt || !msExt->playSfx) { goto cs_unhandled; }
                cont = RomMsOp2C_PlaySfx(code, msExt, &pc);
                break;
            case 0x4Au:
                if (!msExt || (RomMapScriptReadS16(code, 1u) < 0 ? !msExt->restoreAreaMusic : !msExt->playMusic)) {
                    goto cs_unhandled;
                }
                cont = RomMsOp2D_PlayMusic(code, msExt, &pc);
                break;
            case 0x4Bu:
                if (!msExt || !msExt->playMusicFaded) { goto cs_unhandled; }
                cont = RomMsOp2E_PlayMusicFaded(code, msExt, &pc);
                break;
            case 0x4Cu:
                if (!msExt || !msExt->musicFadeOut) { goto cs_unhandled; }
                cont = RomMsOp2F_MusicFadeOut(code, mem->gameState, msExt, &pc);
                break;
            case 0x4Du:
                if (!msExt || !msExt->stopAllSound) { goto cs_unhandled; }
                cont = RomMsOp30_StopAllSound(msExt, &pc);
                break;
            case 0x4Eu:
                if (!msExt || (RomMapScriptReadU8(code, 1u) == 1u ? !msExt->itemRemove : !msExt->itemAdd)) {
                    goto cs_unhandled;
                }
                cont = RomMsOp31_ItemAddOrRemove(code, msExt, &pc);
                break;
            case 0x4Fu:
                if (!msExt || !msExt->mapHelper297AC) { goto cs_unhandled; }
                cont = RomMsOp32_MapHelper297AC(code, (const struct RomMapScriptVmRam *)vm, msExt, &pc);
                break;
            case 0x50u:
                if (!calls || !calls->ewram) { goto cs_unhandled; }
                cont = RomGbaCsOp50_StartOrStopCamSubVm(vm, calls->ewram, calls->slAddr, code, &pc);
                break;
            case 0x51u:
                if (!calls || !calls->storyBattleFn) { goto cs_unhandled; }
                cont = RomCsOp51_StoryBattle(code, &pc, calls->storyBattleFn, calls->ctx);
                break;
            case 0x52u:
                if (!calls || !calls->startTourFn) { goto cs_unhandled; }
                cont = RomCsOp52_StartTournament(code, &pc, calls->startTourFn, calls->ctx);
                break;
            case 0x53u:
                if (!calls || !calls->advanceRoundFn) { goto cs_unhandled; }
                cont = RomCsOp53_AdvanceRound(code, &pc, calls->advanceRoundFn, calls->ctx);
                break;
            case 0x54u:
                if (!calls || !calls->openBracketFn) { goto cs_unhandled; }
                cont = RomCsOp54_OpenBracket(code, &pc, calls->openBracketFn, calls->ctx);
                break;
            case 0x55u: cont = RomMsOp33_SwapOpponentProgress(code, mem, &pc); break;
            case 0x56u:
                if (!msExt || !msExt->screenEffectStart) { goto cs_unhandled; }
                cont = RomMsOp34_ScreenEffectStart(code, msExt, &pc);
                break;
            case 0x57u:
                if (!msExt || !msExt->screenEffectStop) { goto cs_unhandled; }
                cont = RomMsOp35_ScreenEffectStop(msExt, &pc);
                break;
            case 0x58u:
                if (!calls || !calls->ewram) { goto cs_unhandled; }
                cont = RomGbaCsOp56_CameraShake(calls->ewram, calls->slAddr, code, &pc);
                break;
            case 0x59u:
                if (calls && calls->call430ACFn) {
                    cont = RomCsOp57_Call080430AC(code, &pc, calls->call430ACFn, calls->ctx);
                } else if (calls && calls->ewram && calls->rom) {
                    cont = RomGbaCsOp57_LoadPresetFolder(calls->ewram, calls->rom, calls->romSize,
                                                         calls->slAddr, calls->presetFoldersAddr,
                                                         calls->chipTable, calls->chipCount, code, &pc);
                } else {
                    goto cs_unhandled;
                }
                break;
            case 0x5Au:
                if (!calls || !calls->ewram) { goto cs_unhandled; }
                cont = RomGbaCsOp58_GsSetState2(calls->ewram, calls->slAddr, &pc);
                break;
            case 0x5Bu:
                if (!calls || !calls->ewram) { goto cs_unhandled; }
                cont = RomGbaCsOp59_SetFlag1165(calls->ewram, calls->slAddr, calls->flagsBaseAddr, &pc);
                break;
            case 0x5Cu:
                if (!calls || !calls->ewram) { goto cs_unhandled; }
                cont = RomGbaCsOp5A_ClearFlag1165(calls->ewram, calls->flagsBaseAddr, &pc);
                break;
            case 0x5Du:
                if (!calls || !calls->resetHBlankFn) { goto cs_unhandled; }
                cont = RomCsOp5B_ResetHBlankVBlank(&pc, calls->resetHBlankFn, calls->ctx);
                break;
            case 0x5Eu:
                if (!msExt || !msExt->overlayTaskStart) { goto cs_unhandled; }
                cont = RomMsOp37_OverlayTaskStart(code, msExt, &pc);
                break;
            case 0x5Fu:
                if (!msExt || !msExt->overlayTaskStop) { goto cs_unhandled; }
                cont = RomMsOp38_OverlayTaskStop(msExt, &pc);
                break;
            case 0x60u:
                if (!msExt || !msExt->call0800F59C) { goto cs_unhandled; }
                cont = RomMsOp39_Call0800F59C(msExt, &pc);
                break;
            case 0x61u:
                if (!msExt || !msExt->call08035130And2D4C4) { goto cs_unhandled; }
                cont = RomMsOp3A_Call08035130And2D4C4(msExt, &pc);
                break;
            case 0x62u:
                if (!msExt || !msExt->call0800D67E) { goto cs_unhandled; }
                cont = RomMsOp3B_Call0800D67E(msExt, &pc);
                break;
            case 0x63u:
                if (!msExt || !msExt->call08036CC0And0F59C) { goto cs_unhandled; }
                cont = RomMsOp3C_Call08036CC0And0F59C(msExt, &pc);
                break;
            case 0x64u:
                if (!calls || !calls->setTradedNaviFn) { goto cs_unhandled; }
                cont = RomCsOp64_SetTradedNavi(code, &pc, calls->setTradedNaviFn, calls->ctx);
                break;
            case 0x65u: cont = RomMsOp3E_SetFlagLoggedRange(code, mem, &pc); break;
            case 0x66u:
                if (!msExt || !msExt->writeChipKey) { goto cs_unhandled; }
                cont = RomMsOp3F_WriteChipKey(code, msExt, &pc);
                break;
            default:
            cs_unhandled:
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

        vm->raw[0x12] = (u8)(vm->raw[0x12] + 1u);
        /* ROM: only write back pc if slot was not set to 1 (ended) */
        if (CsReadU32(vm, slotOff) != 1u) {
            CsWriteU32(vm, slotOff, pc);
        }
    }

    /* ROM 0x0802D03A: if [vm + 0x3C] != 0, call sub_0802BE0C and store low byte at [vm + 0x13] */
    if (CsReadU32(vm, 0x3Cu) != 0u && auxFn) {
        vm->raw[0x13] = (u8)(auxFn(auxCtx) & 0xFFu);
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

/* 0x0802CFF2 (BM +4): backward-compatible wrapper with NULL RomCutsceneStepCalls. */
u32 RomCutsceneStepFrame(struct RomCutsceneVmRam *vm,
                         const struct RomMapScriptMemView *mem,
                         u8 skipPressed,
                         u8 isBlueMoon,
                         u32 maxStepsPerThread,
                         RomCutsceneAuxFn auxFn,
                         void *auxCtx,
                         u8 *outUnhandledOp)
{
    return RomCutsceneStepFrameEx(vm, mem, skipPressed, isBlueMoon,
                                  maxStepsPerThread, auxFn, auxCtx,
                                  NULL, outUnhandledOp);
}

/* --- cprep8 Part C: cutscene helpers & pure opcodes (BM = RS + 4) --- */

/* 0x0802BDAC (BM +4): returns 1 if [vm + 0x40] == targetScriptAddr (dat_0809D694) */
u32 RomCutsceneIsScript9D694(const struct RomCutsceneVmRam *vm, u32 targetScriptAddr)
{
    if (!vm) {
        return 0u;
    }
    return (CsReadU32(vm, 0x40u) == targetScriptAddr) ? 1u : 0u;
}

/* 0x0802BDC4 (BM +4): returns 1 if [vm + 0x40] == targetScriptAddr (dat_0809D2C0) */
u32 RomCutsceneIsScript9D2C0(const struct RomCutsceneVmRam *vm, u32 targetScriptAddr)
{
    if (!vm) {
        return 0u;
    }
    return (CsReadU32(vm, 0x40u) == targetScriptAddr) ? 1u : 0u;
}

/* 0x0802BDDC (BM +4): returns nonzero if SELECT (bit 2) is newly pressed in [[sl+4]+2] */
u32 RomCutsceneIsSkipPressed(const u8 *ewram, u32 slAddr)
{
    u32 inp;
    if (!ewram || !ew_ok(slAddr + 4u, 4u, 4u)) {
        return 0u;
    }
    inp = ew_r32(ewram, slAddr + 4u);
    if (!ew_ok(inp + 2u, 2u, 2u)) {
        return 0u;
    }
    return ((u32)ew_r16(ewram, inp + 2u) & 4u) != 0u ? 1u : 0u;
}

/* 0x0802BFA2 (BM +4): pure math leaf camera ease delta (step = clamp(delta/16, max 0x100000, min 0x800)) */
s32 RomCutsceneCamEaseDelta(s32 delta)
{
    u32 maxStep = 0x00100000u;
    u32 minStep = maxStep >> 9; /* 0x800 */
    u32 mag;
    u32 step;

    if (delta < 0) {
        mag = (u32)(0u - (u32)delta);
        step = mag >> 4;
        if ((s32)step > (s32)maxStep) {
            step = maxStep;
        }
        if ((s32)step < (s32)minStep) {
            step = mag;
        }
        return (s32)(0u - step);
    }
    mag = (u32)delta;
    step = mag >> 4;
    if ((s32)step > (s32)maxStep) {
        step = maxStep;
    }
    if ((s32)step < (s32)minStep) {
        step = mag;
    }
    return (s32)step;
}

/* 0x0802C0F0 (BM +4): sub-VM pure leaf u8 reader */
u8 RomCsCamReadU8(const u8 *code, u32 off)
{
    return code ? code[off] : 0u;
}

/* 0x0802C0F8 (BM +4): sub-VM pure leaf s8 reader */
s8 RomCsCamReadS8(const u8 *code, u32 off)
{
    return code ? (s8)code[off] : 0;
}

/* 0x0802C104 (BM +4): sub-VM pure leaf unaligned LE u16 reader */
u16 RomCsCamReadU16(const u8 *code, u32 off)
{
    return code ? (u16)((u16)code[off] | ((u16)code[off + 1u] << 8)) : 0u;
}

/* 0x0802C112 (BM +4): sub-VM pure leaf unaligned LE s16 reader */
s16 RomCsCamReadS16(const u8 *code, u32 off)
{
    return (s16)RomCsCamReadU16(code, off);
}

/* 0x0802C124 (BM +4): sub-VM pure leaf unaligned LE u32 reader */
u32 RomCsCamReadU32(const u8 *code, u32 off)
{
    if (!code) {
        return 0u;
    }
    return ((u32)code[off]) |
           ((u32)code[off + 1u] << 8) |
           ((u32)code[off + 2u] << 16) |
           ((u32)code[off + 3u] << 24);
}

/* 0x0802C6A2 (BM +4): cutscene op 0x31 (old comment: op 0x34) WriteNpcPtrByte (pure EWRAM leaf; [[vm + 0x44 + idx*4] + off] = val) */
u32 RomCsOp34_WriteNpcPtrByte(u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc)
{
    u32 ptrOff;
    u32 dst;
    if (!ewram || !code || !ioPc) {
        return 0u;
    }
    ptrOff = 0x44u + ((u32)RomMapScriptReadU8(code, 1u) << 2);
    if (ew_ok(vmAddr + ptrOff, 4u, 4u)) {
        dst = ew_r32(ewram, vmAddr + ptrOff) + (u32)RomMapScriptReadU8(code, 2u);
        if (ew_ok(dst, 1u, 1u)) {
            ew_w8(ewram, dst, RomMapScriptReadU8(code, 3u));
        }
    }
    *ioPc += 4u;
    return 1u;
}

/* 0x0802C6C6 (BM +4): cutscene op 0x32 (old comment: op 0x35) WriteVmByte (pure EWRAM leaf; [vm + off] = val) */
u32 RomCsOp35_WriteVmByte(u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc)
{
    u32 off;
    if (!ewram || !code || !ioPc) {
        return 0u;
    }
    off = (u32)RomMapScriptReadU8(code, 1u);
    if (ew_ok(vmAddr + off, 1u, 1u)) {
        ew_w8(ewram, vmAddr + off, RomMapScriptReadU8(code, 2u));
    }
    *ioPc += 3u;
    return 1u;
}

/* 0x0802C752 (BM +4): op 0x3A LoadTextArchive.
 * Pure leaf when (s32)addr >= 0; when bit 31 set, calls SWI_LZ77UnCompWram(addr & 0x7FFFFFFF, 0x02036800). */
u32 RomCsOp3A_LoadTextArchive(struct RomCutsceneVmRam *vm, const u8 *code, u32 *ioPc,
                              RomCsLz77Fn lz77Fn, void *ctx)
{
    u32 addr;
    if (!vm || !code || !ioPc) {
        return 0u;
    }
    addr = RomMapScriptReadU32(code, 1u);
    if ((s32)addr < 0) {
        if (lz77Fn) {
            lz77Fn(addr & 0x7FFFFFFFu, 0x02036800u, ctx);
        }
        addr = 0x02036800u;
    }
    CsWriteU32(vm, 0x30u, addr);
    *ioPc += 5u;
    return 1u;
}

/* --- cprep9 Part B: camera sub-VM 0x0802BE0C, setup 0x0802BDE8/BDFA, & B1 leaf callees --- */

/* 0x08053918 (RS == BM, cprep9 B1): dialogue busy bitmask test (pure EWRAM leaf, 0x0200A600) */
u32 RomGbaDialogueIsBusy(const u8 *ewram, u32 mask)
{
    if (!ewram || !ew_ok(0x0200A600u, 4u, 4u)) {
        return 0u;
    }
    return mask & ew_r32(ewram, 0x0200A600u);
}

/* 0x08053928 (RS == BM, cprep9 B1/A2): GetDialogueChoiceResult (pure EWRAM leaf, 0x0200A600 & 7) */
u32 RomGbaDialogueGetChoice(const u8 *ewram)
{
    if (!ewram || !ew_ok(0x0200A600u, 4u, 4u)) {
        return 0u;
    }
    return ew_r32(ewram, 0x0200A600u) & 7u;
}

/* 0x08025FCA (BM +4, cprep9 B1): CameraSetFollow (pure EWRAM leaf: [cam+3]=mode, [cam+0x10]=target) */
void RomGbaCameraSetFollow(u8 *ewram, u32 slAddr, u8 mode, u32 targetAddr)
{
    u32 cam;
    if (!ewram || !ew_ok(slAddr + 0x0Cu, 4u, 4u)) {
        return;
    }
    cam = ew_r32(ewram, slAddr + 0x0Cu);
    if (!ew_ok(cam, 0x14u, 4u)) {
        return;
    }
    ew_w8(ewram, cam + 3u, mode);
    ew_w32(ewram, cam + 0x10u, targetAddr);
}

/* 0x0802BDE8 (BM +4, cprep9 B2): start camera sub-VM at 0x0200A4E0 and disable player follow */
void RomGbaCutsceneCamStart(u8 *ewram, u32 slAddr, u32 scriptAddr)
{
    if (!ewram || !ew_ok(0x0200A4E0u, 8u, 4u)) {
        return;
    }
    ew_w32(ewram, 0x0200A4E0u, scriptAddr);
    ew_w32(ewram, 0x0200A4E4u, 0u);
    RomGbaCameraSetFollow(ewram, slAddr, 0u, 0u);
}

/* 0x0802BDFA (BM +4, cprep9 B2): stop camera sub-VM and restore player follow ([[[sl+0x40]+0x28]+0x24]) */
void RomGbaCutsceneCamStop(u8 *ewram, u32 slAddr)
{
    u32 gs;
    u32 player;
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u)) {
        return;
    }
    gs = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(gs + 0x28u, 4u, 4u)) {
        return;
    }
    player = ew_r32(ewram, gs + 0x28u);
    RomGbaCameraSetFollow(ewram, slAddr, 1u, player + 0x24u);
}

static const u8 *CsCamResolveCode(const u8 *ewram, const u8 *rom, u32 romSize, u32 pc)
{
    if (pc >= 0x08000000u && rom && (pc - 0x08000000u) < romSize) {
        return &rom[pc - 0x08000000u];
    }
    if (pc >= 0x02000000u && pc < 0x02040000u && ewram) {
        return &ewram[pc - 0x02000000u];
    }
    return 0;
}

/* 0x0802BE0C (BM +4, cprep9 B2): 17-opcode camera-cutscene sub-VM (dat_0802BE2C).
 * Pure EWRAM opcodes (0x00, 0x04, 0x08, 0x0C, 0x10, 0x14, 0x1C, 0x30, 0x34, 0x40) run directly.
 * External opcodes (0x18 Dialogue, 0x20/0x24 TileAnim, 0x28/0x2C Fade, 0x38/0x3C Sound/Music)
 * use optional ext callbacks; if NULL, stops and sets *outUnhandledOp = opByte.
 * Returns sub-VM status (1 = running, 0 = ended). */
u32 RomGbaCutsceneCamSubVmStep(u8 *ewram, const u8 *rom, u32 romSize,
                               u32 slAddr, u32 flagsBaseAddr,
                               const struct RomCsCamExtCallbacks *ext,
                               u8 *outUnhandledOp)
{
    u32 pc;
    const u8 *code;
    u8 opByte;
    u32 ret = 1u;
    u32 cam = 0u;
    u32 fb = (flagsBaseAddr != 0u) ? flagsBaseAddr : 0x02000180u;

    if (outUnhandledOp) {
        *outUnhandledOp = 0xFFu;
    }
    if (!ewram || !ew_ok(0x0200A4E0u, 8u, 4u)) {
        return 0u;
    }
    pc = ew_r32(ewram, 0x0200A4E0u);
    code = CsCamResolveCode(ewram, rom, romSize, pc);
    if (!code) {
        return 0u;
    }
    if (ew_ok(slAddr + 0x0Cu, 4u, 4u)) {
        cam = ew_r32(ewram, slAddr + 0x0Cu);
    }
    opByte = code[0];

    switch (opByte) {
    case 0x00u: /* 0x0802BE70: set camera Q16.16 pos (s16 << 12) */
        if (ew_ok(cam, 0x38u, 4u)) {
            ew_w32(ewram, cam + 0x2Cu, (u32)(s32)RomCsCamReadS16(code, 1u) << 12);
            ew_w32(ewram, cam + 0x30u, (u32)(s32)RomCsCamReadS16(code, 3u) << 12);
            ew_w32(ewram, cam + 0x34u, (u32)(s32)RomCsCamReadS16(code, 5u) << 12);
        }
        pc += 7u;
        break;
    case 0x04u: { /* 0x0802BE9A: move camera by velocity (s16 << 8) for N frames */
        s16 t;
        if (ew_r8(ewram, 0x0200A4E6u) == 0u) {
            ew_w8(ewram, 0x0200A4E6u, 1u);
            ew_w16(ewram, 0x0200A4E4u, RomCsCamReadU16(code, 1u));
        }
        if (ew_ok(cam, 0x38u, 4u)) {
            ew_w32(ewram, cam + 0x2Cu, ew_r32(ewram, cam + 0x2Cu) + ((u32)(s32)RomCsCamReadS16(code, 3u) << 8));
            ew_w32(ewram, cam + 0x30u, ew_r32(ewram, cam + 0x30u) + ((u32)(s32)RomCsCamReadS16(code, 5u) << 8));
            ew_w32(ewram, cam + 0x34u, ew_r32(ewram, cam + 0x34u) + ((u32)(s32)RomCsCamReadS16(code, 7u) << 8));
        }
        t = (s16)(ew_r16(ewram, 0x0200A4E4u) - 1u);
        ew_w16(ewram, 0x0200A4E4u, (u16)t);
        if (t <= 0) {
            ew_w8(ewram, 0x0200A4E6u, 0u);
            pc += 9u;
        }
        break;
    }
    case 0x08u: /* 0x0802BEF4: End (returns 0) */
        ret = 0u;
        break;
    case 0x0Cu: { /* 0x0802BEF8: Wait N frames (completes when < 0) */
        s32 t;
        if (ew_r8(ewram, 0x0200A4E6u) == 0u) {
            ew_w8(ewram, 0x0200A4E6u, 1u);
            ew_w16(ewram, 0x0200A4E4u, RomCsCamReadU16(code, 1u));
        }
        t = (s32)(u32)ew_r16(ewram, 0x0200A4E4u) - 1;
        ew_w16(ewram, 0x0200A4E4u, (u16)t);
        if (t < 0) {
            ew_w8(ewram, 0x0200A4E6u, 0u);
            pc += 3u;
        }
        break;
    }
    case 0x10u: /* 0x0802BF24: CameraShakeSet (0x0802608C) */
        if (ew_ok(cam, 0x10u, 4u)) {
            ew_w16(ewram, cam + 0x0Eu, (u16)RomCsCamReadU8(code, 1u));
            ew_w16(ewram, cam + 0x0Cu, (u16)RomCsCamReadU8(code, 2u));
        }
        pc += 3u;
        break;
    case 0x14u: /* 0x0802BF44: ease camera smoothly to player pos (0x0802BFA2) */
        if (ew_ok(cam, 0x38u, 4u) && ew_ok(slAddr + 0x40u, 4u, 4u)) {
            u32 gs = ew_r32(ewram, slAddr + 0x40u);
            u32 pl = ew_ok(gs + 0x28u, 4u, 4u) ? ew_r32(ewram, gs + 0x28u) : 0u;
            if (ew_ok(pl, 0x30u, 4u)) {
                u32 cx = ew_r32(ewram, cam + 0x2Cu), px = ew_r32(ewram, pl + 0x24u);
                u32 cy = ew_r32(ewram, cam + 0x30u), py = ew_r32(ewram, pl + 0x28u);
                u32 cz = ew_r32(ewram, cam + 0x34u), pz = ew_r32(ewram, pl + 0x2Cu);
                cx = (u32)((s32)cx + RomCutsceneCamEaseDelta((s32)(px - cx)));
                cy = (u32)((s32)cy + RomCutsceneCamEaseDelta((s32)(py - cy)));
                cz = (u32)((s32)cz + RomCutsceneCamEaseDelta((s32)(pz - cz)));
                ew_w32(ewram, cam + 0x2Cu, cx);
                ew_w32(ewram, cam + 0x30u, cy);
                ew_w32(ewram, cam + 0x34u, cz);
                if (cx == px && cy == py && cz == pz) {
                    ew_w8(ewram, 0x0200A4E6u, 0u);
                    ew_w16(ewram, 0x0200A4E4u, 0u);
                    pc += 1u;
                }
            }
        }
        break;
    case 0x18u: /* 0x0802BFD6 [CALLS UNHOOKED: OpenCustomDialogue 0x0804E3B4] */
        if (!ext || !ext->openDialogue) { goto cam_unhandled; }
        ext->openDialogue(RomCsCamReadU32(code, 2u), (u32)RomCsCamReadU8(code, 1u), ext->ctx);
        pc += 6u;
        break;
    case 0x1Cu: /* 0x0802BFF6: wait until dialogue bit 0x80 clears (RomGbaDialogueIsBusy) */
        if (RomGbaDialogueIsBusy(ewram, 0x80u) == 0u) {
            pc += 1u;
        }
        break;
    case 0x20u: /* 0x0802C00E: TileAnim_Start (0x08002048; direct EWRAM fallback in cprep37) */
        if (ext && ext->tileAnimStart) {
            ext->tileAnimStart(RomCsCamReadU32(code, 1u), ext->ctx);
        } else {
            RomGbaTileAnimStart(ewram, rom, romSize, RomCsCamReadU32(code, 1u), NULL, NULL);
        }
        pc += 5u;
        break;
    case 0x24u: /* 0x0802C024: TileAnim_Stop (0x08002098; direct EWRAM fallback in cprep37) */
        if (ext && ext->tileAnimStop) {
            ext->tileAnimStop((u32)RomCsCamReadU8(code, 1u), ext->ctx);
        } else {
            RomGbaTileAnimStop(ewram, (u32)RomCsCamReadU8(code, 1u));
        }
        pc += 2u;
        break;
    case 0x28u: /* 0x0802C03A: ScreenFade_Start (0x08005AFC; direct EWRAM+ROM fallback in cprep37b) */
        if (ext && ext->screenFadeStart) {
            ext->screenFadeStart((u32)RomCsCamReadU8(code, 1u), (u32)RomCsCamReadU8(code, 2u), ext->ctx);
        } else {
            RomGbaScreenFadeStartCh0(ewram, rom, romSize,
                                     (u32)RomCsCamReadU8(code, 1u),
                                     (u32)RomCsCamReadU8(code, 2u));
        }
        pc += 3u;
        break;
    case 0x2Cu: /* 0x0802C05A: wait until ScreenFade Ch0 not busy (0x08005B7C; direct EWRAM in cprep37) */
        if (ext && ext->screenFadeIsBusy) {
            if (ext->screenFadeIsBusy(ext->ctx) != 0u) {
                pc += 1u;
            }
        } else if (RomGbaScreenFadeIsBusyCh0(ewram) == 0u) {
            pc += 1u;
        }
        break;
    case 0x30u: /* 0x0802C070: SetEventFlag (direct RomGbaEventFlagSet) */
        RomGbaEventFlagSet(ewram, fb, (u32)RomCsCamReadU16(code, 1u));
        pc += 3u;
        break;
    case 0x34u: /* 0x0802C088: ClearEventFlag (direct RomGbaEventFlagClear) */
        RomGbaEventFlagClear(ewram, fb, (u32)RomCsCamReadU16(code, 1u));
        pc += 3u;
        break;
    case 0x38u: /* 0x0802C0A0: SoundQueue_MPlayFadeOut (0x080005DA; direct EWRAM queue fallback in cprep37b) */
        if (ext && ext->musicFadeOut) {
            ext->musicFadeOut((u32)RomCsCamReadU8(code, 1u), (u32)RomCsCamReadU8(code, 2u), ext->ctx);
        } else {
            RomGbaSoundQueueMPlayFadeOut(ewram, rom, romSize, slAddr,
                                         (u32)RomCsCamReadU8(code, 1u),
                                         (u32)RomCsCamReadU8(code, 2u));
        }
        pc += 3u;
        break;
    case 0x3Cu: /* 0x0802C0C0: BN4_PLAY_MUSIC (0x08000568; direct EWRAM queue fallback in cprep37b) */
        if (ext && ext->playMusic) {
            ext->playMusic((u32)RomCsCamReadU16(code, 1u), ext->ctx);
        } else {
            RomGbaPlayMusic(ewram, rom, romSize, slAddr, (u32)RomCsCamReadU16(code, 1u));
        }
        pc += 3u;
        break;
    case 0x40u: /* 0x0802C0D6: CameraSetFollow(1, u32[+1]) */
        RomGbaCameraSetFollow(ewram, slAddr, 1u, RomCsCamReadU32(code, 1u));
        pc += 5u;
        break;
    default:
    cam_unhandled:
        if (outUnhandledOp) {
            *outUnhandledOp = opByte;
        }
        return 1u;
    }

    ew_w32(ewram, 0x0200A4E0u, pc);
    return ret;
}

/* ============================================================================
 * cprep37: TileAnim (0x08002028..0x080020B0) & ScreenFade Ch0 Busy (0x08005B7C)
 *          EWRAM leaves for cutscene cam sub-VM opcodes 0x20 / 0x24 / 0x2C
 * ============================================================================ */

/* 0x08002028 (RS == BM, TileAnim_ClearAll): zeroes 0x1B0 bytes at 0x02009F50. */
void RomGbaTileAnimClearAll(u8 *ewram) {
    u32 i;
    if (!ewram || !ew_ok(0x02009F50u, 0x1B0u, 4u)) {
        return;
    }
    for (i = 0u; i < 0x1B0u; i += 4u) {
        ew_w32(ewram, 0x02009F50u + i, 0u);
    }
}

/* 0x08002098 (RS == BM, TileAnim_Stop): clears active byte at 0x02009F50 + idx*0x18 and stops pal-fx. */
void RomGbaTileAnimStop(u8 *ewram, u32 slotIdx) {
    u32 slot = 0x02009F50u + slotIdx * 0x18u;
    if (!ewram || slotIdx >= 18u || !ew_ok(slot, 1u, 1u)) {
        return;
    }
    ew_w8(ewram, slot, 0u);
    /* sub_08002546 (PaletteEffect_Stop): clears [0x0200A660 + slotIdx*0x0C] */
    if (ew_ok(0x0200A660u + slotIdx * 0x0Cu, 1u, 1u)) {
        ew_w8(ewram, 0x0200A660u + slotIdx * 0x0Cu, 0u);
    }
}

/* 0x080020B0 (RS == BM, TileAnim_IsActive): returns [0x02009F50 + idx*0x18]. */
u8 RomGbaTileAnimIsActive(const u8 *ewram, u32 slotIdx) {
    u32 slot = 0x02009F50u + slotIdx * 0x18u;
    if (!ewram || slotIdx >= 18u || !ew_ok(slot, 1u, 1u)) {
        return 0u;
    }
    return ew_r8(ewram, slot);
}

/* 0x08002048 (RS == BM, TileAnim_Start): initializes TileAnim slot from ROM/EWRAM descriptor. */
void RomGbaTileAnimStart(u8 *ewram, const u8 *rom, u32 romSize, u32 descAddr,
                         RomGbaTileAnimHandlerFn handlerFn, void *ctx) {
    u8 idx;
    u32 slot, w0, w4, w8, framePtr, delay;
    if (!ewram) {
        return;
    }
    if (descAddr >= 0x08000000u && rom && (descAddr - 0x08000000u) + 0x14u <= romSize) {
        u32 o = descAddr - 0x08000000u;
        w0 = (u32)rom[o] | ((u32)rom[o + 1u] << 8) | ((u32)rom[o + 2u] << 16) | ((u32)rom[o + 3u] << 24);
        w4 = (u32)rom[o + 4u] | ((u32)rom[o + 5u] << 8) | ((u32)rom[o + 6u] << 16) | ((u32)rom[o + 7u] << 24);
        w8 = (u32)rom[o + 8u] | ((u32)rom[o + 9u] << 8) | ((u32)rom[o + 10u] << 16) | ((u32)rom[o + 11u] << 24);
        idx = rom[o + 9u];
        framePtr = descAddr + 0x0Cu;
        delay = (w8 == 8u) ? 1u :
                ((u32)rom[o + 0x10u] | ((u32)rom[o + 0x11u] << 8) | ((u32)rom[o + 0x12u] << 16) | ((u32)rom[o + 0x13u] << 24));
    } else if (ew_ok(descAddr, 0x14u, 4u)) {
        w0 = ew_r32(ewram, descAddr + 0u);
        w4 = ew_r32(ewram, descAddr + 4u);
        w8 = ew_r32(ewram, descAddr + 8u);
        idx = ew_r8(ewram, descAddr + 9u);
        framePtr = descAddr + 0x0Cu;
        delay = (w8 == 8u) ? 1u : ew_r32(ewram, framePtr + 4u);
    } else {
        return;
    }
    slot = 0x02009F50u + (u32)idx * 0x18u;
    if (idx >= 18u || !ew_ok(slot, 0x18u, 4u)) {
        return;
    }
    ew_w8(ewram, slot + 1u, idx);
    ew_w32(ewram, slot + 0x0Cu, w0);
    ew_w32(ewram, slot + 0x10u, w4);
    ew_w32(ewram, slot + 0x14u, w8);
    ew_w16(ewram, slot + 2u, (u16)delay);
    ew_w8(ewram, slot + 0u, 1u);
    ew_w32(ewram, slot + 4u, framePtr);
    ew_w32(ewram, slot + 8u, framePtr);
    if (handlerFn) {
        handlerFn((u8)(w8 & 0xFFu), slot, framePtr, ctx);
    }
}

/* 0x08005B7C (RS == BM, IsScreenFadeBusyCh0): returns 1 if [0x0200A7A3] == 1, else 0. */
u32 RomGbaScreenFadeIsBusyCh0(const u8 *ewram) {
    if (!ewram || !ew_ok(0x0200A7A3u, 1u, 1u)) {
        return 0u;
    }
    return (ew_r8(ewram, 0x0200A7A3u) == 1u) ? 1u : 0u;
}

u32 RomGbaCutsceneCamSubVmAuxAdapter(void *ctx)
{
    struct RomCsCamAuxCtx *c = (struct RomCsCamAuxCtx *)ctx;
    if (!c) {
        return 0u;
    }
    return RomGbaCutsceneCamSubVmStep(c->ewram, c->rom, c->romSize,
                                      c->slAddr, c->flagsBaseAddr,
                                      c->ext, &c->lastUnhandledOp);
}

/* --- cprep9 Part A: remaining cutscene opcodes (A1, A2, A4; BM = RS + 4) --- */

/* 0x0802C478 (A1): op 0x04 WaitDialogueMask (pure EWRAM leaf via RomGbaDialogueIsBusy) */
u32 RomGbaCsOp04_WaitDialogueMask(const u8 *ewram, const u8 *code, u32 *ioPc)
{
    u8 mask = RomMapScriptReadU8(code, 1u);
    if (RomGbaDialogueIsBusy(ewram, (u32)(mask & 0x80u)) == 0u ||
        RomGbaDialogueIsBusy(ewram, (u32)(mask & 0x38u)) != 0u) {
        *ioPc += 2u;
        return 1u;
    }
    return 0u;
}

/* 0x0802C49E (A1): op 0x05 WaitSubA6F4CEq [CALLS UNHOOKED: sub_080A6F4C] */
u32 RomCsOp05_WaitSubA6F4CEq(const u8 *code, u32 curVal, u32 *ioPc)
{
    if (curVal == (u32)RomMapScriptReadU8(code, 1u)) {
        *ioPc += 2u;
        return 1u;
    }
    return 0u;
}

/* 0x0802C4B8 (A1): op 0x06 WaitSubA6E38Zero [CALLS UNHOOKED: sub_080A6E38] */
u32 RomCsOp06_WaitSubA6E38Zero(u32 curVal, u32 *ioPc)
{
    if (curVal == 0u) {
        *ioPc += 1u;
        return 1u;
    }
    return 0u;
}

/* 0x0802C4CC (A1): op 0x07 WaitFadeDone [CALLS: ScreenFadeIsBusy 0x08005B7C] */
u32 RomCsOp07_WaitFadeDone(u32 fadeNotBusy, u32 *ioPc)
{
    if (fadeNotBusy != 0u) {
        *ioPc += 1u;
        return 1u;
    }
    return 0u;
}

/* 0x0802C528 (A1): op 0x0B WaitScreenEffectDone [CALLS UNHOOKED: ScreenEffect_IsActive 0x0800266C] */
u32 RomCsOp0B_WaitScreenEffectDone(u32 isActive, u32 *ioPc)
{
    if (isActive == 0u) {
        *ioPc += 1u;
        return 1u;
    }
    return 0u;
}

/* 0x0802C53A (A1): op 0x0C WaitCam2DA1C [CALLS UNHOOKED: sub_0802DA1C(1)] */
u32 RomCsOp0C_WaitCam2DA1C(u32 isActive, u32 *ioPc)
{
    if (isActive == 0u) {
        *ioPc += 1u;
        return 1u;
    }
    return 0u;
}

/* 0x0802C582 (A1): op 0x0F WaitOverlayTaskDone [CALLS UNHOOKED: OverlayTask_IsActive 0x080038C0] */
u32 RomCsOp0F_WaitOverlayTaskDone(u32 isActive, u32 *ioPc)
{
    if (isActive == 0u) {
        *ioPc += 1u;
        return 1u;
    }
    return 0u;
}

/* 0x0802C6DE (A2): op 0x36 OpenDialogue [CALLS UNHOOKED: OpenCustomDialogue 0x0804E3B4] */
u32 RomCsOp36_OpenDialogue(const struct RomCutsceneVmRam *vm, const u8 *code, u32 *ioPc,
                           void (*openDialogueFn)(u32 textArc, u32 idx, void *ctx), void *ctx)
{
    u8 regOff = RomMapScriptReadU8(code, 1u);
    u32 textArc = CsReadU32(vm, 0x30u);
    u32 idx;
    if (regOff == 0xFFu) {
        idx = (u32)RomMapScriptReadU8(code, 2u);
        if (openDialogueFn) { openDialogueFn(textArc, idx, ctx); }
        *ioPc += 3u;
    } else {
        idx = (u32)vm->raw[regOff];
        if (openDialogueFn) { openDialogueFn(textArc, idx, ctx); }
        *ioPc += 2u;
    }
    return 1u;
}

/* 0x0802C73C (A2): op 0x39 JumpChoice (pure EWRAM leaf via RomGbaDialogueGetChoice 0x08053928) */
u32 RomGbaCsOp39_JumpChoice(const u8 *ewram, const u8 *code, u32 *ioPc)
{
    u32 choice = RomGbaDialogueGetChoice(ewram);
    *ioPc = RomMapScriptReadU32(code, 1u + (choice << 2));
    return 1u;
}

/* 0x0802CDB8 (A4): op 0x50 StartOrStopCamSubVm (pure EWRAM leaf via RomGbaCutsceneCamStart/Stop) */
u32 RomGbaCsOp50_StartOrStopCamSubVm(struct RomCutsceneVmRam *vm, u8 *ewram, u32 slAddr,
                                     const u8 *code, u32 *ioPc)
{
    u8 mode = RomMapScriptReadU8(code, 1u);
    if (mode == 0u) {
        u32 camScript = RomMapScriptReadU32(code, 2u);
        CsWriteU32(vm, 0x3Cu, camScript);
        RomGbaCutsceneCamStart(ewram, slAddr, camScript);
        vm->raw[0x13] = 1u;
        *ioPc += 6u;
    } else {
        CsWriteU32(vm, 0x3Cu, 0u);
        RomGbaCutsceneCamStop(ewram, slAddr);
        vm->raw[0x13] = 0u;
        *ioPc += 2u;
    }
    return 1u;
}

/* 0x0802CEE0 (A4): cutscene op 0x58 (old comment: op 0x56) CameraShake (pure EWRAM leaf; note asm advances pc by 4) */
u32 RomGbaCsOp56_CameraShake(u8 *ewram, u32 slAddr, const u8 *code, u32 *ioPc)
{
    u32 cam;
    if (ewram && ew_ok(slAddr + 0x0Cu, 4u, 4u)) {
        cam = ew_r32(ewram, slAddr + 0x0Cu);
        if (ew_ok(cam, 0x10u, 4u)) {
            ew_w16(ewram, cam + 0x0Eu, (u16)RomMapScriptReadU8(code, 1u));
            ew_w16(ewram, cam + 0x0Cu, (u16)RomMapScriptReadU8(code, 2u));
        }
    }
    *ioPc += 4u;
    return 1u;
}

/* --- cprep10 Part A: remaining cutscene opcodes & leaf callees (BM = RS + 4) --- */

/* 0x080538F8 (RS == BM, cprep10 A1): DialogueSetFlags (pure EWRAM leaf, [0x0200A600] |= mask) */
void RomGbaDialogueSetFlags(u8 *ewram, u32 mask)
{
    if (ewram && ew_ok(0x0200A600u, 4u, 4u)) {
        ew_w32(ewram, 0x0200A600u, ew_r32(ewram, 0x0200A600u) | mask);
    }
}

/* 0x08053908 (RS == BM, cprep10 A1): DialogueClearFlags (pure EWRAM leaf, [0x0200A600] &= ~mask) */
void RomGbaDialogueClearFlags(u8 *ewram, u32 mask)
{
    if (ewram && ew_ok(0x0200A600u, 4u, 4u)) {
        ew_w32(ewram, 0x0200A600u, ew_r32(ewram, 0x0200A600u) & ~mask);
    }
}

/* 0x0804E558 (cprep10 A1): DialogueClose (pure EWRAM leaf: *[[sl+0x2C]] = 0; ClearFlags(0xC8)) */
void RomGbaDialogueClose(u8 *ewram, u32 slAddr)
{
    u32 dlg;
    if (!ewram || !ew_ok(slAddr + 0x2Cu, 4u, 4u)) {
        return;
    }
    dlg = ew_r32(ewram, slAddr + 0x2Cu);
    if (ew_ok(dlg, 1u, 1u)) {
        ew_w8(ewram, dlg, 0u);
    }
    RomGbaDialogueClearFlags(ewram, 0xC8u);
}

/* 0x0802C70C (BM +4, cprep10 A1): op 0x37 CloseDialogue (pure EWRAM leaf via RomGbaDialogueClose) */
u32 RomGbaCsOp37_CloseDialogue(u8 *ewram, u32 slAddr, u32 *ioPc)
{
    RomGbaDialogueClose(ewram, slAddr);
    *ioPc += 1u;
    return 1u;
}

/* 0x0802C718 (BM +4, cprep10 A1): op 0x38 DialogueFlag (pure EWRAM leaf via 0x080538F8/0x08053908) */
u32 RomGbaCsOp38_DialogueFlag(u8 *ewram, const u8 *code, u32 *ioPc)
{
    u32 mask = (u32)RomMapScriptReadU8(code, 2u);
    u8 mode = RomMapScriptReadU8(code, 1u);
    if (mode == 1u) {
        RomGbaDialogueClearFlags(ewram, mask);
    } else {
        RomGbaDialogueSetFlags(ewram, mask);
    }
    *ioPc += 3u;
    return 1u;
}

/* 0x0802CC84 (BM +4, cprep10 A2): cutscene op 0x47 (old comment: op 0x48) CallNative [CALLS UNHOOKED: indirect bx r4] */
u32 RomCsOp48_CallNative(const u8 *code, u32 *ioPc, void (*callFn)(u32 fnAddr, void *ctx), void *ctx)
{
    u32 fnAddr = RomMapScriptReadU32(code, 1u);
    if (callFn) {
        callFn(fnAddr, ctx);
    }
    *ioPc += 5u;
    return 1u;
}

/* 0x0802CDEE (BM +4, cprep10 A3): op 0x51 StoryBattle [CALLS UNHOOKED: 0x08007BEC, 0x08005544, 0x0802A4C8] */
u32 RomCsOp51_StoryBattle(const u8 *code, u32 *ioPc,
                          void (*storyBattleFn)(u32 battleId, u32 arg2, void *ctx), void *ctx)
{
    u32 id = (u32)RomMapScriptReadU8(code, 1u);
    u32 a2 = (u32)RomMapScriptReadU8(code, 2u);
    if (storyBattleFn) {
        storyBattleFn(id, a2, ctx);
    }
    *ioPc += 3u;
    return 1u;
}

/* 0x0802CE1E (BM +4, cprep10 A3): op 0x52 StartTournament [CALLS UNHOOKED: BN4_START_TOURNAMENT 0x08043FA0] */
u32 RomCsOp52_StartTournament(const u8 *code, u32 *ioPc, void (*fn)(u32 tourId, void *ctx), void *ctx)
{
    if (fn) { fn((u32)RomMapScriptReadU8(code, 1u), ctx); }
    *ioPc += 2u;
    return 1u;
}

/* 0x0802CE32 (BM +4, cprep10 A3): op 0x53 AdvanceRound [CALLS UNHOOKED: 0x08044640, 0x08044744] */
u32 RomCsOp53_AdvanceRound(const u8 *code, u32 *ioPc, void (*fn)(u32 arg, void *ctx), void *ctx)
{
    if (fn) { fn((u32)RomMapScriptReadU8(code, 1u), ctx); }
    *ioPc += 2u;
    return 1u;
}

/* 0x0802CE4A (BM +4, cprep10 A3): op 0x54 OpenBracket [CALLS UNHOOKED: BN4_OPEN_BRACKET 0x08005792] */
u32 RomCsOp54_OpenBracket(const u8 *code, u32 *ioPc,
                          void (*fn)(u32 a0, u32 a1, u32 a2, void *ctx), void *ctx)
{
    if (fn) {
        fn((u32)RomMapScriptReadU8(code, 1u), (u32)RomMapScriptReadU8(code, 2u), (u32)RomMapScriptReadU8(code, 3u), ctx);
    }
    *ioPc += 4u;
    return 1u;
}

/* 0x080431B4 (cprep10 A4): pure EWRAM leaf — [[sl+0x40]+2] = 2 */
void RomGbaGsSetState2(u8 *ewram, u32 slAddr)
{
    u32 gs;
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u)) {
        return;
    }
    gs = ew_r32(ewram, slAddr + 0x40u);
    if (ew_ok(gs + 2u, 1u, 1u)) {
        ew_w8(ewram, gs + 2u, 2u);
    }
}

/* 0x08043190 (cprep10 A4): pure EWRAM leaf — SetEventFlag(0x1165), gs[0x1C]=0xFF, gs[2]=2 */
void RomGbaCutsceneSetFlag1165AndState2(u8 *ewram, u32 slAddr, u32 flagsBaseAddr)
{
    u32 gs;
    u32 fb = (flagsBaseAddr != 0u) ? flagsBaseAddr : 0x02000180u;
    if (!ewram) {
        return;
    }
    RomGbaEventFlagSet(ewram, fb, 0x1165u);
    if (ew_ok(slAddr + 0x40u, 4u, 4u)) {
        gs = ew_r32(ewram, slAddr + 0x40u);
        if (ew_ok(gs + 0x1Cu, 1u, 1u)) {
            ew_w8(ewram, gs + 0x1Cu, 0xFFu);
        }
    }
    RomGbaGsSetState2(ewram, slAddr);
}

/* 0x080431A8 (cprep10 A4): pure EWRAM leaf — ClearEventFlag(0x1165) */
void RomGbaCutsceneClearFlag1165(u8 *ewram, u32 flagsBaseAddr)
{
    u32 fb = (flagsBaseAddr != 0u) ? flagsBaseAddr : 0x02000180u;
    if (ewram) {
        RomGbaEventFlagClear(ewram, fb, 0x1165u);
    }
}

/* 0x0802CF10 (BM +4, cprep10 A4): cutscene op 0x5A (old comment: op 0x58; pure EWRAM leaf via 0x080431B4) */
u32 RomGbaCsOp58_GsSetState2(u8 *ewram, u32 slAddr, u32 *ioPc)
{
    RomGbaGsSetState2(ewram, slAddr);
    *ioPc += 1u;
    return 1u;
}

/* 0x0802CF1C (BM +4, cprep10 A4): cutscene op 0x5B (old comment: op 0x59; pure EWRAM leaf via 0x08043190) */
u32 RomGbaCsOp59_SetFlag1165(u8 *ewram, u32 slAddr, u32 flagsBaseAddr, u32 *ioPc)
{
    RomGbaCutsceneSetFlag1165AndState2(ewram, slAddr, flagsBaseAddr);
    *ioPc += 1u;
    return 1u;
}

/* 0x0802CF28 (BM +4, cprep10 A4): cutscene op 0x5C (old comment: op 0x5A; pure EWRAM leaf via 0x080431A8) */
u32 RomGbaCsOp5A_ClearFlag1165(u8 *ewram, u32 flagsBaseAddr, u32 *ioPc)
{
    RomGbaCutsceneClearFlag1165(ewram, flagsBaseAddr);
    *ioPc += 1u;
    return 1u;
}

/* 0x0802CF34 (BM +4, cprep10 A4): cutscene op 0x5D (old comment: op 0x5B) [CALLS: ResetHBlankAndVBlankCallbacks 0x08001E94] */
u32 RomCsOp5B_ResetHBlankVBlank(u32 *ioPc, void (*resetFn)(void *ctx), void *ctx)
{
    if (resetFn) { resetFn(ctx); }
    *ioPc += 1u;
    return 1u;
}

/* 0x0802CF9A (BM +4, cprep10 A5): op 0x64 [CALLS: BattleSetSideTradedNavi 0x0800EB98] */
u32 RomCsOp64_SetTradedNavi(const u8 *code, u32 *ioPc,
                            void (*setTradedFn)(u32 side, u32 slot, u32 naviId, u32 ver, void *ctx), void *ctx)
{
    if (setTradedFn) {
        setTradedFn(1u, 0u, (u32)RomMapScriptReadU8(code, 1u), (u32)RomMapScriptReadU8(code, 2u), ctx);
    }
    *ioPc += 3u;
    return 1u;
}

/* --- cprep11 Part D: remaining cutscene opcodes (D1, D3, D4; BM = RS + 4) --- */

/* 0x0802C778 (BM +4, cprep11 D1): op 0x3B NpcActionTable15 (dispatches dat_0802C794[idx/4]) */
u32 RomCsOp3B_NpcActionTable15(const u8 *code, u32 *ioPc,
                               void (*dispatchFn)(u32 tableByteOff, void *ctx), void *ctx)
{
    u32 idx = (u32)RomMapScriptReadU8(code, 1u);
    if (dispatchFn) {
        dispatchFn(idx, ctx);
    }
    *ioPc += 2u;
    return 1u;
}

/* 0x0802C7D0 (BM +4, cprep11 D1): op 0x3C NpcParamTable4 (dispatches dat_0802C800[idx/4] with reg/imm8) */
u32 RomCsOp3C_NpcParamTable4(const struct RomCutsceneVmRam *vm, const u8 *code, u32 *ioPc,
                             void (*dispatchFn)(u32 tableByteOff, u32 arg, void *ctx), void *ctx)
{
    u32 idx = (u32)RomMapScriptReadU8(code, 1u);
    u8 regOff = RomMapScriptReadU8(code, 2u);
    u32 arg = (regOff == 0xFFu) ? (u32)RomMapScriptReadU8(code, 3u) : (vm ? (u32)vm->raw[regOff] : 0u);
    if (dispatchFn) {
        dispatchFn(idx, arg, ctx);
    }
    *ioPc += 4u;
    return 1u;
}

/* 0x0802CAA8 (BM +4, cprep11 D3): op 0x43 SpawnObjKind5 [CALLS UNHOOKED: ObjectKind5_Spawn 0x08004460] */
u32 RomCsOp43_SpawnObjKind5(const u8 *code, u32 *ioPc,
                            void (*spawnFn)(u32 kind, u32 x, u32 y, u32 z, u32 param, void *ctx), void *ctx)
{
    if (spawnFn) {
        spawnFn((u32)RomMapScriptReadU8(code, 1u),
                (u32)RomMapScriptReadU16(code, 2u),
                (u32)RomMapScriptReadU16(code, 4u),
                (u32)RomMapScriptReadU16(code, 6u),
                RomMapScriptReadU32(code, 8u), ctx);
    }
    *ioPc += 0x0Cu;
    return 1u;
}

/* 0x0802CAF2 (BM +4, cprep11 D3): op 0x44 SpawnObjKind5Rel [CALLS UNHOOKED: 0x080A6DDA, ObjectKind5_Spawn] */
u32 RomCsOp44_SpawnObjKind5Rel(const u8 *code, u32 *ioPc,
                               void (*spawnFn)(u32 x, u32 y, u32 z, u32 kind, u32 param, void *ctx), void *ctx)
{
    if (spawnFn) {
        spawnFn((u32)RomMapScriptReadU16(code, 1u),
                (u32)RomMapScriptReadU16(code, 3u),
                (u32)RomMapScriptReadU16(code, 5u),
                (u32)RomMapScriptReadU8(code, 7u),
                RomMapScriptReadU32(code, 8u), ctx);
    }
    *ioPc += 0x0Cu;
    return 1u;
}

/* 0x0802CB56 (BM +4, cprep11 D4): op 0x45 SpawnObjKind5AtSlot [CALLS UNHOOKED: ObjectKind5_Spawn 0x08004460] */
u32 RomCsOp45_SpawnObjKind5AtSlot(const u8 *code, u32 *ioPc,
                                  void (*spawnFn)(u32 slot, u32 x, u32 y, u32 z, u32 kind, u32 param, void *ctx), void *ctx)
{
    if (spawnFn) {
        spawnFn((u32)RomMapScriptReadU8(code, 1u),
                (u32)RomMapScriptReadU16(code, 2u),
                (u32)RomMapScriptReadU16(code, 4u),
                (u32)RomMapScriptReadU16(code, 6u),
                (u32)RomMapScriptReadU8(code, 8u),
                RomMapScriptReadU32(code, 9u), ctx);
    }
    *ioPc += 0x0Du;
    return 1u;
}

/* 0x0802CBCA (BM +4, cprep11 D3): op 0x46 DeleteObjKind5 [CALLS UNHOOKED: ObjectKind5_Delete 0x0800449A] */
u32 RomCsOp46_DeleteObjKind5(const u8 *code, u32 *ioPc, void (*delFn)(u32 slot, void *ctx), void *ctx)
{
    if (delFn) { delFn((u32)RomMapScriptReadU8(code, 1u), ctx); }
    *ioPc += 2u;
    return 1u;
}

/* 0x0802CBEC (BM +4, cprep11 D4): op 0x47 DeleteObjKind5All [CALLS UNHOOKED: ObjectKind5_Delete 0x0800449A] */
u32 RomCsOp47_DeleteObjKind5All(u32 *ioPc, void (*delAllFn)(void *ctx), void *ctx)
{
    if (delAllFn) { delAllFn(ctx); }
    *ioPc += 1u;
    return 1u;
}

/* 0x0802CC14 (BM +4, cprep11 D4): cutscene op 0x46 (old comment: op 0x49) SceneOrMapReload [CALLS UNHOOKED: Object_SpawnList/Delete, 0x08026748, 0x0802A3D2..438] */
u32 RomCsOp49_SceneOrMapReload(const u8 *code, u32 *ioPc,
                               void (*reloadFn)(u32 mode, u32 arg, void *ctx), void *ctx)
{
    u8 mode = RomMapScriptReadU8(code, 1u);
    if (mode == 0u || mode == 2u) {
        if (reloadFn) { reloadFn((u32)mode, RomMapScriptReadU32(code, 2u), ctx); }
        *ioPc += 6u;
    } else if (mode == 1u) {
        if (reloadFn) { reloadFn(1u, (u32)RomMapScriptReadU8(code, 2u), ctx); }
        *ioPc += 3u;
    } else {
        if (reloadFn) { reloadFn((u32)mode, 0u, ctx); }
        *ioPc += 2u;
    }
    return 1u;
}

/* 0x0802CC9C (BM +4, cprep11 D4): cutscene op 0x48 (old comment: op 0x4A) Warp [CALLS UNHOOKED: 0x08005572, 0x08005664, 0x08005760] */
u32 RomCsOp4A_Warp(const u8 *code, u32 *ioPc,
                   void (*warpFn)(u32 mode, u32 target, void *ctx), void *ctx)
{
    u8 mode = RomMapScriptReadU8(code, 1u);
    if (warpFn) {
        warpFn((u32)mode, RomMapScriptReadU32(code, 2u), ctx);
    }
    *ioPc += 6u;
    return 1u;
}

/* 0x0802CEFC (BM +4, cprep11 D3): cutscene op 0x59 (old comment: op 0x57) Call080430AC [CALLS UNHOOKED: sub_080430AC] */
u32 RomCsOp57_Call080430AC(const u8 *code, u32 *ioPc, void (*fn)(u32 arg, void *ctx), void *ctx)
{
    if (fn) { fn((u32)RomMapScriptReadU8(code, 1u), ctx); }
    *ioPc += 2u;
    return 1u;
}

/* ============================================================================
 * cprep12 Part B: code_06 table entries (B1), 9 movement opcodes (B2),
 *                 and 0x080430AC preset folder loader (B3) — 96 of 96 coverage!
 * ============================================================================ */

static u32 cs_player_obj(const u8 *ewram, u32 slAddr)
{
    u32 gs;
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u)) { return 0u; }
    gs = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(gs + 0x28u, 4u, 4u)) { return 0u; }
    return ew_r32(ewram, gs + 0x28u);
}

static u32 cs_sprite_sub(const u8 *ewram, u32 objAddr)
{
    if (!ewram || !ew_ok(objAddr + 2u, 1u, 1u)) { return 0u; }
    return objAddr + ((u32)(ew_r8(ewram, objAddr + 2u) >> 4) << 4);
}

/* 0x080A6CDA (BM +0xC): SetEventFlag(0x1174) */
void RomGbaCsNpcFlag1174Set(u8 *ewram, u32 flagsBaseAddr)
{
    if (ewram) { RomGbaEventFlagSet(ewram, flagsBaseAddr ? flagsBaseAddr : 0x02000180u, 0x1174u); }
}

/* 0x080A6CE6 (BM +0xC): ClearEventFlag(0x1174) */
void RomGbaCsNpcFlag1174Clear(u8 *ewram, u32 flagsBaseAddr)
{
    if (ewram) { RomGbaEventFlagClear(ewram, flagsBaseAddr ? flagsBaseAddr : 0x02000180u, 0x1174u); }
}

/* 0x080A6CF2 (BM +0xC, dat_0802C794[0]): [0x0200B1F0]=1, SetFlag(0x1179), ClearFlag(0x1174) */
void RomGbaCsNpcEnterCutsceneMode(u8 *ewram, u32 flagsBaseAddr)
{
    u32 fb = flagsBaseAddr ? flagsBaseAddr : 0x02000180u;
    if (!ewram || !ew_ok(0x0200B1F0u, 1u, 1u)) { return; }
    ew_w8(ewram, 0x0200B1F0u, 1u);
    RomGbaEventFlagSet(ewram, fb, 0x1179u);
    RomGbaCsNpcFlag1174Clear(ewram, fb);
}

/* 0x080A6D62 (BM +0xC, dat_0802C794[1]): [0x0200B1F0]=0, SetFlag(0x1174), ClearFlag(0x117A) */
void RomGbaCsNpcExitCutsceneMode(u8 *ewram, u32 flagsBaseAddr)
{
    u32 fb = flagsBaseAddr ? flagsBaseAddr : 0x02000180u;
    if (!ewram || !ew_ok(0x0200B1F0u, 1u, 1u)) { return; }
    ew_w8(ewram, 0x0200B1F0u, 0u);
    RomGbaCsNpcFlag1174Set(ewram, fb);
    RomGbaEventFlagClear(ewram, fb, 0x117Au);
}

/* 0x080A6D3E (BM +0xC, dat_0802C794[2]): enable 8-dir move table (dat_080A58A4 RS / +0xC BM) */
void RomGbaCsNpcEnableMoveSteps(u8 *ewram, u32 moveStepsTableAddr)
{
    if (!ewram || !ew_ok(0x0200B1F0u, 0x24u, 4u)) { return; }
    ew_w8(ewram, 0x0200B1F0u + 0x15u, 1u);
    ew_w32(ewram, 0x0200B1F0u + 0x18u, 0u);
    ew_w32(ewram, 0x0200B1F0u + 0x20u, moveStepsTableAddr);
}

/* 0x080A6D54 (BM +0xC, dat_0802C794[3]): disable 8-dir move table */
void RomGbaCsNpcDisableMoveSteps(u8 *ewram)
{
    if (!ewram || !ew_ok(0x0200B1F0u, 0x24u, 4u)) { return; }
    ew_w8(ewram, 0x0200B1F0u + 0x15u, 0u);
    ew_w32(ewram, 0x0200B1F0u + 0x18u, 0u);
    ew_w32(ewram, 0x0200B1F0u + 0x20u, 0u);
}

/* 0x080A6E40 / A6E4C / A6E58 / A6E64 / A6E7A / A6E70 / A6ED2 / A6EDC / A6F5A / A6F6A */
void RomGbaCsPlayerSetFieldU8(u8 *ewram, u32 slAddr, u32 off, u8 val)
{
    u32 pl = cs_player_obj(ewram, slAddr);
    if (pl && ew_ok(pl + off, 1u, 1u)) { ew_w8(ewram, pl + off, val); }
}

u8 RomGbaCsPlayerGetFacing(const u8 *ewram, u32 slAddr)
{
    u32 pl = cs_player_obj(ewram, slAddr);
    return (pl && ew_ok(pl + 0x10u, 1u, 1u)) ? (u8)ew_r8(ewram, pl + 0x10u) : 0u;
}

/* 0x080A6E86 / A6E94 / A6EA2 / A6EB0 / A7000 / A700E: SpriteObj wrappers on player obj */
void RomGbaCsPlayerSpriteAction(u8 *ewram, u32 slAddr, u32 actionKind, u8 arg)
{
    u32 pl = cs_player_obj(ewram, slAddr);
    u32 sp = cs_sprite_sub(ewram, pl);
    if (!sp || !ew_ok(sp, 0x18u, 1u)) { return; }
    switch (actionKind) {
    case 0u: /* 0x080A6E86 -> 0x08002FE2 SpriteObj_SetFlag3Bit2 */
        ew_w8(ewram, sp + 3u, (u32)((ew_r8(ewram, sp + 3u) | 4u) & ~1u));
        break;
    case 1u: /* 0x080A6E94 -> 0x08002E96 SpriteObj_PauseAnim */
        ew_w8(ewram, sp + 1u, (u32)(ew_r8(ewram, sp + 1u) | 0x40u));
        break;
    case 2u: /* 0x080A6EA2 -> 0x08002EAC SpriteObj_ResumeAnim */
        ew_w8(ewram, sp + 1u, (u32)(ew_r8(ewram, sp + 1u) & ~0x40u));
        break;
    case 3u: /* 0x080A6EB0 -> 0x08002DEC BN4_SPRITE_PALETTE_SET */
        ew_w8(ewram, sp + 6u, arg);
        break;
    case 4u: /* 0x080A7000 -> 0x08002CE6 SpriteObj_EnableAlphaBlend */
        ew_w8(ewram, sp + 0x11u, (u32)((ew_r8(ewram, sp + 0x11u) & ~0x0Cu) | 4u));
        if (ew_ok(slAddr + 0x20u, 4u, 4u)) {
            u32 bld = ew_r32(ewram, slAddr + 0x20u);
            if (ew_ok(bld, 4u, 1u)) {
                ew_w8(ewram, bld + 2u, arg);
                ew_w8(ewram, bld + 3u, (u8)(0x10u - arg));
                ew_w8(ewram, bld + 0u, 0u);
                ew_w8(ewram, bld + 1u, 0x3Fu);
            }
        }
        break;
    case 5u: /* 0x080A700E -> 0x08002D3A SpriteObj_DisableAlphaBlend */
        ew_w8(ewram, sp + 0x11u, (u32)(ew_r8(ewram, sp + 0x11u) & ~0x0Cu));
        break;
    default:
        break;
    }
}

/* 0x0802C778 (BM +4, cprep12 B1): full op 0x3B dispatcher over all 15 dat_0802C794 entries */
u32 RomGbaCsOp3B_NpcActionTable15Full(u8 *ewram, u32 slAddr, u32 flagsBaseAddr,
                                      u32 moveStepsTableAddr, const u8 *code, u32 *ioPc,
                                      void (*overrideDispatchFn)(u32 tableByteOff, void *ctx), void *ctx)
{
    u32 idx = (u32)RomMapScriptReadU8(code, 1u);
    if (overrideDispatchFn) {
        overrideDispatchFn(idx, ctx);
        *ioPc += 2u;
        return 1u;
    }
    switch (idx >> 2) {
    case 0u:  RomGbaCsNpcEnterCutsceneMode(ewram, flagsBaseAddr); break;
    case 1u:  RomGbaCsNpcExitCutsceneMode(ewram, flagsBaseAddr); break;
    case 2u:  RomGbaCsNpcEnableMoveSteps(ewram, moveStepsTableAddr); break;
    case 3u:  RomGbaCsNpcDisableMoveSteps(ewram); break;
    case 4u:  RomGbaCsPlayerSetFieldU8(ewram, slAddr, 0x17u, 1u); break;
    case 5u:  RomGbaCsPlayerSetFieldU8(ewram, slAddr, 0x17u, 0u); break;
    case 6u:  RomGbaCsPlayerSetFieldU8(ewram, slAddr, 0x0Cu, 1u); break;
    case 7u:  RomGbaCsPlayerSetFieldU8(ewram, slAddr, 0x0Cu, 0u); break;
    case 8u:  RomGbaCsPlayerSetFieldU8(ewram, slAddr, 0x16u, 0u); break;
    case 9u:  RomGbaCsPlayerSpriteAction(ewram, slAddr, 0u, 0u); break;
    case 10u: RomGbaCsPlayerSpriteAction(ewram, slAddr, 1u, 0u); break;
    case 11u: RomGbaCsPlayerSpriteAction(ewram, slAddr, 2u, 0u); break;
    case 12u: {
        u32 pl = cs_player_obj(ewram, slAddr);
        if (pl && ew_ok(pl, 1u, 1u)) { ew_w8(ewram, pl, (u32)(ew_r8(ewram, pl) | 2u)); }
        break;
    }
    case 13u: {
        u32 pl = cs_player_obj(ewram, slAddr);
        if (pl && ew_ok(pl, 1u, 1u)) { ew_w8(ewram, pl, (u32)(ew_r8(ewram, pl) & ~2u)); }
        break;
    }
    case 14u: RomGbaCsPlayerSpriteAction(ewram, slAddr, 5u, 0u); break;
    default: break;
    }
    *ioPc += 2u;
    return 1u;
}

/* 0x0802C7D0 (BM +4, cprep12 B1): full op 0x3C dispatcher over all 4 dat_0802C800 entries */
u32 RomGbaCsOp3C_NpcParamTable4Full(u8 *ewram, u32 slAddr, const struct RomCutsceneVmRam *vm,
                                    const u8 *code, u32 *ioPc,
                                    void (*overrideDispatchFn)(u32 tableByteOff, u32 arg, void *ctx), void *ctx)
{
    u32 idx = (u32)RomMapScriptReadU8(code, 1u);
    u8 regOff = RomMapScriptReadU8(code, 2u);
    u8 arg = (regOff == 0xFFu) ? RomMapScriptReadU8(code, 3u) : (vm ? vm->raw[regOff] : 0u);
    if (overrideDispatchFn) {
        overrideDispatchFn(idx, (u32)arg, ctx);
        *ioPc += 4u;
        return 1u;
    }
    switch (idx >> 2) {
    case 0u: RomGbaCsPlayerSetFieldU8(ewram, slAddr, 0x16u, arg); break;
    case 1u: RomGbaCsPlayerSetFieldU8(ewram, slAddr, 0x10u, arg); break;
    case 2u: RomGbaCsPlayerSpriteAction(ewram, slAddr, 3u, arg); break;
    case 3u: RomGbaCsPlayerSpriteAction(ewram, slAddr, 4u, arg); break;
    default: break;
    }
    *ioPc += 4u;
    return 1u;
}

/* --- cprep12 Part B2: code_06 movement leaves & 9 remaining cutscene opcodes --- */

/* 0x080A6D7C: set [0x0200B1F0+2] = dir, SetEventFlag(0x117A) */
void RomGbaCsNpcSetFacingFlag(u8 *ewram, u32 flagsBaseAddr, u8 dir)
{
    if (!ewram || !ew_ok(0x0200B1F0u + 2u, 1u, 1u)) { return; }
    ew_w8(ewram, 0x0200B1F0u + 2u, dir);
    RomGbaEventFlagSet(ewram, flagsBaseAddr ? flagsBaseAddr : 0x02000180u, 0x117Au);
}

/* 0x080A6DD0: set [0x0200B1F0 + 8/C/10] = (x, y, z) */
void RomGbaCsNpcSetTargetPos(u8 *ewram, u32 x, u32 y, u32 z)
{
    if (!ewram || !ew_ok(0x0200B1F0u, 0x14u, 4u)) { return; }
    ew_w32(ewram, 0x0200B1F0u + 8u, x);
    ew_w32(ewram, 0x0200B1F0u + 0x0Cu, y);
    ew_w32(ewram, 0x0200B1F0u + 0x10u, z);
}

/* 0x080A6DB4: set player pos (and prev pos +0x30..+0x38) AND target pos (0x080A6DD0) */
void RomGbaCsNpcSetPlayerAndTargetPos(u8 *ewram, u32 slAddr, u32 x, u32 y, u32 z)
{
    u32 pl = cs_player_obj(ewram, slAddr);
    if (pl && ew_ok(pl, 0x3Cu, 4u)) {
        ew_w32(ewram, pl + 0x30u, ew_r32(ewram, pl + 0x24u));
        ew_w32(ewram, pl + 0x34u, ew_r32(ewram, pl + 0x28u));
        ew_w32(ewram, pl + 0x38u, ew_r32(ewram, pl + 0x2Cu));
        ew_w32(ewram, pl + 0x24u, x);
        ew_w32(ewram, pl + 0x28u, y);
        ew_w32(ewram, pl + 0x2Cu, z);
    }
    RomGbaCsNpcSetTargetPos(ewram, x, y, z);
}

/* 0x080A6E0A: add (dx, dy, dz) to [0x0200B1F0 + 8/C/10] */
void RomGbaCsNpcAddTargetPos(u8 *ewram, u32 dx, u32 dy, u32 dz)
{
    if (!ewram || !ew_ok(0x0200B1F0u, 0x14u, 4u)) { return; }
    ew_w32(ewram, 0x0200B1F0u + 8u, ew_r32(ewram, 0x0200B1F0u + 8u) + dx);
    ew_w32(ewram, 0x0200B1F0u + 0x0Cu, ew_r32(ewram, 0x0200B1F0u + 0x0Cu) + dy);
    ew_w32(ewram, 0x0200B1F0u + 0x10u, ew_r32(ewram, 0x0200B1F0u + 0x10u) + dz);
}

/* 0x080A6DE8: add (dx, dy, dz) to player pos (saving prev) AND target pos (0x080A6E0A) */
void RomGbaCsNpcAddPlayerAndTargetPos(u8 *ewram, u32 slAddr, u32 dx, u32 dy, u32 dz)
{
    u32 pl = cs_player_obj(ewram, slAddr);
    if (pl && ew_ok(pl, 0x3Cu, 4u)) {
        u32 px = ew_r32(ewram, pl + 0x24u);
        u32 py = ew_r32(ewram, pl + 0x28u);
        u32 pz = ew_r32(ewram, pl + 0x2Cu);
        ew_w32(ewram, pl + 0x30u, px); ew_w32(ewram, pl + 0x24u, px + dx);
        ew_w32(ewram, pl + 0x34u, py); ew_w32(ewram, pl + 0x28u, py + dy);
        ew_w32(ewram, pl + 0x38u, pz); ew_w32(ewram, pl + 0x2Cu, pz + dz);
    }
    RomGbaCsNpcAddTargetPos(ewram, dx, dy, dz);
}

/* 0x0802C810 (BM +4): op 0x3D MoveOrSetPos (4-entry dat_0802C890: A6DD0/A6DB4/A6E0A/A6DE8) */
u32 RomGbaCsOp3D_MoveOrSetPos(struct RomCutsceneVmRam *vm, u8 *ewram, u32 slAddr,
                              const u8 *code, u32 *ioPc)
{
    u8 sub = RomMapScriptReadU8(code, 1u);
    u32 x, y, z;
    s8 rem;
    if (!vm || !ewram) { return 0u; }
    if ((s8)sub >= 8 && vm->raw[0x12] == 0u) {
        return 0u;
    }
    if (RomCutsceneTestWaitBit(vm, 8u) == 0u) {
        u8 regOff = RomMapScriptReadU8(code, 2u);
        RomCutsceneSetWaitBit(vm, 8u);
        vm->raw[0x10] = (regOff == 0xFFu) ? RomMapScriptReadU8(code, 3u) : vm->raw[regOff];
    }
    x = (u32)(s32)(s16)RomMapScriptReadU16(code, 4u) << 12;
    y = (u32)(s32)(s16)RomMapScriptReadU16(code, 6u) << 12;
    z = (u32)(s32)(s16)RomMapScriptReadU16(code, 8u) << 12;
    switch (sub >> 2) {
    case 0u: RomGbaCsNpcSetTargetPos(ewram, x, y, z); break;
    case 1u: RomGbaCsNpcSetPlayerAndTargetPos(ewram, slAddr, x, y, z); break;
    case 2u: RomGbaCsNpcAddTargetPos(ewram, x, y, z); break;
    case 3u: RomGbaCsNpcAddPlayerAndTargetPos(ewram, slAddr, x, y, z); break;
    default: break;
    }
    rem = (s8)(vm->raw[0x10] - 1u);
    vm->raw[0x10] = (u8)rem;
    if (rem > 0) {
        return 0u;
    }
    RomCutsceneClearWaitBit(vm, 8u);
    *ioPc += 0x0Au;
    return 1u;
}

/* 0x0802C8A0 (BM +4): op 0x3E MoveAlongFacing (uses dat_0802C910 8-dir velocity table) */
u32 RomGbaCsOp3E_MoveAlongFacing(struct RomCutsceneVmRam *vm, u8 *ewram, u32 slAddr,
                                 const u8 *code, u32 *ioPc)
{
    static const s8 s_dirOff[16] = {
        0x10, -0x10, 0x10, 0x00, 0x08, 0x08, 0x00, 0x10,
        -0x10, 0x10, -0x10, 0x00, -0x08, -0x08, 0x00, -0x10
    };
    u32 dir;
    u32 speed;
    s8 rem;
    if (!vm || !ewram || vm->raw[0x12] == 0u) {
        return 0u;
    }
    dir = (u32)RomGbaCsPlayerGetFacing(ewram, slAddr);
    if (RomCutsceneTestWaitBit(vm, 8u) == 0u) {
        u8 regOff = RomMapScriptReadU8(code, 1u);
        RomCutsceneSetWaitBit(vm, 8u);
        vm->raw[0x10] = (regOff == 0xFFu) ? RomMapScriptReadU8(code, 2u) : vm->raw[regOff];
    }
    speed = (u32)RomMapScriptReadU16(code, 3u) << 8;
    RomGbaCsNpcAddTargetPos(ewram,
                            (u32)((s32)s_dirOff[(dir << 1) & 0x0Fu] * (s32)speed),
                            (u32)((s32)s_dirOff[((dir << 1) + 1u) & 0x0Fu] * (s32)speed),
                            0u);
    rem = (s8)(vm->raw[0x10] - 1u);
    vm->raw[0x10] = (u8)rem;
    if (rem > 0) {
        return 0u;
    }
    RomCutsceneClearWaitBit(vm, 8u);
    *ioPc += 5u;
    return 1u;
}

/* 0x0802C920 (BM +4): op 0x3F SetMoveStepsSpeed (0x080A6E28) */
u32 RomGbaCsOp3F_SetMoveStepsSpeed(const struct RomCutsceneVmRam *vm, u8 *ewram,
                                   const u8 *code, u32 *ioPc)
{
    u8 regOff = RomMapScriptReadU8(code, 1u);
    u16 val = (regOff == 0xFFu) ? (u16)RomMapScriptReadU8(code, 2u) : (vm ? (u16)vm->raw[regOff] : 0u);
    if (ewram && ew_ok(0x0200B1F0u, 0x1Cu, 2u) && ew_r8(ewram, 0x0200B1F0u + 0x15u) != 0u) {
        ew_w16(ewram, 0x0200B1F0u + 0x1Au, val);
    }
    *ioPc += 3u;
    return 1u;
}

/* 0x0802C940 (BM +4): op 0x40 SetMoveStepsPtr (0x080A6FF4) */
u32 RomGbaCsOp40_SetMoveStepsPtr(u8 *ewram, const u8 *code, u32 *ioPc)
{
    if (ewram && ew_ok(0x0200B1F0u + 0x20u, 4u, 4u)) {
        ew_w32(ewram, 0x0200B1F0u + 0x20u, RomMapScriptReadU32(code, 1u));
    }
    *ioPc += 5u;
    return 1u;
}

/* 0x0802C954 (BM +4): op 0x41 PlayerScaleAffine (0x080A6EEC / A6EE6 / A6F00 on 0x02000890) */
u32 RomGbaCsOp41_PlayerScaleAffine(struct RomCutsceneVmRam *vm, u8 *ewram,
                                   const u8 *code, u32 *ioPc)
{
    u8 mode = RomMapScriptReadU8(code, 1u);
    if (!ewram || !ew_ok(0x02000890u, 8u, 1u)) { return 0u; }
    if (mode == 0u) {
        ew_w8(ewram, 0x02000890u, RomMapScriptReadU8(code, 2u));
        ew_w8(ewram, 0x02000891u, RomMapScriptReadU8(code, 3u));
        ew_w8(ewram, 0x02000892u, RomMapScriptReadU8(code, 4u));
        *ioPc += 5u;
        return 1u;
    }
    if (mode == 1u) {
        ew_w8(ewram, 0x02000890u, 0x40u);
        ew_w8(ewram, 0x02000891u, 0x40u);
        ew_w8(ewram, 0x02000892u, 0u);
        *ioPc += 2u;
        return 1u;
    }
    if (!vm) { return 0u; }
    if (RomCutsceneTestWaitBit(vm, 9u) == 0u) {
        RomCutsceneSetWaitBit(vm, 9u);
        vm->raw[0x11] = RomMapScriptReadU8(code, 2u);
    }
    ew_w8(ewram, 0x02000890u, (u8)(ew_r8(ewram, 0x02000890u) + (u32)(s32)(s8)RomMapScriptReadU8(code, 3u)));
    ew_w8(ewram, 0x02000891u, (u8)(ew_r8(ewram, 0x02000891u) + (u32)(s32)(s8)RomMapScriptReadU8(code, 4u)));
    ew_w8(ewram, 0x02000892u, (u8)(ew_r8(ewram, 0x02000892u) + (u32)(s32)(s8)RomMapScriptReadU8(code, 5u)));
    {
        s8 rem = (s8)(vm->raw[0x11] - 1u);
        vm->raw[0x11] = (u8)rem;
        if (rem > 0) { return 0u; }
    }
    RomCutsceneClearWaitBit(vm, 9u);
    *ioPc += 6u;
    return 1u;
}

/* 0x0802C9DC (BM +4): op 0x42 PlayerFlashTimer (0x080A6F1A / A6F18 on [0x02000890+6]) */
u32 RomGbaCsOp42_PlayerFlashTimer(u8 *ewram, const u8 *code, u32 *ioPc)
{
    u8 mode = RomMapScriptReadU8(code, 1u);
    if (mode == 1u) {
        if (ewram && ew_ok(0x02000896u, 2u, 2u)) { ew_w16(ewram, 0x02000896u, 0u); }
        *ioPc += 2u;
        return 1u;
    }
    if (ewram && ew_ok(0x02000896u, 2u, 2u)) { ew_w16(ewram, 0x02000896u, RomMapScriptReadU16(code, 2u)); }
    *ioPc += 4u;
    return 1u;
}

/* 0x0802CA08 (BM +4): cutscene op 0x43 (old comment: op 0x43b) SetOrAddPlayerFacing (0x080A6EDC + 0x080A6D7C) */
u32 RomGbaCsOp_SetPlayerFacing(const struct RomCutsceneVmRam *vm, u8 *ewram, u32 slAddr,
                               u32 flagsBaseAddr, const u8 *code, u32 *ioPc)
{
    u8 regOff = RomMapScriptReadU8(code, 2u);
    u32 dir = (regOff == 0xFFu) ? (u32)RomMapScriptReadU8(code, 3u) : (vm ? (u32)vm->raw[regOff] : 0u);
    if (RomMapScriptReadU8(code, 1u) != 0u) {
        dir += (u32)RomGbaCsPlayerGetFacing(ewram, slAddr);
    }
    RomGbaCsNpcSetFacingFlag(ewram, flagsBaseAddr, (u8)dir);
    *ioPc += 4u;
    return 1u;
}

/* 0x0802CA3C (BM +4): cutscene op 0x44 (old comment: op 0x43c) CopyNpcPosToPlayer (reads 0x02006140 + slot*0xD8, calls A6DD0/A6D7C/A6ED2) */
u32 RomGbaCsOp_CopyNpcPosToPlayer(u8 *ewram, u32 slAddr, u32 flagsBaseAddr,
                                  const u8 *code, u32 *ioPc)
{
    u32 slot = (u32)RomMapScriptReadU8(code, 1u);
    u32 npcAddr = 0x02006140u + slot * 0xD8u;
    if (ewram && ew_ok(npcAddr, 0x30u, 4u)) {
        RomGbaCsNpcSetTargetPos(ewram, ew_r32(ewram, npcAddr + 0x24u),
                                ew_r32(ewram, npcAddr + 0x28u), ew_r32(ewram, npcAddr + 0x2Cu));
        RomGbaCsNpcSetFacingFlag(ewram, flagsBaseAddr, (u8)ew_r8(ewram, npcAddr + 0x14u));
    }
    RomGbaCsPlayerSetFieldU8(ewram, slAddr, 0x10u, RomMapScriptReadU8(code, 2u));
    *ioPc += 3u;
    return 1u;
}

/* 0x0802CA74 (BM +4): cutscene op 0x45 (old comment: op 0x43d) ObjKind5Table5 (dispatches high nibble >> 4 to 2CAA8/2CAF2/2CB56/2CBCA/2CBEC) */
u32 RomCsOp_ObjKind5Dispatch(const u8 *code, u32 *ioPc,
                             void (*spawnFn)(u32 kind, u32 x, u32 y, u32 z, u32 param, void *ctx),
                             void (*spawnRelFn)(u32 x, u32 y, u32 z, u32 kind, u32 param, void *ctx),
                             void (*spawnSlotFn)(u32 slot, u32 x, u32 y, u32 z, u32 kind, u32 param, void *ctx),
                             void (*delFn)(u32 slot, void *ctx),
                             void (*delAllFn)(void *ctx), void *ctx)
{
    u32 sub = (u32)(RomMapScriptReadU8(code, 1u) >> 4);
    switch (sub) {
    case 0u: return RomCsOp43_SpawnObjKind5(code, ioPc, spawnFn, ctx);
    case 1u: return RomCsOp44_SpawnObjKind5Rel(code, ioPc, spawnRelFn, ctx);
    case 2u: return RomCsOp45_SpawnObjKind5AtSlot(code, ioPc, spawnSlotFn, ctx);
    case 3u: return RomCsOp46_DeleteObjKind5(code, ioPc, delFn, ctx);
    case 4u: return RomCsOp47_DeleteObjKind5All(ioPc, delAllFn, ctx);
    default: return 1u;
    }
}

/* --- cprep12 Part B3: 0x080430AC (RomGbaLoadPresetFolder) + direct op 0x57 --- */

static void cs_dec_folder_pack_counts(u8 *ewram, u32 slAddr, u32 folderSlot,
                                      const struct RomChipRecord44 *chipTable, u32 chipCount)
{
    u32 foldersBase, packBase, i;
    if (!ewram || !chipTable || !ew_ok(slAddr + 0x4Cu, 8u, 4u)) { return; }
    foldersBase = ew_r32(ewram, slAddr + 0x4Cu) + folderSlot * 0x3Cu;
    packBase = ew_r32(ewram, slAddr + 0x50u);
    if (!ew_ok(foldersBase, 0x3Cu, 2u)) { return; }
    for (i = 0u; i < 0x3Cu; i += 2u) {
        u16 packed = ew_r16(ewram, foldersBase + i);
        u16 cid = (u16)(packed & 0x01FFu);
        u8 code = (u8)(packed >> 9);
        const struct RomChipRecord44 *rec = RomGetChipRecord(chipTable, chipCount, cid);
        u32 slot = 0u;
        if (rec) {
            u32 k;
            for (k = 0u; k < 4u; k++) {
                if (rec->codes[k] == code) { slot = k; break; }
            }
        }
        if (ew_ok(packBase + (u32)cid * 0x0Cu + slot, 1u, 1u)) {
            ew_w8(ewram, packBase + (u32)cid * 0x0Cu + slot,
                  (u8)(ew_r8(ewram, packBase + (u32)cid * 0x0Cu + slot) - 1u));
        }
    }
}

static void cs_copy_folder_slot(u8 *ewram, u32 slAddr, u32 srcSlot, u32 dstSlot)
{
    u32 base;
    if (!ewram || !ew_ok(slAddr + 0x4Cu, 4u, 4u)) { return; }
    base = ew_r32(ewram, slAddr + 0x4Cu);
    if (ew_ok(base + srcSlot * 0x3Cu, 0x3Cu, 4u) && ew_ok(base + dstSlot * 0x3Cu, 0x3Cu, 4u)) {
        memcpy(ewram + (base + dstSlot * 0x3Cu - EW_BASE),
               ewram + (base + srcSlot * 0x3Cu - EW_BASE), 0x3Cu);
    }
}

static void cs_load_preset_into_slot(u8 *ewram, const u8 *rom, u32 romSize,
                                     u32 slAddr, u32 presetFoldersAddr, u8 presetArg,
                                     const struct RomChipRecord44 *chipTable, u32 chipCount)
{
    u32 presetIdx = (u32)(presetArg & 0x0Fu);
    u32 dstSlot = (u32)(presetArg >> 4);
    u32 srcAddr = presetFoldersAddr + presetIdx * 0x3Cu;
    u32 foldersBase, packBase, i;
    if (!ewram || !rom || !ew_ok(slAddr + 0x4Cu, 8u, 4u)) { return; }
    if (srcAddr < 0x08000000u || (srcAddr - 0x08000000u) + 0x3Cu > romSize) { return; }
    foldersBase = ew_r32(ewram, slAddr + 0x4Cu) + dstSlot * 0x3Cu;
    packBase = ew_r32(ewram, slAddr + 0x50u);
    if (!ew_ok(foldersBase, 0x3Cu, 2u)) { return; }
    memcpy(ewram + (foldersBase - EW_BASE), rom + (srcAddr - 0x08000000u), 0x3Cu);
    if (!chipTable) { return; }
    for (i = 0u; i < 0x3Cu; i += 2u) {
        u16 packed = ew_r16(ewram, foldersBase + i);
        u16 cid = (u16)(packed & 0x01FFu);
        u8 code = (u8)(packed >> 9);
        const struct RomChipRecord44 *rec = RomGetChipRecord(chipTable, chipCount, cid);
        u32 slot = 0u;
        if (rec) {
            u32 k;
            for (k = 0u; k < 4u; k++) {
                if (rec->codes[k] == code) { slot = k; break; }
            }
        }
        if (ew_ok(packBase + (u32)cid * 0x0Cu + slot, 1u, 1u)) {
            u8 cnt = (u8)ew_r8(ewram, packBase + (u32)cid * 0x0Cu + slot);
            if (cnt < 99u) { ew_w8(ewram, packBase + (u32)cid * 0x0Cu + slot, (u32)(cnt + 1u)); }
        }
    }
}

/* 0x080430AC: load preset folder into slot table [0x02001E9C] (3 slots) */
void RomGbaLoadPresetFolder(u8 *ewram, const u8 *rom, u32 romSize,
                            u32 slAddr, u32 presetFoldersAddr, u8 presetArg,
                            const struct RomChipRecord44 *chipTable, u32 chipCount)
{
    u32 group = (u32)(presetArg >> 4);
    u32 emptySlot = 0xFFu;
    u32 i;
    if (!ewram || !ew_ok(0x02001E9Cu, 3u, 1u)) { return; }
    for (i = 0u; i < 3u; i++) {
        u8 cur = (u8)ew_r8(ewram, 0x02001E9Cu + i);
        if (cur == 0xFFu && emptySlot == 0xFFu) {
            emptySlot = i;
        }
        if ((u32)(cur >> 4) == group) {
            cs_dec_folder_pack_counts(ewram, slAddr, group, chipTable, chipCount);
            ew_w8(ewram, 0x02001E9Cu + i, presetArg);
            cs_load_preset_into_slot(ewram, rom, romSize, slAddr, presetFoldersAddr, presetArg, chipTable, chipCount);
            if (group != i) {
                cs_copy_folder_slot(ewram, slAddr, group, i);
            }
            return;
        }
    }
    if (emptySlot == 0xFFu) { return; }
    if (group == 1u) {
        u8 prev1 = (u8)ew_r8(ewram, 0x02001E9Cu + 1u);
        ew_w8(ewram, 0x02001E9Cu + 1u, presetArg);
        if (emptySlot != 1u) {
            ew_w8(ewram, 0x02001E9Cu + emptySlot, prev1);
        }
        emptySlot = 1u;
    } else {
        ew_w8(ewram, 0x02001E9Cu + emptySlot, presetArg);
    }
    cs_load_preset_into_slot(ewram, rom, romSize, slAddr, presetFoldersAddr, presetArg, chipTable, chipCount);
    if (group != emptySlot) {
        cs_copy_folder_slot(ewram, slAddr, group, emptySlot);
    }
    if (ew_ok(slAddr + 0x44u, 4u, 4u)) {
        u32 pData = ew_r32(ewram, slAddr + 0x44u);
        if (ew_ok(pData + 6u, 1u, 1u)) {
            ew_w8(ewram, pData + 6u, (u8)(ew_r8(ewram, pData + 6u) + 1u));
        }
    }
}

/* 0x0802CEFC (BM +4, cprep12 B3): cutscene op 0x59 (old comment: op 0x57) calling RomGbaLoadPresetFolder directly (no callback) */
u32 RomGbaCsOp57_LoadPresetFolder(u8 *ewram, const u8 *rom, u32 romSize,
                                  u32 slAddr, u32 presetFoldersAddr,
                                  const struct RomChipRecord44 *chipTable, u32 chipCount,
                                  const u8 *code, u32 *ioPc)
{
    RomGbaLoadPresetFolder(ewram, rom, romSize, slAddr, presetFoldersAddr,
                           RomMapScriptReadU8(code, 1u), chipTable, chipCount);
    *ioPc += 2u;
    return 1u;
}

/* cprep37b: 0x08005AFC (RS == BM) ScreenFade_Start (Ch0 at 0x0200A7A0, desc dat_0800597C). */
void RomGbaScreenFadeStartCh0(u8 *ewram, const u8 *rom, u32 romSize, u32 mode, u32 speed) {
    const u32 slot = 0x0200A7A0u;
    u32 descOff;
    if (!ewram || mode == 0xFFu || !ew_ok(slot, 0x20u, 4u)) {
        return;
    }
    ew_w8(ewram, slot + 0x0Cu, 0u);
    ew_w8(ewram, slot + 0x03u, 0u);
    ew_w8(ewram, slot + 0x00u, 0u);
    ew_w8(ewram, slot + 0x02u, 0u);
    ew_w8(ewram, slot + 0x0Du, 0u);
    if (ew_ok(0x0200A230u + 0x12u * 0x0Cu, 1u, 1u)) ew_w8(ewram, 0x0200A230u + 0x12u * 0x0Cu, 0u);
    if (ew_ok(0x0200A230u + 0x13u * 0x0Cu, 1u, 1u)) ew_w8(ewram, 0x0200A230u + 0x13u * 0x0Cu, 0u);

    ew_w8(ewram, slot + 0x01u, (u8)mode);
    descOff = 0x0000597Cu + (mode << 2);
    if (rom && descOff + 0x10u <= romSize) {
        u32 w0 = (u32)rom[descOff] | ((u32)rom[descOff + 1u] << 8)
               | ((u32)rom[descOff + 2u] << 16) | ((u32)rom[descOff + 3u] << 24);
        u32 w1 = (u32)rom[descOff + 4u] | ((u32)rom[descOff + 5u] << 8)
               | ((u32)rom[descOff + 6u] << 16) | ((u32)rom[descOff + 7u] << 24);
        ew_w32(ewram, slot + 0x10u, w0);
        ew_w32(ewram, slot + 0x14u, w1);
        ew_w16(ewram, slot + 0x18u, (u16)rom[descOff + 0x0Cu]);
        ew_w16(ewram, slot + 0x1Cu, (u16)rom[descOff + 0x0Du]);
        ew_w16(ewram, slot + 0x08u, (u16)rom[descOff + 0x0Eu]);
        ew_w16(ewram, slot + 0x0Au, (u16)((u32)rom[descOff + 0x0Fu] << 4));
    }
    ew_w8(ewram, slot + 0x00u, 1u);
    ew_w8(ewram, slot + 0x03u, 1u);
    ew_w8(ewram, slot + 0x02u, 0u);
    ew_w16(ewram, slot + 0x04u, (u16)(speed == 0xFFu ? 0x100u : speed));
}

/* cprep37b: 0x0800073C (RS == BM) SoundQueue_Enqueue — push {r0,r1,r2,r3} to 0x0200A800 (cap 0x20). */
u32 RomGbaSoundQueueEnqueue(u8 *ewram, u32 r0, u32 r1, u32 r2, u32 r3) {
    u32 cnt, dst;
    if (!ewram || !ew_ok(0x0200A800u, 0x204u, 4u)) {
        return 0u;
    }
    cnt = ew_r32(ewram, 0x0200A800u);
    if ((s32)cnt >= 0x20) {
        return 0u;
    }
    ew_w32(ewram, 0x0200A800u, cnt + 1u);
    dst = 0x0200A804u + (cnt << 4);
    ew_w32(ewram, dst + 0x00u, r0);
    ew_w32(ewram, dst + 0x04u, r1);
    ew_w32(ewram, dst + 0x08u, r2);
    ew_w32(ewram, dst + 0x0Cu, r3);
    return 1u;
}

static u32 cprep37b_rom_u32(const u8 *rom, u32 romSize, u32 off, u32 fallback) {
    if (rom && off + 4u <= romSize) {
        return (u32)rom[off] | ((u32)rom[off + 1u] << 8)
             | ((u32)rom[off + 2u] << 16) | ((u32)rom[off + 3u] << 24);
    }
    return fallback;
}

/* cprep37b: 0x080005DA (RS == BM) SoundQueue_MPlayFadeOut — enqueues MPlayFadeOut to 0x0200A800. */
u32 RomGbaSoundQueueMPlayFadeOut(u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 slAddr, u32 playerIdx, u32 speed) {
    static const u32 kPlayers[12] = {
        0x020118A0u, 0x02011B20u, 0x02011B60u, 0x02011E30u,
        0x02011D60u, 0x02011760u, 0x02011860u, 0x02011AE0u,
        0x02011DF0u, 0x02011820u, 0x02011BA0u, 0x02011E70u
    };
    u32 mpPtr = cprep37b_rom_u32(rom, romSize, 0x00000654u + (playerIdx << 2),
                                 (playerIdx < 12u) ? kPlayers[playerIdx] : 0u);
    u32 fnPtr = cprep37b_rom_u32(rom, romSize, 0x0000076Cu, 0x081127A5u);
    return RomGbaSoundQueueEnqueue(ewram, mpPtr, speed, slAddr, fnPtr);
}

/* cprep37b: 0x08000568 (RS == BM) BN4_PLAY_MUSIC — updates [gs+0x19] & enqueues start/stop. */
u32 RomGbaPlayMusic(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr, u32 songId) {
    u32 gs, fnPtr;
    if (!ewram || !ew_ok(slAddr + 0x40u, 4u, 4u)) {
        return 0u;
    }
    gs = ew_r32(ewram, slAddr + 0x40u);
    if (!ew_ok(gs + 0x19u, 1u, 1u)) {
        return 0u;
    }
    if ((songId & 0xFFu) == ew_r8(ewram, gs + 0x19u)) {
        return 0u;
    }
    ew_w8(ewram, gs + 0x19u, (u8)songId);
    if (songId == 0xFFu) {
        fnPtr = cprep37b_rom_u32(rom, romSize, 0x00000764u, 0x0811297Du);
    } else {
        fnPtr = cprep37b_rom_u32(rom, romSize, 0x00000760u, 0x08112849u);
    }
    return RomGbaSoundQueueEnqueue(ewram, songId, slAddr, 0u, fnPtr);
}
