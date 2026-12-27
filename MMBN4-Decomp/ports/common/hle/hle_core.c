/* The HLE harness: install, report, --hle probe, --hle check and --hle-fuzz,
 * over the table that registry.c joins from the hook areas (the files in this folder). */
#include "hle_util.h"

/* ---- the table: every area's rows, joined once in registry order ---- */
static HleDef g_defs[HLE_MAX_DEFS];
static int g_def_area[HLE_MAX_DEFS];
static int g_n_defs = -1;
#define DEFS g_defs
#define N_DEFS g_n_defs

/* Joins the areas' rows; a table over HLE_MAX_DEFS rows, or a name or Red Sun
 * address used twice, is a build mistake and stops the program. */
static void defs_init(void) {
    if (g_n_defs >= 0) return;
    int n = 0;
    for (int a = 0; a < hle_n_areas; ++a)
        for (int j = 0; j < *hle_areas[a].n; ++j) {
            const HleDef* d = &hle_areas[a].defs[j];
            for (int i = 0; i < n; ++i)
                if (!strcmp(g_defs[i].name, d->name) || g_defs[i].addr == d->addr) {
                    fprintf(stderr, "hle: %s (%s) clashes with %s (%s)\n", d->name, hle_areas[a].file, g_defs[i].name,
                            hle_areas[g_def_area[i]].file);
                    exit(2);
                }
            if (n == HLE_MAX_DEFS) {
                fprintf(stderr, "hle: more than %d hook rows: raise HLE_MAX_DEFS\n", HLE_MAX_DEFS);
                exit(2);
            }
            g_def_area[n] = a;
            g_defs[n++] = *d;
        }
    g_n_defs = n;
}

/* This ROM's address shift for DEFS (0 for Red Sun), or -1 if not BN4 US. */
static int64_t rom_delta(const Emu* emu, const HleDef* d) {
    char code[16];
    emu_game_code(emu, code);
    if (!strcmp(code, "AGB-B4WE")) return 0;
    if (!strcmp(code, "AGB-B4BE")) return d->bm_delta;
    return -1;
}

/* Checks the function is where DEFS says (first word, and every return is a
 * pop {.., pc}, mov pc, lr or bx lr). Returns its shift, or -1 with a message. */
static int64_t def_locate(Emu* emu, int i) {
    const HleDef* d = &DEFS[i];
    int64_t delta = rom_delta(emu, d);
    if (delta < 0) {
        fprintf(stderr, "hle: not a US BN4 ROM: no hooks\n");
        return -1;
    }
    uint32_t a = d->addr + (uint32_t) delta;
    /* two halfwords: a function may start on a halfword boundary, and the bus reads words aligned */
    if ((emu_read16(emu, a) | emu_read16(emu, a + 2) << 16) != d->first) {
        fprintf(stderr, "hle: %s: %08X does not start the expected code (ROM changed?)\n", d->name, (unsigned) a);
        return -1;
    }
    for (int e = 0; e < HLE_MAX_EXITS && d->exits[e]; ++e) {
        uint16_t op = (uint16_t) emu_read16(emu, d->exits[e] + (uint32_t) delta);
        if ((op & 0xFF00) != 0xBD00 && op != 0x46F7 && op != 0x4770) {
            fprintf(stderr, "hle: %s: no return at %08X\n", d->name, (unsigned) (d->exits[e] + (uint32_t) delta));
            return -1;
        }
    }
    return delta;
}

/* hook id per def, per Emu (at most 4 Emus, as in emu_mgba.c) */
static struct {
    const Emu* emu;
    int id[HLE_MAX_DEFS];
} g_installed[4];

static bool in_list(const char* list, const char* name) {
    if (!strcmp(list, "all")) return true;
    size_t n = strlen(name);
    for (const char* p = list; *p;) {
        const char* end = strchr(p, ',');
        size_t len = end ? (size_t) (end - p) : strlen(p);
        if (len == n && !strncmp(p, name, n)) return true;
        if (!end) break;
        p = end + 1;
    }
    return false;
}

