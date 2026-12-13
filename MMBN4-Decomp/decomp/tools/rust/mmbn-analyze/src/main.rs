use std::collections::HashMap;
use std::env;
use std::fs;
use std::path::{Path, PathBuf};
use std::process;

#[derive(Debug, Clone)]
struct Segment {
    name: String,
    kind: String,
    start: u64,
    end: u64,
}

fn parse_u64_hex_or_dec(s: &str) -> Option<u64> {
    let t = s.trim().trim_matches('"').replace('_', "");
    if let Some(hex) = t.strip_prefix("0x").or_else(|| t.strip_prefix("0X")) {
        u64::from_str_radix(hex, 16).ok()
    } else {
        t.parse::<u64>().ok()
    }
}

fn parse_segments_toml(text: &str) -> Vec<Segment> {
    let mut out = Vec::new();
    let mut cur: Option<(String, String, u64, u64)> = None;
    for raw in text.lines() {
        let line = raw.split('#').next().unwrap_or("").trim();
        if line.is_empty() {
            continue;
        }
        if line == "[[segment]]" {
            if let Some((name, kind, start, end)) = cur.take() {
                if !name.is_empty() {
                    out.push(Segment { name, kind, start, end });
                }
            }
            cur = Some((String::new(), String::new(), 0, 0));
            continue;
        }
        if let Some((ref mut name, ref mut kind, ref mut start, ref mut end)) = cur {
            if let Some((k, v)) = line.split_once('=') {
                let k = k.trim();
                let v = v.trim();
                match k {
                    "name" => *name = v.trim_matches('"').to_string(),
                    "kind" => *kind = v.trim_matches('"').to_string(),
                    "start" => {
                        if let Some(n) = parse_u64_hex_or_dec(v) {
                            *start = n;
                        }
                    }
                    "end" => {
                        if let Some(n) = parse_u64_hex_or_dec(v) {
                            *end = n;
                        }
                    }
                    _ => {}
                }
            }
        }
    }
    if let Some((name, kind, start, end)) = cur {
        if !name.is_empty() {
            out.push(Segment { name, kind, start, end });
        }
    }
    out
}

/// Filters `.s` lines for the requested version ("rs" or "bm"), matching `merge_bm.active_lines`.
fn active_lines<'a>(text: &'a str, version: &str) -> Vec<&'a str> {
    let want = if version.eq_ignore_ascii_case("bm") { "VERSION_BM" } else { "VERSION_RS" };
    let mut out = Vec::new();
    let mut stack: Vec<bool> = Vec::new();
    for line in text.lines() {
        let t = line.trim();
        if let Some(rest) = t.strip_prefix(".if") {
            let cond = rest.trim();
            if cond.starts_with("VERSION_RS") || cond.starts_with("VERSION_BM") {
                let tok = cond.split_whitespace().next().unwrap_or("");
                stack.push(tok == want);
                continue;
            }
        } else if t == ".else" || t.starts_with(".else ") || t.starts_with(".else\t") {
            if let Some(last) = stack.last_mut() {
                *last = !*last;
                continue;
            }
        } else if t == ".endif" || t.starts_with(".endif ") || t.starts_with(".endif\t") {
            if stack.pop().is_some() {
                continue;
            }
        }
        if stack.iter().all(|&b| b) {
            out.push(line);
        }
    }
    out
}

/// Parses `incrom 0xOFF, 0xLEN` (returns `(offset, length)`).
fn parse_incrom_line(line: &str) -> Option<(u64, u64)> {
    let t = line.trim();
    let rest = t.strip_prefix("incrom")?;
    if !rest.starts_with(|c: char| c.is_whitespace()) {
        return None;
    }
    let rest = rest.split('@').next().unwrap_or(rest).trim();
    let (a, b) = rest.split_once(',')?;
    let off = parse_u64_hex_or_dec(a.trim())?;
    let len_tok = b.trim().split_whitespace().next()?;
    let len = parse_u64_hex_or_dec(len_tok)?;
    Some((off, len))
}

fn resolve_asm_path(decomp: &Path, version: &str, seg: &str) -> PathBuf {
    let view = decomp.join("asm").join(version).join(format!("{seg}.s"));
    if version != "rs" && view.exists() {
        view
    } else {
        decomp.join("asm").join(format!("{seg}.s"))
    }
}

