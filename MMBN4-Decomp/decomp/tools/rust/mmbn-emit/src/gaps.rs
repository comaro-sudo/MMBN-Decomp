//! Port of tools/emit_script_gaps.py.

use crate::common::*;
use crate::{csc, ms, npc};

#[derive(Clone, Copy)]
enum Fam {
    Csc,
    Ms,
    Npc,
}

impl Fam {
    fn name(self) -> &'static str {
        match self {
            Fam::Csc => "cutscene",
            Fam::Ms => "map",
            Fam::Npc => "npc",
        }
    }
    fn in_target(self, a: i64) -> Option<(&'static str, i64)> {
        match self {
            Fam::Csc => csc::in_target(a),
            Fam::Ms => ms::in_target(a),
            Fam::Npc => npc::in_target(a),
        }
    }
    fn format_instr(self, ctx: &Ctx, a: i64, d: i64) -> Option<(i64, String)> {
        match self {
            Fam::Csc => csc::format_instr(ctx, a, d),
            Fam::Ms => ms::format_instr(ctx, a, d),
            Fam::Npc => npc::format_instr(ctx, a, d),
        }
    }
    fn is_term(self, ctx: &Ctx, a: i64) -> bool {
        match self {
            Fam::Csc => csc::is_term(ctx, a),
            Fam::Ms => ms::is_term(ctx, a),
            Fam::Npc => npc::is_term(ctx, a),
        }
    }
}

/// `s` starts with `name` followed by a word boundary (`\b`).
fn word_prefix(s: &str, name: &str) -> Option<usize> {
    if s.starts_with(name) {
        let n = name.len();
        if n >= s.len() || !is_word(s.as_bytes()[n]) {
            return Some(n);
        }
    }
    None
}

fn prev_matches(fam: Fam, s: &str) -> bool {
    match fam {
        Fam::Csc => {
            for n in ["csc_end", "csc_end_alt", "csc_jump", "csc_thread_end"] {
                if word_prefix(s, n).is_some() {
                    return true;
                }
            }
            // ^csc_ptr[23]\s+0x39\b
            for n in ["csc_ptr2", "csc_ptr3"] {
                if let Some(rest) = s.strip_prefix(n) {
                    let rb = rest.as_bytes();
                    let mut k = 0;
                    while k < rb.len() && is_ws(rb[k]) {
                        k += 1;
                    }
                    if k > 0 && word_prefix(&rest[k..], "0x39").is_some() {
                        return true;
                    }
                }
            }
            false
        }
        Fam::Ms => word_prefix(s, "ms_end").is_some(),
        Fam::Npc => ["npc_call", "npc_call_ex", "npc_hide", "npc_jump"]
            .iter()
            .any(|n| word_prefix(s, n).is_some()),
    }
}

/// `^(?:dat|sub)_[0-9A-F]{8}(?:_bm)?:`
fn is_label(s: &str) -> bool {
    let b = s.as_bytes();
    if !(s.starts_with("dat_") || s.starts_with("sub_")) || b.len() < 13 {
        return false;
    }
    if !b[4..12].iter().all(|&c| c.is_ascii_digit() || (b'A'..=b'F').contains(&c)) {
        return false;
    }
    b[12] == b':' || (s[12..].starts_with("_bm") && b.len() > 15 && b[15] == b':')
}

/// `^\s*incrom\s+0x([0-9A-Fa-f]+),\s*0x([0-9A-Fa-f]+)\s*$`
fn match_gap_incrom(line: &str) -> Option<(i64, i64)> {
    let (_, off, sz, end) = match_incrom_end(line)?;
    if !line[end..].bytes().all(is_ws) {
        return None;
    }
    Some((off, sz))
}

