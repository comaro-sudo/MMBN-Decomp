//! Port of tools/emit_npc_scripts.py and tools/emit_versioned_npcs.py.

use crate::common::*;
use crate::specs::npc_spec;
use std::collections::{BTreeSet, HashSet};

pub const TARGET_SEGS: [(&str, i64, i64, i64); 6] = [
    ("code_04", 0x0804F21C, 0x0805CF5C, 0x0C),
    ("code_04b", 0x0805CF5C, 0x080612C8, 0x18),
    ("code_04c", 0x080612C8, 0x0806765C, 0x14),
    ("code_04d", 0x0806765C, 0x080711E4, 0x0C),
    ("code_05", 0x080711E4, 0x08094758, 0x0C),
    ("code_06", 0x08094758, 0x080B01DE, 0x0C),
];

pub fn in_target(addr: i64) -> Option<(&'static str, i64)> {
    TARGET_SEGS.iter().find(|s| s.1 <= addr && addr < s.2).map(|s| (s.0, s.3))
}

fn format_u32(ctx: &Ctx, rv: u32, bv: u32) -> Option<String> {
    let rvi = rv as i64;
    if BASE <= rvi && rvi < BASE + 0x80_0000 {
        if ctx.bm_value(rvi) == bv as i64 {
            return Some(format!("dat_{rv:08X}"));
        }
        if rv == bv {
            return Some(format!("0x{rv:08X}"));
        }
        return None;
    }
    if rv == bv {
        return Some(format!("0x{rv:08X}"));
    }
    None
}

pub fn is_term_op(op: u8) -> bool {
    npc_spec(op).map(|s| s.3).unwrap_or(false)
}

pub fn is_term(ctx: &Ctx, a: i64) -> bool {
    is_term_op(ctx.rs[(a - BASE) as usize])
}

/// Operand pointer strings: `ps` maps offset -> text.
fn fmt_common(
    op: u8,
    sz: i64,
    ptrs: &[i64],
    p: &dyn Fn(i64) -> String,
    b: &dyn Fn(i64) -> u8,
    h: &dyn Fn(i64) -> u16,
) -> Option<(i64, String)> {
    match op {
        0x00 => return Some((1, "    npc_end".into())),
        0x02 => return Some((5, format!("    npc_jump {}", p(1)))),
        0x03 => return Some((1, "    npc_hide".into())),
        0x04 => return Some((7, format!("    npc_jump_if_flag_set 0x{:04X}, {}", h(1), p(3)))),
        0x05 => return Some((7, format!("    npc_jump_if_flag_clear 0x{:04X}, {}", h(1), p(3)))),
        0x06 => return Some((3, format!("    npc_set_flag 0x{:04X}", h(1)))),
        0x07 => return Some((3, format!("    npc_clear_flag 0x{:04X}", h(1)))),
        0x14 => return Some((7, format!("    npc_set_pos 0x{:04X}, 0x{:04X}, 0x{:04X}", h(1), h(3), h(5)))),
        0x16 => return Some((2, format!("    npc_set_facing 0x{:02X}", b(1)))),
        0x17 => return Some((2, format!("    npc_set_sprite 0x{:02X}", b(1)))),
        0x18 => return Some((2, format!("    npc_set_talk 0x{:02X}", b(1)))),
        0x34 => return Some((1, "    npc_stop".into())),
        0x36 => return Some((5, format!("    npc_call {}", p(1)))),
        0x38 => {
            return Some((
                8,
                format!("    npc_call_ex 0x{:02X}, 0x{:02X}, 0x{:02X}, {}", b(1), b(2), b(3), p(4)),
            ))
        }
        0x3A => return Some((1, "    npc_ret".into())),
        0x3B => return Some((7, format!("    npc_jump_if_phase 0x{:02X}, 0x{:02X}, {}", b(1), b(2), p(3)))),
        0x42 => {
            return Some((7, format!("    npc_jump_if_tourney_eq 0x{:02X}, 0x{:02X}, {}", b(1), b(2), p(3))))
        }
        0x43 => {
            return Some((7, format!("    npc_jump_if_tourney_ne 0x{:02X}, 0x{:02X}, {}", b(1), b(2), p(3))))
        }
        _ => {}
    }
    let _ = (sz, ptrs);
    None
}