fn default_decomp_dir() -> PathBuf {
    if let Ok(exe) = env::current_exe() {
        for anc in exe.ancestors() {
            if anc.join("config").join("segments_rs.toml").exists() {
                return anc.to_path_buf();
            }
        }
    }
    let cwd = env::current_dir().unwrap_or_else(|_| PathBuf::from("."));
    for cand in [
        cwd.clone(),
        cwd.join("decomp"),
        cwd.join("MMBN4-Decomp").join("decomp"),
    ] {
        if cand.join("config").join("segments_rs.toml").exists() {
            return cand;
        }
    }
    cwd
}

fn cmd_coverage(args: &[String]) -> i32 {
    let mut version = "rs".to_string();
    let mut decomp = default_decomp_dir();
    let mut i = 0;
    while i < args.len() {
        match args[i].as_str() {
            "--decomp" => {
                i += 1;
                if i < args.len() {
                    decomp = PathBuf::from(&args[i]);
                }
            }
            "rs" | "bm" => version = args[i].clone(),
            other => {
                eprintln!("usage: mmbn-analyze coverage [rs|bm] [--decomp <dir>] (unexpected: {other})");
                return 2;
            }
        }
        i += 1;
    }

    let cfg_path = decomp.join("config").join(format!("segments_{version}.toml"));
    let cfg_text = match fs::read_to_string(&cfg_path) {
        Ok(s) => s,
        Err(e) => {
            eprintln!("error reading {}: {e}", cfg_path.display());
            return 1;
        }
    };
    let segs = parse_segments_toml(&cfg_text);
    let mut rows: Vec<(String, u64, u64, u64)> = Vec::new();
    for seg in segs {
        if seg.kind != "code" {
            continue;
        }
        let path = resolve_asm_path(&decomp, &version, &seg.name);
        let asm_text = match fs::read_to_string(&path) {
            Ok(s) => s,
            Err(e) => {
                eprintln!("missing generated source {}: {e}", path.display());
                return 1;
            }
        };
        let total = seg.end.saturating_sub(seg.start);
        let raw: u64 = active_lines(&asm_text, &version)
            .into_iter()
            .filter_map(parse_incrom_line)
            .map(|(_, len)| len)
            .sum();
        if raw > total {
            eprintln!(
                "incrom ranges exceed {} by 0x{:x} bytes",
                seg.name,
                raw - total
            );
            return 1;
        }
        rows.push((seg.name, total, total - raw, raw));
    }

    println!(
        "{} code ownership (generated source vs. incrom)",
        version.to_uppercase()
    );
    println!(
        "{:<12} {:>10} {:>10} {:>10} {:>9}",
        "segment", "total", "source", "incrom", "source %"
    );
    let mut sum_total = 0u64;
    let mut sum_owned = 0u64;
    let mut sum_raw = 0u64;
    for (name, total, owned, raw) in &rows {
        sum_total += *total;
        sum_owned += *owned;
        sum_raw += *raw;
        let pct = if *total == 0 {
            100.0
        } else {
            (*owned as f64) / (*total as f64) * 100.0
        };
        println!("{:<12} {:>10} {:>10} {:>10} {:>8.1}%", name, total, owned, raw, pct);
    }
    let total_pct = if sum_total == 0 {
        100.0
    } else {
        (sum_owned as f64) / (sum_total as f64) * 100.0
    };
    println!(
        "{:<12} {:>10} {:>10} {:>10} {:>8.1}%",
        "TOTAL", sum_total, sum_owned, sum_raw, total_pct
    );
    0
}

#[derive(Debug, Clone)]
struct GapEntry {
    seg: String,
    addr: u64,
    len: u64,
    prev_label: String,
}

