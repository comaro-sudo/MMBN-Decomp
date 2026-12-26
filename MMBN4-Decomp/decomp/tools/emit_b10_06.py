#!/usr/bin/env python3
"""Batch 10 task 6: tables the code reads directly, and leftovers of the same spans (unreached Thumb code,
unused literal-pool words, null pointer-table entries).

Every span is listed in SPANS with its layout; the comment names the layout, and the reader is in the
asm next to the label. Graphics, tilemaps, text and blobs with no known reader are not listed (they stay incrom).
The tool replaces the exact `incrom` line (plus, for a few spans, the neighbouring lines that decoded the
same bytes wrongly), checks RS == BM at the segment delta (pointer words excepted), adds a label for every
address inside a span that the asm refers to, and is a no-op on a second run.
Needs capstone (the decomp venv). Claude, 2026-12-25. Run from decomp/: python3 tools/emit_b10_06.py
"""
from pathlib import Path
import re
import struct

import sys

from capstone import CS_ARCH_ARM, CS_MODE_THUMB, Cs

DECOMP = Path(__file__).resolve().parents[1]
B = 0x08000000
rs = (DECOMP / "../roms/bn4_rs_us.gba").read_bytes()
bm = (DECOMP / "../roms/bn4_bm_us.gba").read_bytes()
md = Cs(CS_ARCH_ARM, CS_MODE_THUMB)
sys.path.insert(0, str(DECOMP / "tools"))
import emit_npc_scripts as npc  # noqa: E402


def U8(*rows):
    return ("u8", rows)


def U16(*rows):
    return ("u16", rows)


def S16(*rows):
    return ("s16", rows)


def U32(*rows):
    return ("u32", rows)


def PAD(n):
    return ("pad", n)


def CODE(n):
    return ("code", n)


def PANELS(n):
    return ("panels", n)


def REC(macro, fmt, n):
    return ("rec", macro, fmt, n)


def each(n, w):
    return [w] * n


PTR4 = [U32(1)]
NUL = [("null", 1)]
W = [U32(1)]


def POOL(n, pad=True):
    return ([PAD(2)] if pad else []) + [U32(*each(n, 1))]


TILE12 = [U8(12)]

# (segment, RS address, size): (description, [items])
SPANS = {}


def S(seg, addr, size, desc, items, **kw):
    SPANS[(seg, addr)] = (size, desc, items, kw)


# code_00
S("code_00", 0x08002770, 8, "window-box BG register offsets", [U8(4, 4)])
S("code_00", 0x08003284, 20, "struct template words", [U32(1, 4)])
S("code_00", 0x080032A4, 4, "struct template word", W)
S("code_00", 0x080032B4, 4, "struct template word", W)
S("code_00", 0x08006A68, 4, "pointer to LZ77 graphics", PTR4)
S("code_00", 0x08006AD4, 22, "{u16 offset, u16 value} writes, ended by offset 0xFF", [U16(2, 2, 2, 2, 2, 1)])
S("code_00", 0x08006AEA, 26, "{u16 offset, u16 value} writes, ended by offset 0xFF", [U16(2, 2, 2, 2, 2, 2, 1)])
S("code_00", 0x0800EF4C, 16, "4 words copied to two buffers", [U32(4)])
S("code_00", 0x0800FAC8, 8, "panel offset list", [PANELS(1), PAD(3)])
# code_01
S("code_01", 0x0801E964, 8, "3-byte lists (pointer table dat_0801E954; the first bytes were a bogus .4byte)",
  [U8(3, 3, 3), PAD(3)], start=0x0801E960, before=[".4byte 0x080F0804"])
for a in (0x08015A0C, 0x08016680, 0x0801DE68):
    S("code_01", a, 4, "pointer to graphics data", PTR4)
# code_02
S("code_02", 0x08021448, 40, "unused literal-pool pointer and its words", [U32(1), U32(*each(9, 1))])
S("code_02", 0x08021950, 4, "pointer to graphics data", PTR4)
S("code_02", 0x08022A9C, 16, "u16 per chip class (indexed by chip record byte 8), and 6 bytes left incrom",
  [U16(5), ("raw", 6)])
S("code_02", 0x08024FF4, 8, "panel offset list", [PANELS(1), PAD(3)])
S("code_02", 0x080258E4, 8, "two 7-byte lists (pointers dat_080258D4/D8; the first words were bogus .word lines)",
  [U8(7, 7), PAD(2)], start=0x080258DC, before=[".word 0x623C1600", ".word 0x0ED2AE88"])
S("code_02", 0x08025958, 4, "size word of the load list above", W)
for a in (0x08026928, 0x08027590, 0x08027788, 0x080291A0, 0x08029284, 0x08029DA8, 0x08029DFC, 0x08029EA4):
    S("code_02", a, 4, "null pointer-table entry", NUL)
