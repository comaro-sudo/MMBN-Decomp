/* HLE hooks: battle panels, state and actors (C-3 batch 1). One area of the hook table, joined in registry.c;
 * the shared helpers and the HleDef row format are in hle_util.h. */
#include "hle_util.h"

/* ---- C-3 batch 1: battle panels and leaves ---- */

/* The panel grid at 0x0203AC70: 5 rows of 8 cells, 0x20 bytes each (struct
 * RomPanelGridCell has the GBA layout); cols 1..6 x rows 1..3 are the field. */
/* --hle-fuzz inputs of this batch (see fuzz_setup): 0x02025000..0x020253FF has
 * no literal in the asm and is zero after both battle runs */
#define C3_SCRATCH 0x02025000u

#define PANEL_GRID 0x0203AC70u
#define PANEL_GRID_SIZE 0x500u

static struct RomPanelGridCell* panel_grid(Emu* emu) {
    return (struct RomPanelGridCell*) (void*) ram_ptr(emu, PANEL_GRID, PANEL_GRID_SIZE);
}

/* The 6x3 field as the query engine's struct. */
static void panel_query_grid(Emu* emu, struct RomPanelGrid* g) {
    memset(g, 0, sizeof *g);
    for (uint32_t y = 1; y <= 3; ++y)
        for (uint32_t x = 1; x <= 6; ++x) {
            uint32_t at = PANEL_GRID + ((y << 3) + x) * 0x20;
            struct RomPanelCell* cell = &g->cells[y - 1][x - 1];
            cell->type = (u8) emu_read8(emu, at);
            cell->owner = (u8) emu_read8(emu, at + 1);
            cell->flags = emu_read32(emu, at + 4);
        }
}

/* 0x0800A3D8 GetPanelPtr(r0 = col, r1 = row), a leaf: r0 = the cell or 0. In
 * range r1 = the grid, r3 = row - 1 and the flags are the last adds; out of
 * range r3 = the failing index - 1 and Z, with C and V of its cmp. */
static void panel_ptr(Emu* emu, uint32_t col, uint32_t row, EmuCpu* c) {
    struct RomPanelGridCell* grid = panel_grid(emu);
    struct RomPanelGridCell* p = RomPanelGridGetPtr(grid, (s32) col, (s32) row);
    if (p) {
        uint32_t off = (uint32_t) ((uint8_t*) p - (uint8_t*) grid);
        c->r[0] = PANEL_GRID + off;
        c->r[1] = PANEL_GRID;
        c->r[3] = row - 1;
        c->cpsr = flags_add(c->cpsr, off, PANEL_GRID);
        return;
    }
    bool col_bad = col - 1 >= 6u;
    c->r[0] = 0;
    c->r[1] = row;
    c->r[3] = col_bad ? col - 1 : row - 1;
    c->cpsr = nz(flags_cmp(c->cpsr, c->r[3], col_bad ? 6u : 3u), 0);
}

static int hle_panel_get_ptr(Emu* emu, EmuCpu* c, void* user) {
    panel_ptr(emu, c->r[0], c->r[1], c);
    if (MUTATE(user)) c->r[0] ^= 4;
    c->r[15] = c->r[14];
    return 30;
}

/* 0x08009ABC: push {lr}; ldr r2, =GetPanelPtr; mov lr, pc; bx r2; pop {pc} */
#define PANEL_GET_PTR_WORD 0x0800A3D9u
#define PANEL_GET_PTR_LR 0x08009AC4u

static void panel_ptr_call(Emu* emu, uint32_t col, uint32_t row, EmuCpu* c, uint32_t sp, uint32_t lr) {
    const uint32_t w[1] = { lr };
    push_words(emu, sp, w, 1);
    panel_ptr(emu, col, row, c);
    c->r[2] = PANEL_GET_PTR_WORD;
    c->r[14] = PANEL_GET_PTR_LR;
}

static int hle_panel_get_ptr_call(Emu* emu, EmuCpu* c, void* user) {
    uint32_t ret = c->r[14];
    panel_ptr_call(emu, c->r[0], c->r[1], c, c->r[13], ret);
    if (MUTATE(user)) c->r[0] ^= 4;
    c->r[15] = ret;
    return 55;
}

/* 0x08009A86 PanelGetFlags(r0 = col, r1 = row): push {lr}; bl 0x08009ABC;
 * r0 = cell->flags or 0. N and Z of the pointer, C and V of GetPanelPtr. */
static void panel_flags_call(Emu* emu, uint32_t col, uint32_t row, EmuCpu* c, uint32_t sp, uint32_t lr) {
    const uint32_t w[1] = { lr };
    push_words(emu, sp, w, 1);
    u32 flags = RomPanelGridGetFlags(panel_grid(emu), (s32) col, (s32) row);
    panel_ptr_call(emu, col, row, c, sp - 4, 0x08009A8Du);
    c->cpsr = nz(c->cpsr, c->r[0]);
    c->r[0] = flags;
}

static int hle_panel_get_flags(Emu* emu, EmuCpu* c, void* user) {
    uint32_t ret = c->r[14];
    panel_flags_call(emu, c->r[0], c->r[1], c, c->r[13], ret);
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[15] = ret;
    return 80;
}

/* 0x08009ED8 PanelIsFloor(r0 = col, r1 = row): r0 = flags & 0x10, r1 = 0x10 */
static int hle_panel_is_floor(Emu* emu, EmuCpu* c, void* user) {
    uint32_t ret = c->r[14], sp = c->r[13];
    const uint32_t w[1] = { ret };
    push_words(emu, sp, w, 1);
    panel_flags_call(emu, c->r[0], c->r[1], c, sp - 4, 0x08009EDFu);
    u32 r = RomPanelIsFloor(c->r[0]);
    if (MUTATE(user)) r ^= 0x10;
    c->r[0] = r;
    c->r[1] = 0x10;
    c->cpsr = nz(c->cpsr, r);
    c->r[15] = ret;
    return 100;
}

/* 0x08009EAC PanelMatchesMasks(r0 = col, r1 = row, r2 = required, r3 =
 * forbidden): push {r4, r5, lr}; r0 = 1/0; r2, r3 and lr are PanelGetFlags's. */
