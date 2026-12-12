/*
 * ROM-Traced Camera Projection & 3D Cylinder Collision Queue (code_00.s).
 *
 * Every function below is a direct portable C translation of its verified
 * MMBN4 ROM routine (RS & BM addresses identical in code_00.s):
 *   - 0x08003578: WorldToScreen_Ortho (battle orthographic projection)
 *   - 0x080035E0: WorldToScreen_Iso   (overworld isometric projection)
 *   - 0x08003650: CylinderCol_Clear
 *   - 0x0800366C: CylinderCol_Push
 *   - 0x080036B8: CylinderCol_ResolveAll
 *   - 0x08003728: CylinderCol_TestOverlap
 */
#include "modern_api.h"

/* 0x08003578: WorldToScreen_Ortho (battle camera projection) */
u32 RomWorldToScreenOrtho(s32 worldX, s32 worldY, s32 worldZ,
                          s32 camX, s32 camY, s32 camZ,
                          u8 flipX, s32 *outScreenX, s32 *outScreenY) {
    s32 sx = (worldX >> 16) - (camX >> 16);
    s32 sy;
    if (flipX) {
        sx = -sx;
    }
    sx += 0x78; /* 120: half of 240px GBA width */
    sy = ((worldY >> 16) - (camY >> 16)) + 0x50; /* 80: half of 160px GBA height */
    sy -= ((worldZ >> 16) - (camZ >> 16));

    if (sx < -0x20 || sx >= (0xF0 + 0x20) || sy < -0x20 || sy >= (0xA0 + 0x40)) {
        *outScreenX = 0xA0;
        *outScreenY = 0x50;
        return 0u;
    }
    *outScreenX = sx;
    *outScreenY = sy;
    return 1u;
}

/* 0x080035E0: WorldToScreen_Iso (overworld isometric camera projection) */
u32 RomWorldToScreenIso(s32 worldX, s32 worldY, s32 worldZ,
                        s32 camX, s32 camY, s32 camZ,
                        s32 *outScreenX, s32 *outScreenY) {
    s32 dx = worldX - camX;
    s32 dy = worldY - camY;
    s32 sx = ((dx + dy) >> 16) + 0x78;
    s32 sy = ((((dy - dx) >> 1) - worldZ + camZ) >> 16) + 0x52;

    *outScreenX = sx;
    *outScreenY = sy;
    if (sx < -0x20 || sx >= (0xF0 + 0x20) || sy < -0x20 || sy >= (0xA0 + 0x40)) {
        return 0u;
    }
    return 1u;
}

/* 0x08003650: CylinderCol_Clear */
void RomCylinderColClear(struct RomCylinderQueue *q) {
    u32 i;
    u8 *p = (u8 *)&q->entries[0];
    for (i = 0; i < (u32)sizeof(q->entries[0]); i++) {
        p[i] = 0u;
    }
    q->count = 0u;
}

/* 0x0800366C: CylinderCol_Push (max 32 entries, Q16.16 rounded by +0x8000) */
u32 RomCylinderColPush(struct RomCylinderQueue *q,
                       s32 qx, s32 qy, s32 qz,
                       u8 radius, u8 height,
                       u32 selfMask, u32 hitMask, u32 *outFlags) {
    struct RomCylinderEntry *e;
    if (q->count >= 32u) {
        return 0u;
    }
    e = &q->entries[q->count];
    e->x = (s16)(((u32)qx + 0x8000u) >> 16);
    e->y = (s16)(((u32)qy + 0x8000u) >> 16);
    e->z = (s16)(((u32)qz + 0x8000u) >> 16);
    e->radius = radius;
    e->height = height;
    e->selfMask = selfMask;
    e->hitMask = hitMask;
    e->outFlags = outFlags;
    q->count++;
    return 1u;
}

/* 0x08003728: CylinderCol_TestOverlap */
u32 RomCylinderColTestOverlap(const struct RomCylinderEntry *a,
                              const struct RomCylinderEntry *b) {
    s32 dx = (s32)a->x - (s32)b->x;
    s32 dy = (s32)a->y - (s32)b->y;
    s32 rSum = (s32)a->radius + (s32)b->radius;
    if ((dx * dx + dy * dy) >= (rSum * rSum)) {
        return 0u;
    }
    if (a->z >= b->z) {
        if ((s32)a->z > (s32)b->z + (s32)b->height) {
            return 0u;
        }
    } else {
        if ((s32)b->z > (s32)a->z + (s32)a->height) {
            return 0u;
        }
    }
    return 1u;
}

/* 0x080036B8: CylinderCol_ResolveAll (O(N^2) pairwise overlap + reset) */
void RomCylinderColResolveAll(struct RomCylinderQueue *q) {
    u32 i;
    u32 j;
    for (i = 0; i + 1u < q->count; i++) {
        for (j = i + 1u; j < q->count; j++) {
            struct RomCylinderEntry *a = &q->entries[i];
            struct RomCylinderEntry *b = &q->entries[j];
            if (RomCylinderColTestOverlap(a, b)) {
                if (a->outFlags) {
                    *a->outFlags |= (a->hitMask & b->selfMask);
                }
                if (b->outFlags) {
                    *b->outFlags |= (a->selfMask & b->hitMask);
                }
            }
        }
    }
    q->count = 0u;
}