S("code_02", 0x08029514, 48, "u8 rows of 24 (indexed [r5+5] + 24 * r0)", [U8(24, 24)])
S("code_02", 0x08029A50, 8, "VRAM destinations", [U32(2)])
S("code_02", 0x08029A68, 8, "u32 BG register values", [U32(2)])
S("code_02", 0x0802A1EC, 10, "u16 key list ended by 0xFFFF", [U16(5)])
S("code_02", 0x0802D1F4, 16, "u8 menu-sprite id per [r5+3]", [U8(12), PAD(4)])
S("code_02", 0x0802DEF4, 8, "u8 base index per map group", [U8(6), PAD(2)])
S("code_02", 0x0802DF00, 24, "u8 base index per internet map group", [U8(21), PAD(3)])
S("code_02", 0x0802E3F8, 8, "menu sprite list (sub_08053F8C)", [("ms4", 1)])
S("code_02", 0x0802EA60, 56, "menu sprite list (sub_08031710) and u8 lists of dat_0802EA80../EA88.. tables",
  [("ms8", 3), U8(1, 2, 3), PAD(2), U8(1, 2, 3), PAD(2), U8(1, 2, 3), PAD(2)])
S("code_02", 0x0802EE84, 8, "menu sprite list (sub_08053F8C)", [("ms4", 1)])
S("code_02", 0x0802F5C4, 8, "VRAM destinations", [U32(2)])
S("code_02", 0x0802FA38, 8, "u8 lists (pointer table dat_0802FA2C)", [U8(1, 2, 3), PAD(2)])
S("code_02", 0x0802FA74, 12, "u8 rows (dat_0802FA74, dat_0802FA78)", [U8(4, 6), PAD(2)])
S("code_02", 0x08030D8A, 10, "unused literal-pool words", POOL(2))
S("code_02", 0x08031628, 8, "unused literal-pool words", POOL(2, False))
S("code_02", 0x08032774, 16, "u16 per [r5+0xD]", [U16(7), PAD(2)])
S("code_02", 0x08032924, 8, "menu sprite list (sub_08053F8C)", [("ms4", 1)])
S("code_02", 0x08032DA8, 20, "u16 positions", [U16(8, 2)])
S("code_02", 0x08032DE6, 14, "unused literal-pool words", POOL(3))
S("code_02", 0x08033558, 8, "unused literal-pool words", POOL(2, False))
S("code_02", 0x080339EE, 14, "unused literal-pool words", POOL(3))
S("code_02", 0x080341E0, 8, "u16 per r6", [U16(4)])
S("code_02", 0x0803433C, 28, "u8 ids searched for r0", [U8(14, 14)])
S("code_02", 0x08034358, 56, "{u8, u8} pairs indexed by the id's position", [U8(*each(28, 2))])
S("code_02", 0x08034794, 16, "u16 y positions", [U16(8)])
S("code_02", 0x080347CA, 18, "unused literal-pool words", POOL(4))
S("code_02", 0x08034998, 8, "chip codes (sub_0803495C)", [("chip", 4)])
S("code_02", 0x08034A78, 8, "soul event flags, 0xFF-ended", [U8(7), PAD(1)])
S("code_02", 0x08034C60, 8, "u16 key masks", [U16(4)])
# code_03
S("code_03", 0x080351D0, 8, "u8 per value of [0x0200A448]", [U8(5), PAD(3)])
S("code_03", 0x080365F4, 16, "u8 rows of 5 (indexed 5 * [r5+0xD])", [U8(5, 5, 5), PAD(1)])
S("code_03", 0x08036D10, 84, "0x54 bytes copied as halfwords", [U16(*each(7, 6))])
S("code_03", 0x0803A1F6, 10, "unused literal-pool words", POOL(2))
S("code_03", 0x0803A4AE, 22, "unused literal-pool words and their table", [PAD(2), U32(1, 1), U32(3)])
S("code_03", 0x0803AA50, 28, "pointer and id list", [U32(1), U8(24)])
S("code_03", 0x0803AA98, 12, "u32 RNG moduli", [U32(3)])
S("code_03", 0x0803AAA4, 24, "u8 ids", [U8(24)])
S("code_03", 0x0803B100, 12, "u32 per [r5+0x20]", [U32(3)])
S("code_03", 0x0803B1EC, 8, "u32 per r7", [U32(2)])
S("code_03", 0x0803B2CC, 8, "u32 per r7", [U32(2)])
S("code_03", 0x0803B416, 26, "unused literal-pool pointer and u8 list", [PAD(2), U32(1), U8(17), PAD(3)])
S("code_03", 0x0803BA90, 12, "u8 tile offsets", TILE12)
S("code_03", 0x0803BFA8, 20, "u8 tile offsets", [U8(20)])
S("code_03", 0x0803CF9C, 8, "VRAM destinations", [U32(2)])
S("code_03", 0x0803D180, 20, "u32 byte counts", [U32(5)])
S("code_03", 0x0803D4D4, 16, "u32 per r7", [U32(4)])
S("code_03", 0x0803E876, 10, "unused literal-pool words", POOL(2))
S("code_03", 0x0803E8CC, 8, "VRAM destinations", [U32(2)])
S("code_03", 0x0803F018, 4, "unused literal-pool pointer", PTR4)
S("code_03", 0x0803FD98, 4, "unused literal-pool pointer", PTR4)
for a in (0x0803F698, 0x0803F93C, 0x0803FA84, 0x0803FBC0, 0x080402E8, 0x08040550):
    S("code_03", a, 12, "u8 tile offsets", TILE12)
