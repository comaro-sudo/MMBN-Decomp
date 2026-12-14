//! Port of tools/emit_cutscene_scripts.py.

use crate::common::*;
use crate::specs::cs_spec;

pub const TARGET_SEGS: [(&str, i64, i64, i64); 2] = [
    ("code_05", 0x080711E4, 0x08094758, 0x0C),
    ("code_06", 0x08094758, 0x080B01DE, 0x0C),
];

pub fn in_target(addr: i64) -> Option<(&'static str, i64)> {
    TARGET_SEGS.iter().find(|s| s.1 <= addr && addr < s.2).map(|s| (s.0, s.3))
}

pub struct Info {
    pub op: u8,
    pub sz: i64,
    pub ptrs: Vec<i64>,
    pub branches: Vec<i64>,
    pub term: bool,
}

pub fn decode_one(rom: &[u8], addr: i64) -> Option<Info> {
    let off = addr - BASE;
    let op = rom[off as usize];
    let (mut sz, p, b, mut term) = cs_spec(op)?;
    let mut ptrs = p.to_vec();
    let mut branches = b.to_vec();
    let b1 = rom.get((off + 1) as usize).copied().unwrap_or(0);
    match op {
        0x1A => match b1 {
            0 => {
                sz = 11;
                ptrs = vec![2, 6];
                branches = vec![6];
            }
            1 => {
                sz = 12;
                ptrs = vec![2, 6];
                branches = vec![6];
            }
            2 => {
                sz = 14;
                ptrs = vec![2, 6];
                branches = vec![6];
            }
            _ => return None,
        },
        0x36 => sz = if b1 == 0xFF { 3 } else { 2 },
        0x39 => {
            let (seg_lo, _) = in_target(addr)?;
            let seg = TARGET_SEGS.iter().find(|s| s.0 == seg_lo).unwrap();
            let (seg_start, seg_hi) = (seg.1, seg.2);
            ptrs = vec![];
            let mut min_fwd = seg_hi;
            for k in 0..8i64 {
                let pos = addr + 1 + 4 * k;
                if pos >= min_fwd || pos + 4 > seg_hi {
                    break;
                }
                let v = u32le(rom, pos - BASE) as i64;
                if !(seg_start <= v && v < seg_hi && (v - addr).abs() <= 0x4000) {
                    break;
                }
                if v > addr && v < min_fwd {
                    min_fwd = v;
                }
                ptrs.push(1 + 4 * k);
            }
            if ptrs.len() < 2 || ptrs.len() > 3 {
                return None;
            }
            sz = 1 + 4 * ptrs.len() as i64;
            branches = ptrs.clone();
            term = true;
        }
        0x41 => sz = if b1 == 0 { 5 } else if b1 == 1 { 2 } else { 6 },
        0x42 => sz = if b1 == 1 { 2 } else { 4 },
        0x45 => {
            let sub = b1 >> 4;
            match sub {
                0 | 1 => {
                    sz = 13;
                    ptrs = vec![9];
                }
                2 => {
                    sz = 14;
                    ptrs = vec![10];
                }
                3 | 4 => {
                    sz = 2;
                    ptrs = vec![];
                }
                _ => return None,
            }
        }
        0x46 => {
            if b1 == 1 {
                sz = 3;
                ptrs = vec![];
            } else if matches!(b1, 3 | 4 | 5) {
                sz = 2;
                ptrs = vec![];
            } else {
                sz = 6;
                ptrs = vec![2];
            }
        }
        0x48 => {
            if b1 & 0x40 != 0 {
                sz = 2;
                ptrs = vec![];
            } else {
                sz = 7;
                ptrs = if b1 & 0x80 != 0 { vec![] } else { vec![3] };
            }
        }
        0x50 => {
            if b1 == 0 {
                sz = 6;
                ptrs = vec![2];
            } else {
                sz = 2;
                ptrs = vec![];
            }
        }
        _ => {
            if sz < 0 {
                return None;
            }
        }
    }
    Some(Info { op, sz, ptrs, branches, term })
}

enum Fmt {
    S(String),
    T(String, String),
}

