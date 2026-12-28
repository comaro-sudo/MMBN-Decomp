/* MMBN4 Overhaul - PC port (Windows ARM64 / x64), first milestone:
 * the game running from the player's own ROM on an embedded mGBA core,
 * presented with SDL3, plus a second "PET" window. See plan/10-pc-port.md.
 *
 *   mmbn4.exe [path/to/rom.gba]
 *
 * Without an argument it looks for build/bn4_rs_overhaul.gba, then
 * roms/bn4_rs_us.gba (relative to the working directory).
 */
#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "bench.h"
#include "config.h"
#include "emu_backend.h"
#include "game.h"
#include "hle_hooks.h"
#include "launcher.h"
#include "pet.h"
#include "pet_model.h"
#include "romsetup.h"
#include "savemgr.h"
#include "stereo_depth.h"
#include "ui_draw_sdl3.h"

#define SAMPLE_RATE 48000
#define SCALE 4

/* Dev fallbacks when run from MMBN4-Decomp/ (build output and the clean ROMs, both gitignored). */
static const char* DEV_ROMS[ROMSETUP_VERSIONS][2] = {
    { "build/bn4_rs_overhaul.gba", "roms/bn4_rs_us.gba" },
    { "build/bn4_bm_overhaul.gba", "roms/bn4_bm_us.gba" },
};

static const char* find_dev_rom(int version) {
    for (int i = 0; i < 2; ++i) {
        SDL_PathInfo info;
        if (SDL_GetPathInfo(DEV_ROMS[version][i], &info)) return DEV_ROMS[version][i];
    }
    return NULL;
}

static const uint32_t IN_BIT[PC_IN_COUNT] = {
    EMU_KEY_A, EMU_KEY_B, EMU_KEY_SELECT, EMU_KEY_START, EMU_KEY_RIGHT, EMU_KEY_LEFT, EMU_KEY_UP, EMU_KEY_DOWN,
    EMU_KEY_R, EMU_KEY_L, 0,
};

static uint32_t keyboard_keys(const PcConfig* cfg) {
    const bool* k = SDL_GetKeyboardState(NULL);
    uint32_t keys = 0;
    for (int i = 0; i < PC_PAD_COUNT; ++i)
        if (k[cfg->key[i]]) keys |= IN_BIT[i];
    return keys;
}

/* Default is the positional Nintendo layout (east = A, south = B); remappable in Setup > Controls. */
static uint32_t gamepad_keys(SDL_Gamepad* pad, const PcConfig* cfg) {
    if (!pad) return 0;
    uint32_t keys = 0;
    for (int i = 0; i < PC_PAD_COUNT; ++i)
        if (SDL_GetGamepadButton(pad, cfg->pad[i])) keys |= IN_BIT[i];
    /* Left stick as a d-pad (battle grid needs clean 4-way input). */
    const int dead = 16000;
    int x = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX);
    int y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY);
    if (SDL_abs(x) > SDL_abs(y)) {
        if (x > dead) keys |= EMU_KEY_RIGHT;
        if (x < -dead) keys |= EMU_KEY_LEFT;
    } else {
        if (y > dead) keys |= EMU_KEY_DOWN;
        if (y < -dead) keys |= EMU_KEY_UP;
    }
    return keys;
}

/* GBA LCD colour correction (E-2b): the panel's gamma and channel bleed, approximated with the
 * widely used 4.0 -> 2.2 gamma model and a 32-weight channel mix. Applied to a copy of the frame. */
static float g_lcd_lin[256];
static uint8_t g_lcd_out[1024];
static bool g_lcd_ready;

static void lcd_init(void) {
    for (int i = 0; i < 256; ++i) g_lcd_lin[i] = powf(i / 255.0f, 4.0f);
    for (int i = 0; i < 1024; ++i) g_lcd_out[i] = (uint8_t) (powf(i / 1023.0f, 1.0f / 2.2f) * 255.0f + 0.5f);
    g_lcd_ready = true;
}

static void lcd_correct(const uint32_t* in, uint32_t* out) {
    if (!g_lcd_ready) lcd_init();
    for (int i = 0; i < EMU_WIDTH * EMU_HEIGHT; ++i) {
        uint32_t p = in[i];  /* XBGR8888: R in the low byte */
        float r = g_lcd_lin[p & 255], g = g_lcd_lin[(p >> 8) & 255], b = g_lcd_lin[(p >> 16) & 255];
        float R = (26 * r + 4 * g + 2 * b) / 32, G = (24 * g + 8 * b) / 32, B = (4 * g + 28 * b) / 32;
        out[i] = 0xFF000000u | ((uint32_t) g_lcd_out[(int) (B * 1023 + 0.5f)] << 16) |
                 ((uint32_t) g_lcd_out[(int) (G * 1023 + 0.5f)] << 8) | g_lcd_out[(int) (R * 1023 + 0.5f)];
    }
}

static bool gamepad_fast_forward(SDL_Gamepad* pad) {
    return pad && SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 16000;
}

/* Headless test mode:
 *   mmbn4.exe rom.gba --test FRAMES --shot out.bmp [--input "300=START,306=,600=A,606="]
 * Runs FRAMES frames unthrottled with no windows or audio, applying the input
 * script (frame=KEYS, KEYS joined with '+', empty releases all), then saves the
 * last frame as a BMP and prints a few RAM values. */
static uint32_t parse_keys(const char* s) {
    static const struct { const char* name; uint32_t bit; } K[] = {
        { "A", EMU_KEY_A }, { "B", EMU_KEY_B }, { "SELECT", EMU_KEY_SELECT }, { "START", EMU_KEY_START },
        { "RIGHT", EMU_KEY_RIGHT }, { "LEFT", EMU_KEY_LEFT }, { "UP", EMU_KEY_UP }, { "DOWN", EMU_KEY_DOWN },
        { "R", EMU_KEY_R }, { "L", EMU_KEY_L },
    };
    uint32_t keys = 0;
    char buf[64];
    SDL_strlcpy(buf, s, sizeof buf);
    for (char* tok = SDL_strtok_r(buf, "+", &(char*){ NULL }); tok; tok = SDL_strtok_r(NULL, "+", &(char*){ NULL })) {
        for (size_t i = 0; i < SDL_arraysize(K); ++i)
            if (SDL_strcasecmp(tok, K[i].name) == 0) keys |= K[i].bit;
    }
    return keys;
}

