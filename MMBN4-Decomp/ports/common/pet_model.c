#include "pet_model.h"

#include <string.h>

static bool read_event_flag(Emu* emu, uint32_t flags_base, uint32_t flag) {
    uint32_t byte_val = emu_read8(emu, flags_base + (flag >> 3));
    return (byte_val & (0x80u >> (flag & 7u))) != 0;
}

static void write_event_flag(Emu* emu, uint32_t flags_base, uint32_t flag, bool set) {
    uint32_t addr = flags_base + (flag >> 3);
    uint8_t mask = (uint8_t) (0x80u >> (flag & 7u));
    uint8_t v = (uint8_t) emu_read8(emu, addr);
    if (set) v |= mask;
    else v &= (uint8_t) ~mask;
    emu_write8(emu, addr, v);
}

/* The area name as the PET's PLACE box shows it, read from the ROM's BN4_MAP_NAMES archive.
 * Text encoding (BN4): 0x00 space, 0x01-0x0A digits, 0x0B-0x24 A-Z, 0x26-0x3F a-z, 0x51 apostrophe;
 * 0x5D is right-alignment padding; 0x63 or 0xE5 ends the name. Returns false if anything looks wrong. */
static bool read_map_name(Emu* emu, const GameInfo* g, uint8_t group, uint8_t id, char* out, size_t cap) {
    if (!g->rom_map_names || cap < 2) return false;
    uint32_t base;
    if (group < 0x80) {
        if (group >= 6) return false;
        base = g->rom_map_base_rw + group;
    } else {
        if (group - 0x80u >= 21u) return false;
        base = g->rom_map_base_cw + (group - 0x80u);
    }
    uint32_t idx = (uint32_t) emu_read8(emu, base) + id;
    if (idx == 0 || idx >= 244) return false;
    uint32_t p = g->rom_map_names + (uint32_t) emu_read16(emu, g->rom_map_names + idx * 2u);
    size_t n = 0;
    for (int guard = 0; guard < 32; ++guard) {
        uint8_t c = (uint8_t) emu_read8(emu, p++);
        char ch;
        if (c == 0x63 || c == 0xE5) break;
        if (c == 0x5D) continue;
        if (c == 0x00) ch = ' ';
        else if (c <= 0x0A) ch = (char) ('0' + c - 1);
        else if (c <= 0x24) ch = (char) ('A' + c - 0x0B);
        else if (c >= 0x26 && c <= 0x3F) ch = (char) ('a' + c - 0x26);
        else if (c == 0x51) ch = '\'';
        else return false;
        if (n + 1 >= cap) break;
        out[n++] = ch;
    }
    out[n] = '\0';
    return n > 0;
}

void pet_model_update(PetModel* m, Emu* emu, const GameInfo* game, const char* code, const PetStatus* st) {
    memset(m, 0, sizeof(*m));
    if (code) {
        strncpy(m->game_code, code, sizeof(m->game_code) - 1);
        m->game_code[sizeof(m->game_code) - 1] = '\0';
    }
    m->short_name = game ? game->short_name : "Unknown";
    m->crc32 = emu_crc32(emu);
    m->frame = emu_frame(emu);
    if (st) m->status = *st;

    if (!game || !game->ram_rng || !(emu_caps(emu) & EMU_CAP_MEMORY)) return;
    m->has_ram = true;
    m->rng = emu_read32(emu, game->ram_rng);
    m->battle_hp_p1 = (uint16_t) emu_read16(emu, game->ram_battle_navi + 0x30);
    m->battle_hp_p2 = (uint16_t) emu_read16(emu, game->ram_battle_navi + 0x40 + 0x30);

    if (!game->ram_save_base) return;
    uint32_t shift = emu_read32(emu, game->ram_save_shift) & 0x1FEu; /* u32 in RAM */
    uint32_t sb = game->ram_save_base + shift;

    uint16_t cur_hp = (uint16_t) emu_read16(emu, sb + game->off_cur_hp);
    uint16_t max_hp = (uint16_t) emu_read16(emu, sb + game->off_max_hp);
    if (max_hp >= 100 && max_hp <= 9999 && cur_hp <= max_hp) {
        m->save_valid = true;
        m->save_block = sb;
        m->cur_hp = cur_hp;
        m->max_hp = max_hp;
        m->zenny = emu_read32(emu, sb + game->off_zenny);
        m->bugfrags = emu_read32(emu, sb + game->off_bugfrags);
        m->map_group = (uint8_t) emu_read8(emu, sb + game->off_map_group);
        m->map_id = (uint8_t) emu_read8(emu, sb + game->off_map_id);
        m->map_name = read_map_name(emu, game, m->map_group, m->map_id, m->map_name_buf, sizeof(m->map_name_buf))
                          ? m->map_name_buf : game_map_name(m->map_group, m->map_id);
        m->playthrough = (uint8_t) ((emu_read8(emu, sb + game->off_playthrough) & 0xFFu) + 1u);

        uint32_t flags_base = sb + game->off_flags;
        uint16_t mask = 0;
        uint8_t count = 0;
        for (uint32_t i = 0; i < 12; ++i) {
            if (read_event_flag(emu, flags_base, 0x0017u + i)) {
                mask |= (uint16_t) (1u << i);
                ++count;
            }
        }
        m->souls_mask = mask;
        m->souls_count = count;

        uint8_t t = 0;
        if (read_event_flag(emu, flags_base, 0x0E58u)) t |= 1u;
        if (read_event_flag(emu, flags_base, 0x0E59u)) t |= 2u;
        m->tuner_mode = t;

        if (game->off_folder1) {
            uint32_t fbase = sb + game->off_folder1;
            for (int i = 0; i < PET_FOLDER_SIZE; ++i) {
                uint16_t w = (uint16_t) emu_read16(emu, fbase + (uint32_t) i * 2u);
                uint16_t cid = (uint16_t) (w & 0x1FFu);
                m->folder[i].chip_id = cid;
                m->folder[i].code    = (uint8_t) ((w >> 9) & 0x1Fu);
                if (game->rom_chip_table && cid > 0 && cid < game->rom_chip_count) {
                    uint32_t entry = game->rom_chip_table + (uint32_t) cid * 0x2Cu;
                    m->folder[i].element = (uint8_t) emu_read8(emu, entry + 0x04u);
                    m->folder[i].damage  = (uint16_t) emu_read16(emu, entry + 0x1Au);
                }
            }
        }
    }
}

bool pet_model_set_tuner(Emu* emu, const GameInfo* game, uint8_t mode) {
    if (!emu || !game || !game->ram_save_base || !(emu_caps(emu) & EMU_CAP_MEMORY)) return false;
    uint32_t shift = emu_read32(emu, game->ram_save_shift) & 0x1FEu; /* u32 in RAM */
    uint32_t flags_base = game->ram_save_base + shift + game->off_flags;
    write_event_flag(emu, flags_base, 0x0E58u, (mode & 1u) != 0);
    write_event_flag(emu, flags_base, 0x0E59u, (mode & 2u) != 0);
    return true;
}