S("code_03", 0x0803F9A8, 8, "u8 ids", [U8(6), PAD(2)])
S("code_03", 0x0803FBCC, 12, "u8 ids", [U8(12)])
S("code_03", 0x08040E0C, 36, "u8 tile offsets, 3 rows of 12", [U8(12, 12, 12)])
for a in (0x08040E30, 0x08041190):
    S("code_03", a, 24, "u8 ids", [U8(24)])
S("code_03", 0x08043554, 52, "u32 per r7 (copy sizes)", [U32(13)])
S("code_03", 0x0804358C, 4, "pointer to graphics data", PTR4)
S("code_03", 0x080435A4, 4, "pointer to graphics data", PTR4)
S("code_03", 0x080435C4, 8, "VRAM destinations", [U32(2)])
S("code_03", 0x080435D0, 52, "u32 per r7 (DMA sources)", [U32(13)])
S("code_03", 0x08043640, 52, "u32 per r7 (DMA sizes)", [U32(13)])
S("code_03", 0x0804367C, 8, "u32 per r7", [U32(2)])
S("code_03", 0x080436C8, 12, "u16 ids compared with [sl+0x40]+4", [U16(6)])
S("code_03", 0x08043F20, 16, "{u8, u8} pairs", [U8(*each(8, 2))])
S("code_03", 0x08044050, 8, "soul pairs (pointer table BN4_TOURNAMENT_SOUL_PAIRS)", [U8(2, 2, 2), PAD(2)])
S("code_03", 0x08044214, 24, "0xFF-ended entrant lists (BN4_TOURNAMENT_ENTRANTS), and 9 bytes left incrom",
  [U8(5, 5, 5), ("raw", 9)])
S("code_03", 0x08044284, 8, "0xFF-ended id lists", [U8(3, 3, 2)])
S("code_03", 0x080442E4, 8, "0xFF-ended id lists", [U8(3, 2, 3)])
S("code_03", 0x080447DC, 32, "BN4_OPPONENT_BATTLES: u8 battle ids", [U8(18, 12), PAD(2)])
S("code_03", 0x08044B4C, 12, "u8 per r2", [U8(12)])
S("code_03", 0x080454C0, 22, "u16 prize values", [U16(11)])
S("code_03", 0x080454D6, 14, "u8 per [r5+0xD]", [U8(11), PAD(3)])
S("code_03", 0x08045528, 24, "u16 secret chip ids", [U16(12)])
S("code_03", 0x080455A8, 24, "u16 secret chip ids", [U16(12)])
S("code_03", 0x08046D94, 8, "u8 values", [U8(8)])
S("code_03", 0x08046E40, 28, "u8 indexes (times 2)", [U8(25), PAD(3)])
S("code_03", 0x08046F0C, 28, "u8 indexes (times 2)", [U8(25), PAD(3)])
S("code_03", 0x08048144, 20, "u16 bit masks", [U16(10)])
for a in (0x08048164, 0x08048174, 0x08048184, 0x08048194, 0x080481A4):
    S("code_03", a, 4, "word ending a record of three pointers", W)
S("code_03", 0x08048C80, 4, "size word of the load list above", W)
S("code_03", 0x08048C8C, 4, "end of the load list above", W)
S("code_03", 0x0804CF90, 16, "u8 weights of sub_0804DB6C (the Chip Trader pools point into this block)",
  [U8(2, 2, 4, 6), PAD(2)])
for a in (0x0804DE0C, 0x0804DE18, 0x0804DE24, 0x0804DE30):
    S("code_03", a, 4, "Chip Trader pool key (group << 8 | map)", W)
S("code_03", 0x0804E044, 8, "u32 offsets", [U32(2)])
S("code_03", 0x0804E04C, 12, "u32 offsets", [U32(3)])
S("code_03", 0x0804E0CC, 8, "u16 values copied to [sl+0x2C]+0x68", [U16(4)])
S("code_03", 0x0804E33C, 12, "u32 OAM attribute words", [U32(3)])
S("code_03", 0x0804E34C, 12, "u32 per r7", [U32(3)])
S("code_03", 0x0804E4A8, 8, "u16 values copied to [r5+0x68]", [U16(4)])
S("code_03", 0x0804E518, 12, "{u8 threshold, u8 value} pairs (MapGetDialogueArchive)", [U8(2, 2, 2, 2, 2), PAD(2)])
S("code_03", 0x0804E5E4, 44, "0xFF-ended frame lists", [U8(19, 25)])
S("code_03", 0x0804E7B4, 20, "0xFF-ended frame list", [U8(19), PAD(1)])
S("code_03", 0x0804ED0C, 12, "u8 script command lengths", [U8(10), PAD(2)])
S("code_03", 0x0804EDCC, 8, "u16 key masks", [U16(4)])
# code_04
S("code_04", 0x0804F4FC, 48, "u8 script command lengths", [U8(*each(3, 16))])
S("code_04", 0x0804F5E4, 8, "u8 script command lengths", [U8(8)])
S("code_04", 0x0804F848, 8, "u8 script command lengths", [U8(5), PAD(3)])
S("code_04", 0x0804F92C, 8, "u8 script command lengths", [U8(6), PAD(2)])
S("code_04", 0x0804FA70, 28, "u32 script command lengths", [U32(7)])
S("code_04", 0x0804FFD8, 8, "u8 script command lengths", [U8(5), PAD(3)])
S("code_04", 0x08050134, 48, "u32 script command lengths", [U32(12)])
S("code_04", 0x08050184, 8, "null pointer-table entries", [("null", 2)])
S("code_04", 0x08050564, 12, "u8 script command lengths", [U8(9), PAD(3)])
S("code_04", 0x080505E4, 16, "{u32, u32} rows indexed by script byte 4", [U32(2, 2)])
S("code_04", 0x080506C8, 12, "u8 script command lengths", [U8(11), PAD(1)])
S("code_04", 0x08050B3C, 20, "unreached script-command tail, its pool word and length table",
  [CODE(10), PAD(2), U32(1), U8(4)])
