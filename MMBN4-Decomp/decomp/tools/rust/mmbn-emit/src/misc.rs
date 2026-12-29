//! Ports of emit_spawn_lists.py, emit_cutscenes.py, emit_ptr_tables.py, emit_desc_tables.py
//! and coverage.py.

use crate::common::*;
use std::collections::{BTreeSet, HashMap, HashSet};

fn is_rom32(w: u32) -> bool {
    BASE <= w as i64 && (w as i64) < BASE + 0x80_0000
}

// =========================================================================================
// emit_spawn_lists.py

const SPAWN_SEGS: [&str; 13] = [
    "code_00", "code_01", "code_02", "code_03", "code_04", "code_04b", "code_04c", "code_04d", "code_05",
    "code_06", "code_07", "code_08", "code_09",
];

fn fx(v: i32) -> String {
    if v & 0xFFFF == 0 {
        format!("({} << 16)", (v >> 16) as i64)
    } else {
        format!("0x{:08X}", v as u32)
    }
}

fn parse_spawn_list(rs: &[u8], bm: &[u8], off: i64, delta: i64) -> Option<(Vec<String>, i64)> {
    let mut out = Vec::new();
    let mut p = off;
    for _ in 0..64 {
        if rs[p as usize] == 0xFF {
            let ff = [0xFFu8, 0, 0, 0];
            let rs_ok = rs.get(p as usize..p as usize + 4) == Some(&ff[..]);
            let bo = (p + delta) as usize;
            let bm_ok = bm.get(bo..bo + 4) == Some(&ff[..]);
            if !rs_ok || !bm_ok {
                return None;
            }
            out.push("    obj_spawn_end".to_string());
            return Some((out, p + 4 - off));
        }
        let (k, a, u) = (rs[p as usize], rs[p as usize + 1], u16le(rs, p + 2));
        let (x, y, z) = (i32le(rs, p + 4), i32le(rs, p + 8), i32le(rs, p + 12));
        let prm = u32le(rs, p + 16);
        let q = p + delta;
        let (bk, ba, bu) = (bm[q as usize], bm[q as usize + 1], u16le(bm, q + 2));
        let (bx, by, bz) = (i32le(bm, q + 4), i32le(bm, q + 8), i32le(bm, q + 12));
        let bprm = u32le(bm, q + 16);
        if (bk, ba, bu, bx, by, bz) != (k, a, u, x, y, z) {
            return None;
        }
        let ps = if prm == bprm && !is_rom32(prm) {
            format!("0x{prm:X}")
        } else if is_rom32(prm) && bprm as i64 == prm as i64 + delta {
            format!("dat_{prm:08X}")
        } else {
            return None;
        };
        out.push(format!("    obj_spawn 0x{k:02X}, 0x{a:02X}, 0x{u:04X}, {}, {}, {}, {ps}", fx(x), fx(y), fx(z)));
        p += 20;
    }
    None
}

/// Strict `^(\s*)incrom 0x([0-9A-F]+), 0x([0-9A-F]+)$`.
fn match_incrom_strict(line: &str) -> Option<(&str, i64, i64)> {
    let b = line.as_bytes();
    let mut i = 0;
    while i < b.len() && is_ws(b[i]) {
        i += 1;
    }
    let indent = &line[..i];
    let rest = &line[i..];
    let rest = rest.strip_prefix("incrom 0x")?;
    let (a, b2) = rest.split_once(", 0x")?;
    let up = |s: &str| !s.is_empty() && s.bytes().all(|c| c.is_ascii_digit() || (b'A'..=b'F').contains(&c));
    if !up(a) || !up(b2) {
        return None;
    }
    Some((indent, i64::from_str_radix(a, 16).ok()?, i64::from_str_radix(b2, 16).ok()?))
}

fn literal_pool_words(text: &str, lits: &mut HashMap<String, i64>) {
    let b = text.as_bytes();
    let n = b.len();
    let mut ls = 0usize;
    while ls < n {
        if b[ls] == b'_'
            && ls + 10 <= n
            && b[ls + 1..ls + 9].iter().all(|&c| c.is_ascii_digit() || (b'A'..=b'F').contains(&c))
            && b[ls + 9] == b':'
        {
            let mut k = ls + 10;
            let mut saw_nl = false;
            while k < n && is_ws(b[k]) {
                if b[k] == b'\n' {
                    saw_nl = true;
                }
                k += 1;
            }
            if saw_nl && b[k..].starts_with(b".word ") {
                let mut m = k + 6;
                let ok = if b[m..].starts_with(b"dat_") {
                    m += 4;
                    true
                } else if b[m..].starts_with(b"0x") {
                    m += 2;
                    true
                } else {
                    false
                };
                if ok && m + 8 <= n && b[m..m + 8].iter().all(|&c| is_hex(c)) {
                    let key = String::from_utf8_lossy(&b[ls..ls + 9]).to_string();
                    lits.insert(key, parse_hex(&b[m..m + 8]));
                }
            }
        }
        match b[ls..].iter().position(|&c| c == b'\n') {
            Some(p) => ls += p + 1,
            None => break,
        }
    }
}