int hle_install(Emu* emu, const char* list, const char* mutate) {
    defs_init();
    if (!list || !*list) return 0;
    /* every name in list must exist */
    if (strcmp(list, "all")) {
        for (const char* p = list; *p;) {
            const char* end = strchr(p, ',');
            size_t len = end ? (size_t) (end - p) : strlen(p);
            bool known = false;
            for (int i = 0; i < N_DEFS; ++i)
                if (strlen(DEFS[i].name) == len && !strncmp(p, DEFS[i].name, len)) known = true;
            if (!known) {
                fprintf(stderr, "hle: unknown hook '%.*s' (known: %s)\n", (int) len, p, hle_list());
                return -1;
            }
            if (!end) break;
            p = end + 1;
        }
    }
    if (mutate && *mutate) {
        bool known = false;
        for (int i = 0; i < N_DEFS; ++i) known |= !strcmp(DEFS[i].name, mutate);
        if (!known) {
            fprintf(stderr, "hle: unknown mutate target '%s'\n", mutate);
            return -1;
        }
    }
    int slot = -1;
    for (int i = 0; i < 4; ++i)
        if (!g_installed[i].emu || g_installed[i].emu == emu) { slot = i; break; }
    if (slot < 0) return -1;
    g_installed[slot].emu = emu;
    int count = 0;
    static int64_t deltas[HLE_MAX_DEFS];
    for (int i = 0; i < N_DEFS; ++i)  /* locate all before patching any, as in hle_check_install */
        if (in_list(list, DEFS[i].name) && (deltas[i] = def_locate(emu, i)) < 0) return -1;
    for (int i = 0; i < N_DEFS; ++i) {
        g_installed[slot].id[i] = -1;
        if (!in_list(list, DEFS[i].name)) continue;
        void* user = (mutate && !strcmp(mutate, DEFS[i].name)) ? (void*) emu : NULL;
        int64_t delta = deltas[i];
        int id = emu_hle_add(emu, DEFS[i].addr + (uint32_t) delta, DEFS[i].fn, user);
        if (id < 0) {
            fprintf(stderr, "hle: could not hook %s at %08X\n", DEFS[i].name, (unsigned) DEFS[i].addr);
            return -1;
        }
        g_installed[slot].id[i] = id;
        ++count;
    }
    return count;
}

void hle_report(const Emu* emu, FILE* out) {
    defs_init();
    for (int s = 0; s < 4; ++s) {
        if (g_installed[s].emu != emu) continue;
        for (int i = 0; i < N_DEFS; ++i)
            if (g_installed[s].id[i] >= 0)
                fprintf(out, "hle %-24s %08X hits=%llu\n", DEFS[i].name,
                        (unsigned) (DEFS[i].addr + (uint32_t) rom_delta(emu, &DEFS[i])),
                        (unsigned long long) emu_hle_hits(emu, g_installed[s].id[i]));
    }
}

const char* hle_required_list(void) {
    defs_init();
    static char buf[4096];
    if (!buf[0])
        for (int i = 0; i < N_DEFS; ++i)
            if (DEFS[i].required) {
                if (buf[0]) strcat(buf, ",");
                strcat(buf, DEFS[i].name);
            }
    return buf;
}

const char* hle_list(void) {
    defs_init();
    static char buf[8192];
    if (!buf[0]) {
        for (int i = 0; i < N_DEFS; ++i) {
            if (i) strncat(buf, ",", sizeof buf - strlen(buf) - 1);
            strncat(buf, DEFS[i].name, sizeof buf - strlen(buf) - 1);
        }
    }
    return buf;
}

/* ---- --hle-probe: measure what the asm costs (cycles from entry to its return
 * instruction), with probes that run the original code. ---- */

#define PROBE_BUCKETS 512
typedef struct {
    const Emu* emu;
    int def;
    uint64_t entered;
    int64_t delta;
    bool pending;
    uint64_t n, sum, min, max;
    uint32_t hist[PROBE_BUCKETS];
} Probe;
static Probe g_probes[HLE_MAX_DEFS];

