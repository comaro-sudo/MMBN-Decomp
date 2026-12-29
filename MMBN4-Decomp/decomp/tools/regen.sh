#!/usr/bin/env bash
# Rebuild the shared asm/ tree from the ROMs: disassemble the segments for RS and BM,
# merge the BM view, run every in-place emitter until nothing changes, then check that
# both ROMs still build byte-identical.
#
#   tools/regen.sh [--no-emit] [seg ...]     (from decomp/, in WSL)
#
# Default segments: all except the hand-maintained ones, intr_table (carved by hand) and
# code_10 (the matching C in src/*.c is wired in by hand as .include "c/*.s"). Name them
# explicitly to regenerate them anyway (you then redo those hand edits).
#
# Proven 2026-11-27 on a scratch copy: from the ROMs alone, both builds are byte-identical
# and segments match the committed asm except for name comments (disasm.py applies
# names.txt at every call and label).
# Claude, 2026-11-27.
set -euo pipefail
cd "$(dirname "$0")/.."
PY=${PY:-~/.venvs/mmbn4-decomp/bin/python}

# Generic emitters (and coverage) also exist as mmbn-emit subcommands (tools/rust, `cargo build
# --release`): byte-identical to the Python tools and faster (docs/tests/rust-port-r2.md). regen.sh
# uses the Rust binary for the names in RS_EMITTERS when it is built; MMBN_PY_TOOLS=1 forces the
# Python reference tools, and a missing binary falls back to Python.
EMIT_RS=${EMIT_RS:-tools/rust/target/release/mmbn-emit}
RS_EMITTERS=" emit_spawn_lists emit_cutscenes emit_map_scripts emit_cutscene_scripts emit_ptr_tables emit_npc_scripts emit_desc_tables emit_versioned_npcs emit_script_gaps emit_assets "
run_emit() {  # run_emit <tool>
    if [ -z "${MMBN_PY_TOOLS:-}" ] && [ -x "$EMIT_RS" ] && [[ "$RS_EMITTERS" == *" $1 "* ]]; then
        "$EMIT_RS" "$1"
    else
        $PY "tools/$1.py"
    fi
}

EMIT=1
SEGS=()
for a in "$@"; do
    case "$a" in
        --no-emit) EMIT=0 ;;
        *) SEGS+=("$a") ;;
    esac
done
if [ ${#SEGS[@]} -eq 0 ]; then
    SEGS=(crt0 code_00 code_01 code_02 code_03 code_04 code_04b code_04c code_04d
          code_05 code_06 code_07 code_08 code_09)
fi

# R-1 (2026-12-13): disasm.py and merge_bm.py are ported to Rust (tools/rust/mmbn-regen),
# byte-identical output and several times faster (docs/tests/rust-port-r1.md). It is the
# default; MMBN_PY_TOOLS=1 runs the Python tools instead (the reference), and so does a
# missing binary when cargo is not installed.
RG=${MMBN_REGEN:-tools/rust/target/release/mmbn-regen}
USE_RS=0
if [ "${MMBN_PY_TOOLS:-0}" != 1 ]; then
    if [ ! -x "$RG" ] && command -v cargo >/dev/null 2>&1; then
        (cd tools/rust && cargo build --release -p mmbn-regen >&2)
    fi
    [ -x "$RG" ] && USE_RS=1
fi

# Pass 1 (fast, unverified) makes the segments raw and consistent: disasm.py's verify
# loop builds the full ROM, which fails while other segments still hold emitted labels
# and macros. Pass 2 then verifies each segment (its loop rewrites non-canonical
# encodings as .hword). FAST=1 skips pass 2 (output builds, but doesn't match).
if [ $USE_RS -eq 1 ]; then
    echo "== disasm (fast, mmbn-regen)"
    PY="$PY" "$RG" disasm --no-verify "${SEGS[@]}" >/dev/null
    if [ "${FAST:-0}" != 1 ]; then
        echo "== disasm (verified, mmbn-regen)"
        PY="$PY" "$RG" disasm "${SEGS[@]}" >/dev/null
    fi
    PY="$PY" "$RG" merge "${SEGS[@]}"
else
    for s in "${SEGS[@]}"; do
        echo "== disasm (fast) $s"
        $PY tools/disasm.py rs "$s" --no-verify >/dev/null
        $PY tools/disasm.py bm "$s" --no-verify >/dev/null
    done
    if [ "${FAST:-0}" != 1 ]; then
        for s in "${SEGS[@]}"; do
            echo "== disasm (verified) $s"
            $PY tools/disasm.py rs "$s" >/dev/null
            $PY tools/disasm.py bm "$s" >/dev/null
        done
    fi
    $PY tools/merge_bm.py "${SEGS[@]}"
fi

if [ $EMIT -eq 1 ]; then
    # Gemini's emitters seed from labels the others create, so run them until the tree
    # stops changing. emit_spawn_lists goes first: the cutscene emitters would otherwise
    # claim its lists.
    for pass in 1 2 3 4; do
        before=$(cat asm/*.s | md5sum)
        for t in emit_spawn_lists emit_cutscenes emit_map_scripts emit_cutscene_scripts \
                 emit_ptr_tables emit_npc_scripts emit_desc_tables emit_versioned_npcs; do
            echo "== pass $pass: $t"
            run_emit "$t"
        done
        [ "$(cat asm/*.s | md5sum)" = "$before" ] && break
    done
    # Claude's single-table emitters: each asserts its table is still incrom.
    for t in emit_enemy_held_chips emit_formations emit_chip_code_lists emit_event_spawns \
             emit_flag_props emit_u16_curves emit_spawn_records emit_font_widths emit_ncp_shapes \
             emit_field_layouts emit_u16_rows emit_sine_table emit_map_event_points \
             emit_prop_sprites emit_ncp_programs emit_hp_links emit_warps emit_encounters \
             emit_coll_masks emit_navi_wait emit_drop_picks emit_spawn_spots emit_fire_params emit_shop_rows \
             emit_folder_templates emit_follower_paths emit_roam_scripts emit_marker_paths emit_b7_03 emit_b7_05 emit_b7_02 emit_b7_04 emit_script_gaps emit_b7_06 emit_b7_01 emit_b7_07 emit_b7_08 emit_b7_10 emit_b7_09 emit_b7_11 emit_b7_12 emit_b8_01_tables emit_b8_05 emit_b8_01 emit_b8_02 emit_b8_03 emit_b8_04 emit_b8_10 emit_b8_11 emit_b8_06 emit_b8_07 emit_b8_08 emit_b8_09 emit_b8_12 emit_b9_01 emit_b9_03 emit_b9_02 emit_b10_02 emit_b10_03 emit_b10_05 emit_b10_06 emit_b10_01 emit_b10_04 emit_b11_01 emit_b11_02 emit_b11_03; do
        [ -f "tools/$t.py" ] || continue
        echo "== $t"
        run_emit "$t" || echo "   ($t: table not in its incrom form, skipped)"
    done
    echo "== emit_assets"
    run_emit emit_assets
fi

make -B compare VERSION=rs 2>&1 | tail -1
make -B compare VERSION=bm 2>&1 | tail -1
