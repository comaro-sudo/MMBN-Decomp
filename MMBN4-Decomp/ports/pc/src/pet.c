#include "pet.h"

#include <stdio.h>
#include <string.h>

#include "ui_draw_sdl3.h"

#define MENU_ROWS 8

static bool in_rect(int x, int y, int rx, int ry, int rw, int rh) {
    return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}

static void menu_button_tight(const UiDraw* ui, int x, int y, int w, const char* label) {
    ui->rect(ui->ctx, x, y, w, 16, ui_rgb(18, 42, 82));
    ui->rect_outline(ui->ctx, x, y, w, 16, ui_rgb(40, 120, 190));
    ui->text(ui->ctx, x + (w - 8 * (int) strlen(label)) / 2, y + 4, label, ui_rgb(220, 240, 255));
}

static void menu_button(const UiDraw* ui, int x, int y, int w, const char* label, bool enabled) {
    UiColor fill = ui_rgb(18, 42, 82), line = ui_rgb(40, 120, 190);
    ui->rect(ui->ctx, x, y, w, 16, fill);
    ui->rect_outline(ui->ctx, x, y, w, 16, line);
    ui->text(ui->ctx, x + 6, y + 4, label, enabled ? ui_rgb(220, 240, 255) : ui_rgb(110, 130, 150));
}

void pet_menu_toggle(Pet* pet) {
    pet->menu = pet->menu ? 0 : 1;
    pet->menu_page = 0;
}

static void menu_load(Pet* pet) {
    pet->backup_n = savemgr_list_backups(pet->save_dir, pet->backups, SAVEMGR_MAX_BACKUPS);
    pet->menu_page = 0;
}

void pet_menu_open(Pet* pet, int which) {
    pet->menu = which;
    if (which == 2) menu_load(pet);
    if (which >= 3) {
        pet_setup_open(pet);
        pet->menu = which;
    }
}

void pet_menu_draw(Pet* pet, const UiDraw* ui) {
    /* The Setup and Saves buttons live in the header band, always visible. */
    menu_button_tight(ui, 230, 0, 42, "Setup");
    menu_button_tight(ui, 274, 0, 44, "Saves");
    if (!pet->menu) return;
    if (pet->menu >= 3) {
        pet_setup_draw(pet, ui);
        return;
    }
    UiColor bg = ui_rgb(6, 14, 30), cyan = ui_rgb(0, 210, 255), muted = ui_rgb(130, 160, 190);
    ui->rect(ui->ctx, 12, 20, 296, 212, bg);
    ui->rect_outline(ui->ctx, 12, 20, 296, 212, cyan);
    ui->text(ui->ctx, 20, 26, "SAVES", cyan);
    if (pet->menu == 1) {
        menu_button(ui, 24, 44, 272, "Back up now", true);
        menu_button(ui, 24, 66, 272, "Restore a backup...", true);
        menu_button(ui, 24, 88, 272, "Open saves folder", true);
        menu_button(ui, 24, 110, 272, "Close", true);
        ui->text(ui->ctx, 20, 138, "Backups: last 10 per game, in the", muted);
        ui->text(ui->ctx, 20, 148, "saves folder. A restore is applied", muted);
        ui->text(ui->ctx, 20, 158, "when the game next starts.", muted);
        if (pet->menu_msg[0]) ui->text(ui->ctx, 20, 200, pet->menu_msg, ui_rgb(255, 220, 90));
        return;
    }
    char row[64];
    int pages = (pet->backup_n + MENU_ROWS - 1) / MENU_ROWS;
    if (pet->backup_n == 0) ui->text(ui->ctx, 20, 46, "No backups yet.", muted);
    for (int i = 0; i < MENU_ROWS; ++i) {
        int k = pet->menu_page * MENU_ROWS + i;
        if (k >= pet->backup_n) break;
        const SaveBackup* b = &pet->backups[k];
        const char* n = b->name;  /* CODE_YYYYMMDD-HHMMSS.sav */
        if (b->valid)
            snprintf(row, sizeof row, "%.4s %.4s-%.2s-%.2s %.2s:%.2s %uh %dS", n, n + 5, n + 9, n + 11, n + 14, n + 16,
                     b->info.frames / 60 / 3600, b->info.souls);
        else
            snprintf(row, sizeof row, "%.4s %.4s-%.2s-%.2s (invalid)", n, n + 5, n + 9, n + 11);
        menu_button(ui, 24, 40 + i * 18, 272, row, b->valid);
    }
    menu_button(ui, 24, 188, 80, "Back", true);
    if (pages > 1) menu_button(ui, 112, 188, 80, "Next page", true);
    if (pet->menu_msg[0]) ui->text(ui->ctx, 20, 210, pet->menu_msg, ui_rgb(255, 220, 90));
}

