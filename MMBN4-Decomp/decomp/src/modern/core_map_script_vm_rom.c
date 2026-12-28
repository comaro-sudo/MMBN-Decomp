#include "core_ewram_rom.h"

/*
 * core_map_script_vm_rom.c
 *
 * ROM-traced Map-Init / Continuous Script VM (dat_0802A7D0, 64 opcodes 0x00..0x3F)
 * from MMBN4 (RS/BM) code_02.s:
 *
 * Dispatchers:
 *   - 0x0802AEF6: RomMapScriptInitAndRun (zeros 0x34B at 0x0200B490, stores +8/+0xC, runs init)
 *   - 0x0802AF2A: RomMapScriptRunContinuous (runs [0x0200B490 + 0x0C])
 *   - 0x0802AF4E: RomMapScriptRunSecondary (runs [0x0200B490 + 0x10] if nonzero)
 *
 * Pure leaf operand readers (0x0802AF80..0x0802AFCE):
 *   - 0x0802AF80: RomMapScriptReadU8
 *   - 0x0802AF88: RomMapScriptReadS8
 *   - 0x0802AF94: RomMapScriptReadU16
 *   - 0x0802AFA2: RomMapScriptReadS16
 *   - 0x0802AFB4: RomMapScriptReadU32 (CutsceneReadU32)
 *
 * Opcode table dat_0802A7D0 (0x00..0x3F — ALL 64 opcodes traced, cprep + cprep6 Part B):
 *   PURE / RAM / FLAG (34 opcodes — no external unhooked subsystems):
 *     0x00 0x0802A8D0 End (leaf)
 *     0x01 0x0802A8D4 Jump (leaf)
 *     0x02 0x0802A8E2 JumpIfProgressInRange (gs+6)
 *     0x03 0x0802A912 JumpIfFlagSet (TestEventFlag)
 *     0x04 0x0802A942 JumpIfFlagRangeAllSet (TestEventFlagRangeAll)
 *     0x05 0x0802A96E JumpIfFlagClear (TestEventFlag)
 *     0x06 0x0802A99E JumpIfFlagRangeNotAllSet (TestEventFlagRangeAll)
 *     0x07 0x0802A9CA JumpIfMemEq (u8/u16/u32 at GBA addr)
 *     0x0A 0x0802C612 JumpIfGs10Eq (gs+0x10)
 *     0x0B 0x0802C636 JumpIfGs10Ne (gs+0x10)
 *     0x0E 0x0802AB0A JumpIfBattleResultEq (gs+0x0E)
 *     0x0F 0x0802AB2E JumpIfBattleResultNe (gs+0x0E)
 *     0x10 0x0802C65A JumpIfGs0AEq (gs+0x0A)
 *     0x11 0x0802C67E JumpIfProgress0ANe (progress+0x0A)
 *     0x12 0x0802AB52 JumpIfPlayerZEq ((s32)playerZ >> 16)
 *     0x13 0x0802AB7A JumpIfPlayerZNe ((s32)playerZ >> 16)
 *     0x14 0x0802ABA2 JumpIfGs58Eq (u32 at gs+0x58)
 *     0x15 0x0802ABC6 JumpIfGs58Ne (u32 at gs+0x58)
 *     0x16 0x0802ABEA JumpIfPlaythroughInRange (progress+0x0D)
 *     0x1B 0x0802AC98 SetGs12_13 (gs+0x12, gs+0x13)
 *     0x1C 0x0802ACB4 SetFlag (SetEventFlag)
 *     0x1D 0x0802ACD6 ClearFlag (ClearEventFlag)
 *     0x1E 0x0802ACF8 SetFlagRange (SetEventFlagRange)
 *     0x1F 0x0802AD16 ClearFlagRange (ClearEventFlagRange)
 *     0x20 0x0802AD34 SetFlagList (negative-terminated s16 ROM list)
 *     0x21 0x0802AD54 ClearFlagList (negative-terminated s16 ROM list)
 *     0x24 0x0802ADAA WriteMemU8 (GBA addr)
 *     0x25 0x0802ADC2 WriteMemU16 (GBA addr)
 *     0x26 0x0802ADDA WriteMemU32 (GBA addr)
 *     0x27 0x0802ADF2 WriteGsU8 (gs+off)
 *     0x28 0x0802AE0E WriteProgressU8 (progress+off)
 *     0x33 0x0802CE6E SwapOpponentProgress (gs+6/7 <-> progress+0xE/0xF, dat_0802C2DD)
 *     0x36 0x0802AEA2 SetSecondaryScript (vm+0x10)
 *     0x3E 0x0802CFBA SetFlagLoggedRange (SetEventFlagLogged1200 0x0802519C, pure EWRAM)
 *
 *   EXTERNAL-SUBSYSTEM (30 opcodes — ported faithfully via optional RomMapScriptExtCallbacks;
 *   when ext or callback is NULL, RomMapScriptRunAt stops and reports *outUnhandledOp so
 *   runner hooks can decline scripts reaching unhooked game code):
 *     0x08 0x0802AA24, 0x09 0x0802AA5A, 0x0C 0x0802AAAA, 0x0D 0x0802AADA,
 *     0x17 0x0802AC1A, 0x18 0x0802AC34, 0x19 0x0802AC4E, 0x1A 0x0802AC6A,
 *     0x22 0x0802AD74, 0x23 0x0802AD8E, 0x29 0x0802AE2A, 0x2A 0x0802AE3E,
 *     0x2B 0x0802AE52, 0x2C..0x31 0x0802CD02..0x0802CD8C, 0x32 0x0802AE80,
 *     0x34 0x0802CEB0, 0x35 0x0802CED4, 0x37..0x3C 0x0802CF40..0x0802CF8A,
 *     0x3D 0x0802AEC6, 0x3F 0x0802CFDE
 */

static const u8 *MsResolveRead(const struct RomMapScriptMemView *mem, u32 gbaAddr)
{
    if (!mem) {
        return 0;
    }
    if (gbaAddr >= 0x08000000u && mem->rom) {
        u32 off = gbaAddr - 0x08000000u;
        return (off < mem->romSize) ? &mem->rom[off] : 0;
    }
    if (gbaAddr >= 0x02000000u && gbaAddr < 0x02040000u && mem->ewram) {
        return &mem->ewram[gbaAddr - 0x02000000u];
    }
    if (gbaAddr >= 0x03000000u && gbaAddr < 0x03008000u && mem->iwram) {
        return &mem->iwram[gbaAddr - 0x03000000u];
    }
    return 0;
}

static u8 *MsResolveWrite(const struct RomMapScriptMemView *mem, u32 gbaAddr)
{
    if (!mem) {
        return 0;
    }
    if (gbaAddr >= 0x02000000u && gbaAddr < 0x02040000u && mem->ewram) {
        return &mem->ewram[gbaAddr - 0x02000000u];
    }
    if (gbaAddr >= 0x03000000u && gbaAddr < 0x03008000u && mem->iwram) {
        return &mem->iwram[gbaAddr - 0x03000000u];
    }
    return 0;
}

/* ARM7TDMI ldrh at `addr`: reads aligned halfword at (addr & ~1), rotates right by 8 if odd */
static u32 MsArmLdrh(const struct RomMapScriptMemView *mem, u32 addr)
{
    u32 aligned = addr & ~1u;
    u16 hw;
    const u8 *p;
    if (mem && mem->busRead16) {
        hw = mem->busRead16(aligned, mem->busCtx);
    } else {
        p = MsResolveRead(mem, aligned);
        hw = p ? (u16)((u16)p[0] | ((u16)p[1] << 8)) : 0u;
    }
    if ((addr & 1u) != 0u) {
        return (((u32)(hw & 0xFFu)) << 24) | ((u32)hw >> 8);
    }
    return (u32)hw;
}

/* ARM7TDMI ldr at `addr`: reads aligned word at (addr & ~3), rotates right by (addr & 3)*8 */
static u32 MsArmLdr(const struct RomMapScriptMemView *mem, u32 addr)
{
    u32 aligned = addr & ~3u;
    u32 w;
    u32 rot = (addr & 3u) << 3;
    const u8 *p;
    if (mem && mem->busRead32) {
        w = mem->busRead32(aligned, mem->busCtx);
    } else {
        p = MsResolveRead(mem, aligned);
        w = p ? ((u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24)) : 0u;
    }
    return rot ? ((w >> rot) | (w << (32u - rot))) : w;
}

/* ARM7TDMI ldrh on the 0x34-byte host VM struct (rotates on odd offset) */
static u32 MsVmReadRegU16(const struct RomMapScriptVmRam *vm, u8 off)
{
    u32 aligned = (u32)off & ~1u;
    u16 hw;
    if (!vm || aligned + 1u >= 0x34u) {
        return 0u;
    }
    hw = (u16)((u16)vm->raw[aligned] | ((u16)vm->raw[aligned + 1u] << 8));
    if ((off & 1u) != 0u) {
        return (((u32)(hw & 0xFFu)) << 24) | ((u32)hw >> 8);
    }
    return (u32)hw;
}