S("code_04", 0x08050ED4, 16, "u8 rows of 4", [U8(4, 4, 4, 4)])
S("code_04", 0x08050F54, 8, "u16 event flags", [U16(3), PAD(2)])
S("code_04", 0x08050F9C, 52, "4-byte records indexed by r4", [U8(*each(13, 4))])
S("code_04", 0x080523A8, 24, "{u8 id, u8 value} pairs, ended by 0xFF", [U8(*each(12, 2))])
S("code_04", 0x08053A68, 56, "8-byte sprite records {u32 attr, u8, u8, u8, u8}", [("rec53a", 7)])
# code_04d
S("code_04d", 0x08069560, 4, "unreached `mov pc, lr` stubs", [CODE(4)])
S("code_04d", 0x0806DCC0, 12, "3 words passed to sub_080B13D0", [U32(3)])
S("code_04d", 0x0806DDC8, 92, "two NPC scripts; the first word of the old ptr table was the last npc_call's target",
  [("npc", 96), ("ptrtab", 3)], total_size=108,
  after=["@ ptr table 0x0806DE24..0x0806DE34 (4 entries)", ".4byte dat_080A8EE8", ".4byte dat_0806DE4B",
         ".4byte dat_0806DE56", ".4byte dat_0806DE61"])
# code_05
S("code_05", 0x08077398, 6, "`mov pc, lr` stubs (pointer table above)", [CODE(6)])
S("code_05", 0x0807CC68, 6, "`mov pc, lr` stubs (pointer table above)", [CODE(6)])
S("code_05", 0x08089858, 4, "pointer to graphics data", PTR4)
S("code_05", 0x080899C8, 12, "u16 event flags", [U16(6)])
S("code_05", 0x080899D8, 8, "u16 event flags (0xFFFF = none)", [U16(3), PAD(2)])
S("code_05", 0x08089ABC, 4, "pointer to graphics data", PTR4)
S("code_05", 0x08089B48, 28, "NPC list pointer and unreached callbacks", [U32(1), CODE(24)])
S("code_05", 0x08089C44, 16, "u16 event flags and an unreached callback", [U16(2), CODE(12)])
S("code_05", 0x08089EB8, 8, "u16 event flags", [U16(4)])
S("code_05", 0x0808A074, 8, "u16 event flags", [U16(4)])
S("code_05", 0x080945C0, 12, "u8 rows of 4 (indexed 4 * [r5+7])", [U8(4, 4, 4)])
S("code_05", 0x08094642, 10, "unused literal-pool words", POOL(2))
# code_06
S("code_06", 0x08094A2C, 8, "unused literal-pool words", POOL(2, False))
S("code_06", 0x08094BCA, 10, "unused literal-pool words", POOL(2))
S("code_06", 0x08094C64, 45, "16-byte rows {s32 x, y, z, facing} (the 3 padding bytes end the last one)",
  [U32(4, 4, 4)], after=[".fill 3, 1, 0   @ alignment padding before the camera script"], total_size=48)
S("code_06", 0x080973F2, 6, "unused literal-pool word", POOL(1))
S("code_06", 0x0809EC9C, 24, "fixed-point {x, y} pairs", [U32(2, 2, 2)])
S("code_06", 0x0809F788, 20, "{s8, s8} pairs picked by WeightedRandomIndex", [U8(*each(10, 2))])
S("code_06", 0x080A2C78, 24, "unreached branch of this function", [CODE(24)])
S("code_06", 0x080A30FC, 48, "24-byte records indexed by [r5+4] (positions, then 6 bytes)",
  [S16(9), U8(6), S16(9), U8(6)])
S("code_06", 0x080A3C6C, 20, "load list {source (bit 31: uncompressed), size}, 0-ended (sub_080259B0)",
  [("load", 2), U32(1)])
S("code_06", 0x080A588C, 8, "size word and end of the load list above", [U32(1, 1)])
S("code_06", 0x080A6800, 14, "unreached code and the d-pad direction table dat_080A67FE",
  [CODE(4), U8(16)], start=0x080A67FA, before=[".hword 0x2000", ".word 0x0300E7F4"])
