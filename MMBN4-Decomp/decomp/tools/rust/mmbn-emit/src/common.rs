//! Shared helpers for the generic emitters (port of the bits of merge_bm.py and the
//! regex/IO idioms the Python emitters use). Pure std.

use std::collections::HashSet;
use std::fs;
use std::path::{Path, PathBuf};

pub const BASE: i64 = 0x0800_0000;

pub fn die(msg: &str) -> ! {
    eprintln!("{msg}");
    std::process::exit(1);
}

pub fn is_ws(c: u8) -> bool {
    matches!(c, b' ' | b'\t' | b'\n' | b'\r' | 0x0b | 0x0c)
}

/// Python `\w` (ASCII word chars; any non-ASCII byte is treated as a word char).
pub fn is_word(c: u8) -> bool {
    c.is_ascii_alphanumeric() || c == b'_' || c >= 0x80
}

pub fn is_hex(c: u8) -> bool {
    c.is_ascii_hexdigit()
}

pub fn hex_run(b: &[u8], mut i: usize) -> (usize, usize) {
    let s = i;
    while i < b.len() && is_hex(b[i]) {
        i += 1;
    }
    (s, i)
}

pub fn parse_hex(b: &[u8]) -> i64 {
    i64::from_str_radix(std::str::from_utf8(b).unwrap(), 16).unwrap()
}

pub fn u32le(b: &[u8], off: i64) -> u32 {
    let o = off as usize;
    u32::from_le_bytes([b[o], b[o + 1], b[o + 2], b[o + 3]])
}

pub fn i32le(b: &[u8], off: i64) -> i32 {
    u32le(b, off) as i32
}

pub fn u16le(b: &[u8], off: i64) -> u16 {
    let o = off as usize;
    u16::from_le_bytes([b[o], b[o + 1]])
}

pub fn read_text(p: &Path) -> String {
    match fs::read(p) {
        Ok(v) => String::from_utf8(v).unwrap_or_else(|_| die(&format!("{}: not UTF-8", p.display()))),
        Err(e) => die(&format!("error reading {}: {e}", p.display())),
    }
}

pub fn write_text(p: &Path, s: &str) {
    if let Err(e) = fs::write(p, s) {
        die(&format!("error writing {}: {e}", p.display()));
    }
}

/// `"\n".join(lines) + "\n"`
pub fn join_nl(lines: &[String]) -> String {
    let mut s = lines.join("\n");
    s.push('\n');
    s
}

/// General incrom regex `^(\s*)incrom\s+0x([0-9A-Fa-f]+),\s*0x([0-9A-Fa-f]+)(.*)$`.
/// Returns (indent, offset, size).
pub fn match_incrom(line: &str) -> Option<(&str, i64, i64)> {
    match_incrom_end(line).map(|(a, b, c, _)| (a, b, c))
}

/// Like `match_incrom` but also returns the index just after the second number.
pub fn match_incrom_end(line: &str) -> Option<(&str, i64, i64, usize)> {
    let b = line.as_bytes();
    let mut i = 0;
    while i < b.len() && is_ws(b[i]) {
        i += 1;
    }
    let indent = &line[..i];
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
    i += 2;
    let (h0, h1) = hex_run(b, i);
    if h0 == h1 {
        return None;
    }
    let off = parse_hex(&b[h0..h1]);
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
    i += 2;
    let (g0, g1) = hex_run(b, i);
    if g0 == g1 {
        return None;
    }
    Some((indent, off, parse_hex(&b[g0..g1]), g1))
}

/// `.if ` / `.endif` depth tracking exactly as the Python emitters do it.
pub fn vb_update(st: &str, depth: &mut i32) {
    if st.starts_with(".if ") {
        *depth += 1;
    } else if st.starts_with(".endif") {
        *depth = (*depth - 1).max(0);
    }
}

pub fn seg_delta_of(text: &str) -> Option<i64> {
    // re.search(r"SEG_BM_DELTA,\s*(-?0x[0-9a-fA-F]+|\d+)", text)
    let key = "SEG_BM_DELTA,";
    let mut from = 0;
    while let Some(p) = text[from..].find(key) {
        let mut i = from + p + key.len();
        let b = text.as_bytes();
        while i < b.len() && is_ws(b[i]) {
            i += 1;
        }
        let mut neg = false;
        let mut j = i;
        if j < b.len() && b[j] == b'-' {
            neg = true;
            j += 1;
        }
        if text[j..].starts_with("0x") {
            let (h0, h1) = hex_run(b, j + 2);
            if h1 > h0 {
                let v = parse_hex(&b[h0..h1]);
                return Some(if neg { -v } else { v });
            }
        }
        // the alternation `\d+` (without the optional '-')
        let mut k = i;
        while k < b.len() && b[k].is_ascii_digit() {
            k += 1;
        }
        if k > i {
            return Some(text[i..k].parse().unwrap());
        }
        from = from + p + key.len();
    }
    None
}