pub fn format_instr(ctx: &Ctx, addr: i64, d: i64) -> Option<(i64, String)> {
    let (rs, bm) = (&ctx.rs[..], &ctx.bm[..]);
    let ro = addr - BASE;
    let bo = addr + d - BASE;
    let op = rs[ro as usize];
    let (sz, ptrs, _, _) = npc_spec(op)?;
    if bm[bo as usize] != op {
        return None;
    }
    for i in 0..sz {
        let in_ptr = ptrs.iter().any(|&po| i >= po && i < po + 4);
        if !in_ptr && rs[(ro + i) as usize] != bm[(bo + i) as usize] {
            return None;
        }
    }
    let mut ps: Vec<(i64, String)> = Vec::new();
    for &po in ptrs {
        ps.push((po, format_u32(ctx, u32le(rs, ro + po), u32le(bm, bo + po))?));
    }
    let p = |k: i64| ps.iter().find(|x| x.0 == k).unwrap().1.clone();
    let b = |k: i64| rs[(ro + k) as usize];
    let h = |k: i64| u16le(rs, ro + k);
    if let Some(r) = fmt_common(op, sz, ptrs, &p, &b, &h) {
        return Some(r);
    }
    if ptrs.is_empty() {
        if sz == 1 {
            return Some((1, format!("    npc_op 0x{op:02X}")));
        }
        let args: Vec<String> = (1..sz).map(|i| format!("0x{:02X}", b(i))).collect();
        return Some((sz, format!("    npc_b{} 0x{op:02X}, {}", sz - 1, args.join(", "))));
    }
    if ptrs == [1] && sz == 5 {
        return Some((5, format!("    npc_ptr 0x{op:02X}, {}", p(1))));
    }
    if ptrs == [2] && sz == 6 {
        return Some((6, format!("    npc_b1_ptr 0x{op:02X}, 0x{:02X}, {}", b(1), p(2))));
    }
    if ptrs == [3] && sz == 7 {
        return Some((7, format!("    npc_b2_ptr 0x{op:02X}, 0x{:02X}, 0x{:02X}, {}", b(1), b(2), p(3))));
    }
    if ptrs == [5] && sz == 9 {
        return Some((
            9,
            format!(
                "    npc_b4_ptr 0x{op:02X}, 0x{:02X}, 0x{:02X}, 0x{:02X}, 0x{:02X}, {}",
                b(1),
                b(2),
                b(3),
                b(4),
                p(5)
            ),
        ));
    }
    None
}

fn is_seed_op(op: u8) -> bool {
    matches!(op, 0x04 | 0x05 | 0x08 | 0x17 | 0x3B | 0x42 | 0x43)
}

/// `csc_b1_ptr\s+0x46,\s*0x02,\s*dat_([0-9A-Fa-f]{8})` on the whole text.
fn spawnlist_seeds(text: &str, out: &mut Vec<i64>) {
    let b = text.as_bytes();
    let key = b"csc_b1_ptr";
    let mut i = 0;
    let skip_ws = |mut j: usize| {
        while j < b.len() && is_ws(b[j]) {
            j += 1;
        }
        j
    };
    while i + key.len() < b.len() {
        if b[i..].starts_with(key) {
            let j0 = i + key.len();
            let mut j = skip_ws(j0);
            if j > j0 && b[j..].starts_with(b"0x46,") {
                j = skip_ws(j + 5);
                if b[j..].starts_with(b"0x02,") {
                    j = skip_ws(j + 5);
                    if b[j..].starts_with(b"dat_") && j + 12 <= b.len() && b[j + 4..j + 12].iter().all(|&c| is_hex(c))
                    {
                        out.push(parse_hex(&b[j + 4..j + 12]));
                        i = j + 12;
                        continue;
                    }
                }
            }
        }
        i += 1;
    }
}

/// `^\s*incrom\s+0x([0-9A-Fa-f]+),\s*0x([0-9A-Fa-f]+)` per line (any depth).
fn incrom_ranges(text: &str, out: &mut Vec<(i64, i64)>) {
    for line in text.lines() {
        if let Some((_, off, sz)) = match_incrom(line) {
            out.push((off, sz));
        }
    }
}