/* GBA-EWRAM ldrh [vmAddr + off] (cprep4 A4: reads past 0x34B VM & rotates on odd address) */
u32 RomGbaVmReadRegU16(const u8 *ewram, u32 vmAddr, u8 off)
{
    u32 addr = vmAddr + (u32)off;
    u32 aligned = addr & ~1u;
    u16 hw;
    if (!ewram || !ew_ok(aligned, 2u, 2u)) {
        return 0u;
    }
    hw = ew_r16(ewram, aligned);
    if ((addr & 1u) != 0u) {
        return (((u32)(hw & 0xFFu)) << 24) | ((u32)hw >> 8);
    }
    return (u32)hw;
}

static u32 MsVmReadU32(const struct RomMapScriptVmRam *vm, u32 off)
{
    if (!vm || off + 3u >= 0x34u) {
        return 0u;
    }
    return ((u32)vm->raw[off]) |
           ((u32)vm->raw[off + 1u] << 8) |
           ((u32)vm->raw[off + 2u] << 16) |
           ((u32)vm->raw[off + 3u] << 24);
}

static void MsVmWriteU32(struct RomMapScriptVmRam *vm, u32 off, u32 val)
{
    if (!vm || off + 3u >= 0x34u) {
        return;
    }
    vm->raw[off]      = (u8)(val & 0xFFu);
    vm->raw[off + 1u] = (u8)((val >> 8) & 0xFFu);
    vm->raw[off + 2u] = (u8)((val >> 16) & 0xFFu);
    vm->raw[off + 3u] = (u8)((val >> 24) & 0xFFu);
}

/* 0x0802AF80: pure leaf u8 operand reader */
u8 RomMapScriptReadU8(const u8 *code, u32 off)
{
    return code ? code[off] : 0u;
}

/* 0x0802AF88: pure leaf s8 operand reader (lsls #24; asrs #24) */
s8 RomMapScriptReadS8(const u8 *code, u32 off)
{
    return code ? (s8)code[off] : 0;
}

/* 0x0802AF94: pure leaf unaligned LE u16 operand reader */
u16 RomMapScriptReadU16(const u8 *code, u32 off)
{
    if (!code) {
        return 0u;
    }
    return (u16)((u16)code[off] | ((u16)code[off + 1u] << 8));
}

/* 0x0802AFA2: pure leaf unaligned LE s16 operand reader (lsls #16; asrs #16) */
s16 RomMapScriptReadS16(const u8 *code, u32 off)
{
    return (s16)RomMapScriptReadU16(code, off);
}

/* 0x0802AFB4 (CutsceneReadU32): pure leaf unaligned LE u32 operand reader */
u32 RomMapScriptReadU32(const u8 *code, u32 off)
{
    if (!code) {
        return 0u;
    }
    return ((u32)code[off]) |
           ((u32)code[off + 1u] << 8) |
           ((u32)code[off + 2u] << 16) |
           ((u32)code[off + 3u] << 24);
}

/* 0x0802A8D0: op 0x00 End (pure leaf) */
u32 RomMsOp00_End(u32 *ioPc)
{
    (void)ioPc;
    return 0u;
}

/* 0x0802A8D4: op 0x01 Jump (pure leaf) */
u32 RomMsOp01_Jump(const u8 *code, u32 *ioPc)
{
    if (!code || !ioPc) {
        return 0u;
    }
    *ioPc = RomMapScriptReadU32(code, 1u);
    return 1u;
}

/* 0x0802A8E2: op 0x02 JumpIfProgressInRange (gs+6 in [lo, hi], signed cmp) */
u32 RomMsOp02_JumpIfProgressInRange(const u8 *code, u8 gsProgress06, u32 *ioPc)
{
    s32 val = (s32)gsProgress06;
    s32 lo = (s32)RomMapScriptReadU8(code, 1u);
    s32 hi = (s32)RomMapScriptReadU8(code, 2u);
    if (val >= lo && val <= hi) {
        *ioPc = RomMapScriptReadU32(code, 3u);
    } else {
        *ioPc += 7u;
    }
    return 1u;
}

/* 0x0802A912: op 0x03 JumpIfFlagSet */
u32 RomMsOp03_JumpIfFlagSet(const u8 *code,
                            const struct RomMapScriptVmRam *vm,
                            const struct RomEventFlags *eventFlags,
                            u32 *ioPc)
{
    u8 regOff = RomMapScriptReadU8(code, 1u);
    u32 flag = (regOff == 0xFFu) ? (u32)RomMapScriptReadU16(code, 2u) : MsVmReadRegU16(vm, regOff);
    if (eventFlags && RomEventFlagTest(eventFlags, flag) != 0u) {
        *ioPc = RomMapScriptReadU32(code, 4u);
    } else {
        *ioPc += 8u;
    }
    return 1u;
}

/* 0x0802A912 (GBA EWRAM, cprep4 A3/A4): handles past-VM offsets, odd ldrh rotation & flag >= 0x1F00 */
u32 RomGbaMsOp03_JumpIfFlagSet(const u8 *code, const u8 *ewram, u32 vmAddr, u32 flagsBaseAddr, u32 *ioPc)
{
    u8 regOff = RomMapScriptReadU8(code, 1u);
    u32 flag = (regOff == 0xFFu) ? (u32)RomMapScriptReadU16(code, 2u) : RomGbaVmReadRegU16(ewram, vmAddr, regOff);
    if (RomGbaEventFlagTest(ewram, flagsBaseAddr, flag) != 0u) {
        *ioPc = RomMapScriptReadU32(code, 4u);
    } else {
        *ioPc += 8u;
    }
    return 1u;
}

/* 0x0802A942: op 0x04 JumpIfFlagRangeAllSet */
u32 RomMsOp04_JumpIfFlagRangeAllSet(const u8 *code,
                                    const struct RomEventFlags *eventFlags,
                                    u32 *ioPc)
{
    u8 count = RomMapScriptReadU8(code, 1u);
    u16 first = RomMapScriptReadU16(code, 2u);
    if (eventFlags && RomEventFlagTestRangeAll(eventFlags, first, count) != 0u) {
        *ioPc = RomMapScriptReadU32(code, 4u);
    } else {
        *ioPc += 8u;
    }
    return 1u;
}

/* 0x0802A96E: op 0x05 JumpIfFlagClear */
u32 RomMsOp05_JumpIfFlagClear(const u8 *code,
                              const struct RomMapScriptVmRam *vm,
                              const struct RomEventFlags *eventFlags,
                              u32 *ioPc)
{
    u8 regOff = RomMapScriptReadU8(code, 1u);
    u32 flag = (regOff == 0xFFu) ? (u32)RomMapScriptReadU16(code, 2u) : MsVmReadRegU16(vm, regOff);
    if (!eventFlags || RomEventFlagTest(eventFlags, flag) == 0u) {
        *ioPc = RomMapScriptReadU32(code, 4u);
    } else {
        *ioPc += 8u;
    }
    return 1u;
}

/* 0x0802A96E (GBA EWRAM, cprep4 A3/A4) */
u32 RomGbaMsOp05_JumpIfFlagClear(const u8 *code, const u8 *ewram, u32 vmAddr, u32 flagsBaseAddr, u32 *ioPc)
{
    u8 regOff = RomMapScriptReadU8(code, 1u);
    u32 flag = (regOff == 0xFFu) ? (u32)RomMapScriptReadU16(code, 2u) : RomGbaVmReadRegU16(ewram, vmAddr, regOff);
    if (RomGbaEventFlagTest(ewram, flagsBaseAddr, flag) == 0u) {
        *ioPc = RomMapScriptReadU32(code, 4u);
    } else {
        *ioPc += 8u;
    }
    return 1u;
}

/* 0x0802A99E: op 0x06 JumpIfFlagRangeNotAllSet */
u32 RomMsOp06_JumpIfFlagRangeNotAllSet(const u8 *code,
                                       const struct RomEventFlags *eventFlags,
                                       u32 *ioPc)
{
    u8 count = RomMapScriptReadU8(code, 1u);
    u16 first = RomMapScriptReadU16(code, 2u);
    if (!eventFlags || RomEventFlagTestRangeAll(eventFlags, first, count) == 0u) {
        *ioPc = RomMapScriptReadU32(code, 4u);
    } else {
        *ioPc += 8u;
    }
    return 1u;
}

/* 0x0802A9CA: op 0x07 JumpIfMemEq (sizeMode 0=u8, 1=u16, 2=u32; ARM7TDMI rotated loads + bus callbacks) */
u32 RomMsOp07_JumpIfMemEq(const u8 *code,
                          const struct RomMapScriptMemView *mem,
                          u32 *ioPc)
{
    u8 sizeMode = RomMapScriptReadU8(code, 1u);
    u32 addr = RomMapScriptReadU32(code, 2u);
    u32 target = RomMapScriptReadU32(code, 6u);

    if (sizeMode == 1u) {
        u32 imm = (u32)RomMapScriptReadU16(code, 0x0Au);
        u32 val = MsArmLdrh(mem, addr);
        if (val == imm) {
            *ioPc = target;
        } else {
            *ioPc += 0x0Cu;
        }
    } else if (sizeMode == 2u) {
        u32 imm = RomMapScriptReadU32(code, 0x0Au);
        u32 val = MsArmLdr(mem, addr);
        if (val == imm) {
            *ioPc = target;
        } else {
            *ioPc += 0x0Eu;
        }
    } else {
        u8 imm = RomMapScriptReadU8(code, 0x0Au);
        u8 val;
        if (mem && mem->busRead8) {
            val = mem->busRead8(addr, mem->busCtx);
        } else {
            const u8 *p = MsResolveRead(mem, addr);
            val = p ? p[0] : 0u;
        }
        if (val == imm) {
            *ioPc = target;
        } else {
            *ioPc += 0x0Bu;
        }
    }
    return 1u;
}

