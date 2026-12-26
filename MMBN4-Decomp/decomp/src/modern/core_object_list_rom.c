/*
 * ROM-traced object list and object allocation on the game's own RAM
 * (code_00.s; RS and BM addresses are identical).
 *
 *   0x0800312C  ObjectList_Init
 *   0x0800314C  BN4_OBJECT_RUNNER (only its gating rule: the rest calls game code)
 *   0x08003210  BN4_SPAWN_COMMON
 *   0x0800337C  ObjectList_InsertAfterCurrent
 *   0x080033A4  ObjectList_InsertTail
 *   0x080033BC  ObjectList_InsertHead
 *   0x080033D4  Object_Delete (with 0x08002DBE SpriteObj_FreeAffine and 0x08025CC6)
 *
 * Unlike core_object_list.c (host-pointer structs), these work on GBA
 * addresses in an EWRAM image. A node is {prev, next} at +0/+4; the object the
 * game sees starts at node + 0x10. The list's head sentinel is at 0x02009E40,
 * the tail sentinel at 0x0200A4C0 and the current object's node at 0x0200B48C.
 *
 * Every function returns 0 and writes nothing if a pointer it needs is not in
 * EWRAM (or is misaligned); the asm has no such check.
 */
#include "core_ewram_rom.h"

#define LIST_HEAD    ROM_OBJLIST_HEAD_ADDR
#define LIST_TAIL    ROM_OBJLIST_TAIL_ADDR
#define LIST_CURRENT ROM_OBJLIST_CURRENT_ADDR

static int node_ok(u32 a) { return ew_ok(a, 8u, 4u); }

/* 0x0800312C: the stores, in the asm's order */
void RomGbaObjListInit(u8 *ewram) {
    ew_w32(ewram, LIST_CURRENT, 0u);
    ew_w32(ewram, LIST_HEAD, 0u);
    ew_w32(ewram, LIST_HEAD + 4u, LIST_TAIL);
    ew_w32(ewram, LIST_TAIL, LIST_HEAD);
    ew_w32(ewram, LIST_TAIL + 4u, 0u);
}

/* 0x080033A4: before the tail sentinel. *lastOut = the former tail->prev. */
int RomGbaObjListInsertTail(u8 *ewram, u32 node, u32 *lastOut) {
    u32 last = ew_r32(ewram, LIST_TAIL);

    if (!node_ok(node) || !node_ok(last)) {
        return 0;
    }
    ew_w32(ewram, last + 4u, node);
    ew_w32(ewram, node, last);
    ew_w32(ewram, node + 4u, LIST_TAIL);
    ew_w32(ewram, LIST_TAIL, node);
    if (lastOut) {
        *lastOut = last;
    }
    return 1;
}

/* 0x080033BC: after the head sentinel. *firstOut = the former head->next. */
int RomGbaObjListInsertHead(u8 *ewram, u32 node, u32 *firstOut) {
    u32 first = ew_r32(ewram, LIST_HEAD + 4u);

    if (!node_ok(node) || !node_ok(first)) {
        return 0;
    }
    ew_w32(ewram, LIST_HEAD + 4u, node);
    ew_w32(ewram, node + 4u, first);
    ew_w32(ewram, node, LIST_HEAD);
    ew_w32(ewram, first, node);
    if (firstOut) {
        *firstOut = first;
    }
    return 1;
}

/* 0x0800337C: after the current object; before the tail if there is none or it
 * is the node itself. Returns ROM_OBJLIST_AFTER (*curOut = current, *otherOut =
 * its former next), ROM_OBJLIST_TAIL (*curOut = current, *otherOut = the former
 * last node) or 0. */
int RomGbaObjListInsertAfterCurrent(u8 *ewram, u32 node, u32 *curOut, u32 *otherOut) {
    u32 cur = ew_r32(ewram, LIST_CURRENT);
    u32 next;

    if (curOut) {
        *curOut = cur;
    }
    if (node == cur || cur == 0u) {
        return RomGbaObjListInsertTail(ewram, node, otherOut) ? ROM_OBJLIST_TAIL : 0;
    }
    if (!node_ok(node) || !node_ok(cur)) {
        return 0;
    }
    /* str r1, [r0] comes before ldr r2, [r1, #4] */
    next = node == cur + 4u ? cur : ew_r32(ewram, cur + 4u);
    if (!node_ok(next)) {
        return 0;
    }
    ew_w32(ewram, node, cur);
    ew_w32(ewram, cur + 4u, node);
    ew_w32(ewram, node + 4u, next);
    ew_w32(ewram, next, node);
    if (otherOut) {
        *otherOut = next;
    }
    return ROM_OBJLIST_AFTER;
}

/* Would an insert of `node` find only EWRAM pointers? (no writes) */
int RomGbaObjListValid(const u8 *ewram, u32 node) {
    u32 cur = ew_r32(ewram, LIST_CURRENT);

    if (!node_ok(node) || !node_ok(ew_r32(ewram, LIST_TAIL)) || !node_ok(ew_r32(ewram, LIST_HEAD + 4u))) {
        return 0;
    }
    return cur == 0u || cur == node || (node_ok(cur) && node_ok(ew_r32(ewram, cur + 4u)));
}

