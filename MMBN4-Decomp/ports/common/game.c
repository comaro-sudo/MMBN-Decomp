#include "game.h"

#include <string.h>

/* Verified EWRAM layout shared by both Red Sun (USA, B4WE) and Blue Moon
 * (USA, B4BE). Active save block is at ram_save_base + u8(ram_save_shift). */
static const GameInfo GAMES[] = {
    {
        GAME_BN4_RS_US,
        "Mega Man Battle Network 4: Red Sun (USA)",
        "BN4 Red Sun",
        0x02001790, /* ram_rng */
        0x0203BEC0, /* ram_battle_navi */
        0x02001550, /* ram_save_shift */
        0x02002130, /* ram_save_base */
        0x0004,     /* off_map_group */
        0x0005,     /* off_map_id */
        0x0020,     /* off_cur_hp */
        0x0022,     /* off_max_hp */
        0x0074,     /* off_zenny */
        0x0078,     /* off_bugfrags */
        0x0091,     /* off_playthrough (0x84 + 0x0D) */
        0x0118,     /* off_flags */
        0x04FC,     /* off_folder1 */
        0x080197EC, /* rom_chip_table */
        389,        /* rom_chip_count (ROM table ends after id 388; checked in RS US) */
        0x086E8770, /* rom_map_names (BN4_MAP_NAMES, 244 entries) */
        0x0802DEF4, /* rom_map_base_rw */
        0x0802DF00, /* rom_map_base_cw */
    },
    {
        GAME_BN4_BM_US,
        "Mega Man Battle Network 4: Blue Moon (USA)",
        "BN4 Blue Moon",
        0x02001790, /* ram_rng */
        0x0203BEC0, /* ram_battle_navi */
        0x02001550, /* ram_save_shift */
        0x02002130, /* ram_save_base */
        0x0004,     /* off_map_group */
        0x0005,     /* off_map_id */
        0x0020,     /* off_cur_hp */
        0x0022,     /* off_max_hp */
        0x0074,     /* off_zenny */
        0x0078,     /* off_bugfrags */
        0x0091,     /* off_playthrough (0x84 + 0x0D) */
        0x0118,     /* off_flags */
        0x04FC,     /* off_folder1 */
        0x080197EC, /* rom_chip_table */
        389,        /* rom_chip_count (ROM table ends after id 388; checked in RS US) */
        0x086E8264, /* rom_map_names */
        0x0802DEF8, /* rom_map_base_rw */
        0x0802DF04, /* rom_map_base_cw */
    },
};

static const GameInfo UNKNOWN = { GAME_UNKNOWN, "Unknown game", "Unknown", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

const GameInfo* game_identify(const char* code) {
    const char* c = strrchr(code, '-');
    c = c ? c + 1 : code;
    if (strncmp(c, "B4WE", 4) == 0) return &GAMES[0];
    if (strncmp(c, "B4BE", 4) == 0) return &GAMES[1];
    return &UNKNOWN;
}

const char* game_map_name(uint8_t group, uint8_t id) {
    (void) id;
    return (group >= 0x80) ? "Cyberworld Area" : "Real World Area";
}