fn cmd_gaps(args: &[String]) -> i32 {
    let mut version = "rs".to_string();
    let mut decomp = default_decomp_dir();
    let mut filter_seg: Option<String> = None;
    let mut min_size: u64 = 16;
    let mut top_n: usize = 30;

    let mut i = 0;
    while i < args.len() {
        match args[i].as_str() {
            "--decomp" => {
                i += 1;
                if i < args.len() {
                    decomp = PathBuf::from(&args[i]);
                }
            }
            "--seg" => {
                i += 1;
                if i < args.len() {
                    filter_seg = Some(args[i].clone());
                }
            }
            "--min-size" => {
                i += 1;
                if i < args.len() {
                    min_size = parse_u64_hex_or_dec(&args[i]).unwrap_or(16);
                }
            }
            "--top" => {
                i += 1;
                if i < args.len() {
                    top_n = args[i].parse().unwrap_or(30);
                }
            }
            "rs" | "bm" => version = args[i].clone(),
            other => {
                eprintln!("usage: mmbn-analyze gaps [rs|bm] [--decomp <dir>] [--seg <name>] [--min-size N] [--top N] (unexpected: {other})");
                return 2;
            }
        }
        i += 1;
    }

    let cfg_path = decomp.join("config").join(format!("segments_{version}.toml"));
    let cfg_text = match fs::read_to_string(&cfg_path) {
        Ok(s) => s,
        Err(e) => {
            eprintln!("error reading {}: {e}", cfg_path.display());
            return 1;
        }
    };
    let segs = parse_segments_toml(&cfg_text);
    let mut gaps = Vec::new();
    let mut total_gaps = 0usize;
    let mut total_bytes = 0u64;

    for seg in segs {
        if seg.kind != "code" {
            continue;
        }
        if let Some(ref f) = filter_seg {
            if &seg.name != f {
                continue;
            }
        }
        let path = resolve_asm_path(&decomp, &version, &seg.name);
        let Ok(asm_text) = fs::read_to_string(&path) else {
            continue;
        };
        let mut last_label = String::from("<start>");
        for line in active_lines(&asm_text, &version) {
            let t = line.trim();
            if let Some(lbl) = t.strip_suffix(':') {
                if !lbl.is_empty() && !lbl.starts_with('.') && !lbl.contains(' ') {
                    last_label = lbl.to_string();
                }
                continue;
            }
            if let Some((off, len)) = parse_incrom_line(t) {
                total_gaps += 1;
                total_bytes += len;
                if len >= min_size {
                    gaps.push(GapEntry {
                        seg: seg.name.clone(),
                        addr: 0x0800_0000 + off,
                        len,
                        prev_label: last_label.clone(),
                    });
                }
            }
        }
    }

    gaps.sort_by(|a, b| b.len.cmp(&a.len).then(a.addr.cmp(&b.addr)));
    println!(
        "{} incrom gaps: {} total ({} bytes), {} >= {} bytes (showing top {})",
        version.to_uppercase(),
        total_gaps,
        total_bytes,
        gaps.len(),
        min_size,
        top_n.min(gaps.len())
    );
    println!(
        "{:<10} {:>10} {:>8}  {}",
        "segment", "addr", "bytes", "preceding label"
    );
    for g in gaps.iter().take(top_n) {
        println!("{:<10} 0x{:08X} {:>8}  {}", g.seg, g.addr, g.len, g.prev_label);
    }
    0
}

#[derive(Debug, PartialEq, Eq)]
struct ShiftMatch {
    off_a: usize,
    off_b: usize,
    len: usize,
    delta: isize,
}

/// Finds shifted matching runs between two binary blobs using fixed-stride 16-byte anchors.
fn detect_shifts(a: &[u8], b: &[u8], anchor_len: usize, stride: usize) -> Vec<ShiftMatch> {
    if a.len() < anchor_len || b.len() < anchor_len {
        return Vec::new();
    }
    let mut index: HashMap<&[u8], Vec<usize>> = HashMap::new();
    let mut pos = 0usize;
    while pos + anchor_len <= b.len() {
        let slice = &b[pos..pos + anchor_len];
        // Ignore trivial all-zero or all-FF anchors.
        let first = slice[0];
        if slice.iter().any(|&x| x != first) {
            let entry = index.entry(slice).or_default();
            if entry.len() < 8 {
                entry.push(pos);
            }
        }
        pos += stride;
    }

    let mut runs: Vec<ShiftMatch> = Vec::new();
    let mut i = 0usize;
    while i + anchor_len <= a.len() {
        let slice = &a[i..i + anchor_len];
        if let Some(cands) = index.get(slice) {
            // Prefer candidate with smallest |delta|
            let mut best: Option<(usize, usize)> = None;
            for &j in cands {
                let mut back = 0usize;
                while back < i && back < j && a[i - 1 - back] == b[j - 1 - back] {
                    back += 1;
                }
                let start_a = i - back;
                let start_b = j - back;
                let mut len = back + anchor_len;
                while start_a + len < a.len()
                    && start_b + len < b.len()
                    && a[start_a + len] == b[start_b + len]
                {
                    len += 1;
                }
                if best.map_or(true, |(_, blen)| len > blen) {
                    best = Some((start_b, len));
                }
                if best.unwrap().1 >= 256 {
                    let delta = (start_b as isize) - (start_a as isize);
                    runs.push(ShiftMatch {
                        off_a: start_a,
                        off_b: start_b,
                        len,
                        delta,
                    });
                    i = start_a + len;
                    break;
                }
            }
            if best.map_or(true, |(_, blen)| blen < 256) {
                i += stride;
            }
        } else {
            i += stride;
        }
    }
    runs
}