fn format_u32(ctx: &Ctx, rv: u32, bv: u32) -> Option<Fmt> {
    let rvi = rv as i64;
    if BASE <= rvi && rvi < BASE + 0x80_0000 {
        if ctx.bm_value(rvi) == bv as i64 {
            return Some(Fmt::S(format!("dat_{rv:08X}")));
        }
        if rv == bv {
            return Some(Fmt::S(format!("0x{rv:08X}")));
        }
    }
    if rv == bv {
        return Some(Fmt::S(format!("0x{rv:08X}")));
    }
    let lo = |x: u32| 0x0800_0000 <= (x & 0x7FFF_FFFF) && (x & 0x7FFF_FFFF) < 0x0880_0000;
    if (rv >> 24) == (bv >> 24) && lo(rv) && lo(bv) {
        return Some(Fmt::T(format!("0x{rv:08X}"), format!("0x{bv:08X}")));
    }
    None
}

pub fn format_instr(ctx: &Ctx, addr: i64, d: i64) -> Option<(i64, String)> {
    let (rs, bm) = (&ctx.rs[..], &ctx.bm[..]);
    let info = decode_one(rs, addr)?;
    let (op, sz) = (info.op, info.sz);
    let ro = addr - BASE;
    let bo = addr + d - BASE;
    if bm[bo as usize] != op {
        return None;
    }
    for i in 0..sz {
        let in_ptr = info.ptrs.iter().any(|&po| i >= po && i < po + 4);
        if !in_ptr && rs[(ro + i) as usize] != bm[(bo + i) as usize] {
            return None;
        }
    }
    let mut ps: Vec<(i64, Fmt)> = Vec::new();
    for &po in &info.ptrs {
        let rv = u32le(rs, ro + po);
        let bv = u32le(bm, bo + po);
        ps.push((po, format_u32(ctx, rv, bv)?));
    }
    let any_tuple = ps.iter().any(|x| matches!(x.1, Fmt::T(..)));
    let is_tuple = |k: i64| ps.iter().any(|x| x.0 == k && matches!(x.1, Fmt::T(..)));
    // for non-tuple use
    let p = |k: i64| -> String {
        match &ps.iter().find(|x| x.0 == k).unwrap().1 {
            Fmt::S(s) => s.clone(),
            Fmt::T(..) => unreachable!(),
        }
    };
    let b = |k: i64| rs[(ro + k) as usize];
    let h = |k: i64| u16le(rs, ro + k);
    let pt = &info.ptrs;

    match op {
        0x00 => return Some((1, "    csc_end".into())),
        0x01 => return Some((1, "    csc_end_alt".into())),
        0x10 => return Some((1, "    csc_thread_end".into())),
        0x11 => {
            if is_tuple(2) {
                return None;
            }
            return Some((6, format!("    csc_spawn 0x{:02X}, {}", b(1), p(2))));
        }
        0x14 => {
            if is_tuple(1) {
                return None;
            }
            return Some((5, format!("    csc_jump {}", p(1))));
        }
        0x1A => {
            if any_tuple {
                return None;
            }
            if sz == 11 {
                return Some((11, format!("    csc_1a_u8 {}, {}, 0x{:02X}", p(2), p(6), b(10))));
            }
            if sz == 12 {
                return Some((12, format!("    csc_1a_u16 {}, {}, 0x{:04X}", p(2), p(6), h(10))));
            }
            if sz == 14 {
                let v = u32le(rs, ro + 10);
                return Some((14, format!("    csc_1a_u32 {}, {}, 0x{:08X}", p(2), p(6), v)));
            }
        }
        0x45 => {
            if sz == 2 {
                return Some((2, format!("    csc_b1 0x45, 0x{:02X}", b(1))));
            }
            if any_tuple {
                return None;
            }
            if sz == 13 {
                return Some((
                    13,
                    format!(
                        "    csc_45_13 0x{:02X}, 0x{:02X}, 0x{:04X}, 0x{:04X}, 0x{:04X}, {}",
                        b(1),
                        b(2),
                        h(3),
                        h(5),
                        h(7),
                        p(9)
                    ),
                ));
            }
            if sz == 14 {
                return Some((
                    14,
                    format!(
                        "    csc_45_14 0x{:02X}, 0x{:02X}, 0x{:02X}, 0x{:04X}, 0x{:04X}, 0x{:04X}, {}",
                        b(1),
                        b(2),
                        b(3),
                        h(4),
                        h(6),
                        h(8),
                        p(10)
                    ),
                ));
            }
        }
        _ => {}
    }

    if pt.is_empty() {
        if sz == 1 {
            return Some((1, format!("    csc_op 0x{op:02X}")));
        }
        let args: Vec<String> = (1..sz).map(|i| format!("0x{:02X}", b(i))).collect();
        let args = args.join(", ");
        if matches!(sz, 2 | 3 | 4 | 5 | 6 | 10) {
            return Some((sz, format!("    csc_b{} 0x{op:02X}, {args}", sz - 1)));
        }
        return Some((sz, format!("    .byte 0x{op:02X}, {args}")));
    }

    if pt == &[1] {
        if sz == 5 {
            if let Fmt::T(r, bmv) = &ps[0].1 {
                return Some((5, format!("    csc_ptr_v 0x{op:02X}, {r}, {bmv}")));
            }
            return Some((5, format!("    csc_ptr 0x{op:02X}, {}", p(1))));
        }
        if is_tuple(1) {
            return None;
        }
        if sz == 6 {
            return Some((6, format!("    csc_ptr_b1 0x{op:02X}, {}, 0x{:02X}", p(1), b(5))));
        }
        if sz == 7 {
            return Some((7, format!("    csc_ptr_b2 0x{op:02X}, {}, 0x{:02X}, 0x{:02X}", p(1), b(5), b(6))));
        }
    }
    if pt == &[2] && sz == 6 {
        if let Fmt::T(r, bmv) = &ps[0].1 {
            return Some((6, format!("    csc_b1_ptr_v 0x{op:02X}, 0x{:02X}, {r}, {bmv}", b(1))));
        }
        return Some((6, format!("    csc_b1_ptr 0x{op:02X}, 0x{:02X}, {}", b(1), p(2))));
    }
    if any_tuple {
        return None;
    }
    if pt == &[3] && sz == 7 {
        return Some((7, format!("    csc_b2_ptr 0x{op:02X}, 0x{:02X}, 0x{:02X}, {}", b(1), b(2), p(3))));
    }
    if pt == &[4] && sz == 8 {
        return Some((
            8,
            format!("    csc_b3_ptr 0x{op:02X}, 0x{:02X}, 0x{:02X}, 0x{:02X}, {}", b(1), b(2), b(3), p(4)),
        ));
    }
    if pt == &[6] && sz == 10 {
        return Some((
            10,
            format!(
                "    csc_b5_ptr 0x{op:02X}, 0x{:02X}, 0x{:02X}, 0x{:02X}, 0x{:02X}, 0x{:02X}, {}",
                b(1),
                b(2),
                b(3),
                b(4),
                b(5),
                p(6)
            ),
        ));
    }
    if pt == &[1, 5] && sz == 9 {
        return Some((9, format!("    csc_ptr2 0x{op:02X}, {}, {}", p(1), p(5))));
    }
    if pt == &[1, 5, 9] && sz == 13 {
        return Some((13, format!("    csc_ptr3 0x{op:02X}, {}, {}, {}", p(1), p(5), p(9))));
    }
    None
}