pub fn run_spawn_lists(ctx: &Ctx) {
    let (rs, bm) = (&ctx.rs[..], &ctx.bm[..]);
    let mut texts: Vec<String> = SPAWN_SEGS.iter().map(|s| read_text(&ctx.asm_path(s))).collect();
    let deltas: Vec<i64> = texts
        .iter()
        .map(|t| seg_delta_of(t).unwrap_or_else(|| die("no SEG_BM_DELTA")))
        .collect();
    let mut lits: HashMap<String, i64> = HashMap::new();
    for t in &texts {
        literal_pool_words(t, &mut lits);
    }
    let mut starts: BTreeSet<i64> = BTreeSet::new();
    let strip_at = |l: &str| l.split('@').next().unwrap().trim().to_string();
    for t in &texts {
        let lines: Vec<&str> = t.lines().collect();
        for (i, l) in lines.iter().enumerate() {
            if strip_at(l) != "bl sub_080034E4" {
                continue;
            }
            let prev: Vec<String> = lines[i.saturating_sub(3)..i].iter().map(|x| strip_at(x)).collect();
            let lab = |x: &str, pre: &str| -> Option<String> {
                // re.match(r"<pre>(_[0-9A-F]{8})$", x)
                let r = x.strip_prefix(pre)?;
                let rb = r.as_bytes();
                if r.len() == 9
                    && rb[0] == b'_'
                    && rb[1..].iter().all(|&c| c.is_ascii_digit() || (b'A'..=b'F').contains(&c))
                {
                    Some(r.to_string())
                } else {
                    None
                }
            };
            if prev.last().map(|s| s.as_str()) == Some("ldr r0, [r1, r0]") {
                let body = &prev[..prev.len() - 1];
                let first = body.iter().rev().find(|x| x.starts_with("ldr r1, _"));
                if let Some(x) = first {
                    if let Some(l) = lab(x, "ldr r1, ") {
                        if let Some(&v) = lits.get(&l) {
                            let tab = v - BASE;
                            for j in 0..64 {
                                let w = u32le(rs, tab + 4 * j);
                                if !is_rom32(w) {
                                    break;
                                }
                                starts.insert(w as i64 - BASE);
                            }
                        }
                    }
                }
            } else {
                let first = prev.iter().rev().find(|x| x.starts_with("ldr r0, _"));
                if let Some(x) = first {
                    if let Some(l) = lab(x, "ldr r0, ") {
                        if let Some(&v) = lits.get(&l) {
                            starts.insert(v - BASE);
                        }
                    }
                }
            }
        }
    }

    let mut total = 0i64;
    for (si, s) in SPAWN_SEGS.iter().enumerate() {
        let d = deltas[si];
        let orig = texts[si].clone();
        let mut out: Vec<String> = Vec::new();
        let mut changed = false;
        let mut n_lists = 0;
        for line in orig.lines() {
            let Some((indent, off, size)) = match_incrom_strict(line) else {
                out.push(line.to_string());
                continue;
            };
            let here: Vec<i64> = starts.range(off..off + size).copied().collect();
            let mut cur = off;
            let mut pieces: Vec<String> = Vec::new();
            for a in here {
                if a < cur {
                    continue;
                }
                let Some((body, ln)) = parse_spawn_list(rs, bm, a, d) else { continue };
                if a + ln > off + size {
                    continue;
                }
                if a > cur {
                    pieces.push(format!("{indent}incrom 0x{cur:X}, 0x{:X}", a - cur));
                }
                let label = format!("dat_{:08X}", BASE + a);
                if !orig.contains(&format!("\n{label}:"))
                    && !(pieces.last().map(|p| *p == format!("{label}:")).unwrap_or(false))
                {
                    pieces.push(format!("    .global {label}"));
                    pieces.push(format!("{label}:"));
                }
                pieces.extend(body);
                cur = a + ln;
                n_lists += 1;
                total += ln;
            }
            if pieces.is_empty() {
                out.push(line.to_string());
                continue;
            }
            if cur < off + size {
                pieces.push(format!("{indent}incrom 0x{cur:X}, 0x{:X}", off + size - cur));
            }
            out.extend(pieces);
            changed = true;
        }
        if changed {
            let text = join_nl(&out);
            write_text(&ctx.asm_path(s), &text);
            texts[si] = text;
            println!("{:<8}: {} spawn lists", s, n_lists);
        }
    }
    println!("TOTAL: {} bytes from {} list pointers", total, starts.len());
}

// =========================================================================================
// emit_cutscenes.py

const CUT_SEGS: [(&str, i64, i64, i64); 5] = [
    ("code_04", 0x0804F21C, 0x0805CF5C, 0x0C),
    ("code_04b", 0x0805CF5C, 0x080612C8, 0x18),
    ("code_04c", 0x080612C8, 0x0806765C, 0x14),
    ("code_04d", 0x0806765C, 0x080711E4, 0x0C),
    ("code_05", 0x080711E4, 0x08094758, 0x0C),
];

