#include "launcher.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#include "pet_ui.h"
#include "romsetup.h"
#include "ui_draw_sdl3.h"

static SDL_Mutex* g_lock;
static char g_picked[1024];
static bool g_have_pick;

static void SDLCALL on_file(void* ud, const char* const* list, int filter) {
    (void) ud;
    (void) filter;
    if (!list || !list[0]) return;  /* error or cancel */
    SDL_LockMutex(g_lock);
    snprintf(g_picked, sizeof g_picked, "%s", list[0]);
    g_have_pick = true;
    SDL_UnlockMutex(g_lock);
}

static bool in_rect(float x, float y, int rx, int ry, int rw, int rh) {
    return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}

static void btn(const UiDraw* ui, int x, int y, int w, int h, const char* label, bool on) {
    ui->rect(ui->ctx, x, y, w, h, on ? ui_rgb(20, 90, 140) : ui_rgb(18, 42, 82));
    ui->rect_outline(ui->ctx, x, y, w, h, ui_rgb(40, 120, 190));
    ui->text(ui->ctx, x + (w - 8 * (int) strlen(label)) / 2, y + (h - 8) / 2, label, ui_rgb(220, 240, 255));
}

static void draw(SDL_Renderer* r, const char* status, bool bad, int want) {
    UiDraw ui = ui_draw_sdl3(r);
    UiColor cyan = ui_rgb(0, 210, 255), muted = ui_rgb(130, 160, 190);
    ui.clear(ui.ctx, ui_rgb(10, 24, 48));
    ui.rect(ui.ctx, 0, 0, PET_QVGA_W, 16, ui_rgb(18, 42, 82));
    ui.text(ui.ctx, 6, 4, "MMBN4 VIOLET ECLIPSE  -  SETUP", cyan);
    ui.text(ui.ctx, 12, 28, "Welcome! The game needs your own", ui_rgb(220, 240, 255));
    ui.text(ui.ctx, 12, 38, "clean ROM, which is patched here:", ui_rgb(220, 240, 255));
    ui.text(ui.ctx, 12, 54, "  Mega Man Battle Network 4", muted);
    ui.text(ui.ctx, 12, 64, "  Red Sun or Blue Moon (USA)", muted);
    btn(&ui, 40, 84, 240, 28, "Choose ROM file...", true);
    ui.text(ui.ctx, 12, 120, "or drop the .gba file on this window.", muted);
    char line[64];
    snprintf(line, sizeof line, "Last used: %s", ROMSETUP_VERSION[want].name);
    ui.text(ui.ctx, 12, 136, line, muted);
    ui.text(ui.ctx, 12, 150, "The ROM is only read; the patched", muted);
    ui.text(ui.ctx, 12, 160, "copy stays in your data folder.", muted);
    /* status, wrapped at 38 characters */
    UiColor sc = bad ? ui_rgb(255, 120, 100) : ui_rgb(120, 230, 140);
    size_t n = strlen(status);
    for (size_t i = 0, row = 0; i < n && row < 5; i += 38, ++row) {
        char seg[40];
        snprintf(seg, sizeof seg, "%.38s", status + i);
        ui.text(ui.ctx, 12, 176 + (int) row * 10, seg, sc);
    }
    btn(&ui, 230, 218, 80, 16, "Quit", false);
}

int launcher_run(const char* data_dir, PcConfig* cfg, const char* cfg_path, int want_version, const LauncherOpts* opts) {
    SDL_Window* win = NULL;
    SDL_Renderer* r = NULL;
    if (!SDL_CreateWindowAndRenderer("MMBN4 Violet Eclipse - first run", PET_QVGA_W * 2, PET_QVGA_H * 2, 0, &win, &r))
        return 0;
    SDL_SetRenderLogicalPresentation(r, PET_QVGA_W, PET_QVGA_H, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    g_lock = SDL_CreateMutex();
    char status[256] = "";
    bool bad = false, done = false, result = false;
    bool scripted = opts && opts->pick_rom;
    char pending[1024] = "";
    if (scripted) snprintf(pending, sizeof pending, "%s", opts->pick_rom);
    const SDL_DialogFileFilter filters[] = { { "GBA ROM", "gba;bin" }, { "All files", "*" } };
    bool dialog_open = false;
    bool want_only = opts && opts->notice;
    if (want_only) snprintf(status, sizeof status, "%s", opts->notice), bad = true;

    while (!done) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) done = true;
            else if (e.type == SDL_EVENT_DROP_FILE && e.drop.data) snprintf(pending, sizeof pending, "%s", e.drop.data);
            else if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE) done = true;
            else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT) {
                float lx = 0, ly = 0;
                SDL_RenderCoordinatesFromWindow(r, e.button.x, e.button.y, &lx, &ly);
                if (in_rect(lx, ly, 230, 218, 80, 16)) done = true;
                else if (in_rect(lx, ly, 40, 84, 240, 28) && !dialog_open) {
                    dialog_open = true;
                    SDL_ShowOpenFileDialog(on_file, NULL, win, filters, 2, NULL, false);
                }
            }
        }
        SDL_LockMutex(g_lock);
        if (g_have_pick) {
            snprintf(pending, sizeof pending, "%s", g_picked);
            g_have_pick = false;
            dialog_open = false;
        }
        SDL_UnlockMutex(g_lock);

        if (pending[0]) {
            char hex[41], err[160], msg[256];
            snprintf(status, sizeof status, "Checking and patching...");
            bad = false;
            draw(r, status, bad, want_version);
            SDL_RenderPresent(r);
            int ver = romsetup_identify(pending, hex, err, sizeof err);
            if (ver < 0) {
                snprintf(status, sizeof status, "%s", err);
                bad = true;
            } else if (want_only && ver != opts->require_version) {
                snprintf(status, sizeof status, "That is %s, but %s is being updated. Choose the %s ROM.",
                         ROMSETUP_VERSION[ver].name, ROMSETUP_VERSION[opts->require_version].name, ROMSETUP_VERSION[opts->require_version].name);
                bad = true;
            } else if (!romsetup_build(data_dir, ver, pending, NULL, msg, sizeof msg)) {
                snprintf(status, sizeof status, "%s", msg);
                bad = true;
            } else {
                cfg->version = ver;
                snprintf(cfg->clean_rom[ver], sizeof cfg->clean_rom[0], "%s", pending);
                pc_config_save(cfg, cfg_path);
                result = true;
                done = true;
            }
            if (bad) SDL_Log("setup: %s", status);
            pending[0] = 0;
            if (scripted) done = true;  /* a scripted pick runs once */
        }
        draw(r, status, bad, want_version);
        if (opts && opts->shot) {
            SDL_Surface* s = SDL_RenderReadPixels(r, NULL);
            if (s) {
                SDL_SaveBMP(s, opts->shot);
                SDL_DestroySurface(s);
            }
            done = true;
        }
        SDL_RenderPresent(r);
        if (!done) SDL_Delay(16);
    }
    SDL_DestroyMutex(g_lock);
    g_lock = NULL;
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    return result ? 1 : 0;
}