static void panel_matches_call(Emu* emu, EmuCpu* c, uint32_t sp, uint32_t lr) {
    uint32_t col = c->r[0], row = c->r[1], req = c->r[2], forbid = c->r[3];
    const uint32_t w[3] = { c->r[4], c->r[5], lr };
    push_words(emu, sp, w, 3);
    panel_flags_call(emu, col, row, c, sp - 12, 0x08009EB7u);
    uint32_t flags = c->r[0];
    u32 r = RomPanelMatchesMasks(flags, req, forbid);
    c->cpsr = nz(c->cpsr, flags);
    if (flags && !(flags & forbid)) c->cpsr = flags_cmp(c->cpsr, flags & req, req);
    c->r[0] = r;
    c->cpsr = nz(c->cpsr, r);
}

static int hle_panel_matches(Emu* emu, EmuCpu* c, void* user) {
    uint32_t ret = c->r[14];
    panel_matches_call(emu, c, c->r[13], ret);
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[15] = ret;
    return 120;
}

/* 0x08009E98 PanelInBounds(r0 = col, r1 = row), a leaf: r0 = 1/0, r1 = row - 1
 * unless the column failed. C and V are the last cmp's. */
static void panel_in_bounds(EmuCpu* c) {
    uint32_t col = c->r[0], row = c->r[1];
    u32 in = RomPanelInBounds((s32) col, (s32) row);
    if (col - 1 >= 6u) {
        c->cpsr = flags_cmp(c->cpsr, col - 1, 6);
    } else {
        c->r[1] = row - 1;
        c->cpsr = flags_cmp(c->cpsr, row - 1, 3);
    }
    c->r[0] = in;
    c->cpsr = nz(c->cpsr, in);
}

static int hle_panel_in_bounds(Emu* emu, EmuCpu* c, void* user) {
    (void) emu;
    panel_in_bounds(c);
    if (MUTATE(user)) c->r[0] ^= 1;
    c->r[15] = c->r[14];
    return 20;
}

/* 0x08009DA0 HighlightPanel(r0 = col, r1 = row): push {lr}; bl PanelInBounds;
 * in range: map[row * 8 + col] = 1 at 0x02037ABE, r0 = col, r1 = the offset,
 * r2 = 1, r3 = the map; else r2 = col, r3 = row. */
#define PANEL_HIGHLIGHT 0x02037ABEu

static int hle_panel_highlight(Emu* emu, EmuCpu* c, void* user) {
    uint32_t col = c->r[0], row = c->r[1], ret = c->r[14];
    uint8_t* map = ram_ptr(emu, PANEL_HIGHLIGHT, 40);
    const uint32_t w[1] = { ret };
    push_words(emu, c->r[13], w, 1);
    panel_in_bounds(c);
    c->r[2] = col;
    c->r[3] = row;
    if (c->r[0]) {
        RomPanelHighlight(map, (s32) col, (s32) row);
        if (MUTATE(user)) map[row * 8 + col] = 2;
        c->r[0] = col;
        c->r[1] = row * 8 + col;
        c->r[2] = 1;
        c->r[3] = PANEL_HIGHLIGHT;
        c->cpsr = nz(set_cv(c->cpsr, 0, 0), 1);
    } else if (MUTATE(user)) {
        c->r[2] ^= 1;
    }
    c->r[14] = 0x08009DABu;
    c->r[15] = ret;
    return 50;
}

/* 0x08009E22 AreaArmColStealTimer(r0 = col 1..6): 1800 to 0x0203BF40 + col * 4 */
static int hle_area_arm_steal_timer(Emu* emu, EmuCpu* c, void* user) {
    uint32_t col = c->r[0];
    if (col - 1 >= 6u) return -1;  /* the asm writes any index */
    struct RomAreaColTimer* t = (struct RomAreaColTimer*) (void*) ram_ptr(emu, 0x0203BF44u, 6 * 4);
    RomAreaArmColStealTimer(t, (s32) col);
    if (MUTATE(user)) t[col - 1].stealTimer ^= 1;
    c->r[0] = 0x708;
    c->r[1] = 0x0203BF40u + col * 4;
    c->cpsr = nz(set_cv(c->cpsr, 0, 0), c->r[1]);
    c->r[15] = c->r[14];
    return 16;
}

/* 0x08009A38 PanelSnapshot: types of the 40 cells to 0x02037AE6, owners to
 * 0x02037B0E. push {r5, lr}; r0 = the last owner, r4 = 40, r6/r7 = the arrays. */
static int hle_panel_snapshot(Emu* emu, EmuCpu* c, void* user) {
    const uint32_t w[2] = { c->r[5], c->r[14] };
    push_words(emu, c->r[13], w, 2);
    uint8_t* types = ram_ptr(emu, 0x02037AE6u, 80);
    RomPanelGridSnapshotTypesAndOwners(panel_grid(emu), types, types + 40);
    if (MUTATE(user)) types[0] ^= 1;
    c->r[0] = emu_read8(emu, PANEL_GRID + 39 * 0x20 + 1);
    c->r[4] = 40;
    c->r[6] = 0x02037AE6u;
    c->r[7] = 0x02037B0Eu;
    c->cpsr = flags_cmp(c->cpsr, 40, 40);
    c->r[15] = w[1];
    return 800;
}

/* 0x080091BC BattleLoadFieldLayout(r0 = layout): push {r4, r5, r7, lr}; the
 * owner bytes of all 40 cells from 0x08009218 (sub_080091F4), then the types
 * of the 18 field cells from the layout's three words at 0x0800A424 + 12 r0. */
static int hle_load_field_layout(Emu* emu, EmuCpu* c, void* user) {
    uint32_t id = c->r[0], sp = c->r[13], ret = c->r[14];
    if (id >= 0x100u) return -1;  /* 0x080091F4 also stores a 0 to the address `id` (BIOS space) */
    uint8_t* grid = ram_ptr(emu, PANEL_GRID, PANEL_GRID_SIZE);
    const uint32_t w[6] = { c->r[4], 0x080091C5u, c->r[4], c->r[5], c->r[7], ret };
    push_words(emu, sp, w, 6);
    uint32_t owner = 0;
    for (uint32_t i = 0; i < 40; ++i) owner = emu_read8(emu, 0x08009218u + i), grid[i * 0x20 + 1] = (uint8_t) owner;
    uint32_t words[3];
    for (uint32_t i = 0; i < 3; ++i) words[i] = emu_read32(emu, 0x0800A424u + 12 * id + 4 * i);
    struct BattlePanel field[18];
    memset(field, 0, sizeof field);
    RomBattleLoadFieldLayout(field, words);
    if (MUTATE(user)) field[0].state ^= 1;
    for (uint32_t y = 1; y <= 3; ++y)
        for (uint32_t x = 1; x <= 6; ++x)
            grid[((y << 3) + x) * 0x20] = field[BattleGridIndex((u8) x, (u8) y)].state;
    c->r[0] = 40;
    c->r[1] = words[2] >> 24;
    c->r[2] = (words[2] >> 20) & 0xF;
    c->r[3] = 0x0203AD90u + 3 * (6 * 0x20 + 0x40);
    c->r[14] = 0x080091C5u;
    c->cpsr = flags_cmp(c->cpsr, 1, 1);
    c->r[15] = ret;
    return 700;
}