pub fn is_term(ctx: &Ctx, a: i64) -> bool {
    decode_one(&ctx.rs, a).map(|i| i.term).unwrap_or(false)
}

/// `ms_start_cutscene\s+(?:dat_|0x)([0-9A-Fa-f]{8})` on the whole text.
fn direct_seeds_in(text: &str, out: &mut Vec<i64>) {
    let b = text.as_bytes();
    let key = b"ms_start_cutscene";
    let mut i = 0;
    while i + key.len() < b.len() {
        if b[i..].starts_with(key) {
            let mut j = i + key.len();
            let s = j;
            while j < b.len() && is_ws(b[j]) {
                j += 1;
            }
            if j > s {
                let k = if b[j..].starts_with(b"dat_") || b[j..].starts_with(b"0x") {
                    if b[j] == b'd' { 4 } else { 2 }
                } else {
                    0
                };
                if k > 0 && j + k + 8 <= b.len() && b[j + k..j + k + 8].iter().all(|&c| is_hex(c)) {
                    out.push(parse_hex(&b[j + k..j + k + 8]));
                    i = j + k + 8;
                    continue;
                }
            }
        }
        i += 1;
    }
}

/// `\bdat_([0-9A-Fa-f]{8})\b` on the whole text.
pub fn ref_seeds_in(b: &[u8], mut f: impl FnMut(i64)) {
    let mut i = 0;
    let n = b.len();
    while i + 12 <= n {
        if b[i] == b'd'
            && b[i..].starts_with(b"dat_")
            && (i == 0 || !is_word(b[i - 1]))
            && b[i + 4..i + 12].iter().all(|&c| is_hex(c))
            && (i + 12 == n || !is_word(b[i + 12]))
        {
            f(parse_hex(&b[i + 4..i + 12]));
            i += 12;
        } else {
            i += 1;
        }
    }
}