/* --dump FILE: EWRAM (0x02000000, 256 KB) written raw at the end of a test run,
 * for reverse engineering (docs/re/). --state-in / --state-out chain long runs.
 * --depth-log FILE: the stereo layout (stereo_depth.h) each time it changes,
 * "frame scene=... bg=depth:role,... obj=...", for docs/tests/stereo-depth.md.
 * --poke16 F:ADDR=VAL (hex): write the halfword before every frame from F on, e.g.
 * the DISPCNT shadow 0x0200B150 to show one layer in a --shot (debug only). */
static bool dump_ewram(Emu* emu, const char* path) {
    SDL_IOStream* io = SDL_IOFromFile(path, "wb");
    if (!io) return false;
    bool ok = true;
    for (uint32_t a = 0x02000000; a < 0x02040000 && ok; a += 4) {
        uint32_t w = emu_read32(emu, a);
        ok = SDL_WriteIO(io, &w, 4) == 4;  /* little-endian host (ARM64/x64) */
    }
    return SDL_CloseIO(io) && ok;
}

typedef struct { const char *dump, *state_in, *state_out, *hle, *hle_mutate, *diff_out; bool diff_strict; int hle_fuzz; const char* hle_log; const char* depth_log; const char* poke; } TestExtras;

/* Applies the input-script entries for frame f (see run_test). */
static void script_step(const char** pp, int f, uint32_t* keys) {
    const char* p = *pp;
    while (p && *p) {
        int at = SDL_atoi(p);
        if (at != f) break;
        const char* eq = SDL_strchr(p, '=');
        const char* end = SDL_strchr(p, ',');
        char k[64] = "";
        if (eq) SDL_strlcpy(k, eq + 1, (size_t) ((end ? end : eq + 1 + SDL_strlen(eq + 1)) - eq));
        *keys = parse_keys(k);
        p = end ? end + 1 : NULL;
    }
    *pp = p;
}

static bool install_hle(Emu* emu, const TestExtras* x) {
    if (x->hle && !strcmp(x->hle, "probe")) {
        printf("hle: probes on %d functions\n", hle_probe_install(emu));
        return true;
    }
    if (x->hle && !SDL_strncmp(x->hle, "check", 5)) {  /* check | check:NAME,NAME */
        const char* list = x->hle[5] == ':' ? x->hle + 6 : "all";
        FILE* log = x->hle_log ? fopen(x->hle_log, "w") : NULL;  /* one line per mismatch; closed at exit */
        int n = hle_check_install(emu, list, x->hle_mutate, log);
        printf("hle: checking %d function(s)\n", n);
        return n >= 0;
    }
    if (!x->hle) return true;
    int n = hle_install(emu, x->hle, x->hle_mutate);
    if (n < 0) return false;
    printf("hle: %d hook(s) installed%s%s\n", n, x->hle_mutate ? ", mutated: " : "", x->hle_mutate ? x->hle_mutate : "");
    return true;
}

static int run_test(const char* rom, int frames, const char* shot, const char* script, const char* save,
                    const TestExtras* x) {
    Emu* emu = emu_open(rom, save, SAMPLE_RATE);
    if (!emu) return 2;
    if (!install_hle(emu, x)) {
        emu_close(emu);
        return 2;
    }
    if (x->state_in && !emu_load_state(emu, x->state_in)) fprintf(stderr, "could not load state %s\n", x->state_in);
    char code[16];
    emu_game_code(emu, code);
    const GameInfo* game = game_identify(code);
    int16_t samples[4096 * 2];
    long audio_frames = 0;
    uint32_t keys = 0;
    const char* p = script;
    FILE* dl = x->depth_log ? fopen(x->depth_log, "w") : NULL;  /* the stereo layout each time it changes */
    StereoLayout prev;
    memset(&prev, 0xFF, sizeof prev);
    int depth_changes = 0, depth_held = 0;
    StereoTracker tracker;
    memset(&tracker, 0, sizeof tracker);
    unsigned poke_f = 0, poke_a = 0, poke_v = 0;
    bool poke = x->poke && sscanf(x->poke, "%u:%x=%x", &poke_f, &poke_a, &poke_v) == 3;
    for (int f = 0; f < frames; ++f) {
        script_step(&p, f, &keys);
        emu_set_keys(emu, keys);
        if (poke && (unsigned) f + 1 >= poke_f) emu_write16(emu, poke_a, (uint16_t) poke_v);
        emu_run_frame(emu);
        audio_frames += emu_read_audio(emu, samples, 4096);
        if (dl) {
            size_t size;
            StereoLayout l;
            StereoLayout raw;
            stereo_layout(emu_mem_ptr(emu, EMU_MEM_EWRAM, &size), 1.0f, 8, &raw);
            bool held = stereo_track(&tracker, &raw, &l);
            if (held) ++depth_held;
            if (stereo_changed(&l, &prev)) {
                char line[160];
                stereo_describe(&l, line, sizeof line);
                fprintf(dl, "%d %s\n", f + 1, line);
                prev = l;
                ++depth_changes;
            }
        }
    }
    if (dl) {
        fclose(dl);
        printf("depth_log=%s changes=%d held=%d\n", x->depth_log, depth_changes, depth_held);
    }
    SDL_Surface* s = SDL_CreateSurfaceFrom(EMU_WIDTH, EMU_HEIGHT, SDL_PIXELFORMAT_XBGR8888,
                                           (void*) emu_video(emu), EMU_WIDTH * 4);
    bool ok = s && shot && SDL_SaveBMP(s, shot);
    long nonblack = 0;
    for (int i = 0; i < EMU_WIDTH * EMU_HEIGHT; ++i) nonblack += (emu_video(emu)[i] & 0xFFFFFF) != 0;
    printf("game=%s (%s) crc32=%08X frames=%u audio_samples=%ld nonblack_pixels=%ld shot=%s\n", code,
           game->name, (unsigned) emu_crc32(emu), (unsigned) emu_frame(emu), audio_frames, nonblack,
           ok ? shot : "(none)");
    if (game->ram_rng) printf("ram rng=%08X\n", (unsigned) emu_read32(emu, game->ram_rng));
    {
        static PetModel pm; /* the PET's view of the game, as the windowed PET panel would draw it */
        pet_model_update(&pm, emu, game, code, NULL);
        if (pm.save_valid)
            printf("place=%02X,%02X %s\n", pm.map_group, pm.map_id, pm.map_name ? pm.map_name : "");
    }
    if (x->dump) printf("dump=%s %s\n", x->dump, dump_ewram(emu, x->dump) ? "ok" : "FAILED");
    if (x->state_out) printf("state=%s %s\n", x->state_out, emu_save_state(emu, x->state_out) ? "ok" : "FAILED");
    int check_failed = 0;
    if (x->hle && !strcmp(x->hle, "probe")) hle_probe_report(stdout);
    else if (x->hle && !SDL_strncmp(x->hle, "check", 5)) {
        /* --hle-fuzz N: synthetic calls after the run (the game state is spent) */
        if (x->hle_fuzz > 0 && hle_check_fuzz(emu, x->hle_fuzz, 0, stdout) != 0) check_failed = 1;
        check_failed += hle_check_report(stdout);
    } else if (x->hle) hle_report(emu, stdout);
    SDL_DestroySurface(s);
    emu_close(emu);
    return check_failed ? 1 : 0;
}