/* 0x0800A368 PanelUpdateFlags(r0 = col, r1 = row): flags = base(type) | type |
 * owner << 5 | 0x80 if an object stands on it | the occupants' bits
 * (sub_0800A3F8: for each bit of 0x020360C0[row * 8 + col], MSB first, the
 * upper half of +0x58 of the n-th 0x90-byte object at [sl+0x30]).
 * push {r4-r7, lr}. */
static int hle_panel_update_flags(Emu* emu, EmuCpu* c, void* user) {
    uint32_t col = c->r[0], row = c->r[1], sp = c->r[13], ret = c->r[14];
    struct RomPanelGridCell* p = RomPanelGridGetPtr(panel_grid(emu), (s32) col, (s32) row);
    if (p && p->type >= 12) return -1;  /* past the flag table: not modelled */
    const uint32_t w[5] = { c->r[4], c->r[5], c->r[6], c->r[7], ret };
    push_words(emu, sp, w, 5);
    panel_ptr(emu, col, row, c);
    int cyc = 60;
    if (!p) {
        c->cpsr = nz(c->cpsr, 0);
        c->r[14] = 0x0800A373u;
        if (MUTATE(user)) c->r[0] ^= 1;
    } else {
        u32 base = RomPanelBaseFlags(p->type);
        uint32_t own = base | p->type | (uint32_t) p->owner << 5;
        if (emu_read32(emu, c->r[0] + 0x14)) own |= 0x80;
        uint32_t mask = emu_read32(emu, 0x020360C0u + 4 * (row * 8 + col));
        uint32_t obj = emu_read32(emu, c->r[10] + 0x30), bits = 0, last = base;
        for (;;) {
            uint32_t carry = mask >> 31;
            mask <<= 1;
            if (carry) {
                last = emu_read32(emu, obj + 0x58) & 0xFFFF0000u;
                bits |= last;
            } else if (!mask) {
                break;
            }
            obj += 0x90;
            cyc += 14;
        }
        uint32_t flags = own | bits;
        if (MUTATE(user)) flags ^= 1;
        p->flags = flags;
        c->r[0] = bits;
        c->r[1] = obj;
        c->r[2] = 0;
        c->r[3] = last;
        c->r[14] = 0x0800A39Du;
        c->cpsr = nz(set_cv(c->cpsr, 0, 0), flags);
    }
    c->r[15] = ret;
    return cyc;
}

/* 0x08009F40 PanelCount(r0 = type, r1 = owner): r0 = matching cells. Locals
 * {col, row, type, owner, count} below the pushed lr; r2 = the last word the
 * last cell was compared with. */
static int hle_panel_count(Emu* emu, EmuCpu* c, void* user) {
    uint32_t type = c->r[0], owner = c->r[1], sp = c->r[13], ret = c->r[14];
    if (type > 0xFF || owner > 0xFF) return -1;  /* the C takes bytes */
    struct RomPanelGrid g;
    panel_query_grid(emu, &g);
    u32 n = RomPanelCountByTypeOwner(&g, (u8) type, (u8) owner);
    if (MUTATE(user)) n += 1;
    const uint32_t w[7] = { 0x08009F5Du, 1, 4, type, owner, n, ret };
    push_words(emu, sp, w, 7);
    c->r[0] = n;
    c->r[1] = 4;
    c->r[2] = g.cells[2][5].owner == owner ? type : owner;
    c->r[3] = 2;
    c->r[14] = PANEL_GET_PTR_LR;
    c->cpsr = flags_cmp(c->cpsr, 4, 3);
    c->r[15] = ret;
    return 1700;
}

/* 0x08009F90 PanelCountNotTypeByOwner(r0 = type, r1 = owner):
 * push {r4, r6, r7, lr}; r0 = count, r1 = 0, r2 = type, r3 = owner. */
static int hle_panel_count_not(Emu* emu, EmuCpu* c, void* user) {
    uint32_t type = c->r[0], owner = c->r[1], sp = c->r[13], ret = c->r[14];
    if (type > 0xFF || owner > 0xFF) return -1;
    struct RomPanelGrid g;
    panel_query_grid(emu, &g);
    u32 n = RomPanelCountNotTypeByOwner(&g, (u8) type, (u8) owner);
    /* the count before the last cell (col 1, row 1), as pushed around its lookup */
    const struct RomPanelCell* last = &g.cells[0][0];
    uint32_t before = n - (last->owner == owner && last->type != type);
    if (MUTATE(user)) n += 1;
    const uint32_t w[10] = { 0x08009FA3u, 1, 1, type, owner, before, c->r[4], c->r[6], c->r[7], ret };
    push_words(emu, sp, w, 10);
    c->r[0] = n;
    c->r[1] = 0;
    c->r[2] = type;
    c->r[3] = owner;
    c->r[14] = PANEL_GET_PTR_LR;
    c->cpsr = nz(set_cv(c->cpsr, 0, 0), n);
    c->r[15] = ret;
    return 1700;
}

/* 0x0800A000 PanelCollectMatching(r2 = required, r3 = forbidden, r7 = out):
 * push {r4, r6, lr}; out[] = row << 4 | col, rows 3..1, cols 6..1; r0 = count. */
