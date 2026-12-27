//! mmbn-split: fast zero-dependency Rust port of `decomp/tools/split.py` (R2),
//! plus `tools/c_to_inc.py` as the `c-to-inc` subcommand (RT-1, see c2inc.rs).
//!
//! Generates `rom.s`, `externs.inc`, and `symbols.inc` byte-identically to
//! `decomp/tools/split.py` for both `rs` and `bm` versions.
//!
//! Usage:
//!   mmbn-split [--decomp <MMBN4-Decomp/decomp>] [--out-dir <dir>] [rs|bm]
//!   mmbn-split c-to-inc [--agbcc|--old-agbcc] [--O1] <in.c> <out.s>

mod c2inc;

use std::collections::{BTreeSet, HashMap, HashSet};
use std::env;
use std::fs;
use std::path::{Path, PathBuf};
use std::process::ExitCode;

const BASE: u32 = 0x0800_0000;
const DATA_LO: u32 = 0x0812_0000;
const DATA_HI: u32 = 0x0880_0000;

#[derive(Debug, Clone)]
struct Segment {
    name: String,
    start: u32,
    end: u32,
    kind: String,
}

#[derive(Debug, Clone)]
struct SegmentsConfig {
    rom_size: u32,
    segments: Vec<Segment>,
}

fn strip_toml_comment(line: &str) -> &str {
    let mut in_str = false;
    for (i, b) in line.bytes().enumerate() {
        if b == b'"' {
            in_str = !in_str;
        } else if b == b'#' && !in_str {
            return &line[..i];
        }
    }
    line
}

fn parse_u32_val(s: &str) -> Result<u32, String> {
    let t = s.trim().replace('_', "");
    if let Some(h) = t.strip_prefix("0x").or_else(|| t.strip_prefix("0X")) {
        u32::from_str_radix(h, 16).map_err(|_| format!("invalid hex '{}'", s))
    } else {
        t.parse::<u32>().map_err(|_| format!("invalid int '{}'", s))
    }
}

fn parse_str_val(s: &str) -> Result<String, String> {
    let t = s.trim();
    if t.len() >= 2 && t.starts_with('"') && t.ends_with('"') {
        Ok(t[1..t.len() - 1].to_string())
    } else {
        Err(format!("expected quoted string, got '{}'", s))
    }
}

fn load_segments_toml(path: &Path) -> Result<SegmentsConfig, String> {
    let text = fs::read_to_string(path).map_err(|e| format!("{}: {}", path.display(), e))?;
    let mut rom_size: u32 = 0x80_0000;
    let mut segments: Vec<Segment> = Vec::new();
    let mut cur: Option<(Option<String>, Option<u32>, Option<u32>, Option<String>)> = None;
    let mut bracket_depth: i32 = 0;

    let flush = |cur: &mut Option<(Option<String>, Option<u32>, Option<u32>, Option<String>)>,
                 out: &mut Vec<Segment>|
     -> Result<(), String> {
        if let Some((name, start, end, kind)) = cur.take() {
            let name = name.ok_or("segment missing name")?;
            let start = start.ok_or_else(|| format!("segment {} missing start", name))?;
            let end = end.ok_or_else(|| format!("segment {} missing end", name))?;
            let kind = kind.ok_or_else(|| format!("segment {} missing kind", name))?;
            out.push(Segment { name, start, end, kind });
        }
        Ok(())
    };

    for raw_line in text.lines() {
        let line = strip_toml_comment(raw_line).trim();
        if line.is_empty() {
            continue;
        }
        if bracket_depth > 0 {
            for b in line.bytes() {
                if b == b'[' {
                    bracket_depth += 1;
                } else if b == b']' {
                    bracket_depth -= 1;
                }
            }
            continue;
        }
        if line == "[[segment]]" {
            flush(&mut cur, &mut segments)?;
            cur = Some((None, None, None, None));
            continue;
        }
        if let Some((k_raw, v_raw)) = line.split_once('=') {
            let k = k_raw.trim();
            let v = v_raw.trim();
            // Track multi-line array values like `data_tables = [ ... ]`
            let mut opens = 0i32;
            let mut in_s = false;
            for b in v.bytes() {
                if b == b'"' {
                    in_s = !in_s;
                } else if !in_s {
                    if b == b'[' {
                        opens += 1;
                    } else if b == b']' {
                        opens -= 1;
                    }
                }
            }
            if opens > 0 {
                bracket_depth += opens;
                continue;
            }
            if let Some(ref mut c) = cur {
                match k {
                    "name" => c.0 = Some(parse_str_val(v)?),
                    "start" => c.1 = Some(parse_u32_val(v)?),
                    "end" => c.2 = Some(parse_u32_val(v)?),
                    "kind" => c.3 = Some(parse_str_val(v)?),
                    _ => {}
                }
            } else if k == "rom_size" {
                rom_size = parse_u32_val(v)?;
            }
        }
    }
    flush(&mut cur, &mut segments)?;

    segments.sort_by_key(|s| s.start);
    let mut prev = BASE;
    for s in &segments {
        if s.start < prev {
            return Err(format!("segment {} overlaps the previous one", s.name));
        }
        if s.end <= s.start {
            return Err(format!("segment {} is empty", s.name));
        }
        prev = s.end;
    }

    Ok(SegmentsConfig { rom_size, segments })
}

