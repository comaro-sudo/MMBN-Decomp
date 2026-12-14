/* E-2b/c/d: Setup menus drawn over the PET (or the off-TV panel): settings, controls,
 * game version and save overview, update link. 320x240 logical, debug font 8x8. */
#include <stdio.h>
#include <string.h>

#include "pet.h"

/* origin remote of the project (git remote get-url origin, 2026-12-13); only ever opened, nothing is sent */
#define RELEASES_URL "https://github.com/comaro-sudo/MMBN-Decomp/releases"

enum { M_MAIN = 3, M_SET = 4, M_CTL = 5, M_VER = 6 };

static bool in_rect(int x, int y, int rx, int ry, int rw, int rh) {
    return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}

static void button(const UiDraw* ui, int x, int y, int w, const char* label, bool on) {
    UiColor fill = on ? ui_rgb(20, 90, 140) : ui_rgb(18, 42, 82), line = ui_rgb(40, 120, 190);
    ui->rect(ui->ctx, x, y, w, 16, fill);
    ui->rect_outline(ui->ctx, x, y, w, 16, line);
    ui->text(ui->ctx, x + 6, y + 4, label, ui_rgb(220, 240, 255));
}

/* The running game keeps its own .sav open (exclusive on Windows), so a read can fail for that
 * version: the snapshot taken at start (pet_overview_scan) is kept then. */
void pet_overview_scan(Pet* pet) {
    for (int v = 0; v < ROMSETUP_VERSIONS; ++v) {
        char path[1100], err[96];
        const char* code = v == 0 ? "B4WE" : "B4BE";
        uint8_t* sav = NULL;
        SaveInfo info;
        snprintf(path, sizeof path, "%s%s.sav", pet->save_dir, code);
        if (savemgr_load_any(path, &sav, &info, err, sizeof err)) {
            pet->overview[v].present = true;
            pet->overview[v].info = info;
        }
        if (sav) SDL_free(sav);
    }
}

void pet_setup_open(Pet* pet) {
    pet->menu = M_MAIN;
    pet->menu_msg[0] = 0;
    pet->cap_kind = 0;
    pet_overview_scan(pet);
}

/* ---- settings rows ---- */
#define SET_ROWS 8
static const char* SET_LABEL[SET_ROWS] = {
    "Window scale", "Filter", "Integer scale", "LCD colour fix", "Volume", "Frame pacing", "Fast-forward", "Remember window",
};

static void set_value(const PcConfig* c, int row, char* out, size_t n) {
    switch (row) {
    case 0: if (c->scale) snprintf(out, n, "%dx", c->scale); else snprintf(out, n, "Auto"); break;
    case 1: snprintf(out, n, "%s", c->smooth ? "Smooth" : "Sharp"); break;
    case 2: snprintf(out, n, "%s", c->integer_scale ? "On" : "Off"); break;
    case 3: snprintf(out, n, "%s", c->lcd ? "On" : "Off"); break;
    case 4: snprintf(out, n, "%d%%", c->volume); break;
    case 5: snprintf(out, n, "%s", c->pacing ? "Timer" : "Audio"); break;
    case 6: snprintf(out, n, "%dx", c->ff_speed); break;
    default: snprintf(out, n, "%s", c->remember_window ? "On" : "Off"); break;
    }
}

static void set_step(PcConfig* c, int row, int dir) {
    switch (row) {
    case 0: c->scale = (c->scale + dir + 9) % 9; break;
    case 1: c->smooth = !c->smooth; break;
    case 2: c->integer_scale = !c->integer_scale; break;
    case 3: c->lcd = !c->lcd; break;
    case 4: c->volume += 10 * dir; if (c->volume < 0) c->volume = 0; if (c->volume > 100) c->volume = 100; break;
    case 5: c->pacing = !c->pacing; break;
    case 6: c->ff_speed = dir > 0 ? (c->ff_speed == 2 ? 4 : c->ff_speed == 4 ? 8 : 2) : (c->ff_speed == 8 ? 4 : c->ff_speed == 4 ? 2 : 8); break;
    default: c->remember_window = !c->remember_window; break;
    }
}

