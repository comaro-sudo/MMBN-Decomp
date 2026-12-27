/* mGBA 0.10.5 (MPL-2.0) implementation of emu_backend.h. */
#include "emu_backend.h"

#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mgba/core/blip_buf.h>
#include <mgba/core/config.h>
#include <mgba/core/core.h>
#include <mgba/core/log.h>
#include <mgba-util/vfs.h>
#include <mgba/internal/arm/arm.h>
#include <mgba/internal/arm/isa-inlines.h>
#include <mgba/internal/gba/gba.h>

/* BKPT immediates 0..CPU_COMPONENT_MAX-1 belong to mGBA (debugger, cheats). */
#define HLE_IMM_BASE 0x40
#define HLE_IMMS     (0x100 - HLE_IMM_BASE)  /* 192 immediates */
/* More hooks than immediates: hook id has immediate HLE_IMM_BASE + id % HLE_IMMS,
 * and the BKPT handler tries id, id + HLE_IMMS, ... until the address matches. */
#define HLE_MAX      4096  /* entry and exit hooks together; 1024 until 2026-12-27, when ~521 rows plus their exits passed it */

typedef struct {
    uint32_t addr;
    uint16_t orig;  /* the Thumb instruction the BKPT replaced */
    bool on;
    EmuHleFn fn;
    void* user;
    uint64_t hits;
} HleHook;

/* A hooked call that costs more than HLE_LONG_CALL cycles is charged in
 * slices: the BKPT runs again until the debt is paid, so interrupts are taken
 * during it, as during the asm (two VBlanks charged at once raise one IRQ, and
 * the game's frame counters drift for good). The C has run by then; only the
 * registers wait. A call is told from a nested one (from an IRQ) by sp, lr. */
#define HLE_LONG_CALL 20000
#define HLE_SLICE     64
#define HLE_MAX_LONG  4

typedef struct {
    uint32_t pc, sp, lr;
    int left;
    EmuCpu result;
} HleLong;

struct Emu {
    struct mCore* core;
    uint32_t* fb;
    blip_t* left;
    blip_t* right;
    HleHook* hooks;
    int n_hooks;
    void (*orig_bkpt16)(struct ARMCore*, int);
    HleLong longs[HLE_MAX_LONG];
    int n_longs;
    int bios_stall;  /* emu_hle_bios_stall from the running hook, or -1 */
};

/* bkpt16 gets only the CPU; map it back to its Emu (a --diff run has two). */
#define HLE_MAX_EMUS 4
static Emu* g_hle_emus[HLE_MAX_EMUS];

/* mGBA logs everything (every BIOS call) by default; keep warnings and up. */
static void quiet_log(struct mLogger* logger, int category, enum mLogLevel level, const char* format,
                      va_list args) {
    (void) logger;
    if (!(level & (mLOG_FATAL | mLOG_ERROR | mLOG_WARN))) return;
    fprintf(stderr, "mgba[%s]: ", mLogCategoryName(category));
    vfprintf(stderr, format, args);
    fputc('\n', stderr);
}
static struct mLogger QUIET_LOGGER = { quiet_log, NULL };

