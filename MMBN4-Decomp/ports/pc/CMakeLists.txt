cmake_minimum_required(VERSION 3.20)
project(mmbn4_pc C)

# Built by ports/pc/build_pc.py, which passes:
#   MGBA_DIR    ext/mgba             (mGBA 0.10.5 source, MPL-2.0)
#   MGBA_BUILD  build/mgba-<arch>    (static libmgba, GBA core only)
#   SDL3_DIR    tools/sdl3/SDL3-x.y.z/cmake
set(MGBA_DIR "" CACHE PATH "mGBA source dir")
set(MGBA_BUILD "" CACHE PATH "libmgba build dir")

find_package(SDL3 REQUIRED CONFIG)

# The HLE hook harness and its areas (one file per area or batch, step 0 of
# plan/decomp/06-agent-batches.md): a new area file needs no edit here.
file(GLOB HLE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/../common/hle/*.c)

add_executable(mmbn4 WIN32
    ../common/bench.c
    ../common/emu_mgba.c
    ../common/game.c
    ${HLE_SOURCES}
    ../../decomp/src/modern/core_actor_status_rom.c
    ../../decomp/src/modern/core_battle_action_rom.c
    ../../decomp/src/modern/core_battle_coord_rom.c
    ../../decomp/src/modern/core_battle_coll_rom.c
    ../../decomp/src/modern/core_busting_rom.c
    ../../decomp/src/modern/core_battle_grid.c
    ../../decomp/src/modern/core_battle_hp_rom.c
    ../../decomp/src/modern/core_battle_queue_rom.c
    ../../decomp/src/modern/core_battle_state_rom.c
    ../../decomp/src/modern/core_chip_hist_rom.c
    ../../decomp/src/modern/core_bgscroll_rom.c
    ../../decomp/src/modern/core_camera_rom.c
    ../../decomp/src/modern/core_custom_pick_rom.c
    ../../decomp/src/modern/core_custom_screen_rom.c
    ../../decomp/src/modern/core_custom_unite_rom.c
    ../../decomp/src/modern/core_enemy_ai_rom.c
    ../../decomp/src/modern/core_cutscene_vm_rom.c
    ../../decomp/src/modern/core_camera_scroll_rom.c
    ../../decomp/src/modern/core_damage_rom.c
    ../../decomp/src/modern/core_input.c
    ../../decomp/src/modern/core_karma_record_rom.c
    ../../decomp/src/modern/core_karma_rom.c
    ../../decomp/src/modern/core_lz77.c
    ../../decomp/src/modern/core_map_script_vm_rom.c
    ../../decomp/src/modern/core_math_rom.c
    ../../decomp/src/modern/core_navi_pal_rom.c
    ../../decomp/src/modern/core_navi_stats_rom.c
    ../../decomp/src/modern/core_ngplus_rom.c
    ../../decomp/src/modern/core_npc_vm_rom.c
    ../../decomp/src/modern/core_number_trader_rom.c   # event flags for core_sram_save_rom
    ../../decomp/src/modern/core_obj_hud_rom.c
    ../../decomp/src/modern/core_oam_rom.c
    ../../decomp/src/modern/core_pa_rom.c
    ../../decomp/src/modern/core_object_list_rom.c
    ../../decomp/src/modern/core_panel_grid_rom.c
    ../../decomp/src/modern/core_panel_mut_rom.c
    ../../decomp/src/modern/core_panel_query_rom.c
    ../../decomp/src/modern/core_panel_rom.c
    ../../decomp/src/modern/core_physics_rom.c
    ../../decomp/src/modern/core_progress.c
    ../../decomp/src/modern/core_projection_col.c
    ../../decomp/src/modern/core_queues_rom.c
    ../../decomp/src/modern/core_soul_bonus_rom.c
    ../../decomp/src/modern/core_records_rom.c
    ../../decomp/src/modern/core_side_tick_rom.c
    ../../decomp/src/modern/core_soul_rules_rom.c
    ../../decomp/src/modern/core_sprite_cache_rom.c
    ../../decomp/src/modern/core_sprite_loader_rom.c
    ../../decomp/src/modern/core_sram_save_rom.c
    ../../decomp/src/modern/core_status_effects_rom.c
    ../../decomp/src/modern/core_timefreeze_rom.c
    ../../decomp/src/modern/core_effect_spawn_rom.c
    ../../decomp/src/modern/core_fill_rom.c
    ../../decomp/src/modern/core_kind2_spawn_rom.c
    ../../decomp/src/modern/core_npc_list_rom.c
    ../../decomp/src/modern/core_map_npc_spawn_rom.c
    ../../decomp/src/modern/core_tile_anim_calls_rom.c
    ../../decomp/src/modern/core_dialogue_open_rom.c
    ../../decomp/src/modern/core_turn_transition_rom.c
    ../../decomp/src/modern/core_form_rom.c
    ../../decomp/src/modern/core_anim_rom.c
    ../../decomp/src/modern/core_battle_fx_rom.c
    ../../decomp/src/modern/core_tilemap_rom.c
    ../../decomp/src/modern/core_tilemap_iwram_rom.c
    ../../decomp/src/modern/core_util_rom.c
    ../common/pet_model.c
    ../common/pet_ui.c
    ../common/stereo_depth.c
    ../../decomp/src/modern/core_scene_depth_rom.c
    src/config.c
    src/main.c
    src/pet.c
    src/launcher.c
    src/pet_setup.c
    src/romsetup.c
    src/savemgr.c
    src/ui_draw_sdl3.c
)

set_target_properties(mmbn4 PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)

target_include_directories(mmbn4 PRIVATE
    ../common
    ../../decomp/include
    ${MGBA_DIR}/include
    ${MGBA_BUILD}/include
)

# Must match how libmgba was built (see build_pc.py).
target_compile_definitions(mmbn4 PRIVATE
    BUILD_STATIC
    _CRT_SECURE_NO_WARNINGS
    NOMINMAX
    WIN32_LEAN_AND_MEAN
)
if(MSVC)
    # libmgba's generated flags.h (M_CORE_GBA, ...) is force-included so every
    # mGBA header sees the same configuration the library was compiled with.
    target_compile_options(mmbn4 PRIVATE /W3 /utf-8 "/FI${MGBA_BUILD}/include/mgba/flags.h")
    # WIN32 subsystem, but keep a normal main().
    target_link_options(mmbn4 PRIVATE /ENTRY:mainCRTStartup)
endif()

target_link_libraries(mmbn4 PRIVATE
    ${MGBA_BUILD}/Release/mgba.lib
    SDL3::SDL3
    ws2_32 shlwapi
)

# SDL3.dll next to the exe.
add_custom_command(TARGET mmbn4 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:SDL3::SDL3> $<TARGET_FILE_DIR:mmbn4>
)