/* 0x0802AB0A: op 0x0E JumpIfBattleResultEq (gs+0x0E == imm8) */
u32 RomMsOp0E_JumpIfBattleResultEq(const u8 *code, u8 gsBattleResult0E, u32 *ioPc)
{
    if (gsBattleResult0E == RomMapScriptReadU8(code, 1u)) {
        *ioPc = RomMapScriptReadU32(code, 2u);
    } else {
        *ioPc += 6u;
    }
    return 1u;
}

/* 0x0802AB2E: op 0x0F JumpIfBattleResultNe (gs+0x0E != imm8) */
u32 RomMsOp0F_JumpIfBattleResultNe(const u8 *code, u8 gsBattleResult0E, u32 *ioPc)
{
    if (gsBattleResult0E != RomMapScriptReadU8(code, 1u)) {
        *ioPc = RomMapScriptReadU32(code, 2u);
    } else {
        *ioPc += 6u;
    }
    return 1u;
}

/* 0x0802AB52: op 0x12 JumpIfPlayerZEq (((s32)playerZ >> 16) == s16[+1]) */
u32 RomMsOp12_JumpIfPlayerZEq(const u8 *code, s32 playerZ, u32 *ioPc)
{
    s32 zInt = playerZ >> 16;
    s32 imm = (s32)RomMapScriptReadS16(code, 1u);
    if (zInt == imm) {
        *ioPc = RomMapScriptReadU32(code, 3u);
    } else {
        *ioPc += 7u;
    }
    return 1u;
}

/* 0x0802AB7A: op 0x13 JumpIfPlayerZNe (((s32)playerZ >> 16) != s16[+1]) */
u32 RomMsOp13_JumpIfPlayerZNe(const u8 *code, s32 playerZ, u32 *ioPc)
{
    s32 zInt = playerZ >> 16;
    s32 imm = (s32)RomMapScriptReadS16(code, 1u);
    if (zInt != imm) {
        *ioPc = RomMapScriptReadU32(code, 3u);
    } else {
        *ioPc += 7u;
    }
    return 1u;
}

/* 0x0802ABA2: op 0x14 JumpIfGs58Eq (u32[gs+0x58] == u16[+1]) */
u32 RomMsOp14_JumpIfGs58Eq(const u8 *code, u32 gsWord58, u32 *ioPc)
{
    if (gsWord58 == (u32)RomMapScriptReadU16(code, 1u)) {
        *ioPc = RomMapScriptReadU32(code, 3u);
    } else {
        *ioPc += 7u;
    }
    return 1u;
}

/* 0x0802ABC6: op 0x15 JumpIfGs58Ne (u32[gs+0x58] != u16[+1]) */
u32 RomMsOp15_JumpIfGs58Ne(const u8 *code, u32 gsWord58, u32 *ioPc)
{
    if (gsWord58 != (u32)RomMapScriptReadU16(code, 1u)) {
        *ioPc = RomMapScriptReadU32(code, 3u);
    } else {
        *ioPc += 7u;
    }
    return 1u;
}

/* 0x0802ABEA: op 0x16 JumpIfPlaythroughInRange (progress+0x0D in [lo, hi]) */
u32 RomMsOp16_JumpIfPlaythroughInRange(const u8 *code, u8 playthrough0D, u32 *ioPc)
{
    s32 val = (s32)playthrough0D;
    s32 lo = (s32)RomMapScriptReadU8(code, 1u);
    s32 hi = (s32)RomMapScriptReadU8(code, 2u);
    if (val >= lo && val <= hi) {
        *ioPc = RomMapScriptReadU32(code, 3u);
    } else {
        *ioPc += 7u;
    }
    return 1u;
}

/* 0x0802AC98: op 0x1B SetGs12_13 */
u32 RomMsOp1B_SetGs12_13(const u8 *code, u8 *gameState, u32 *ioPc)
{
    if (gameState) {
        gameState[0x12] = RomMapScriptReadU8(code, 1u);
        gameState[0x13] = RomMapScriptReadU8(code, 2u);
    }
    *ioPc += 3u;
    return 1u;
}

/* 0x0802ACB4: op 0x1C SetFlag */
u32 RomMsOp1C_SetFlag(const u8 *code,
                      const struct RomMapScriptVmRam *vm,
                      struct RomEventFlags *eventFlags,
                      u32 *ioPc)
{
    u8 regOff = RomMapScriptReadU8(code, 1u);
    u32 flag = (regOff == 0xFFu) ? (u32)RomMapScriptReadU16(code, 2u) : MsVmReadRegU16(vm, regOff);
    if (eventFlags) {
        RomEventFlagSet(eventFlags, flag);
    }
    *ioPc += 4u;
    return 1u;
}

/* 0x0802ACB4 (GBA EWRAM, cprep4 A3/A4) */
u32 RomGbaMsOp1C_SetFlag(const u8 *code, u8 *ewram, u32 vmAddr, u32 flagsBaseAddr, u32 *ioPc)
{
    u8 regOff = RomMapScriptReadU8(code, 1u);
    u32 flag = (regOff == 0xFFu) ? (u32)RomMapScriptReadU16(code, 2u) : RomGbaVmReadRegU16(ewram, vmAddr, regOff);
    RomGbaEventFlagSet(ewram, flagsBaseAddr, flag);
    *ioPc += 4u;
    return 1u;
}

/* 0x0802ACD6: op 0x1D ClearFlag */
u32 RomMsOp1D_ClearFlag(const u8 *code,
                        const struct RomMapScriptVmRam *vm,
                        struct RomEventFlags *eventFlags,
                        u32 *ioPc)
{
    u8 regOff = RomMapScriptReadU8(code, 1u);
    u32 flag = (regOff == 0xFFu) ? (u32)RomMapScriptReadU16(code, 2u) : MsVmReadRegU16(vm, regOff);
    if (eventFlags) {
        RomEventFlagClear(eventFlags, flag);
    }
    *ioPc += 4u;
    return 1u;
}

/* 0x0802ACD6 (GBA EWRAM, cprep4 A3/A4) */
u32 RomGbaMsOp1D_ClearFlag(const u8 *code, u8 *ewram, u32 vmAddr, u32 flagsBaseAddr, u32 *ioPc)
{
    u8 regOff = RomMapScriptReadU8(code, 1u);
    u32 flag = (regOff == 0xFFu) ? (u32)RomMapScriptReadU16(code, 2u) : RomGbaVmReadRegU16(ewram, vmAddr, regOff);
    RomGbaEventFlagClear(ewram, flagsBaseAddr, flag);
    *ioPc += 4u;
    return 1u;
}

/* 0x0802ACF8: op 0x1E SetFlagRange */
u32 RomMsOp1E_SetFlagRange(const u8 *code, struct RomEventFlags *eventFlags, u32 *ioPc)
{
    u8 count = RomMapScriptReadU8(code, 1u);
    u16 first = RomMapScriptReadU16(code, 2u);
    if (eventFlags) {
        RomEventFlagSetRange(eventFlags, first, count);
    }
    *ioPc += 4u;
    return 1u;
}

/* 0x0802AD16: op 0x1F ClearFlagRange */
u32 RomMsOp1F_ClearFlagRange(const u8 *code, struct RomEventFlags *eventFlags, u32 *ioPc)
{
    u8 count = RomMapScriptReadU8(code, 1u);
    u16 first = RomMapScriptReadU16(code, 2u);
    if (eventFlags) {
        RomEventFlagClearRange(eventFlags, first, count);
    }
    *ioPc += 4u;
    return 1u;
}

/* 0x0802AD34: op 0x20 SetFlagList (negative-terminated s16 list at u32[+1]) */
u32 RomMsOp20_SetFlagList(const u8 *code,
                          const struct RomMapScriptMemView *mem,
                          u32 *ioPc)
{
    u32 listAddr = RomMapScriptReadU32(code, 1u);
    u32 off = 0u;
    if (mem && mem->eventFlags) {
        for (;;) {
            const u8 *p = MsResolveRead(mem, listAddr + off);
            s16 flag;
            if (!p) {
                break;
            }
            flag = (s16)((u16)p[0] | ((u16)p[1] << 8));
            if (flag < 0) {
                break;
            }
            RomEventFlagSet(mem->eventFlags, (u16)flag);
            off += 2u;
        }
    }
    *ioPc += 5u;
    return 1u;
}

/* 0x0802AD54: op 0x21 ClearFlagList (negative-terminated s16 list at u32[+1]) */
u32 RomMsOp21_ClearFlagList(const u8 *code,
                            const struct RomMapScriptMemView *mem,
                            u32 *ioPc)
{
    u32 listAddr = RomMapScriptReadU32(code, 1u);
    u32 off = 0u;
    if (mem && mem->eventFlags) {
        for (;;) {
            const u8 *p = MsResolveRead(mem, listAddr + off);
            s16 flag;
            if (!p) {
                break;
            }
            flag = (s16)((u16)p[0] | ((u16)p[1] << 8));
            if (flag < 0) {
                break;
            }
            RomEventFlagClear(mem->eventFlags, (u16)flag);
            off += 2u;
        }
    }
    *ioPc += 5u;
    return 1u;
}