S("code_06", 0x080A680E, 26, "d-pad direction table, and 10 bytes left incrom", [U8(16), ("raw", 10)])
S("code_06", 0x080A838E, 6, "unused literal-pool word", POOL(1))
S("code_06", 0x080AE8F8, 24, "static prop record (sub_080AE93C)", [("prop18", 1)])
# code_07
S("code_07", 0x080B0C54, 24, "6-byte records: 3 event flags", [REC("flag_rec3", "HHH", 4)])
S("code_07", 0x080B0F8C, 40, "8-byte records: 3 event flags and a u16", [REC("flag_rec4", "HHHH", 5)])
S("code_07", 0x080B31B0, 48, "8-byte records: 4 event flags", [REC("flag_rec4", "HHHH", 6)])
S("code_07", 0x080B330C, 18, "6-byte records: 3 event flags", [REC("flag_rec3", "HHH", 3)])
S("code_07", 0x080B3204, 4, "null pointer-table entry", NUL)
S("code_07", 0x080B4578, 8, "panel step list (sub_080B4598)", [U8(*each(4, 2))])
S("code_07", 0x080B4590, 8, "panel step list (sub_080B4598)", [U8(*each(4, 2))])
S("code_07", 0x080B5252, 20, "unreached branch of this function", [CODE(20)])
S("code_07", 0x080B5FF0, 8, "unused literal-pool words", POOL(2, False))
S("code_07", 0x080B6814, 4, "null pointer-table entry", NUL)
S("code_07", 0x080B6E30, 12, "u8 wait times, 3 lists of 4", [U8(4, 4, 4)])
S("code_07", 0x080B7638, 30, "unreached branch of this function", [CODE(30)],
  ext_label=(0x080B7658, 2, ".word dat_080B73BC"))
S("code_07", 0x080B7824, 14, "function pointer table and its function", [("fn", 0x080B7828), CODE(10)])
S("code_07", 0x080B9298, 10, "pointer to a 0-ended u16 list (sub_080B94A8)", [U32(1), U16(3)])
S("code_07", 0x080B96B8, 12, "panel offset lists", [PANELS(1), PAD(3)])
S("code_07", 0x080B9E78, 9, "panel offset list", [PANELS(1)])
S("code_07", 0x080B9E98, 8, "panel offset list", [PANELS(1), PAD(3)])
S("code_07", 0x080BA728, 18, "u8 wait times, 3 lists of 6", [U8(6, 6, 6)])
S("code_07", 0x080BAE44, 8, "4 u16 passed to sub_080BAF3E", [U16(4)])
S("code_07", 0x080BAE50, 8, "4 u16 passed to sub_080BAF3E", [U16(4)])
S("code_07", 0x080BD648, 8, "panel offset list", [PANELS(1), PAD(3)])
S("code_07", 0x080BFCEC, 12, "panel offset lists", [PANELS(1), PAD(3)])
S("code_07", 0x080C069C, 8, "panel offset list", [PANELS(1), PAD(3)])
S("code_07", 0x080C1DB4, 13, "panel offset list", [PANELS(1)])
S("code_07", 0x080C1E58, 8, "panel offset list", [PANELS(1), PAD(1)])
S("code_07", 0x080C1ED4, 8, "panel offset list", [PANELS(1), PAD(1)])
S("code_07", 0x080C48B8, 8, "panel offset list", [PANELS(1), PAD(3)])
S("code_07", 0x080C4B7C, 12, "panel offset lists", [PANELS(1), PAD(3)])
S("code_07", 0x080CDD58, 12, "panel offset lists (pointer table dat_080CDD4C)", [PANELS(3), PAD(1)])
S("code_07", 0x080CE088, 28, "4-byte records indexed by [r5+4]", [U8(*each(7, 4))])
S("code_07", 0x080CF4C2, 18, "unreached function tail", [CODE(18)])
S("code_07", 0x080CF988, 24, "unreached branch of this function", [CODE(24)])
S("code_07", 0x080CFB8C, 36, "{u8, u8, u16} records indexed by [r5+4]", [REC("rec_bbh", "BBH", 9)])
S("code_07", 0x080CFF70, 16, "panel offset lists (pointer table dat_080CFF64)", [PANELS(3), PAD(1)])
# code_08
S("code_08", 0x080D013C, 18, "6-byte kind records (BN4_T3_1A_KINDS)", [U8(6, 6, 6)])
S("code_08", 0x080D0A60, 20, "6-byte kind records (BN4_T3_1E_KINDS)", [U8(6, 6, 6), PAD(2)])
S("code_08", 0x080D2CB8, 16, "panel offset lists (pointer table dat_080D2CAC)", [PANELS(3), PAD(3)])
S("code_08", 0x080D2E94, 34, "u32 speeds per [r5+4], then a pointer and its u8 list",
  [U32(6), U32(1), U8(6)])
S("code_08", 0x080D2F4C, 16, "panel offset lists (pointer table dat_080D2F40)", [PANELS(3), PAD(3)])
S("code_08", 0x080D31BC, 48, "4 panel flag words, then 4 panel offset lists (pointer table dat_080D31AC)",
  [U32(4), PANELS(4), PAD(2)])
S("code_08", 0x080D391C, 12, "unreached function body", [CODE(12)])
S("code_08", 0x080D534E, 58, "unreached part of sub_080D5334", [CODE(58)])
for a, n in ((0x080D5812, 10), (0x080D74B0, 12), (0x080D75FE, 14), (0x080D869A, 18), (0x080D9916, 10),
             (0x080D9D64, 12), (0x080DA09E, 12), (0x080DDEEA, 18), (0x080DEC74, 12),
             (0x080E593C, 8), (0x080EFF2C, 8)):
    S("code_08", a, n, "unreached code", [CODE(n)])