pub fn run(ctx: &Ctx) {
    let rs = &ctx.rs[..];
    let bm = &ctx.bm[..];
    let mut list_ptrs: BTreeSet<i64> = BTreeSet::new();
    for (tbl_start, tbl_end) in [(0x08029C94i64, 0x08029E14i64), (0x08029E14, 0x08029F94)] {
        let mut p = tbl_start;
        while p < tbl_end {
            let area_ptr = u32le(rs, p - BASE) as i64;
            if BASE <= area_ptr && area_ptr < BASE + 0x12_0000 {
                for k in 0..16 {
                    let mp = u32le(rs, area_ptr - BASE + k * 4) as i64;
                    if in_target(mp).is_some() {
                        list_ptrs.insert(mp);
                    }
                }
            }
            p += 4;
        }
    }
    for sn in ["code_05", "code_06"] {
        let txt = read_text(&ctx.asm_path(sn));
        let mut v = Vec::new();
        spawnlist_seeds(&txt, &mut v);
        for a in v {
            if in_target(a).is_some() {
                list_ptrs.insert(a);
            }
        }
    }
    for (sn, s0, _s1, _d) in TARGET_SEGS {
        let txt = read_text(&ctx.asm_path(sn));
        let mut rngs = Vec::new();
        incrom_ranges(&txt, &mut rngs);
        for (o, sz) in rngs {
            let g0 = BASE + o;
            let g1 = g0 + sz;
            let mut p = (g0 + 3) & !3;
            while p < g1 - 4 {
                if u32le(rs, p - BASE) == 0xFF {
                    let nxt = rs[(p + 4 - BASE) as usize];
                    if is_seed_op(nxt) {
                        let mut q = p - 4;
                        while q >= s0 && (p - q) <= 128 {
                            let v = u32le(rs, q - BASE) as i64;
                            if in_target(v).is_none() {
                                break;
                            }
                            q -= 4;
                        }
                        if q + 4 < p {
                            list_ptrs.insert(q + 4);
                        } else if p + 4 < g1 {
                            list_ptrs.insert(p);
                        }
                    }
                }
                p += 4;
            }
        }
    }

    let mut seeds: BTreeSet<i64> = BTreeSet::new();
    let mut lists_by_seg: Vec<Vec<(i64, i64, Vec<String>)>> = vec![Vec::new(); TARGET_SEGS.len()];
    for &mp in &list_ptrs {
        let Some((sn, d)) = in_target(mp) else { continue };
        let mut q = mp;
        let mut entries: Vec<String> = Vec::new();
        let mut list_ok = true;
        for _ in 0..33 {
            let rv = u32le(rs, q - BASE);
            let bv = u32le(bm, q + d - BASE);
            if rv == 0xFF {
                if bv != 0xFF {
                    list_ok = false;
                } else {
                    entries.push("    .4byte 0x000000FF   @ npc list end".into());
                }
                q += 4;
                break;
            }
            if in_target(rv as i64).is_some() {
                seeds.insert(rv as i64);
                match format_u32(ctx, rv, bv) {
                    None => list_ok = false,
                    Some(s) => entries.push(format!("    .4byte {s}")),
                }
            } else {
                list_ok = false;
                break;
            }
            q += 4;
        }
        if list_ok && entries.last().map(|e| e.starts_with("    .4byte 0x000000FF")).unwrap_or(false) {
            let idx = TARGET_SEGS.iter().position(|s| s.0 == sn).unwrap();
            lists_by_seg[idx].push((mp, q, entries));
            if in_target(q).is_some() && is_seed_op(rs[(q - BASE) as usize]) {
                seeds.insert(q);
            }
        }
    }

    let shared = collect_shared_incroms(ctx, &TARGET_SEGS);
    let mut visited = AddrSet::new();
    let mut seen_starts = StartSet::new();
    let mut queue: Vec<i64> = seeds.into_iter().collect();
    let mut blocks_by_seg: Vec<Vec<(i64, i64, Vec<String>)>> = vec![Vec::new(); TARGET_SEGS.len()];

    while let Some(start) = queue.pop() {
        if visited.contains(start) || seen_starts.contains(&start) {
            continue;
        }
        seen_starts.insert(start);
        let Some((seg_name, d)) = in_target(start) else { continue };
        let mut cur = start;
        let mut decoded: Vec<(i64, i64, String)> = Vec::new();
        let mut ok = true;
        let mut all_fmt_ok = true;
        let mut block_seen: Vec<i64> = Vec::new();
        while decoded.len() < 200 {
            if visited.contains(cur) || block_seen.contains(&cur) {
                break;
            }
            block_seen.push(cur);
            match in_target(cur) {
                Some((n, _)) if n == seg_name => {}
                _ => {
                    ok = false;
                    break;
                }
            }
            let op = rs[(cur - BASE) as usize];
            let Some((sz, _, branches, term)) = npc_spec(op) else {
                ok = false;
                break;
            };
            for &bo in branches {
                let tgt = u32le(rs, cur - BASE + bo) as i64;
                if !(0x0804F21C <= tgt && tgt < 0x080B01DE) {
                    ok = false;
                    break;
                }
            }
            if !ok {
                break;
            }
            for &bo in branches {
                let tgt = u32le(rs, cur - BASE + bo) as i64;
                if !visited.contains(tgt) && !seen_starts.contains(&tgt) {
                    queue.push(tgt);
                }
            }
            match format_instr(ctx, cur, d) {
                None => all_fmt_ok = false,
                Some((fsz, line)) => {
                    if all_fmt_ok {
                        decoded.push((cur, fsz, line));
                    }
                }
            }
            cur += sz;
            if term {
                break;
            }
        }
        if ok && all_fmt_ok && !decoded.is_empty() {
            let b0 = decoded[0].0;
            let last = decoded.last().unwrap();
            let b1 = last.0 + last.1;
            if in_shared_incrom(&shared, b0, b1) {
                for (a, sz, _) in &decoded {
                    for x in *a..*a + *sz {
                        visited.insert(x);
                    }
                }
                let idx = TARGET_SEGS.iter().position(|s| s.0 == seg_name).unwrap();
                blocks_by_seg[idx].push((b0, b1, decoded.into_iter().map(|x| x.2).collect()));
            }
        }
    }

    let (mut tb, mut tby) = (0, 0);
    for (i, (seg_name, _, _, _)) in TARGET_SEGS.iter().enumerate() {
        let mut blocks = std::mem::take(&mut blocks_by_seg[i]);
        blocks.extend(std::mem::take(&mut lists_by_seg[i]));
        if blocks.is_empty() {
            continue;
        }
        blocks.sort_by_key(|b| b.0);
        let path = ctx.asm_path(seg_name);
        let text = read_text(&path);
        let lines: Vec<&str> = text.lines().collect();
        let (out, sb, sby) =
            splice_blocks(&lines, &blocks, "npc script", Some(("npc_macros.inc", "npc_macros.inc", 25)));
        if sb > 0 {
            write_text(&path, &join_nl(&out));
        }
        println!("{:<8}: emitted {:4} npc blocks ({:5} bytes)", seg_name, sb, sby);
        tb += sb;
        tby += sby;
    }
    println!("TOTAL emitted: {tb} npc blocks, {tby} bytes");
}

