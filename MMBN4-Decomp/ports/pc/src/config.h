/* PC-6 configuration file (mmbn4.ini): controls, display, audio, pacing, window state, game version. */
#ifndef MMBN4_PC_CONFIG_H
#define MMBN4_PC_CONFIG_H

#include <SDL3/SDL.h>
#include <stdbool.h>

/* Order of the GBA inputs in PcConfig.key[] and PcConfig.pad[]. FF has no gamepad button
 * (it is the right trigger). */
enum {
    PC_IN_A, PC_IN_B, PC_IN_SELECT, PC_IN_START, PC_IN_RIGHT, PC_IN_LEFT, PC_IN_UP, PC_IN_DOWN,
    PC_IN_R, PC_IN_L, PC_IN_FF,
    PC_IN_COUNT,
    PC_PAD_COUNT = PC_IN_FF
};

extern const char* const PC_IN_NAME[PC_IN_COUNT];   /* ini suffix: "a", "b", ... */
extern const char* const PC_IN_LABEL[PC_IN_COUNT];  /* UI label: "A", "Select", ... */

typedef struct {
    SDL_Scancode key[PC_IN_COUNT];
    SDL_GamepadButton pad[PC_PAD_COUNT];
    bool off_tv;
    int version;           /* 0 Red Sun, 1 Blue Moon: which patched ROM starts */
    char clean_rom[2][1024]; /* remembered path of the clean ROM each cached ROM was built from ("" = unknown) */
    int scale;             /* 0 = largest that fits, else 1..8 */
    bool smooth;           /* linear filter instead of nearest */
    bool integer_scale;    /* keep integer scaling when the window is resized */
    bool lcd;              /* GBA LCD colour correction */
    int volume;            /* 0..100 */
    int pacing;            /* 0 audio-synced, 1 strict timer */
    int ff_speed;          /* 2, 4 or 8 */
    bool remember_window;  /* restore the window state saved at exit */
    int win_x, win_y, win_w, win_h;  /* game window; valid when win_w > 0 */
    bool win_fs;
    int pet_x, pet_y, pet_w, pet_h;  /* PET window */
} PcConfig;

void pc_config_defaults(PcConfig* cfg);
void pc_config_defaults_keys(PcConfig* cfg);
void pc_config_defaults_pad(PcConfig* cfg);
/* Loads cfg from path (creating a default file if missing). */
void pc_config_load(PcConfig* cfg, const char* path);
bool pc_config_save(const PcConfig* cfg, const char* path);

#endif