/* 0x08025CC6: release an affine matrix slot (bit 31 - slot of 0x0200A42C) */
static void free_affine_slot(u8 *ewram, u32 slot, struct RomGbaObjDelete *res) {
    res->affineBit = 0x80000000u >> slot;
    res->affineMask = ew_r32(ewram, ROM_AFFINE_ALLOC_ADDR) & ~res->affineBit;
    res->affineSlot = slot;
    ew_w32(ewram, ROM_AFFINE_ALLOC_ADDR, res->affineMask);
}

/* 0x080033D4: clear the flags byte (obj + 0 = node + 0x10), return the pool
 * slot (bit 31 - obj[3] of the mask at maskAddr), unlink the node, free the
 * sprite's affine slot. The node's own prev/next are left as they were.
 * maskAddr is gObjectAllocMaskPtrTable[obj[2] & 0xF] (ROM 0x080030FC). */
int RomGbaObjDelete(u8 *ewram, u32 obj, u32 maskAddr, struct RomGbaObjDelete *res) {
    u32 node = obj - 0x10u;
    u32 index, bit, sprite, mode;

    if (!node_ok(node) || !ew_ok(obj, 0x110u, 4u) || !ew_ok(maskAddr, 4u, 4u)
        || (maskAddr + 4u > node && maskAddr < node + 8u)) { /* the mask store would move the links */
        return 0;
    }
    /* the unlink reads prev and next after the flag and mask stores */
    if (!node_ok(ew_r32(ewram, node)) || !node_ok(ew_r32(ewram, node + 4u))) {
        return 0;
    }
    ew_w8(ewram, obj, 0u);
    index = ew_r8(ewram, obj + 3u);
    bit = index < 32u ? 0x80000000u >> index : 0u; /* lsrs by register */
    ew_w32(ewram, maskAddr, ew_r32(ewram, maskAddr) & ~bit);

    res->prev = ew_r32(ewram, node);
    res->next = ew_r32(ewram, node + 4u);
    ew_w32(ewram, res->prev + 4u, res->next);
    ew_w32(ewram, res->next, res->prev);

    /* 0x08002DBE SpriteObj_FreeAffine */
    res->spriteOff = ew_r8(ewram, obj + 2u) & 0xF0u;
    sprite = obj + res->spriteOff;
    mode = ew_r8(ewram, sprite + 0x11u);
    res->spriteMode = mode;
    res->freedAffine = 0u;
    if (mode & 3u) {
        u32 b13;

        ew_w8(ewram, sprite + 0x11u, mode & ~3u);
        b13 = ew_r8(ewram, sprite + 0x13u);
        ew_w8(ewram, sprite + 0x13u, b13 & ~0x3Eu);
        free_affine_slot(ewram, (b13 & 0x3Eu) >> 1, res);
        res->freedAffine = 1u;
    }
    return 1;
}

/* 0x08003210: take the first free element of a pool (mask bit 31 = element 0),
 * clear desc->clearSize bytes from element + 0x14, and fill the header from the
 * five spawn words. res->obj is element + 0x10, or 0 if the pool is full. */
int RomGbaObjSpawnCommon(u8 *ewram, const struct RomGbaObjPool *pool, const u32 params[5],
                         struct RomGbaObjSpawn *res) {
    u32 mask, bit = 0x80000000u, elem = pool->first, obj, i;

    if (!ew_ok(pool->maskAddr, 4u, 4u)) {
        return 0;
    }
    mask = ew_r32(ewram, pool->maskAddr);
    while (mask & bit) {
        bit >>= 1;
        elem += pool->stride;
        if ((s32)elem >= (s32)pool->end) { /* cmp r5, r3; blt */
            res->obj = 0u;
            res->bit = bit;
            res->scanEnd = elem;
            return 1;
        }
    }
    obj = elem + 0x10u;
    if (!ew_ok(elem, 0x40u + 0x10u, 4u) || !ew_ok(obj + 4u, pool->clearSize, 4u)) {
        return 0;
    }
    ew_w32(ewram, pool->maskAddr, mask | bit);
    for (i = 0u; i < (pool->clearSize & ~3u); ++i) {
        ew_w8(ewram, obj + 4u + i, 0u);
    }
    ew_w8(ewram, obj, pool->flags);
    ew_w8(ewram, obj + 1u, params[0]);
    ew_w32(ewram, obj + 0x34u, params[1]);
    ew_w32(ewram, obj + 0x38u, params[2]);
    ew_w32(ewram, obj + 0x3Cu, params[3]);
    ew_w32(ewram, obj + 4u, params[4]);
    res->obj = obj;
    res->bit = bit;
    res->scanEnd = elem;
    return 1;
}

/* 0x08003156..0x08003182, the runner's rule: while the game is paused only
 * objects with flag 0x04 run; during a hitstop only those with flag 0x10. */
int RomObjectRunnerGate(u8 flags, u8 paused, int hitstop) {
    if (paused && !(flags & 0x04u)) {
        return 0;
    }
    if (hitstop && !(flags & 0x10u)) {
        return 0;
    }
    return 1;
}