pub fn run(ctx: &Ctx) {
    let rs = &ctx.rs[..];
    let mut direct: std::collections::BTreeSet<i64> = Default::default();
    for s in ["code_04", "code_04b", "code_04c", "code_04d", "code_05"] {
        let txt = read_text(&ctx.asm_path(s));
        let mut v = Vec::new();
        direct_seeds_in(&txt, &mut v);
        for a in v {
            if in_target(a).is_some() {
                direct.insert(a);
            }
        }
    }
    let mut refs: std::collections::BTreeSet<i64> = Default::default();
    let mut files: Vec<_> = std::fs::read_dir(ctx.decomp.join("asm"))
        .unwrap_or_else(|e| die(&format!("asm dir: {e}")))
        .filter_map(|e| e.ok())
        .map(|e| e.path())
        .filter(|p| p.is_file() && p.extension().map(|x| x == "s").unwrap_or(false))
        .collect();
    files.sort();
    for p in files {
        let txt = read_text(&p);
        ref_seeds_in(txt.as_bytes(), |a| {
            if in_target(a).is_some() && !direct.contains(&a) {
                refs.insert(a);
            }
        });
    }

    let shared = collect_shared_incroms(ctx, &TARGET_SEGS);
    let mut visited = AddrSet::new();
    let mut seen_starts = StartSet::new();
    let mut queue: Vec<(i64, i32)> = direct.iter().map(|&a| (a, 1)).collect();
    queue.extend(refs.iter().map(|&a| (a, 2)));
    let mut blocks_by_seg: Vec<Vec<(i64, i64, Vec<String>)>> = vec![Vec::new(); TARGET_SEGS.len()];

    while let Some((start, min_ops)) = queue.pop() {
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
        let mut ended = false;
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
            let Some(info) = decode_one(rs, cur) else {
                ok = false;
                break;
            };
            for &bo in &info.branches {
                let tgt = u32le(rs, cur - BASE + bo) as i64;
                if !(0x080711E4 <= tgt && tgt < 0x080B01DE) {
                    ok = false;
                    break;
                }
            }
            if !ok {
                break;
            }
            for &bo in &info.branches {
                let tgt = u32le(rs, cur - BASE + bo) as i64;
                if !visited.contains(tgt) && !seen_starts.contains(&tgt) {
                    queue.push((tgt, min_ops));
                }
            }
            match format_instr(ctx, cur, d) {
                None => all_fmt_ok = false,
                Some((sz, line)) => {
                    if all_fmt_ok {
                        decoded.push((cur, sz, line));
                    }
                }
            }
            cur += info.sz;
            if info.term {
                ended = true;
                break;
            }
        }
        if ok && all_fmt_ok && decoded.len() as i32 >= min_ops && (min_ops < 2 || ended) {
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
        if blocks.is_empty() {
            continue;
        }
        blocks.sort_by_key(|b| b.0);
        let path = ctx.asm_path(seg_name);
        let text = read_text(&path);
        let lines: Vec<&str> = text.lines().collect();
        let (out, sb, sby) = splice_blocks(
            &lines,
            &blocks,
            "cutscene script",
            Some(("cutscene_macros.inc", "cutscene_macros.inc", 20)),
        );
        if sb > 0 {
            write_text(&path, &join_nl(&out));
        }
        println!("{:<8}: emitted {:4} cutscene blocks ({:5} bytes)", seg_name, sb, sby);
        tb += sb;
        tby += sby;
    }
    println!("TOTAL emitted: {tb} cutscene blocks, {tby} bytes");
}