/* 0x0802ADAA: op 0x24 WriteMemU8 (uses busWrite8 when provided) */
u32 RomMsOp24_WriteMemU8(const u8 *code,
                         const struct RomMapScriptMemView *mem,
                         u32 *ioPc)
{
    u32 addr = RomMapScriptReadU32(code, 1u);
    u8 val = RomMapScriptReadU8(code, 5u);
    if (mem && mem->busWrite8) {
        mem->busWrite8(addr, val, mem->busCtx);
    } else {
        u8 *p = MsResolveWrite(mem, addr);
        if (p) {
            p[0] = val;
        }
    }
    *ioPc += 6u;
    return 1u;
}

/* 0x0802ADC2: op 0x25 WriteMemU16 (ARM7TDMI strh aligns addr & ~1; uses busWrite16 when provided) */
u32 RomMsOp25_WriteMemU16(const u8 *code,
                          const struct RomMapScriptMemView *mem,
                          u32 *ioPc)
{
    u32 addr = RomMapScriptReadU32(code, 1u) & ~1u;
    u16 val = RomMapScriptReadU16(code, 5u);
    if (mem && mem->busWrite16) {
        mem->busWrite16(addr, val, mem->busCtx);
    } else {
        u8 *p = MsResolveWrite(mem, addr);
        if (p) {
            p[0] = (u8)(val & 0xFFu);
            p[1] = (u8)((val >> 8) & 0xFFu);
        }
    }
    *ioPc += 7u;
    return 1u;
}

/* 0x0802ADDA: op 0x26 WriteMemU32 (ARM7TDMI str aligns addr & ~3; uses busWrite32 when provided) */
u32 RomMsOp26_WriteMemU32(const u8 *code,
                          const struct RomMapScriptMemView *mem,
                          u32 *ioPc)
{
    u32 addr = RomMapScriptReadU32(code, 1u) & ~3u;
    u32 val = RomMapScriptReadU32(code, 5u);
    if (mem && mem->busWrite32) {
        mem->busWrite32(addr, val, mem->busCtx);
    } else {
        u8 *p = MsResolveWrite(mem, addr);
        if (p) {
            p[0] = (u8)(val & 0xFFu);
            p[1] = (u8)((val >> 8) & 0xFFu);
            p[2] = (u8)((val >> 16) & 0xFFu);
            p[3] = (u8)((val >> 24) & 0xFFu);
        }
    }
    *ioPc += 9u;
    return 1u;
}

/* 0x0802ADF2: op 0x27 WriteGsU8 */
u32 RomMsOp27_WriteGsU8(const u8 *code, u8 *gameState, u32 *ioPc)
{
    if (gameState) {
        u8 off = RomMapScriptReadU8(code, 1u);
        u8 val = RomMapScriptReadU8(code, 2u);
        gameState[off] = val;
    }
    *ioPc += 3u;
    return 1u;
}

/* 0x0802AE0E: op 0x28 WriteProgressU8 */
u32 RomMsOp28_WriteProgressU8(const u8 *code, u8 *progress, u32 *ioPc)
{
    if (progress) {
        u8 off = RomMapScriptReadU8(code, 1u);
        u8 val = RomMapScriptReadU8(code, 2u);
        progress[off] = val;
    }
    *ioPc += 3u;
    return 1u;
}

/* 0x0802AEA2: op 0x36 SetSecondaryScript (vm+0x10) */
u32 RomMsOp36_SetSecondaryScript(const u8 *code,
                                 struct RomMapScriptVmRam *vm,
                                 u32 *ioPc)
{
    u8 mode = RomMapScriptReadU8(code, 1u);
    if (mode == 1u) {
        MsVmWriteU32(vm, 0x10u, 0u);
        *ioPc += 2u;
    } else {
        MsVmWriteU32(vm, 0x10u, RomMapScriptReadU32(code, 2u));
        *ioPc += 6u;
    }
    return 1u;
}

/* 0x0802519C (BM 0x080251A0): SetEventFlagLogged1200 (pure EWRAM leaf) */
void RomGbaSetEventFlagLogged1200(u8 *ewram, u32 flagsBaseAddr, u32 flag)
{
    u32 diff;
    u32 bucket;
    u32 logBase;
    u32 cntAddr;
    u32 cnt;

    if (!ewram) {
        return;
    }
    RomGbaEventFlagSet(ewram, flagsBaseAddr, flag);
    RomGbaEventFlagSet(ewram, flagsBaseAddr, (flag - 0x1200u) + 0x1400u);

    diff = flag - 0x1200u;
    bucket = (diff >> 6) << 6;
    logBase = 0x020017A0u + bucket;
    cntAddr = 0x02001500u + (bucket >> 4);
    if (ew_ok(cntAddr, 4u, 4u)) {
        cnt = ew_r32(ewram, cntAddr);
        if (ew_ok(logBase + cnt, 1u, 1u)) {
            ew_w8(ewram, logBase + cnt, (u8)(diff & 0x3Fu));
        }
        ew_w32(ewram, cntAddr, cnt + 1u);
    }
}

/* 0x0802AA24 (BM +4): op 0x08 JumpIfItemCountInRange [CALLS UNHOOKED: sub_0802D4A8] */
u32 RomMsOp08_JumpIfItemCountInRange(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    u32 itemId = (u32)RomMapScriptReadU8(code, 1u);
    s32 cnt = (ext && ext->getItemCount) ? ext->getItemCount(itemId, ext->ctx) : 0;
    s32 lo = (s32)RomMapScriptReadU8(code, 2u);
    s32 hi = (s32)RomMapScriptReadU8(code, 3u);
    if (cnt >= lo && cnt <= hi) {
        *ioPc = RomMapScriptReadU32(code, 4u);
    } else {
        *ioPc += 8u;
    }
    return 1u;
}

/* 0x0802AA5A (BM +4): op 0x09 JumpIfChipPackCountInRange [CALLS UNHOOKED: ChipPackCount/ById 0x08019214/0x0801922C] */
u32 RomMsOp09_JumpIfChipPackCountInRange(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    u32 chipCode = (u32)RomMapScriptReadU8(code, 3u);
    u32 chipId = (u32)RomMapScriptReadU16(code, 1u);
    s32 cnt = 0;
    s32 lo;
    s32 hi;
    if (chipCode == 0xFFu) {
        if (ext && ext->chipPackCountById) {
            cnt = ext->chipPackCountById(chipId, ext->ctx);
        }
    } else {
        if (ext && ext->chipPackCount) {
            cnt = ext->chipPackCount(chipId, chipCode, ext->ctx);
        }
    }
    lo = (s32)RomMapScriptReadU8(code, 4u);
    hi = (s32)RomMapScriptReadU8(code, 5u);
    if (cnt >= lo && cnt <= hi) {
        *ioPc = RomMapScriptReadU32(code, 6u);
    } else {
        *ioPc += 10u;
    }
    return 1u;
}

/* 0x0802C612 (BM +4): op 0x0A JumpIfGs10Eq (pure leaf; [gs + 0x10] == imm8) */
u32 RomMsOp0A_JumpIfGs10Eq(const u8 *code, u8 gsVal10, u32 *ioPc)
{
    u8 imm = RomMapScriptReadU8(code, 1u);
    if (gsVal10 == imm) {
        *ioPc = RomMapScriptReadU32(code, 2u);
    } else {
        *ioPc += 6u;
    }
    return 1u;
}

/* 0x0802C636 (BM +4): op 0x0B JumpIfGs10Ne (pure leaf; [gs + 0x10] != imm8) */
u32 RomMsOp0B_JumpIfGs10Ne(const u8 *code, u8 gsVal10, u32 *ioPc)
{
    u8 imm = RomMapScriptReadU8(code, 1u);
    if (gsVal10 != imm) {
        *ioPc = RomMapScriptReadU32(code, 2u);
    } else {
        *ioPc += 6u;
    }
    return 1u;
}

/* 0x0802AAAA (BM +4): op 0x0C JumpIfMapColEq [CALLS UNHOOKED: sub_080276F2] */
u32 RomMsOp0C_JumpIfMapColEq(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    u32 r1 = 0u;
    u32 r0 = (ext && ext->queryMapCol) ? ext->queryMapCol(&r1, ext->ctx) : 0u;
    u32 val = (r0 != 0u) ? r0 : r1;
    u32 imm = (u32)RomMapScriptReadU8(code, 1u);
    if (val == imm) {
        *ioPc = RomMapScriptReadU32(code, 2u);
    } else {
        *ioPc += 6u;
    }
    return 1u;
}

/* 0x0802AADA (BM +4): op 0x0D JumpIfMapColNe [CALLS UNHOOKED: sub_080276F2] */
u32 RomMsOp0D_JumpIfMapColNe(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    u32 r1 = 0u;
    u32 r0 = (ext && ext->queryMapCol) ? ext->queryMapCol(&r1, ext->ctx) : 0u;
    u32 val = (r0 != 0u) ? r0 : r1;
    u32 imm = (u32)RomMapScriptReadU8(code, 1u);
    if (val != imm) {
        *ioPc = RomMapScriptReadU32(code, 2u);
    } else {
        *ioPc += 6u;
    }
    return 1u;
}