struct BmMapper {
    /// (bm_start, bm_end, delta, rs_end)
    spans: Vec<(u32, u32, i64, u32)>,
    /// (rs_start, rs_end, delta)
    rs_spans: Vec<(u32, u32, i64)>,
    /// name -> delta
    seg_delta: HashMap<String, i64>,
    /// (rs, bm, len) sorted by rs
    data_by_rs: Vec<(u32, u32, u32)>,
    /// (rs, bm, len) sorted by bm
    data_by_bm: Vec<(u32, u32, u32)>,
}

impl BmMapper {
    fn load(decomp: &Path, rs_cfg: &SegmentsConfig, bm_cfg: &SegmentsConfig) -> Self {
        let bm_map: HashMap<&str, &Segment> = bm_cfg
            .segments
            .iter()
            .filter(|s| s.kind == "code")
            .map(|s| (s.name.as_str(), s))
            .collect();

        let mut spans = Vec::new();
        let mut rs_spans = Vec::new();
        let mut seg_delta = HashMap::new();
        for rs in rs_cfg.segments.iter().filter(|s| s.kind == "code") {
            if let Some(bm) = bm_map.get(rs.name.as_str()) {
                let delta = bm.start as i64 - rs.start as i64;
                spans.push((bm.start, bm.end, delta, rs.end));
                rs_spans.push((rs.start, rs.end, delta));
                seg_delta.insert(rs.name.clone(), delta);
            }
        }
        spans.sort_by_key(|t| t.0);
        rs_spans.sort_by_key(|t| t.0);

        let mut rows = Vec::new();
        let dpath = decomp.join("symbols").join("datashift_rs_bm.txt");
        if let Ok(text) = fs::read_to_string(&dpath) {
            for line in text.lines() {
                let f: Vec<&str> = line.split_whitespace().collect();
                if f.len() < 3 || line.starts_with('#') || f[2] == "-" {
                    continue;
                }
                let Ok(rs) = u32::from_str_radix(f[0], 16) else { continue };
                let Ok(rs_end) = u32::from_str_radix(f[1], 16) else { continue };
                let Ok(bm) = u32::from_str_radix(f[2], 16) else { continue };
                let mut n = rs_end.saturating_sub(rs);
                if let Some(idx) = line.find("BM len=0x") {
                    let rest = &line[idx + 9..];
                    let hex_len: String = rest.chars().take_while(|c| c.is_ascii_hexdigit()).collect();
                    if let Ok(bm_len) = u32::from_str_radix(&hex_len, 16) {
                        n = n.min(bm_len);
                    }
                }
                rows.push((rs, bm, n));
            }
        }
        let mut data_by_rs = rows.clone();
        data_by_rs.sort_by_key(|t| t.0);
        let mut data_by_bm = rows;
        data_by_bm.sort_by_key(|t| t.1);

        Self {
            spans,
            rs_spans,
            seg_delta,
            data_by_rs,
            data_by_bm,
        }
    }