static int probe_entry(Emu* emu, EmuCpu* c, void* user) {
    (void) c;
    Probe* p = user;
    p->entered = emu_cycles(emu);
    p->pending = true;
    return -1;
}

static int probe_exit(Emu* emu, EmuCpu* c, void* user) {
    (void) c;
    Probe* p = user;
    if (!p->pending) return -1;
    p->pending = false;
    uint64_t d = (uint32_t) (emu_cycles(emu) - p->entered);  /* the clock is 32 bits */
    ++p->n;
    p->sum += d;
    if (p->n == 1 || d < p->min) p->min = d;
    if (d > p->max) p->max = d;
    ++p->hist[d < PROBE_BUCKETS ? d : PROBE_BUCKETS - 1];
    return -1;
}

/* One hook per return address: a tail call (b sub_08002E20) or a shared tail
 * (EnableMosaic -> DisableMosaic) ends two calls at one instruction, so every
 * pending probe or check whose exit is this pc ends here, innermost first. */
static bool exit_add(Emu* emu, uint32_t* seen, int* n_seen, uint32_t addr, EmuHleFn fn) {
    for (int i = 0; i < *n_seen; ++i)
        if (seen[i] == addr) return true;
    if (emu_hle_add(emu, addr, fn, (void*) (uintptr_t) addr) < 0) return false;
    seen[(*n_seen)++] = addr;
    return true;
}

static int probe_exit_at(Emu* emu, EmuCpu* c, void* user) {
    uint32_t pc = (uint32_t) (uintptr_t) user;
    for (int i = 0; i < N_DEFS; ++i) {
        Probe* p = &g_probes[i];
        if (!p->pending) continue;
        for (int e = 0; e < HLE_MAX_EXITS && DEFS[i].exits[e]; ++e)
            if (DEFS[i].exits[e] + (uint32_t) p->delta == pc) probe_exit(emu, c, p);
    }
    return -1;
}

int hle_probe_install(Emu* emu) {
    defs_init();
    static uint32_t seen[HLE_MAX_DEFS * HLE_MAX_EXITS];
    int n_seen = 0;
    for (int i = 0; i < N_DEFS; ++i) {
        Probe* p = &g_probes[i];
        memset(p, 0, sizeof *p);
        p->emu = emu;
        p->def = i;
        p->delta = def_locate(emu, i);
        if (p->delta < 0) return -1;
    }
    for (int i = 0; i < N_DEFS; ++i) {  /* patch after locating, as in hle_check_install */
        Probe* p = &g_probes[i];
        uint32_t delta = (uint32_t) p->delta;
        if (emu_hle_add(emu, DEFS[i].addr + delta, probe_entry, p) < 0) return -1;
        for (int e = 0; e < HLE_MAX_EXITS && DEFS[i].exits[e]; ++e)
            if (!exit_add(emu, seen, &n_seen, DEFS[i].exits[e] + delta, probe_exit_at)) return -1;
    }
    return N_DEFS;
}

void hle_probe_report(FILE* out) {
    defs_init();
    for (int i = 0; i < N_DEFS; ++i) {
        const Probe* p = &g_probes[i];
        if (!p->emu) continue;
        uint64_t half = (p->n + 1) / 2, acc = 0;
        int median = 0;
        for (int b = 0; b < PROBE_BUCKETS; ++b) {
            acc += p->hist[b];
            if (acc >= half) { median = b; break; }
        }
        int mode = 0;
        for (int b = 0; b < PROBE_BUCKETS; ++b)
            if (p->hist[b] > p->hist[mode]) mode = b;
        fprintf(out, "probe %-24s calls=%llu cycles min=%llu median=%d mode=%d mean=%.1f max=%llu\n", DEFS[i].name,
                (unsigned long long) p->n, (unsigned long long) p->min, median, mode,
                p->n ? (double) p->sum / (double) p->n : 0.0, (unsigned long long) p->max);
    }
}