/* ---- controls ---- */
static const char* pad_name(SDL_GamepadButton b) {
    switch (b) {
    case SDL_GAMEPAD_BUTTON_SOUTH: return "South";
    case SDL_GAMEPAD_BUTTON_EAST: return "East";
    case SDL_GAMEPAD_BUTTON_WEST: return "West";
    case SDL_GAMEPAD_BUTTON_NORTH: return "North";
    case SDL_GAMEPAD_BUTTON_BACK: return "Back";
    case SDL_GAMEPAD_BUTTON_START: return "Start";
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return "Dpad Up";
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return "Dpad Down";
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return "Dpad Left";
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return "Dpad Right";
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return "LB";
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return "RB";
    case SDL_GAMEPAD_BUTTON_LEFT_STICK: return "L-Stick";
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return "R-Stick";
    case SDL_GAMEPAD_BUTTON_GUIDE: return "Guide";
    default: return SDL_GetGamepadStringForButton(b);
    }
}

static int ctl_count(const Pet* p) { return p->ctl_pad ? PC_PAD_COUNT : PC_IN_COUNT; }

/* Two columns of 6 rows: x 24 and 164, width 132, step 18 from y 62. */
static bool ctl_row_rect(int i, int* x, int* y) {
    *x = i < 6 ? 24 : 164;
    *y = 62 + (i % 6) * 18;
    return true;
}

bool pet_capture_key(Pet* pet, SDL_Scancode sc) {
    if (pet->menu != M_CTL || pet->cap_kind != 1) return false;
    if (sc != SDL_SCANCODE_ESCAPE) {
        /* the same key on another input swaps with it, so nothing ends up unbound */
        for (int i = 0; i < PC_IN_COUNT; ++i)
            if (i != pet->cap_idx && pet->cfg->key[i] == sc) pet->cfg->key[i] = pet->cfg->key[pet->cap_idx];
        pet->cfg->key[pet->cap_idx] = sc;
        pet->cfg_dirty = true;
    }
    pet->cap_kind = 0;
    pet->menu_msg[0] = 0;
    return true;
}

bool pet_capture_button(Pet* pet, SDL_GamepadButton b) {
    if (pet->menu != M_CTL || pet->cap_kind != 2) return false;
    for (int i = 0; i < PC_PAD_COUNT; ++i)
        if (i != pet->cap_idx && pet->cfg->pad[i] == b) pet->cfg->pad[i] = pet->cfg->pad[pet->cap_idx];
    pet->cfg->pad[pet->cap_idx] = b;
    pet->cfg_dirty = true;
    pet->cap_kind = 0;
    pet->menu_msg[0] = 0;
    return true;
}

/* ---- version and saves ---- */
static void save_line(const Pet* pet, int v, char* l1, size_t n1, char* l2, size_t n2) {
    if (!pet->overview[v].present) {
        snprintf(l1, n1, "%s: no save yet", ROMSETUP_VERSION[v].name);
        l2[0] = 0;
        return;
    }
    const SaveInfo* i = &pet->overview[v].info;
    unsigned secs = i->frames / 60;
    snprintf(l1, n1, "%s: NG+ %u  %uh%02um", ROMSETUP_VERSION[v].name, (unsigned) i->playthrough - 1, secs / 3600, secs / 60 % 60);
    snprintf(l2, n2, "  %d/12 Souls %d/512 Lib %uZ", i->souls, i->library, (unsigned) i->zenny);
}