Emu* emu_open(const char* rom_path, const char* save_path, int sample_rate) {
    mLogSetDefaultLogger(&QUIET_LOGGER);
    Emu* emu = calloc(1, sizeof(*emu));
    if (!emu) return NULL;

    emu->core = mCoreFind(rom_path);
    if (!emu->core) {
        fprintf(stderr, "emu: %s is not a ROM mGBA recognises\n", rom_path);
        free(emu);
        return NULL;
    }
    struct mCore* core = emu->core;
    if (!core->init(core)) {
        fprintf(stderr, "emu: core init failed\n");
        free(core);  /* mCoreFind() allocated it; a failed init() does not free it (deinit would) */
        free(emu);
        return NULL;
    }
    /* No config file is read: defaults only (no BIOS, HLE BIOS calls).
     * Enable mGBA's idle-loop detector so slow hosts (Wii U / 3DS) skip
     * busy-wait spins cleanly. */
    mCoreInitConfig(core, NULL);
    mCoreConfigSetDefaultValue(&core->config, "idleOptimization", "detect");
    mCoreLoadConfig(core);

    unsigned w, h;
    core->desiredVideoDimensions(core, &w, &h);
    emu->fb = calloc((size_t) EMU_WIDTH * EMU_HEIGHT, sizeof(uint32_t));
    core->setVideoBuffer(core, (color_t*) emu->fb, EMU_WIDTH);
    core->setAudioBufferSize(core, 4096);

    if (!mCoreLoadFile(core, rom_path)) {
        fprintf(stderr, "emu: could not load %s\n", rom_path);
        emu_close(emu);
        return NULL;
    }

    if (save_path && save_path[0]) {
        struct VFile* save = VFileOpen(save_path, O_CREAT | O_RDWR);
        if (!save || !core->loadSave(core, save)) {
            fprintf(stderr, "emu: could not open save %s (continuing without)\n", save_path);
        }
    }

    core->reset(core);

    emu->left = core->getAudioChannel(core, 0);
    emu->right = core->getAudioChannel(core, 1);
    blip_set_rates(emu->left, core->frequency(core), sample_rate);
    blip_set_rates(emu->right, core->frequency(core), sample_rate);
    return emu;
}

void emu_close(Emu* emu) {
    if (!emu) return;
    for (int i = 0; i < HLE_MAX_EMUS; ++i)
        if (g_hle_emus[i] == emu) g_hle_emus[i] = NULL;
    free(emu->hooks);
    if (emu->core) {
        emu->core->unloadROM(emu->core);  /* flushes SRAM */
        mCoreConfigDeinit(&emu->core->config);
        emu->core->deinit(emu->core);
    }
    free(emu->fb);
    free(emu);
}

uint32_t emu_caps(const Emu* emu) {
    (void) emu;
    return EMU_CAP_MEMORY | EMU_CAP_SAVESTATE | EMU_CAP_IDLE_HOOK | EMU_CAP_AUDIO;
}

void emu_run_frame(Emu* emu) { emu->core->runFrame(emu->core); }

void emu_set_keys(Emu* emu, uint32_t keys) { emu->core->setKeys(emu->core, keys); }

const uint32_t* emu_video(const Emu* emu) { return emu->fb; }

int emu_read_audio(Emu* emu, int16_t* out, int max_frames) {
    int avail = blip_samples_avail(emu->left);
    if (avail > max_frames) avail = max_frames;
    if (avail <= 0) return 0;
    blip_read_samples(emu->left, out, avail, 1);
    blip_read_samples(emu->right, out + 1, avail, 1);
    return avail;
}

/* busRead* / busWrite* go through the GBA memory map without side effects on timing. */
uint32_t emu_read8(Emu* emu, uint32_t addr) { return emu->core->busRead8(emu->core, addr); }
uint32_t emu_read16(Emu* emu, uint32_t addr) { return emu->core->busRead16(emu->core, addr); }
uint32_t emu_read32(Emu* emu, uint32_t addr) { return emu->core->busRead32(emu->core, addr); }

void emu_write8(Emu* emu, uint32_t addr, uint8_t val) { emu->core->busWrite8(emu->core, addr, val); }
void emu_write16(Emu* emu, uint32_t addr, uint16_t val) { emu->core->busWrite16(emu->core, addr, val); }
void emu_write32(Emu* emu, uint32_t addr, uint32_t val) { emu->core->busWrite32(emu->core, addr, val); }