/* ---- --hle check: per-call proof, independent of timing ----
 * At each call: snapshot registers and RAM, run the C wrapper and record its
 * result (registers, NZCV, every RAM byte it wrote), undo its writes, and let
 * the asm run. At the asm's return instruction the actual state is compared
 * with the prediction: r0-r12, sp and pc after the return (registers a pop
 * restores are read from the stack), lr, NZCV, all of EWRAM and IWRAM. */

#define FUZZ_TRAP 0x08000000u  /* the return address of --hle-fuzz calls (never executed) */
#define EW_SIZE 0x40000u
#define IW_SIZE 0x8000u
#define CHECK_MAX_WRITES 1024
#define CHECK_MAX_WRITES_TILEMAP 0x2000
#define CHECK_MAX_WRITES_LZ77 0x40000  /* an unpack's whole output is logged */
#define VRAM_SIZE 0x18000u
#define CHECK_DEPTH 4  /* nested checked calls (a hooked function calling another) */

typedef struct {
    int def;
    bool pending, skip;
    EmuCpu pred;
    uint32_t n_writes, max_writes;
    uint32_t* w_addr;
    uint8_t* w_val;
    uint64_t calls, ok, bad, declined, irq;
    char first_bad[256];
    uint16_t exit_op[HLE_MAX_EXITS];
    uint32_t delta;  /* this ROM's address shift */
    bool mutate;     /* --hle-mutate: the C result is deliberately broken */
    int level;       /* its snapshot while pending (nesting depth at entry) */
    uint32_t entry_sp, entry_lr;
    uint8_t* snap_vram;  /* an unpack's own VRAM snapshot, else NULL */
} Check;

/* An interrupt between entry and return pushes its frame on the IRQ stack
 * (below 0x03007BA0, crt0), so a change there marks the call as split. For
 * those, registers and NZCV are still compared (the handler restores them)
 * and every byte the C wrote must be present, but RAM the handler itself
 * wrote is not held against the C. */
#define BIOS_SCRATCH_DEAD 0x100u /* 0x80 until 2026-12-27: N12's Mettaur spawn reaches sp-0x84 through CpuSet's frames */
#define BIOS_SVC_STACK_LO 0x7F00u  /* IWRAM offset; crt0 puts the SVC stack below 0x03007FE0 */
#define IRQ_STACK_LO 0x7A00u
#define IRQ_STACK_HI 0x7BA0u
static Check g_checks[HLE_MAX_DEFS];
/* One RAM snapshot per nesting level: VecToCardinalDir4's asm calls the
 * hooked Atan2_8Bit, whose check must not overwrite the outer snapshot. */
static uint8_t* g_snap_ew[CHECK_DEPTH];
static uint8_t* g_snap_iw[CHECK_DEPTH];
static int g_depth;
static FILE* g_check_log;
/* LZ77 and the sprite cache loaders that call it write a whole unpack per call */
static bool def_unpacks(int i) {
    const char* n = DEFS[i].name;
    return !strncmp(n, "LZ77UnComp", 10) || !strncmp(n, "SpriteCache_Load", 16) || !strcmp(n, "SpriteCache_Preload");
}

/* Host pointer to a logged address's region, and the offset in it. */
static uint8_t* region_of(uint32_t a, uint8_t* ew, uint8_t* iw, uint8_t* vr) {
    if (a >= 0x06000000u) return vr + (a - 0x06000000u);
    if (a >= 0x03000000u) return iw + (a - 0x03000000u);
    return ew + (a - 0x02000000u);
}
static EmuCpu g_ctx;  /* the last real call's registers: a valid sp and sl for --hle-fuzz */
static bool g_have_ctx;
static bool g_fuzzing;  /* set during hle_check_fuzz: nested calls must not move g_ctx */