/* ---- draw ---- */
void pet_setup_draw(Pet* pet, const UiDraw* ui) {
    UiColor bg = ui_rgb(6, 14, 30), cyan = ui_rgb(0, 210, 255), muted = ui_rgb(130, 160, 190), warn = ui_rgb(255, 220, 90);
    ui->rect(ui->ctx, 12, 20, 296, 212, bg);
    ui->rect_outline(ui->ctx, 12, 20, 296, 212, cyan);
    static const char* TITLE[] = { "SETUP", "SETTINGS", "CONTROLS", "VERSION AND SAVES" };
    ui->text(ui->ctx, 20, 26, TITLE[pet->menu - M_MAIN], cyan);
    char row[64], val[32];
    switch (pet->menu) {
    case M_MAIN:
        button(ui, 24, 44, 272, "Settings (display, sound)...", false);
        button(ui, 24, 66, 272, "Controls...", false);
        button(ui, 24, 88, 272, "Game version and saves...", false);
        button(ui, 24, 110, 272, "Check for updates (browser)", false);
        button(ui, 24, 132, 272, "Close", false);
        ui->text(ui->ctx, 20, 160, "Update check only opens the", muted);
        ui->text(ui->ctx, 20, 170, "GitHub releases page. Nothing", muted);
        ui->text(ui->ctx, 20, 180, "is sent or downloaded.", muted);
        break;
    case M_SET:
        for (int i = 0; i < SET_ROWS; ++i) {
            int y = 40 + i * 20;
            ui->text(ui->ctx, 20, y + 4, SET_LABEL[i], ui_rgb(220, 240, 255));
            set_value(pet->cfg, i, val, sizeof val);
            button(ui, 168, y, 18, "-", false);
            ui->rect(ui->ctx, 188, y, 80, 16, ui_rgb(10, 24, 48));
            ui->text(ui->ctx, 188 + (80 - 8 * (int) strlen(val)) / 2, y + 4, val, cyan);
            button(ui, 270, y, 18, "+", false);
        }
        button(ui, 24, 204, 80, "Back", false);
        ui->text(ui->ctx, 112, 208, "Saved automatically", muted);
        break;
    case M_CTL: {
        button(ui, 24, 40, 96, "Keyboard", !pet->ctl_pad);
        button(ui, 124, 40, 96, "Gamepad", pet->ctl_pad);
        button(ui, 224, 40, 72, "Defaults", false);
        for (int i = 0; i < ctl_count(pet); ++i) {
            int x, y;
            ctl_row_rect(i, &x, &y);
            bool wait = pet->cap_kind && pet->cap_idx == i;
            const char* v = wait ? "..." : pet->ctl_pad ? pad_name(pet->cfg->pad[i]) : SDL_GetScancodeName(pet->cfg->key[i]);
            snprintf(row, sizeof row, "%-7.7s%.8s", PC_IN_LABEL[i], v);
            ui->rect(ui->ctx, x, y, 132, 16, wait ? ui_rgb(90, 70, 10) : ui_rgb(18, 42, 82));
            ui->rect_outline(ui->ctx, x, y, 132, 16, ui_rgb(40, 120, 190));
            ui->text(ui->ctx, x + 4, y + 4, row, ui_rgb(220, 240, 255));
        }
        if (pet->ctl_pad) ui->text(ui->ctx, 164, 62 + 4 * 18 + 4, "FF: right trigger", muted);
        ui->text(ui->ctx, 20, 176, pet->cap_kind ? "Press the new input (Esc cancels)" : "Click an input, then press the key", muted);
        button(ui, 24, 204, 80, "Back", false);
        break;
    }
    case M_VER:
        ui->text(ui->ctx, 20, 42, "Version (applies next start):", muted);
        for (int v = 0; v < ROMSETUP_VERSIONS; ++v) {
            snprintf(row, sizeof row, "%s", ROMSETUP_VERSION[v].name);
            button(ui, 24 + v * 138, 54, 134, row, pet->cfg->version == v);
        }
        {
            bool ready = romsetup_cached(pet->save_dir, pet->cfg->version);
            ui->text(ui->ctx, 20, 76, ready ? "Patched ROM ready." : "No ROM yet: you will be asked for", ready ? muted : warn);
            if (!ready) ui->text(ui->ctx, 20, 86, "your clean ROM at the next start.", warn);
        }
        ui->text(ui->ctx, 20, 104, "Saves", cyan);
        for (int v = 0; v < ROMSETUP_VERSIONS; ++v) {
            char l1[64], l2[64];
            save_line(pet, v, l1, sizeof l1, l2, sizeof l2);
            ui->text(ui->ctx, 20, 118 + v * 30, l1, v == pet->running_version ? ui_rgb(220, 240, 255) : muted);
            if (l2[0]) ui->text(ui->ctx, 20, 128 + v * 30, l2, muted);
        }
        button(ui, 24, 204, 80, "Back", false);
        button(ui, 112, 204, 120, "Open saves folder", false);
        break;
    }
    if (pet->menu_msg[0]) ui->text(ui->ctx, 20, 190, pet->menu_msg, warn);
}

