#include "config.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char* const PC_IN_NAME[PC_IN_COUNT] = { "a", "b", "select", "start", "right", "left", "up", "down", "r", "l", "ff" };
const char* const PC_IN_LABEL[PC_IN_COUNT] = { "A", "B", "Select", "Start", "Right", "Left", "Up", "Down", "R", "L", "FF" };

void pc_config_defaults_keys(PcConfig* cfg) {
    static const SDL_Scancode D[PC_IN_COUNT] = {
        SDL_SCANCODE_X, SDL_SCANCODE_Z, SDL_SCANCODE_BACKSPACE, SDL_SCANCODE_RETURN, SDL_SCANCODE_RIGHT,
        SDL_SCANCODE_LEFT, SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_S, SDL_SCANCODE_A, SDL_SCANCODE_TAB,
    };
    for (int i = 0; i < PC_IN_COUNT; ++i) cfg->key[i] = D[i];
}

void pc_config_defaults_pad(PcConfig* cfg) {
    /* Positional Nintendo layout: east = A, south = B. */
    static const SDL_GamepadButton D[PC_PAD_COUNT] = {
        SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_BACK, SDL_GAMEPAD_BUTTON_START,
        SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_UP,
        SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,
    };
    for (int i = 0; i < PC_PAD_COUNT; ++i) cfg->pad[i] = D[i];
}

void pc_config_defaults(PcConfig* cfg) {
    memset(cfg, 0, sizeof *cfg);
    pc_config_defaults_keys(cfg);
    pc_config_defaults_pad(cfg);
    cfg->integer_scale = true;
    cfg->volume = 100;
    cfg->ff_speed = 4;
    cfg->remember_window = true;
}

static void trim(char* s) {
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\r' || s[n - 1] == '\n' || s[n - 1] == ' ' || s[n - 1] == '\t')) {
        s[--n] = '\0';
    }
}

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

void pc_config_load(PcConfig* cfg, const char* path) {
    pc_config_defaults(cfg);
    FILE* f = fopen(path, "r");
    if (!f) {
        pc_config_save(cfg, path);
        return;
    }
    char line[1200];
    while (fgets(line, sizeof line, f)) {
        trim(line);
        if (line[0] == '\0' || line[0] == '#' || line[0] == ';') continue;
        char* eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        const char* k = line;
        const char* v = eq + 1;
        int n = atoi(v);
        bool done = false;
        for (int i = 0; i < PC_IN_COUNT && !done; ++i) {
            char name[24];
            snprintf(name, sizeof name, "key_%s", PC_IN_NAME[i]);
            if (!strcmp(k, name)) {
                SDL_Scancode sc = SDL_GetScancodeFromName(v);
                if (sc != SDL_SCANCODE_UNKNOWN) cfg->key[i] = sc;
                done = true;
            }
            if (i < PC_PAD_COUNT && !done) {
                snprintf(name, sizeof name, "pad_%s", PC_IN_NAME[i]);
                if (!strcmp(k, name)) {
                    SDL_GamepadButton b = SDL_GetGamepadButtonFromString(v);
                    if (b != SDL_GAMEPAD_BUTTON_INVALID) cfg->pad[i] = b;
                    done = true;
                }
            }
        }
        if (done) continue;
        if (!strcmp(k, "clean_rs") || !strcmp(k, "clean_bm")) {
            snprintf(cfg->clean_rom[k[6] == 'b'], sizeof cfg->clean_rom[0], "%s", v);
            continue;
        }
        if      (!strcmp(k, "off_tv"))          cfg->off_tv = n != 0;
        else if (!strcmp(k, "version"))         cfg->version = clampi(n, 0, 1);
        else if (!strcmp(k, "scale"))           cfg->scale = clampi(n, 0, 8);
        else if (!strcmp(k, "smooth"))          cfg->smooth = n != 0;
        else if (!strcmp(k, "integer_scale"))   cfg->integer_scale = n != 0;
        else if (!strcmp(k, "lcd"))             cfg->lcd = n != 0;
        else if (!strcmp(k, "volume"))          cfg->volume = clampi(n, 0, 100);
        else if (!strcmp(k, "pacing"))          cfg->pacing = clampi(n, 0, 1);
        else if (!strcmp(k, "ff_speed"))        cfg->ff_speed = (n == 2 || n == 8) ? n : 4;
        else if (!strcmp(k, "remember_window")) cfg->remember_window = n != 0;
        else if (!strcmp(k, "win_x"))           cfg->win_x = n;
        else if (!strcmp(k, "win_y"))           cfg->win_y = n;
        else if (!strcmp(k, "win_w"))           cfg->win_w = clampi(n, 0, 16384);
        else if (!strcmp(k, "win_h"))           cfg->win_h = clampi(n, 0, 16384);
        else if (!strcmp(k, "win_fs"))          cfg->win_fs = n != 0;
        else if (!strcmp(k, "pet_x"))           cfg->pet_x = n;
        else if (!strcmp(k, "pet_y"))           cfg->pet_y = n;
        else if (!strcmp(k, "pet_w"))           cfg->pet_w = clampi(n, 0, 16384);
        else if (!strcmp(k, "pet_h"))           cfg->pet_h = clampi(n, 0, 16384);
    }
    fclose(f);
}

bool pc_config_save(const PcConfig* cfg, const char* path) {
    char tmp[1100];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE* f = fopen(tmp, "w");
    if (!f) return false;
    fprintf(f, "# MMBN4 Violet Eclipse - PC configuration (also editable in the app: PET > Setup)\n");
    fprintf(f, "# Keys are SDL scancode names (X, Z, Return, Space, Tab, ...); pad_ are SDL gamepad button names.\n");
    fprintf(f, "version=%d\n", cfg->version);
    if (cfg->clean_rom[0][0]) fprintf(f, "clean_rs=%s\n", cfg->clean_rom[0]);
    if (cfg->clean_rom[1][0]) fprintf(f, "clean_bm=%s\n", cfg->clean_rom[1]);
    for (int i = 0; i < PC_IN_COUNT; ++i) fprintf(f, "key_%s=%s\n", PC_IN_NAME[i], SDL_GetScancodeName(cfg->key[i]));
    for (int i = 0; i < PC_PAD_COUNT; ++i) fprintf(f, "pad_%s=%s\n", PC_IN_NAME[i], SDL_GetGamepadStringForButton(cfg->pad[i]));
    fprintf(f, "off_tv=%d\n", cfg->off_tv ? 1 : 0);
    fprintf(f, "scale=%d\n", cfg->scale);
    fprintf(f, "smooth=%d\n", cfg->smooth ? 1 : 0);
    fprintf(f, "integer_scale=%d\n", cfg->integer_scale ? 1 : 0);
    fprintf(f, "lcd=%d\n", cfg->lcd ? 1 : 0);
    fprintf(f, "volume=%d\n", cfg->volume);
    fprintf(f, "pacing=%d\n", cfg->pacing);
    fprintf(f, "ff_speed=%d\n", cfg->ff_speed);
    fprintf(f, "remember_window=%d\n", cfg->remember_window ? 1 : 0);
    fprintf(f, "win_x=%d\nwin_y=%d\nwin_w=%d\nwin_h=%d\nwin_fs=%d\n", cfg->win_x, cfg->win_y, cfg->win_w, cfg->win_h, cfg->win_fs ? 1 : 0);
    fprintf(f, "pet_x=%d\npet_y=%d\npet_w=%d\npet_h=%d\n", cfg->pet_x, cfg->pet_y, cfg->pet_w, cfg->pet_h);
    if (fclose(f) != 0) return false;
    return SDL_RenamePath(tmp, path);
}