static int check_entry(Emu* emu, EmuCpu* c, void* user) {
    Check* k = user;
    size_t ews = 0, iws = 0;
    uint8_t* ew = emu_mem_ptr(emu, EMU_MEM_EWRAM, &ews);
    uint8_t* iw = emu_mem_ptr(emu, EMU_MEM_IWRAM, &iws);
    size_t vrs = 0;
    uint8_t* vr = emu_mem_ptr(emu, EMU_MEM_VRAM, &vrs);
    bool unpacks = k->snap_vram != NULL;
    /* CopyBytes loops back to its first instruction: that is the asm's loop, not a call */
    if (k->pending && c->r[13] == k->entry_sp && c->r[14] == k->entry_lr) return -1;
    ++k->calls;
    if (k->pending || g_depth >= CHECK_DEPTH) {  /* recursion, or nested too deep: let it run unchecked */
        ++k->declined;
        return -1;
    }
    uint8_t* g_pre_ew = g_snap_ew[g_depth];
    uint8_t* g_pre_iw = g_snap_iw[g_depth];
    if (!g_fuzzing) g_ctx = *c, g_have_ctx = true;
    memcpy(g_pre_ew, ew, EW_SIZE);
    memcpy(g_pre_iw, iw, IW_SIZE);
    if (unpacks) memcpy(k->snap_vram, vr, VRAM_SIZE);
    k->pred = *c;
    k->entry_sp = c->r[13], k->entry_lr = c->r[14];
    int cyc = DEFS[k->def].fn(emu, &k->pred, k->mutate ? (void*) emu : NULL);
    k->skip = cyc < 0;
    k->n_writes = 0;
    bool overflow = false;
    /* An unpack's output [dst, dst + size) is logged whole, so that a call split
     * by an interrupt still has every output byte compared. */
    uint32_t out_lo = unpacks && !k->skip ? c->r[1] : 0, out_hi = unpacks && !k->skip ? k->pred.r[1] : 0;
    const struct { uint32_t base, size; uint8_t *cur, *pre; } regions[3] = {
        { 0x02000000u, EW_SIZE, ew, g_pre_ew },
        { 0x03000000u, IW_SIZE, iw, g_pre_iw },
        { 0x06000000u, unpacks ? VRAM_SIZE : 0, vr, k->snap_vram },
    };
    for (int g = 0; g < 3; ++g) {
        for (uint32_t at = 0; at < regions[g].size; at += 64) {  /* all sizes are multiples of 64 */
            uint32_t a = regions[g].base + at;
            if (!(a < out_hi && a + 64 > out_lo) && !memcmp(regions[g].cur + at, regions[g].pre + at, 64)) continue;
            for (uint32_t i = 0; i < 64; ++i, ++a) {
                uint8_t* cur = &regions[g].cur[at + i];
                uint8_t pre = regions[g].pre[at + i];
                if (*cur == pre && !(a >= out_lo && a < out_hi)) continue;
                if (k->n_writes < k->max_writes) {
                    k->w_addr[k->n_writes] = a;
                    k->w_val[k->n_writes] = *cur;
                    ++k->n_writes;
                } else {
                    overflow = true;
                }
                *cur = pre;  /* undo: the asm runs from the same state */
            }
        }
    }
    if (overflow) k->skip = true;
    if (k->skip) ++k->declined;
    k->pending = !k->skip;
    if (k->pending) k->level = g_depth++;
    return -1;
}

static void check_fail(Check* k, const char* fmt, uint32_t a, uint32_t want, uint32_t got) {
    ++k->bad;
    if (!k->first_bad[0]) {
        char what[96];
        snprintf(what, sizeof what, fmt, (unsigned) a);
        snprintf(k->first_bad, sizeof k->first_bad, "call %llu: %s asm=%08X c=%08X", (unsigned long long) k->calls,
                 what, (unsigned) got, (unsigned) want);
    }
    if (g_check_log) fprintf(g_check_log, "%s call=%llu ", DEFS[k->def].name, (unsigned long long) k->calls),
        fprintf(g_check_log, fmt, (unsigned) a), fprintf(g_check_log, " asm=%08X c=%08X\n", (unsigned) got, (unsigned) want);
}

