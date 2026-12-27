#include "core_ewram_rom.h"

/*
 * core_npc_vm_rom.c
 *
 * ROM-traced NPC Script VM (sub_080A857C primary, sub_080A8598 secondary/async,
 * jump table dat_080A85D0: 76 entries 0x00..0x4B) from MMBN4 (RS/BM) code_06.s.
 *
 * Pure leaf helpers & dispatchers:
 *   - 0x080A857C: RomNpcRunPrimary (loops while npc[+0x19] == 0 on u32[+0x50])
 *   - 0x080A8598: RomNpcRunSecondary / NpcRunScript (loops while npc[+0x1F] == 0 on u32[+0x5C])
 *   - 0x080A85BC: RomNpcWaitTimerStep (pure leaf: --u16[+0x22], clear +0x1F when 0)
 *   - 0x080A8D5C: RomNpcInitScript (pure leaf: +0x50=pc, clear +0x19/+0x18/+0x1F/+0x5C)
 *   - 0x080A8D6C: RomNpcResumeScript (pure leaf: +0x19=0)
 *   - 0x080A8D74: RomNpcYieldScript (pure leaf: +0x19=1)
 *   - 0x080A8E08: RomNpcSaveActionForTalk (pure leaf)
 *   - 0x080A8E44: RomNpcCheckInteractHit (pure leaf)
 *   - 0x080A8E64: RomNpcReadU16 (pure leaf)
 *   - 0x080A8E6E: RomNpcReadU32 (pure leaf)
 *
 * Opcode table dat_080A85D0 (0x00..0x4B):
 *   TRACED (44 pure-RAM / flag / leaf opcodes):
 *     0x00 0x080A8700 End/Yield (+0x19=1)
 *     0x02 0x080A8708 Jump (u32[+1])
 *     0x04 0x080A8732 JumpIfFlagSet (TestEventFlag)
 *     0x05 0x080A8750 JumpIfFlagClear (TestEventFlag)
 *     0x06 0x080A876E SetFlag (SetEventFlag)
 *     0x07 0x080A8780 ClearFlag (ClearEventFlag)
 *     0x08 0x080A8792 Show (+0=3)
 *     0x09 0x080A879A HideFlagOnly (+0=1)
 *     0x0A 0x080A87A2 SetColRadius (+0xC=u8)
 *     0x0B 0x080A87AA SetColHeight (+0xD=u8)
 *     0x0C 0x080A87B2 SetColOffset (+0x11..+0x13=s8,s8,s8)
 *     0x0D 0x080A87C8 ClearFlag60Bit0
 *     0x0E 0x080A87D6 SetFlag60Bit0
 *     0x0F 0x080A87E2 SetPalette16 (+0x16=u8)
 *     0x10 0x080A87EC WaitState0 (+9=0, +0xA=0, +0x20=u8, yield)
 *     0x11 0x080A8802 MoveState8 (+4=u8, +5=u8, +9=8, +0xA=0, yield)
 *     0x12 0x080A881C ClearFlag60Bit1
 *     0x13 0x080A882A SetFlag60Bit1
 *     0x14 0x080A8836 SetPos (+0x24/+0x28/+0x2C = u16<<16)
 *     0x15 0x080A885A WalkState4 (+0xE=u8, +4=u8, +5=u8, +9=4, +0xA=0, yield)
 *     0x16 0x080A8878 SetFacing (+0x14=u8)
 *     0x18 0x080A88C0 SetTalkIdx (+0x1C=u8)
 *     0x19 0x080A88C8 SetInteractMode0 (+0x64=0)
 *     0x1A 0x080A88D0 SetInteractMode2 (+0x64=2)
 *     0x1B 0x080A88D8 SetInteractMode3 (+0x64=3)
 *     0x1C 0x080A88E0 SetMask68 (+0x68=u32)
 *     0x1D 0x080A88EE SetBit68 (+0x68 |= 0x80000000>>u8)
 *     0x1E 0x080A8902 ClearBit68 (+0x68 &= ~(0x80000000>>u8))
 *     0x1F 0x080A891A SetFlag60Bit2
 *     0x20 0x080A8926 ClearFlag60Bit2
 *     0x24 0x080A897C Nop (note: ROM does NOT advance pc! quirk preserved)
 *     0x25 0x080A8980 SetPropSprite (+0x3C=u8, +0x78=u8, clear +0x60 bit 0x80)
 *     0x26 0x080A8994 ToggleFlag60Bit3
 *     0x27 0x080A89A0 SetFlag60Bit4
 *     0x32 0x080A8AD8 SetAuxScript (+0x5C=u32)
 *     0x33 0x080A8AE6 AuxWait (+0xB=0, +0x22=u8, +0x1F=1)
 *     0x34 0x080A8AF8 StopAux (+0x5C=0, +0x22=0, pc=0)
 *     0x35 0x080A8B02 CallState10 (+0x7C=u32, +9=0x10, +0xA=0, zero +0x80..+0x8C, yield)
 *     0x36 0x080A8B30 Call (+0x8C=pc+5, pc=u32[+1])
 *     0x37 0x080A8B42 CallWalkState10
 *     0x38 0x080A8B82 CallEx (+0x8C=pc+8, +0x81..+0x83=b1..b3, pc=u32[+4])
 *     0x39 0x080A8BA8 WalkRel (+0xE=(+0x81+b1)&7, +4=+0x82, +5=+0x83, +9=4, yield)
 *     0x3A 0x080A8BD4 Return (pc = u32[+0x8C])
 *     0x3B 0x080A8BDA JumpIfStoryPhaseInRange (gs+6 in [lo, hi])
 *     0x3C 0x080A8BFC WriteCutsceneByte (cutsceneRam[b1]=b2)
 *     0x3D 0x080A8C0C JumpIfCutsceneByteEq (cutsceneRam[b1]==b2)
 *     0x3E 0x080A8C2A State14 (+9=0x14, +0xA=0, +0x80=b1, +0x84=b2, yield)
 *     0x3F 0x080A8C48 SwitchByProgress0C (u32[pc+1 + progress[+0xC]*4])
 *     0x40 0x080A8C60 ClearFlag60Bit0x200
 *     0x41 0x080A8C70 SetFlag60Bit0x200
 *     0x45 0x080A8CD4 State18 (+9=0x18, +0xA=0, +0x80=u16, yield)
 *     0x4B 0x080A8D42 JumpIfFacingNe (+0x14 != b1 -> u32[+2] else pc+6)
 *
 *   SKIPPED (24 opcodes: 2 NULL entries + 22 calling sprites/sound/MD/tournament/camera):
 *     0x01, 0x2C (NULL table entries)
 *     0x03 0x080A8714 (BN4_SPRITE_LOAD + ObjectKind2_Delete)
 *     0x17 0x080A8880 (SetCharSprite: scans ROM table BN4_NPC_CHAR_SPRITES)
 *     0x21..0x23 0x080A8934..0x080A8958 (SpriteObj flag/pause/resume)
 *     0x28 0x080A89AC (PlaySoundEffect)
 *     0x29 0x080A89BC (MapObj_SpawnMysteryData)
 *     0x2A..0x2B, 0x2D..0x31 0x080A8A56..0x080A8AC4 (sprite/effect/talk helpers)
 *     0x42..0x43 0x080A8C80..0x080A8C9C (calls TournamentGetRound 0x08043F4C)
 *     0x44 0x080A8CB8 (uses ROM literal _080A8ED0 for custom talk flag)
 *     0x46 0x080A8CF0 (SpriteObj_ClearModeBits / SetMode2Bits)
 *     0x47 0x080A8D0A (BN4_PLAY_MUSIC)
 *     0x48..0x49 0x080A8D1A..0x080A8D24 (SpriteObj flag/resume)
 *     0x4A 0x080A8D2E (BN4_CAMERA_SHAKE_SET)
 */

static u16 NpcRamReadU16(const struct RomNpcObjRam *npc, u32 off)
{
    return (u16)((u16)npc->raw[off] | ((u16)npc->raw[off + 1u] << 8));
}

static void NpcRamWriteU16(struct RomNpcObjRam *npc, u32 off, u16 val)
{
    npc->raw[off]      = (u8)(val & 0xFFu);
    npc->raw[off + 1u] = (u8)((val >> 8) & 0xFFu);
}

static u32 NpcRamReadU32(const struct RomNpcObjRam *npc, u32 off)
{
    return ((u32)npc->raw[off]) |
           ((u32)npc->raw[off + 1u] << 8) |
           ((u32)npc->raw[off + 2u] << 16) |
           ((u32)npc->raw[off + 3u] << 24);
}

static void NpcRamWriteU32(struct RomNpcObjRam *npc, u32 off, u32 val)
{
    npc->raw[off]      = (u8)(val & 0xFFu);
    npc->raw[off + 1u] = (u8)((val >> 8) & 0xFFu);
    npc->raw[off + 2u] = (u8)((val >> 16) & 0xFFu);
    npc->raw[off + 3u] = (u8)((val >> 24) & 0xFFu);
}