static int hle_panel_collect(Emu* emu, EmuCpu* c, void* user) {
    uint32_t req = c->r[2], forbid = c->r[3], out = c->r[7], sp = c->r[13], ret = c->r[14];
    /* the asm stores as it goes: decline an output over its own frames or the grid */
    if ((out < sp && out + 18 > sp - 48) || (out < PANEL_GRID + PANEL_GRID_SIZE && out + 18 > PANEL_GRID)) return -1;
    struct RomPanelGrid g;
    panel_query_grid(emu, &g);
    u8 packed[18];
    u32 n = RomPanelCollectMatching(&g, req, forbid, packed);
    uint8_t* host = n ? ram_span(emu, out, n) : NULL;
    if (n && !host) return -1;
    if (n) memcpy(host, packed, n);
    uint32_t before = n - (n && packed[n - 1] == 0x11);
    if (MUTATE(user)) {
        if (n) host[0] ^= 1;
        else n = 1;
    }
    const uint32_t w[11] = { 0x08009A8Du, 0x0800A00Fu, 1, 1, req, forbid, before, out, c->r[4], c->r[6], ret };
    push_words(emu, sp, w, 11);
    c->r[0] = n;
    c->r[1] = 0;
    c->r[14] = PANEL_GET_PTR_LR;
    c->cpsr = nz(set_cv(c->cpsr, 0, 0), n);
    c->r[15] = ret;
    return 1900;
}

/* 0x0800A1AE PanelFindFrontmostInRow(r0 = side, r1 = row, r2 = required, r3 =
 * forbidden): scans cols from 6 - 5 * side; r0 = the column or 0, r1-r3 kept.
 * push {r4, r5, lr}, push {r0-r3} around PanelMatchesMasks and PanelInBounds. */
static int hle_panel_frontmost(Emu* emu, EmuCpu* c, void* user) {
    uint32_t side = c->r[0], row = c->r[1], req = c->r[2], forbid = c->r[3], sp = c->r[13], ret = c->r[14];
    if (side > 1) return -1;  /* the asm's step is -(2 side - 1): others may not end */
    struct RomPanelGrid g;
    panel_query_grid(emu, &g);
    u32 found = RomPanelFindFrontmostInRow(&g, side, (s32) row, req, forbid);
    uint32_t step = side ? 1u : 0xFFFFFFFFu;
    const uint32_t w[3] = { c->r[4], c->r[5], ret };
    push_words(emu, sp, w, 3);
    /* replay the loop for the stack words and the flags of its last calls */
    EmuCpu t = *c;
    uint32_t x = 6 - 5 * side;
    for (;;) {
        const uint32_t a[4] = { x, row, req, forbid };
        push_words(emu, sp - 12, a, 4);
        t.r[0] = x, t.r[1] = row, t.r[2] = req, t.r[3] = forbid, t.r[4] = side, t.r[5] = step;
        panel_matches_call(emu, &t, sp - 28, 0x0800A1CDu);
        if (t.r[0]) {
            c->r[14] = PANEL_GET_PTR_LR;
            c->cpsr = nz(t.cpsr, x);
            break;
        }
        x += step;
        const uint32_t b[4] = { x, row, req, forbid };
        push_words(emu, sp - 12, b, 4);
        t.r[0] = x, t.r[1] = row;
        panel_in_bounds(&t);
        if (!t.r[0]) {
            x = 0;
            c->r[14] = 0x0800A1DBu;
            c->cpsr = nz(t.cpsr, 0);
            break;
        }
    }
    u32 r = found;
    if (MUTATE(user)) r ^= 1;
    c->r[0] = r;
    c->r[15] = ret;
    return 250;
}

/* ---- battle state (sl+0x18): flags +0x32, the turn queue +0x58 ---- */

static uint32_t battle_state(Emu* emu, const EmuCpu* c) { return emu_read32(emu, c->r[10] + 0x18); }

/* 0x08007A74/80/8C: |= r0, &= ~r0, read; r1 = the state, r2 = the new word */
static int flags_op(Emu* emu, EmuCpu* c, void* user, int op) {
    uint32_t st = battle_state(emu, c);
    u16* f = (u16*) (void*) ram_ptr(emu, st + 0x32, 2);
    if (!f || (st & 1)) return -1;
    if (op < 0) {
        c->r[0] = RomBattleFlagsGet(f);
        if (MUTATE(user)) c->r[0] ^= 1;
    } else {
        uint32_t old = *f, mask = c->r[0];
        if (op) RomBattleFlagsClear(f, (u16) mask);
        else RomBattleFlagsSet(f, (u16) mask);
        if (MUTATE(user)) *f ^= 1;
        c->r[2] = op ? old & ~mask : old | mask;
        c->cpsr = nz(c->cpsr, c->r[2]);
    }
    c->r[1] = st;
    c->r[15] = c->r[14];
    return op < 0 ? 16 : 22;
}
static int hle_battle_flags_set(Emu* e, EmuCpu* c, void* u) { return flags_op(e, c, u, 0); }
static int hle_battle_flags_clear(Emu* e, EmuCpu* c, void* u) { return flags_op(e, c, u, 1); }
static int hle_battle_flags_get(Emu* e, EmuCpu* c, void* u) { return flags_op(e, c, u, -1); }

/* 0x08007948 BattleIsTimeStop: push {lr}; bl FlagsGet; r0 &= 4, r1 = 4 */
static int hle_battle_is_time_stop(Emu* emu, EmuCpu* c, void* user) {
    uint32_t st = battle_state(emu, c), ret = c->r[14];
    const uint32_t w[1] = { ret };
    push_words(emu, c->r[13], w, 1);
    u32 r = RomBattleIsTimeStop(emu_read16(emu, st + 0x32));
    if (MUTATE(user)) r ^= 4;
    c->r[0] = r;
    c->r[1] = 4;
    c->r[14] = 0x0800794Fu;
    c->cpsr = nz(c->cpsr, r);
    c->r[15] = ret;
    return 45;
}

/* 0x08007954 BattleInputClear: 2 x 8 bytes at 0x02037C40 */
#define BATTLE_INPUT 0x02037C40u

static int hle_battle_input_clear(Emu* emu, EmuCpu* c, void* user) {
    struct RomBattleInputState* s = (struct RomBattleInputState*) (void*) ram_ptr(emu, BATTLE_INPUT, 16);
    RomBattleInputClear(s);
    if (MUTATE(user)) s[0].held = 1;
    c->r[0] = BATTLE_INPUT + 8;
    c->r[1] = 0;
    c->cpsr = flags_add(c->cpsr, BATTLE_INPUT, 8);
    c->r[15] = c->r[14];
    return 30;
}