/* Differential runner (plan C-1):
 *   mmbn4.exe rom.gba --diff FRAMES --hle all|NAME,NAME [--hle-mutate NAME]
 *             [--input SCRIPT] [--save FILE] [--state-in FILE] [--diff-out PREFIX]
 * Runs two cores side by side on the same input: A is the plain ROM, B has
 * the C hooks. After every frame it compares EWRAM, IWRAM, PRAM, VRAM and
 * OAM. Each core gets its own copy of the save. Prints the first divergent
 * frame and its byte spans; with --diff-out, that frame is written as
 * PREFIX_a.mbd1 / PREFIX_b.mbd1 for `mmbn-diff stream`. Exit 0 = identical
 * every frame, 3 = diverged but the last frame is identical again
 * ("converged": a boot loop that is still running when a frame ends gets
 * further on the core whose hooks take fewer cycles), 1 = still diverged.
 * The per-call proof that does not depend on timing is --hle check.
 *
 * The stacks (IWRAM 0x03007000..0x03007BA0: the main stack below 0x03007700,
 * the IRQ stack below 0x03007BA0, from crt0) are left out unless
 * --diff-strict: a hook takes a different number of cycles than the asm, so
 * interrupts land on other instructions and the IRQ frames and dead stack
 * words differ without any change in game state. Frames that differ only
 * there are counted as "stack-only". */
typedef struct { EmuMemRegion reg; const char* name; uint32_t base; } DiffRegion;
static const DiffRegion DIFF_REGIONS[] = {
    { EMU_MEM_EWRAM, "EWRAM", 0x02000000u }, { EMU_MEM_IWRAM, "IWRAM", 0x03000000u },
    { EMU_MEM_PRAM, "PRAM", 0x05000000u },   { EMU_MEM_VRAM, "VRAM", 0x06000000u },
    { EMU_MEM_OAM, "OAM", 0x07000000u },
};
#define N_DIFF_REGIONS ((int) SDL_arraysize(DIFF_REGIONS))

#define STACK_LO 0x03007000u
#define STACK_HI 0x03007BA0u

/* Compares one region; the stacks are skipped unless strict. */
static bool region_equal(const DiffRegion* r, const uint8_t* ma, const uint8_t* mb, size_t sz, bool strict) {
    if (strict || r->reg != EMU_MEM_IWRAM) return memcmp(ma, mb, sz) == 0;
    size_t lo = STACK_LO - r->base, hi = STACK_HI - r->base;
    return memcmp(ma, mb, lo) == 0 && memcmp(ma + hi, mb + hi, sz - hi) == 0;
}

static bool in_stack(const DiffRegion* r, size_t off, bool strict) {
    return !strict && r->reg == EMU_MEM_IWRAM && off >= STACK_LO - r->base && off < STACK_HI - r->base;
}

static bool copy_file(const char* src, const char* dst) {
    size_t n = 0;
    void* data = SDL_LoadFile(src, &n);
    if (!data) return false;
    bool ok = SDL_SaveFile(dst, data, n);
    SDL_free(data);
    return ok;
}

static bool write_mbd1(const char* path, Emu* emu, uint32_t frame) {
    SDL_IOStream* io = SDL_IOFromFile(path, "wb");
    if (!io) return false;
    uint8_t hdr[5] = { (uint8_t) frame, (uint8_t) (frame >> 8), (uint8_t) (frame >> 16), (uint8_t) (frame >> 24), 0x1F };
    bool ok = SDL_WriteIO(io, "MBD1", 4) == 4 && SDL_WriteIO(io, hdr, 5) == 5;
    for (int r = 0; r < N_DIFF_REGIONS && ok; ++r) {
        size_t sz = 0;
        const uint8_t* m = emu_mem_ptr(emu, DIFF_REGIONS[r].reg, &sz);
        ok = m && SDL_WriteIO(io, m, sz) == sz;
    }
    return SDL_CloseIO(io) && ok;
}