static const u8 *NpcResolveRom(const struct RomNpcVmMemView *mem, u32 gbaAddr)
{
    if (!mem || !mem->rom || gbaAddr < 0x08000000u) {
        return 0;
    }
    if ((gbaAddr - 0x08000000u) >= mem->romSize) {
        return 0;
    }
    return &mem->rom[gbaAddr - 0x08000000u];
}

/* 0x080A8E64: pure leaf unaligned LE u16 reader */
u16 RomNpcReadU16(const u8 *p)
{
    return p ? (u16)((u16)p[0] | ((u16)p[1] << 8)) : 0u;
}

/* 0x080A8E6E: pure leaf unaligned LE u32 reader */
u32 RomNpcReadU32(const u8 *p)
{
    if (!p) {
        return 0u;
    }
    return ((u32)p[0]) |
           ((u32)p[1] << 8) |
           ((u32)p[2] << 16) |
           ((u32)p[3] << 24);
}

/* 0x080A85BC: pure leaf secondary-script wait timer decrement */
void RomNpcWaitTimerStep(struct RomNpcObjRam *npc)
{
    u16 t;
    if (!npc) {
        return;
    }
    t = (u16)(NpcRamReadU16(npc, 0x22u) - 1u);
    NpcRamWriteU16(npc, 0x22u, t);
    if (t == 0u) {
        npc->raw[0x1F] = 0u;
    }
}

/* 0x080A8D5C: pure leaf init NPC primary script */
void RomNpcInitScript(struct RomNpcObjRam *npc, u32 scriptAddr)
{
    if (!npc) {
        return;
    }
    NpcRamWriteU32(npc, 0x50u, scriptAddr);
    npc->raw[0x19] = 0u;
    npc->raw[0x18] = 0u;
    npc->raw[0x1F] = 0u;
    NpcRamWriteU32(npc, 0x5Cu, 0u);
}

/* 0x080A8D6C: pure leaf resume NPC primary script */
void RomNpcResumeScript(struct RomNpcObjRam *npc)
{
    if (npc) {
        npc->raw[0x19] = 0u;
    }
}

/* 0x080A8D74: pure leaf yield/pause NPC primary script */
void RomNpcYieldScript(struct RomNpcObjRam *npc)
{
    if (npc) {
        npc->raw[0x19] = 1u;
    }
}

/* 0x080A8E08: pure leaf save action/substate before entering talk state 8 */
void RomNpcSaveActionForTalk(struct RomNpcObjRam *npc)
{
    if (!npc) {
        return;
    }
    npc->raw[0x1D] = npc->raw[0x09];
    npc->raw[0x1E] = npc->raw[0x0A];
    npc->raw[0x08] = 8u;
    npc->raw[0x09] = 0u;
    NpcRamWriteU16(npc, 0x0Au, 0u);
}

/* 0x080A8E44: pure leaf check interaction cylinder hit word (+0x58) */
u32 RomNpcCheckInteractHit(const struct RomNpcObjRam *npc)
{
    u32 mask;
    if (!npc) {
        return 0u;
    }
    mask = ((~NpcRamReadU32(npc, 0x4Cu)) & 0xFFFF0000u) | 1u;
    return ((NpcRamReadU32(npc, 0x58u) & mask) != 0u) ? 1u : 0u;
}

/* Execute one traced NPC opcode at `code` (GBA address `*ioPc`).
 * Returns 1 if handled, 0 if skipped/unhandled (opcode in *outUnhandledOp). */
