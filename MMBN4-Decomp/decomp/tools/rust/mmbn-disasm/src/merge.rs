/// Pure-Rust dual-version RS/BM assembly normalizer and `.if VERSION_BM` merger (Phase R6).
use std::collections::HashMap;

#[derive(Debug, Clone)]
pub struct Span {
    pub bm_start: u32,
    pub bm_end: u32,
    pub delta: i64,
    pub rs_end: u32,
}

#[derive(Debug, Clone)]
pub struct DataShiftRow {
    pub rs_start: u32,
    pub bm_start: u32,
    pub len: u32,
}

#[derive(Debug, Default)]
pub struct ShiftMap {
    pub code_spans: Vec<Span>,
    pub data_by_bm: Vec<DataShiftRow>,
}

impl ShiftMap {
    pub fn bm_to_rs(&self, addr: u32) -> (u32, bool) {
        for s in &self.code_spans {
            if addr >= s.bm_start && addr < s.bm_end {
                let r = (addr as i64 - s.delta) as u32;
                return if r >= s.rs_end { (addr, true) } else { (r, false) };
            }
        }
        if (0x0812_0000..0x0880_0000).contains(&addr) {
            if let Ok(idx) = self
                .data_by_bm
                .binary_search_by(|row| {
                    if addr < row.bm_start {
                        std::cmp::Ordering::Greater
                    } else if addr >= row.bm_start.saturating_add(row.len) {
                        std::cmp::Ordering::Less
                    } else {
                        std::cmp::Ordering::Equal
                    }
                })
            {
                let row = &self.data_by_bm[idx];
                return (row.rs_start + (addr - row.bm_start), false);
            }
            return (addr, true);
        }
        (addr, false)
    }

    /// Normalizes a BM assembly line into RS-based shared-source symbol names.
    pub fn normalize_line(&self, line: &str, seg_delta: i64) -> String {
        let trimmed = line.trim_start();
        if trimmed.starts_with(".set SEG_BM_DELTA,") {
            return format!(
                "    .set SEG_BM_DELTA, 0x{:X}   @ Blue Moon = RS + this, inside this segment",
                seg_delta
            );
        }
        if let Some(rest) = trimmed.strip_prefix("incrom") {
            if rest.starts_with(|c: char| c.is_whitespace()) {
                let lead_len = line.len() - trimmed.len();
                let lead = &line[..lead_len];
                if let Some((a, b)) = rest.trim_start().split_once(',') {
                    if let Some(hex) = a.trim().strip_prefix("0x").or_else(|| a.trim().strip_prefix("0X")) {
                        if let Ok(off) = u64::from_str_radix(hex, 16) {
                            let new_off = (off as i64 - seg_delta) as u64;
                            return format!("{lead}incrom 0x{new_off:X},{b}");
                        }
                    }
                }
            }
        }
        // Rewrite `sub_XXXXXXXX`, `dat_XXXXXXXX`, `_XXXXXXXX` tokens.
        let bytes = line.as_bytes();
        let mut out = String::with_capacity(line.len());
        let mut i = 0usize;
        while i < bytes.len() {
            let prefix_len = if line[i..].starts_with("sub_") || line[i..].starts_with("dat_") {
                4
            } else if bytes[i] == b'_' {
                1
            } else {
                0
            };
            let prev_ok = i == 0 || !(bytes[i - 1].is_ascii_alphanumeric() || bytes[i - 1] == b'_');
            if prefix_len > 0 && prev_ok && i + prefix_len + 8 <= bytes.len() {
                let hex_part = &line[i + prefix_len..i + prefix_len + 8];
                let next_ok = i + prefix_len + 8 == bytes.len()
                    || !(bytes[i + prefix_len + 8].is_ascii_alphanumeric()
                        || bytes[i + prefix_len + 8] == b'_');
                if next_ok && hex_part.bytes().all(|c| c.is_ascii_hexdigit()) {
                    if let Ok(addr) = u32::from_str_radix(hex_part, 16) {
                        let (r, is_tail) = self.bm_to_rs(addr);
                        out.push_str(&line[i..i + prefix_len]);
                        out.push_str(&format!("{r:08X}"));
                        if is_tail {
                            out.push_str("_bm");
                        }
                        i += prefix_len + 8;
                        continue;
                    }
                }
            }
            let ch = line[i..].chars().next().unwrap();
            out.push(ch);
            i += ch.len_utf8();
        }
        out
    }
}