/// Read-only context shared by every emitter: the decomp dir, both ROMs, and the
/// RS->BM address mapper of merge_bm.py.
pub struct Ctx {
    pub decomp: PathBuf,
    pub rs: Vec<u8>,
    pub bm: Vec<u8>,
    rs_segs: Vec<(String, i64, i64)>,
    bm_start: Vec<(String, i64)>,
    data: Vec<(i64, i64, i64)>, // sorted by (rs, bm, n)
}

pub fn parse_segments(text: &str) -> Vec<(String, i64, i64, String)> {
    let mut out = Vec::new();
    let mut cur: Option<(String, i64, i64, String)> = None;
    for raw in text.lines() {
        let line = raw.split('#').next().unwrap_or("").trim();
        if line == "[[segment]]" {
            if let Some(c) = cur.take() {
                out.push(c);
            }
            cur = Some((String::new(), 0, 0, String::new()));
            continue;
        }
        if line.starts_with('[') {
            if let Some(c) = cur.take() {
                out.push(c);
            }
            continue;
        }
        let Some(c) = cur.as_mut() else { continue };
        if let Some((k, v)) = line.split_once('=') {
            let (k, v) = (k.trim(), v.trim());
            let num = || -> i64 {
                let t = v.replace('_', "");
                if let Some(h) = t.strip_prefix("0x") {
                    i64::from_str_radix(h, 16).unwrap()
                } else {
                    t.parse().unwrap()
                }
            };
            match k {
                "name" => c.0 = v.trim_matches('"').to_string(),
                "start" => c.1 = num(),
                "end" => c.2 = num(),
                "kind" => c.3 = v.trim_matches('"').to_string(),
                _ => {}
            }
        }
    }
    if let Some(c) = cur.take() {
        out.push(c);
    }
    out
}

impl Ctx {
    pub fn new(decomp: &Path, need_roms: bool) -> Ctx {
        let roms = decomp.join("../roms");
        let load = |n: &str| match fs::read(roms.join(n)) {
            Ok(v) => v,
            Err(e) if need_roms => die(&format!("cannot read {n}: {e}")),
            Err(_) => Vec::new(),
        };
        let rs = load("bn4_rs_us.gba");
        let bm = load("bn4_bm_us.gba");
        let rs_segs = parse_segments(&read_text(&decomp.join("config/segments_rs.toml")))
            .into_iter()
            .filter(|s| s.3 == "code")
            .map(|s| (s.0, s.1, s.2))
            .collect();
        let bm_start = parse_segments(&read_text(&decomp.join("config/segments_bm.toml")))
            .into_iter()
            .filter(|s| s.3 == "code")
            .map(|s| (s.0, s.1))
            .collect();
        let mut data = Vec::new();
        let ds = decomp.join("symbols/datashift_rs_bm.txt");
        if ds.exists() {
            for line in read_text(&ds).lines() {
                let f: Vec<&str> = line.split_whitespace().collect();
                if f.is_empty() || line.starts_with('#') || f[2] == "-" {
                    continue;
                }
                let rs0 = i64::from_str_radix(f[0], 16).unwrap();
                let rs_end = i64::from_str_radix(f[1], 16).unwrap();
                let bm0 = i64::from_str_radix(f[2], 16).unwrap();
                let mut n = rs_end - rs0;
                if let Some(p) = line.find("BM len=0x") {
                    let b = line.as_bytes();
                    let (h0, h1) = hex_run(b, p + 9);
                    if h1 > h0 {
                        n = n.min(parse_hex(&b[h0..h1]));
                    }
                }
                data.push((rs0, bm0, n));
            }
        }
        data.sort();
        Ctx { decomp: decomp.to_path_buf(), rs, bm, rs_segs, bm_start, data }
    }

    /// merge_bm.rs_addr_to_bm for a non-tail RS-named address.
    fn rs_addr_to_bm(&self, r: i64) -> i64 {
        for (name, s, e) in &self.rs_segs {
            if *s <= r && r < *e {
                let bs = self
                    .bm_start
                    .iter()
                    .find(|x| &x.0 == name)
                    .unwrap_or_else(|| die(&format!("no BM segment {name}")))
                    .1;
                return r + bs - s;
            }
        }
        if !self.data.is_empty() && 0x0812_0000 <= r && r < 0x0880_0000 {
            let lo = self.data.partition_point(|row| row.0 <= r);
            if lo > 0 {
                let row = self.data[lo - 1];
                if row.0 <= r && r < row.0 + row.2 {
                    return row.1 + r - row.0;
                }
            }
        }
        r
    }