u32 RomNpcStepOpcode(struct RomNpcObjRam *npc,
                     const struct RomNpcVmMemView *mem,
                     const u8 *code,
                     u32 *ioPc)
{
    u8 op;
    u32 w;

    if (!npc || !code || !ioPc) {
        return 0u;
    }
    op = code[0];

    switch (op) {
    case 0x00u: /* 0x080A8700: yield */
        RomNpcYieldScript(npc);
        return 1u;
    case 0x02u: /* 0x080A8708: jump */
        *ioPc = RomNpcReadU32(code + 1u);
        return 1u;
    case 0x03u: /* 0x080A8714 (BM 0x080A8720): DeleteAndLoadSprite [CALLS UNHOOKED: 0x0800287C, 0x0800283C, 0x0800427A] */
        if (!mem || !mem->ext || !mem->ext->spriteLoad || !mem->ext->spriteCall632C || !mem->ext->objKind2Delete) {
            return 0u;
        }
        npc->raw[0x00] = 1u;
        mem->ext->spriteLoad(0x80u, 0x1Cu, 0x6Du, mem->ext->ctx);
        mem->ext->spriteCall632C(mem->ext->ctx);
        mem->ext->objKind2Delete(mem->ext->ctx);
        RomNpcYieldScript(npc);
        return 1u;
    case 0x04u: /* 0x080A8732: NpcCmd_JumpIfFlagSet (A1: unbounded EWRAM flags when mem->ewram set) */
        if (mem && mem->ewram) {
            u32 fb = (mem->flagsBaseAddr != 0u) ? mem->flagsBaseAddr : 0x02000180u;
            if (RomGbaEventFlagTest(mem->ewram, fb, (u32)RomNpcReadU16(code + 1u)) != 0u) {
                *ioPc = RomNpcReadU32(code + 3u);
            } else {
                *ioPc += 7u;
            }
        } else if (mem && mem->eventFlags && RomEventFlagTest(mem->eventFlags, RomNpcReadU16(code + 1u)) != 0u) {
            *ioPc = RomNpcReadU32(code + 3u);
        } else {
            *ioPc += 7u;
        }
        return 1u;
    case 0x05u: /* 0x080A8750: NpcCmd_JumpIfFlagClear (A1: unbounded EWRAM flags when mem->ewram set) */
        if (mem && mem->ewram) {
            u32 fb = (mem->flagsBaseAddr != 0u) ? mem->flagsBaseAddr : 0x02000180u;
            if (RomGbaEventFlagTest(mem->ewram, fb, (u32)RomNpcReadU16(code + 1u)) == 0u) {
                *ioPc = RomNpcReadU32(code + 3u);
            } else {
                *ioPc += 7u;
            }
        } else if (!mem || !mem->eventFlags || RomEventFlagTest(mem->eventFlags, RomNpcReadU16(code + 1u)) == 0u) {
            *ioPc = RomNpcReadU32(code + 3u);
        } else {
            *ioPc += 7u;
        }
        return 1u;
    case 0x06u: /* 0x080A876E: SetFlag (A1: unbounded EWRAM flags when mem->ewram set) */
        if (mem && mem->ewram) {
            u32 fb = (mem->flagsBaseAddr != 0u) ? mem->flagsBaseAddr : 0x02000180u;
            RomGbaEventFlagSet(mem->ewram, fb, (u32)RomNpcReadU16(code + 1u));
        } else if (mem && mem->eventFlags) {
            RomEventFlagSet(mem->eventFlags, RomNpcReadU16(code + 1u));
        }
        *ioPc += 3u;
        return 1u;
    case 0x07u: /* 0x080A8780: ClearFlag (A1: unbounded EWRAM flags when mem->ewram set) */
        if (mem && mem->ewram) {
            u32 fb = (mem->flagsBaseAddr != 0u) ? mem->flagsBaseAddr : 0x02000180u;
            RomGbaEventFlagClear(mem->ewram, fb, (u32)RomNpcReadU16(code + 1u));
        } else if (mem && mem->eventFlags) {
            RomEventFlagClear(mem->eventFlags, RomNpcReadU16(code + 1u));
        }
        *ioPc += 3u;
        return 1u;
    case 0x08u: /* 0x080A8792: show (+0 = 3) */
        npc->raw[0x00] = 3u;
        *ioPc += 1u;
        return 1u;
    case 0x09u: /* 0x080A879A: hide (+0 = 1) */
        npc->raw[0x00] = 1u;
        *ioPc += 1u;
        return 1u;
    case 0x0Au: /* 0x080A87A2: set +0xC */
        npc->raw[0x0C] = code[1];
        *ioPc += 2u;
        return 1u;
    case 0x0Bu: /* 0x080A87AA: set +0xD */
        npc->raw[0x0D] = code[1];
        *ioPc += 2u;
        return 1u;
    case 0x0Cu: /* 0x080A87B2: set +0x11..+0x13 (s8) */
        npc->raw[0x11] = code[1];
        npc->raw[0x12] = code[2];
        npc->raw[0x13] = code[3];
        *ioPc += 4u;
        return 1u;
    case 0x0Du: /* 0x080A87C8: +0x60 &= ~1 */
        NpcRamWriteU32(npc, 0x60u, NpcRamReadU32(npc, 0x60u) & ~1u);
        *ioPc += 1u;
        return 1u;
    case 0x0Eu: /* 0x080A87D6: +0x60 |= 1 */
        NpcRamWriteU32(npc, 0x60u, NpcRamReadU32(npc, 0x60u) | 1u);
        *ioPc += 1u;
        return 1u;
    case 0x0Fu: /* 0x080A87E2: set +0x16 */
        npc->raw[0x16] = code[1];
        *ioPc += 2u;
        return 1u;
    case 0x10u: /* 0x080A87EC: wait state 0 */
        npc->raw[0x09] = 0u;
        NpcRamWriteU16(npc, 0x0Au, 0u);
        NpcRamWriteU16(npc, 0x20u, (u16)code[1]);
        RomNpcYieldScript(npc);
        *ioPc += 2u;
        return 1u;
    case 0x11u: /* 0x080A8802: move state 8 */
        npc->raw[0x04] = code[1];
        npc->raw[0x05] = code[2];
        npc->raw[0x09] = 8u;
        NpcRamWriteU16(npc, 0x0Au, 0u);
        RomNpcYieldScript(npc);
        *ioPc += 3u;
        return 1u;
    case 0x12u: /* 0x080A881C: +0x60 &= ~2 */
        NpcRamWriteU32(npc, 0x60u, NpcRamReadU32(npc, 0x60u) & ~2u);
        *ioPc += 1u;
        return 1u;
    case 0x13u: /* 0x080A882A: +0x60 |= 2 */
        NpcRamWriteU32(npc, 0x60u, NpcRamReadU32(npc, 0x60u) | 2u);
        *ioPc += 1u;
        return 1u;
    case 0x14u: /* 0x080A8836: set Q16.16 pos (+0x24/+0x28/+0x2C) */
        NpcRamWriteU32(npc, 0x24u, ((u32)RomNpcReadU16(code + 1u)) << 16);
        NpcRamWriteU32(npc, 0x28u, ((u32)RomNpcReadU16(code + 3u)) << 16);
        NpcRamWriteU32(npc, 0x2Cu, ((u32)RomNpcReadU16(code + 5u)) << 16);
        *ioPc += 7u;
        return 1u;
    case 0x15u: /* 0x080A885A: walk state 4 */
        npc->raw[0x0E] = code[1];
        npc->raw[0x04] = code[2];
        npc->raw[0x05] = code[3];
        npc->raw[0x09] = 4u;
        NpcRamWriteU16(npc, 0x0Au, 0u);
        RomNpcYieldScript(npc);
        *ioPc += 4u;
        return 1u;
    case 0x16u: /* 0x080A8878: set facing (+0x14) */
        npc->raw[0x14] = code[1];
        *ioPc += 2u;
        return 1u;
    case 0x17u: { /* 0x080A8880 (BM 0x080A888C): NpcCmd_SetCharSprite (pure leaf; scans BN4_NPC_CHAR_SPRITES) */
        u8 charId = code[1];
        u32 tblAddr = (mem && mem->isBlueMoon != 0u) ? 0x080A8068u : 0x080A805Cu;
        const u8 *tbl = NpcResolveRom(mem, tblAddr);
        NpcRamWriteU16(npc, 0x3Cu, (u16)charId);
        npc->raw[0x16] = 0u;
        NpcRamWriteU32(npc, 0x68u, 0u);
        if (tbl) {
            u32 off = 0u;
            while (off + 2u < 0x1000u) {
                u8 entry = tbl[off];
                if (entry == charId) {
                    NpcRamWriteU32(npc, 0x68u, ((u32)tbl[off + 1u]) << 24);
                    npc->raw[0x16] = tbl[off + 2u];
                    break;
                }
                if (entry == 0xFFu) {
                    break;
                }
                off += 3u;
            }
        }
        NpcRamWriteU32(npc, 0x78u, 0x18u);
        NpcRamWriteU32(npc, 0x60u, NpcRamReadU32(npc, 0x60u) & ~0x80u);
        *ioPc += 2u;
        return 1u;
    }
    case 0x18u: /* 0x080A88C0: set talk index (+0x1C) */
        npc->raw[0x1C] = code[1];
        *ioPc += 2u;
        return 1u;
    case 0x19u: /* 0x080A88C8: +0x64 = 0 */
        NpcRamWriteU32(npc, 0x64u, 0u);
        *ioPc += 1u;
        return 1u;
    case 0x1Au: /* 0x080A88D0: +0x64 = 2 */
        NpcRamWriteU32(npc, 0x64u, 2u);
        *ioPc += 1u;
        return 1u;
    case 0x1Bu: /* 0x080A88D8: +0x64 = 3 */
        NpcRamWriteU32(npc, 0x64u, 3u);
        *ioPc += 1u;
        return 1u;
    case 0x1Cu: /* 0x080A88E0: +0x68 = u32 */
        NpcRamWriteU32(npc, 0x68u, RomNpcReadU32(code + 1u));
        *ioPc += 5u;
        return 1u;
    case 0x1Du: /* 0x080A88EE: +0x68 |= (0x80000000 >> b1) */
        w = (code[1] < 32u) ? (0x80000000u >> code[1]) : 0u;
        NpcRamWriteU32(npc, 0x68u, NpcRamReadU32(npc, 0x68u) | w);
        *ioPc += 2u;
        return 1u;
    case 0x1Eu: /* 0x080A8902: +0x68 &= ~(0x80000000 >> b1) */
        w = (code[1] < 32u) ? (0x80000000u >> code[1]) : 0u;
        NpcRamWriteU32(npc, 0x68u, NpcRamReadU32(npc, 0x68u) & ~w);
        *ioPc += 2u;
        return 1u;
    case 0x1Fu: /* 0x080A891A: +0x60 |= 4 */
        NpcRamWriteU32(npc, 0x60u, NpcRamReadU32(npc, 0x60u) | 4u);
        *ioPc += 1u;
        return 1u;
    case 0x20u: /* 0x080A8926: +0x60 &= ~4 */
        NpcRamWriteU32(npc, 0x60u, NpcRamReadU32(npc, 0x60u) & ~4u);
        *ioPc += 1u;
        return 1u;
    case 0x21u: /* 0x080A8934 (BM 0x080A8940): [CALLS UNHOOKED: SpriteObj_SetFlag3Bit2 0x08002FE2] */
        if (!mem || !mem->ext || !mem->ext->spriteSetFlag3Bit2) {
            return 0u;
        }
        NpcRamWriteU32(npc, 0x60u, NpcRamReadU32(npc, 0x60u) & ~0x80u);
        mem->ext->spriteSetFlag3Bit2(mem->ext->ctx);
        *ioPc += 1u;
        return 1u;
    case 0x22u: /* 0x080A8946 (BM 0x080A8952): [CALLS UNHOOKED: SpriteObj_PauseAnim 0x08002E96] */
        if (!mem || !mem->ext || !mem->ext->spritePauseAnim) {
            return 0u;
        }
        NpcRamWriteU32(npc, 0x60u, NpcRamReadU32(npc, 0x60u) | 0x180u);
        mem->ext->spritePauseAnim(mem->ext->ctx);
        *ioPc += 1u;
        return 1u;
    case 0x23u: /* 0x080A8958 (BM 0x080A8964): [CALLS UNHOOKED: SpriteObj_ResumeAnim 0x08002EAC] */
        if (!mem || !mem->ext || !mem->ext->spriteResumeAnim) {
            return 0u;
        }
        NpcRamWriteU32(npc, 0x60u, (NpcRamReadU32(npc, 0x60u) | 0x80u) & ~0x100u);
        mem->ext->spriteResumeAnim(mem->ext->ctx);
        *ioPc += 1u;
        return 1u;
    case 0x24u: /* 0x080A897C: ROM nop (quirk: does not advance pc) */
        return 1u;
    case 0x25u: /* 0x080A8980: NpcCmd_SetPropSprite */
        NpcRamWriteU16(npc, 0x3Cu, (u16)code[1]);
        NpcRamWriteU32(npc, 0x78u, (u32)code[2]);
        NpcRamWriteU32(npc, 0x60u, NpcRamReadU32(npc, 0x60u) & ~0x80u);
        *ioPc += 3u;
        return 1u;
    case 0x26u: /* 0x080A8994: +0x60 ^= 8 */
        NpcRamWriteU32(npc, 0x60u, NpcRamReadU32(npc, 0x60u) ^ 8u);
        *ioPc += 1u;
        return 1u;
    case 0x27u: /* 0x080A89A0: +0x60 |= 0x10 */
        NpcRamWriteU32(npc, 0x60u, NpcRamReadU32(npc, 0x60u) | 0x10u);
        *ioPc += 1u;
        return 1u;
    case 0x32u: /* 0x080A8AD8: set aux script +0x5C */
        NpcRamWriteU32(npc, 0x5Cu, RomNpcReadU32(code + 1u));
        *ioPc += 5u;
        return 1u;
    case 0x33u: /* 0x080A8AE6: aux wait */
        npc->raw[0x0B] = 0u;
        NpcRamWriteU16(npc, 0x22u, (u16)code[1]);
        npc->raw[0x1F] = 1u;
        *ioPc += 2u;
        return 1u;
    case 0x34u: /* 0x080A8AF8: stop aux script */
        NpcRamWriteU32(npc, 0x5Cu, 0u);
        NpcRamWriteU16(npc, 0x22u, 0u);
        *ioPc = 0u;
        return 1u;
    case 0x35u: /* 0x080A8B02: call state 0x10 */
        NpcRamWriteU32(npc, 0x8Cu, *ioPc + 5u);
        NpcRamWriteU32(npc, 0x7Cu, RomNpcReadU32(code + 1u));
        npc->raw[0x09] = 0x10u;
        NpcRamWriteU16(npc, 0x0Au, 0u);
        NpcRamWriteU32(npc, 0x80u, 0u);
        NpcRamWriteU32(npc, 0x84u, 0u);
        NpcRamWriteU32(npc, 0x88u, 0u);
        NpcRamWriteU32(npc, 0x8Cu, 0u); /* ROM quirk: loop zeroed +0x80..+0x8C inclusive! */
        RomNpcYieldScript(npc);
        *ioPc += 5u;
        return 1u;
    case 0x36u: /* 0x080A8B30: call */
        NpcRamWriteU32(npc, 0x8Cu, *ioPc + 5u);
        *ioPc = RomNpcReadU32(code + 1u);
        return 1u;
    case 0x37u: /* 0x080A8B42: call walk state 0x10 */
        NpcRamWriteU32(npc, 0x8Cu, *ioPc + 9u);
        npc->raw[0x0E] = code[1];
        npc->raw[0x04] = code[2];
        npc->raw[0x05] = code[3];
        NpcRamWriteU16(npc, 0x20u, (u16)code[4]);
        NpcRamWriteU32(npc, 0x7Cu, RomNpcReadU32(code + 5u));
        npc->raw[0x09] = 0x10u;
        NpcRamWriteU16(npc, 0x0Au, 0u);
        NpcRamWriteU32(npc, 0x80u, 0u);
        NpcRamWriteU32(npc, 0x84u, 0u);
        NpcRamWriteU32(npc, 0x88u, 0u);
        NpcRamWriteU32(npc, 0x8Cu, 0u); /* ROM quirk: loop zeroed +0x80..+0x8C inclusive */
        RomNpcYieldScript(npc);
        *ioPc += 9u;
        return 1u;
    case 0x38u: /* 0x080A8B82: call_ex */
        NpcRamWriteU32(npc, 0x8Cu, *ioPc + 8u);
        npc->raw[0x81] = code[1];
        npc->raw[0x82] = code[2];
        npc->raw[0x83] = code[3];
        *ioPc = RomNpcReadU32(code + 4u);
        return 1u;
    case 0x39u: /* 0x080A8BA8: walk_rel */
        npc->raw[0x0E] = (u8)((npc->raw[0x81] + code[1]) & 7u);
        npc->raw[0x04] = npc->raw[0x82];
        npc->raw[0x05] = npc->raw[0x83];
        npc->raw[0x09] = 4u;
        NpcRamWriteU16(npc, 0x0Au, 0u);
        RomNpcYieldScript(npc);
        *ioPc += 2u;
        return 1u;
    case 0x3Au: /* 0x080A8BD4: return */
        *ioPc = NpcRamReadU32(npc, 0x8Cu);
        return 1u;
    case 0x3Bu: { /* 0x080A8BDA: NpcCmd_JumpIfStoryPhaseInRange */
        s32 phase = (mem && mem->gameState) ? (s32)mem->gameState[0x06] : 0;
        if (phase >= (s32)code[1] && phase <= (s32)code[2]) {
            *ioPc = RomNpcReadU32(code + 3u);
        } else {
            *ioPc += 7u;
        }
        return 1u;
    }
    case 0x3Cu: /* 0x080A8BFC: write cutscene RAM byte */
        if (mem && mem->cutsceneRam) {
            mem->cutsceneRam[code[1]] = code[2];
        }
        *ioPc += 3u;
        return 1u;
    case 0x3Du: /* 0x080A8C0C: jump if cutscene RAM byte == imm */
        if (mem && mem->cutsceneRam && mem->cutsceneRam[code[1]] == code[2]) {
            *ioPc = RomNpcReadU32(code + 3u);
        } else {
            *ioPc += 7u;
        }
        return 1u;
    case 0x3Eu: /* 0x080A8C2A: state 0x14 */
        npc->raw[0x09] = 0x14u;
        NpcRamWriteU16(npc, 0x0Au, 0u);
        NpcRamWriteU32(npc, 0x80u, (u32)code[1]);
        NpcRamWriteU32(npc, 0x84u, (u32)code[2]);
        RomNpcYieldScript(npc);
        *ioPc += 3u;
        return 1u;
    case 0x3Fu: { /* 0x080A8C48: switch by progress[+0xC] */
        u32 idx = (mem && mem->progress) ? (u32)mem->progress[0x0C] : 0u;
        *ioPc = RomNpcReadU32(code + 1u + (idx << 2));
        return 1u;
    }
    case 0x40u: /* 0x080A8C60: +0x60 &= ~0x200 */
        NpcRamWriteU32(npc, 0x60u, NpcRamReadU32(npc, 0x60u) & ~0x200u);
        *ioPc += 1u;
        return 1u;
    case 0x41u: /* 0x080A8C70: +0x60 |= 0x200 */
        NpcRamWriteU32(npc, 0x60u, NpcRamReadU32(npc, 0x60u) | 0x200u);
        *ioPc += 1u;
        return 1u;
    case 0x45u: /* 0x080A8CD4: state 0x18 */
        npc->raw[0x09] = 0x18u;
        NpcRamWriteU16(npc, 0x0Au, 0u);
        NpcRamWriteU32(npc, 0x80u, (u32)RomNpcReadU16(code + 1u));
        RomNpcYieldScript(npc);
        *ioPc += 3u;
        return 1u;
    case 0x4Bu: /* 0x080A8D42: jump if facing (+0x14) != imm */
        if (npc->raw[0x14] == code[1]) {
            *ioPc += 6u;
        } else {
            *ioPc = RomNpcReadU32(code + 2u);
        }
        return 1u;
    default:
        return 0u;
    }
}