/* ---- click ---- */
bool pet_setup_click(Pet* pet, int x, int y, const char** msg) {
    *msg = NULL;
    PcConfig* c = pet->cfg;
    pet->menu_msg[0] = 0;
    switch (pet->menu) {
    case M_MAIN:
        if (in_rect(x, y, 24, 44, 272, 16)) pet->menu = M_SET;
        else if (in_rect(x, y, 24, 66, 272, 16)) pet->menu = M_CTL, pet->cap_kind = 0;
        else if (in_rect(x, y, 24, 88, 272, 16)) { pet->menu = M_VER; pet_overview_scan(pet); }
        else if (in_rect(x, y, 24, 110, 272, 16)) {
            snprintf(pet->menu_msg, sizeof pet->menu_msg, SDL_OpenURL(RELEASES_URL) ? "Opened the releases page." : "Could not open the browser.");
        } else if (in_rect(x, y, 24, 132, 272, 16)) pet->menu = 0;
        break;
    case M_SET:
        if (in_rect(x, y, 24, 204, 80, 16)) { pet->menu = M_MAIN; break; }
        for (int i = 0; i < SET_ROWS; ++i) {
            int ry = 40 + i * 20;
            if (!in_rect(x, y, 168, ry, 120, 16)) continue;
            int dir = x < 228 ? -1 : 1;
            if (x >= 188 && x < 270) dir = 1;  /* click on the value: next */
            set_step(c, i, dir);
            pet->cfg_dirty = true;
        }
        break;
    case M_CTL:
        if (in_rect(x, y, 24, 204, 80, 16)) { pet->cap_kind = 0; pet->menu = M_MAIN; break; }
        if (in_rect(x, y, 24, 40, 96, 16)) { pet->ctl_pad = 0; pet->cap_kind = 0; break; }
        if (in_rect(x, y, 124, 40, 96, 16)) { pet->ctl_pad = 1; pet->cap_kind = 0; break; }
        if (in_rect(x, y, 224, 40, 72, 16)) {
            if (pet->ctl_pad) pc_config_defaults_pad(c);
            else pc_config_defaults_keys(c);
            pet->cfg_dirty = true;
            pet->cap_kind = 0;
            snprintf(pet->menu_msg, sizeof pet->menu_msg, "Defaults restored.");
            break;
        }
        for (int i = 0; i < ctl_count(pet); ++i) {
            int rx, ry;
            ctl_row_rect(i, &rx, &ry);
            if (in_rect(x, y, rx, ry, 132, 16)) {
                pet->cap_kind = pet->ctl_pad ? 2 : 1;
                pet->cap_idx = i;
            }
        }
        break;
    case M_VER:
        if (in_rect(x, y, 24, 204, 80, 16)) { pet->menu = M_MAIN; break; }
        if (in_rect(x, y, 112, 204, 120, 16)) {
            snprintf(pet->menu_msg, sizeof pet->menu_msg, savemgr_open_folder(pet->save_dir) ? "Opened the saves folder." : "Could not open the folder.");
            break;
        }
        for (int v = 0; v < ROMSETUP_VERSIONS; ++v) {
            if (in_rect(x, y, 24 + v * 138, 54, 134, 16)) {
                c->version = v;
                pet->cfg_dirty = true;
                snprintf(pet->menu_msg, sizeof pet->menu_msg, v == pet->running_version ? "Already running this version." : "Restart the game to switch.");
            }
        }
        break;
    }
    *msg = pet->menu_msg[0] ? pet->menu_msg : NULL;
    return true;
}