    /// merge_bm.bm_value("dat_<addr>") / ("sub_<addr>").
    pub fn bm_value(&self, addr: i64) -> i64 {
        self.rs_addr_to_bm(addr)
    }

    pub fn asm_path(&self, seg: &str) -> PathBuf {
        self.decomp.join("asm").join(format!("{seg}.s"))
    }
}

/// Bitmap over the ROM address space, used for the `visited` sets.
pub struct AddrSet(Vec<bool>);

impl AddrSet {
    pub fn new() -> Self {
        AddrSet(vec![false; 0x80_0000])
    }
    pub fn contains(&self, a: i64) -> bool {
        let o = a - BASE;
        o >= 0 && (o as usize) < self.0.len() && self.0[o as usize]
    }
    pub fn insert(&mut self, a: i64) {
        let o = a - BASE;
        if o >= 0 && (o as usize) < self.0.len() {
            self.0[o as usize] = true;
        }
    }
}

pub type StartSet = HashSet<i64>;

/// The one incrom line a decoded block must fit inside (shared, depth 0).
pub fn collect_shared_incroms(ctx: &Ctx, segs: &[(&str, i64, i64, i64)]) -> Vec<(i64, i64)> {
    let mut v = Vec::new();
    for (seg, _, _, _) in segs {
        let mut depth = 0i32;
        for line in read_text(&ctx.asm_path(seg)).lines() {
            let st = line.trim();
            if st.starts_with(".if ") {
                depth += 1;
            } else if st.starts_with(".endif") {
                depth = (depth - 1).max(0);
            } else if depth == 0 {
                if let Some((_, off, sz)) = match_incrom(line) {
                    let s = BASE + off;
                    v.push((s, s + sz));
                }
            }
        }
    }
    v
}

pub fn in_shared_incrom(v: &[(i64, i64)], s: i64, e: i64) -> bool {
    v.iter().any(|&(r0, r1)| s >= r0 && e <= r1)
}

pub fn ws_before_ok(b: &[u8], i: usize) -> bool {
    // `\b` before a word character at i: previous char must be a non-word char (or start)
    i == 0 || !is_word(b[i - 1])
}

/// Replace incrom lines in one segment by decoded blocks. `blocks` must be sorted by start.
/// Returns (new lines, number of blocks emitted, bytes). `comment` is the per-block marker.
/// `inc_marker`/`inc_line`: add `.include` after the first `.thumb` when not present in the first `scan` lines.
pub fn splice_blocks(
    lines: &[&str],
    blocks: &[(i64, i64, Vec<String>)],
    comment: &str,
    include: Option<(&str, &str, usize)>,
) -> (Vec<String>, i64, i64) {
    let mut out: Vec<String> = Vec::new();
    let mut depth = 0i32;
    let mut seg_blocks = 0;
    let mut seg_bytes = 0;
    let mut has_inc = match include {
        Some((marker, _, scan)) => lines.iter().take(scan).any(|l| l.contains(marker)),
        None => true,
    };
    for &line in lines {
        let st = line.trim();
        vb_update(st, &mut depth);
        if !has_inc && st == ".thumb" {
            out.push(line.to_string());
            out.push(format!("    .include \"{}\"", include.unwrap().1));
            has_inc = true;
            continue;
        }
        if depth == 0 {
            if let Some((indent, off, sz)) = match_incrom(line) {
                let g_start = BASE + off;
                let g_end = g_start + sz;
                let hits: Vec<&(i64, i64, Vec<String>)> =
                    blocks.iter().filter(|b| b.0 >= g_start && b.1 <= g_end).collect();
                if !hits.is_empty() {
                    let mut cur = g_start;
                    for (b0, b1, bl) in hits {
                        if *b0 < cur {
                            continue;
                        }
                        if *b0 > cur {
                            out.push(format!("{indent}incrom 0x{:X}, 0x{:X}", cur - BASE, b0 - cur));
                        }
                        out.push(format!("    @ {comment} 0x{b0:08X}..0x{b1:08X}"));
                        out.extend(bl.iter().cloned());
                        cur = *b1;
                        seg_blocks += 1;
                        seg_bytes += b1 - b0;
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
    (out, seg_blocks, seg_bytes)
}