// ---------------------------------------------------------------------------------------
// emit_versioned_npcs.py

fn format_single(rom: &[u8], addr: i64) -> Option<(i64, String, Vec<i64>)> {
    let ro = addr - BASE;
    let op = rom[ro as usize];
    let (sz, ptrs, branches, _) = npc_spec(op)?;
    let ps: Vec<(i64, String)> =
        ptrs.iter().map(|&po| (po, format!("0x{:08X}", u32le(rom, ro + po)))).collect();
    let p = |k: i64| ps.iter().find(|x| x.0 == k).unwrap().1.clone();
    let br: Vec<i64> = branches.iter().map(|&bo| u32le(rom, ro + bo) as i64).collect();
    let b = |k: i64| rom[(ro + k) as usize];
    let h = |k: i64| u16le(rom, ro + k);
    if let Some((s, l)) = fmt_common(op, sz, ptrs, &p, &b, &h) {
        return Some((s, l, br));
    }
    if ptrs.is_empty() {
        if sz == 1 {
            return Some((1, format!("    npc_op 0x{op:02X}"), br));
        }
        let args: Vec<String> = (1..sz).map(|i| format!("0x{:02X}", b(i))).collect();
        let args = args.join(", ");
        if sz <= 4 {
            return Some((sz, format!("    npc_b{} 0x{op:02X}, {args}", sz - 1), br));
        }
        return Some((sz, format!("    .byte 0x{op:02X}, {args}"), br));
    }
    if ptrs == [1] && sz == 5 {
        return Some((5, format!("    npc_ptr 0x{op:02X}, {}", p(1)), br));
    }
    if ptrs == [2] && sz == 6 {
        return Some((6, format!("    npc_b1_ptr 0x{op:02X}, 0x{:02X}, {}", b(1), p(2)), br));
    }
    if ptrs == [3] && sz == 7 {
        return Some((7, format!("    npc_b2_ptr 0x{op:02X}, 0x{:02X}, 0x{:02X}, {}", b(1), b(2), p(3)), br));
    }
    if ptrs == [4] && sz == 8 {
        return Some((
            8,
            format!("    .byte 0x{op:02X}, 0x{:02X}, 0x{:02X}, 0x{:02X}; .4byte {}", b(1), b(2), b(3), p(4)),
            br,
        ));
    }
    if ptrs == [5] && sz == 9 {
        return Some((
            9,
            format!(
                "    npc_b4_ptr 0x{op:02X}, 0x{:02X}, 0x{:02X}, 0x{:02X}, 0x{:02X}, {}",
                b(1),
                b(2),
                b(3),
                b(4),
                p(5)
            ),
            br,
        ));
    }
    None
}