/* 0x08007964 BattleInputUpdate(r0 = side, r1 = held): r0 = ~r1, r2 = released, r3 = the side's entry */
static int hle_battle_input_update(Emu* emu, EmuCpu* c, void* user) {
    uint32_t side = c->r[0], held = c->r[1];
    if (side >= 2) return -1;  /* the asm writes any index */
    struct RomBattleInputState* s = (struct RomBattleInputState*) (void*) ram_ptr(emu, BATTLE_INPUT, 16);
    uint32_t prev = s[side].held;
    RomBattleInputUpdate(s, side, (u16) held);
    if (MUTATE(user)) s[side].pressed ^= 1;
    c->r[0] = ~held;
    c->r[2] = prev & ~held;
    c->r[3] = BATTLE_INPUT + 8 * side;
    c->cpsr = nz(set_cv(c->cpsr, 0, 0), c->r[2]);
    c->r[15] = c->r[14];
    return 30;
}

/* 0x08007C00: r0 = 1 if [[sl]] != 8 or 0x0203F6D4[1] == 2, else 0; push {lr} */
static int hle_battle_not_fighting_mode8(Emu* emu, EmuCpu* c, void* user) {
    uint32_t main_state = emu_read32(emu, c->r[10]), ret = c->r[14];
    uint8_t mode = (uint8_t) emu_read8(emu, main_state), link = (uint8_t) emu_read8(emu, 0x0203F6D5u);
    const uint32_t w[1] = { ret };
    push_words(emu, c->r[13], w, 1);
    u32 r = RomBattleIsNotFightingMode8(mode, link);
    c->r[1] = mode;
    c->r[3] = main_state;
    if (mode != 8) {
        c->cpsr = flags_cmp(c->cpsr, mode, 8);
    } else {
        c->r[1] = link;
        c->r[3] = 0x0203F6D4u;
        c->cpsr = flags_cmp(c->cpsr, link, 2);
        if (link != 2) c->cpsr = nz(c->cpsr, 0);
    }
    if (MUTATE(user)) r ^= 1;
    c->r[0] = r;
    c->r[15] = ret;
    return 45;
}

/* 0x08007F04 BattleQueueIsHead(r5 = actor): slot 0 == actor id (+0x0E) */
#define QUEUE_OFF 0x58u

static struct RomBattleTurnQueue* battle_queue(Emu* emu, const EmuCpu* c) {
    return (struct RomBattleTurnQueue*) (void*) ram_ptr(emu, battle_state(emu, c) + QUEUE_OFF, 8);
}

static int hle_battle_queue_is_head(Emu* emu, EmuCpu* c, void* user) {
    struct RomBattleTurnQueue* q = battle_queue(emu, c);
    if (!q) return -1;
    u8 id = (u8) emu_read8(emu, c->r[5] + 0x0E);
    u32 r = RomBattleQueueIsHead(q, id);
    if (MUTATE(user)) r ^= 1;
    c->r[0] = r;
    c->r[1] = id;
    c->r[2] = r;
    c->cpsr = nz(set_cv(c->cpsr, 0, 0), r);
    c->r[15] = c->r[14];
    return 30;
}

/* 0x08007F1C BattleQueueEnter(r5 = actor): push {r7, lr}; r0 = 1 if appended,
 * r1 = the last slot read, r2 = the id; C = 1, V = 0 on every path. */
static int hle_battle_queue_enter(Emu* emu, EmuCpu* c, void* user) {
    struct RomBattleTurnQueue* q = battle_queue(emu, c);
    if (!q) return -1;
    u8 id = (u8) emu_read8(emu, c->r[5] + 0x0E);
    const uint32_t w[2] = { c->r[7], c->r[14] };
    push_words(emu, c->r[13], w, 2);
    uint32_t last = 0;
    for (uint32_t i = 0; i < 8; ++i) {
        last = q->slots[i];
        if (last == id || last == 0xFF) break;
    }
    u32 r = RomBattleQueueEnter(q, id);
    if (MUTATE(user)) r ^= 1;
    c->r[0] = r;
    c->r[1] = last;
    c->r[2] = id;
    c->cpsr = set_cv(nz(c->cpsr, r), 1, 0);
    c->r[15] = w[1];
    return 80;
}

/* 0x08007F46 BattleQueueLeave(r5 = actor): push {lr}, then move_up
 * (0x08007F6A, push {r4, lr}). r1 = r3 = slot 7's address, r2 = the id; r0 =
 * 0xFF if move_up filled, else the byte it read from slot 6. */
static int hle_battle_queue_leave(Emu* emu, EmuCpu* c, void* user) {
    uint32_t at = battle_state(emu, c) + QUEUE_OFF, ret = c->r[14];
    struct RomBattleTurnQueue* q = battle_queue(emu, c);
    if (!q) return -1;
    u8 id = (u8) emu_read8(emu, c->r[5] + 0x0E);
    const uint32_t w[3] = { c->r[4], 0x08007F69u, ret };
    push_words(emu, c->r[13], w, 3);
    uint32_t kept = 0;
    for (uint32_t i = 0; i < 7; ++i)
        if (q->slots[i] != id && q->slots[i] != 0xFF) ++kept;
    uint8_t slot6 = q->slots[6] == id ? 0xFF : q->slots[6];
    RomBattleQueueLeave(q, id);
    if (MUTATE(user)) q->slots[0] ^= 1;
    c->r[0] = kept < 7 ? 0xFF : slot6;
    c->r[1] = at + 7;
    c->r[2] = id;
    c->r[3] = at + 7;
    c->r[14] = 0x08007F69u;
    c->cpsr = flags_cmp(c->cpsr, at + 7, at + 7);
    c->r[15] = ret;
    return 250;
}

/* ---- actor leaves (r5 = actor): coordinates and HP ---- */

/* 0x0800AB20 WorldToPanel(r0 = x, r1 = y, 16.16): two BIOS Div; r0 = col, r1 =
 * row, r3 = |row|. push {r5, r6, lr}, push {col} around the second Div. */
