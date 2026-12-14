//! Port of tools/merge_bm.py plus an exact port of Python's difflib.SequenceMatcher
//! (autojunk=False): same longest-match tie-breaking, so the same hunks come out.

use crate::segment::{load_cfg, SegCfg};
use std::collections::HashMap;
use std::path::Path;

const DATA_LO: u32 = 0x0812_0000;
const DATA_HI: u32 = 0x0880_0000;

pub struct Maps {
    rs: Vec<SegCfg>,
    bm: Vec<SegCfg>,
    /// (bm_start, bm_end, delta, rs_end)
    spans: Vec<(u32, u32, u32, u32)>,
    data_by_bm: Vec<(u32, u32, u32)>, // (rs, bm, n) sorted by bm (stable)
    has_data: bool,
}

fn word(c: char) -> bool {
    c.is_alphanumeric() || c == '_'
}

impl Maps {
    pub fn load(decomp: &Path) -> Result<Maps, String> {
        let code = |v: &str| -> Result<Vec<SegCfg>, String> {
            Ok(load_cfg(decomp, v)?.into_iter().filter(|s| s.kind == "code").collect())
        };
        let rs = code("rs")?;
        let bm = code("bm")?;
        let mut spans = Vec::new();
        for r in &rs {
            let b = bm.iter().find(|b| b.name == r.name).ok_or_else(|| format!("{}: not in BM config", r.name))?;
            spans.push((b.start, b.end, b.start.wrapping_sub(r.start), r.end));
        }
        spans.sort();
        let mut data: Vec<(u32, u32, u32)> = Vec::new();
        if let Ok(t) = std::fs::read_to_string(decomp.join("symbols").join("datashift_rs_bm.txt")) {
            for line in t.lines() {
                let f: Vec<&str> = line.split_whitespace().collect();
                if f.is_empty() || line.starts_with('#') || f.len() < 3 || f[2] == "-" {
                    continue;
                }
                let (rs_a, rs_end, bm_a) = match (u32::from_str_radix(f[0], 16), u32::from_str_radix(f[1], 16), u32::from_str_radix(f[2], 16)) {
                    (Ok(a), Ok(b), Ok(c)) => (a, b, c),
                    _ => continue,
                };
                let mut n = rs_end - rs_a;
                if let Some(p) = line.find("BM len=0x") {
                    let hex: String = line[p + 9..].chars().take_while(|c| c.is_ascii_hexdigit()).collect();
                    if let Ok(l) = u32::from_str_radix(&hex, 16) {
                        n = n.min(l);
                    }
                }
                data.push((rs_a, bm_a, n));
            }
        }
        let has_data = !data.is_empty();
        let mut data_by_bm = data;
        data_by_bm.sort_by_key(|t| t.1);
        Ok(Maps { rs, bm, spans, data_by_bm, has_data })
    }

    fn find_bm(&self, a: u32) -> Option<(u32, u32, u32)> {
        let rows = &self.data_by_bm;
        let lo = rows.partition_point(|r| r.1 <= a);
        if lo > 0 {
            let row = rows[lo - 1];
            if row.1 <= a && (a as u64) < row.1 as u64 + row.2 as u64 {
                return Some(row);
            }
        }
        None
    }

    fn bm_to_rs(&self, a: u32) -> (u32, bool) {
        for &(start, end, delta, rs_end) in &self.spans {
            if start <= a && a < end {
                let r = a.wrapping_sub(delta);
                return if r >= rs_end { (a, true) } else { (r, false) };
            }
        }
        if self.has_data && (DATA_LO..DATA_HI).contains(&a) {
            return match self.find_bm(a) {
                Some(row) => (row.0 + a - row.1, false),
                None => (a, true),
            };
        }
        (a, false)
    }

    /// The BM-addressed line renamed to shared-source names (merge_bm.normalize).
    pub fn normalize(&self, line: &str, delta: u32) -> String {
        let mut line = line.to_string();
        if let Some(l2) = incrom_rebase(&line, delta) {
            line = l2;
        } else if line.trim_start().starts_with(".set SEG_BM_DELTA,") {
            return format!("    .set SEG_BM_DELTA, 0x{:X}   @ Blue Moon = RS + this, inside this segment", delta);
        }
        self.tokens(&line)
    }