fn decode_dispatch(rom: &[u8], addr: i64) -> (Vec<String>, i64) {
    let mut lines = Vec::new();
    let mut cur = addr;
    loop {
        let off = cur - BASE;
        if off + 5 > rom.len() as i64 {
            break;
        }
        let op = rom[off as usize];
        if op == 0x02 && off + 7 <= rom.len() as i64 {
            let (lo, hi) = (rom[off as usize + 1], rom[off as usize + 2]);
            let target = u32le(rom, off + 3) as i64;
            if !(0x0804F000 <= target && target < 0x08095000) {
                break;
            }
            lines.push(format!("    cs_range 0x{lo:02X}, 0x{hi:02X}, dat_{target:08X}"));
            cur += 7;
        } else if op == 0x01 {
            let target = u32le(rom, off + 1) as i64;
            if !(0x0804F000 <= target && target < 0x08095000) {
                break;
            }
            lines.push(format!("    cs_jump dat_{target:08X}"));
            cur += 5;
            break;
        } else {
            break;
        }
    }
    (lines, cur)
}

pub fn run_cutscenes(ctx: &Ctx) {
    let (rs, bm) = (&ctx.rs[..], &ctx.bm[..]);
    let seg_delta = |addr: i64| CUT_SEGS.iter().find(|s| s.1 <= addr && addr < s.2).map(|s| s.3);
    let mut by_seg: Vec<Vec<(i64, i64, Vec<String>)>> = vec![Vec::new(); CUT_SEGS.len()];
    for (si, (_, s0, s1, d)) in CUT_SEGS.iter().enumerate() {
        let d = *d;
        let mut cur = *s0;
        while cur < s1 - 12 {
            if rs[(cur - BASE) as usize] == 0x02 {
                let (rs_lines, rs_end) = decode_dispatch(rs, cur);
                if rs_lines.len() >= 2 && rs_lines.last().unwrap().trim_start().starts_with("cs_jump") {
                    let (bm_lines, bm_end) = decode_dispatch(bm, cur + d);
                    if bm_lines.len() == rs_lines.len() && (bm_end - (cur + d)) == (rs_end - cur) {
                        let mut ok = true;
                        let mut p = cur;
                        for _ in &rs_lines {
                            let ro = p - BASE;
                            let bo = p + d - BASE;
                            let op = rs[ro as usize];
                            if bm[bo as usize] != op {
                                ok = false;
                                break;
                            }
                            if op == 0x02 {
                                if rs[ro as usize + 1..ro as usize + 3] != bm[bo as usize + 1..bo as usize + 3] {
                                    ok = false;
                                    break;
                                }
                                let rt = u32le(rs, ro + 3) as i64;
                                let bt = u32le(bm, bo + 3) as i64;
                                match seg_delta(rt) {
                                    Some(td) if bt == rt + td => {}
                                    _ => {
                                        ok = false;
                                        break;
                                    }
                                }
                                p += 7;
                            } else {
                                let rt = u32le(rs, ro + 1) as i64;
                                let bt = u32le(bm, bo + 1) as i64;
                                match seg_delta(rt) {
                                    Some(td) if bt == rt + td => {}
                                    _ => {
                                        ok = false;
                                        break;
                                    }
                                }
                                p += 5;
                            }
                        }
                        if ok {
                            by_seg[si].push((cur, rs_end, rs_lines));
                            cur = rs_end;
                            continue;
                        }
                    }
                }
            }
            cur += 1;
        }
    }
    let (mut tt, mut tby) = (0, 0);
    for (si, (seg_name, _, _, _)) in CUT_SEGS.iter().enumerate() {
        let tables = std::mem::take(&mut by_seg[si]);
        if tables.is_empty() {
            continue;
        }
        let path = ctx.asm_path(seg_name);
        let text = read_text(&path);
        let lines: Vec<&str> = text.lines().collect();
        let (out, st, sb) = splice_blocks(
            &lines,
            &tables,
            "map-init dispatch",
            Some(("cutscene_macros.inc", "cutscene_macros.inc", 20)),
        );
        if st > 0 {
            write_text(&path, &join_nl(&out));
        }
        println!("{:<8}: emitted {:3} tables ({:4} bytes)", seg_name, st, sb);
        tt += st;
        tby += sb;
    }
    println!("TOTAL emitted: {tt} tables, {tby} bytes");
}

// =========================================================================================
// emit_ptr_tables.py

const PTR_SEGS: [(&str, i64, i64, i64); 14] = [
    ("code_00", 0x0800019C, 0x0800FF6A, 0x00),
    ("code_01", 0x0800FF6A, 0x08020CAC, 0x00),
    ("code_02", 0x08020CAC, 0x08034FC8, 0x04),
    ("code_03", 0x08034FC8, 0x0804F21C, 0x08),
    ("code_04", 0x0804F21C, 0x0805CF5C, 0x0C),
    ("code_04b", 0x0805CF5C, 0x080612C8, 0x18),
    ("code_04c", 0x080612C8, 0x0806765C, 0x14),
    ("code_04d", 0x0806765C, 0x080711E4, 0x0C),
    ("code_05", 0x080711E4, 0x08094758, 0x0C),
    ("code_06", 0x08094758, 0x080B01DE, 0x0C),
    ("code_07", 0x080B01DE, 0x080D00B8, 0x0C),
    ("code_08", 0x080D00B8, 0x080F0012, 0x0C),
    ("code_09", 0x080F0012, 0x08109EF0, 0x0C),
    ("code_10", 0x08109EF0, 0x08113CB8, 0x14),
];

