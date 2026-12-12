//! mmbn-bps-audit: fast BPS1 literal-run auditor against clean MMBN4 US ROMs.
//!
//! Parity port of `patch/tools/bps_audit.py`.
//! Usage:
//!   mmbn-bps-audit [--root <MMBN4-Decomp>] FILE.bps...

use std::collections::HashSet;
use std::env;
use std::fs;
use std::path::PathBuf;
use std::process::ExitCode;

const WINDOW: usize = 16;

fn decode_number(d: &[u8], mut p: usize) -> Result<(usize, usize), String> {
    let mut v: usize = 0;
    let mut shift: usize = 1;
    loop {
        if p >= d.len() {
            return Err("unexpected EOF in BPS varint".to_string());
        }
        let x = d[p] as usize;
        p += 1;
        v += (x & 0x7F) * shift;
        if (x & 0x80) != 0 {
            return Ok((v, p));
        }
        shift <<= 7;
        v += shift;
    }
}

fn parse_bps(d: &[u8]) -> Result<([usize; 4], Vec<(usize, Vec<u8>)>), String> {
    if d.len() < 16 || &d[0..4] != b"BPS1" {
        return Err("not a BPS1 file".to_string());
    }
    let mut p = 4;
    let (_, p1) = decode_number(d, p)?;
    let (_, p2) = decode_number(d, p1)?;
    let (meta, p3) = decode_number(d, p2)?;
    p = p3 + meta;

    let end = d.len() - 12;
    let mut out = 0usize;
    let mut counts = [0usize; 4];
    let mut literals = Vec::new();

    while p < end {
        let (x, np) = decode_number(d, p)?;
        p = np;
        let action = x & 3;
        let n = (x >> 2) + 1;
        match action {
            1 => {
                if p + n > end {
                    return Err("literal overflows BPS body".to_string());
                }
                literals.push((out, d[p..p + n].to_vec()));
                p += n;
            }
            2 | 3 => {
                let (_, np2) = decode_number(d, p)?;
                p = np2;
            }
            _ => {}
        }
        counts[action] += n;
        out += n;
    }
    Ok((counts, literals))
}

fn has_more_than_two_distinct(w: &[u8]) -> bool {
    let a = w[0];
    let mut b: Option<u8> = None;
    for &x in &w[1..] {
        if x == a {
            continue;
        }
        match b {
            None => b = Some(x),
            Some(bv) if x != bv => return true,
            _ => {}
        }
    }
    false
}

fn find_matching_windows(
    roms: &[Vec<u8>],
    needles: &HashSet<[u8; WINDOW]>,
) -> HashSet<[u8; WINDOW]> {
    let mut found = HashSet::new();
    if needles.is_empty() {
        return found;
    }
    let mut bitset = vec![0u8; 1 << 21]; // 2 MB 24-bit prefix filter
    for w in needles {
        let k = (w[0] as usize) | ((w[1] as usize) << 8) | ((w[2] as usize) << 16);
        bitset[k >> 3] |= 1u8 << (k & 7);
    }
    for rom in roms {
        if rom.len() < WINDOW {
            continue;
        }
        let limit = rom.len() - WINDOW;
        for i in 0..=limit {
            let k = (rom[i] as usize) | ((rom[i + 1] as usize) << 8) | ((rom[i + 2] as usize) << 16);
            if (bitset[k >> 3] & (1u8 << (k & 7))) != 0 {
                let mut w = [0u8; WINDOW];
                w.copy_from_slice(&rom[i..i + WINDOW]);
                if needles.contains(&w) {
                    found.insert(w);
                }
            }
        }
    }
    found
}

fn find_root() -> PathBuf {
    let cwd = env::current_dir().unwrap_or_else(|_| PathBuf::from("."));
    if cwd.join("roms").exists() {
        return cwd;
    }
    if cwd.join("MMBN4-Decomp").join("roms").exists() {
        return cwd.join("MMBN4-Decomp");
    }
    cwd
}