static int check_exit(Emu* emu, EmuCpu* c, void* user) {
    Check* k = user;
    if (!k->pending) return -1;
    k->pending = false;
    g_depth = k->level;
    uint8_t* g_pre_ew = g_snap_ew[k->level];
    uint8_t* g_pre_iw = g_snap_iw[k->level];
    /* state after the return instruction */
    EmuCpu after = *c;
    uint16_t op = 0;
    for (int e = 0; e < HLE_MAX_EXITS; ++e)
        if (DEFS[k->def].exits[e] && DEFS[k->def].exits[e] + k->delta == c->r[15]) op = k->exit_op[e];
    if ((op & 0xFE00) == 0xBC00) {  /* pop {rlist[, pc]} */
        uint32_t sp = c->r[13];
        for (int r = 0; r < 8; ++r)
            if (op & (1u << r)) after.r[r] = emu_read32(emu, sp), sp += 4;
        if (op & 0x100) after.r[15] = emu_read32(emu, sp), sp += 4;
        after.r[13] = sp;
    } else if (op == 0x46F7 || op == 0x4770) {  /* mov pc, lr; bx lr */
        after.r[15] = c->r[14];
    } else {
        return -1;
    }
    size_t ews = 0, iws = 0, vrs = 0;
    uint8_t* ew = emu_mem_ptr(emu, EMU_MEM_EWRAM, &ews);
    uint8_t* iw = emu_mem_ptr(emu, EMU_MEM_IWRAM, &iws);
    uint8_t* vr = emu_mem_ptr(emu, EMU_MEM_VRAM, &vrs);
    bool split = memcmp(iw + IRQ_STACK_LO, g_pre_iw + IRQ_STACK_LO, IRQ_STACK_HI - IRQ_STACK_LO) != 0;
    if (split) ++k->irq;
    uint64_t bad0 = k->bad;
    for (int r = 0; r < 15; ++r)
        if (after.r[r] != k->pred.r[r]) check_fail(k, "r%u", (uint32_t) r, k->pred.r[r], after.r[r]);
    if ((after.r[15] & ~1u) != (k->pred.r[15] & ~1u)) check_fail(k, "pc%u", 0, k->pred.r[15], after.r[15]);
    if ((after.cpsr ^ k->pred.cpsr) & 0xF0000000u) check_fail(k, "nzcv%u", 0, k->pred.cpsr >> 28, after.cpsr >> 28);
    /* expected RAM = pre-state + predicted writes */
    for (uint32_t w = 0; w < k->n_writes; ++w)
        *region_of(k->w_addr[w], g_pre_ew, g_pre_iw, k->snap_vram) = k->w_val[w];
    int ram_bad = 0;
    if (split) {
        for (uint32_t w = 0; w < k->n_writes && ram_bad < 4; ++w) {
            uint32_t a = k->w_addr[w];
            uint8_t got = *region_of(a, ew, iw, vr);
            if (got != k->w_val[w]) check_fail(k, "ram %08X", a, k->w_val[w], got), ++ram_bad;
        }
        if (k->bad == bad0) ++k->ok;
        return -1;
    }
    for (uint32_t i = 0; i < EW_SIZE && ram_bad < 4; ++i)
        if (ew[i] != g_pre_ew[i]) check_fail(k, "ram %08X", 0x02000000u + i, g_pre_ew[i], ew[i]), ++ram_bad;
    if (k->snap_vram)
        for (uint32_t i = 0; i < VRAM_SIZE && ram_bad < 4; ++i)
            if (vr[i] != k->snap_vram[i]) check_fail(k, "vram %08X", 0x06000000u + i, k->snap_vram[i], vr[i]), ++ram_bad;
    /* BIOS_SCRATCH: mGBA's HLE BIOS burns a SWI's stall in BIOS code that pushes
     * {r2, lr} on the caller's stack and {spsr, r11, r12, lr} on the SVC stack
     * (ext/mgba/src/gba/hle-bios.s). For functions that call the BIOS, writes
     * the C did not predict are allowed there: in the 256 B of dead stack below
     * the entry sp, and on the SVC stack. Predicted writes must still be present. */
    uint32_t scratch_lo = 0, scratch_hi = 0;
    uint8_t predicted[BIOS_SCRATCH_DEAD] = { 0 };
    if (DEFS[k->def].bios) {
        scratch_hi = k->entry_sp - 0x03000000u;
        scratch_lo = scratch_hi - BIOS_SCRATCH_DEAD;
        for (uint32_t w = 0; w < k->n_writes; ++w) {
            uint32_t a = k->w_addr[w] - 0x03000000u;
            if (a >= scratch_lo && a < scratch_hi) predicted[a - scratch_lo] = 1;
        }
    }
    for (uint32_t i = 0; i < IW_SIZE && ram_bad < 4; ++i) {
        if (iw[i] == g_pre_iw[i]) continue;
        if (DEFS[k->def].bios && ((i >= scratch_lo && i < scratch_hi && !predicted[i - scratch_lo]) || i >= BIOS_SVC_STACK_LO))
            continue;
        check_fail(k, "ram %08X", 0x03000000u + i, g_pre_iw[i], iw[i]), ++ram_bad;
    }
    if (k->bad == bad0) ++k->ok;
    else if (g_check_log)
        fprintf(g_check_log, "%s call=%llu: entry sp=%08X lr=%08X, at return sp=%08X\n", DEFS[k->def].name,
                (unsigned long long) k->calls, (unsigned) k->entry_sp, (unsigned) k->entry_lr, (unsigned) c->r[13]);
    return -1;
}