pub fn run_ptr_tables(ctx: &Ctx) {
    let (rs, bm) = (&ctx.rs[..], &ctx.bm[..]);
    let (mut tt, mut tby) = (0, 0);
    for (seg_name, _, seg_end, d) in PTR_SEGS {
        let path = ctx.asm_path(seg_name);
        let text = read_text(&path);
        let mut out: Vec<String> = Vec::new();
        let mut depth = 0i32;
        let (mut st, mut sb) = (0, 0);
        for line in text.lines() {
            let s = line.trim();
            vb_update(s, &mut depth);
            if depth == 0 {
                if let Some((indent, off, sz)) = match_incrom(line) {
                    let g_start = BASE + off;
                    let g_end = g_start + sz;
                    let scan_end = g_end.min(seg_end);
                    let mut runs: Vec<(i64, i64, Vec<String>)> = Vec::new();
                    let mut p = (g_start + 3) & !3;
                    while p + 16 <= scan_end {
                        let mut syms: Vec<String> = Vec::new();
                        let mut q = p;
                        while q + 4 <= scan_end {
                            let rv = u32le(rs, q - BASE) as i64;
                            let bv = u32le(bm, q + d - BASE) as i64;
                            if !(BASE + 0x200 <= rv && rv < BASE + 0x7FFFF0) {
                                break;
                            }
                            if ctx.bm_value(rv) != bv {
                                break;
                            }
                            syms.push(format!("dat_{rv:08X}"));
                            q += 4;
                        }
                        if syms.len() >= 4 {
                            runs.push((p, q, syms));
                            p = q;
                        } else {
                            p = q + 4;
                        }
                    }
                    if !runs.is_empty() {
                        let mut cur = g_start;
                        for (r0, r1, syms) in runs {
                            if r0 > cur {
                                out.push(format!("{indent}incrom 0x{:X}, 0x{:X}", cur - BASE, r0 - cur));
                            }
                            out.push(format!("    @ ptr table 0x{r0:08X}..0x{r1:08X} ({} entries)", syms.len()));
                            for s in &syms {
                                out.push(format!("    .4byte {s}"));
                            }
                            cur = r1;
                            st += 1;
                            sb += r1 - r0;
                        }
                        if cur < g_end {
                            out.push(format!("{indent}incrom 0x{:X}, 0x{:X}", cur - BASE, g_end - cur));
                        }
                        continue;
                    }
                }
            }
            out.push(line.to_string());
        }
        if st > 0 {
            write_text(&path, &join_nl(&out));
        }
        println!("{:<8}: emitted {:4} ptr tables ({:5} bytes)", seg_name, st, sb);
        tt += st;
        tby += sb;
    }
    println!("TOTAL emitted: {tt} ptr tables, {tby} bytes");
}

// =========================================================================================
// emit_desc_tables.py

const DESC_SEGS: [&str; 14] = [
    "code_00", "code_01", "code_02", "code_03", "code_04", "code_04b", "code_04c", "code_04d", "code_05",
    "code_06", "code_07", "code_08", "code_09", "code_10",
];
const AUDIO_TAIL_OFF: i64 = 0x113CB6;

fn is_rom_m(w: u32) -> bool {
    let x = (w & 0x7FFF_FFFF) as i64;
    0x0800_0000 <= x && x < 0x0880_0000
}

fn is_ram(w: u32) -> bool {
    (0x0200_0000..0x0204_0000).contains(&w)
        || (0x0300_0000..0x0300_8000).contains(&w)
        || (0x0500_0000..0x0500_0400).contains(&w)
        || (0x0600_0000..0x0601_8000).contains(&w)
}

enum RomFmt {
    S(String),
    T(String, String),
}

fn fmt_rom(ctx: &Ctx, rv: u32, bv: u32, funcs: &HashSet<i64>) -> RomFmt {
    let rvi = rv as i64;
    if (rv & 0x8000_0000) == 0 && BASE <= rvi && rvi < BASE + 0x80_0000 {
        if (rv & 1) != 0 && funcs.contains(&(rvi - 1)) && ctx.bm_value(rvi - 1) == bv as i64 - 1 {
            return RomFmt::S(format!("sub_{:08X}", rvi - 1));
        }
        if ctx.bm_value(rvi) == bv as i64 {
            return RomFmt::S(format!("dat_{rv:08X}"));
        }
    }
    if rv == bv {
        return RomFmt::S(format!("0x{rv:08X}"));
    }
    RomFmt::T(format!("0x{rv:08X}"), format!("0x{bv:08X}"))
}

type Run = (i64, i64, Vec<String>);

