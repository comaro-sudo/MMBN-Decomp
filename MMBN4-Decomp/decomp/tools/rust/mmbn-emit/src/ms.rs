//! Port of tools/emit_map_scripts.py.

use crate::common::*;
use crate::specs::ms_spec;

pub const TARGET_SEGS: [(&str, i64, i64, i64); 5] = [
    ("code_04", 0x0804F21C, 0x0805CF5C, 0x0C),
    ("code_04b", 0x0805CF5C, 0x080612C8, 0x18),
    ("code_04c", 0x080612C8, 0x0806765C, 0x14),
    ("code_04d", 0x0806765C, 0x080711E4, 0x0C),
    ("code_05", 0x080711E4, 0x08094758, 0x0C),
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
    let (mut sz, p, b, term) = ms_spec(op)?;
    let mut ptrs = p.to_vec();
    let mut branches = b.to_vec();
    if op == 0x36 {
        if rom[(off + 1) as usize] == 1 {
            sz = 2;
            ptrs = vec![];
            branches = vec![];
        } else {
            sz = 6;
            ptrs = vec![2];
            branches = vec![2];
        }
    } else if op == 0x3D {
        if rom[(off + 1) as usize] == 1 {
            sz = 3;
            ptrs = vec![];
            branches = vec![];
        } else {
            sz = 6;
            ptrs = vec![2];
            branches = vec![];
        }
    } else if op == 0x07 {
        return None;
    }
    Some(Info { op, sz, ptrs, branches, term })
}

