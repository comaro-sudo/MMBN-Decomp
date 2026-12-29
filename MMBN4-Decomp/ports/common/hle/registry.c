/* The HLE hook table: every area's rows, in this order. A new batch adds its
 * area file in this folder (CMake globs this folder) and one line to HLE_AREAS. */
#include "hle_util.h"

#define HLE_AREAS(X) \
    X(rng_flags) \
    X(camera_col) \
    X(misc) \
    X(physics) \
    X(mem_bcd) \
    X(sprites) \
    X(objects) \
    X(camera_bg) \
    X(battle_panels) \
    X(save_lz77) \
    X(navi_stats) \
    X(map_script) \
    X(ngplus) \
    X(status_effects) \
    X(custom_screen) \
    X(npc_vm) \
    X(cutscene) \
    X(sprite_loader) \
    X(actor_status) \
    X(soul_rules) \
    X(soul_battle) \
    X(enemy_ai) \
    X(battle_mood) \
    X(scene_flow) \
    X(tile_anim)

#define DECLARE(key) \
    extern const HleDef hle_defs_##key[]; \
    extern const int hle_n_##key; \
    void hle_fuzz_##key(Emu* emu, const char* n, EmuCpu* c, uint32_t sl);
HLE_AREAS(DECLARE)

#define ENTRY(key) { #key ".c", hle_defs_##key, &hle_n_##key, hle_fuzz_##key },
const HleArea hle_areas[] = { HLE_AREAS(ENTRY) };
const int hle_n_areas = (int) (sizeof hle_areas / sizeof hle_areas[0]);