bool pet_menu_click(Pet* pet, int x, int y, const char** msg) {
    *msg = NULL;
    if (!pet->menu) {
        if (in_rect(x, y, 274, 0, 44, 16)) {
            pet->menu = 1;
            pet->menu_msg[0] = 0;
            return true;
        }
        if (in_rect(x, y, 230, 0, 42, 16)) {
            pet_setup_open(pet);
            return true;
        }
        return false;
    }
    if (pet->menu >= 3) return pet_setup_click(pet, x, y, msg);
    if (pet->menu == 1) {
        if (in_rect(x, y, 24, 44, 272, 16)) {
            int n = savemgr_backup_all(pet->save_dir, SAVEMGR_KEEP, false);
            snprintf(pet->menu_msg, sizeof pet->menu_msg, n ? "Backed up %d save(s)." : "No save to back up yet.", n);
        } else if (in_rect(x, y, 24, 66, 272, 16)) {
            menu_load(pet);
            pet->menu = 2;
            pet->menu_msg[0] = 0;
        } else if (in_rect(x, y, 24, 88, 272, 16)) {
            snprintf(pet->menu_msg, sizeof pet->menu_msg, savemgr_open_folder(pet->save_dir) ? "Opened the saves folder." : "Could not open the folder.");
        } else if (in_rect(x, y, 24, 110, 272, 16)) {
            pet->menu = 0;
        }
        *msg = pet->menu_msg[0] ? pet->menu_msg : NULL;
        return true;
    }
    /* restore list */
    if (in_rect(x, y, 24, 188, 80, 16)) {
        pet->menu = 1;
        pet->menu_msg[0] = 0;
    } else if (in_rect(x, y, 112, 188, 80, 16) && pet->backup_n > MENU_ROWS) {
        int pages = (pet->backup_n + MENU_ROWS - 1) / MENU_ROWS;
        pet->menu_page = (pet->menu_page + 1) % pages;
    } else {
        for (int i = 0; i < MENU_ROWS; ++i) {
            int k = pet->menu_page * MENU_ROWS + i;
            if (k < pet->backup_n && in_rect(x, y, 24, 40 + i * 18, 272, 16)) {
                char err[128];
                if (!pet->backups[k].valid)
                    snprintf(pet->menu_msg, sizeof pet->menu_msg, "That backup is damaged.");
                else if (savemgr_request_restore(pet->save_dir, pet->backups[k].name, err, sizeof err))
                    snprintf(pet->menu_msg, sizeof pet->menu_msg, "Restore set: close and reopen the game.");
                else
                    snprintf(pet->menu_msg, sizeof pet->menu_msg, "%.100s", err);
                *msg = pet->menu_msg;
            }
        }
    }
    return true;
}

bool pet_create(Pet* pet) {
    pet_ui_init(&pet->ui);
    if (!SDL_CreateWindowAndRenderer("MMBN4 - PET", PET_QVGA_W * 2, PET_QVGA_H * 2, SDL_WINDOW_RESIZABLE,
                                     &pet->window, &pet->renderer)) {
        return false;
    }
    SDL_SetRenderLogicalPresentation(pet->renderer, PET_QVGA_W, PET_QVGA_H, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    pet->visible = true;
    return true;
}

void pet_destroy(Pet* pet) {
    if (pet->renderer) SDL_DestroyRenderer(pet->renderer);
    if (pet->window) SDL_DestroyWindow(pet->window);
    pet->renderer = NULL;
    pet->window = NULL;
}

void pet_toggle(Pet* pet) {
    pet->visible = !pet->visible;
    if (pet->visible) SDL_ShowWindow(pet->window);
    else SDL_HideWindow(pet->window);
}

void pet_draw(Pet* pet, const PetModel* model) {
    if (!pet->visible) return;
    pet_render(pet, model);
    SDL_RenderPresent(pet->renderer);
}

void pet_render(Pet* pet, const PetModel* model) {
    UiDraw ui = ui_draw_sdl3(pet->renderer);
    pet_ui_draw(&ui, model, &pet->ui, PET_LAYOUT_QVGA);
    pet_menu_draw(pet, &ui);
}

const char* pet_click(Pet* pet, const PetModel* model, float win_x, float win_y,
                      Emu* emu, const GameInfo* game) {
    if (!pet->renderer) return NULL;
    float lx = 0, ly = 0;
    SDL_RenderCoordinatesFromWindow(pet->renderer, win_x, win_y, &lx, &ly);
    {
        const char* m = NULL;
        if (pet_menu_click(pet, (int) lx, (int) ly, &m)) return m;
        if (pet->menu) return NULL;
    }
    return pet_ui_click(&pet->ui, model, PET_LAYOUT_QVGA, (int) lx, (int) ly, emu, game);
}