static int check_exit_at(Emu* emu, EmuCpu* c, void* user) {
    uint32_t pc = (uint32_t) (uintptr_t) user;
    for (;;) {  /* innermost first: check_exit restores g_depth to the call's level */
        Check* best = NULL;
        for (int i = 0; i < N_DEFS; ++i) {
            Check* k = &g_checks[i];
            if (k->def < 0 || !k->pending || (best && k->level < best->level)) continue;
            for (int e = 0; e < HLE_MAX_EXITS && DEFS[i].exits[e]; ++e)
                if (DEFS[i].exits[e] + k->delta == pc) best = k;
        }
        if (!best) return -1;
        check_exit(emu, c, best);
    }
}

int hle_check_install(Emu* emu, const char* list, const char* mutate, FILE* log) {
    defs_init();
    static uint32_t seen[HLE_MAX_DEFS * HLE_MAX_EXITS];
    int n_seen = 0;
    for (int l = 0; l < CHECK_DEPTH; ++l) {
        if (!g_snap_ew[l]) g_snap_ew[l] = malloc(EW_SIZE), g_snap_iw[l] = malloc(IW_SIZE);
        if (!g_snap_ew[l] || !g_snap_iw[l]) return -1;
    }
    g_depth = 0;
    g_check_log = log;
    int n = 0;
    for (int i = 0; i < N_DEFS; ++i) {
        Check* k = &g_checks[i];
        free(k->w_addr), free(k->w_val), free(k->snap_vram);
        memset(k, 0, sizeof *k);
        k->def = i;
        /* a whole-screen tilemap copy or fill writes more than CHECK_MAX_WRITES */
        k->max_writes = def_unpacks(i) ? CHECK_MAX_WRITES_LZ77
                        : !strncmp(DEFS[i].name, "IwramBg", 7) || !strcmp(DEFS[i].name, "BgFillRect") ? CHECK_MAX_WRITES_TILEMAP
                                                                                           : CHECK_MAX_WRITES;
        k->w_addr = malloc(k->max_writes * sizeof *k->w_addr);
        k->w_val = malloc(k->max_writes);
        if (!k->w_addr || !k->w_val) return -1;
        if (def_unpacks(i) && !(k->snap_vram = malloc(VRAM_SIZE))) return -1;
        if (!in_list(list, DEFS[i].name)) { k->def = -1; continue; }
        int64_t delta = def_locate(emu, i);
        if (delta < 0) return -1;
        k->delta = (uint32_t) delta;
        k->mutate = mutate && !strcmp(mutate, DEFS[i].name);
        for (int e = 0; e < HLE_MAX_EXITS && DEFS[i].exits[e]; ++e)
            k->exit_op[e] = (uint16_t) emu_read16(emu, DEFS[i].exits[e] + k->delta);
        ++n;
    }
    /* patch only after every function was located: exits can be shared, and a
     * BKPT already written over one would fail the next function's check */
    for (int i = 0; i < N_DEFS; ++i) {
        Check* k = &g_checks[i];
        if (k->def < 0) continue;
        if (emu_hle_add(emu, DEFS[i].addr + k->delta, check_entry, k) < 0) return -1;
        for (int e = 0; e < HLE_MAX_EXITS && DEFS[i].exits[e]; ++e)
            if (!exit_add(emu, seen, &n_seen, DEFS[i].exits[e] + k->delta, check_exit_at)) return -1;
    }
    return n;
}