    fn tokens(&self, line: &str) -> String {
        let ch: Vec<char> = line.chars().collect();
        let mut out = String::with_capacity(line.len());
        let mut i = 0;
        while i < ch.len() {
            let boundary_ok = i == 0 || !word(ch[i - 1]);
            if boundary_ok {
                let mut matched: Option<(String, usize)> = None;
                for pre in ["sub_", "dat_", "_"] {
                    let pc: Vec<char> = pre.chars().collect();
                    if ch.len() >= i + pc.len() + 8 && ch[i..i + pc.len()] == pc[..] {
                        let hs = &ch[i + pc.len()..i + pc.len() + 8];
                        if hs.iter().all(|c| matches!(c, '0'..='9' | 'A'..='F')) {
                            let end = i + pc.len() + 8;
                            if end == ch.len() || !word(ch[end]) {
                                matched = Some((pre.to_string(), end));
                                break;
                            }
                        }
                    }
                }
                if let Some((pre, end)) = matched {
                    let hs: String = ch[i + pre.chars().count()..end].iter().collect();
                    let a = u32::from_str_radix(&hs, 16).unwrap();
                    let (r, tail) = self.bm_to_rs(a);
                    out.push_str(&format!("{pre}{r:08X}{}", if tail { "_bm" } else { "" }));
                    i = end;
                    continue;
                }
            }
            out.push(ch[i]);
            i += 1;
        }
        out
    }
}

fn incrom_rebase(line: &str, delta: u32) -> Option<String> {
    // ^(\s*incrom\s+)0x([0-9A-Fa-f]+)(\s*,.*)$
    let t = line.trim_start();
    let lead = line.len() - t.len();
    let rest = t.strip_prefix("incrom")?;
    let r2 = rest.trim_start();
    if r2.len() == rest.len() {
        return None;
    }
    let hex_part = r2.strip_prefix("0x")?;
    let nd = hex_part.chars().take_while(|c| c.is_ascii_hexdigit()).count();
    if nd == 0 {
        return None;
    }
    let tail = &hex_part[nd..];
    if !tail.trim_start().starts_with(',') {
        return None;
    }
    let v = i128::from_str_radix(&hex_part[..nd], 16).ok()? - delta as i128;
    let head = &line[..line.len() - hex_part.len() - 2];
    let _ = lead;
    let s = if v < 0 { format!("-{:X}", -v) } else { format!("{:X}", v) };
    Some(format!("{head}0x{s}{tail}"))
}

// ---- difflib.SequenceMatcher(None, a, b, autojunk=False).get_opcodes() ----

fn longest_match(a: &[u32], b2j: &HashMap<u32, Vec<usize>>, alo: usize, ahi: usize, blo: usize, bhi: usize, j2len: &mut Vec<u32>, new: &mut Vec<u32>, touched: &mut Vec<usize>, touched_new: &mut Vec<usize>) -> (usize, usize, usize) {
    let (mut besti, mut bestj, mut bestsize) = (alo, blo, 0usize);
    // j2len / new are indexed by j+1 (so j-1 lookups never underflow); all zero on entry.
    for i in alo..ahi {
        if let Some(js) = b2j.get(&a[i]) {
            let start = js.partition_point(|&j| j < blo);
            for &j in &js[start..] {
                if j >= bhi {
                    break;
                }
                let k = j2len[j] + 1; // j2len[(j-1)+1]
                new[j + 1] = k;
                touched_new.push(j + 1);
                if k as usize > bestsize {
                    besti = i + 1 - k as usize;
                    bestj = j + 1 - k as usize;
                    bestsize = k as usize;
                }
            }
        }
        for &t in touched.iter() {
            j2len[t] = 0;
        }
        touched.clear();
        std::mem::swap(j2len, new);
        std::mem::swap(touched, touched_new);
    }
    for &t in touched.iter() {
        j2len[t] = 0;
    }
    touched.clear();
    (besti, bestj, bestsize)
}