    fn find_row(rows: &[(u32, u32, u32)], a: u32, by_bm: bool) -> Option<(u32, u32, u32)> {
        let mut lo = 0usize;
        let mut hi = rows.len();
        while lo < hi {
            let mid = (lo + hi) / 2;
            let k = if by_bm { rows[mid].1 } else { rows[mid].0 };
            if k <= a {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        if lo > 0 {
            let row = rows[lo - 1];
            let k = if by_bm { row.1 } else { row.0 };
            if k <= a && a < k.saturating_add(row.2) {
                return Some(row);
            }
        }
        None
    }

    fn bm_to_rs(&self, a: u32) -> (u32, bool) {
        for &(start, end, delta, rs_end) in &self.spans {
            if start <= a && a < end {
                let r = (a as i64 - delta) as u32;
                return if r >= rs_end { (a, true) } else { (r, false) };
            }
        }
        if !self.data_by_bm.is_empty() && (DATA_LO..DATA_HI).contains(&a) {
            if let Some((rs, bm, _)) = Self::find_row(&self.data_by_bm, a, true) {
                return (rs + (a - bm), false);
            }
            return (a, true);
        }
        (a, false)
    }

    fn rs_addr_to_bm(&self, r: u32) -> u32 {
        for &(start, end, delta) in &self.rs_spans {
            if start <= r && r < end {
                return (r as i64 + delta) as u32;
            }
        }
        if !self.data_by_rs.is_empty() && (DATA_LO..DATA_HI).contains(&r) {
            if let Some((rs, bm, _)) = Self::find_row(&self.data_by_rs, r, false) {
                return bm + (r - rs);
            }
        }
        r
    }

    fn bm_value(&self, name: &str) -> u32 {
        let hex = name.split('_').nth(1).unwrap_or("0");
        let a = u32::from_str_radix(hex, 16).unwrap_or(0);
        if name.ends_with("_bm") {
            a
        } else {
            self.rs_addr_to_bm(a)
        }
    }

    fn normalize_line(&self, line: &str, delta: i64) -> String {
        let trimmed = line.trim_start();
        if trimmed.starts_with(".set SEG_BM_DELTA,") {
            return format!(
                "    .set SEG_BM_DELTA, 0x{:X}   @ Blue Moon = RS + this, inside this segment",
                delta
            );
        }
        // Rebase `incrom 0x...`
        let rebased = if let Some(rest_after_kw) = trimmed.strip_prefix("incrom") {
            if rest_after_kw.starts_with(|c: char| c.is_ascii_whitespace()) {
                let ws_prefix_len = line.len() - trimmed.len();
                let after_ws = rest_after_kw.trim_start();
                if let Some(hex_start) = after_ws.strip_prefix("0x") {
                    let hex_len = hex_start.bytes().take_while(|b| b.is_ascii_hexdigit()).count();
                    let tail = &hex_start[hex_len..];
                    if hex_len > 0 && tail.trim_start().starts_with(',') {
                        if let Ok(off) = i64::from_str_radix(&hex_start[..hex_len], 16) {
                            let ws_between = &rest_after_kw[..(rest_after_kw.len() - after_ws.len())];
                            format!(
                                "{}incrom{}0x{:X}{}",
                                &line[..ws_prefix_len],
                                ws_between,
                                off - delta,
                                tail
                            )
                        } else {
                            line.to_string()
                        }
                    } else {
                        line.to_string()
                    }
                } else {
                    line.to_string()
                }
            } else {
                line.to_string()
            }
        } else {
            line.to_string()
        };

        // Replace \b(sub_|dat_|_)([0-9A-F]{8})\b
        let bytes = rebased.as_bytes();
        let mut out = String::with_capacity(rebased.len());
        let mut i = 0usize;
        while i < bytes.len() {
            let at_word_start = i == 0 || !is_word_byte(bytes[i - 1]);
            if at_word_start {
                let prefix_len = if bytes[i..].starts_with(b"sub_") || bytes[i..].starts_with(b"dat_") {
                    4
                } else if bytes[i] == b'_' {
                    1
                } else {
                    0
                };
                if prefix_len > 0 && i + prefix_len + 8 <= bytes.len() {
                    let hex_slice = &bytes[i + prefix_len..i + prefix_len + 8];
                    let after_ok = i + prefix_len + 8 == bytes.len()
                        || !is_word_byte(bytes[i + prefix_len + 8]);
                    if after_ok && hex_slice.iter().all(|&b| is_upper_hex(b)) {
                        let prefix = &rebased[i..i + prefix_len];
                        let addr = u32::from_str_radix(&rebased[i + prefix_len..i + prefix_len + 8], 16).unwrap();
                        let (r, tail) = self.bm_to_rs(addr);
                        out.push_str(prefix);
                        out.push_str(&format!("{:08X}", r));
                        if tail {
                            out.push_str("_bm");
                        }
                        i += prefix_len + 8;
                        continue;
                    }
                }
            }
            out.push(bytes[i] as char);
            i += 1;
        }
        out
    }

    fn normalize_file(&self, text: &str, seg_name: &str) -> String {
        let delta = *self.seg_delta.get(seg_name).unwrap_or(&0);
        let mut out = String::with_capacity(text.len());
        for line in text.lines() {
            out.push_str(&self.normalize_line(line, delta));
            out.push('\n');
        }
        out
    }
}

#[inline]
fn is_word_byte(b: u8) -> bool {
    b.is_ascii_alphanumeric() || b == b'_'
}

#[inline]
fn is_upper_hex(b: u8) -> bool {
    b.is_ascii_digit() || (b'A'..=b'F').contains(&b)
}

fn incbin_line(start: u32, end: u32) -> String {
    format!(
        "    .incbin \"baserom.gba\", 0x{:X}, 0x{:X}   @ 0x{:08X}-0x{:08X}\n",
        start - BASE,
        end - start,
        start,
        end
    )
}

/// Filters `.if VERSION_RS` / `.if VERSION_BM` / `.else` / `.endif` blocks identically to `merge_bm.active_lines`.
fn scan_active_asm(
    text: &str,
    version_upper: &str,
    defined: &mut HashSet<String>,
    referenced: &mut HashSet<String>,
) {
    let mut stack: Vec<bool> = Vec::new();
    for line in text.lines() {
        let s = line.trim();
        if let Some(rest) = s.strip_prefix(".if") {
            let r = rest.trim_start();
            if rest.starts_with(|c: char| c.is_ascii_whitespace()) {
                if let Some(after) = r.strip_prefix("VERSION_RS") {
                    if after.is_empty() || !is_word_byte(after.as_bytes()[0]) {
                        stack.push(version_upper == "RS");
                        continue;
                    }
                }
                if let Some(after) = r.strip_prefix("VERSION_BM") {
                    if after.is_empty() || !is_word_byte(after.as_bytes()[0]) {
                        stack.push(version_upper == "BM");
                        continue;
                    }
                }
            }
        }
        if s.starts_with(".else") && !stack.is_empty() {
            if let Some(top) = stack.last_mut() {
                *top = !*top;
            }
            continue;
        }
        if s.starts_with(".endif") && !stack.is_empty() {
            stack.pop();
            continue;
        }
        if stack.iter().all(|&b| b) {
            scan_line_symbols(line, defined, referenced);
        }
    }
}

fn scan_line_symbols(
    line: &str,
    defined: &mut HashSet<String>,
    referenced: &mut HashSet<String>,
) {
    let b = line.as_bytes();
    // Check label definition at column 0: `^(sub|dat)_[0-9A-F]{8}(_bm)?:`
    if b.len() >= 13 && (b.starts_with(b"sub_") || b.starts_with(b"dat_")) {
        if b[4..12].iter().all(|&c| is_upper_hex(c)) {
            if b[12] == b':' {
                defined.insert(line[..12].to_string());
            } else if b.len() >= 16 && &b[12..16] == b"_bm:" {
                defined.insert(line[..15].to_string());
            }
        }
    }

    // Scan all `\b(sub|dat)_[0-9A-F]{8}(_bm)?\b` tokens on the line.
    let mut i = 0usize;
    while i + 12 <= b.len() {
        let c = b[i];
        if (c == b's' || c == b'd')
            && (i == 0 || !is_word_byte(b[i - 1]))
            && (b[i..].starts_with(b"sub_") || b[i..].starts_with(b"dat_"))
            && b[i + 4..i + 12].iter().all(|&h| is_upper_hex(h))
        {
            let mut end = i + 12;
            if end + 3 <= b.len() && &b[end..end + 3] == b"_bm" {
                end += 3;
            }
            if end == b.len() || !is_word_byte(b[end]) {
                referenced.insert(line[i..end].to_string());
                i = end;
                continue;
            }
        }
        i += 1;
    }
}

fn write_symbol_aliases(decomp: &Path, out_dir: &Path, v: &str) -> Result<usize, String> {
    let names_file = decomp.join("symbols").join("names.txt");
    if !names_file.exists() {
        return Ok(0);
    }
    let text = fs::read_to_string(&names_file)
        .map_err(|e| format!("{}: {}", names_file.display(), e))?;
    let mut out = String::with_capacity(text.len());
    out.push_str(&format!(
        "@ GENERATED by tools/split.py for {}: canonical symbol aliases\n",
        v.to_ascii_uppercase()
    ));
    let mut count = 0usize;
    for line in text.lines() {
        let trimmed = line.trim();
        if trimmed.is_empty() || line.starts_with('#') {
            continue;
        }
        let parts: Vec<&str> = line.split_whitespace().collect();
        if parts.len() < 5 {
            continue;
        }
        let addr_hex = if v == "rs" { parts[0] } else { parts[1] };
        let Ok(addr) = u32::from_str_radix(addr_hex, 16) else { continue };
        let kind = parts[2];
        let name = parts[4];
        out.push_str(&format!("    .global {}\n", name));
        if addr >= BASE {
            let dir = if kind == "code" { ".thumb_set" } else { ".set" };
            out.push_str(&format!("    {} {}, Start + 0x{:X}\n", dir, name, addr - BASE));
        } else {
            out.push_str(&format!("    .set {}, 0x{:08X}\n", name, addr));
        }
        count += 1;
    }
    fs::write(out_dir.join("symbols.inc"), out)
        .map_err(|e| format!("write symbols.inc: {}", e))?;
    Ok(count)
}

fn find_decomp_dir() -> PathBuf {
    let cwd = env::current_dir().unwrap_or_else(|_| PathBuf::from("."));
    if cwd.join("config").join("segments_rs.toml").exists() {
        return cwd;
    }
    if cwd.join("decomp").join("config").join("segments_rs.toml").exists() {
        return cwd.join("decomp");
    }
    if cwd
        .join("MMBN4-Decomp")
        .join("decomp")
        .join("config")
        .join("segments_rs.toml")
        .exists()
    {
        return cwd.join("MMBN4-Decomp").join("decomp");
    }
    cwd
}

fn run() -> Result<(), String> {
    let args: Vec<String> = env::args().skip(1).collect();
    let mut decomp = find_decomp_dir();
    if args.first().map(String::as_str) == Some("c-to-inc") {
        return c2inc::run(&args[1..], decomp);
    }
    let mut custom_out_dir: Option<PathBuf> = None;
    let mut version = "rs".to_string();

    let mut i = 0;
    while i < args.len() {
        match args[i].as_str() {
            "--decomp" => {
                i += 1;
                if i < args.len() {
                    decomp = PathBuf::from(&args[i]);
                }
            }
            "--out-dir" => {
                i += 1;
                if i < args.len() {
                    custom_out_dir = Some(PathBuf::from(&args[i]));
                }
            }
            "rs" | "bm" => version = args[i].clone(),
            other => return Err(format!("unknown argument '{}'", other)),
        }
        i += 1;
    }

    let v = version.as_str();
    let v_upper = v.to_ascii_uppercase();
    let rs_cfg = load_segments_toml(&decomp.join("config").join("segments_rs.toml"))?;
    let bm_cfg = load_segments_toml(&decomp.join("config").join("segments_bm.toml"))?;
    let cfg = if v == "rs" { &rs_cfg } else { &bm_cfg };
    let mapper = BmMapper::load(&decomp, &rs_cfg, &bm_cfg);

    let out_dir = custom_out_dir
        .clone()
        .unwrap_or_else(|| decomp.join("build").join(v));
    fs::create_dir_all(&out_dir).map_err(|e| format!("mkdir {}: {}", out_dir.display(), e))?;

    let rom_end = BASE + cfg.rom_size;
    let mut rom_s = String::with_capacity(8192);
    rom_s.push_str(&format!(
        "@ GENERATED by tools/split.py from config/segments_{}.toml - do not edit.\n",
        v
    ));
    rom_s.push_str(&format!(
        "@ {} layout; assembles only this version's address space.\n",
        v_upper
    ));
    rom_s.push_str("    .syntax unified\n");
    rom_s.push_str("    .include \"include/macros.inc\"\n");
    rom_s.push_str("    .section .rom, \"ax\"\n\n");

    let mut included_files: Vec<PathBuf> = Vec::new();
    let mut cur = BASE;
    for s in &cfg.segments {
        if s.start > cur {
            rom_s.push_str(&incbin_line(cur, s.start));
        }
        let mut asm_rel = format!("asm/{}.s", s.name);
        let bm_view = decomp.join("asm").join("bm").join(format!("{}.s", s.name));
        if v == "bm" && s.kind == "code" && bm_view.exists() {
            asm_rel = format!("build/bm/norm/asm/bm/{}.s", s.name);
            let norm_path = if custom_out_dir.is_some() {
                out_dir.join("norm").join("asm").join("bm").join(format!("{}.s", s.name))
            } else {
                decomp.join(&asm_rel)
            };
            if let Some(p) = norm_path.parent() {
                fs::create_dir_all(p).map_err(|e| format!("mkdir {}: {}", p.display(), e))?;
            }
            let raw = fs::read_to_string(&bm_view)
                .map_err(|e| format!("{}: {}", bm_view.display(), e))?;
            fs::write(&norm_path, mapper.normalize_file(&raw, &s.name))
                .map_err(|e| format!("{}: {}", norm_path.display(), e))?;
            included_files.push(norm_path);
            rom_s.push_str(&format!(
                "    .include \"{}\"              @ 0x{:08X}-0x{:08X}\n",
                asm_rel, s.start, s.end
            ));
        } else {
            let asm_path = decomp.join(&asm_rel);
            if s.kind == "code" && !asm_path.exists() {
                rom_s.push_str("    .set SEG_BM_DELTA, 0x0\n");
                rom_s.push_str(&format!(
                    "    incrom 0x{:X}, 0x{:X}   @ {} not generated yet\n",
                    s.start - BASE,
                    s.end - s.start,
                    asm_rel
                ));
            } else if s.kind == "header" || s.kind == "code" {
                included_files.push(asm_path);
                rom_s.push_str(&format!(
                    "    .include \"{}\"              @ 0x{:08X}-0x{:08X}\n",
                    asm_rel, s.start, s.end
                ));
            } else {
                return Err(format!("unknown kind {}", s.kind));
            }
        }
        cur = s.end;
    }
    if cur < rom_end {
        rom_s.push_str("\n@ Data region (graphics, maps, text, music): still incbin.\n");
        rom_s.push_str(&incbin_line(cur, rom_end));
    }
    rom_s.push_str("\n    .include \"externs.inc\"   @ build/<v>/externs.inc, from tools/split.py\n");
    rom_s.push_str("    .include \"symbols.inc\"   @ build/<v>/symbols.inc, canonical symbol aliases\n");

    let rom_s_path = out_dir.join("rom.s");
    fs::write(&rom_s_path, &rom_s).map_err(|e| format!("{}: {}", rom_s_path.display(), e))?;
    if v == "rs" && custom_out_dir.is_none() {
        fs::write(decomp.join("rom.s"), &rom_s).map_err(|e| format!("write rom.s: {}", e))?;
    }

    // Scan all included ASM files + src/*.c for defined and referenced symbols.
    let mut defined: HashSet<String> = HashSet::with_capacity(16384);
    let mut referenced: HashSet<String> = HashSet::with_capacity(32768);
    for path in &included_files {
        let text = fs::read_to_string(path).map_err(|e| format!("{}: {}", path.display(), e))?;
        scan_active_asm(&text, &v_upper, &mut defined, &mut referenced);
    }
    let src_dir = decomp.join("src");
    if src_dir.exists() {
        let mut c_files: Vec<PathBuf> = fs::read_dir(&src_dir)
            .map_err(|e| format!("{}: {}", src_dir.display(), e))?
            .filter_map(|e| e.ok().map(|e| e.path()))
            .filter(|p| p.extension().and_then(|s| s.to_str()) == Some("c"))
            .collect();
        c_files.sort();
        for cf in c_files {
            let text = fs::read_to_string(&cf).map_err(|e| format!("{}: {}", cf.display(), e))?;
            for line in text.lines() {
                scan_line_symbols(line, &mut defined, &mut referenced);
            }
        }
    }

    // Build externs.inc in exact split.py order.
    let mut emitted = defined;
    let mut ext_out = String::with_capacity(512 * 1024);
    ext_out.push_str(&format!(
        "@ GENERATED by tools/split.py for {}: symbols without a label in asm/\n",
        v_upper
    ));
    let mut ext_count = 0usize;

    let name_of = |prefix: &str, a: u32| -> String {
        if v == "rs" {
            format!("{}{:08X}", prefix, a)
        } else {
            let (r, tail) = mapper.bm_to_rs(a);
            if tail {
                format!("{}{:08X}_bm", prefix, r)
            } else {
                format!("{}{:08X}", prefix, r)
            }
        }
    };

    let funcs_path = decomp.join("symbols").join(format!("functions_{}.txt", v));
    let funcs_text = fs::read_to_string(&funcs_path)
        .map_err(|e| format!("{}: {}", funcs_path.display(), e))?;
    for line in funcs_text.lines() {
        if line.starts_with('#') {
            continue;
        }
        let mut parts = line.split_whitespace();
        let (Some(a_str), Some(mode)) = (parts.next(), parts.next()) else {
            continue;
        };
        let Ok(a) = u32::from_str_radix(a_str, 16) else { continue };
        let name = name_of("sub_", a);
        if emitted.insert(name.clone()) {
            let dir = if mode == "T" { ".thumb_set" } else { ".set" };
            ext_out.push_str(&format!("    {} {}, Start + 0x{:X}\n", dir, name, a - BASE));
            ext_count += 1;
        }
    }

    let dfile = decomp.join("symbols").join(format!("datarefs_{}.txt", v));
    if dfile.exists() {
        let dtext = fs::read_to_string(&dfile)
            .map_err(|e| format!("{}: {}", dfile.display(), e))?;
        for tok in dtext.split_whitespace() {
            if tok.len() == 8 && tok.bytes().all(|b| b.is_ascii_hexdigit()) {
                let a = u32::from_str_radix(tok, 16).unwrap();
                let name = name_of("dat_", a);
                if emitted.insert(name.clone()) {
                    ext_out.push_str(&format!("    .set {}, Start + 0x{:X}\n", name, a - BASE));
                    ext_count += 1;
                }
            }
        }
    }

    let missing: BTreeSet<&String> = referenced.iter().filter(|n| !emitted.contains(*n)).collect();
    for name in missing {
        let addr = if v == "rs" {
            u32::from_str_radix(name.split('_').nth(1).unwrap_or("0"), 16).unwrap_or(0)
        } else {
            mapper.bm_value(name)
        };
        if (BASE..BASE + 0x80_0000).contains(&addr) {
            let dir = if name.starts_with("sub_") { ".thumb_set" } else { ".set" };
            ext_out.push_str(&format!("    {} {}, Start + 0x{:X}\n", dir, name, addr - BASE));
            ext_count += 1;
        }
    }

    fs::write(out_dir.join("externs.inc"), ext_out)
        .map_err(|e| format!("write externs.inc: {}", e))?;
    let nsym = write_symbol_aliases(&decomp, &out_dir, v)?;

    let disp = rom_s_path
        .strip_prefix(&decomp)
        .unwrap_or(&rom_s_path)
        .to_string_lossy()
        .replace('\\', "/");
    println!(
        "{}: {} segments; externs: {}; symbols: {}",
        disp,
        cfg.segments.len(),
        ext_count,
        nsym
    );
    Ok(())
}

fn main() -> ExitCode {
    match run() {
        Ok(()) => ExitCode::SUCCESS,
        Err(e) => {
            eprintln!("error: {}", e);
            ExitCode::from(1)
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn active_asm_respects_version_blocks() {
        let asm = "\
sub_08001000:
.if VERSION_BM
    bl sub_08002000_bm
.else
    bl sub_08002000
.endif
";
        let mut def_rs = HashSet::new();
        let mut ref_rs = HashSet::new();
        scan_active_asm(asm, "RS", &mut def_rs, &mut ref_rs);
        assert!(def_rs.contains("sub_08001000"));
        assert!(ref_rs.contains("sub_08002000"));
        assert!(!ref_rs.contains("sub_08002000_bm"));

        let mut def_bm = HashSet::new();
        let mut ref_bm = HashSet::new();
        scan_active_asm(asm, "BM", &mut def_bm, &mut ref_bm);
        assert!(ref_bm.contains("sub_08002000_bm"));
        assert!(!ref_bm.contains("sub_08002000"));
    }
}