fn scan_incrom(ctx: &Ctx, off: i64, sz: i64, delta: i64, funcs: &HashSet<i64>) -> Vec<Run> {
    let (rs, bm) = (&ctx.rs[..], &ctx.bm[..]);
    if sz < 8 {
        return vec![];
    }
    let mut pos = (off + 3) & !3;
    let end = off + sz;
    let mut runs: Vec<Run> = Vec::new();
    while pos + 8 <= end {
        let w0 = u32le(rs, pos);
        let b0 = u32le(bm, pos + delta);

        // 1. ROM pointer table
        if is_rom_m(w0) && is_rom_m(b0) && (w0 >> 24) == (b0 >> 24) {
            let mut p = pos;
            let mut out: Vec<String> = Vec::new();
            while p + 4 <= end {
                let ar = u32le(rs, p);
                let ab = u32le(bm, p + delta);
                if is_rom_m(ar) && is_rom_m(ab) && (ar >> 24) == (ab >> 24) {
                    match fmt_rom(ctx, ar, ab, funcs) {
                        RomFmt::T(a, b) => out.push(format!("    ptr_v {a}, {b}")),
                        RomFmt::S(f) => out.push(format!("    .4byte {f}")),
                    }
                    p += 4;
                } else {
                    break;
                }
            }
            if out.len() >= 2 {
                runs.push((pos, p, out));
                pos = p;
                continue;
            }
        }

        // 2. RAM pointer table
        if is_ram(w0) && w0 == b0 {
            let mut p = pos;
            let mut out: Vec<String> = Vec::new();
            while p + 4 <= end {
                let ar = u32le(rs, p);
                let ab = u32le(bm, p + delta);
                if is_ram(ar) && ar == ab {
                    out.push(format!("    .4byte 0x{ar:08X}"));
                    p += 4;
                } else {
                    break;
                }
            }
            if out.len() >= 3 {
                runs.push((pos, p, out));
                pos = p;
                continue;
            }
        }

        // 3. 12-byte DMA/VRAM transfer table
        if pos + 24 <= end && is_ram(w0) && w0 == b0 {
            let mut p = pos;
            let mut out: Vec<String> = Vec::new();
            while p + 12 <= end {
                let (a0, a1, a2) = (u32le(rs, p), u32le(rs, p + 4), u32le(rs, p + 8));
                let (c0, c1, c2) = (u32le(bm, p + delta), u32le(bm, p + delta + 4), u32le(bm, p + delta + 8));
                if is_ram(a0) && a0 == c0 && a1 == c1 && is_rom_m(a2) && is_rom_m(c2) && (a2 >> 24) == (c2 >> 24) {
                    match fmt_rom(ctx, a2, c2, funcs) {
                        RomFmt::T(a, b) => out.push(format!("    dma_desc_v 0x{a0:08X}, 0x{a1:08X}, {a}, {b}")),
                        RomFmt::S(f) => out.push(format!("    dma_desc 0x{a0:08X}, 0x{a1:08X}, {f}")),
                    }
                    p += 12;
                } else {
                    break;
                }
            }
            if out.len() >= 2 {
                runs.push((pos, p, out));
                pos = p;
                continue;
            }
        }

        // 4a. 8-byte {rom_ptr, u32 dur} TileAnim frame stream
        if pos + 24 <= end && is_rom_m(w0) && is_rom_m(b0) && (w0 >> 24) == (b0 >> 24) {
            let mut p = pos;
            let mut out: Vec<String> = Vec::new();
            while p + 8 <= end {
                let (a0, a1) = (u32le(rs, p), u32le(rs, p + 4));
                let (c0, c1) = (u32le(bm, p + delta), u32le(bm, p + delta + 4));
                if is_rom_m(a0) && is_rom_m(c0) && (a0 >> 24) == (c0 >> 24) && a1 == c1 && a1 < 0x10000 {
                    match fmt_rom(ctx, a0, c0, funcs) {
                        RomFmt::T(a, b) => out.push(format!("    tile_anim_frame_v {a}, {b}, 0x{a1:X}")),
                        RomFmt::S(f) => out.push(format!("    tile_anim_frame {f}, 0x{a1:X}")),
                    }
                    p += 8;
                } else {
                    break;
                }
            }
            if out.len() >= 3 {
                runs.push((pos, p, out));
                pos = p;
                continue;
            }
        }

        // 4b. 8-byte {u32 val, rom_ptr} animated tile/palette stream
        if pos + 24 <= end {
            let mut p = pos;
            let mut out: Vec<String> = Vec::new();
            while p + 8 <= end {
                let (a0, a1) = (u32le(rs, p), u32le(rs, p + 4));
                let (c0, c1) = (u32le(bm, p + delta), u32le(bm, p + delta + 4));
                if a0 == c0 && !is_rom_m(a0) && is_rom_m(a1) && is_rom_m(c1) && (a1 >> 24) == (c1 >> 24) {
                    match fmt_rom(ctx, a1, c1, funcs) {
                        RomFmt::T(a, b) => out.push(format!("    anim_frame_v 0x{a0:08X}, {a}, {b}")),
                        RomFmt::S(f) => out.push(format!("    anim_frame 0x{a0:08X}, {f}")),
                    }
                    p += 8;
                } else {
                    break;
                }
            }
            if out.len() >= 3 {
                runs.push((pos, p, out));
                pos = p;
                continue;
            }
        }

        pos += 4;
    }
    runs
}

fn slice_eq(rs: &[u8], a: i64, bm: &[u8], b: i64, n: i64) -> bool {
    let (a, b, n) = (a as usize, b as usize, n as usize);
    // Python slices clamp at the end of the buffer.
    let x = &rs[a.min(rs.len())..(a + n).min(rs.len())];
    let y = &bm[b.min(bm.len())..(b + n).min(bm.len())];
    x == y
}