static int run_diff(const char* rom, int frames, const char* script, const char* save, const TestExtras* x) {
    if (!x->hle) {
        fprintf(stderr, "--diff needs --hle (all, or names from: %s)\n", hle_list());
        return 2;
    }
    char save_a[512] = "", save_b[512] = "";
    if (save && save[0]) {
        SDL_snprintf(save_a, sizeof save_a, "%s.diff_a", save);
        SDL_snprintf(save_b, sizeof save_b, "%s.diff_b", save);
        SDL_PathInfo info;
        if (SDL_GetPathInfo(save, &info) && (!copy_file(save, save_a) || !copy_file(save, save_b))) {
            fprintf(stderr, "could not copy save %s\n", save);
            return 2;
        }
    }
    Emu* a = emu_open(rom, save_a, SAMPLE_RATE);
    Emu* b = emu_open(rom, save_b, SAMPLE_RATE);
    if (!a || !b || !install_hle(b, x)) {
        emu_close(a);
        emu_close(b);
        return 2;
    }
    if (x->state_in && (!emu_load_state(a, x->state_in) || !emu_load_state(b, x->state_in))) {
        fprintf(stderr, "could not load state %s\n", x->state_in);
        emu_close(a);
        emu_close(b);
        return 2;
    }
    char code[16];
    emu_game_code(a, code);
    int16_t samples[4096 * 2];
    uint32_t keys = 0;
    const char* p = script;
    int first = -1, last = -1, divergent = 0, stack_only = 0;
    for (int f = 0; f < frames; ++f) {
        script_step(&p, f, &keys);
        emu_set_keys(a, keys);
        emu_set_keys(b, keys);
        emu_run_frame(a);
        emu_run_frame(b);
        while (emu_read_audio(a, samples, 4096) > 0) {}
        while (emu_read_audio(b, samples, 4096) > 0) {}
        bool same = true, stack_frame = false;
        for (int r = 0; r < N_DIFF_REGIONS; ++r) {
            size_t sa = 0, sb = 0;
            const uint8_t* ma = emu_mem_ptr(a, DIFF_REGIONS[r].reg, &sa);
            const uint8_t* mb = emu_mem_ptr(b, DIFF_REGIONS[r].reg, &sb);
            if (!ma || !mb || sa != sb) {
                fprintf(stderr, "diff: region %s unavailable\n", DIFF_REGIONS[r].name);
                emu_close(a);
                emu_close(b);
                return 2;
            }
            if (region_equal(&DIFF_REGIONS[r], ma, mb, sa, x->diff_strict)) {
                if (!x->diff_strict && r == 1 && memcmp(ma, mb, sa) != 0 && same) stack_frame = true;
                continue;
            }
            same = false;
            if (first >= 0) continue;
            /* first divergent frame: list up to 8 spans per region */
            int spans = 0;
            for (size_t i = 0; i < sa && spans < 8; ++i) {
                if (ma[i] == mb[i] || in_stack(&DIFF_REGIONS[r], i, x->diff_strict)) continue;
                size_t j = i;
                while (j < sa && ma[j] != mb[j] && !in_stack(&DIFF_REGIONS[r], j, x->diff_strict)) ++j;
                printf("diff frame=%d %s %08X..%08X (%u B) a=", f, DIFF_REGIONS[r].name,
                       (unsigned) (DIFF_REGIONS[r].base + i), (unsigned) (DIFF_REGIONS[r].base + j), (unsigned) (j - i));
                for (size_t k = i; k < j && k < i + 8; ++k) printf("%02X", ma[k]);
                printf(" b=");
                for (size_t k = i; k < j && k < i + 8; ++k) printf("%02X", mb[k]);
                printf("\n");
                ++spans;
                i = j;
            }
        }
        if (same && stack_frame) ++stack_only;
        if (!same) {
            ++divergent;
            last = f;
            if (first < 0) {
                first = f;
                if (x->diff_out) {
                    char pa[512], pb[512];
                    SDL_snprintf(pa, sizeof pa, "%s_a.mbd1", x->diff_out);
                    SDL_snprintf(pb, sizeof pb, "%s_b.mbd1", x->diff_out);
                    printf("diff-out %s %s %s\n", pa, pb, write_mbd1(pa, a, (uint32_t) f) && write_mbd1(pb, b, (uint32_t) f) ? "ok" : "FAILED");
                }
            }
        }
    }
    hle_report(b, stdout);
    const char* scope = x->diff_strict ? "EWRAM IWRAM PRAM VRAM OAM" : "EWRAM IWRAM-without-stacks PRAM VRAM OAM";
    if (first < 0)
        printf("diff game=%s frames=%d: IDENTICAL (%s; stack-only frames: %d)\n", code, frames, scope, stack_only);
    else if (last < frames - 1)
        printf("diff game=%s frames=%d: CONVERGED (%d divergent frames, %d..%d; identical from frame %d on; %s)\n",
               code, frames, divergent, first, last, last + 1, scope);
    else
        printf("diff game=%s frames=%d: DIVERGED at frame %d (%d divergent frames; %s)\n", code, frames, first,
               divergent, scope);
    emu_close(a);
    emu_close(b);
    return first < 0 ? 0 : last < frames - 1 ? 3 : 1;
}

static uint64_t sdl_now_ns(void) { return (uint64_t) SDL_GetTicksNS(); }

static int run_bench(const char* rom, const char* state_path, int frames, const char* save) {
    Emu* emu = emu_open(rom, save, SAMPLE_RATE);
    if (!emu) return 2;
    char code[16];
    emu_game_code(emu, code);
    const GameInfo* game = game_identify(code);
    BenchResult res = { 0 };
    bool ok = bench_run(emu, state_path, frames, sdl_now_ns, &res);
    emu_close(emu);
    if (!ok) return 3;
    printf("bench game=%s (%s) state=%s frames=%d mean_ms=%.3f p90_ms=%.3f p99_ms=%.3f max_ms=%.3f fps=%.1f\n",
           code, game->short_name, state_path ? state_path : "-", res.frames,
           res.mean_ms, res.p90_ms, res.p99_ms, res.max_ms, res.fps);
    return 0;
}

/* Sizes and places the game window (and the PET window beside it) in the usable display area:
 * the largest integer scale that fits, or scale_cfg (1..8) when set. The laptop runs 150% DPI scaling. */
static void fit_windows(SDL_Window* win, bool off_tv, int scale_cfg, SDL_Rect* pet_rect) {
    SDL_Rect usable;
    if (!SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(win), &usable)) return;
    const int title_h = 40, pet_w_base = PET_QVGA_W;
    int scale = scale_cfg;
    if (!scale) {
        scale = 1;
        if (off_tv) {
            while ((scale + 1) * (EMU_WIDTH + PET_QVGA_W) <= usable.w && (scale + 1) * PET_QVGA_H + title_h <= usable.h) ++scale;
        } else {
            while ((scale + 1) * EMU_WIDTH + pet_w_base * (scale + 1) / 2 <= usable.w &&
                   (scale + 1) * EMU_HEIGHT + title_h <= usable.h)
                ++scale;
        }
    }
    if (off_tv) {
        int gw = (EMU_WIDTH + PET_QVGA_W) * scale, gh = PET_QVGA_H * scale;
        SDL_SetWindowSize(win, gw, gh);
        SDL_SetWindowPosition(win, usable.x + (usable.w > gw ? (usable.w - gw) / 2 : 0), usable.y + title_h);
        return;
    }
    int gw = EMU_WIDTH * scale, gh = EMU_HEIGHT * scale;
    int pw = pet_w_base * scale / 2, ph = 240 * scale / 2;
    if (pw < 320) { pw = 320; ph = 240; }
    int total = gw + pw;
    int x0 = usable.x + (usable.w > total ? (usable.w - total) / 2 : 0);
    int y0 = usable.y + title_h;
    SDL_SetWindowSize(win, gw, gh);
    SDL_SetWindowPosition(win, x0, y0);
    *pet_rect = (SDL_Rect){ x0 + gw, y0, pw, ph };
    if (pet_rect->x + pw > usable.x + usable.w) pet_rect->x = usable.x + usable.w - pw;
    SDL_Log("Display usable %dx%d at %d,%d -> game %dx%d (x%d) at %d,%d, PET %dx%d at %d,%d", usable.w, usable.h,
            usable.x, usable.y, gw, gh, scale, x0, y0, pw, ph, pet_rect->x, pet_rect->y);
}

/* A saved window rectangle is used only if its centre is still on some display. */
static bool rect_on_screen(int x, int y, int w, int h) {
    SDL_Point c = { x + w / 2, y + h / 2 };
    return w > 0 && h > 0 && SDL_GetDisplayForPoint(&c) != 0;
}