/* 0x0802C65A (BM +4): op 0x10 JumpIfGs0AEq (pure leaf; [gs + 0x0A] == imm8) */
u32 RomMsOp10_JumpIfGs0AEq(const u8 *code, u8 gsVal0A, u32 *ioPc)
{
    u8 imm = RomMapScriptReadU8(code, 1u);
    if (gsVal0A == imm) {
        *ioPc = RomMapScriptReadU32(code, 2u);
    } else {
        *ioPc += 6u;
    }
    return 1u;
}

/* 0x0802C67E (BM +4): op 0x11 JumpIfProgress0ANe (pure leaf; [progress + 0x0A] != imm8) */
u32 RomMsOp11_JumpIfProgress0ANe(const u8 *code, u8 progVal0A, u32 *ioPc)
{
    u8 imm = RomMapScriptReadU8(code, 1u);
    if (progVal0A != imm) {
        *ioPc = RomMapScriptReadU32(code, 2u);
    } else {
        *ioPc += 6u;
    }
    return 1u;
}

/* 0x0802AC1A (BM +4): op 0x17 JumpIfFadeNotBusy [CALLS UNHOOKED: ScreenFadeIsBusy 0x08005B7C] */
u32 RomMsOp17_JumpIfFadeNotBusy(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    u32 target = RomMapScriptReadU32(code, 1u);
    u32 busy = (ext && ext->screenFadeIsBusy) ? ext->screenFadeIsBusy(ext->ctx) : 0u;
    if (busy == 0u) {
        *ioPc = target;
    } else {
        *ioPc += 5u;
    }
    return 1u;
}

/* 0x0802AC34 (BM +4): op 0x18 JumpIfScreenEffectActive [CALLS UNHOOKED: ScreenEffect_IsActive 0x0800266C] */
u32 RomMsOp18_JumpIfScreenEffectActive(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    u32 target = RomMapScriptReadU32(code, 1u);
    u32 active = (ext && ext->screenEffectIsActive) ? ext->screenEffectIsActive(ext->ctx) : 0u;
    if (active != 0u) {
        *ioPc = target;
    } else {
        *ioPc += 5u;
    }
    return 1u;
}

/* 0x0802AC4E (BM +4): op 0x19 JumpIfCamWaitActive [CALLS UNHOOKED: sub_0802DA1C(1)] */
u32 RomMsOp19_JumpIfCamWaitActive(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    u32 target = RomMapScriptReadU32(code, 1u);
    u32 active = (ext && ext->camWaitCheck) ? ext->camWaitCheck(1u, ext->ctx) : 0u;
    if (active != 0u) {
        *ioPc = target;
    } else {
        *ioPc += 5u;
    }
    return 1u;
}

/* 0x0802AC6A (BM +4): op 0x1A StartScreenFade [CALLS UNHOOKED: ScreenFadeStart 0x08005AFC] */
u32 RomMsOp1A_StartScreenFade(const u8 *code, const struct RomMapScriptVmRam *vm, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    u8 regOff = RomMapScriptReadU8(code, 1u);
    u32 mode = 0u;
    u32 speed = 0u;
    if (regOff == 0xFFu) {
        mode = (u32)RomMapScriptReadU8(code, 2u);
        speed = (u32)RomMapScriptReadU8(code, 3u);
    } else if (vm && (u32)regOff + 1u < 0x34u) {
        mode = (u32)vm->raw[regOff];
        speed = (u32)vm->raw[regOff + 1u];
    }
    if (ext && ext->screenFadeStart) {
        ext->screenFadeStart(mode, speed, ext->ctx);
    }
    *ioPc += 4u;
    return 1u;
}

/* 0x0802AD74 (BM +4): op 0x22 CallNative [CALLS UNHOOKED: indirect bx r4] */
u32 RomMsOp22_CallNative(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    u32 arg0 = RomMapScriptReadU32(code, 5u);
    u32 fnAddr = RomMapScriptReadU32(code, 1u);
    if (ext && ext->callNative) {
        ext->callNative(fnAddr, arg0, ext->ctx);
    }
    *ioPc += 9u;
    return 1u;
}

/* 0x0802AD8E (BM +4): op 0x23 StartCutscene [CALLS UNHOOKED: BN4_START_CUTSCENE 0x0802BD10] */
u32 RomMsOp23_StartCutscene(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    u32 arg1 = RomMapScriptReadU32(code, 5u);
    u32 scriptAddr = RomMapScriptReadU32(code, 1u);
    if (ext && ext->startCutscene) {
        ext->startCutscene(scriptAddr, arg1, ext->ctx);
    }
    *ioPc += 9u;
    return 1u;
}

/* 0x0802AE2A (BM +4): op 0x29 TileAnimStart [CALLS UNHOOKED: TileAnim_Start 0x08002048] */
u32 RomMsOp29_TileAnimStart(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    u32 arg0 = RomMapScriptReadU32(code, 1u);
    if (ext && ext->tileAnimStart) {
        ext->tileAnimStart(arg0, ext->ctx);
    }
    *ioPc += 5u;
    return 1u;
}

/* 0x0802AE3E (BM +4): op 0x2A TileAnimStartList [CALLS UNHOOKED: TileAnim_StartList 0x08002500] */
u32 RomMsOp2A_TileAnimStartList(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    u32 arg0 = RomMapScriptReadU32(code, 1u);
    if (ext && ext->tileAnimStartList) {
        ext->tileAnimStartList(arg0, ext->ctx);
    }
    *ioPc += 5u;
    return 1u;
}

/* 0x0802AE52 (BM +4): op 0x2B TileAnimStop [CALLS UNHOOKED: TileAnim_Stop 0x08002098] */
u32 RomMsOp2B_TileAnimStop(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    u32 slot = (u32)RomMapScriptReadU8(code, 1u);
    if (ext && ext->tileAnimStop) {
        if (slot == 0xFFu) {
            u32 i;
            for (i = 0u; i < 0x12u; i++) {
                ext->tileAnimStop(i, ext->ctx);
            }
        } else {
            ext->tileAnimStop(slot, ext->ctx);
        }
    }
    *ioPc += 2u;
    return 1u;
}

/* 0x0802CD02 (BM +4): op 0x2C PlaySfx [CALLS UNHOOKED: PlaySoundEffect 0x08000560] */
u32 RomMsOp2C_PlaySfx(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    u32 sfxId = (u32)RomMapScriptReadU16(code, 1u);
    if (ext && ext->playSfx) {
        ext->playSfx(sfxId, ext->ctx);
    }
    *ioPc += 3u;
    return 1u;
}

/* 0x0802CD16 (BM +4): op 0x2D PlayMusic [CALLS UNHOOKED: BN4_PLAY_MUSIC 0x08000568 / sub_0802BCCC+0802BD00] */
u32 RomMsOp2D_PlayMusic(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    s16 song = RomMapScriptReadS16(code, 1u);
    if (song < 0) {
        if (ext && ext->restoreAreaMusic) {
            ext->restoreAreaMusic(ext->ctx);
        }
    } else {
        if (ext && ext->playMusic) {
            ext->playMusic((u32)(u16)song, ext->ctx);
        }
    }
    *ioPc += 3u;
    return 1u;
}

/* 0x0802CD38 (BM +4): op 0x2E PlayMusicFaded [CALLS UNHOOKED: sub_080005F2] */
u32 RomMsOp2E_PlayMusicFaded(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    u32 songId = (u32)RomMapScriptReadU16(code, 1u);
    u32 a1 = (u32)RomMapScriptReadU8(code, 3u);
    u32 a2 = (u32)RomMapScriptReadU8(code, 4u);
    if (ext && ext->playMusicFaded) {
        ext->playMusicFaded(songId, a1, a2, ext->ctx);
    }
    *ioPc += 5u;
    return 1u;
}

/* 0x0802CD5C (BM +4): op 0x2F MusicFadeOut [CALLS UNHOOKED: SoundQueue_MPlayFadeOut 0x080005DA] */
u32 RomMsOp2F_MusicFadeOut(const u8 *code, u8 *gameState, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    u32 player = (u32)RomMapScriptReadU8(code, 1u);
    u32 speed = (u32)RomMapScriptReadU8(code, 2u);
    if (ext && ext->musicFadeOut) {
        ext->musicFadeOut(speed, player, ext->ctx);
    }
    if (gameState) {
        gameState[0x19] = 0xFFu;
    }
    *ioPc += 3u;
    return 1u;
}

/* 0x0802CD80 (BM +4): op 0x30 StopAllSound [CALLS UNHOOKED: SoundQueue_StopAllAndClearBgm 0x080006D4] */
u32 RomMsOp30_StopAllSound(const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    if (ext && ext->stopAllSound) {
        ext->stopAllSound(ext->ctx);
    }
    *ioPc += 1u;
    return 1u;
}

/* 0x0802CD8C (BM +4): op 0x31 ItemAddOrRemove [CALLS UNHOOKED: sub_0802D42C / sub_0802D488] */
u32 RomMsOp31_ItemAddOrRemove(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    u32 itemId = (u32)RomMapScriptReadU8(code, 2u);
    u32 qty = (u32)RomMapScriptReadU8(code, 3u);
    u32 mode = (u32)RomMapScriptReadU8(code, 1u);
    if (mode == 1u) {
        if (ext && ext->itemRemove) {
            ext->itemRemove(itemId, qty, ext->ctx);
        }
    } else {
        if (ext && ext->itemAdd) {
            ext->itemAdd(itemId, qty, ext->ctx);
        }
    }
    *ioPc += 4u;
    return 1u;
}