/* 0x080A857C: Primary NPC script dispatcher (loops while npc[+0x19] == 0) */
u32 RomNpcRunPrimary(struct RomNpcObjRam *npc,
                     const struct RomNpcVmMemView *mem,
                     u32 maxSteps,
                     u8 *outUnhandledOp)
{
    u32 steps = 0u;
    if (outUnhandledOp) {
        *outUnhandledOp = 0xFFu;
    }
    if (!npc || !mem) {
        return 0u;
    }
    while (steps < maxSteps && npc->raw[0x19] == 0u) {
        u32 pc = NpcRamReadU32(npc, 0x50u);
        const u8 *code = NpcResolveRom(mem, pc);
        if (!code) {
            break;
        }
        steps++;
        if (RomNpcStepOpcode(npc, mem, code, &pc) == 0u) {
            if (outUnhandledOp) {
                *outUnhandledOp = code[0];
            }
            break;
        }
        NpcRamWriteU32(npc, 0x50u, pc);
    }
    return steps;
}

/* 0x080A8598 (NpcRunScript): Secondary/async NPC script dispatcher (u32[+0x5C], wait +0x1F/+0x22) */
u32 RomNpcRunSecondary(struct RomNpcObjRam *npc,
                       const struct RomNpcVmMemView *mem,
                       u32 maxSteps,
                       u8 *outUnhandledOp)
{
    u32 steps = 0u;
    if (outUnhandledOp) {
        *outUnhandledOp = 0xFFu;
    }
    if (!npc || !mem) {
        return 0u;
    }
    while (steps < maxSteps) {
        u32 pc;
        const u8 *code;
        if (npc->raw[0x1F] != 0u) {
            RomNpcWaitTimerStep(npc);
            break;
        }
        pc = NpcRamReadU32(npc, 0x5Cu);
        if (pc == 0u) {
            break;
        }
        code = NpcResolveRom(mem, pc);
        if (!code) {
            break;
        }
        steps++;
        if (RomNpcStepOpcode(npc, mem, code, &pc) == 0u) {
            if (outUnhandledOp) {
                *outUnhandledOp = code[0];
            }
            break;
        }
        NpcRamWriteU32(npc, 0x5Cu, pc);
    }
    return steps;
}

/* --- GBA EWRAM NPC VM helpers (cprep7 A1/A2/Part B: ARM7TDMI rotated ldr/ldrh, aligned str/strh) --- */
static u32 NpcArmLdr(const u8 *ewram, u32 addr)
{
    u32 aligned = addr & ~3u;
    u32 rot = (addr & 3u) << 3;
    u32 w = (ewram && ew_ok(aligned, 4u, 4u)) ? ew_r32(ewram, aligned) : 0u;
    return rot ? ((w >> rot) | (w << (32u - rot))) : w;
}

static u32 NpcArmLdrh(const u8 *ewram, u32 addr)
{
    u32 aligned = addr & ~1u;
    u16 hw = (ewram && ew_ok(aligned, 2u, 2u)) ? ew_r16(ewram, aligned) : 0u;
    if ((addr & 1u) != 0u) {
        return (((u32)(hw & 0xFFu)) << 24) | ((u32)hw >> 8);
    }
    return (u32)hw;
}

