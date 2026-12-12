/*
 * ROM-Traced Palette Effects, Screen Effect & Overlay Task Controllers (code_00.s).
 *
 * Every function below is a direct portable C translation of its verified
 * MMBN4 ROM routine (RS & BM addresses identical in code_00.s):
 *   - 0x08002514..0x08002572: PaletteEffect_{ClearAll,Set,Stop,ClearFirst18,IsActive,AnyActive}
 *   - 0x08002614..0x0800266C: ScreenEffect_{Start,Stop,Clear,Update,IsActive}
 *   - 0x080037FC..0x080038C0: OverlayTask_{Clear,Start,Stop,Pause,Resume,Update,IsActive}
 */
#include "modern_api.h"

/* 0x08002514: PaletteEffect_ClearAll (22 slots x 12 B at 0x0200A230) */
void RomPalFxClearAll(struct RomPalFxTable *tbl) {
    u32 i;
    u8 *p = (u8 *)tbl;
    for (i = 0u; i < (u32)sizeof(*tbl); i++) {
        p[i] = 0u;
    }
}

/* 0x08002524: PaletteEffect_Set (active iff data != 0 && count != 0) */
void RomPalFxSet(struct RomPalFxTable *tbl, u8 slot, u8 mode,
                 u32 data, u8 count, u32 arg) {
    struct RomPalFxSlot *s;
    if (slot >= 22u) {
        return;
    }
    s = &tbl->slots[slot];
    if (data == 0u || count == 0u) {
        s->active = 0u;
        return;
    }
    s->mode = mode;
    s->data = data;
    s->count = count;
    s->arg = arg;
    s->active = 1u;
}

/* 0x08002546: PaletteEffect_Stop */
void RomPalFxStop(struct RomPalFxTable *tbl, u8 slot) {
    if (slot < 22u) {
        tbl->slots[slot].active = 0u;
    }
}

/* 0x08002554: PaletteEffect_ClearFirst18 */
void RomPalFxClearFirst18(struct RomPalFxTable *tbl) {
    u32 i;
    for (i = 0u; i < 18u; i++) {
        tbl->slots[i].active = 0u;
        tbl->slots[i].mode = 0u;
        tbl->slots[i].count = 0u;
        tbl->slots[i].data = 0u;
        tbl->slots[i].arg = 0u;
    }
}

/* 0x08002564: PaletteEffect_IsActive */
u32 RomPalFxIsActive(const struct RomPalFxTable *tbl, u8 slot) {
    if (slot >= 22u) {
        return 0u;
    }
    return tbl->slots[slot].active ? 1u : 0u;
}

/* 0x08002572: PaletteEffect_AnyActive */
u32 RomPalFxAnyActive(const struct RomPalFxTable *tbl) {
    u32 i;
    for (i = 0u; i < 22u; i++) {
        if (tbl->slots[i].active) {
            return (u32)tbl->slots[i].active;
        }
    }
    return 0u;
}

/* 0x0800264E: ScreenEffect_Clear (0x50 B at 0x0200AAC0) */
void RomScreenFxClear(struct RomScreenFxState *fx) {
    fx->active = 0u;
    fx->updateFn = 0;
    fx->endFn = 0;
    fx->arg = 0;
}

/* 0x08002614: ScreenEffect_Start */
void RomScreenFxStart(struct RomScreenFxState *fx,
                      RomScreenFxCallback updateFn,
                      RomScreenFxCallback endFn,
                      void *arg) {
    RomScreenFxClear(fx);
    fx->updateFn = updateFn;
    fx->endFn = endFn;
    fx->arg = arg;
    fx->active = 1u;
}

/* 0x08002630: ScreenEffect_Stop */
void RomScreenFxStop(struct RomScreenFxState *fx) {
    if (fx->active && fx->endFn != 0) {
        fx->endFn(fx->arg);
    }
    RomScreenFxClear(fx);
}

/* 0x0800265A: ScreenEffect_Update */
void RomScreenFxUpdate(struct RomScreenFxState *fx) {
    if (fx->active && fx->updateFn != 0) {
        fx->updateFn(fx->arg);
    }
}

/* 0x0800266C: ScreenEffect_IsActive */
u32 RomScreenFxIsActive(const struct RomScreenFxState *fx) {
    return fx->active ? 1u : 0u;
}

/* 0x080037FC: OverlayTask_Clear (0x48 B at 0x020004D0) */
void RomOverlayTaskClear(struct RomOverlayTaskState *ov) {
    ov->active = 0u;
    ov->taskId = 0u;
    ov->keepFlag = 0u;
    ov->dirty = 0u;
    ov->param = 0u;
}

/* 0x08003808: OverlayTask_Start */
void RomOverlayTaskStart(struct RomOverlayTaskState *ov, u8 taskId,
                         const struct RomOverlayTaskDesc *table) {
    RomOverlayTaskClear(ov);
    ov->taskId = taskId;
    ov->param = table[taskId].param;
    ov->keepFlag = table[taskId].keepFlag;
    ov->active = 1u;
    ov->dirty = 1u;
}

/* 0x08003834: OverlayTask_Stop */
void RomOverlayTaskStop(struct RomOverlayTaskState *ov,
                        const struct RomOverlayTaskDesc *table) {
    if (table[ov->taskId].endFn != 0) {
        table[ov->taskId].endFn(ov);
    }
    RomOverlayTaskClear(ov);
}

/* 0x08003878: OverlayTask_Pause (sets bit 0x80 if active) */
void RomOverlayTaskPause(struct RomOverlayTaskState *ov) {
    if (ov->active) {
        ov->active |= 0x80u;
    }
}

/* 0x0800388E: OverlayTask_Resume (clears bit 0x80) */
void RomOverlayTaskResume(struct RomOverlayTaskState *ov) {
    ov->active &= 0x7Fu;
}

/* 0x0800389E: OverlayTask_Update (runs when active != 0 and (active & 0x80) == 0) */
void RomOverlayTaskUpdate(struct RomOverlayTaskState *ov,
                          const struct RomOverlayTaskDesc *table) {
    if (ov->active != 0u && (ov->active & 0x80u) == 0u &&
        table[ov->taskId].updateFn != 0) {
        table[ov->taskId].updateFn(ov);
    }
}

/* 0x080038C0: OverlayTask_IsActive */
u32 RomOverlayTaskIsActive(const struct RomOverlayTaskState *ov) {
    return ov->active ? 1u : 0u;
}