fn decode_gap(ctx: &Ctx, fam: Fam, start: i64, end: i64, d: i64) -> Option<Vec<String>> {
    let (rs, bm) = (&ctx.rs[..], &ctx.bm[..]);
    let mut out: Vec<String> = Vec::new();
    let mut p = start;
    let mut ops = 0;
    let mut body = 0;
    let mut last_term_end: Option<i64> = None;
    while p < end {
        let Some((sz, line)) = fam.format_instr(ctx, p, d) else { break };
        if p + sz > end {
            break;
        }
        out.push(line);
        ops += 1;
        let t = fam.is_term(ctx, p);
        if !t {
            body += 1;
        } else if body == 0 {
            return None;
        } else {
            body = 0;
        }
        p += sz;
        if t {
            last_term_end = Some(p);
            let rem = end - p;
            if 0 < rem && rem <= 3 && end % 4 == 0 {
                let rs_pad = &rs[(p - BASE) as usize..(end - BASE) as usize];
                let bm_pad = &bm[(p - BASE + d) as usize..(end - BASE + d) as usize];
                if rs_pad == bm_pad && (rs_pad.iter().all(|&x| x == 0) || rs_pad.iter().all(|&x| x == 0xFF)) {
                    if ops >= 2 {
                        out.push(format!("    .fill {rem}, 1, 0x{:02X}   @ alignment padding", rs_pad[0]));
                        return Some(out);
                    }
                }
            }
            if p < end {
                out.push(format!("    @ gap-filled script (unreferenced) 0x{p:08X}"));
            }
        }
    }
    if ops < 2 || last_term_end != Some(end) {
        return None;
    }
    Some(out)
}

pub fn run(ctx: &Ctx) {
    let dry = std::env::var("DRY").map(|v| !v.is_empty()).unwrap_or(false);
    let fams = [Fam::Csc, Fam::Ms, Fam::Npc];
    let mut segs: Vec<&str> = Vec::new();
    for s in npc::TARGET_SEGS.iter().map(|s| s.0).chain(csc::TARGET_SEGS.iter().map(|s| s.0)).chain(ms::TARGET_SEGS.iter().map(|s| s.0)) {
        if !segs.contains(&s) {
            segs.push(s);
        }
    }
    segs.sort();
    let (mut total_b, mut total_n) = (0i64, 0i64);
    for seg in segs {
        let path = ctx.asm_path(seg);
        let text = read_text(&path);
        let lines: Vec<&str> = text.split('\n').collect();
        let mut out: Vec<String> = Vec::new();
        let mut depth = 0i32;
        let (mut got_b, mut got_n) = (0i64, 0i64);
        let mut prev = String::new();
        for l in lines {
            let s = l.trim();
            if s.starts_with(".if") {
                depth += 1;
            } else if s.starts_with(".endif") {
                depth -= 1;
            }
            let mut done = false;
            if depth == 0 {
                if let Some((off, n)) = match_gap_incrom(l) {
                    let (start, end) = (BASE + off, BASE + off + n);
                    if (2..=1024).contains(&n) {
                        for fam in fams {
                            if !prev_matches(fam, &prev) {
                                continue;
                            }
                            let Some((_, d)) = fam.in_target(start) else { continue };
                            if let Some(dec) = decode_gap(ctx, fam, start, end, d) {
                                out.push(format!("    @ gap-filled script (unreferenced) 0x{start:08X}, {}", fam.name()));
                                out.extend(dec);
                                got_b += n;
                                got_n += 1;
                                done = true;
                            }
                            break;
                        }
                    }
                }
            }
            if !done {
                out.push(l.to_string());
            }
            if !s.is_empty() && !s.starts_with('@') && !s.starts_with(".global") && !is_label(s) {
                prev = s.to_string();
            }
        }
        if got_n > 0 && !dry {
            write_text(&path, &out.join("\n"));
        }
        println!("{seg}: {got_n} gaps, {got_b} bytes");
        total_b += got_b;
        total_n += got_n;
    }
    println!("total: {total_n} gaps, {total_b} bytes");
}