/* 0x0802AE80 (BM +4): op 0x32 MapHelper297AC [CALLS UNHOOKED: sub_080297AC] */
u32 RomMsOp32_MapHelper297AC(const u8 *code, const struct RomMapScriptVmRam *vm, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    u8 regOff = RomMapScriptReadU8(code, 1u);
    u32 arg0 = 0u;
    if (regOff == 0xFFu) {
        arg0 = (u32)RomMapScriptReadU8(code, 2u);
    } else if (vm && (u32)regOff < 0x34u) {
        arg0 = (u32)vm->raw[regOff];
    }
    if (ext && ext->mapHelper297AC) {
        ext->mapHelper297AC(arg0, ext->ctx);
    }
    *ioPc += 3u;
    return 1u;
}

/* 0x0802CE6E (BM +4): op 0x33 SwapOpponentProgress (pure leaf; dat_0802C2DD RS / 0x0802C2E1 BM) */
u32 RomMsOp33_SwapOpponentProgress(const u8 *code, const struct RomMapScriptMemView *mem, u32 *ioPc)
{
    u8 mode = RomMapScriptReadU8(code, 1u);
    if (mem && mem->gameState && mem->progress) {
        if (mode == 0u) {
            u32 tblAddr = (mem->isBlueMoon != 0u) ? 0x0802C2E1u : 0x0802C2DDu;
            u32 idx = (u32)mem->progress[0x0A] << 1;
            const u8 *p = MsResolveRead(mem, tblAddr + idx);
            mem->progress[0x0E] = mem->gameState[0x06];
            mem->progress[0x0F] = mem->gameState[0x07];
            mem->gameState[0x06] = p ? p[0] : 0u;
            mem->gameState[0x07] = p ? p[1] : 0u;
        } else {
            mem->gameState[0x06] = mem->progress[0x0E];
            mem->gameState[0x07] = mem->progress[0x0F];
        }
    }
    *ioPc += 2u;
    return 1u;
}

/* 0x0802CEB0 (BM +4): op 0x34 ScreenEffectStart [CALLS UNHOOKED: ScreenEffect_Start 0x08002614] */
u32 RomMsOp34_ScreenEffectStart(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    u32 r0 = RomMapScriptReadU32(code, 1u);
    u32 r1 = RomMapScriptReadU32(code, 5u);
    u32 r2 = RomMapScriptReadU32(code, 9u);
    if (ext && ext->screenEffectStart) {
        ext->screenEffectStart(r0, r1, r2, ext->ctx);
    }
    *ioPc += 0x0Du;
    return 1u;
}

/* 0x0802CED4 (BM +4): op 0x35 ScreenEffectStop [CALLS UNHOOKED: ScreenEffect_Stop 0x08002630] */
u32 RomMsOp35_ScreenEffectStop(const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    if (ext && ext->screenEffectStop) {
        ext->screenEffectStop(ext->ctx);
    }
    *ioPc += 1u;
    return 1u;
}

/* 0x0802CF40 (BM +4): op 0x37 OverlayTaskStart [CALLS UNHOOKED: OverlayTask_Start 0x08003808] */
u32 RomMsOp37_OverlayTaskStart(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    u32 taskId = (u32)RomMapScriptReadU8(code, 1u);
    if (ext && ext->overlayTaskStart) {
        ext->overlayTaskStart(taskId, ext->ctx);
    }
    *ioPc += 2u;
    return 1u;
}

/* 0x0802CF54 (BM +4): op 0x38 OverlayTaskStop [CALLS UNHOOKED: OverlayTask_Stop 0x08003834] */
u32 RomMsOp38_OverlayTaskStop(const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    if (ext && ext->overlayTaskStop) {
        ext->overlayTaskStop(ext->ctx);
    }
    *ioPc += 1u;
    return 1u;
}

/* 0x0802CF60 (BM +4): op 0x39 Call0800F59C [CALLS UNHOOKED: sub_0800F59C] */
u32 RomMsOp39_Call0800F59C(const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    if (ext && ext->call0800F59C) {
        ext->call0800F59C(ext->ctx);
    }
    *ioPc += 1u;
    return 1u;
}

/* 0x0802CF6C (BM +4): op 0x3A Call08035130And2D4C4 [CALLS UNHOOKED: sub_08035130, sub_0802D4C4] */
u32 RomMsOp3A_Call08035130And2D4C4(const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    if (ext && ext->call08035130And2D4C4) {
        ext->call08035130And2D4C4(ext->ctx);
    }
    *ioPc += 1u;
    return 1u;
}

/* 0x0802CF7C (BM +4): op 0x3B Call0800D67E [CALLS UNHOOKED: sub_0800D67E(0)] */
u32 RomMsOp3B_Call0800D67E(const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    if (ext && ext->call0800D67E) {
        ext->call0800D67E(0u, ext->ctx);
    }
    *ioPc += 1u;
    return 1u;
}

/* 0x0802CF8A (BM +4): op 0x3C Call08036CC0And0F59C [CALLS UNHOOKED: sub_08036CC0, sub_0800F59C] */
u32 RomMsOp3C_Call08036CC0And0F59C(const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    if (ext && ext->call08036CC0And0F59C) {
        ext->call08036CC0And0F59C(ext->ctx);
    }
    *ioPc += 1u;
    return 1u;
}

/* 0x0802AEC6 (BM +4): op 0x3D ObjectSpawnOrDelete [CALLS UNHOOKED: Object_SpawnList 0x080034E4 / Object_DeleteKindsByMask 0x08003516] */
u32 RomMsOp3D_ObjectSpawnOrDelete(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    u8 mode = RomMapScriptReadU8(code, 1u);
    if (mode == 1u) {
        u32 mask = (u32)RomMapScriptReadU8(code, 2u);
        if (ext && ext->objectDeleteKindsByMask) {
            ext->objectDeleteKindsByMask(mask, ext->ctx);
        }
        *ioPc += 3u;
    } else {
        u32 listAddr = RomMapScriptReadU32(code, 2u);
        if (ext && ext->objectSpawnList) {
            ext->objectSpawnList(listAddr, ext->ctx);
        }
        *ioPc += 6u;
    }
    return 1u;
}

/* 0x0802CFBA (BM +4): op 0x3E SetFlagLoggedRange (pure EWRAM leaf; do-while count <= 0 runs 1 iter) */
u32 RomMsOp3E_SetFlagLoggedRange(const u8 *code, const struct RomMapScriptMemView *mem, u32 *ioPc)
{
    u32 cur = (u32)RomMapScriptReadU16(code, 1u);
    s32 count = (s32)RomMapScriptReadU8(code, 3u);
    u32 flagsBase = (mem && mem->flagsBaseAddr != 0u) ? mem->flagsBaseAddr : 0x02000180u;
    do {
        if (mem && mem->ext && mem->ext->setFlagLogged1200) {
            mem->ext->setFlagLogged1200(cur, mem->ext->ctx);
        } else if (mem && mem->ewram) {
            RomGbaSetEventFlagLogged1200(mem->ewram, flagsBase, cur);
        }
        cur++;
        count--;
    } while (count > 0);
    *ioPc += 4u;
    return 1u;
}

/* 0x0802CFDE (BM +4): op 0x3F WriteChipKey [CALLS UNHOOKED: WriteChipKey 0x080063B4] */
u32 RomMsOp3F_WriteChipKey(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc)
{
    u32 key = (u32)RomMapScriptReadU16(code, 1u);
    if (ext && ext->writeChipKey) {
        ext->writeChipKey(key, ext->ctx);
    }
    *ioPc += 3u;
    return 1u;
}

/* Thin dispatcher loop matching 0x0802AEF6 / 0x0802AF2A / 0x0802AF4E.
 * Returns number of traced opcodes executed; sets *outUnhandledOp (0xFF if clean End). */