uint8_t* emu_mem_ptr(Emu* emu, EmuMemRegion region, size_t* out_size) {
    size_t sz = 0;
    /* GBA memory region IDs in mGBA: 2 EWRAM, 3 IWRAM, 5 PRAM, 6 VRAM, 7 OAM. */
    static const size_t ids[] = { 0x2u, 0x3u, 0x5u, 0x6u, 0x7u };
    if ((unsigned) region >= sizeof ids / sizeof ids[0]) return NULL;
    size_t id = ids[region];
    void* ptr = emu->core->getMemoryBlock(emu->core, id, &sz);
    if (out_size) *out_size = sz;
    return (uint8_t*) ptr;
}

bool emu_save_state(Emu* emu, const char* path) {
    size_t size = emu->core->stateSize(emu->core);
    void* buf = malloc(size);
    if (!buf) return false;
    bool ok = emu->core->saveState(emu->core, buf);
    if (ok) {
        FILE* f = fopen(path, "wb");
        ok = f && fwrite(buf, 1, size, f) == size;
        if (f) fclose(f);
    }
    free(buf);
    return ok;
}

bool emu_load_state(Emu* emu, const char* path) {
    size_t size = emu->core->stateSize(emu->core);
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    void* buf = malloc(size);
    bool ok = buf && fread(buf, 1, size, f) == size;
    fclose(f);
    if (ok) ok = emu->core->loadState(emu->core, buf);
    free(buf);
    return ok;
}

void emu_game_code(const Emu* emu, char out[16]) {
    memset(out, 0, 16);
    emu->core->getGameCode(emu->core, out);
}

uint32_t emu_crc32(const Emu* emu) {
    uint32_t crc = 0;
    emu->core->checksum(emu->core, &crc, mCHECKSUM_CRC32);
    return crc;
}

uint32_t emu_frame(const Emu* emu) { return emu->core->frameCounter(emu->core); }

/* ---- HLE hooks (emu_backend.h) ---- */

/* Leaves the CPU about to run the BKPT again, a slice later. */
static void hle_again(struct ARMCore* cpu, uint32_t pc) {
    cpu->gprs[ARM_PC] = (int32_t) pc;
    ThumbWritePC(cpu);
    cpu->cycles += HLE_SLICE;
}

static void hle_regs(struct ARMCore* cpu, const EmuCpu* c) {
    for (int i = 0; i < 15; ++i) cpu->gprs[i] = (int32_t) c->r[i];
    cpu->cpsr.packed = (int32_t) (((uint32_t) cpu->cpsr.packed & 0x0FFFFFFFu) | (c->cpsr & 0xF0000000u));
}

/* Runs the `svc` the BKPT at pc replaced: the whole SWI (stall < 0), or, when a
 * hook has already done the SWI's work, the rest of mGBA's GBASwi16 for it (the
 * stall in BIOS code). mGBA's HLE BIOS reads the SWI number back from the code
 * (hle-bios.s swiBase: ldrb r12, [lr, #-2]), so the original has to be in place
 * until it has: the vector's branch and five instructions. */
static void hle_svc(Emu* emu, struct ARMCore* cpu, uint32_t pc, HleHook* h, int imm, int stall) {
    emu->core->rawWrite16(emu->core, pc, -1, h->orig);
    /* the svc's own fetch: isa-thumb.c charges it for SWI, not for BKPT */
    cpu->cycles += 1 + cpu->memory.activeSeqCycles16;
    if (stall < 0) {
        cpu->irqh.swi16(cpu, h->orig & 0xFF);
    } else {
        struct GBA* gba = emu->core->board;
        stall -= 18;
        cpu->cycles += stall & 3;
        gba->biosStall = (uint32_t) (stall & ~3);
        ARMRaiseSWI(cpu);
        gba->memory.biosPrefetch = 0xE3A02004;
    }
    for (int i = 0; i < 6 && cpu->executionMode == MODE_ARM; ++i) ARMRun(cpu);
    emu->core->rawWrite16(emu->core, pc, -1, (uint16_t) (0xBE00 | imm));
    cpu->nextEvent = cpu->cycles;  /* leave ARMRunLoop's Thumb loop: the CPU may be in ARM now */
}