fn cmd_vdiff(args: &[String]) -> i32 {
    if args.len() < 2 {
        eprintln!("usage: mmbn-analyze vdiff <rom_a> <rom_b> [--start <hex>] [--end <hex>]");
        return 2;
    }
    let rom_a_path = &args[0];
    let rom_b_path = &args[1];
    let mut start = 0usize;
    let mut end: Option<usize> = None;
    let mut i = 2;
    while i < args.len() {
        match args[i].as_str() {
            "--start" => {
                i += 1;
                if i < args.len() {
                    start = parse_u64_hex_or_dec(&args[i]).unwrap_or(0) as usize;
                }
            }
            "--end" => {
                i += 1;
                if i < args.len() {
                    end = parse_u64_hex_or_dec(&args[i]).map(|v| v as usize);
                }
            }
            _ => {}
        }
        i += 1;
    }

    let a = match fs::read(rom_a_path) {
        Ok(d) => d,
        Err(e) => {
            eprintln!("error reading {rom_a_path}: {e}");
            return 1;
        }
    };
    let b = match fs::read(rom_b_path) {
        Ok(d) => d,
        Err(e) => {
            eprintln!("error reading {rom_b_path}: {e}");
            return 1;
        }
    };
    let end_a = end.unwrap_or(a.len()).min(a.len());
    let end_b = end.unwrap_or(b.len()).min(b.len());
    if start >= end_a || start >= end_b {
        eprintln!("invalid range 0x{start:X}..0x{end_a:X}");
        return 2;
    }

    let runs = detect_shifts(&a[start..end_a], &b[start..end_b], 16, 16);
    // Group consecutive runs sharing the same delta
    let mut merged: Vec<ShiftMatch> = Vec::new();
    for r in runs {
        let ra = ShiftMatch {
            off_a: r.off_a + start,
            off_b: r.off_b + start,
            len: r.len,
            delta: r.delta,
        };
        if let Some(last) = merged.last_mut() {
            if last.delta == ra.delta && ra.off_a <= last.off_a + last.len + 4096 {
                let new_end = (ra.off_a + ra.len).max(last.off_a + last.len);
                last.len = new_end - last.off_a;
                continue;
            }
        }
        merged.push(ra);
    }

    println!(
        "vdiff 0x{:08X}..0x{:08X}: {} shift region(s)",
        0x0800_0000 + start,
        0x0800_0000 + end_a,
        merged.len()
    );
    println!("{:<12} {:<12} {:>10} {:>10}", "rom_a", "rom_b", "len", "delta");
    for m in merged.iter().take(40) {
        println!(
            "0x{:08X}   0x{:08X} {:>10} {:>+10}",
            0x0800_0000 + m.off_a,
            0x0800_0000 + m.off_b,
            m.len,
            m.delta
        );
    }
    0
}

#[derive(Debug)]
struct SurveyReport {
    title: String,
    game_code: String,
    maker: String,
    rom_size: usize,
    push_lr_count: usize,
    rom_ptr_count: usize,
}

fn survey_rom(data: &[u8], code_end: usize) -> SurveyReport {
    let title = if data.len() >= 0xAC {
        String::from_utf8_lossy(&data[0xA0..0xAC])
            .trim_end_matches('\0')
            .to_string()
    } else {
        String::new()
    };
    let game_code = if data.len() >= 0xB0 {
        String::from_utf8_lossy(&data[0xAC..0xB0]).to_string()
    } else {
        String::new()
    };
    let maker = if data.len() >= 0xB2 {
        String::from_utf8_lossy(&data[0xB0..0xB2]).to_string()
    } else {
        String::new()
    };

    let limit = code_end.min(data.len());
    let mut push_lr_count = 0usize;
    let mut off = 0usize;
    while off + 2 <= limit {
        let hw = u16::from_le_bytes([data[off], data[off + 1]]);
        if (hw & 0xFF00) == 0xB500 {
            push_lr_count += 1;
        }
        off += 2;
    }

    let mut rom_ptr_count = 0usize;
    let mut w = 0usize;
    let rom_hi = 0x0800_0000u32 + (data.len() as u32);
    while w + 4 <= limit {
        let word = u32::from_le_bytes([data[w], data[w + 1], data[w + 2], data[w + 3]]);
        if word >= 0x0800_0000 && word < rom_hi {
            rom_ptr_count += 1;
        }
        w += 4;
    }

    SurveyReport {
        title,
        game_code,
        maker,
        rom_size: data.len(),
        push_lr_count,
        rom_ptr_count,
    }
}