static void NpcArmStr(u8 *ewram, u32 addr, u32 val)
{
    u32 aligned = addr & ~3u;
    if (ewram && ew_ok(aligned, 4u, 4u)) {
        ew_w32(ewram, aligned, val);
    }
}

static void NpcArmStrh(u8 *ewram, u32 addr, u16 val)
{
    u32 aligned = addr & ~1u;
    if (ewram && ew_ok(aligned, 2u, 2u)) {
        ew_w16(ewram, aligned, val);
    }
}

static void NpcArmStrb(u8 *ewram, u32 addr, u8 val)
{
    if (ewram && ew_ok(addr, 1u, 1u)) {
        ew_w8(ewram, addr, val);
    }
}

static u8 NpcArmLdrb(const u8 *ewram, u32 addr)
{
    return (ewram && ew_ok(addr, 1u, 1u)) ? ew_r8(ewram, addr) : 0u;
}

/* 0x080A85BC (GBA EWRAM, A2) */
void RomGbaNpcWaitTimerStep(u8 *ewram, u32 npcAddr)
{
    u32 t = NpcArmLdrh(ewram, npcAddr + 0x22u) - 1u;
    NpcArmStrh(ewram, npcAddr + 0x22u, (u16)(t & 0xFFFFu));
    if (t == 0u) {
        NpcArmStrb(ewram, npcAddr + 0x1Fu, 0u);
    }
}

/* 0x080A8E44 (GBA EWRAM, A2) */
u32 RomGbaNpcCheckInteractHit(const u8 *ewram, u32 npcAddr)
{
    u32 mask = ((~NpcArmLdr(ewram, npcAddr + 0x4Cu)) & 0xFFFF0000u) | 1u;
    return ((NpcArmLdr(ewram, npcAddr + 0x58u) & mask) != 0u) ? 1u : 0u;
}

/* 0x080A8D7C (BM 0x080A8D88): NpcPushCollision [CALLS: CylinderCol_Push 0x0800366C] */
void RomGbaNpcPushCollision(u8 *ewram, u32 npcAddr, RomNpcCylinderPushFn pushFn, void *ctx)
{
    if (!ewram) {
        return;
    }
    if ((NpcArmLdrb(ewram, npcAddr) & 1u) != 0u && pushFn) {
        u32 mask4c = NpcArmLdr(ewram, npcAddr + 0x4Cu);
        u32 r5 = ~mask4c;
        u32 r4 = ((NpcArmLdr(ewram, npcAddr + 0x60u) & 4u) != 0u) ? 0u : mask4c;
        u32 x = NpcArmLdr(ewram, npcAddr + 0x24u) + ((u32)((s32)(s8)NpcArmLdrb(ewram, npcAddr + 0x11u)) << 16);
        u32 y = NpcArmLdr(ewram, npcAddr + 0x28u) + ((u32)((s32)(s8)NpcArmLdrb(ewram, npcAddr + 0x12u)) << 16);
        u32 z = NpcArmLdr(ewram, npcAddr + 0x2Cu) + ((u32)((s32)(s8)NpcArmLdrb(ewram, npcAddr + 0x13u)) << 16);
        u32 r3 = NpcArmLdrh(ewram, npcAddr + 0x0Cu);
        pushFn(x, y, z, r3, r4, r5, npcAddr + 0x54u, ctx);
    }
    NpcArmStr(ewram, npcAddr + 0x54u, 0u);
}