pub fn opcodes(a: &[u32], b: &[u32]) -> Vec<(char, usize, usize, usize, usize)> {
    let mut b2j: HashMap<u32, Vec<usize>> = HashMap::new();
    for (j, &x) in b.iter().enumerate() {
        b2j.entry(x).or_default().push(j);
    }
    let mut j2len = vec![0u32; b.len() + 2];
    let mut new = vec![0u32; b.len() + 2];
    let (mut touched, mut touched_new) = (Vec::new(), Vec::new());
    let mut queue = vec![(0usize, a.len(), 0usize, b.len())];
    let mut blocks: Vec<(usize, usize, usize)> = Vec::new();
    while let Some((alo, ahi, blo, bhi)) = queue.pop() {
        let (i, j, k) = longest_match(a, &b2j, alo, ahi, blo, bhi, &mut j2len, &mut new, &mut touched, &mut touched_new);
        if k > 0 {
            blocks.push((i, j, k));
            if alo < i && blo < j {
                queue.push((alo, i, blo, j));
            }
            if i + k < ahi && j + k < bhi {
                queue.push((i + k, ahi, j + k, bhi));
            }
        }
    }
    blocks.sort();
    let (mut i1, mut j1, mut k1) = (0usize, 0usize, 0usize);
    let mut non_adj: Vec<(usize, usize, usize)> = Vec::new();
    for &(i2, j2, k2) in &blocks {
        if i1 + k1 == i2 && j1 + k1 == j2 {
            k1 += k2;
        } else {
            if k1 > 0 {
                non_adj.push((i1, j1, k1));
            }
            i1 = i2;
            j1 = j2;
            k1 = k2;
        }
    }
    if k1 > 0 {
        non_adj.push((i1, j1, k1));
    }
    non_adj.push((a.len(), b.len(), 0));
    let (mut i, mut j) = (0usize, 0usize);
    let mut ops = Vec::new();
    for &(ai, bj, size) in &non_adj {
        let tag = if i < ai && j < bj {
            Some('r')
        } else if i < ai {
            Some('d')
        } else if j < bj {
            Some('i')
        } else {
            None
        };
        if let Some(t) = tag {
            ops.push((t, i, ai, j, bj));
        }
        i = ai + size;
        j = bj + size;
        if size > 0 {
            ops.push(('e', ai, i, bj, j));
        }
    }
    ops
}

const SHARED_CONST_PAIRS: [(&str, &str, &str); 15] = [
    ("movs r0, #0", "movs r0, #1", "movs r0, #VERSION_INDEX"),
    ("movs r1, #0", "movs r1, #1", "movs r1, #VERSION_INDEX"),
    ("movs r2, #0", "movs r2, #1", "movs r2, #VERSION_INDEX"),
    (".word 0x00000000", ".word 0x00000001", ".word VERSION_INDEX"),
    ("adds r0, #0x16", "adds r0, #0x22", "adds r0, #SAVE_CHECKSUM_KEY"),
    ("movs r1, #0x2c", "movs r1, #0x71", "movs r1, #SAVE_XOR_KEY_0"),
    ("movs r2, #0x2c", "movs r2, #0x71", "movs r2, #SAVE_XOR_KEY_0"),
    ("movs r1, #0x64", "movs r1, #0x47", "movs r1, #SAVE_XOR_KEY_1"),
    ("movs r2, #0x64", "movs r2, #0x47", "movs r2, #SAVE_XOR_KEY_1"),
    ("movs r1, #0x38", "movs r1, #0x8e", "movs r1, #SAVE_XOR_KEY_2"),
    ("movs r2, #0x38", "movs r2, #0x8e", "movs r2, #SAVE_XOR_KEY_2"),
    ("movs r1, #0x43", "movs r1, #0x31", "movs r1, #SAVE_XOR_KEY_3"),
    ("movs r2, #0x43", "movs r2, #0x31", "movs r2, #SAVE_XOR_KEY_3"),
    ("movs r0, #0x17", "movs r0, #0x1d", "movs r0, #FIRST_SOUL_FLAG"),
    ("movs r1, #0x18", "movs r1, #0x21", "movs r1, #NGPLUS_POOL_SOUL_FLAG"),
];

fn fold_shared_const(rs_line: &str, bm_line: &str) -> Option<String> {
    let (rs_s, bm_s) = (rs_line.trim(), bm_line.trim());
    let indent = &rs_line[..rs_line.len() - rs_line.trim_start().len()];
    for (r, b, repl) in SHARED_CONST_PAIRS {
        if rs_s == r && bm_s == b {
            return Some(format!("{indent}{repl}"));
        }
    }
    None
}

fn is_if_line(l: &str) -> bool {
    // ^\s*\.if\s+VERSION_(RS|BM)\b
    let t = l.trim_start();
    if let Some(r) = t.strip_prefix(".if") {
        let r2 = r.trim_start();
        if r2.len() == r.len() {
            return false;
        }
        for v in ["VERSION_RS", "VERSION_BM"] {
            if let Some(rest) = r2.strip_prefix(v) {
                return rest.chars().next().map(|c| !word(c)).unwrap_or(true);
            }
        }
    }
    false
}

/// Python str.splitlines() for our ASCII/LF files (also splits CR and CRLF).
fn splitlines(t: &str) -> Vec<String> {
    t.lines().map(|s| s.to_string()).collect()
}