fn main() -> ExitCode {
    let args: Vec<String> = env::args().skip(1).collect();
    let mut root = find_root();
    let mut files: Vec<PathBuf> = Vec::new();

    let mut i = 0;
    while i < args.len() {
        if args[i] == "--root" {
            i += 1;
            if i < args.len() {
                root = PathBuf::from(&args[i]);
            }
        } else {
            files.push(PathBuf::from(&args[i]));
        }
        i += 1;
    }

    if files.is_empty() {
        eprintln!("Usage: mmbn-bps-audit [--root <MMBN4-Decomp>] FILE.bps...");
        return ExitCode::from(1);
    }

    let mut roms = Vec::new();
    for rom_name in ["bn4_rs_us.gba", "bn4_bm_us.gba"] {
        let p = root.join("roms").join(rom_name);
        match fs::read(&p) {
            Ok(bytes) => roms.push(bytes),
            Err(e) => {
                eprintln!("missing {}: {}", p.display(), e);
                return ExitCode::from(1);
            }
        }
    }

    let mut bad = false;
    for f in &files {
        let d = match fs::read(f) {
            Ok(b) => b,
            Err(e) => {
                eprintln!("{}: {}", f.display(), e);
                return ExitCode::from(1);
            }
        };
        let (counts, literals) = match parse_bps(&d) {
            Ok(v) => v,
            Err(e) => {
                eprintln!("{}: {}", f.display(), e);
                return ExitCode::from(1);
            }
        };

        let mut needles: HashSet<[u8; WINDOW]> = HashSet::new();
        for (_, lit) in &literals {
            if lit.len() < WINDOW {
                continue;
            }
            for off in 0..=(lit.len() - WINDOW) {
                let w = &lit[off..off + WINDOW];
                if has_more_than_two_distinct(w) {
                    let mut arr = [0u8; WINDOW];
                    arr.copy_from_slice(w);
                    needles.insert(arr);
                }
            }
        }

        let matched = find_matching_windows(&roms, &needles);
        let mut hits = Vec::new();
        if !matched.is_empty() {
            for (out, lit) in &literals {
                if lit.len() < WINDOW {
                    continue;
                }
                for off in 0..=(lit.len() - WINDOW) {
                    let w = &lit[off..off + WINDOW];
                    if has_more_than_two_distinct(w) {
                        let mut arr = [0u8; WINDOW];
                        arr.copy_from_slice(w);
                        if matched.contains(&arr) {
                            hits.push(format!("0x{:08X}", 0x0800_0000usize + out + off));
                            break;
                        }
                    }
                }
            }
        }

        let name = f.file_name().and_then(|s| s.to_str()).unwrap_or("?");
        let suffix = if hits.is_empty() {
            String::new()
        } else {
            format!(" at {}", hits.iter().take(10).cloned().collect::<Vec<_>>().join(", "))
        };
        println!(
            "{}: SourceRead {}, literal {}, SourceCopy {} (by reference), TargetCopy {}; literal runs found in a US ROM: {}{}",
            name, counts[0], counts[1], counts[2], counts[3], hits.len(), suffix
        );
        if !hits.is_empty() {
            bad = true;
        }
    }

    if bad {
        ExitCode::from(1)
    } else {
        ExitCode::SUCCESS
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn distinct_byte_filter_works() {
        assert!(!has_more_than_two_distinct(&[0xFF; 16]));
        assert!(!has_more_than_two_distinct(&[0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1]));
        assert!(has_more_than_two_distinct(&[0, 1, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0]));
    }

    #[test]
    fn bps_varint_decodes() {
        let (v, p) = decode_number(&[0x85], 0).unwrap();
        assert_eq!((v, p), (5, 1));
    }

    #[test]
    fn single_pass_window_match() {
        let rom: Vec<u8> = (0..64u8).collect();
        let mut hit = [0u8; WINDOW];
        hit.copy_from_slice(&rom[17..17 + WINDOW]);
        let miss = [0xAAu8; WINDOW];
        let mut needles = HashSet::new();
        needles.insert(hit);
        needles.insert(miss);
        let found = find_matching_windows(&[rom], &needles);
        assert!(found.contains(&hit));
        assert!(!found.contains(&miss));
    }
}
