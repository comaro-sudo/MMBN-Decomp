/*
 * ROM-Traced Doubly-Linked Object List & Runner (code_00.s).
 *
 * Direct portable C translation of MMBN4's entity execution list
 * (RS & BM addresses identical in code_00.s):
 *   - 0x0800312C: ObjectList_Init
 *   - 0x0800314C: BN4_OBJECT_RUNNER (RunBattleObjectLogic)
 *   - 0x0800337C: ObjectList_InsertAfterCurrent
 *   - 0x080033A4: ObjectList_InsertTail
 *   - 0x080033BC: ObjectList_InsertHead
 *   - 0x080033D4: Object_Delete (list unlink + active clear)
 */
#include "modern_api.h"

/* 0x0800312C: ObjectList_Init */
void RomObjectListInit(struct RomObjectList *list) {
    list->current = 0;
    list->head.prev = 0;
    list->head.next = &list->tail;
    list->tail.prev = &list->head;
    list->tail.next = 0;
}

/* 0x080033A4: ObjectList_InsertTail (before tail sentinel) */
void RomObjectListInsertTail(struct RomObjectList *list, struct RomObjectNode *node) {
    struct RomObjectNode *last = list->tail.prev;
    last->next = node;
    node->prev = last;
    node->next = &list->tail;
    list->tail.prev = node;
}

/* 0x080033BC: ObjectList_InsertHead (after head sentinel) */
void RomObjectListInsertHead(struct RomObjectList *list, struct RomObjectNode *node) {
    struct RomObjectNode *first = list->head.next;
    list->head.next = node;
    node->next = first;
    node->prev = &list->head;
    first->prev = node;
}

/* 0x0800337C: ObjectList_InsertAfterCurrent */
void RomObjectListInsertAfterCurrent(struct RomObjectList *list, struct RomObjectNode *node) {
    struct RomObjectNode *cur = list->current;
    if (cur == 0 || cur == node) {
        RomObjectListInsertTail(list, node);
        return;
    }
    node->prev = cur;
    node->next = cur->next;
    cur->next->prev = node;
    cur->next = node;
}

/* 0x080033D4: Object_Delete (active clear + doubly-linked unlink) */
void RomObjectListUnlink(struct RomObjectNode *node) {
    node->flags = 0u;
    if (node->prev) {
        node->prev->next = node->next;
    }
    if (node->next) {
        node->next->prev = node->prev;
    }
    node->prev = 0;
    node->next = 0;
}

/*
 * 0x0800314C: BN4_OBJECT_RUNNER
 * Walks head->next .. tail, setting list->current before each callback.
 * Matches ROM gating:
 *   - if `gamePaused` != 0, only runs objects with `(flags & 0x04) != 0`
 *   - if `hitstopActive` != 0, only runs objects with `(flags & 0x10) != 0`
 * Returns the number of objects whose callback executed.
 */
u32 RomObjectListRunAll(struct RomObjectList *list, u8 gamePaused, u8 hitstopActive) {
    struct RomObjectNode *cur = list->head.next;
    u32 ran = 0u;

    while (cur != &list->tail) {
        struct RomObjectNode *next;
        list->current = cur;
        if ((!gamePaused || (cur->flags & 0x04u)) &&
            (!hitstopActive || (cur->flags & 0x10u)) &&
            cur->updateFn != 0) {
            cur->updateFn(cur);
            ran++;
        }
        /* Re-read cur->next after callback in case new objects were inserted after cur,
         * matching 0x08003156 (`ldr r7, [r7, #4]`). */
        next = cur->next;
        if (next == 0) {
            break;
        }
        cur = next;
    }
    list->current = 0;
    return ran;
}
