#include "core_ewram_rom.h"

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

/* 0x0802CFF2: 4-thread cutscene VM frame stepper.
 * Runs threads 0..3 (+0x1C..+0x28), leaves vm->raw[0x12] == 4 (matching asm),
 * invokes auxFn (0x0802BE0C) when [vm+0x3C] != 0, and handles skipTarget38. */
u32 RomCutsceneStepFrame(struct RomCutsceneVmRam *vm,
                         const struct RomMapScriptMemView *mem,
                         u8 skipPressed,
                         u8 isBlueMoon,
                         u32 maxStepsPerThread,
                         RomCutsceneAuxFn auxFn,
                         void *auxCtx,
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
            case 0x08u: cont = RomCsOp08_WaitCamBusy13(vm, &pc); break;
            case 0x09u: cont = RomCsOp09_WaitRegEq(vm, code, &pc); break;
            case 0x0Au: cont = RomCsOp0A_WaitThreadIdle(vm, mem, code, &pc, isBlueMoon); break;
            case 0x0Du: cont = RomCsOp0D_WaitFlagSet(mem->eventFlags, code, &pc); break;
            case 0x0Eu: cont = RomCsOp0E_WaitFlagClear(mem->eventFlags, code, &pc); break;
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

/* 0x0802C6A2 (BM +4): op 0x34 WriteNpcPtrByte (pure EWRAM leaf; [[vm + 0x44 + idx*4] + off] = val) */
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

/* 0x0802C6C6 (BM +4): op 0x35 WriteVmByte (pure EWRAM leaf; [vm + off] = val) */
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
