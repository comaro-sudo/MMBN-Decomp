# Tasks for parallel Claude agents, batch 8: decode the remaining fragments (main Claude session, 2026-12-12)

Goal: raise decomp coverage from 91.0% to 93%. That needs about 23.6 KB more decoded out of the ~47 KB of non-graphics `incrom` that is left. Batch 7 (`docs/tasks-claude-agent-2026-11-29b.md`) took the big tables; what remains are **thousands of small fragments (8-64 B)**, so the work is to find **families**, not to handle blocks one by one.

## Rules for you

All of batch 7's rules apply. Read `docs/tasks-claude-agent-2026-11-29b.md` "Rules for you" first; the commit, test and reporting rules are the same. Name your files `tools/emit_b8_<NN>.py` and `include/b8_<NN>.inc`.

**Your range** is every `incrom` of 8 bytes or more between the two addresses of your task, except tilemaps, other graphics, text and audio. Use `python tools/coverage.py` before and after to measure your gain.

**How to get the most out of it:**
1. **Group by reader.** Many fragments are read by the same routine or pointed to by the same script opcode: e.g. `npc_ptr`, `csc_b1_ptr`, `csc_ptr`, `csc_b2_ptr`, `ms_start_cutscene`, `anim_frame` targets, or code literals in one function. Work out each family's format once and decode every member with one function. Families that span other agents' ranges: decode only your range's members.
2. **Use the existing decoders.** `tools/emit_cutscene_scripts.py`, `emit_map_scripts.py` and `emit_npc_scripts.py` export `format_instr(rs, bm, addr, delta)`, which formats one op with RS/BM checks; `tools/emit_script_gaps.py` shows how to call them. A fragment may be decoded as script **only** when a pointer reaches it (a label, a script op's pointer, a table entry), or it is a terminated tail directly after a decoded script that also decodes cleanly to its exact end.
3. **Existing macros** in `include/data_macros.inc` (for example `obj_spawn`, `warp`, `follower_step`, `flag_prop`) may fit your fragments. Reuse them instead of new ones.
4. **Never** emit unstructured `.byte` / `.hword` dumps to gain coverage. If no structure can be established, skip and list it.
5. Builds are slow with many agents: build only after you have several decoders ready, and don't start two builds at once in your worktree.

## The tasks

| # | Name | Bytes | Fragments | From | To |
|---|---|---|---|---|---|
| 1 | `b8-01` | 3944 | 160 | `code_00 0x08000548` | `code_02 0x0802430C` |
| 2 | `b8-02` | 4192 | 141 | `code_02 0x08024424` | `code_03 0x08039004` |
| 3 | `b8-03` | 3945 | 163 | `code_03 0x08039004` | `code_04 0x08054326` |
| 4 | `b8-04` | 3940 | 180 | `code_04 0x08054354` | `code_04d 0x0806A574` |
| 5 | `b8-05` | 3929 | 149 | `code_04d 0x0806A57A` | `code_05 0x08073A84` |
| 6 | `b8-06` | 3945 | 238 | `code_05 0x08073A8C` | `code_05 0x080882A4` |
| 7 | `b8-07` | 3935 | 195 | `code_05 0x080882A7` | `code_05 0x08090237` |
| 8 | `b8-08` | 3989 | 232 | `code_05 0x0809023A` | `code_06 0x0809954E` |
| 9 | `b8-09` | 3933 | 171 | `code_06 0x080997EA` | `code_06 0x080A583A` |
| 10 | `b8-10` | 3934 | 243 | `code_06 0x080A583C` | `code_08 0x080D31EC` |
| 11 | `b8-11` | 3951 | 252 | `code_08 0x080D340C` | `code_09 0x08103E64` |
| 12 | `b8-12` | 3502 | 169 | `code_09 0x08103E98` | `code_10 0x081121C2` |