fn decode_region(rom: &[u8], start_off: i64, size: i64, is_bm: bool, bm_delta: i64) -> (Vec<String>, i64) {
    let r0 = BASE + start_off;
    let r1 = r0 + size;
    let mut list_blocks: Vec<(i64, i64, Vec<String>)> = Vec::new();
    let mut seeds: BTreeSet<i64> = BTreeSet::new();
    let mut pos = r0;
    if pos % 4 != 0 {
        pos += 4 - (pos % 4);
    }
    while pos + 8 <= r1 {
        let w = u32le(rom, pos - BASE) as i64;
        if r0 <= w && w < r1 {
            let mut p = pos;
            let mut ptrs: Vec<i64> = Vec::new();
            let mut broke = false;
            while p + 4 <= r1 {
                let v = u32le(rom, p - BASE) as i64;
                if v == 0xFF {
                    if !ptrs.is_empty() {
                        let mut lines = vec![format!("    @ npc list 0x{pos:08X}..0x{:08X}", p + 4)];
                        for &x in &ptrs {
                            lines.push(format!("    .4byte 0x{x:08X}"));
                            seeds.insert(x);
                        }
                        lines.push("    .4byte 0x000000FF".to_string());
                        list_blocks.push((pos, p + 4, lines));
                        pos = p + 4;
                    }
                    broke = true;
                    break;
                }
                if r0 <= v && v < r1 {
                    ptrs.push(v);
                    p += 4;
                } else {
                    broke = true;
                    break;
                }
            }
            if !broke {
                pos += 4;
                continue;
            }
            if p + 4 <= r1 && u32le(rom, p - BASE) == 0xFF && !ptrs.is_empty() {
                continue;
            }
        }
        pos += 4;
    }

    let mut occupied: HashSet<i64> = HashSet::new();
    for (a, b, _) in &list_blocks {
        for x in *a..*b {
            occupied.insert(x);
        }
    }
    let mut script_blocks: Vec<(i64, i64, Vec<String>)> = Vec::new();
    let mut queue: std::collections::VecDeque<i64> = seeds.iter().copied().collect();
    let mut seen_starts: HashSet<i64> = HashSet::new();
    while let Some(start) = queue.pop_front() {
        if occupied.contains(&start) || seen_starts.contains(&start) || !(r0 <= start && start < r1) {
            continue;
        }
        seen_starts.insert(start);
        let mut cur = start;
        let mut decoded: Vec<(i64, i64, String)> = Vec::new();
        let mut block_seen: HashSet<i64> = HashSet::new();
        let mut ok = true;
        while decoded.len() < 250 {
            if occupied.contains(&cur) || block_seen.contains(&cur) {
                break;
            }
            if !(r0 <= cur && cur < r1) {
                ok = false;
                break;
            }
            block_seen.insert(cur);
            let Some((sz, line, brs)) = format_single(rom, cur) else {
                ok = false;
                break;
            };
            if cur + sz > r1 {
                ok = false;
                break;
            }
            let op = rom[(cur - BASE) as usize];
            let term = is_term_op(op);
            for tgt in brs {
                if r0 <= tgt && tgt < r1 && !occupied.contains(&tgt) && !seen_starts.contains(&tgt) {
                    queue.push_back(tgt);
                }
            }
            decoded.push((cur, sz, line));
            cur += sz;
            if term {
                break;
            }
        }
        if ok && !decoded.is_empty() {
            let b0 = decoded[0].0;
            let last = decoded.last().unwrap();
            let b1 = last.0 + last.1;
            if !(b0..b1).any(|x| occupied.contains(&x)) {
                for x in b0..b1 {
                    occupied.insert(x);
                }
                let mut lines = vec![format!("    @ npc script 0x{b0:08X}..0x{b1:08X}")];
                lines.extend(decoded.into_iter().map(|d| d.2));
                script_blocks.push((b0, b1, lines));
            }
        }
    }

    let mut all_blocks = list_blocks;
    all_blocks.extend(script_blocks);
    all_blocks.sort_by_key(|b| b.0);
    let mut out: Vec<String> = Vec::new();
    let mut cur = r0;
    let mut decoded_bytes = 0;
    let adj = if is_bm { bm_delta } else { 0 };
    for (b0, b1, blines) in all_blocks {
        if b0 < cur {
            continue;
        }
        if b0 > cur {
            out.push(format!("    incrom 0x{:X}, 0x{:X}", (cur - BASE) - adj, b0 - cur));
        }
        out.extend(blines);
        decoded_bytes += b1 - b0;
        cur = b1;
    }
    if cur < r1 {
        out.push(format!("    incrom 0x{:X}, 0x{:X}", (cur - BASE) - adj, r1 - cur));
    }
    (out, decoded_bytes)
}