pub fn run_desc_tables(ctx: &Ctx) {
    let (rs, bm) = (&ctx.rs[..], &ctx.bm[..]);
    let mut funcs: HashSet<i64> = HashSet::new();
    let f = ctx.decomp.join("symbols/functions_rs.txt");
    if f.exists() {
        for line in read_text(&f).lines() {
            let s = line.trim();
            if !s.is_empty() && !s.starts_with('#') {
                funcs.insert(i64::from_str_radix(s.split_whitespace().next().unwrap(), 16).unwrap());
            }
        }
    }
    let (mut tot_tables, mut tot_bytes) = (0i64, 0i64);
    for seg in DESC_SEGS {
        let path = ctx.asm_path(seg);
        let text = read_text(&path);
        let lines: Vec<&str> = text.lines().collect();
        let head: String = lines.iter().take(20).cloned().collect::<Vec<_>>().join("\n");
        let delta = seg_delta_of(&head).unwrap_or(0);
        let mut has_inc = lines.iter().take(25).any(|l| l.contains("desc_macros.inc"));

        let mut out_lines: Vec<String> = Vec::new();
        let mut depth = 0i32;
        let (mut seg_tables, mut seg_bytes) = (0i64, 0i64);
        let mut need_inc = false;

        for &line in &lines {
            let st = line.trim();
            vb_update(st, &mut depth);
            if depth == 0 {
                if let Some((indent, off, sz)) = match_incrom(line) {
                    if seg == "code_10" && off >= AUDIO_TAIL_OFF {
                        out_lines.push(line.to_string());
                        continue;
                    }
                    let runs = scan_incrom(ctx, off, sz, delta, &funcs);
                    if !runs.is_empty() {
                        let mut cur = off;
                        let end = off + sz;
                        for (r0, r1, rlines) in runs {
                            if r0 > cur {
                                out_lines.push(format!("{indent}incrom 0x{cur:X}, 0x{:X}", r0 - cur));
                            }
                            let any_v = rlines.iter().any(|l| {
                                l.contains("_v ")
                                    || l.contains("dma_desc")
                                    || l.contains("anim_frame")
                                    || l.contains("tile_anim_frame")
                            });
                            out_lines.extend(rlines);
                            cur = r1;
                            seg_tables += 1;
                            seg_bytes += r1 - r0;
                            if any_v {
                                need_inc = true;
                            }
                        }
                        if cur < end {
                            out_lines.push(format!("{indent}incrom 0x{cur:X}, 0x{:X}", end - cur));
                        }
                        continue;
                    }
                }
            }
            out_lines.push(line.to_string());
        }

        if seg_tables > 0 && need_inc && !has_inc {
            let lim = out_lines.len().min(25);
            for i in 0..lim {
                if out_lines[i].trim() == ".thumb" {
                    out_lines.insert(i + 1, "    .include \"desc_macros.inc\"".to_string());
                    break;
                }
            }
            has_inc = true;
        }

        // Second pass: anim_end / anim_hdr edges
        let mut out2: Vec<String> = Vec::new();
        depth = 0;
        let (mut edge_tables, mut edge_bytes) = (0i64, 0i64);
        for idx in 0..out_lines.len() {
            let line = &out_lines[idx];
            let st = line.trim();
            vb_update(st, &mut depth);
            if depth == 0 {
                if let Some((indent, off, sz)) = match_incrom(line) {
                    if !(seg == "code_10" && off >= AUDIO_TAIL_OFF) {
                        let prev_s = if idx > 0 { out_lines[idx - 1].trim() } else { "" };
                        let next_s = if idx + 1 < out_lines.len() { out_lines[idx + 1].trim() } else { "" };
                        let mut cur_off = off;
                        let mut cur_end = off + sz;
                        let mut lead: Vec<String> = Vec::new();
                        let mut trail: Vec<String> = Vec::new();
                        if prev_s.contains("anim_frame")
                            && (cur_end - cur_off) >= 8
                            && cur_off % 4 == 0
                            && slice_eq(rs, cur_off, bm, cur_off + delta, 8)
                        {
                            let (w0, w1) = (u32le(rs, cur_off), u32le(rs, cur_off + 4));
                            if w0 < 0x10000 && (w1 == 0 || w1 == 1) {
                                lead.push(format!("{indent}anim_end 0x{w0:X}, {w1}"));
                                cur_off += 8;
                                edge_tables += 1;
                                edge_bytes += 8;
                            }
                        }
                        if next_s.contains("anim_frame") && (cur_end - cur_off) >= 8 && cur_end % 4 == 0 {
                            let h_off = cur_end - 8;
                            if slice_eq(rs, h_off, bm, h_off + delta, 8) {
                                let (w0, w1) = (u32le(rs, h_off), u32le(rs, h_off + 4));
                                if is_ram(w0) && 0 < w1 && w1 <= 0x4000 {
                                    trail.push(format!("{indent}anim_hdr 0x{w0:08X}, 0x{w1:X}"));
                                    cur_end -= 8;
                                    edge_tables += 1;
                                    edge_bytes += 8;
                                }
                            }
                        }
                        if !lead.is_empty() || !trail.is_empty() {
                            out2.extend(lead);
                            if cur_end > cur_off {
                                out2.push(format!("{indent}incrom 0x{cur_off:X}, 0x{:X}", cur_end - cur_off));
                            }
                            out2.extend(trail);
                            need_inc = true;
                            continue;
                        }
                    }
                }
            }
            out2.push(line.clone());
        }

        if seg_tables > 0 || edge_tables > 0 {
            if need_inc && !has_inc {
                let lim = out2.len().min(25);
                for i in 0..lim {
                    if out2[i].trim() == ".thumb" {
                        out2.insert(i + 1, "    .include \"desc_macros.inc\"".to_string());
                        break;
                    }
                }
            }
            write_text(&path, &join_nl(&out2));
        }
        seg_tables += edge_tables;
        seg_bytes += edge_bytes;
        println!("{:<8}: emitted {:4} desc tables ({:5} bytes)", seg, seg_tables, seg_bytes);
        tot_tables += seg_tables;
        tot_bytes += seg_bytes;
    }
    println!("TOTAL emitted: {tot_tables} desc tables, {tot_bytes} bytes");
}