/* GBA EWRAM NPC opcode stepper (cprep7 A1/A2/Part B): handles unaligned r5 (rotated ldr/ldrh, aligned str/strh) */
u32 RomGbaNpcStepOpcode(u8 *ewram, u32 npcAddr, const struct RomNpcVmMemView *mem, const u8 *code, u32 *ioPc)
{
    u8 op;
    u32 w;
    u32 fb = (mem && mem->flagsBaseAddr != 0u) ? mem->flagsBaseAddr : 0x02000180u;

    if (!ewram || !code || !ioPc) {
        return 0u;
    }
    op = code[0];

    switch (op) {
    case 0x00u:
        NpcArmStrb(ewram, npcAddr + 0x19u, 1u);
        return 1u;
    case 0x02u:
        *ioPc = RomNpcReadU32(code + 1u);
        return 1u;
    case 0x03u:
        if (!mem || !mem->ext || !mem->ext->spriteLoad || !mem->ext->spriteCall632C || !mem->ext->objKind2Delete) {
            return 0u;
        }
        NpcArmStrb(ewram, npcAddr, 1u);
        mem->ext->spriteLoad(0x80u, 0x1Cu, 0x6Du, mem->ext->ctx);
        mem->ext->spriteCall632C(mem->ext->ctx);
        mem->ext->objKind2Delete(mem->ext->ctx);
        NpcArmStrb(ewram, npcAddr + 0x19u, 1u);
        return 1u;
    case 0x04u:
        if (RomGbaEventFlagTest(ewram, fb, (u32)RomNpcReadU16(code + 1u)) != 0u) {
            *ioPc = RomNpcReadU32(code + 3u);
        } else {
            *ioPc += 7u;
        }
        return 1u;
    case 0x05u:
        if (RomGbaEventFlagTest(ewram, fb, (u32)RomNpcReadU16(code + 1u)) == 0u) {
            *ioPc = RomNpcReadU32(code + 3u);
        } else {
            *ioPc += 7u;
        }
        return 1u;
    case 0x06u:
        RomGbaEventFlagSet(ewram, fb, (u32)RomNpcReadU16(code + 1u));
        *ioPc += 3u;
        return 1u;
    case 0x07u:
        RomGbaEventFlagClear(ewram, fb, (u32)RomNpcReadU16(code + 1u));
        *ioPc += 3u;
        return 1u;
    case 0x08u: NpcArmStrb(ewram, npcAddr, 3u); *ioPc += 1u; return 1u;
    case 0x09u: NpcArmStrb(ewram, npcAddr, 1u); *ioPc += 1u; return 1u;
    case 0x0Au: NpcArmStrb(ewram, npcAddr + 0x0Cu, code[1]); *ioPc += 2u; return 1u;
    case 0x0Bu: NpcArmStrb(ewram, npcAddr + 0x0Du, code[1]); *ioPc += 2u; return 1u;
    case 0x0Cu:
        NpcArmStrb(ewram, npcAddr + 0x11u, code[1]);
        NpcArmStrb(ewram, npcAddr + 0x12u, code[2]);
        NpcArmStrb(ewram, npcAddr + 0x13u, code[3]);
        *ioPc += 4u;
        return 1u;
    case 0x0Du: NpcArmStr(ewram, npcAddr + 0x60u, NpcArmLdr(ewram, npcAddr + 0x60u) & ~1u); *ioPc += 1u; return 1u;
    case 0x0Eu: NpcArmStr(ewram, npcAddr + 0x60u, NpcArmLdr(ewram, npcAddr + 0x60u) | 1u); *ioPc += 1u; return 1u;
    case 0x0Fu: NpcArmStrb(ewram, npcAddr + 0x16u, code[1]); *ioPc += 2u; return 1u;
    case 0x10u:
        NpcArmStrb(ewram, npcAddr + 0x09u, 0u);
        NpcArmStrh(ewram, npcAddr + 0x0Au, 0u);
        NpcArmStrh(ewram, npcAddr + 0x20u, (u16)code[1]);
        NpcArmStrb(ewram, npcAddr + 0x19u, 1u);
        *ioPc += 2u;
        return 1u;
    case 0x11u:
        NpcArmStrb(ewram, npcAddr + 0x04u, code[1]);
        NpcArmStrb(ewram, npcAddr + 0x05u, code[2]);
        NpcArmStrb(ewram, npcAddr + 0x09u, 8u);
        NpcArmStrh(ewram, npcAddr + 0x0Au, 0u);
        NpcArmStrb(ewram, npcAddr + 0x19u, 1u);
        *ioPc += 3u;
        return 1u;
    case 0x12u: NpcArmStr(ewram, npcAddr + 0x60u, NpcArmLdr(ewram, npcAddr + 0x60u) & ~2u); *ioPc += 1u; return 1u;
    case 0x13u: NpcArmStr(ewram, npcAddr + 0x60u, NpcArmLdr(ewram, npcAddr + 0x60u) | 2u); *ioPc += 1u; return 1u;
    case 0x14u:
        NpcArmStr(ewram, npcAddr + 0x24u, ((u32)RomNpcReadU16(code + 1u)) << 16);
        NpcArmStr(ewram, npcAddr + 0x28u, ((u32)RomNpcReadU16(code + 3u)) << 16);
        NpcArmStr(ewram, npcAddr + 0x2Cu, ((u32)RomNpcReadU16(code + 5u)) << 16);
        *ioPc += 7u;
        return 1u;
    case 0x15u:
        NpcArmStrb(ewram, npcAddr + 0x0Eu, code[1]);
        NpcArmStrb(ewram, npcAddr + 0x04u, code[2]);
        NpcArmStrb(ewram, npcAddr + 0x05u, code[3]);
        NpcArmStrb(ewram, npcAddr + 0x09u, 4u);
        NpcArmStrh(ewram, npcAddr + 0x0Au, 0u);
        NpcArmStrb(ewram, npcAddr + 0x19u, 1u);
        *ioPc += 4u;
        return 1u;
    case 0x16u: NpcArmStrb(ewram, npcAddr + 0x14u, code[1]); *ioPc += 2u; return 1u;
    case 0x17u: {
        u8 charId = code[1];
        u32 tblAddr = (mem && mem->isBlueMoon != 0u) ? 0x080A8068u : 0x080A805Cu;
        const u8 *tbl = NpcResolveRom(mem, tblAddr);
        NpcArmStrh(ewram, npcAddr + 0x3Cu, (u16)charId);
        NpcArmStrb(ewram, npcAddr + 0x16u, 0u);
        NpcArmStr(ewram, npcAddr + 0x68u, 0u);
        if (tbl) {
            u32 off = 0u;
            while (off + 2u < 0x1000u) {
                u8 entry = tbl[off];
                if (entry == charId) {
                    NpcArmStr(ewram, npcAddr + 0x68u, ((u32)tbl[off + 1u]) << 24);
                    NpcArmStrb(ewram, npcAddr + 0x16u, tbl[off + 2u]);
                    break;
                }
                if (entry == 0xFFu) {
                    break;
                }
                off += 3u;
            }
        }
        NpcArmStr(ewram, npcAddr + 0x78u, 0x18u);
        NpcArmStr(ewram, npcAddr + 0x60u, NpcArmLdr(ewram, npcAddr + 0x60u) & ~0x80u);
        *ioPc += 2u;
        return 1u;
    }
    case 0x18u: NpcArmStrb(ewram, npcAddr + 0x1Cu, code[1]); *ioPc += 2u; return 1u;
    case 0x19u: NpcArmStr(ewram, npcAddr + 0x64u, 0u); *ioPc += 1u; return 1u;
    case 0x1Au: NpcArmStr(ewram, npcAddr + 0x64u, 2u); *ioPc += 1u; return 1u;
    case 0x1Bu: NpcArmStr(ewram, npcAddr + 0x64u, 3u); *ioPc += 1u; return 1u;
    case 0x1Cu: NpcArmStr(ewram, npcAddr + 0x68u, RomNpcReadU32(code + 1u)); *ioPc += 5u; return 1u;
    case 0x1Du:
        w = (code[1] < 32u) ? (0x80000000u >> code[1]) : 0u;
        NpcArmStr(ewram, npcAddr + 0x68u, NpcArmLdr(ewram, npcAddr + 0x68u) | w);
        *ioPc += 2u;
        return 1u;
    case 0x1Eu:
        w = (code[1] < 32u) ? (0x80000000u >> code[1]) : 0u;
        NpcArmStr(ewram, npcAddr + 0x68u, NpcArmLdr(ewram, npcAddr + 0x68u) & ~w);
        *ioPc += 2u;
        return 1u;
    case 0x1Fu: NpcArmStr(ewram, npcAddr + 0x60u, NpcArmLdr(ewram, npcAddr + 0x60u) | 4u); *ioPc += 1u; return 1u;
    case 0x20u: NpcArmStr(ewram, npcAddr + 0x60u, NpcArmLdr(ewram, npcAddr + 0x60u) & ~4u); *ioPc += 1u; return 1u;
    case 0x21u:
        if (!mem || !mem->ext || !mem->ext->spriteSetFlag3Bit2) { return 0u; }
        NpcArmStr(ewram, npcAddr + 0x60u, NpcArmLdr(ewram, npcAddr + 0x60u) & ~0x80u);
        mem->ext->spriteSetFlag3Bit2(mem->ext->ctx);
        *ioPc += 1u;
        return 1u;
    case 0x22u:
        if (!mem || !mem->ext || !mem->ext->spritePauseAnim) { return 0u; }
        NpcArmStr(ewram, npcAddr + 0x60u, NpcArmLdr(ewram, npcAddr + 0x60u) | 0x180u);
        mem->ext->spritePauseAnim(mem->ext->ctx);
        *ioPc += 1u;
        return 1u;
    case 0x23u:
        if (!mem || !mem->ext || !mem->ext->spriteResumeAnim) { return 0u; }
        /* cprep16 Part B: match asm's two ldr/orr/str + ldr/bic/str (rotates twice if unaligned) */
        NpcArmStr(ewram, npcAddr + 0x60u, NpcArmLdr(ewram, npcAddr + 0x60u) | 0x80u);
        NpcArmStr(ewram, npcAddr + 0x60u, NpcArmLdr(ewram, npcAddr + 0x60u) & ~0x100u);
        mem->ext->spriteResumeAnim(mem->ext->ctx);
        *ioPc += 1u;
        return 1u;
    case 0x24u: return 1u;
    case 0x25u:
        NpcArmStrh(ewram, npcAddr + 0x3Cu, (u16)code[1]);
        NpcArmStr(ewram, npcAddr + 0x78u, (u32)code[2]);
        NpcArmStr(ewram, npcAddr + 0x60u, NpcArmLdr(ewram, npcAddr + 0x60u) & ~0x80u);
        *ioPc += 3u;
        return 1u;
    case 0x26u: NpcArmStr(ewram, npcAddr + 0x60u, NpcArmLdr(ewram, npcAddr + 0x60u) ^ 8u); *ioPc += 1u; return 1u;
    case 0x27u: NpcArmStr(ewram, npcAddr + 0x60u, NpcArmLdr(ewram, npcAddr + 0x60u) | 0x10u); *ioPc += 1u; return 1u;
    case 0x2Au: /* 0x080A8A56 (BM +0xC, cprep10 C): pure leaf state 0x0C + yield */
        NpcArmStr(ewram, npcAddr + 0x80u, (u32)code[1]);
        NpcArmStrb(ewram, npcAddr + 0x09u, 0x0Cu);
        NpcArmStrh(ewram, npcAddr + 0x0Au, 0u);
        NpcArmStrb(ewram, npcAddr + 0x19u, 1u);
        *ioPc += 2u;
        return 1u;
    case 0x2Eu: /* 0x080A8A96 (BM +0xC, cprep10 C): pure leaf set facing + inverted shadow byte */
        NpcArmStrb(ewram, npcAddr + 0x14u, code[1]);
        NpcArmStrb(ewram, npcAddr + 0x15u, (u8)(~code[1]));
        *ioPc += 2u;
        return 1u;
    case 0x32u: NpcArmStr(ewram, npcAddr + 0x5Cu, RomNpcReadU32(code + 1u)); *ioPc += 5u; return 1u;
    case 0x33u:
        NpcArmStrb(ewram, npcAddr + 0x0Bu, 0u);
        NpcArmStrh(ewram, npcAddr + 0x22u, (u16)code[1]);
        NpcArmStrb(ewram, npcAddr + 0x1Fu, 1u);
        *ioPc += 2u;
        return 1u;
    case 0x34u:
        NpcArmStr(ewram, npcAddr + 0x5Cu, 0u);
        NpcArmStrh(ewram, npcAddr + 0x22u, 0u);
        *ioPc = 0u;
        return 1u;
    case 0x35u:
        NpcArmStr(ewram, npcAddr + 0x8Cu, *ioPc + 5u);
        NpcArmStr(ewram, npcAddr + 0x7Cu, RomNpcReadU32(code + 1u));
        NpcArmStrb(ewram, npcAddr + 0x09u, 0x10u);
        NpcArmStrh(ewram, npcAddr + 0x0Au, 0u);
        NpcArmStr(ewram, npcAddr + 0x80u, 0u);
        NpcArmStr(ewram, npcAddr + 0x84u, 0u);
        NpcArmStr(ewram, npcAddr + 0x88u, 0u);
        NpcArmStr(ewram, npcAddr + 0x8Cu, 0u);
        NpcArmStrb(ewram, npcAddr + 0x19u, 1u);
        *ioPc += 5u;
        return 1u;
    case 0x36u:
        NpcArmStr(ewram, npcAddr + 0x8Cu, *ioPc + 5u);
        *ioPc = RomNpcReadU32(code + 1u);
        return 1u;
    case 0x37u:
        NpcArmStr(ewram, npcAddr + 0x8Cu, *ioPc + 9u);
        NpcArmStrb(ewram, npcAddr + 0x0Eu, code[1]);
        NpcArmStrb(ewram, npcAddr + 0x04u, code[2]);
        NpcArmStrb(ewram, npcAddr + 0x05u, code[3]);
        NpcArmStrh(ewram, npcAddr + 0x20u, (u16)code[4]);
        NpcArmStr(ewram, npcAddr + 0x7Cu, RomNpcReadU32(code + 5u));
        NpcArmStrb(ewram, npcAddr + 0x09u, 0x10u);
        NpcArmStrh(ewram, npcAddr + 0x0Au, 0u);
        NpcArmStr(ewram, npcAddr + 0x80u, 0u);
        NpcArmStr(ewram, npcAddr + 0x84u, 0u);
        NpcArmStr(ewram, npcAddr + 0x88u, 0u);
        NpcArmStr(ewram, npcAddr + 0x8Cu, 0u);
        NpcArmStrb(ewram, npcAddr + 0x19u, 1u);
        *ioPc += 9u;
        return 1u;
    case 0x38u:
        NpcArmStr(ewram, npcAddr + 0x8Cu, *ioPc + 8u);
        NpcArmStrb(ewram, npcAddr + 0x81u, code[1]);
        NpcArmStrb(ewram, npcAddr + 0x82u, code[2]);
        NpcArmStrb(ewram, npcAddr + 0x83u, code[3]);
        *ioPc = RomNpcReadU32(code + 4u);
        return 1u;
    case 0x39u:
        NpcArmStrb(ewram, npcAddr + 0x0Eu, (u8)((NpcArmLdrb(ewram, npcAddr + 0x81u) + code[1]) & 7u));
        NpcArmStrb(ewram, npcAddr + 0x04u, NpcArmLdrb(ewram, npcAddr + 0x82u));
        NpcArmStrb(ewram, npcAddr + 0x05u, NpcArmLdrb(ewram, npcAddr + 0x83u));
        NpcArmStrb(ewram, npcAddr + 0x09u, 4u);
        NpcArmStrh(ewram, npcAddr + 0x0Au, 0u);
        NpcArmStrb(ewram, npcAddr + 0x19u, 1u);
        *ioPc += 2u;
        return 1u;
    case 0x3Au: *ioPc = NpcArmLdr(ewram, npcAddr + 0x8Cu); return 1u;
    case 0x3Bu: {
        s32 phase = (mem && mem->gameState) ? (s32)mem->gameState[0x06] : 0;
        if (phase >= (s32)code[1] && phase <= (s32)code[2]) {
            *ioPc = RomNpcReadU32(code + 3u);
        } else {
            *ioPc += 7u;
        }
        return 1u;
    }
    case 0x3Cu:
        if (mem && mem->cutsceneRam) { mem->cutsceneRam[code[1]] = code[2]; }
        *ioPc += 3u;
        return 1u;
    case 0x3Du:
        if (mem && mem->cutsceneRam && mem->cutsceneRam[code[1]] == code[2]) {
            *ioPc = RomNpcReadU32(code + 3u);
        } else {
            *ioPc += 7u;
        }
        return 1u;
    case 0x3Eu:
        NpcArmStrb(ewram, npcAddr + 0x09u, 0x14u);
        NpcArmStrh(ewram, npcAddr + 0x0Au, 0u);
        NpcArmStr(ewram, npcAddr + 0x80u, (u32)code[1]);
        NpcArmStr(ewram, npcAddr + 0x84u, (u32)code[2]);
        NpcArmStrb(ewram, npcAddr + 0x19u, 1u);
        *ioPc += 3u;
        return 1u;
    case 0x3Fu: {
        u32 idx = (mem && mem->progress) ? (u32)mem->progress[0x0C] : 0u;
        *ioPc = RomNpcReadU32(code + 1u + (idx << 2));
        return 1u;
    }
    case 0x40u: NpcArmStr(ewram, npcAddr + 0x60u, NpcArmLdr(ewram, npcAddr + 0x60u) & ~0x200u); *ioPc += 1u; return 1u;
    case 0x41u: NpcArmStr(ewram, npcAddr + 0x60u, NpcArmLdr(ewram, npcAddr + 0x60u) | 0x200u); *ioPc += 1u; return 1u;
    case 0x42u: /* 0x080A8C80 (BM +0xC, cprep11 C2): JumpIfTournamentRoundEq (pure EWRAM leaf) */
        if (RomGbaTournamentGetRound(ewram, (u32)code[1]) == (u32)code[2]) {
            *ioPc = RomNpcReadU32(code + 3u);
        } else {
            *ioPc += 7u;
        }
        return 1u;
    case 0x43u: /* 0x080A8C9C (BM +0xC, cprep11 C2): JumpIfTournamentRoundNe (pure EWRAM leaf) */
        if (RomGbaTournamentGetRound(ewram, (u32)code[1]) != (u32)code[2]) {
            *ioPc = RomNpcReadU32(code + 3u);
        } else {
            *ioPc += 7u;
        }
        return 1u;
    case 0x44u: /* 0x080A8CB8 (BM +0xC, cprep10 C): pure leaf custom talk flag (0x400) + u32[+2] -> +0x80 */
        NpcArmStrb(ewram, npcAddr + 0x1Cu, code[1]);
        NpcArmStr(ewram, npcAddr + 0x60u, NpcArmLdr(ewram, npcAddr + 0x60u) | 0x400u);
        NpcArmStr(ewram, npcAddr + 0x80u, RomNpcReadU32(code + 2u));
        *ioPc += 6u;
        return 1u;
    case 0x45u:
        NpcArmStrb(ewram, npcAddr + 0x09u, 0x18u);
        NpcArmStrh(ewram, npcAddr + 0x0Au, 0u);
        NpcArmStr(ewram, npcAddr + 0x80u, (u32)RomNpcReadU16(code + 1u));
        NpcArmStrb(ewram, npcAddr + 0x19u, 1u);
        *ioPc += 3u;
        return 1u;
    case 0x4Bu:
        if (NpcArmLdrb(ewram, npcAddr + 0x14u) == code[1]) {
            *ioPc += 6u;
        } else {
            *ioPc = RomNpcReadU32(code + 2u);
        }
        return 1u;
    default:
        return 0u;
    }
}