pub fn run_versioned(ctx: &Ctx) {
    let targets: [(&str, i64, i64, i64, i64); 3] = [
        ("code_04", 0x5AFC6, 0x1F96, 0x1FA2, 0x0C),
        ("code_04b", 0x60264, 0x1064, 0x1060, 0x18),
        ("code_04c", 0x6544C, 0x2210, 0x2208, 0x14),
    ];
    for (seg, rs_off, rs_sz, bm_sz, delta) in targets {
        let path = ctx.asm_path(seg);
        let txt = read_text(&path);
        let old_block = format!(
            "    .if VERSION_BM\n    incrom 0x{rs_off:X}, 0x{bm_sz:X}\n    .else\n    incrom 0x{rs_off:X}, 0x{rs_sz:X}\n    .endif"
        );
        if !txt.contains(&old_block) {
            println!("{:<8}: already decoded (skipped)", seg);
            continue;
        }
        let (bm_lines, bm_dec) = decode_region(&ctx.bm, rs_off + delta, bm_sz, true, delta);
        let (rs_lines, rs_dec) = decode_region(&ctx.rs, rs_off, rs_sz, false, 0);
        let new_block = format!(
            "    .if VERSION_BM\n{}\n    .else\n{}\n    .endif",
            bm_lines.join("\n"),
            rs_lines.join("\n")
        );
        let txt = txt.replacen(&old_block, &new_block, 1);
        write_text(&path, &txt);
        println!("{:<8}: decoded RS {rs_dec}/{rs_sz}B, BM {bm_dec}/{bm_sz}B", seg);
    }
}