S("code_08", 0x080DAD3A, 18, "unreached code", [CODE(18)],
  ext_label=(0x080DAD54, 4, "bl sub_08012D62"))
S("code_08", 0x080D9F88, 24, "{u16 start, u16 end} timer windows, 2 lists of 3 (pointer table dat_080D9F80)",
  [U16(*each(6, 2))])
S("code_08", 0x080DDEBE, 10, "unused literal-pool words", POOL(2))
S("code_08", 0x080DF324, 14, "u8 lists (pointer table dat_080DF318)", [U8(6, 2, 6)])
S("code_08", 0x080E1BD8, 4, "pointer to graphics data", PTR4)
S("code_08", 0x080E1D68, 4, "unused literal-pool pointer", PTR4)
S("code_08", 0x080E8896, 14, "unused literal-pool words", POOL(3))
S("code_08", 0x080ECA86, 10, "unused literal-pool pointer and u8 list", [PAD(2), U32(1), U8(3), PAD(1)])
S("code_08", 0x080ECDE4, 12, "unused literal-pool words", POOL(3, False))
S("code_08", 0x080EF77B, 37, "u8 values (indexed like dat_080EF770) and an unreached function",
  [U8(11), PAD(2), CODE(24)])
# code_09
S("code_09", 0x080F2816, 14, "unused literal-pool words", POOL(3))
S("code_09", 0x08104362, 26, "u8 per r6", [U8(17), PAD(8), U8(1)])
S("code_09", 0x081052FA, 14, "unused literal-pool words", POOL(3))
S("code_09", 0x0810539E, 14, "unused literal-pool words", POOL(3))
S("code_09", 0x0810572C, 8, "unused literal-pool words", POOL(2, False))
S("code_09", 0x08106B9E, 10, "unused literal-pool words", POOL(2))
S("code_09", 0x08109B12, 10, "unused literal-pool words", POOL(2))

# ---------------------------------------------------------------------------------------------------------
INC = re.compile(r"^\s*incrom\s+0x([0-9A-Fa-f]+),\s*0x([0-9A-Fa-f]+)\s*$")
files = {p.stem: p.read_text(encoding="utf-8") for p in sorted((DECOMP / "asm").glob("*.s"))}
alltext = "\n".join(files.values())
defined = set(re.findall(r"^(\w+):", alltext, re.M))
referenced = {int(a, 16) for a in re.findall(r"\b(?:dat|sub)_(08[0-9A-F]{6})\b", alltext)}


class Ctx:
    def __init__(self, seg, delta):
        self.seg, self.delta, self.outside = seg, delta, ()

    def same(self, a, n):
        o = a - B
        assert rs[o:o + n] == bm[o + self.delta:o + self.delta + n], f"RS != BM at {a:08X}+{n}"


def ru(a, n):
    return int.from_bytes(rs[a - B:a - B + n], "little")


def ptr(v):
    for p in ("sub_", "dat_"):
        if f"{p}{v:08X}" in defined:
            return f"{p}{v:08X}"
    if v & 1 and f"sub_{v - 1:08X}" in defined:
        return f"sub_{v - 1:08X}"
    return f"dat_{v:08X}"


def word(c, a):
    v = ru(a, 4)
    vb = int.from_bytes(bm[a - B + c.delta:a - B + c.delta + 4], "little")
    if B <= v < B + 0x800000:
        assert B <= vb < B + 0x800000, f"pointer only in RS at {a:08X}"
        return ptr(v)
    if (v & 0x7FFFFFFF) >= B and (v & 0x7FFFFFFF) < B + 0x800000 and v != vb:
        return f"0x{v:08X} + 0x{(vb - v) & 0xFFFFFFFF:X} * VERSION_BM"
    assert v == vb, f"RS != BM word at {a:08X}"
    return f"0x{v:08X}"


def code(c, a, n, out, new_labels):
    end = a + n
    q = a
    while q < end:
        hw = ru(q, 2)
        ins = next(md.disasm(rs[q - B:q - B + 4], q), None)
        assert ins, f"no instruction at {q:08X}"
        m, ops, size = ins.mnemonic, ins.op_str, ins.size
        assert q + size <= end, f"instruction crosses the span end at {q:08X}"
        if m != "bl":
            c.same(q, size)
        if hw == 0x0000:
            line = ".hword 0x0000   @ padding"
        elif hw & 0xFE00 == 0x1C00 and (hw >> 6) & 7 == 0:
            line = f".hword 0x{hw:04X}   @ {m} {ops}"
        elif m == "bl":
            t = int(ops[1:], 16)
            line = f"bl {ptr(t)}"
        elif m.startswith("b") and ops.startswith("#"):
            t = int(ops[1:], 16)
            lab = f"_{t:08X}"
            if lab not in defined:
                if t not in c.outside:
                    assert a <= t < end, f"branch from {q:08X} to unlabelled {t:08X}"
                    new_labels.add(t)
            line = f"{m} {lab}"
        elif m == "ldr" and "[pc" in ops:
            imm = int(ops.split("#")[1].rstrip("]"), 0)
            t = ((q + 4) & ~3) + imm
            lab = f"_{t:08X}"
            if lab not in defined and t not in c.outside:
                new_labels.add(t)
            line = f"ldr {ops.split(',')[0]}, {lab}"
        else:
            line = f"{m} {ops}".rstrip()
        out.append((q, "    " + line))
        q += size