u32 RomMapScriptRunAt(struct RomMapScriptVmRam *vm,
                      const struct RomMapScriptMemView *mem,
                      u32 startAddr,
                      u32 maxSteps,
                      u8 *outUnhandledOp)
{
    u32 pc = startAddr;
    u32 steps = 0u;

    if (outUnhandledOp) {
        *outUnhandledOp = 0xFFu;
    }
    if (!vm || !mem || startAddr == 0u) {
        return 0u;
    }

    while (steps < maxSteps) {
        const u8 *code = MsResolveRead(mem, pc);
        u8 op;
        u32 cont;

        if (!code) {
            break;
        }
        op = code[0];
        steps++;

        switch (op) {
        case 0x00u: cont = RomMsOp00_End(&pc); break;
        case 0x01u: cont = RomMsOp01_Jump(code, &pc); break;
        case 0x02u: cont = RomMsOp02_JumpIfProgressInRange(code, mem->gameState ? mem->gameState[0x06] : 0u, &pc); break;
        case 0x03u: cont = RomMsOp03_JumpIfFlagSet(code, vm, mem->eventFlags, &pc); break;
        case 0x04u: cont = RomMsOp04_JumpIfFlagRangeAllSet(code, mem->eventFlags, &pc); break;
        case 0x05u: cont = RomMsOp05_JumpIfFlagClear(code, vm, mem->eventFlags, &pc); break;
        case 0x06u: cont = RomMsOp06_JumpIfFlagRangeNotAllSet(code, mem->eventFlags, &pc); break;
        case 0x07u: cont = RomMsOp07_JumpIfMemEq(code, mem, &pc); break;
        case 0x08u:
            if (!mem->ext || !mem->ext->getItemCount) { goto unhandled; }
            cont = RomMsOp08_JumpIfItemCountInRange(code, mem->ext, &pc);
            break;
        case 0x09u:
            if (!mem->ext || ((RomMapScriptReadU8(code, 3u) == 0xFFu) ? !mem->ext->chipPackCountById : !mem->ext->chipPackCount)) { goto unhandled; }
            cont = RomMsOp09_JumpIfChipPackCountInRange(code, mem->ext, &pc);
            break;
        case 0x0Au: cont = RomMsOp0A_JumpIfGs10Eq(code, mem->gameState ? mem->gameState[0x10] : 0u, &pc); break;
        case 0x0Bu: cont = RomMsOp0B_JumpIfGs10Ne(code, mem->gameState ? mem->gameState[0x10] : 0u, &pc); break;
        case 0x0Cu:
            if (!mem->ext || !mem->ext->queryMapCol) { goto unhandled; }
            cont = RomMsOp0C_JumpIfMapColEq(code, mem->ext, &pc);
            break;
        case 0x0Du:
            if (!mem->ext || !mem->ext->queryMapCol) { goto unhandled; }
            cont = RomMsOp0D_JumpIfMapColNe(code, mem->ext, &pc);
            break;
        case 0x0Eu: cont = RomMsOp0E_JumpIfBattleResultEq(code, mem->gameState ? mem->gameState[0x0E] : 0u, &pc); break;
        case 0x0Fu: cont = RomMsOp0F_JumpIfBattleResultNe(code, mem->gameState ? mem->gameState[0x0E] : 0u, &pc); break;
        case 0x10u: cont = RomMsOp10_JumpIfGs0AEq(code, mem->gameState ? mem->gameState[0x0A] : 0u, &pc); break;
        case 0x11u: cont = RomMsOp11_JumpIfProgress0ANe(code, mem->progress ? mem->progress[0x0A] : 0u, &pc); break;
        case 0x12u: cont = RomMsOp12_JumpIfPlayerZEq(code, mem->playerZ, &pc); break;
        case 0x13u: cont = RomMsOp13_JumpIfPlayerZNe(code, mem->playerZ, &pc); break;
        case 0x14u: {
            u32 w58 = 0u;
            if (mem->gameState) {
                w58 = ((u32)mem->gameState[0x58]) | ((u32)mem->gameState[0x59] << 8) |
                      ((u32)mem->gameState[0x5A] << 16) | ((u32)mem->gameState[0x5B] << 24);
            }
            cont = RomMsOp14_JumpIfGs58Eq(code, w58, &pc);
            break;
        }
        case 0x15u: {
            u32 w58 = 0u;
            if (mem->gameState) {
                w58 = ((u32)mem->gameState[0x58]) | ((u32)mem->gameState[0x59] << 8) |
                      ((u32)mem->gameState[0x5A] << 16) | ((u32)mem->gameState[0x5B] << 24);
            }
            cont = RomMsOp15_JumpIfGs58Ne(code, w58, &pc);
            break;
        }
        case 0x16u: cont = RomMsOp16_JumpIfPlaythroughInRange(code, mem->progress ? mem->progress[0x0D] : 0u, &pc); break;
        case 0x17u:
            if (!mem->ext || !mem->ext->screenFadeIsBusy) { goto unhandled; }
            cont = RomMsOp17_JumpIfFadeNotBusy(code, mem->ext, &pc);
            break;
        case 0x18u:
            if (!mem->ext || !mem->ext->screenEffectIsActive) { goto unhandled; }
            cont = RomMsOp18_JumpIfScreenEffectActive(code, mem->ext, &pc);
            break;
        case 0x19u:
            if (!mem->ext || !mem->ext->camWaitCheck) { goto unhandled; }
            cont = RomMsOp19_JumpIfCamWaitActive(code, mem->ext, &pc);
            break;
        case 0x1Au:
            if (!mem->ext || !mem->ext->screenFadeStart) { goto unhandled; }
            cont = RomMsOp1A_StartScreenFade(code, vm, mem->ext, &pc);
            break;
        case 0x1Bu: cont = RomMsOp1B_SetGs12_13(code, mem->gameState, &pc); break;
        case 0x1Cu: cont = RomMsOp1C_SetFlag(code, vm, mem->eventFlags, &pc); break;
        case 0x1Du: cont = RomMsOp1D_ClearFlag(code, vm, mem->eventFlags, &pc); break;
        case 0x1Eu: cont = RomMsOp1E_SetFlagRange(code, mem->eventFlags, &pc); break;
        case 0x1Fu: cont = RomMsOp1F_ClearFlagRange(code, mem->eventFlags, &pc); break;
        case 0x20u: cont = RomMsOp20_SetFlagList(code, mem, &pc); break;
        case 0x21u: cont = RomMsOp21_ClearFlagList(code, mem, &pc); break;
        case 0x22u:
            if (!mem->ext || !mem->ext->callNative) { goto unhandled; }
            cont = RomMsOp22_CallNative(code, mem->ext, &pc);
            break;
        case 0x23u:
            if (!mem->ext || !mem->ext->startCutscene) { goto unhandled; }
            cont = RomMsOp23_StartCutscene(code, mem->ext, &pc);
            break;
        case 0x24u: cont = RomMsOp24_WriteMemU8(code, mem, &pc); break;
        case 0x25u: cont = RomMsOp25_WriteMemU16(code, mem, &pc); break;
        case 0x26u: cont = RomMsOp26_WriteMemU32(code, mem, &pc); break;
        case 0x27u: cont = RomMsOp27_WriteGsU8(code, mem->gameState, &pc); break;
        case 0x28u: cont = RomMsOp28_WriteProgressU8(code, mem->progress, &pc); break;
        case 0x29u:
            if (!mem->ext || !mem->ext->tileAnimStart) { goto unhandled; }
            cont = RomMsOp29_TileAnimStart(code, mem->ext, &pc);
            break;
        case 0x2Au:
            if (!mem->ext || !mem->ext->tileAnimStartList) { goto unhandled; }
            cont = RomMsOp2A_TileAnimStartList(code, mem->ext, &pc);
            break;
        case 0x2Bu:
            if (!mem->ext || !mem->ext->tileAnimStop) { goto unhandled; }
            cont = RomMsOp2B_TileAnimStop(code, mem->ext, &pc);
            break;
        case 0x2Cu:
            if (!mem->ext || !mem->ext->playSfx) { goto unhandled; }
            cont = RomMsOp2C_PlaySfx(code, mem->ext, &pc);
            break;
        case 0x2Du:
            if (!mem->ext || ((RomMapScriptReadS16(code, 1u) < 0) ? !mem->ext->restoreAreaMusic : !mem->ext->playMusic)) { goto unhandled; }
            cont = RomMsOp2D_PlayMusic(code, mem->ext, &pc);
            break;
        case 0x2Eu:
            if (!mem->ext || !mem->ext->playMusicFaded) { goto unhandled; }
            cont = RomMsOp2E_PlayMusicFaded(code, mem->ext, &pc);
            break;
        case 0x2Fu:
            if (!mem->ext || !mem->ext->musicFadeOut) { goto unhandled; }
            cont = RomMsOp2F_MusicFadeOut(code, mem->gameState, mem->ext, &pc);
            break;
        case 0x30u:
            if (!mem->ext || !mem->ext->stopAllSound) { goto unhandled; }
            cont = RomMsOp30_StopAllSound(mem->ext, &pc);
            break;
        case 0x31u:
            if (!mem->ext || ((RomMapScriptReadU8(code, 1u) == 1u) ? !mem->ext->itemRemove : !mem->ext->itemAdd)) { goto unhandled; }
            cont = RomMsOp31_ItemAddOrRemove(code, mem->ext, &pc);
            break;
        case 0x32u:
            if (!mem->ext || !mem->ext->mapHelper297AC) { goto unhandled; }
            cont = RomMsOp32_MapHelper297AC(code, vm, mem->ext, &pc);
            break;
        case 0x33u: cont = RomMsOp33_SwapOpponentProgress(code, mem, &pc); break;
        case 0x34u:
            if (!mem->ext || !mem->ext->screenEffectStart) { goto unhandled; }
            cont = RomMsOp34_ScreenEffectStart(code, mem->ext, &pc);
            break;
        case 0x35u:
            if (!mem->ext || !mem->ext->screenEffectStop) { goto unhandled; }
            cont = RomMsOp35_ScreenEffectStop(mem->ext, &pc);
            break;
        case 0x36u: cont = RomMsOp36_SetSecondaryScript(code, vm, &pc); break;
        case 0x37u:
            if (!mem->ext || !mem->ext->overlayTaskStart) { goto unhandled; }
            cont = RomMsOp37_OverlayTaskStart(code, mem->ext, &pc);
            break;
        case 0x38u:
            if (!mem->ext || !mem->ext->overlayTaskStop) { goto unhandled; }
            cont = RomMsOp38_OverlayTaskStop(mem->ext, &pc);
            break;
        case 0x39u:
            if (!mem->ext || !mem->ext->call0800F59C) { goto unhandled; }
            cont = RomMsOp39_Call0800F59C(mem->ext, &pc);
            break;
        case 0x3Au:
            if (!mem->ext || !mem->ext->call08035130And2D4C4) { goto unhandled; }
            cont = RomMsOp3A_Call08035130And2D4C4(mem->ext, &pc);
            break;
        case 0x3Bu:
            if (!mem->ext || !mem->ext->call0800D67E) { goto unhandled; }
            cont = RomMsOp3B_Call0800D67E(mem->ext, &pc);
            break;
        case 0x3Cu:
            if (!mem->ext || !mem->ext->call08036CC0And0F59C) { goto unhandled; }
            cont = RomMsOp3C_Call08036CC0And0F59C(mem->ext, &pc);
            break;
        case 0x3Du:
            if (!mem->ext || ((RomMapScriptReadU8(code, 1u) == 1u) ? !mem->ext->objectDeleteKindsByMask : !mem->ext->objectSpawnList)) { goto unhandled; }
            cont = RomMsOp3D_ObjectSpawnOrDelete(code, mem->ext, &pc);
            break;
        case 0x3Eu:
            if (!mem->ewram && (!mem->ext || !mem->ext->setFlagLogged1200)) { goto unhandled; }
            cont = RomMsOp3E_SetFlagLoggedRange(code, mem, &pc);
            break;
        case 0x3Fu:
            if (!mem->ext || !mem->ext->writeChipKey) { goto unhandled; }
            cont = RomMsOp3F_WriteChipKey(code, mem->ext, &pc);
            break;
        default:
        unhandled:
            if (outUnhandledOp) {
                *outUnhandledOp = op;
            }
            return steps;
        }

        if (cont == 0u) {
            break;
        }
    }
    return steps;
}