/* 0x080A857C (GBA EWRAM, Part B) */
u32 RomGbaNpcRunPrimary(u8 *ewram, u32 npcAddr, const struct RomNpcVmMemView *mem, u32 maxSteps, u8 *outUnhandledOp)
{
    u32 steps = 0u;
    if (outUnhandledOp) { *outUnhandledOp = 0xFFu; }
    if (!ewram || !mem) { return 0u; }
    while (steps < maxSteps && NpcArmLdrb(ewram, npcAddr + 0x19u) == 0u) {
        u32 pc = NpcArmLdr(ewram, npcAddr + 0x50u);
        const u8 *code = NpcResolveRom(mem, pc);
        if (!code) { break; }
        steps++;
        if (RomGbaNpcStepOpcode(ewram, npcAddr, mem, code, &pc) == 0u) {
            if (outUnhandledOp) { *outUnhandledOp = code[0]; }
            break;
        }
        NpcArmStr(ewram, npcAddr + 0x50u, pc);
    }
    return steps;
}

/* 0x080A8598 (GBA EWRAM, Part B) */
u32 RomGbaNpcRunSecondary(u8 *ewram, u32 npcAddr, const struct RomNpcVmMemView *mem, u32 maxSteps, u8 *outUnhandledOp)
{
    u32 steps = 0u;
    if (outUnhandledOp) { *outUnhandledOp = 0xFFu; }
    if (!ewram || !mem) { return 0u; }
    while (steps < maxSteps) {
        u32 pc;
        const u8 *code;
        if (NpcArmLdrb(ewram, npcAddr + 0x1Fu) != 0u) {
            RomGbaNpcWaitTimerStep(ewram, npcAddr);
            break;
        }
        pc = NpcArmLdr(ewram, npcAddr + 0x5Cu);
        if (pc == 0u) { break; }
        code = NpcResolveRom(mem, pc);
        if (!code) { break; }
        steps++;
        if (RomGbaNpcStepOpcode(ewram, npcAddr, mem, code, &pc) == 0u) {
            if (outUnhandledOp) { *outUnhandledOp = code[0]; }
            break;
        }
        NpcArmStr(ewram, npcAddr + 0x5Cu, pc);
    }
    return steps;
}

/* 0x080A8DCA (BM +0xC, cprep10 C): NpcPushInteractCol [CALLS: CylinderCol_Push 0x0800366C] */
void RomGbaNpcPushInteractCol(u8 *ewram, u32 npcAddr, RomNpcCylinderPushFn pushFn, void *ctx)
{
    if (!ewram) {
        return;
    }
    if (pushFn) {
        u32 x = NpcArmLdr(ewram, npcAddr + 0x30u) + ((u32)((s32)(s8)NpcArmLdrb(ewram, npcAddr + 0x11u)) << 16);
        u32 y = NpcArmLdr(ewram, npcAddr + 0x34u) + ((u32)((s32)(s8)NpcArmLdrb(ewram, npcAddr + 0x12u)) << 16);
        u32 z = NpcArmLdr(ewram, npcAddr + 0x38u) + ((u32)((s32)(s8)NpcArmLdrb(ewram, npcAddr + 0x13u)) << 16);
        u32 r5 = ~NpcArmLdr(ewram, npcAddr + 0x4Cu);
        pushFn(x, y, z, 0x00001008u, 0u, r5, npcAddr + 0x58u, ctx);
    }
    NpcArmStr(ewram, npcAddr + 0x58u, 0u);
}

