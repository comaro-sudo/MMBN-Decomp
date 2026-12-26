/* Portable GBA emulator backend interface shared across PC, Wii U, 3DS, etc.
 * Implementations live beside this header (e.g. emu_mgba.c). */
#ifndef MMBN4_EMU_BACKEND_H
#define MMBN4_EMU_BACKEND_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define EMU_WIDTH  240
#define EMU_HEIGHT 160
/* GBA: 16777216 Hz / 280896 cycles per frame = 59.7275 fps */
#define EMU_FRAME_NS (1000000000.0 * 280896.0 / 16777216.0)

/* GBA key bits (mGBA's GBA_KEY_* order). */
enum {
    EMU_KEY_A = 1 << 0,
    EMU_KEY_B = 1 << 1,
    EMU_KEY_SELECT = 1 << 2,
    EMU_KEY_START = 1 << 3,
    EMU_KEY_RIGHT = 1 << 4,
    EMU_KEY_LEFT = 1 << 5,
    EMU_KEY_UP = 1 << 6,
    EMU_KEY_DOWN = 1 << 7,
    EMU_KEY_R = 1 << 8,
    EMU_KEY_L = 1 << 9,
};

/* Backend capability flags returned by emu_caps(). */
enum {
    EMU_CAP_MEMORY    = 1 << 0,  /* emu_read* / emu_write* supported */
    EMU_CAP_SAVESTATE = 1 << 1,  /* emu_save_state / emu_load_state supported */
    EMU_CAP_IDLE_HOOK = 1 << 2,  /* idle-loop detection / fast-wait enabled */
    EMU_CAP_AUDIO     = 1 << 3,  /* emu_read_audio produces stereo s16 PCM */
};

typedef enum {
    EMU_MEM_EWRAM = 0,  /* 0x02000000, 256 KB */
    EMU_MEM_IWRAM = 1,  /* 0x03000000,  32 KB */
    EMU_MEM_PRAM  = 2,  /* 0x05000000,   1 KB */
    EMU_MEM_VRAM  = 3,  /* 0x06000000,  96 KB */
    EMU_MEM_OAM   = 4,  /* 0x07000000,   1 KB */
} EmuMemRegion;

typedef struct Emu Emu;

/* Loads rom_path, attaches save_path as cartridge SRAM (created if missing;
 * same format as mGBA's .sav), resets. Returns NULL on failure. */
Emu* emu_open(const char* rom_path, const char* save_path, int sample_rate);
void emu_close(Emu* emu);

uint32_t emu_caps(const Emu* emu);

void emu_run_frame(Emu* emu);
void emu_set_keys(Emu* emu, uint32_t keys);

/* 240x160 pixels, 32-bit XBGR8888 layout. */
const uint32_t* emu_video(const Emu* emu);

/* Interleaved stereo s16. Returns sample frames written. */
int emu_read_audio(Emu* emu, int16_t* out, int max_frames);

/* Side-effect-free bus reads and writes (host-endian return/value). */
uint32_t emu_read8(Emu* emu, uint32_t addr);
uint32_t emu_read16(Emu* emu, uint32_t addr);
uint32_t emu_read32(Emu* emu, uint32_t addr);

void emu_write8(Emu* emu, uint32_t addr, uint8_t val);
void emu_write16(Emu* emu, uint32_t addr, uint16_t val);
void emu_write32(Emu* emu, uint32_t addr, uint32_t val);

/* Optional raw pointer to a GBA memory region (always little-endian bytes;
 * use gba_r16/gba_r32/gba_w16/gba_w32 to access). Returns NULL if unavailable. */
uint8_t* emu_mem_ptr(Emu* emu, EmuMemRegion region, size_t* out_size);

/* HLE hooks (plan C-1, decomp/notes/native-c-and-3ds-port-plan.md): a Thumb
 * BKPT is patched over the first instruction of a ROM function; when the CPU
 * reaches it, fn runs against the live registers and memory instead.
 *   - On entry cpu->r[15] is the hooked address and cpu->r[14] the caller's lr.
 *   - fn updates r0..r14 and the NZCV bits of cpu->cpsr as the asm would, sets
 *     cpu->r[15] to the Thumb return address and returns the cycles to charge.
 *   - A negative return declines: nothing is written back and the original
 *     instruction runs, so the asm executes as if unhooked.
 * Hooks are Thumb-only and must be added after emu_open(). */
typedef struct {
    uint32_t r[16];
    uint32_t cpsr;
} EmuCpu;
typedef int (*EmuHleFn)(Emu* emu, EmuCpu* cpu, void* user);

#define EMU_CPSR_N (1u << 31)
#define EMU_CPSR_Z (1u << 30)
#define EMU_CPSR_C (1u << 29)
#define EMU_CPSR_V (1u << 28)

/* One bus access by the running CPU (width 1, 2 or 4 bytes), adding to *cycles
 * what mGBA's HLE BIOS counts for it: the region's wait states and the cart
 * prefetch, as of the current instruction. Stores are real writes. */
uint32_t emu_timed_load(Emu* emu, uint32_t addr, int width, int* cycles);
void emu_timed_store(Emu* emu, uint32_t addr, uint32_t val, int width, int* cycles);
/* For a hook on a `svc` whose work mGBA's HLE BIOS follows with a stall (LZ77):
 * called from fn after it has done the work, it makes the run go on as after the
 * BIOS's own code: the registers are taken, `stall` cycles (>= 18) are burnt in
 * the BIOS's stall loop, where IRQs land as in the asm, and execution resumes at
 * the instruction after the svc (not at cpu->r[15], and fn's cycle count is
 * unused). No effect when fn then declines, or is not running as a hook. */
void emu_hle_bios_stall(Emu* emu, int stall);
/* Returns the hook's id (>= 0), or -1 if the address is not a ROM address,
 * is already hooked, or the table is full. */
int emu_hle_add(Emu* emu, uint32_t rom_addr, EmuHleFn fn, void* user);
/* Turns a hook on or off without unpatching (an off hook declines). */
void emu_hle_enable(Emu* emu, int id, bool on);
/* Number of times hook id ran (declines not counted). */
uint64_t emu_hle_hits(const Emu* emu, int id);
/* CPU cycle clock (16.78 MHz), valid inside a hook too. 32 bits: it wraps
 * every 2^32 cycles (about 256 s), so take differences as uint32_t. */
uint64_t emu_cycles(const Emu* emu);
/* Calls the Thumb function at regs->r[15] with regs->r[0..14] and the NZCV
 * bits of regs->cpsr, in system mode with IRQs masked, until the CPU reaches
 * trap (set regs->r[14] = trap | 1) or max_insns instructions have run.
 * Hooks fire as usual. On return regs holds the CPU state. The game's own
 * CPU state is not restored: for test runs that end afterwards. */
bool emu_call(Emu* emu, EmuCpu* regs, uint32_t trap, uint32_t max_insns);

bool emu_save_state(Emu* emu, const char* path);
bool emu_load_state(Emu* emu, const char* path);

void emu_game_code(const Emu* emu, char out[16]);  /* e.g. "AGB-B4WE" */
uint32_t emu_crc32(const Emu* emu);
uint32_t emu_frame(const Emu* emu);

#endif