/* 0x0802AEF6: zero 0x34B VM RAM, store initAddr (+8) & contAddr (+0xC), run init */
u32 RomMapScriptInitAndRun(struct RomMapScriptVmRam *vm,
                           const struct RomMapScriptMemView *mem,
                           u32 initAddr,
                           u32 contAddr,
                           u32 maxSteps,
                           u8 *outUnhandledOp)
{
    u32 i;
    if (!vm) {
        return 0u;
    }
    for (i = 0u; i < 0x34u; i++) {
        vm->raw[i] = 0u;
    }
    MsVmWriteU32(vm, 0x08u, initAddr);
    MsVmWriteU32(vm, 0x0Cu, contAddr);
    return RomMapScriptRunAt(vm, mem, initAddr, maxSteps, outUnhandledOp);
}

/* 0x0802AF2A: run continuous script at [vm + 0x0C] */
u32 RomMapScriptRunContinuous(struct RomMapScriptVmRam *vm,
                              const struct RomMapScriptMemView *mem,
                              u32 maxSteps,
                              u8 *outUnhandledOp)
{
    if (!vm) {
        return 0u;
    }
    return RomMapScriptRunAt(vm, mem, MsVmReadU32(vm, 0x0Cu), maxSteps, outUnhandledOp);
}

/* 0x0802AF4E: run secondary script at [vm + 0x10] if nonzero */
u32 RomMapScriptRunSecondary(struct RomMapScriptVmRam *vm,
                             const struct RomMapScriptMemView *mem,
                             u32 maxSteps,
                             u8 *outUnhandledOp)
{
    u32 addr;
    if (!vm) {
        return 0u;
    }
    addr = MsVmReadU32(vm, 0x10u);
    if (addr == 0u) {
        if (outUnhandledOp) {
            *outUnhandledOp = 0xFFu;
        }
        return 0u;
    }
    return RomMapScriptRunAt(vm, mem, addr, maxSteps, outUnhandledOp);
}

/* =========================================================================
 * cprep48: EWRAM-direct forms of map-script ops 04/06/1E/1F/20/21
 *   - Handles count == 0 (do-while 1 pass), ids >= 0x1F00, and arbitrary
 *     flagsBaseAddr in EWRAM. Old RomMsOp* forms above are kept unchanged.
 * ========================================================================= */

/* RS 0x0802A942, BM 0x0802A946: op 0x04 JumpIfFlagRangeAllSet (EWRAM) */
u32 RomGbaMsOp04_JumpIfFlagRangeAllSet(const u8 *code,
                                       const u8 *ewram,
                                       u32 flagsBaseAddr,
                                       u32 *ioPc)
{
    u8 count = RomMapScriptReadU8(code, 1u);
    u16 first = RomMapScriptReadU16(code, 2u);
    if (RomGbaEventFlagTestRangeAll(ewram, flagsBaseAddr, (u32)first, (s32)count) != 0u) {
        *ioPc = RomMapScriptReadU32(code, 4u);
    } else {
        *ioPc += 8u;
    }
    return 1u;
}

/* RS 0x0802A99E, BM 0x0802A9A2: op 0x06 JumpIfFlagRangeNotAllSet (EWRAM) */
u32 RomGbaMsOp06_JumpIfFlagRangeNotAllSet(const u8 *code,
                                          const u8 *ewram,
                                          u32 flagsBaseAddr,
                                          u32 *ioPc)
{
    u8 count = RomMapScriptReadU8(code, 1u);
    u16 first = RomMapScriptReadU16(code, 2u);
    if (RomGbaEventFlagTestRangeAll(ewram, flagsBaseAddr, (u32)first, (s32)count) == 0u) {
        *ioPc = RomMapScriptReadU32(code, 4u);
    } else {
        *ioPc += 8u;
    }
    return 1u;
}

/* RS 0x0802ACF8, BM 0x0802ACFC: op 0x1E SetFlagRange (EWRAM) */
u32 RomGbaMsOp1E_SetFlagRange(const u8 *code,
                              u8 *ewram,
                              u32 flagsBaseAddr,
                              u32 *ioPc)
{
    u8 count = RomMapScriptReadU8(code, 1u);
    u16 first = RomMapScriptReadU16(code, 2u);
    RomGbaEventFlagSetRange(ewram, flagsBaseAddr, (u32)first, (s32)count);
    *ioPc += 4u;
    return 1u;
}

/* RS 0x0802AD16, BM 0x0802AD1A: op 0x1F ClearFlagRange (EWRAM) */
u32 RomGbaMsOp1F_ClearFlagRange(const u8 *code,
                                u8 *ewram,
                                u32 flagsBaseAddr,
                                u32 *ioPc)
{
    u8 count = RomMapScriptReadU8(code, 1u);
    u16 first = RomMapScriptReadU16(code, 2u);
    RomGbaEventFlagClearRange(ewram, flagsBaseAddr, (u32)first, (s32)count);
    *ioPc += 4u;
    return 1u;
}

static u32 ms_read_list_s16(const struct RomMapScriptMemView *mem,
                            const u8 *ewram,
                            u32 addr,
                            s16 *outVal)
{
    if (mem && mem->busRead16) {
        *outVal = (s16)mem->busRead16(addr & ~1u, mem->busCtx);
        return 1u;
    }
    if (mem) {
        const u8 *p = MsResolveRead(mem, addr & ~1u);
        if (!p) {
            return 0u;
        }
        *outVal = (s16)((u16)p[0] | ((u16)p[1] << 8));
        return 1u;
    }
    if (ewram && ew_ok(addr & ~1u, 2u, 2u)) {
        *outVal = (s16)ew_r16(ewram, addr & ~1u);
        return 1u;
    }
    return 0u;
}

/* RS 0x0802AD34, BM 0x0802AD38: op 0x20 SetFlagList (EWRAM) */
u32 RomGbaMsOp20_SetFlagList(const u8 *code,
                             u8 *ewram,
                             u32 flagsBaseAddr,
                             const struct RomMapScriptMemView *mem,
                             u32 *ioPc)
{
    u32 listAddr = RomMapScriptReadU32(code, 1u);
    u32 i;
    for (i = 0u; i < 0x4000u; i++) {
        s16 flag = -1;
        if (!ms_read_list_s16(mem, ewram, listAddr + (i << 1), &flag)) {
            break;
        }
        if (flag < 0) {
            break;
        }
        RomGbaEventFlagSet(ewram, flagsBaseAddr, (u32)(u16)flag);
    }
    *ioPc += 5u;
    return 1u;
}

/* RS 0x0802AD54, BM 0x0802AD58: op 0x21 ClearFlagList (EWRAM) */
u32 RomGbaMsOp21_ClearFlagList(const u8 *code,
                               u8 *ewram,
                               u32 flagsBaseAddr,
                               const struct RomMapScriptMemView *mem,
                               u32 *ioPc)
{
    u32 listAddr = RomMapScriptReadU32(code, 1u);
    u32 i;
    for (i = 0u; i < 0x4000u; i++) {
        s16 flag = -1;
        if (!ms_read_list_s16(mem, ewram, listAddr + (i << 1), &flag)) {
            break;
        }
        if (flag < 0) {
            break;
        }
        RomGbaEventFlagClear(ewram, flagsBaseAddr, (u32)(u16)flag);
    }
    *ioPc += 5u;
    return 1u;
}
