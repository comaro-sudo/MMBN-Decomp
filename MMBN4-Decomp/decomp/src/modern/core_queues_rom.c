/*
 * core_queues_rom.c — ROM-traced deferred SoundQueue and DmaQueue managers
 *
 * Directly translated from MMBN4 US (RS/BM) code_00.s:
 *   0x08000702  SoundQueue_Clear     (0x0200A800, 0x204 B = u32 count + 32 x 16B)
 *   0x0800070E  SoundQueue_Process
 *   0x0800073C  SoundQueue_Enqueue
 *   0x08000800  DmaQueue_Clear       (0x0200B134 count, 0x0200D120 96 x 20B)
 *   0x08000808  DmaQueue_Process
 *   0x08000874  DmaQueue_PushDma3    (mode 0, ctrl 0x84000000)
 *   0x08000878  DmaQueue_PushMode1   (mode 1, ctrl 0xFFFFFFFF)
 *   0x0800087C  DmaQueue_PushMode2   (mode 2, ctrl 0xFFFFFFFF)
 *   0x080008C4  DmaQueue_PushListDma3
 *   0x080008DC  DmaQueue_PushListMode1
 *   0x080008F4  DmaQueue_PushListMode2
 */

#include <string.h>
#include "modern_api.h"

/* 0x080008B0: gDmaQueueModeControl */
static const u32 kDmaQueueModeControl[3] = {
    0x84000000u,
    0xFFFFFFFFu,
    0xFFFFFFFFu
};

/* 0x08000702: SoundQueue_Clear */
void RomSoundQueueClear(struct RomSoundQueue *q) {
    if (!q) {
        return;
    }
    memset(q, 0, sizeof(*q));
}

/* 0x0800073C: SoundQueue_Enqueue */
u32 RomSoundQueueEnqueue(struct RomSoundQueue *q, u32 arg0, u32 arg1, u32 arg2,
                         RomSoundCmdFn fn) {
    u32 idx;

    if (!q || q->count >= 32u) {
        return 0u;
    }
    idx = q->count;
    q->count = idx + 1u;
    q->entries[idx].arg0 = arg0;
    q->entries[idx].arg1 = arg1;
    q->entries[idx].arg2 = arg2;
    q->entries[idx].fn   = fn;
    return 1u;
}

/* 0x0800070E: SoundQueue_Process */
u32 RomSoundQueueProcess(struct RomSoundQueue *q) {
    u32 n;
    u32 i;

    if (!q) {
        return 0u;
    }
    n = q->count;
    for (i = 0u; i < n; ++i) {
        if (q->entries[i].fn) {
            q->entries[i].fn(q->entries[i].arg0,
                             q->entries[i].arg1,
                             q->entries[i].arg2);
        }
    }
    q->count = 0u;
    return n;
}

/* 0x08000800: DmaQueue_Clear */
void RomDmaQueueClear(struct RomDmaQueue *q) {
    if (!q) {
        return;
    }
    q->count = 0u;
}

/* 0x08000874 / 0x08000878 / 0x0800087C: DmaQueue_Push{Dma3,Mode1,Mode2} */
u32 RomDmaQueuePush(struct RomDmaQueue *q, const void *src, void *dst,
                    u32 sizeBytes, u32 mode) {
    u32 idx;

    if (!q || mode > 2u || q->count >= 96u) {
        return 0u;
    }
    idx = q->count;
    q->count = idx + 1u;
    q->entries[idx].src       = src;
    q->entries[idx].dst       = dst;
    q->entries[idx].sizeBytes = sizeBytes;
    q->entries[idx].ctrl      = kDmaQueueModeControl[mode];
    q->entries[idx].mode      = mode;
    return 1u;
}

/* 0x080008C4 / 0x080008DC / 0x080008F4: DmaQueue_PushList{Dma3,Mode1,Mode2}
 * Matches asm: does NOT stop when the queue is full (count >= 96); continues
 * walking the list and calling DmaQueue_Push for every non-NULL src item until
 * src == NULL. Returns the number of items actually pushed into the queue. */
u32 RomDmaQueuePushList(struct RomDmaQueue *q,
                        const struct RomDmaListItem *list, u32 mode) {
    u32 pushed = 0u;

    if (!q || !list || mode > 2u) {
        return 0u;
    }
    while (list->src != NULL) {
        pushed += RomDmaQueuePush(q, list->src, list->dst, list->sizeBytes, mode);
        list += 1;
    }
    return pushed;
}

/* Extended variant that also reports total list entries visited (including
 * calls made while full) and the final r3 value left by the last DmaQueue_Push
 * call (0x0200B134 when full, kDmaQueueModeControl[mode] when pushed). */
u32 RomDmaQueuePushListEx(struct RomDmaQueue *q,
                          const struct RomDmaListItem *list, u32 mode,
                          u32 *outTotalVisited, u32 *outLastR3) {
    u32 pushed = 0u;
    u32 visited = 0u;
    u32 lastR3 = 0u;

    if (!q || !list || mode > 2u) {
        if (outTotalVisited) {
            *outTotalVisited = 0u;
        }
        return 0u;
    }
    while (list->src != NULL) {
        u32 ok = RomDmaQueuePush(q, list->src, list->dst, list->sizeBytes, mode);
        pushed += ok;
        visited += 1u;
        lastR3 = ok ? kDmaQueueModeControl[mode] : 0x0200B134u;
        list += 1;
    }
    if (outTotalVisited) {
        *outTotalVisited = visited;
    }
    if (outLastR3 && visited > 0u) {
        *outLastR3 = lastR3;
    }
    return pushed;
}

/* 0x08000808: DmaQueue_Process */
u32 RomDmaQueueProcess(struct RomDmaQueue *q, RomDmaTransferFn transferFn) {
    u32 n;
    u32 i;

    if (!q) {
        return 0u;
    }
    n = q->count;
    for (i = 0u; i < n; ++i) {
        const struct RomDmaEntry *e = &q->entries[i];
        if (transferFn) {
            transferFn(e->src, e->dst, e->sizeBytes, e->mode, e->ctrl);
        } else if (e->src && e->dst && e->sizeBytes > 0u) {
            memcpy(e->dst, e->src, e->sizeBytes);
        }
    }
    RomDmaQueueClear(q);
    return n;
}