static void hle_return(struct ARMCore* cpu, HleHook* h, const EmuCpu* c, int cycles) {
    hle_regs(cpu, c);
    cpu->gprs[ARM_PC] = (int32_t) (c->r[15] & ~1u);
    cpu->cycles += ThumbWritePC(cpu) + cycles;
    ++h->hits;
}

static void hle_bkpt16(struct ARMCore* cpu, int imm) {
    Emu* emu = NULL;
    for (int i = 0; i < HLE_MAX_EMUS; ++i)
        if (g_hle_emus[i] && g_hle_emus[i]->core->cpu == cpu) emu = g_hle_emus[i];
    if (!emu) return;
    int id = imm - HLE_IMM_BASE;
    uint32_t pc = (uint32_t) cpu->gprs[ARM_PC] - 2 * WORD_SIZE_THUMB;  /* the BKPT's address */
    while (id >= 0 && id < emu->n_hooks && emu->hooks[id].addr != pc) id += HLE_IMMS;
    if (id < 0 || id >= emu->n_hooks || cpu->executionMode != MODE_THUMB) {
        if (emu->orig_bkpt16) emu->orig_bkpt16(cpu, imm);
        return;
    }
    HleHook* h = &emu->hooks[id];
    HleLong* l = emu->n_longs ? &emu->longs[emu->n_longs - 1] : NULL;
    if (l && l->pc == pc && l->sp == (uint32_t) cpu->gprs[ARM_SP] && l->lr == (uint32_t) cpu->gprs[ARM_LR]) {
        if (l->left > HLE_SLICE) {
            l->left -= HLE_SLICE;
            hle_again(cpu, pc);
            return;
        }
        --emu->n_longs;
        hle_return(cpu, h, &l->result, l->left);
        return;
    }
    if (h->on) {
        EmuCpu c;
        for (int i = 0; i < 16; ++i) c.r[i] = (uint32_t) cpu->gprs[i];
        c.r[15] = pc;
        c.cpsr = (uint32_t) cpu->cpsr.packed;
        emu->bios_stall = -1;
        int cycles = h->fn(emu, &c, h->user);
        if (cycles >= 0 && emu->bios_stall >= 18 && (h->orig & 0xFF00) == 0xDF00) {
            hle_regs(cpu, &c);
            hle_svc(emu, cpu, pc, h, imm, emu->bios_stall);
            ++h->hits;
            return;
        }
        if (cycles > HLE_LONG_CALL && emu->n_longs < HLE_MAX_LONG) {
            l = &emu->longs[emu->n_longs++];
            l->pc = pc, l->sp = (uint32_t) cpu->gprs[ARM_SP], l->lr = (uint32_t) cpu->gprs[ARM_LR];
            l->left = cycles - HLE_SLICE;
            l->result = c;
            hle_again(cpu, pc);
            return;
        }
        if (cycles >= 0) {
            hle_return(cpu, h, &c, cycles);
            return;
        }
    }
    if ((h->orig & 0xFF00) == 0xDF00) {
        hle_svc(emu, cpu, pc, h, imm, -1);
        return;
    }
    ARMRunFake(cpu, h->orig);  /* run the replaced instruction, then the asm continues */
}

int emu_hle_add(Emu* emu, uint32_t rom_addr, EmuHleFn fn, void* user) {
    if (!emu || !fn || (rom_addr & 1) || rom_addr < 0x08000000u || rom_addr >= 0x0A000000u) return -1;
    if (emu->n_hooks >= HLE_MAX) return -1;
    for (int i = 0; i < emu->n_hooks; ++i)
        if (emu->hooks[i].addr == rom_addr) return -1;
    if (!emu->hooks) {
        int slot = -1;
        for (int i = 0; i < HLE_MAX_EMUS; ++i)
            if (!g_hle_emus[i]) { slot = i; break; }
        if (slot < 0) return -1;
        emu->hooks = calloc(HLE_MAX, sizeof(HleHook));
        if (!emu->hooks) return -1;
        g_hle_emus[slot] = emu;
        struct ARMCore* cpu = emu->core->cpu;
        emu->orig_bkpt16 = cpu->irqh.bkpt16;
        cpu->irqh.bkpt16 = hle_bkpt16;
    }
    int id = emu->n_hooks++;
    HleHook* h = &emu->hooks[id];
    h->addr = rom_addr;
    h->orig = (uint16_t) emu->core->rawRead16(emu->core, rom_addr, -1);
    h->on = true;
    h->fn = fn;
    h->user = user;
    emu->core->rawWrite16(emu->core, rom_addr, -1, (uint16_t) (0xBE00 | (HLE_IMM_BASE + id % HLE_IMMS)));
    return id;
}