static void set_presentation(SDL_Renderer* r, bool off_tv, const PcConfig* cfg) {
    SDL_SetRenderViewport(r, NULL);
    if (off_tv)
        SDL_SetRenderLogicalPresentation(r, EMU_WIDTH + PET_QVGA_W, PET_QVGA_H, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    else
        SDL_SetRenderLogicalPresentation(r, EMU_WIDTH, EMU_HEIGHT,
                                         cfg->integer_scale ? SDL_LOGICAL_PRESENTATION_INTEGER_SCALE : SDL_LOGICAL_PRESENTATION_LETTERBOX);
}

static void fail(const char* msg) {
    fprintf(stderr, "%s\n", msg);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "MMBN4", msg, NULL);
}

int main(int argc, char** argv) {
    /* E-1 test/CLI: mmbn4.exe --savemgr DIR list|backup|restore|import|export|info ... */
    if (argc > 2 && !strcmp(argv[1], "--savemgr")) return savemgr_cli(argc, argv);
    /* E-2 test/CLI: mmbn4.exe --setup DIR ROM (identify, patch and cache a ROM in DIR) */
    if (argc > 2 && (!strcmp(argv[1], "--setup") || !strcmp(argv[1], "--refresh"))) return romsetup_cli(argc, argv);
    int diff_frames = 0;
    int test_frames = 0, quit_after = 0, bench_frames = 0, pet_tab = 0, pet_menu = 0;
    const char *shot = NULL, *script = NULL, *test_save = "build/test.sav", *pet_shot = NULL, *bench_state = NULL;
    const char* rom_arg = (argc > 1 && argv[1][0] != '-') ? argv[1] : NULL;
    LauncherOpts lopts = { 0 };
    const char* pet_script = NULL;
    bool force_setup = false;
    TestExtras extras = { 0 };
    for (int i = rom_arg ? 2 : 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--force-setup")) { force_setup = true; continue; }
        if (!strcmp(argv[i], "--diff-strict")) { extras.diff_strict = true; continue; }
        if (!strcmp(argv[i], "--hle-required")) {  /* the smoke test's list of game-reached hooks */
            puts(hle_required_list());
            return 0;
        }
        if (i + 1 >= argc) break;
        if (!strcmp(argv[i], "--pick-rom")) lopts.pick_rom = argv[++i];
        else if (!strcmp(argv[i], "--launcher-shot")) lopts.shot = argv[++i];
        else if (!strcmp(argv[i], "--pet-script")) pet_script = argv[++i];
        else
        if (!strcmp(argv[i], "--test")) test_frames = SDL_atoi(argv[++i]);
        else if (!strcmp(argv[i], "--bench") && i + 2 < argc) {
            bench_state = argv[++i];
            bench_frames = SDL_atoi(argv[++i]);
        }
        else if (!strcmp(argv[i], "--quit-after")) quit_after = SDL_atoi(argv[++i]);
        else if (!strcmp(argv[i], "--pet-shot")) pet_shot = argv[++i];
        else if (!strcmp(argv[i], "--pet-tab")) pet_tab = SDL_atoi(argv[++i]);
        else if (!strcmp(argv[i], "--pet-menu")) pet_menu = SDL_atoi(argv[++i]);
        else if (!strcmp(argv[i], "--shot")) shot = argv[++i];
        else if (!strcmp(argv[i], "--input")) script = argv[++i];
        else if (!strcmp(argv[i], "--save")) test_save = argv[++i];
        else if (!strcmp(argv[i], "--dump")) extras.dump = argv[++i];
        else if (!strcmp(argv[i], "--state-in")) extras.state_in = argv[++i];
        else if (!strcmp(argv[i], "--state-out")) extras.state_out = argv[++i];
        else if (!strcmp(argv[i], "--hle")) extras.hle = argv[++i];
        else if (!strcmp(argv[i], "--hle-mutate")) extras.hle_mutate = argv[++i];
        else if (!strcmp(argv[i], "--hle-fuzz")) extras.hle_fuzz = SDL_atoi(argv[++i]);
        else if (!strcmp(argv[i], "--hle-log")) extras.hle_log = argv[++i];
        else if (!strcmp(argv[i], "--depth-log")) extras.depth_log = argv[++i];
        else if (!strcmp(argv[i], "--poke16")) extras.poke = argv[++i];
        else if (!strcmp(argv[i], "--diff")) diff_frames = SDL_atoi(argv[++i]);
        else if (!strcmp(argv[i], "--diff-out")) extras.diff_out = argv[++i];
    }
    if (diff_frames > 0) {
        SDL_Init(0);
        int rc = run_diff(rom_arg, diff_frames, script, test_save, &extras);
        SDL_Quit();
        return rc;
    }
    if (bench_frames > 0) {
        SDL_Init(0);
        int rc = run_bench(rom_arg, bench_state, bench_frames, test_save);
        SDL_Quit();
        return rc;
    }
    if (test_frames > 0) {
        SDL_Init(0);
        int rc = run_test(rom_arg, test_frames, shot, script, test_save, &extras);
        SDL_Quit();
        return rc;
    }

    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "direct3d11,direct3d12,vulkan,software");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) {
        fail(SDL_GetError());
        return 1;
    }

    char* data_dir = NULL;
    {
        /* MMBN4_DATA_DIR overrides the saves/config folder (used by the tests). */
        const char* ov = SDL_getenv("MMBN4_DATA_DIR");
        if (ov && ov[0]) {
            size_t l = strlen(ov);
            SDL_asprintf(&data_dir, "%s%s", ov, (ov[l - 1] == '/' || ov[l - 1] == '\\') ? "" : "/");
            SDL_CreateDirectory(data_dir);
        } else {
            data_dir = SDL_GetPrefPath("MMBN4Overhaul", "PC");
        }
    }
    /* E-1b: a restore requested from the PET menu is applied now, before the core opens the
     * save, then every save is backed up (skipped when unchanged since the newest backup). */
    {
        char rmsg[200] = { 0 };
        if (savemgr_apply_pending(data_dir, rmsg, sizeof rmsg)) SDL_Log("save manager: %s", rmsg);
        else if (rmsg[0]) SDL_Log("save manager: %s", rmsg);
        savemgr_backup_all(data_dir, SAVEMGR_KEEP, true);
    }
    char save_path[1024], state_path[1024], cfg_path[1024], rom_buf[1100];
    snprintf(cfg_path, sizeof cfg_path, "%smmbn4.ini", data_dir);
    PcConfig cfg;
    pc_config_load(&cfg, cfg_path);

    /* E-2a: which ROM runs. A path on the command line wins; then the patched ROM cached in the data
     * folder for the chosen version; then (dev, run from MMBN4-Decomp/) the build output or clean ROM;
     * otherwise the first-run screen asks for a clean ROM and patches it. */
    const char* rom = rom_arg;
    bool from_cache = false;
    if (!rom && !force_setup) {
        if (romsetup_cached(data_dir, cfg.version)) {
            /* A release with a new .bps: rebuild the cache from the remembered clean ROM. The old cache
             * stays until the new one is written, and keeps running if the player cancels or it fails. */
            char rmsg[300];
            RsRefresh rr = romsetup_refresh(data_dir, cfg.version, cfg.clean_rom[cfg.version], rmsg, sizeof rmsg);
            if (rr == RS_NEED_ROM) {
                LauncherOpts ro = lopts;
                ro.notice = rmsg;
                ro.require_version = cfg.version;
                int ver_before = cfg.version;
                if (launcher_run(data_dir, &cfg, cfg_path, cfg.version, &ro) != 1) {
                    SDL_Log("patch update skipped, keeping the current ROM");
                    cfg.version = ver_before;
                }
            } else if (rr != RS_CURRENT) {
                SDL_Log("patch update: %s", rmsg);
            }
            romsetup_cache_path(data_dir, cfg.version, rom_buf, sizeof rom_buf);
            rom = rom_buf;
            from_cache = true;
        } else {
            rom = find_dev_rom(cfg.version);
        }
    }
    if (!rom) {
        if (launcher_run(data_dir, &cfg, cfg_path, cfg.version, &lopts) != 1) {
            SDL_free(data_dir);
            SDL_Quit();
            return lopts.pick_rom ? 3 : 0;
        }
        romsetup_cache_path(data_dir, cfg.version, rom_buf, sizeof rom_buf);
        rom = rom_buf;
        from_cache = true;
    }

    /* The save is named by the header's game code (0xAC), so patched and
     * original builds of the same version share one save. */
    char short_code[5] = "GAME";
    {
        SDL_IOStream* io = SDL_IOFromFile(rom, "rb");
        if (io && SDL_SeekIO(io, 0xAC, SDL_IO_SEEK_SET) == 0xAC && SDL_ReadIO(io, short_code, 4) == 4) {
            short_code[4] = '\0';
        }
        if (io) SDL_CloseIO(io);
    }
    snprintf(save_path, sizeof save_path, "%s%s.sav", data_dir, short_code);
    snprintf(state_path, sizeof state_path, "%s%s.state1", data_dir, short_code);

    static Pet pet;  /* large (backup list): static */
    snprintf(pet.save_dir, sizeof pet.save_dir, "%s", data_dir);
    pet_overview_scan(&pet);  /* before the core locks the running save */
    Emu* emu = emu_open(rom, save_path, SAMPLE_RATE);
    if (!emu) {
        if (from_cache) {
            SDL_RemovePath(rom);
            fail("The saved patched ROM could not be loaded and was removed. Start the game again to set it up.");
        } else {
            fail("Could not load the ROM.");
        }
        SDL_Quit();
        return 1;
    }
    if (extras.state_in && !emu_load_state(emu, extras.state_in)) {
        SDL_Log("could not load state %s", extras.state_in);
    }
    char code[16];
    emu_game_code(emu, code);
    const GameInfo* game = game_identify(code);
    SDL_Log("ROM %s (%s), save %s", rom, code, save_path);

    SDL_Window* window = NULL;
    SDL_Renderer* renderer = NULL;
    SDL_Rect pet_place_next_to = { 0, 0, 0, 0 };
    char title[128];
    snprintf(title, sizeof title, "MMBN4 Overhaul - %s", game->name);
    if (!SDL_CreateWindowAndRenderer(title, EMU_WIDTH * SCALE, EMU_HEIGHT * SCALE, SDL_WINDOW_RESIZABLE,
                                     &window, &renderer)) {
        fail(SDL_GetError());
        return 1;
    }
    const bool start_off_tv = cfg.off_tv;
    fit_windows(window, start_off_tv, cfg.scale, &pet_place_next_to);
    bool restored_window = false;
    if (cfg.remember_window && rect_on_screen(cfg.win_x, cfg.win_y, cfg.win_w, cfg.win_h)) {
        SDL_SetWindowSize(window, cfg.win_w, cfg.win_h);
        SDL_SetWindowPosition(window, cfg.win_x, cfg.win_y);
        restored_window = true;
    }
    SDL_SetRenderVSync(renderer, 0);
    set_presentation(renderer, false, &cfg);
    SDL_Texture* screen = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XBGR8888, SDL_TEXTUREACCESS_STREAMING,
                                            EMU_WIDTH, EMU_HEIGHT);
    SDL_SetTextureScaleMode(screen, cfg.smooth ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
    SDL_Log("Renderer: %s", SDL_GetRendererName(renderer));

    pet.cfg = &cfg;
    pet.running_version = strcmp(code, "B4BE") == 0 ? 1 : 0;
    if (!pet_create(&pet)) SDL_Log("PET window failed: %s", SDL_GetError());
    else {
        if (pet_tab >= 0 && pet_tab < PET_TAB_COUNT) pet.ui.active_tab = (PetTab) pet_tab;
        if (pet_place_next_to.w > 0) {
            SDL_SetWindowSize(pet.window, pet_place_next_to.w, pet_place_next_to.h);
            SDL_SetWindowPosition(pet.window, pet_place_next_to.x, pet_place_next_to.y);
        }
        if (cfg.remember_window && restored_window && rect_on_screen(cfg.pet_x, cfg.pet_y, cfg.pet_w, cfg.pet_h)) {
            SDL_SetWindowSize(pet.window, cfg.pet_w, cfg.pet_h);
            SDL_SetWindowPosition(pet.window, cfg.pet_x, cfg.pet_y);
        }
    }
    if (pet_menu > 0) pet_menu_open(&pet, pet_menu);
    SDL_RaiseWindow(window);

    PetModel pet_model = { 0 };

    SDL_AudioSpec spec = { SDL_AUDIO_S16, 2, SAMPLE_RATE };
    SDL_AudioStream* audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
    if (audio) {
        SDL_SetAudioStreamGain(audio, cfg.volume / 100.0f);
        SDL_ResumeAudioStreamDevice(audio);
    }
    else SDL_Log("No audio: %s", SDL_GetError());

    SDL_Gamepad* pad = NULL;
    int16_t samples[4096 * 2];
    bool running = true, fullscreen = false, off_tv = cfg.off_tv;
    if (off_tv) {
        if (pet.window && pet.visible) pet_toggle(&pet);
        set_presentation(renderer, true, &cfg);
    }
    if (cfg.remember_window && cfg.win_fs) {
        fullscreen = true;
        SDL_SetWindowFullscreen(window, true);
    }
    /* --pet-script "FRAME:click:X,Y;FRAME:key:Name;..." feeds PET-menu clicks (PET logical coordinates)
     * and keys to the Setup menus at the given emulated frame (tests only). */
    struct { uint32_t frame; bool key; int x, y; SDL_Scancode sc; bool done; } script_ev[64];
    int script_n = 0;
    if (pet_script) {
        char tmp[1024];
        SDL_strlcpy(tmp, pet_script, sizeof tmp);
        char* save = NULL;
        for (char* t = SDL_strtok_r(tmp, ";", &save); t && script_n < 64; t = SDL_strtok_r(NULL, ";", &save)) {
            char* c1 = strchr(t, ':');
            char* c2 = c1 ? strchr(c1 + 1, ':') : NULL;
            if (!c2) continue;
            *c1 = *c2 = 0;
            script_ev[script_n].frame = (uint32_t) SDL_atoi(t);
            script_ev[script_n].key = !strcmp(c1 + 1, "key");
            script_ev[script_n].done = false;
            if (script_ev[script_n].key) script_ev[script_n].sc = SDL_GetScancodeFromName(c2 + 1);
            else sscanf(c2 + 1, "%d,%d", &script_ev[script_n].x, &script_ev[script_n].y);
            ++script_n;
        }
    }
    PcConfig applied = cfg;  /* what the live window state reflects; Setup edits cfg, the loop applies the difference */
    static uint32_t lcd_buf[EMU_WIDTH * EMU_HEIGHT];
    const char* message = NULL;
    Uint64 message_until = 0;
    Uint64 next = SDL_GetTicksNS();
    Uint64 fps_t0 = next;
    uint32_t fps_f0 = emu_frame(emu);
    double fps = 0;

    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_EVENT_QUIT:
                running = false;
                break;
            case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
                if (pet.window && e.window.windowID == SDL_GetWindowID(pet.window)) pet_toggle(&pet);
                else running = false;
                break;
            case SDL_EVENT_GAMEPAD_ADDED:
                if (!pad) pad = SDL_OpenGamepad(e.gdevice.which);
                break;
            case SDL_EVENT_GAMEPAD_REMOVED:
                if (pad && e.gdevice.which == SDL_GetGamepadID(pad)) {
                    SDL_CloseGamepad(pad);
                    pad = NULL;
                }
                break;
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
                if (e.button.button == SDL_BUTTON_LEFT) {
                    const char* act = NULL;
                    if (!off_tv && pet.window && e.button.windowID == SDL_GetWindowID(pet.window)) {
                        act = pet_click(&pet, &pet_model, e.button.x, e.button.y, emu, game);
                    } else if (off_tv && e.button.windowID == SDL_GetWindowID(window)) {
                        float lx = 0, ly = 0;
                        SDL_RenderCoordinatesFromWindow(renderer, e.button.x, e.button.y, &lx, &ly);
                        if ((int) lx >= EMU_WIDTH && pet_menu_click(&pet, (int) lx - EMU_WIDTH, (int) ly, &act)) {
                            /* consumed by the Saves menu */
                        } else if ((int) lx >= EMU_WIDTH && !pet.menu) {
                            act = pet_ui_click(&pet.ui, &pet_model, PET_LAYOUT_QVGA,
                                               (int) lx - EMU_WIDTH, (int) ly, emu, game);
                        }
                    }
                    if (act) {
                        message = act;
                        message_until = SDL_GetTicksNS() + SDL_NS_PER_SECOND * 2;
                    }
                }
                break;
            case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
                pet_capture_button(&pet, (SDL_GamepadButton) e.gbutton.button);
                break;
            case SDL_EVENT_KEY_DOWN:
                if (e.key.repeat) break;
                if (pet_capture_key(&pet, e.key.scancode)) break;  /* Setup > Controls is waiting for a key */
                if (e.key.key == SDLK_ESCAPE) running = false;
                else if (e.key.key == SDLK_F1 && pet.window && !off_tv) pet_toggle(&pet);
                else if (e.key.key == SDLK_F3) pet_menu_toggle(&pet);
                else if (e.key.key == SDLK_F2) {
                    off_tv = !off_tv;
                    cfg.off_tv = off_tv;
                    pc_config_save(&cfg, cfg_path);
                    if (off_tv) {
                        if (pet.window && pet.visible) pet_toggle(&pet);
                        set_presentation(renderer, true, &cfg);
                        message = "Off-TV single-window ON (F2)";
                    } else {
                        set_presentation(renderer, false, &cfg);
                        if (pet.window && !pet.visible) pet_toggle(&pet);
                        message = "Off-TV OFF (dual window)";
                    }
                    message_until = SDL_GetTicksNS() + SDL_NS_PER_SECOND * 2;
                }
                else if (e.key.key == SDLK_F11) {
                    fullscreen = !fullscreen;
                    SDL_SetWindowFullscreen(window, fullscreen);
                } else if (e.key.key == SDLK_F5) {
                    message = emu_save_state(emu, state_path) ? "State saved" : "State save FAILED";
                    message_until = SDL_GetTicksNS() + SDL_NS_PER_SECOND * 2;
                } else if (e.key.key == SDLK_F7) {
                    message = emu_load_state(emu, state_path) ? "State loaded" : "No state to load";
                    message_until = SDL_GetTicksNS() + SDL_NS_PER_SECOND * 2;
                }
                break;
            }
        }
        if (message && SDL_GetTicksNS() > message_until) message = NULL;

        for (int k = 0; k < script_n; ++k) {
            if (script_ev[k].done || emu_frame(emu) < script_ev[k].frame) continue;
            script_ev[k].done = true;
            const char* m = NULL;
            if (script_ev[k].key) pet_capture_key(&pet, script_ev[k].sc);
            else pet_menu_click(&pet, script_ev[k].x, script_ev[k].y, &m);
        }
        /* Setup changes: apply what differs from the live state, then save the config. */
        if (pet.cfg_dirty) {
            pet.cfg_dirty = false;
            if (cfg.volume != applied.volume && audio) SDL_SetAudioStreamGain(audio, cfg.volume / 100.0f);
            if (cfg.smooth != applied.smooth) SDL_SetTextureScaleMode(screen, cfg.smooth ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
            if (cfg.integer_scale != applied.integer_scale && !off_tv) set_presentation(renderer, false, &cfg);
            if (cfg.scale != applied.scale && !fullscreen) {
                SDL_Rect pr = { 0, 0, 0, 0 };
                fit_windows(window, off_tv, cfg.scale, &pr);
                if (pr.w > 0 && pet.window) {
                    SDL_SetWindowSize(pet.window, pr.w, pr.h);
                    SDL_SetWindowPosition(pet.window, pr.x, pr.y);
                }
            }
            applied = cfg;
            pc_config_save(&cfg, cfg_path);
        }
        uint32_t keys = keyboard_keys(&cfg) | gamepad_keys(pad, &cfg) | pet_ui_pop_keys(&pet.ui);
        if (pet.cap_kind) keys = 0;  /* a remap is waiting for its key: the game sees nothing */
        const bool* kb = SDL_GetKeyboardState(NULL);
        bool ff = kb[cfg.key[PC_IN_FF]] || gamepad_fast_forward(pad);
        emu_set_keys(emu, keys);

        int frames = ff ? cfg.ff_speed : 1;
        for (int i = 0; i < frames; ++i) {
            emu_run_frame(emu);
            int n = emu_read_audio(emu, samples, 4096);
            if (audio && !ff && n > 0) SDL_PutAudioStreamData(audio, samples, n * 4);
        }

        Uint64 now = SDL_GetTicksNS();
        if (now - fps_t0 >= SDL_NS_PER_SECOND / 2) {
            fps = (emu_frame(emu) - fps_f0) * 1e9 / (double) (now - fps_t0);
            fps_t0 = now;
            fps_f0 = emu_frame(emu);
        }
        PetStatus st = { fps, ff, keys, message };
        pet_model_update(&pet_model, emu, game, code, &st);

        if (cfg.lcd) {
            lcd_correct(emu_video(emu), lcd_buf);
            SDL_UpdateTexture(screen, NULL, lcd_buf, EMU_WIDTH * 4);
        } else {
            SDL_UpdateTexture(screen, NULL, emu_video(emu), EMU_WIDTH * 4);
        }
        SDL_SetRenderViewport(renderer, NULL);
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        if (off_tv) {
            SDL_FRect game_dst = { 0.0f, (float) ((PET_QVGA_H - EMU_HEIGHT) / 2),
                                   (float) EMU_WIDTH, (float) EMU_HEIGHT };
            SDL_RenderTexture(renderer, screen, NULL, &game_dst);
            SDL_Rect pet_vp = { EMU_WIDTH, 0, PET_QVGA_W, PET_QVGA_H };
            SDL_SetRenderViewport(renderer, &pet_vp);
            UiDraw ui = ui_draw_sdl3(renderer);
            pet_ui_draw(&ui, &pet_model, &pet.ui, PET_LAYOUT_QVGA);
            pet_menu_draw(&pet, &ui);
            SDL_SetRenderViewport(renderer, NULL);
        } else {
            SDL_RenderTexture(renderer, screen, NULL, NULL);
            pet_draw(&pet, &pet_model);
        }
        SDL_RenderPresent(renderer);

        /* --quit-after N [--pet-shot file.bmp]: dev check of the windowed
         * path; saves the PET window's own pixels (not the desktop). */
        if (quit_after > 0 && emu_frame(emu) >= (uint32_t) quit_after) {
            if (pet_shot && pet.renderer) {
                pet_render(&pet, &pet_model);  /* read back before presenting */
                SDL_Surface* s = SDL_RenderReadPixels(pet.renderer, NULL);
                if (s) {
                    SDL_SaveBMP(s, pet_shot);
                    SDL_DestroySurface(s);
                }
            }
            int ww, wh, pw, ph, wx, wy;
            SDL_GetWindowSize(window, &ww, &wh);
            SDL_GetWindowSizeInPixels(window, &pw, &ph);
            SDL_GetWindowPosition(window, &wx, &wy);
            SDL_Log("game window %dx%d (pixels %dx%d) at %d,%d; display scale %.2f, window scale %.2f", ww, wh,
                    pw, ph, wx, wy, SDL_GetDisplayContentScale(SDL_GetDisplayForWindow(window)),
                    SDL_GetWindowDisplayScale(window));
            if (pet.window) {
                SDL_GetWindowSize(pet.window, &ww, &wh);
                SDL_GetWindowSizeInPixels(pet.window, &pw, &ph);
                SDL_GetWindowPosition(pet.window, &wx, &wy);
                SDL_Log("PET window %dx%d (pixels %dx%d) at %d,%d", ww, wh, pw, ph, wx, wy);
            }
            SDL_Log("quit-after %d reached, fps %.2f", quit_after, fps);
            running = false;
        }

        /* Pace to 59.7275 fps; nudge by the audio queue so it neither
         * underruns nor builds latency. */
        if (!ff) {
            double step = EMU_FRAME_NS;
            if (audio && cfg.pacing == 0) {
                int queued = SDL_GetAudioStreamQueued(audio) / 4;  /* sample frames */
                int target = SAMPLE_RATE / 20;                     /* ~50 ms */
                if (queued > target * 2) step *= 1.02;
                else if (queued < target / 2) step *= 0.98;
            }
            next += (Uint64) step;
            now = SDL_GetTicksNS();
            if (next > now) SDL_DelayPrecise(next - now);
            else if (now - next > (Uint64) (EMU_FRAME_NS * 5)) next = now;
        } else {
            next = SDL_GetTicksNS();
            if (audio) SDL_ClearAudioStream(audio);
        }
    }

    if (cfg.remember_window) {
        /* Window-state memory: the windowed rectangles are kept while fullscreen so they survive. */
        cfg.win_fs = fullscreen;
        if (!fullscreen) {
            SDL_GetWindowSize(window, &cfg.win_w, &cfg.win_h);
            SDL_GetWindowPosition(window, &cfg.win_x, &cfg.win_y);
        }
        if (pet.window) {
            SDL_GetWindowSize(pet.window, &cfg.pet_w, &cfg.pet_h);
            SDL_GetWindowPosition(pet.window, &cfg.pet_x, &cfg.pet_y);
        }
        pc_config_save(&cfg, cfg_path);
    }
    emu_close(emu);  /* writes SRAM */
    if (pad) SDL_CloseGamepad(pad);
    if (audio) SDL_DestroyAudioStream(audio);
    pet_destroy(&pet);
    SDL_DestroyTexture(screen);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_free(data_dir);
    SDL_Quit();
    return 0;
}