#[derive(Debug, Default)]
pub struct MergeStats {
    pub shared_lines: usize,
    pub rs_only_lines: usize,
    pub bm_only_lines: usize,
    pub diff_blocks: usize,
}

/// Merges an RS `.s` view and a normalized BM `.s` view into one shared `.s` file
/// using `.if VERSION_BM` / `.else` / `.endif` blocks (patience-anchor diff).
pub fn merge_views(rs_lines: &[&str], bm_lines: &[&str]) -> (String, MergeStats) {
    let mut out = String::new();
    let mut stats = MergeStats::default();

    // Build unique-line anchor map for fast O(N) alignment on large .s files.
    let mut rs_counts: HashMap<&str, usize> = HashMap::new();
    let mut bm_counts: HashMap<&str, usize> = HashMap::new();
    for &l in rs_lines {
        *rs_counts.entry(l).or_insert(0) += 1;
    }
    for &l in bm_lines {
        *bm_counts.entry(l).or_insert(0) += 1;
    }
    let mut bm_pos: HashMap<&str, usize> = HashMap::new();
    for (j, &l) in bm_lines.iter().enumerate() {
        if bm_counts.get(l) == Some(&1) && rs_counts.get(l) == Some(&1) {
            bm_pos.insert(l, j);
        }
    }

    // Extract monotonic matching anchors (greedy increasing subsequence).
    let mut anchors: Vec<(usize, usize)> = Vec::new();
    let mut last_j = 0usize;
    for (i, &l) in rs_lines.iter().enumerate() {
        if let Some(&j) = bm_pos.get(l) {
            if j >= last_j {
                anchors.push((i, j));
                last_j = j + 1;
            }
        }
    }
    anchors.push((rs_lines.len(), bm_lines.len()));

    let mut ri = 0usize;
    let mut bi = 0usize;
    for (ai, aj) in anchors {
        // Consume matching prefix/suffix inside the gap between anchors.
        let mut r_lo = ri;
        let mut b_lo = bi;
        while r_lo < ai && b_lo < aj && rs_lines[r_lo] == bm_lines[b_lo] {
            out.push_str(rs_lines[r_lo]);
            out.push('\n');
            stats.shared_lines += 1;
            r_lo += 1;
            b_lo += 1;
        }
        let mut r_hi = ai;
        let mut b_hi = aj;
        let mut suffix: Vec<&str> = Vec::new();
        while r_hi > r_lo && b_hi > b_lo && rs_lines[r_hi - 1] == bm_lines[b_hi - 1] {
            r_hi -= 1;
            b_hi -= 1;
            suffix.push(rs_lines[r_hi]);
        }

        if r_lo < r_hi || b_lo < b_hi {
            stats.diff_blocks += 1;
            stats.rs_only_lines += r_hi - r_lo;
            stats.bm_only_lines += b_hi - b_lo;
            if b_lo < b_hi && r_lo < r_hi {
                out.push_str(".if VERSION_BM\n");
                for &l in &bm_lines[b_lo..b_hi] {
                    out.push_str(l);
                    out.push('\n');
                }
                out.push_str(".else\n");
                for &l in &rs_lines[r_lo..r_hi] {
                    out.push_str(l);
                    out.push('\n');
                }
                out.push_str(".endif\n");
            } else if b_lo < b_hi {
                out.push_str(".if VERSION_BM\n");
                for &l in &bm_lines[b_lo..b_hi] {
                    out.push_str(l);
                    out.push('\n');
                }
                out.push_str(".endif\n");
            } else {
                out.push_str(".if VERSION_RS\n");
                for &l in &rs_lines[r_lo..r_hi] {
                    out.push_str(l);
                    out.push('\n');
                }
                out.push_str(".endif\n");
            }
        }

        for &l in suffix.iter().rev() {
            out.push_str(l);
            out.push('\n');
            stats.shared_lines += 1;
        }
        if ai < rs_lines.len() {
            out.push_str(rs_lines[ai]);
            out.push('\n');
            stats.shared_lines += 1;
            ri = ai + 1;
            bi = aj + 1;
        }
    }

    (out, stats)
}