static int hle_world_to_panel(Emu* emu, EmuCpu* c, void* user) {
    uint32_t sp = c->r[13], ret = c->r[14];
    s32 col = 0, row = 0;
    RomBattleWorldToPanel((s32) c->r[0], (s32) c->r[1], &col, &row);
    const uint32_t w[4] = { (uint32_t) col, c->r[5], c->r[6], ret };
    push_words(emu, sp, w, 4);
    if (MUTATE(user)) col += 1;
    c->r[0] = (uint32_t) col;
    c->r[1] = (uint32_t) row;
    c->r[3] = abs32((uint32_t) row);
    c->cpsr = nz(set_cv(c->cpsr, 0, 0), (uint32_t) row);
    c->r[15] = ret;
    return 220;
}

/* 0x0800AB3E PanelToWorld(r0 = col, r1 = row, signed bytes): r2 = the y origin;
 * flags of the last adds */
static int hle_panel_to_world(Emu* emu, EmuCpu* c, void* user) {
    (void) emu;
    s32 wx = 0, wy = 0;
    RomBattlePanelToWorld((s8) c->r[0], (s8) c->r[1], &wx, &wy);
    uint32_t yo = 0xFFEC0000u;
    c->cpsr = flags_add(c->cpsr, (uint32_t) wy - yo, yo);
    if (MUTATE(user)) wx ^= 1;
    c->r[0] = (uint32_t) wx;
    c->r[1] = (uint32_t) wy;
    c->r[2] = yo;
    c->r[15] = c->r[14];
    return 30;
}

/* 0x0800AB8A SideFacingDir(r0 = side): +1 / -1; rsbs flags */
static int hle_side_facing_dir(Emu* emu, EmuCpu* c, void* user) {
    (void) emu;
    uint32_t side = c->r[0];
    if (side > 0xFF) return -1;  /* the C takes a byte */
    s32 r = RomBattleSideFacingDir((u8) side);
    c->cpsr = flags_cmp(c->cpsr, 0, 0u - (uint32_t) r);
    if (MUTATE(user)) r += 1;
    c->r[0] = (uint32_t) r;
    c->r[15] = c->r[14];
    return 10;
}

/* 0x0800AB92 BattleActorSubHP(r0 = damage, r5 = actor): HP +0x24; r1 = the new HP */
static int hle_actor_sub_hp(Emu* emu, EmuCpu* c, void* user) {
    uint32_t at = c->r[5] + 0x24, dmg = c->r[0];
    if ((at & 1) || !ram_ptr(emu, at, 2)) return -1;
    uint32_t hp = emu_read16(emu, at);
    s16 v = RomBattleSubHpClamped((s16) hp, (s32) dmg);
    if (MUTATE(user)) v ^= 1;
    emu_write16(emu, at, (uint16_t) v);
    c->cpsr = flags_cmp(c->cpsr, hp, dmg);
    c->r[1] = hp - dmg;
    if (cond_lt(c->cpsr)) c->r[1] = 0, c->cpsr = nz(c->cpsr, 0);
    c->r[15] = c->r[14];
    return 20;
}

/* 0x0800ABBA BattleActorAddHP(r0 = amount, r5 = actor): +0x24 capped at +0x26
 * (signed); r0 = the cap, r1 = the new HP */
static int hle_actor_add_hp(Emu* emu, EmuCpu* c, void* user) {
    uint32_t at = c->r[5] + 0x24, amount = c->r[0];
    if ((at & 1) || !ram_ptr(emu, at, 4)) return -1;
    u16 hp = (u16) emu_read16(emu, at), max = (u16) emu_read16(emu, at + 2);
    uint32_t sum = hp + amount;
    RomBattleActorAddHP(&hp, max, (s32) amount);
    if (MUTATE(user)) hp ^= 1;
    emu_write16(emu, at, hp);
    c->cpsr = flags_cmp(c->cpsr, sum, max);
    c->r[0] = max;
    c->r[1] = sum;
    if (!cond_le(c->cpsr)) c->r[1] = max, c->cpsr = nz(set_cv(c->cpsr, 0, 0), max);  /* adds r1, r0, #0 */
    c->r[15] = c->r[14];
    return 22;
}

/* 0x0800AC20 BattleSumHitSlots(r5 = actor): [r5+0x54]+0x28 = the sum of the 5
 * halfwords at +0x2A; push {r4, lr}; r0 = sum, r1 = 0, r2 = the last, r3 = the struct */
static int hle_sum_hit_slots(Emu* emu, EmuCpu* c, void* user) {
    uint32_t st = emu_read32(emu, c->r[5] + 0x54);
    if ((st & 1) || !ram_ptr(emu, st + 0x28, 12)) return -1;
    const uint32_t w[2] = { c->r[4], c->r[14] };
    push_words(emu, c->r[13], w, 2);
    u16 slots[5], total = 0;
    for (uint32_t i = 0; i < 5; ++i) slots[i] = (u16) emu_read16(emu, st + 0x2A + 2 * i);
    u32 sum = RomBattleSumHitSlots(slots, &total);
    if (MUTATE(user)) total ^= 1;
    emu_write16(emu, st + 0x28, total);
    c->r[0] = sum;
    c->r[1] = 0;
    c->r[2] = slots[4];
    c->r[3] = st;
    c->cpsr = flags_cmp(c->cpsr, 1, 1);
    c->r[15] = w[1];
    return 80;
}

/* 0x08009ADC PanelUpdateFlagsCall(r0 = col, r1 = row): push {lr}; ldr r2,
 * =PanelUpdateFlags; mov lr, pc; bx r2; pop {pc}. The callee's pushed lr is the
 * even 0x08009AE4 (mov lr, pc), so the call is made by hand, not with hle_call. */
static void b_update_flags_call(HleNest* n) {
    hle_push(n, 0, true);
    n->c.r[2] = 0x0800A369u;
    EmuHleFn fn = hle_callee("PanelUpdateFlags");
    uint32_t pc = n->c.r[15];
    n->c.r[14] = 0x08009AE4u;
    int cyc = fn ? fn(n->emu, &n->c, NULL) : -1;
    n->c.r[15] = pc;
    if (cyc < 0) { n->fail = true; return; }
    n->cyc += cyc + 6;
    hle_pop(n, 0, true);
}

/* 0x08009DC4 PanelSetType(r0 = col, r1 = row, r2 = type), BN4_SET_PANEL_TYPE:
 * push {r4-r6, lr}; a cell whose type is not 0 gets type = r2 and +0x12 =
 * 0xBE (the C makes both stores), then PanelUpdateFlagsCall(col, row). An
 * out-of-range cell (GetPanelPtr 0) makes the asm read address 0: declined. */