fn format_u32_operand(ctx: &Ctx, rv: u32, bv: u32) -> Option<String> {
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

pub fn format_instr(ctx: &Ctx, addr: i64, d: i64) -> Option<(i64, String)> {
    let (rs, bm) = (&ctx.rs[..], &ctx.bm[..]);
    let info = decode_one(rs, addr)?;
    let (op, sz) = (info.op, info.sz);
    let ro = addr - BASE;
    let bo = addr + d - BASE;
    if bm[bo as usize] != op {
        return None;
    }
    let flag_op = matches!(op, 0x03 | 0x04 | 0x05 | 0x06 | 0x1C | 0x1D | 0x1E | 0x1F);
    for i in 0..sz {
        let in_ptr = info.ptrs.iter().any(|&po| i >= po && i < po + 4);
        let in_flag = flag_op && (i == 2 || i == 3);
        if !in_ptr && !in_flag && rs[(ro + i) as usize] != bm[(bo + i) as usize] {
            return None;
        }
    }
    let mut fl = String::new();
    if flag_op {
        let rf = u16le(rs, ro + 2) as i64;
        let bf = u16le(bm, bo + 2) as i64;
        fl = if rf == bf {
            format!("0x{rf:04X}")
        } else {
            format!("0x{rf:04X}+0x{:X}*VERSION_BM", (bf - rf) & 0xFFFF)
        };
        if bf < rf {
            fl = format!("0x{rf:04X}-0x{:X}*VERSION_BM", rf - bf);
        }
    }
    let mut p_strs: Vec<(i64, String)> = Vec::new();
    for &po in &info.ptrs {
        let rv = u32le(rs, ro + po);
        let bv = u32le(bm, bo + po);
        p_strs.push((po, format_u32_operand(ctx, rv, bv)?));
    }
    let p = |k: i64| -> &str { &p_strs.iter().find(|x| x.0 == k).unwrap().1 };
    let b = |k: i64| rs[(ro + k) as usize];
    let h = |k: i64| u16le(rs, ro + k);

    let line = match op {
        0x00 => "    ms_end".to_string(),
        0x01 => format!("    ms_jump {}", p(1)),
        0x02 => format!("    cs_range 0x{:02X}, 0x{:02X}, {}", b(1), b(2), p(3)),
        0x03 => format!("    ms_jump_if_flag_set 0x{:02X}, {}, {}", b(1), fl, p(4)),
        0x04 => format!("    ms_jump_if_flag_clear 0x{:02X}, {}, {}", b(1), fl, p(4)),
        0x05 => format!("    ms_jump_if_flag2_set 0x{:02X}, {}, {}", b(1), fl, p(4)),
        0x06 => format!("    ms_jump_if_flag2_clear 0x{:02X}, {}, {}", b(1), fl, p(4)),
        0x08 => format!("    ms_jump_if_item 0x{:02X}, 0x{:02X}, 0x{:02X}, {}", b(1), b(2), b(3), p(4)),
        0x09 => format!(
            "    ms_jump_if_chip 0x{:04X}, 0x{:02X}, 0x{:02X}, 0x{:02X}, {}",
            h(1),
            b(3),
            b(4),
            b(5),
            p(6)
        ),
        0x0A..=0x11 => format!("    ms_jump_if_u8 0x{:02X}, 0x{:02X}, {}", op, b(1), p(2)),
        0x12..=0x15 => format!("    ms_jump_if_u16 0x{:02X}, 0x{:04X}, {}", op, h(1), p(3)),
        0x16 => format!("    ms_jump_if_u8_pair 0x16, 0x{:02X}, 0x{:02X}, {}", b(1), b(2), p(3)),
        0x17 | 0x18 | 0x19 | 0x20 | 0x21 | 0x29 | 0x2A => format!("    ms_ptr 0x{:02X}, {}", op, p(1)),
        0x1A | 0x31 => format!("    ms_u8x3 0x{:02X}, 0x{:02X}, 0x{:02X}, 0x{:02X}", op, b(1), b(2), b(3)),
        0x1B | 0x27 | 0x28 | 0x2F | 0x32 => format!("    ms_u8x2 0x{:02X}, 0x{:02X}, 0x{:02X}", op, b(1), b(2)),
        0x1C => format!("    ms_set_flag 0x{:02X}, {}", b(1), fl),
        0x1D => format!("    ms_clear_flag 0x{:02X}, {}", b(1), fl),
        0x1E => format!("    ms_set_flag2 0x{:02X}, {}", b(1), fl),
        0x1F => format!("    ms_clear_flag2 0x{:02X}, {}", b(1), fl),
        0x22 => format!("    ms_set_ptr_pair {}, {}", p(1), p(5)),
        0x23 => format!("    ms_start_cutscene {}, {}", p(1), p(5)),
        0x24 => format!("    ms_write_u8 {}, 0x{:02X}", p(1), b(5)),
        0x25 => format!("    ms_write_u16 {}, 0x{:04X}", p(1), h(5)),
        0x26 => format!("    ms_write_u32 {}, {}", p(1), p(5)),
        0x2B | 0x33 | 0x37 => format!("    ms_u8 0x{:02X}, 0x{:02X}", op, b(1)),
        0x2C | 0x2D | 0x3F => format!("    ms_u16 0x{:02X}, 0x{:04X}", op, h(1)),
        0x2E => format!("    ms_u16_u8x2 0x2E, 0x{:04X}, 0x{:02X}, 0x{:02X}", h(1), b(3), b(4)),
        0x30 | 0x35 | 0x38 | 0x39 | 0x3A | 0x3B | 0x3C => format!("    ms_op 0x{:02X}", op),
        0x34 => format!("    ms_ptr3 0x34, {}, {}, {}", p(1), p(5), p(9)),
        0x36 => {
            if b(1) == 1 {
                "    ms_clear_cont".to_string()
            } else {
                format!("    ms_set_cont 0x{:02X}, {}", b(1), p(2))
            }
        }
        0x3D => {
            if b(1) == 1 {
                format!("    ms_3d_u8 0x{:02X}", b(2))
            } else {
                format!("    ms_3d_ptr 0x{:02X}, {}", b(1), p(2))
            }
        }
        0x3E => format!("    ms_u16_u8 0x3E, 0x{:04X}, 0x{:02X}", h(1), b(3)),
        _ => return None,
    };
    Some((sz, line))
}

pub fn is_term(ctx: &Ctx, a: i64) -> bool {
    decode_one(&ctx.rs, a).map(|i| i.term).unwrap_or(false)
}

// ---- helpers for the seed scan ---------------------------------------------------------

/// `\b(?:dat_|unk_)([0-9A-Fa-f]{8})` first hit at or after `from`; returns (addr, end).
fn find_dat_unk(b: &[u8], from: usize) -> Option<(i64, usize)> {
    let mut i = from;
    while i + 12 <= b.len() {
        if (b[i..].starts_with(b"dat_") || b[i..].starts_with(b"unk_"))
            && (i == 0 || !is_word(b[i - 1]))
            && b[i + 4..i + 12].iter().all(|&c| is_hex(c))
        {
            return Some((parse_hex(&b[i + 4..i + 12]), i + 12));
        }
        i += 1;
    }
    None
}

/// Seeds of regex 1: `\b(?:cs_|ms_)\w+\b.*?\b(?:dat_|unk_)([0-9A-Fa-f]{8})` on one line.
fn seeds_re1_line(line: &str, out: &mut Vec<i64>) {
    let b = line.as_bytes();
    let mut pos = 0usize;
    while pos + 4 <= b.len() {
        // find a word start with cs_ / ms_ followed by at least one \w
        let mut s = pos;
        let mut found = None;
        while s + 4 <= b.len() {
            if (b[s..].starts_with(b"cs_") || b[s..].starts_with(b"ms_"))
                && ws_before_ok(b, s)
                && is_word(b[s + 3])
            {
                found = Some(s);
                break;
            }
            s += 1;
        }
        let Some(s) = found else { return };
        let mut e = s + 3;
        while e < b.len() && is_word(b[e]) {
            e += 1;
        }
        match find_dat_unk(b, e) {
            Some((a, end)) => {
                out.push(a);
                pos = end;
            }
            None => return,
        }
    }
}

/// Seeds of regex 2: `\bcs_(?:range|jump)\b.*?0x([0-9A-Fa-f]{8})` on one line.
fn seeds_re2_line(line: &str, out: &mut Vec<i64>) {
    let b = line.as_bytes();
    let mut pos = 0usize;
    loop {
        let mut s = pos;
        let mut e = None;
        while s + 8 <= b.len() {
            if b[s..].starts_with(b"cs_") && ws_before_ok(b, s) {
                for name in [&b"range"[..], &b"jump"[..]] {
                    let end = s + 3 + name.len();
                    if b[s + 3..].starts_with(name) && (end >= b.len() || !is_word(b[end])) {
                        e = Some(end);
                        break;
                    }
                }
                if e.is_some() {
                    break;
                }
            }
            s += 1;
        }
        let Some(e) = e else { return };
        let mut i = e;
        let mut hit = None;
        while i + 10 <= b.len() {
            if b[i] == b'0' && b[i + 1] == b'x' && b[i + 2..i + 10].iter().all(|&c| is_hex(c)) {
                hit = Some((parse_hex(&b[i + 2..i + 10]), i + 10));
                break;
            }
            i += 1;
        }
        match hit {
            Some((a, end)) => {
                out.push(a);
                pos = end;
            }
            None => return,
        }
    }
}

/// Seeds of regex 3: `\.(?:word|4byte)\s+(?:dat_|unk_)([0-9A-Fa-f]{8})` on the whole text.
fn seeds_re3(text: &str, out: &mut Vec<i64>) {
    let b = text.as_bytes();
    let mut i = 0usize;
    while i < b.len() {
        if b[i] == b'.' {
            let rest = &b[i + 1..];
            let kl = if rest.starts_with(b"word") {
                4
            } else if rest.starts_with(b"4byte") {
                5
            } else {
                0
            };
            if kl > 0 {
                let mut j = i + 1 + kl;
                let s = j;
                while j < b.len() && is_ws(b[j]) {
                    j += 1;
                }
                if j > s
                    && j + 12 <= b.len()
                    && (b[j..].starts_with(b"dat_") || b[j..].starts_with(b"unk_"))
                    && b[j + 4..j + 12].iter().all(|&c| is_hex(c))
                {
                    out.push(parse_hex(&b[j + 4..j + 12]));
                    i = j + 12;
                    continue;
                }
            }
        }
        i += 1;
    }
}

pub fn run(ctx: &Ctx) {
    let rs = &ctx.rs[..];
    let mut seeds: std::collections::BTreeSet<i64> = Default::default();
    for (seg_name, _, _, _) in TARGET_SEGS {
        let txt = read_text(&ctx.asm_path(seg_name));
        let mut v = Vec::new();
        for line in txt.split('\n') {
            seeds_re1_line(line, &mut v);
        }
        for a in v.drain(..) {
            if in_target(a).is_some() {
                seeds.insert(a);
            }
        }
        for line in txt.split('\n') {
            seeds_re2_line(line, &mut v);
        }
        for a in v.drain(..) {
            if in_target(a).is_some() {
                seeds.insert(a);
            }
        }
        seeds_re3(&txt, &mut v);
        for a in v.drain(..) {
            if in_target(a).is_some() {
                seeds.insert(a);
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
            let Some(info) = decode_one(rs, cur) else {
                ok = false;
                break;
            };
            for &bo in &info.branches {
                let tgt = u32le(rs, cur - BASE + bo) as i64;
                if !(0x0804F21C <= tgt && tgt < 0x08094758) {
                    ok = false;
                    break;
                }
            }
            if !ok {
                break;
            }
            for &bo in &info.branches {
                let tgt = u32le(rs, cur - BASE + bo) as i64;
                if !visited.contains(tgt) {
                    queue.push(tgt);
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
                break;
            }
        }
        if ok && all_fmt_ok && !decoded.is_empty() {
            let b_start = decoded[0].0;
            let last = decoded.last().unwrap();
            let b_end = last.0 + last.1;
            if in_shared_incrom(&shared, b_start, b_end) {
                for (a, sz, _) in &decoded {
                    for x in *a..*a + *sz {
                        visited.insert(x);
                    }
                }
                let idx = TARGET_SEGS.iter().position(|s| s.0 == seg_name).unwrap();
                blocks_by_seg[idx].push((b_start, b_end, decoded.into_iter().map(|x| x.2).collect()));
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
        let (out, sb, sby) = splice_blocks(&lines, &blocks, "map script", None);
        if sb > 0 {
            write_text(&path, &join_nl(&out));
        }
        println!("{:<8}: emitted {:4} script blocks ({:5} bytes)", seg_name, sb, sby);
        tb += sb;
        tby += sby;
    }
    println!("TOTAL emitted: {tb} script blocks, {tby} bytes");
}