int hle_check_report(FILE* out) {
    defs_init();
    int failed = 0;
    for (int i = 0; i < N_DEFS; ++i) {
        const Check* k = &g_checks[i];
        if (k->def < 0 || !k->calls) {
            if (k->def >= 0) fprintf(out, "check %-24s calls=0 (not reached)\n", DEFS[i].name);
            continue;
        }
        fprintf(out, "check %-24s calls=%llu ok=%llu bad=%llu (irq-split %llu) declined=%llu%s%s\n", DEFS[i].name,
                (unsigned long long) k->calls, (unsigned long long) k->ok, (unsigned long long) k->bad,
                (unsigned long long) k->irq, (unsigned long long) k->declined, k->first_bad[0] ? " first: " : "",
                k->first_bad);
        if (k->bad) ++failed;
    }
    return failed;
}

/* ---- --hle-fuzz: synthetic calls after the run ----
 * Calls every checked function n times straight from the CPU (emu_call),
 * with random arguments and RAM inputs set up per function, so the check
 * hooks above compare the C with the asm on inputs the run never reached
 * (IncPlaythrough, the iso camera, ...). The game state is lost after this. */

uint32_t hle_fuzz_rng;

/* Sets up one call of DEFS[i]: registers in c, inputs in RAM (by its area). */
static void fuzz_setup(Emu* emu, int i, EmuCpu* c) {
    const char* n = DEFS[i].name;
    uint32_t sl = c->r[10];
    for (int r = 0; r < 8; ++r) c->r[r] = frand();
    if (!strcmp(n, "SeedRNG")) return;
    hle_areas[g_def_area[i]].fuzz(emu, n, c, sl);
}

int hle_check_fuzz(Emu* emu, int n, uint32_t seed, FILE* out) {
    defs_init();
    if (!g_have_ctx) {
        fprintf(out, "fuzz: no real call seen, so no valid sp/sl: skipped\n");
        return -1;
    }
    g_fuzzing = true;
    int stuck = 0;
    for (int i = 0; i < N_DEFS; ++i) {
        const Check* k = &g_checks[i];
        if (k->def < 0) continue;
        /* each function draws from its own stream (the seed mixed with its name),
         * so adding or moving a table row changes no other function's inputs */
        uint32_t h = seed ? seed : 0x9E3779B9u;
        for (const char* s = DEFS[i].name; *s; ++s) h = (h ^ (uint8_t) *s) * 0x01000193u;
        hle_fuzz_rng = h ? h : 1u;
        if (getenv("MMBN_HLE_FUZZ_TRACE")) { fprintf(stderr, "fuzz %s\n", DEFS[i].name); fflush(stderr); }
        for (int j = 0; j < n; ++j) {
            EmuCpu c = g_ctx;
            fuzz_setup(emu, i, &c);
            c.cpsr = frand() & 0xF0000000u;
            c.r[14] = FUZZ_TRAP + 1u;
            c.r[15] = DEFS[i].addr + k->delta;
            if (!emu_call(emu, &c, FUZZ_TRAP, 1u << 20)) ++stuck;
        }
    }
    g_fuzzing = false;
    fprintf(out, "fuzz: %d synthetic call(s) per function, seed %08X%s\n", n, (unsigned) (seed ? seed : 0x9E3779B9u),
            stuck ? " (some did not return)" : "");
    return stuck;
}
