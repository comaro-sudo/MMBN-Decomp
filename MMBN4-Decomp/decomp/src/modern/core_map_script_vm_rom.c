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
 * Opcode table dat_0802A7D0 (0x00..0x3F):
 *   TRACED (28 pure/flag/RAM opcodes):
 *     0x00 0x0802A8D0 End (leaf)
 *     0x01 0x0802A8D4 Jump (leaf)
 *     0x02 0x0802A8E2 JumpIfProgressInRange (gs+6)
 *     0x03 0x0802A912 JumpIfFlagSet (TestEventFlag)
 *     0x04 0x0802A942 JumpIfFlagRangeAllSet (TestEventFlagRangeAll)
 *     0x05 0x0802A96E JumpIfFlagClear (TestEventFlag)
 *     0x06 0x0802A99E JumpIfFlagRangeNotAllSet (TestEventFlagRangeAll)
 *     0x07 0x0802A9CA JumpIfMemEq (u8/u16/u32 at GBA addr)
 *     0x0E 0x0802AB0A JumpIfBattleResultEq (gs+0x0E)
 *     0x0F 0x0802AB2E JumpIfBattleResultNe (gs+0x0E)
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
 *     0x36 0x0802AEA2 SetSecondaryScript (vm+0x10)
 *
 *   SKIPPED (36 opcodes calling external game subsystems):
 *     0x08 0x0802AA24 (calls item count 0x0802D4A8)
 *     0x09 0x0802AA5A (calls ChipPackCount/ById 0x08019214/2C)
 *     0x0A 0x0802C612, 0x0B 0x0802C636 (cutscene/sub-VM helpers)
 *     0x0C 0x0802AAAA, 0x0D 0x0802AADA (calls map collision 0x080276F2)
 *     0x10 0x0802C65A, 0x11 0x0802C67E (command_0x23 / text-flag helpers)
 *     0x17 0x0802AC1A (calls ScreenFadeIsBusy 0x08005B7C)
 *     0x18 0x0802AC34 (calls ScreenEffect_IsActive 0x0800266C)
 *     0x19 0x0802AC4E (calls map/camera wait 0x0802DA1C)
 *     0x1A 0x0802AC6A (calls ScreenFadeStart 0x08005AFC)
 *     0x22 0x0802AD74 (indirect native Thumb call `bx r4`)
 *     0x23 0x0802AD8E (calls BN4_START_CUTSCENE 0x0802BD10)
 *     0x29 0x0802AE2A, 0x2A 0x0802AE3E, 0x2B 0x0802AE52 (TileAnim start/stop)
 *     0x2C..0x31 0x0802CD02..0x0802CD8C (sound/music/fade/camera commands)
 *     0x32 0x0802AE80 (calls map helper 0x080297AC)
 *     0x33..0x35 0x0802CE6E..0x0802CED4 (shop/menu/teleport commands)
 *     0x37..0x3C 0x0802CF40..0x0802CF8A (world/overworld commands)
 *     0x3D 0x0802AEC6 (Object_SpawnList / Object_DeleteKindsByMask)
 *     0x3E 0x0802CFBA (battle/world command)
 *     0x3F 0x0802CFDE (ScriptCmd_WriteChipKey)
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
        case 0x0Eu: cont = RomMsOp0E_JumpIfBattleResultEq(code, mem->gameState ? mem->gameState[0x0E] : 0u, &pc); break;
        case 0x0Fu: cont = RomMsOp0F_JumpIfBattleResultNe(code, mem->gameState ? mem->gameState[0x0E] : 0u, &pc); break;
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
        case 0x1Bu: cont = RomMsOp1B_SetGs12_13(code, mem->gameState, &pc); break;
        case 0x1Cu: cont = RomMsOp1C_SetFlag(code, vm, mem->eventFlags, &pc); break;
        case 0x1Du: cont = RomMsOp1D_ClearFlag(code, vm, mem->eventFlags, &pc); break;
        case 0x1Eu: cont = RomMsOp1E_SetFlagRange(code, mem->eventFlags, &pc); break;
        case 0x1Fu: cont = RomMsOp1F_ClearFlagRange(code, mem->eventFlags, &pc); break;
        case 0x20u: cont = RomMsOp20_SetFlagList(code, mem, &pc); break;
        case 0x21u: cont = RomMsOp21_ClearFlagList(code, mem, &pc); break;
        case 0x24u: cont = RomMsOp24_WriteMemU8(code, mem, &pc); break;
        case 0x25u: cont = RomMsOp25_WriteMemU16(code, mem, &pc); break;
        case 0x26u: cont = RomMsOp26_WriteMemU32(code, mem, &pc); break;
        case 0x27u: cont = RomMsOp27_WriteGsU8(code, mem->gameState, &pc); break;
        case 0x28u: cont = RomMsOp28_WriteProgressU8(code, mem->progress, &pc); break;
        case 0x36u: cont = RomMsOp36_SetSecondaryScript(code, vm, &pc); break;
        default:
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