uint32_t emu_timed_load(Emu* emu, uint32_t addr, int width, int* cycles) {
    struct ARMCore* cpu = emu->core->cpu;
    if (width == 1) return cpu->memory.load8(cpu, addr, cycles);
    if (width == 2) return cpu->memory.load16(cpu, addr, cycles);
    return cpu->memory.load32(cpu, addr, cycles);
}

void emu_timed_store(Emu* emu, uint32_t addr, uint32_t val, int width, int* cycles) {
    struct ARMCore* cpu = emu->core->cpu;
    if (width == 1) cpu->memory.store8(cpu, addr, (int8_t) val, cycles);
    else if (width == 2) cpu->memory.store16(cpu, addr, (int16_t) val, cycles);
    else cpu->memory.store32(cpu, addr, (int32_t) val, cycles);
}

void emu_hle_bios_stall(Emu* emu, int stall) { emu->bios_stall = stall; }

void emu_hle_enable(Emu* emu, int id, bool on) {
    if (emu && id >= 0 && id < emu->n_hooks) emu->hooks[id].on = on;
}

uint64_t emu_hle_hits(const Emu* emu, int id) {
    return (emu && id >= 0 && id < emu->n_hooks) ? emu->hooks[id].hits : 0;
}

bool emu_call(Emu* emu, EmuCpu* regs, uint32_t trap, uint32_t max_insns) {
    struct ARMCore* cpu = emu->core->cpu;
    ARMSetPrivilegeMode(cpu, MODE_SYSTEM);
    cpu->cpsr.priv = MODE_SYSTEM;
    cpu->cpsr.packed = (int32_t) (((uint32_t) cpu->cpsr.packed & 0x0FFFFFFFu) | (regs->cpsr & 0xF0000000u));
    cpu->cpsr.i = 1;
    _ARMSetMode(cpu, MODE_THUMB);
    cpu->halted = 0;
    for (int i = 0; i < 15; ++i) cpu->gprs[i] = (int32_t) regs->r[i];
    cpu->gprs[ARM_PC] = (int32_t) (regs->r[15] & ~1u);
    cpu->cycles += ThumbWritePC(cpu);
    bool returned = false;
    for (uint32_t n = 0; n < max_insns; ++n) {
        if ((uint32_t) cpu->gprs[ARM_PC] - 2 * WORD_SIZE_THUMB == trap && cpu->executionMode == MODE_THUMB) {
            returned = true;
            break;
        }
        ARMRun(cpu);
    }
    for (int i = 0; i < 15; ++i) regs->r[i] = (uint32_t) cpu->gprs[i];
    regs->r[15] = (uint32_t) cpu->gprs[ARM_PC] - 2 * WORD_SIZE_THUMB;
    regs->cpsr = (uint32_t) cpu->cpsr.packed;
    return returned;
}

uint64_t emu_cycles(const Emu* emu) {
    /* Not mTimingGlobalTime: its globalCycles only advances with USE_DEBUGGERS,
     * which build_pc.py turns off, so it gave the cycles since the last timing
     * event and went backwards across events. The master clock runs on. */
    const struct GBA* gba = emu->core->board;
    return (uint32_t) mTimingCurrentTime(&gba->timing);
}