// =========================================================================================
// coverage.py

/// `^\s*incrom\s+0x[0-9A-Fa-f]+\s*,\s*0x([0-9A-Fa-f]+)\b`
fn coverage_incrom(line: &str) -> Option<i64> {
    let b = line.as_bytes();
    let mut i = 0;
    while i < b.len() && is_ws(b[i]) {
        i += 1;
    }
    if !line[i..].starts_with("incrom") {
        return None;
    }
    i += 6;
    let s = i;
    while i < b.len() && is_ws(b[i]) {
        i += 1;
    }
    if i == s || !line[i..].starts_with("0x") {
        return None;
    }
    let (h0, h1) = hex_run(b, i + 2);
    if h0 == h1 {
        return None;
    }
    i = h1;
    while i < b.len() && is_ws(b[i]) {
        i += 1;
    }
    if i >= b.len() || b[i] != b',' {
        return None;
    }
    i += 1;
    while i < b.len() && is_ws(b[i]) {
        i += 1;
    }
    if !line[i..].starts_with("0x") {
        return None;
    }
    let (g0, g1) = hex_run(b, i + 2);
    if g0 == g1 {
        return None;
    }
    // `\b` after the digits: next char must not be a word char
    if g1 < b.len() && is_word(b[g1]) {
        return None;
    }
    Some(parse_hex(&b[g0..g1]))
}

/// merge_bm.active_lines
fn active_lines(text: &str, version: &str) -> Vec<String> {
    let want = version.to_uppercase();
    let mut out = Vec::new();
    let mut stack: Vec<bool> = Vec::new();
    for line in text.lines() {
        let s = line.trim();
        // ^\s*\.if\s+VERSION_(RS|BM)\b
        let mut m: Option<bool> = None;
        if let Some(r) = s.strip_prefix(".if") {
            let rb = r.as_bytes();
            let mut k = 0;
            while k < rb.len() && is_ws(rb[k]) {
                k += 1;
            }
            if k > 0 && r[k..].starts_with("VERSION_") {
                let t = &r[k + 8..];
                for v in ["RS", "BM"] {
                    if t.starts_with(v) && (t.len() == v.len() || !is_word(t.as_bytes()[v.len()])) {
                        m = Some(v == want);
                        break;
                    }
                }
            }
        }
        if let Some(b) = m {
            stack.push(b);
        } else if s.starts_with(".else") && !stack.is_empty() {
            let l = stack.len() - 1;
            stack[l] = !stack[l];
        } else if s.starts_with(".endif") && !stack.is_empty() {
            stack.pop();
        } else if stack.iter().all(|&x| x) {
            out.push(line.to_string());
        }
    }
    out
}

fn coverage_asset(line: &str) -> Option<i64> {
    let t = line.trim_start();
    if !t.starts_with(".incbin") {
        return None;
    }
    let idx = t.find("@ asset ")?;
    let rest = &t[idx + 8..];
    let mut parts = rest.split_whitespace();
    let kind = parts.next()?;
    if !matches!(kind, "bg_tilemap" | "tiles_4bpp" | "palette" | "text") {
        return None;
    }
    let sz_tok = parts.next()?;
    let hex = sz_tok.strip_prefix("0x").or_else(|| sz_tok.strip_prefix("0X"))?;
    i64::from_str_radix(hex, 16).ok()
}

pub fn run_coverage(ctx: &Ctx, version: &str) {
    if version != "rs" && version != "bm" {
        die("usage: coverage.py [rs|bm]");
    }
    let segs = parse_segments(&read_text(&ctx.decomp.join(format!("config/segments_{version}.toml"))));
    let mut rows: Vec<(String, i64, i64, i64, i64)> = Vec::new();
    for (name, start, end, kind) in segs {
        if kind != "code" {
            continue;
        }
        let view = ctx.decomp.join("asm").join(version).join(format!("{name}.s"));
        let path = if version != "rs" && view.exists() { view } else { ctx.asm_path(&name) };
        if !path.exists() {
            die(&format!("missing generated source: asm/{}", path.strip_prefix(ctx.decomp.join("asm")).unwrap().display()));
        }
        let total = end - start;
        let mut opaque = 0;
        let mut extracted = 0;
        for l in active_lines(&read_text(&path), version) {
            if let Some(n) = coverage_incrom(&l) {
                opaque += n;
            } else if let Some(n) = coverage_asset(&l) {
                extracted += n;
            }
        }
        if extracted + opaque > total {
            die(&format!("incrom+asset ranges exceed {name} by {:#x} bytes", extracted + opaque - total));
        }
        let source = total - extracted - opaque;
        rows.push((name, total, source, extracted, opaque));
    }
    println!("{} code ownership (source / extracted / opaque)", version.to_uppercase());
    println!("{:<12} {:>10} {:>10} {:>10} {:>10} {:>8}", "segment", "total", "source", "extracted", "opaque", "cov %");
    for (name, total, source, extracted, opaque) in &rows {
        let cov = (*source + *extracted) as f64 / *total as f64 * 100.0;
        println!(
            "{:<12} {:10} {:10} {:10} {:10} {:7.1}%",
            name, total, source, extracted, opaque, cov
        );
    }
    let total: i64 = rows.iter().map(|r| r.1).sum();
    let source: i64 = rows.iter().map(|r| r.2).sum();
    let extracted: i64 = rows.iter().map(|r| r.3).sum();
    let opaque: i64 = rows.iter().map(|r| r.4).sum();
    let cov = (source + extracted) as f64 / total as f64 * 100.0;
    println!(
        "{:<12} {:10} {:10} {:10} {:10} {:7.1}%",
        "TOTAL", total, source, extracted, opaque, cov
    );
}

