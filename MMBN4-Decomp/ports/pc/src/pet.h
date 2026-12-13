/* The PET window on PC: thin SDL3 wrapper around ports/common/pet_ui.c. */
#ifndef MMBN4_PET_H
#define MMBN4_PET_H

#include <SDL3/SDL.h>
#include <stdbool.h>

#include "pet_model.h"
#include "pet_ui.h"
#include "savemgr.h"

typedef struct {
    SDL_Window* window;
    SDL_Renderer* renderer;
    PetUiState ui;
    bool visible;
    /* E-1d: "Saves" menu drawn over the PET (F3 or the Saves button) */
    int menu;                 /* 0 closed, 1 main, 2 restore list */
    int menu_page;
    char save_dir[1024];      /* data dir with trailing slash; set by the app */
    SaveBackup backups[SAVEMGR_MAX_BACKUPS];
    int backup_n;
    char menu_msg[128];
} Pet;

/* Menu, usable in the PET window and in the off-TV single window. */
void pet_menu_toggle(Pet* pet);
/* Opens menu 1 (main) or 2 (restore list) directly (dev option --pet-menu). */
void pet_menu_open(Pet* pet, int which);
void pet_menu_draw(Pet* pet, const UiDraw* ui);
/* Click in PET logical coordinates; returns true if the menu consumed it (msg gets a status line or NULL). */
bool pet_menu_click(Pet* pet, int x, int y, const char** msg);

bool pet_create(Pet* pet);
void pet_destroy(Pet* pet);
void pet_toggle(Pet* pet);
/* Render + present (no-op while hidden). */
void pet_draw(Pet* pet, const PetModel* model);
/* Render only, without presenting (for reading pixels back). */
void pet_render(Pet* pet, const PetModel* model);
/* Handle a mouse click in window coordinates; returns action message or NULL. */
const char* pet_click(Pet* pet, const PetModel* model, float win_x, float win_y,
                      Emu* emu, const GameInfo* game);

#endif