fn cmd_survey(args: &[String]) -> i32 {
    if args.is_empty() {
        eprintln!("usage: mmbn-analyze survey <rom> [--code-end <hex>]");
        return 2;
    }
    let rom_path = &args[0];
    let mut code_end = 0x0012_0000usize;
    let mut i = 1;
    while i < args.len() {
        if args[i] == "--code-end" && i + 1 < args.len() {
            let v = parse_u64_hex_or_dec(&args[i + 1]).unwrap_or(0x0012_0000);
            code_end = if v >= 0x0800_0000 {
                (v - 0x0800_0000) as usize
            } else {
                v as usize
            };
            i += 1;
        }
        i += 1;
    }
    let data = match fs::read(rom_path) {
        Ok(d) => d,
        Err(e) => {
            eprintln!("error reading {rom_path}: {e}");
            return 1;
        }
    };
    let rep = survey_rom(&data, code_end);
    println!("ROM:       {rom_path} ({} bytes)", rep.rom_size);
    println!("Title:     {} ({} / maker {})", rep.title, rep.game_code, rep.maker);
    println!("Scan span: 0x08000000..0x{:08X}", 0x0800_0000 + code_end.min(rep.rom_size));
    println!("Thumb push {{..., lr}} candidates: {}", rep.push_lr_count);
    println!("Aligned ROM pointers in span:    {}", rep.rom_ptr_count);
    0
}

fn main() {
    let args: Vec<String> = env::args().collect();
    if args.len() < 2 {
        eprintln!(
            "usage: mmbn-analyze <coverage|gaps|vdiff|survey> [options]\n\
             \n\
             Subcommands:\n\
               coverage [rs|bm] [--decomp <dir>]\n\
               gaps     [rs|bm] [--decomp <dir>] [--seg <name>] [--min-size N] [--top N]\n\
               vdiff    <rom_a> <rom_b> [--start <hex>] [--end <hex>]\n\
               survey   <rom> [--code-end <hex>]"
        );
        process::exit(2);
    }
    let code = match args[1].as_str() {
        "coverage" => cmd_coverage(&args[2..]),
        "gaps" => cmd_gaps(&args[2..]),
        "vdiff" => cmd_vdiff(&args[2..]),
        "survey" => cmd_survey(&args[2..]),
        other => {
            eprintln!("unknown subcommand: {other}");
            2
        }
    };
    process::exit(code);
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_active_lines_rs_bm() {
        let asm = "\
common_1:
.if VERSION_BM
    incrom 0x100, 0x20
.else
    incrom 0x100, 0x10
.endif
common_2:
";
        let rs = active_lines(asm, "rs");
        assert_eq!(rs, vec!["common_1:", "    incrom 0x100, 0x10", "common_2:"]);
        let bm = active_lines(asm, "bm");
        assert_eq!(bm, vec!["common_1:", "    incrom 0x100, 0x20", "common_2:"]);
    }

    #[test]
    fn test_parse_incrom_line() {
        assert_eq!(parse_incrom_line("    incrom 0x001234, 0x40 @ comment"), Some((0x1234, 0x40)));
        assert_eq!(parse_incrom_line("incrom 0x10, 0x8"), Some((0x10, 0x8)));
        assert_eq!(parse_incrom_line("    mov r0, #0"), None);
    }

    #[test]
    fn test_detect_shifts() {
        let mut a = vec![0xAAu8; 1024];
        let mut b = vec![0x55u8; 1100];
        for i in 0..512 {
            let v = ((i * 37 + 13) & 0xFF) as u8;
            a[128 + i] = v;
            b[160 + i] = v; // shifted by +32
        }
        let runs = detect_shifts(&a, &b, 16, 16);
        assert!(!runs.is_empty());
        assert_eq!(runs[0].delta, 32);
        assert_eq!(runs[0].len, 512);
    }

    #[test]
    fn test_survey_rom_synthetic() {
        let mut rom = vec![0u8; 0x200];
        rom[0xA0..0xA8].copy_from_slice(b"MEGAMAN4");
        rom[0xAC..0xB0].copy_from_slice(b"B4WE");
        rom[0xB0..0xB2].copy_from_slice(b"08");
        // Put two Thumb `push {r4, lr}` (0xB510)
        rom[0x100..0x102].copy_from_slice(&0xB510u16.to_le_bytes());
        rom[0x120..0x122].copy_from_slice(&0xB510u16.to_le_bytes());
        let rep = survey_rom(&rom, 0x200);
        assert_eq!(rep.title, "MEGAMAN4");
        assert_eq!(rep.game_code, "B4WE");
        assert_eq!(rep.push_lr_count, 2);
    }
}