def emit(c, start, size, items):
    out, new_labels = [], set()
    a = start
    end = start + size

    def row(macro, vals, nbytes):
        nonlocal a
        out.append((a, f"    {macro} {', '.join(vals)}"))
        a += nbytes

    for it in items:
        kind = it[0]
        if kind in ("u8", "u16", "s16"):
            width = 1 if kind == "u8" else 2
            macro = {"u8": "byte_row", "u16": "u16_row", "s16": "s16_row"}[kind]
            for n in it[1]:
                o = a - B
                if rs[o:o + n * width] != bm[o + c.delta:o + c.delta + n * width]:
                    assert kind == "u8", f"version-specific {kind} row at {a:08X}"
                    both = ", ".join(f"0x{v:02X}" for v in bm[o + c.delta:o + c.delta + n])
                    mine = ", ".join(f"0x{v:02X}" for v in rs[o:o + n])
                    out.append((a, f"    .if VERSION_BM\n    byte_row {both}\n    .else\n    byte_row {mine}\n    .endif"))
                    a += n
                    continue
                # split a row where the asm refers to an address inside it
                cuts = [0] + [i for i in range(1, n) if a + i * width in referenced] + [n]
                for i, j in zip(cuts, cuts[1:]):
                    vals = []
                    for k in range(j - i):
                        v = ru(a + k * width, width)
                        if kind == "s16":
                            vals.append(str(v - 0x10000 if v & 0x8000 else v))
                        else:
                            vals.append(f"0x{v:0{2 * width}X}")
                    row(macro, vals, (j - i) * width)
        elif kind == "u32":
            for n in it[1]:
                cuts = [0] + [i for i in range(1, n) if a + i * 4 in referenced] + [n]
                for i, j in zip(cuts, cuts[1:]):
                    row(".4byte", [word(c, a + 4 * k) for k in range(j - i)], 4 * (j - i))
        elif kind == "pad":
            n = it[1]
            if n:
                c.same(a, n)
                assert rs[a - B:a - B + n] == bytes(n), f"padding not zero at {a:08X}"
                out.append((a, f"    .fill {n}, 1, 0   @ padding"))
                a += n
        elif kind == "null":
            c.same(a, 4 * it[1])
            assert rs[a - B:a - B + 4 * it[1]] == bytes(4 * it[1])
            row("null_ptrs", [str(it[1])], 4 * it[1])
        elif kind == "panels":
            for _ in range(it[1]):
                while rs[a - B] != 0x7F:
                    c.same(a, 2)
                    dx, dy = struct.unpack_from("<bb", rs, a - B)
                    assert abs(dx) <= 8 and abs(dy) <= 8, f"not a panel offset at {a:08X}"
                    row("panel_offset", [str(dx), str(dy)], 2)
                c.same(a, 1)
                out.append((a, "    panel_offset_end"))
                a += 1
        elif kind == "npc":
            stop = a + it[1]
            fresh = True
            while a < stop:
                r = npc.format_instr(rs, bm, a, c.delta)
                assert r and a + r[0] <= stop, f"not an npc op at {a:08X}"
                if fresh:
                    out.append((a, f"    @ npc script 0x{a:08X}"))
                out.append((a, r[1]))
                fresh = npc.NPC_SPEC[rs[a - B]][3] or rs[a - B] == 0x36
                a += r[0]
        elif kind == "ptrtab":
            out.append((a, f"    @ ptr table 0x{a:08X}..0x{a + 4 * it[1]:08X} ({it[1]} entries)"))
            for _ in range(it[1]):
                row(".4byte", [word(c, a)], 4)
        elif kind == "code":
            code(c, a, it[1], out, new_labels)
            a += it[1]
        elif kind == "fn":
            t = it[1]
            assert ru(a, 4) == t + 1
            out.append((a, f"    .4byte sub_{t:08X}"))
            a += 4
            out.append((a, f"\n    .global sub_{t:08X}\n    .thumb_func\nsub_{t:08X}:"))
        elif kind == "raw":
            out.append((a, f"    incrom 0x{a - B:X}, 0x{it[1]:X}"))
            a += it[1]
        elif kind == "chip":
            c.same(a, 2 * it[1])
            for _ in range(it[1]):
                v = ru(a, 2)
                row("chip_code", [f"0x{v & 0x1FF:X}", f"0x{v >> 9:X}"], 2)
        elif kind in ("ms4", "ms8"):
            w = 4 if kind == "ms4" else 8
            for _ in range(it[1]):
                c.same(a, w)
                if w == 4:
                    k, i, p = struct.unpack_from("<BBH", rs, a - B)
                    row("menu_sprite4", [f"0x{k:02X}", f"0x{i:02X}", f"0x{p:04X}"], 4)
                else:
                    k, i, u = struct.unpack_from("<BBH", rs, a - B)
                    row("menu_sprite8", [f"0x{k:02X}", f"0x{i:02X}", f"0x{u:04X}", word(c, a + 4)], 8)
            c.same(a, w)
            assert rs[a - B:a - B + w] == b"\xff" * w, f"menu sprite list not ended at {a:08X}"
            out.append((a, f"    menu_sprite{w}_end"))
            a += w
        elif kind == "rec":
            _, macro, fmt, n = it
            for _ in range(n):
                sz = struct.calcsize("<" + fmt)
                c.same(a, sz)
                vals = struct.unpack_from("<" + fmt, rs, a - B)
                row(macro, [f"0x{v:0{2 * struct.calcsize('<' + f)}X}" for v, f in zip(vals, fmt)], sz)
        elif kind == "rec53a":
            for _ in range(it[1]):
                c.same(a, 8)
                row(".4byte", [f"0x{ru(a, 4):08X}"], 4)
                row("byte_row", [f"0x{b:02X}" for b in rs[a - B:a - B + 4]], 4)
        elif kind == "load":
            for _ in range(it[1]):
                v = ru(a, 4)
                vb = int.from_bytes(bm[a - B + c.delta:a - B + c.delta + 4], "little")
                out.append((a, f"    ptr_v 0x{v:08X}, 0x{vb:08X}"))
                a += 4
                row(".4byte", [word(c, a)], 4)
        elif kind == "prop18":
            c.same(a, 24)
            kind_, idx = rs[a - B], rs[a - B + 1]
            h = [ru(a + 2 + 2 * k, 2) for k in range(3)]
            row("byte_row", [f"0x{kind_:02X}", f"0x{idx:02X}"], 2)
            row("u16_row", [f"0x{v:04X}" for v in h], 6)
            row("u16_row", [f"0x{ru(a, 2):04X}"], 2)
            row("s16_row", [str(struct.unpack_from('<h', rs, a - B + 2 * k)[0]) for k in range(3)], 6)
            row("s16_row", [str(struct.unpack_from('<h', rs, a - B + 2 * k)[0]) for k in range(3)], 6)
            row("byte_row", [f"0x{b:02X}" for b in rs[a - B:a - B + 2]], 2)
        else:
            raise AssertionError(kind)
    assert a == end, f"{start:08X}: items cover 0x{a - start:X} of 0x{size:X}"
    # labels: branch/literal targets inside, and every address the asm refers to
    starts = {addr for addr, _ in out}
    want = set(new_labels) | {r for r in referenced if start < r < end and f"dat_{r:08X}" not in defined
                              and f"sub_{r:08X}" not in defined and not r & 1}
    lines, placed = [], set()
    for addr, text in out:
        if addr in want and addr not in placed:
            placed.add(addr)
            if addr in new_labels:
                lines.append(f"_{addr:08X}:")
            if addr in referenced and f"dat_{addr:08X}" not in defined:
                lines.append(f"    .global dat_{addr:08X}\ndat_{addr:08X}:")
        lines.append(text)
    missing = {t for t in new_labels if t not in starts}
    assert not missing, f"labels not on an item: {[hex(t) for t in missing]}"
    return lines