pub fn merge(maps: &Maps, decomp: &Path, name: &str, dry: bool) -> Result<(usize, usize), String> {
    let rs_path = decomp.join("asm").join(format!("{name}.s"));
    let bm_path = decomp.join("asm").join("bm").join(format!("{name}.s"));
    let mut rs = splitlines(&std::fs::read_to_string(&rs_path).map_err(|e| format!("{}: {e}", rs_path.display()))?);
    if rs.iter().any(|l| is_if_line(l)) {
        return Err(format!(
            "asm/{name}.s is already shared source: regenerate it first with `tools/disasm.py rs {name}`, then `tools/disasm.py bm {name}`, then rerun this"
        ));
    }
    let rsc = maps.rs.iter().find(|s| s.name == name).ok_or_else(|| format!("{name}: not a code segment"))?;
    let bmc = maps.bm.iter().find(|s| s.name == name).ok_or_else(|| format!("{name}: not a code segment"))?;
    let delta = bmc.start.wrapping_sub(rsc.start);
    let bm_text = std::fs::read_to_string(&bm_path).map_err(|e| format!("{}: {e}", bm_path.display()))?;
    let mut bm: Vec<String> = splitlines(&bm_text).iter().map(|l| maps.normalize(l, delta)).collect();
    let hdr = format!("@ {name}:");
    for l in rs.iter_mut().take(6) {
        if l.starts_with(&hdr) {
            *l = format!(
                "@ {name}: RS 0x{:08X}-0x{:08X}, BM 0x{:08X}-0x{:08X} (shared source, tools/merge_bm.py)",
                rsc.start, rsc.end, bmc.start, bmc.end
            );
        }
    }
    for i in 0..bm.len().min(6) {
        if bm[i].starts_with(&hdr) || bm[i].contains("SEG_BM_DELTA") {
            bm[i] = rs[i].clone();
        }
    }
    // intern lines so the diff compares integers
    let mut ids: HashMap<String, u32> = HashMap::new();
    let mut intern = |l: &String| -> u32 {
        let n = ids.len() as u32;
        *ids.entry(l.clone()).or_insert(n)
    };
    let a: Vec<u32> = rs.iter().map(&mut intern).collect();
    let b: Vec<u32> = bm.iter().map(&mut intern).collect();
    let ops = opcodes(&a, &b);
    let mut out: Vec<String> = Vec::new();
    let (mut hunks, mut changed) = (0usize, 0usize);
    for (op, i1, i2, j1, j2) in ops {
        if op == 'e' {
            out.extend_from_slice(&rs[i1..i2]);
            continue;
        }
        if op == 'r' && i2 - i1 == 1 && j2 - j1 == 1 {
            if let Some(f) = fold_shared_const(&rs[i1], &bm[j1]) {
                out.push(f);
                continue;
            }
        }
        hunks += 1;
        changed += (i2 - i1).max(j2 - j1);
        match op {
            'i' => {
                out.push("    .if VERSION_BM   @ BM only".to_string());
                out.extend_from_slice(&bm[j1..j2]);
                out.push("    .endif".to_string());
            }
            'd' => {
                out.push("    .if VERSION_RS   @ RS only".to_string());
                out.extend_from_slice(&rs[i1..i2]);
                out.push("    .endif".to_string());
            }
            _ => {
                out.push("    .if VERSION_BM".to_string());
                out.extend_from_slice(&bm[j1..j2]);
                out.push("    .else".to_string());
                out.extend_from_slice(&rs[i1..i2]);
                out.push("    .endif".to_string());
            }
        }
    }
    if !dry {
        let mut text = out.join("\n");
        text.push('\n');
        std::fs::write(&rs_path, text).map_err(|e| e.to_string())?;
        std::fs::remove_file(&bm_path).map_err(|e| e.to_string())?;
    }
    Ok((hunks, changed))
}

pub fn run(decomp: &Path, args: &[String]) -> Result<i32, String> {
    let dry = args.iter().any(|a| a == "--dry-run");
    let mut names: Vec<String> = args.iter().filter(|a| !a.starts_with("--")).cloned().collect();
    let maps = Maps::load(decomp)?;
    if names.is_empty() {
        let mut v: Vec<String> = std::fs::read_dir(decomp.join("asm").join("bm"))
            .map_err(|e| e.to_string())?
            .filter_map(|e| e.ok())
            .filter_map(|e| {
                let p = e.path();
                if p.extension().map(|x| x == "s").unwrap_or(false) { p.file_stem().map(|s| s.to_string_lossy().into_owned()) } else { None }
            })
            .collect();
        v.sort();
        names = v;
    }
    for n in names {
        if !maps.rs.iter().any(|s| s.name == n) {
            return Err(format!("{n}: not a code segment"));
        }
        let (h, c) = merge(&maps, decomp, &n, dry)?;
        println!("{n}: {h} version blocks, {c} lines differ{}", if dry { " (dry run)" } else { "" });
    }
    Ok(0)
}