/* 0x080A8D2E (BM +0xC, cprep10 C): op 0x4A CameraShakeSet (pure EWRAM leaf) */
u32 RomGbaNpcOp4A_CameraShake(u8 *ewram, u32 slAddr, const u8 *code, u32 *ioPc)
{
    u32 cam;
    if (ewram && ew_ok(slAddr + 0x0Cu, 4u, 4u)) {
        cam = ew_r32(ewram, slAddr + 0x0Cu);
        if (ew_ok(cam, 0x10u, 4u)) {
            ew_w16(ewram, cam + 0x0Eu, (u16)code[1]);
            ew_w16(ewram, cam + 0x0Cu, RomNpcReadU16(code + 2u));
        }
    }
    *ioPc += 4u;
    return 1u;
}

/* --- cprep11 Part C: TournamentGetRound, 8 SpriteObj NPC wrappers, & A8E1E --- */

/* 0x08043F4C (cprep11 C2): TournamentGetRound (pure EWRAM leaf: 0x02006130 / 0x02001460) */
u32 RomGbaTournamentGetRound(const u8 *ewram, u32 tourId)
{
    u32 base;
    u32 i;
    if (!ewram || !ew_ok(0x02006130u + tourId, 1u, 1u)) {
        return 4u;
    }
    if (ew_r8(ewram, 0x02006130u + tourId) == 0u) {
        return 4u;
    }
    base = 0x02001460u + (tourId << 5);
    for (i = 0u; i < 8u; i++) {
        u32 ent = base + (i << 2);
        if (!ew_ok(ent, 2u, 1u)) {
            break;
        }
        if (ew_r8(ewram, ent) == 0x1Eu) {
            u8 flags = (u8)(ew_r8(ewram, ent + 1u) & 0x0Fu);
            u32 round = 0u;
            if (flags != 0u) {
                u32 bit = 4u;
                round = 3u;
                while (bit != 0u) {
                    if ((flags & bit) != 0u) {
                        break;
                    }
                    round--;
                    bit >>= 1;
                }
            }
            return round;
        }
    }
    return 0u;
}

static u32 NpcSpriteSubAddr(const u8 *ewram, u32 npcAddr)
{
    return npcAddr + ((u32)NpcArmLdrb(ewram, npcAddr + 2u) & 0xF0u);
}

/* 0x080A8A6E (BM +0xC, cprep11 C1): op 0x2B SetFlashColor (SpriteObj_SetFlashColor 0x08002F22) */
u32 RomGbaNpcOp2B_SetFlashColor(u8 *ewram, u32 npcAddr, const u8 *code, u32 *ioPc)
{
    u32 sp = NpcSpriteSubAddr(ewram, npcAddr);
    u16 col = RomNpcReadU16(code + 1u);
    if (ewram && ew_ok(sp + 0x1Au, 2u, 2u)) {
        ew_w16(ewram, sp + 0x1Au, col);
        ew_w8(ewram, sp + 3u, (u8)(ew_r8(ewram, sp + 3u) | 0x40u));
    }
    *ioPc += 3u;
    return 1u;
}

/* 0x080A8A7E (BM +0xC, cprep11 C1): op 0x2D SetMosaic (SpriteObj_DisableMosaic/SetMosaicHV) */
u32 RomGbaNpcOp2D_SetMosaic(u8 *ewram, u32 npcAddr, const u8 *code, u32 *ioPc)
{
    u32 sp = NpcSpriteSubAddr(ewram, npcAddr);
    if (ewram && ew_ok(sp + 0x14u, 2u, 1u)) {
        u8 h = code[1];
        u8 v = code[2];
        ew_w8(ewram, sp + 3u, (u8)(ew_r8(ewram, sp + 3u) & ~0x80u));
        if ((u32)h + (u32)v != 0u) {
            ew_w8(ewram, sp + 3u, (u8)(ew_r8(ewram, sp + 3u) | 0x80u));
            ew_w8(ewram, sp + 0x14u, (u8)((h & 0x0Fu) | ((v & 0x0Fu) << 4)));
        }
    }
    *ioPc += 3u;
    return 1u;
}

/* 0x080A8AA2 (BM +0xC, cprep11 C1): op 0x2F SetAffine [CALLS: Free/Alloc/SetAffine] */
u32 RomGbaNpcOp2F_SetAffine(const u8 *code, u32 *ioPc,
                            void (*setAffineFn)(u32 a0, u32 a1, u32 a2, void *ctx), void *ctx)
{
    if (setAffineFn) {
        setAffineFn((u32)code[1], (u32)code[2], (u32)code[3], ctx);
    }
    *ioPc += 4u;
    return 1u;
}

/* 0x080A8ABA (BM +0xC, cprep11 C1): op 0x30 FreeAffine [CALLS: SpriteObj_FreeAffine 0x08002DBE] */
u32 RomGbaNpcOp30_FreeAffine(u32 *ioPc, void (*freeAffineFn)(void *ctx), void *ctx)
{
    if (freeAffineFn) {
        freeAffineFn(ctx);
    }
    *ioPc += 1u;
    return 1u;
}

/* 0x080A8AC4 (BM +0xC, cprep11 C1): op 0x31 SetAlphaBlend (SpriteObj_Disable/EnableAlphaBlend) */
u32 RomGbaNpcOp31_SetAlphaBlend(u8 *ewram, u32 npcAddr, const u8 *code, u32 *ioPc)
{
    u32 sp = NpcSpriteSubAddr(ewram, npcAddr);
    if (ewram && ew_ok(sp + 0x0Eu, 2u, 2u)) {
        ew_w16(ewram, sp + 0x0Eu, (u16)(ew_r16(ewram, sp + 0x0Eu) & ~0x0400u));
        if (code[1] != 0u) {
            ew_w16(ewram, sp + 0x0Eu, (u16)(ew_r16(ewram, sp + 0x0Eu) | 0x0400u));
        }
    }
    *ioPc += 2u;
    return 1u;
}

/* 0x080A8CF0 (BM +0xC, cprep11 C1): op 0x46 SetMode2Bits (SpriteObj_ClearModeBits/SetMode2Bits) */
u32 RomGbaNpcOp46_SetMode2Bits(u8 *ewram, u32 npcAddr, const u8 *code, u32 *ioPc)
{
    u32 sp = NpcSpriteSubAddr(ewram, npcAddr);
    if (ewram && ew_ok(sp + 0x0Eu, 2u, 2u)) {
        ew_w16(ewram, sp + 0x0Eu, (u16)(ew_r16(ewram, sp + 0x0Eu) & ~0x0C00u));
        if (code[1] == 0u) {
            ew_w16(ewram, sp + 0x0Eu, (u16)(ew_r16(ewram, sp + 0x0Eu) | 0x0800u));
        }
    }
    *ioPc += 2u;
    return 1u;
}

/* 0x080A8D1A (BM +0xC, cprep11 C1): op 0x48 SetFlag3Bit5 (SpriteObj_SetFlag3Bit5 0x08003058) */
u32 RomGbaNpcOp48_SetFlag3Bit5(u8 *ewram, u32 npcAddr, u32 *ioPc)
{
    u32 sp = NpcSpriteSubAddr(ewram, npcAddr);
    if (ewram && ew_ok(sp + 3u, 1u, 1u)) {
        ew_w8(ewram, sp + 3u, (u8)(ew_r8(ewram, sp + 3u) | 0x20u));
    }
    *ioPc += 1u;
    return 1u;
}

/* 0x080A8D24 (BM +0xC, cprep11 C1): op 0x49 ResumeAnim (SpriteObj_ResumeAnim 0x08002EAC) */
u32 RomGbaNpcOp49_ResumeAnim(u8 *ewram, u32 npcAddr, u32 *ioPc)
{
    u32 sp = NpcSpriteSubAddr(ewram, npcAddr);
    if (ewram && ew_ok(sp + 2u, 1u, 1u)) {
        ew_w8(ewram, sp + 2u, (u8)(ew_r8(ewram, sp + 2u) & ~0x02u));
    }
    *ioPc += 1u;
    return 1u;
}

/* 0x080A8E1E (BM +0xC, cprep11 C3): NpcRestoreAfterTalk [CALLS UNHOOKED: IwramSpriteCall_632C_Obj 0x0800283C] */
void RomGbaNpcRestoreAfterTalk(u8 *ewram, u32 npcAddr, void (*spriteCall632CFn)(void *ctx), void *ctx)
{
    if (!ewram) {
        return;
    }
    NpcArmStrb(ewram, npcAddr + 8u, 4u);
    NpcArmStrb(ewram, npcAddr + 9u, NpcArmLdrb(ewram, npcAddr + 0x1Du));
    NpcArmStrb(ewram, npcAddr + 0x0Au, NpcArmLdrb(ewram, npcAddr + 0x1Eu));
    if ((NpcArmLdr(ewram, npcAddr + 0x60u) & 2u) == 0u) {
        RomGbaSpriteObjSetAnimIndexAlt(ewram, npcAddr, NpcArmLdrb(ewram, npcAddr + 0x14u));
        if (spriteCall632CFn) {
            spriteCall632CFn(ctx);
        }
    }
    NpcArmStrb(ewram, npcAddr + 0x18u, 0u);
}