static void b_panel_set_type(HleNest* n) {
    uint32_t col = n->c.r[0], row = n->c.r[1], type = n->c.r[2];
    hle_push(n, 0x70u, true);
    n->c.r[4] = col, n->c.r[5] = row, n->c.r[6] = type;
    hle_call(n, "PanelGetPtrCall", 0x08009DCCu);
    if (n->fail) return;
    uint32_t cell = n->c.r[0];
    if (!cell) { n->fail = true; return; }
    uint32_t cur = emu_read8(n->emu, cell);
    n->c.r[3] = cur;
    hle_nz(n, cur);
    if (cur) {
        RomPanelSetType(panel_grid(n->emu), (s32) col, (s32) row, (u8) type);
        n->c.r[1] = 0xBE;
        hle_adds(n, col, 0);
        hle_adds(n, row, 0);
        n->c.r[0] = col, n->c.r[1] = row;
        hle_call(n, "PanelUpdateFlagsCall", 0x08009DE0u);
        if (n->fail) return;
    }
    hle_pop(n, 0x70u, true);
}
HLE_BODY(hle_update_flags_call, b_update_flags_call, 12, false)  /* estimate */
HLE_BODY(hle_panel_set_type, b_panel_set_type, 24, true)         /* estimate */

const HleDef hle_defs_battle_panels[] = {
    { "BattleLoadFieldLayout", 0x080091BCu, 0, 0x1C07B5B0u, hle_load_field_layout, { 0x080091EAu }, false, true },
    { "PanelSnapshotTypesOwners", 0x08009A38u, 0, 0x2400B520u, hle_panel_snapshot, { 0x08009A52u }, false, false },
    { "PanelGetFlags", 0x08009A86u, 0, 0xF000B500u, hle_panel_get_flags, { 0x08009A92u, 0x08009A96u }, false, false },
    { "PanelGetPtrCall", 0x08009ABCu, 0, 0x4A02B500u, hle_panel_get_ptr_call, { 0x08009AC4u }, false, true },
    { "PanelUpdateFlagsCall", 0x08009ADCu, 0, 0x4A02B500u, hle_update_flags_call, { 0x08009AE4u }, false, false },
    { "PanelSetType", 0x08009DC4u, 0, 0x1C04B570u, hle_panel_set_type, { 0x08009DE4u }, false, false },
    { "PanelHighlight", 0x08009DA0u, 0, 0x1C02B500u, hle_panel_highlight, { 0x08009DBCu }, false, false },
    { "AreaArmColStealTimer", 0x08009E22u, 0, 0x49020080u, hle_area_arm_steal_timer, { 0x08009E2Cu }, false, false },
    { "PanelInBounds", 0x08009E98u, 0, 0x28063801u, hle_panel_in_bounds, { 0x08009EA6u, 0x08009EAAu }, false, true },
    { "PanelMatchesMasks", 0x08009EACu, 0, 0x1C14B530u, hle_panel_matches, { 0x08009EC6u, 0x08009ECAu }, false, false },
    { "PanelIsFloor", 0x08009ED8u, 0, 0xF7FFB500u, hle_panel_is_floor, { 0x08009EE2u }, false, false },
    { "PanelCountByTypeOwner", 0x08009F40u, 0, 0xB085B500u, hle_panel_count, { 0x08009F8Eu }, false, false },
    { "PanelCountNotTypeByOwner", 0x08009F90u, 0, 0x1C02B5D0u, hle_panel_count_not, { 0x08009FC0u }, false, false },
    { "PanelCollectMatching", 0x0800A000u, 0, 0x2600B550u, hle_panel_collect, { 0x0800A02Eu }, false, false },
    { "PanelFindFrontmostInRow", 0x0800A1AEu, 0, 0xB40FB530u, hle_panel_frontmost, { 0x0800A1E2u }, false, false },
    { "PanelUpdateFlags", 0x0800A368u, 0, 0x1C04B5F0u, hle_panel_update_flags, { 0x0800A3A0u }, false, true },
    { "PanelGetPtr", 0x0800A3D8u, 0, 0x2B061E43u, hle_panel_get_ptr, { 0x0800A3EEu, 0x0800A3F2u }, false, true },
    { "BattleFlagsSet", 0x08007A74u, 0, 0x69894651u, hle_battle_flags_set, { 0x08007A7Eu }, false, false },
    { "BattleFlagsClear", 0x08007A80u, 0, 0x69894651u, hle_battle_flags_clear, { 0x08007A8Au }, false, false },
    { "BattleFlagsGet", 0x08007A8Cu, 0, 0x69894651u, hle_battle_flags_get, { 0x08007A92u }, false, true },
    { "BattleIsTimeStop", 0x08007948u, 0, 0xF000B500u, hle_battle_is_time_stop, { 0x08007952u }, false, true },
    { "BattleInputClear", 0x08007954u, 0, 0x21004809u, hle_battle_input_clear, { 0x08007962u }, false, true },
    { "BattleInputUpdate", 0x08007964u, 0, 0x4B0500C0u, hle_battle_input_update, { 0x0800797Au }, false, true },
    { "BattleIsNotFightingMode8", 0x08007C00u, 0, 0x2001B500u, hle_battle_not_fighting_mode8, { 0x08007C18u }, false, true },
    { "BattleQueueIsHead", 0x08007F04u, 0, 0x69804650u, hle_battle_queue_is_head, { 0x08007F1Au }, false, true },
    { "BattleQueueEnter", 0x08007F1Cu, 0, 0x4657B580u, hle_battle_queue_enter, { 0x08007F40u, 0x08007F44u }, false, true },
    { "BattleQueueLeave", 0x08007F46u, 0, 0x4653B500u, hle_battle_queue_leave, { 0x08007F68u }, false, true },
    { "BattleWorldToPanel", 0x0800AB20u, 0, 0x1C0EB560u, hle_world_to_panel, { 0x0800AB3Cu }, true, false },
    { "BattlePanelToWorld", 0x0800AB3Eu, 0, 0x06002228u, hle_panel_to_world, { 0x0800AB5Au }, false, true },
    { "BattleSideFacingDir", 0x0800AB8Au, 0, 0x38010040u, hle_side_facing_dir, { 0x0800AB90u }, false, true },
    { "BattleActorSubHP", 0x0800AB92u, 0, 0x1A098CA9u, hle_actor_sub_hp, { 0x0800AB9Cu }, false, true },
    { "BattleActorAddHP", 0x0800ABBAu, 0, 0x18098CA9u, hle_actor_add_hp, { 0x0800ABC8u }, false, false },
    { "BattleSumHitSlots", 0x0800AC20u, 0, 0x6D6BB510u, hle_sum_hit_slots, { 0x0800AC38u }, false, false },
};
const int hle_n_battle_panels = (int) (sizeof hle_defs_battle_panels / sizeof hle_defs_battle_panels[0]);