pub fn run_emit_assets(ctx: &Ctx) {
    let man_path = ctx.decomp.join("assets/manifest.toml");
    if !man_path.exists() {
        return;
    }
    let text = read_text(&man_path);
    // Map (segment, offset, size) -> (name, kind) for shared round-trip entries
    let mut by_seg: HashMap<String, HashMap<(u32, u32), (String, String)>> = HashMap::new();
    let mut name = String::new();
    let mut kind = String::new();
    let mut seg = String::new();
    let mut off: Option<u32> = None;
    let mut size: Option<u32> = None;
    let mut ver: Option<String> = None;

    let flush = |by_seg: &mut HashMap<String, HashMap<(u32, u32), (String, String)>>,
                 name: &str, kind: &str, seg: &str, off: Option<u32>, size: Option<u32>, ver: &Option<String>| {
        if !name.is_empty()
            && !seg.is_empty()
            && ver.is_none()
            && matches!(kind, "bg_tilemap" | "tiles_4bpp" | "palette" | "text")
        {
            if let (Some(o), Some(sz)) = (off, size) {
                by_seg
                    .entry(seg.to_string())
                    .or_default()
                    .insert((o, sz), (name.to_string(), kind.to_string()));
            }
        }
    };

    for raw in text.lines() {
        let line = raw.split('#').next().unwrap_or("").trim();
        if line.is_empty() {
            continue;
        }
        if line == "[[asset]]" {
            flush(&mut by_seg, &name, &kind, &seg, off, size, &ver);
            name.clear();
            kind.clear();
            seg.clear();
            off = None;
            size = None;
            ver = None;
            continue;
        }
        if let Some((k, v)) = line.split_once('=') {
            let k = k.trim();
            let v = v.trim().trim_matches('"');
            match k {
                "name" => name = v.to_string(),
                "kind" => kind = v.to_string(),
                "segment" => seg = v.to_string(),
                "version" => ver = Some(v.to_string()),
                "offset" => {
                    let h = v.strip_prefix("0x").or_else(|| v.strip_prefix("0X"));
                    off = h.and_then(|s| u32::from_str_radix(s, 16).ok()).or_else(|| v.parse().ok());
                }
                "size" => {
                    let h = v.strip_prefix("0x").or_else(|| v.strip_prefix("0X"));
                    size = h.and_then(|s| u32::from_str_radix(s, 16).ok()).or_else(|| v.parse().ok());
                }
                _ => {}
            }
        }
    }
    flush(&mut by_seg, &name, &kind, &seg, off, size, &ver);

    let mut total_replaced = 0usize;
    let mut segs: Vec<String> = by_seg.keys().cloned().collect();
    segs.sort();
    for s in segs {
        let map = &by_seg[&s];
        let path = ctx.asm_path(&s);
        if !path.exists() {
            continue;
        }
        let orig = read_text(&path);
        let mut changed = false;
        let mut out_lines: Vec<String> = Vec::new();
        for line in orig.lines() {
            let t = line.trim_start();
            if let Some(rest) = t.strip_prefix("incrom ") {
                let indent = &line[..line.len() - t.len()];
                let mut parts = rest.split(',');
                if let (Some(a), Some(b)) = (parts.next(), parts.next()) {
                    let a_tok = a.trim().strip_prefix("0x").or_else(|| a.trim().strip_prefix("0X"));
                    let b_tok = b.trim().split_whitespace().next().and_then(|x| x.strip_prefix("0x").or_else(|| x.strip_prefix("0X")));
                    if let (Some(ah), Some(bh)) = (a_tok, b_tok) {
                        if let (Ok(o), Ok(sz)) = (u32::from_str_radix(ah, 16), u32::from_str_radix(bh, 16)) {
                            if let Some((aname, akind)) = map.get(&(o, sz)) {
                                out_lines.push(format!("{indent}.incbin \"{aname}.bin\"   @ asset {akind} 0x{sz:x}"));
                                changed = true;
                                total_replaced += 1;
                                continue;
                            }
                        }
                    }
                }
            }
            out_lines.push(line.to_string());
        }
        if changed {
            let mut joined = out_lines.join("\n");
            joined.push('\n');
            std::fs::write(&path, joined).unwrap();
        }
    }
    println!("emit_assets: replaced {total_replaced} incrom line(s) with extracted .incbin");
}