def main():
    changed = {}
    done = skipped = 0
    total = 0
    for (seg, addr), (inc_size, desc, items, kw) in sorted(SPANS.items()):
        text = changed.get(seg, files[seg])
        start = kw.get("start", addr)
        size = kw.get("total_size", addr + inc_size - start)
        marker = f"@ b10-06 0x{start:08X}:"
        if marker in text:
            skipped += 1
            continue
        lines = text.split("\n")
        hits = [i for i, l in enumerate(lines)
                if (m := INC.match(l)) and int(m.group(1), 16) == addr - B and int(m.group(2), 16) == inc_size]
        assert len(hits) == 1, f"{seg} {addr:08X}: incrom line found {len(hits)} times"
        i = j = hits[0]
        j += 1
        for want in reversed(kw.get("before", [])):
            i -= 1
            while re.match(r"\s*(\.global\s+\w+|\w+:.*)\s*$", lines[i]):
                i -= 1
            assert lines[i].strip() == want, f"{seg} {addr:08X}: expected {want!r}, got {lines[i]!r}"
        for want in kw.get("after", []):
            assert lines[j].strip() == want, f"{seg} {addr:08X}: expected {want!r}, got {lines[j]!r}"
            j += 1
        assert not [l for l in lines[i:j] if re.match(r"\s*\w+:", l)], f"{seg} {addr:08X}: label in the old lines"
        delta = int(re.search(r"\.set SEG_BM_DELTA,\s*(-?0x[0-9A-Fa-f]+|-?\d+)", text).group(1), 0)
        ctx = Ctx(seg, delta)
        if "ext_label" in kw:
            # an unlabelled line right after the span that the decoded code loads or branches to
            at, skip, want = kw["ext_label"]
            assert lines[j + skip].strip() == want, f"{seg} {addr:08X}: expected {want!r}"
            lines.insert(j + skip, f"_{at:08X}:")
            ctx.outside = (at,)
        new = emit(ctx, start, size, items)
        lines[i:j] = [f"    {marker} {desc}"] + new
        changed[seg] = "\n".join(lines)
        done += 1
        total += inc_size - sum(it[1] for it in items if it[0] == "raw")
    for seg, text in changed.items():
        (DECOMP / "asm" / f"{seg}.s").write_text(text, encoding="utf-8", newline="\n")
    print(f"b10-06: {done} spans decoded ({total} B of incrom), {skipped} already done")


if __name__ == "__main__":
    main()