/* --hle-fuzz inputs for this area's functions: n = the name, c = the registers
 * (r0-r7 random already), sl = the toolkit pointer of the last real call. */
void hle_fuzz_battle_panels(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    (void) emu, (void) n, (void) c, (void) sl;
    /* C-3 batch 1: the grid and the battle state in place, other inputs in
     * C3_SCRATCH (spent state: nothing runs after the fuzz) */
    if (!strcmp(n, "BattleLoadFieldLayout")) {
        c->r[0] = frand() % 40;
        return;
    }
    if (!strncmp(n, "Panel", 5) || !strcmp(n, "AreaArmColStealTimer")) {
        static const uint32_t bits[10] = { 0x10, 0x20, 0x40, 0x80, 0x100, 0x20000, 0x00800000u, 0x0F000000u, 0x00200000u, 0x00400000u };
        for (uint32_t i = 0; i < 40; ++i) {
            uint32_t at = PANEL_GRID + 0x20 * i, f = 0;
            for (uint32_t k = 0; k < 3; ++k) f |= bits[frand() % 10];
            emu_write8(emu, at, (uint8_t) (frand() % 12));
            emu_write8(emu, at + 1, (uint8_t) (frand() % 2));
            emu_write32(emu, at + 4, frand() % 4 ? f : 0);
            emu_write32(emu, at + 0x14, frand() % 3 ? 0 : frand());
            emu_write32(emu, 0x020360C0u + 4 * i, frand() % 3 ? 0 : frand() % 2 ? frand() : 0x80000000u >> (frand() % 32));
        }
        uint32_t col = frand() % 4 ? 1 + frand() % 6 : fsmall(9), row = frand() % 4 ? 1 + frand() % 3 : fsmall(6);
        if (frand() % 16 == 0) col = frand();
        c->r[0] = col, c->r[1] = row;
        uint32_t req = frand() % 2 ? 0 : bits[frand() % 10], forbid = frand() % 2 ? 0 : bits[frand() % 10];
        if (!strcmp(n, "PanelMatchesMasks")) c->r[2] = req, c->r[3] = forbid;
        if (!strncmp(n, "PanelCount", 10)) c->r[0] = frand() % 16 ? frand() % 12 : frand() % 0x200, c->r[1] = frand() % 2;
        if (!strcmp(n, "PanelCollectMatching")) c->r[2] = req, c->r[3] = forbid, c->r[7] = C3_SCRATCH + 4 * (frand() % 8);
        if (!strcmp(n, "PanelFindFrontmostInRow")) c->r[0] = frand() % 2, c->r[1] = row, c->r[2] = req, c->r[3] = forbid;
        if (!strcmp(n, "AreaArmColStealTimer")) c->r[0] = 1 + frand() % 6;
        if (!strcmp(n, "PanelSetType")) c->r[2] = frand() % 8 ? frand() % 12 : frand();
        return;
    }
    if (!strncmp(n, "Battle", 6)) {
        uint32_t st = emu_read32(emu, sl + 0x18), actor = C3_SCRATCH + 0x100, ai = C3_SCRATCH + 0x200;
        for (uint32_t k = 0; k < 0x60; k += 4) emu_write32(emu, actor + k, frand()), emu_write32(emu, ai + k, frand());
        emu_write32(emu, actor + 0x54, ai);
        emu_write16(emu, st + 0x32, (uint16_t) frand());
        for (uint32_t k = 0; k < 8; ++k) emu_write8(emu, st + QUEUE_OFF + k, (uint8_t) (frand() % 2 ? 0xFF : frand() % 10));
        emu_write8(emu, actor + 0x0E, (uint8_t) (frand() % 16 ? frand() % 10 : 0xFF));
        c->r[5] = actor;
        if (!strcmp(n, "BattleInputUpdate")) {
            for (uint32_t k = 0; k < 16; k += 4) emu_write32(emu, BATTLE_INPUT + k, frand());
            c->r[0] = frand() % 2;
        } else if (!strcmp(n, "BattleInputClear")) {
            for (uint32_t k = 0; k < 16; k += 4) emu_write32(emu, BATTLE_INPUT + k, frand());
        } else if (!strcmp(n, "BattleIsNotFightingMode8")) {
            emu_write8(emu, emu_read32(emu, sl), (uint8_t) (frand() % 2 ? 8 : frand() % 16));
            emu_write8(emu, 0x0203F6D5u, (uint8_t) (frand() % 2 ? 2 : frand() % 4));
        } else if (!strcmp(n, "BattleSideFacingDir")) {
            c->r[0] = frand() % 4 ? frand() % 2 : frand() % 0x100;
        } else if (!strcmp(n, "BattleWorldToPanel")) {
            if (frand() % 4) c->r[0] = fsmall(0x100) << 16 | (frand() & 0xFFFF), c->r[1] = fsmall(0x80) << 16 | (frand() & 0xFFFF);
        } else if (!strcmp(n, "BattleActorSubHP") || !strcmp(n, "BattleActorAddHP")) {
            uint32_t k = frand() % 4;
            emu_write16(emu, actor + 0x24, (uint16_t) (k == 0 ? frand() : frand() % 2000));
            emu_write16(emu, actor + 0x26, (uint16_t) (k == 0 ? frand() : frand() % 2000));
            c->r[0] = frand() % 8 == 0 ? frand() : frand() % 4 ? frand() % 2000 : fsmall(200);
        } else if (!strncmp(n, "BattleFlags", 11)) {
            c->r[0] = frand() % 2 ? frand() & 0xFFFF : frand();
        } else if (!strcmp(n, "BattleSumHitSlots")) {
            if (frand() % 4 == 0)
                for (uint32_t k = 0; k < 5; ++k) emu_write16(emu, ai + 0x2A + 2 * k, 0xFFFF);
        }
        return;
    }
}
