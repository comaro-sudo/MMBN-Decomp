mod lz77;

use std::collections::HashMap;
use std::env;
use std::fs;
use std::process;

#[derive(Debug, Clone)]
struct Charmap {
    dec: HashMap<u8, String>,
    enc: HashMap<String, u8>,
}

impl Charmap {
    /// Default MMBN4 US basic character table (can be overridden via `--charmap <file>`).
    fn default_bn4() -> Self {
        let mut dec = HashMap::new();
        let mut enc = HashMap::new();
        let mut add = |b: u8, s: &str| {
            dec.insert(b, s.to_string());
            enc.insert(s.to_string(), b);
        };
        add(0x00, " ");
        for i in 0..10u8 {
            let s = ((b'0' + i) as char).to_string();
            add(0x01 + i, &s);
        }
        for i in 0..26u8 {
            let s = ((b'A' + i) as char).to_string();
            add(0x0B + i, &s);
        }
        for i in 0..26u8 {
            let s = ((b'a' + i) as char).to_string();
            add(0x25 + i, &s);
        }
        add(0x3F, "-");
        add(0x40, "!");
        add(0x41, "?");
        add(0x42, ",");
        add(0x43, ".");
        add(0x44, ":");
        add(0x45, "'");
        add(0x46, "\"");
        add(0x47, "/");
        add(0x48, "+");
        add(0x49, "*");
        Self { dec, enc }
    }

    fn from_file(path: &str) -> Result<Self, String> {
        let text = fs::read_to_string(path).map_err(|e| format!("reading {path}: {e}"))?;
        let mut dec = HashMap::new();
        let mut enc = HashMap::new();
        for line in text.lines() {
            let t = line.trim_end_matches('\r');
            if t.is_empty() || t.starts_with('#') {
                continue;
            }
            if let Some((hex, val)) = t.split_once('=') {
                if let Ok(b) = u8::from_str_radix(hex.trim(), 16) {
                    dec.insert(b, val.to_string());
                    enc.entry(val.to_string()).or_insert(b);
                }
            }
        }
        Ok(Self { dec, enc })
    }
}

/// Decodes a single MMBN text script byte slice into readable TextPet-style script text.
fn decode_script(bytes: &[u8], cmap: &Charmap) -> String {
    let mut out = String::new();
    for &b in bytes {
        match b {
            0xE6 => out.push_str("[end]"),
            0xE7 => out.push_str("[key]\n"),
            0xE8 => out.push_str("[nl]\n"),
            0xE9 => out.push_str("[clear]\n"),
            _ => {
                if let Some(s) = cmap.dec.get(&b) {
                    out.push_str(s);
                } else {
                    out.push_str(&format!("[0x{b:02X}]"));
                }
            }
        }
    }
    out
}

/// Encodes readable TextPet-style script text back into raw MMBN script bytes.
fn encode_script(text: &str, cmap: &Charmap) -> Result<Vec<u8>, String> {
    let mut out = Vec::new();
    let chars: Vec<char> = text.chars().collect();
    let mut i = 0usize;
    while i < chars.len() {
        if chars[i] == '\r' || chars[i] == '\n' {
            i += 1;
            continue;
        }
        if chars[i] == '[' {
            let start = i + 1;
            let mut end = start;
            while end < chars.len() && chars[end] != ']' {
                end += 1;
            }
            if end >= chars.len() {
                return Err("unterminated '[' tag in script".to_string());
            }
            let tag: String = chars[start..end].iter().collect();
            match tag.as_str() {
                "end" => out.push(0xE6),
                "key" => out.push(0xE7),
                "nl" => out.push(0xE8),
                "clear" => out.push(0xE9),
                t if t.starts_with("0x") || t.starts_with("0X") => {
                    let b = u8::from_str_radix(&t[2..], 16)
                        .map_err(|_| format!("invalid hex tag [{t}]"))?;
                    out.push(b);
                }
                other => return Err(format!("unknown script tag [{other}]")),
            }
            i = end + 1;
            continue;
        }
        let s = chars[i].to_string();
        if let Some(&b) = cmap.enc.get(&s) {
            out.push(b);
        } else {
            return Err(format!("unmapped character '{}' in charmap", chars[i]));
        }
        i += 1;
    }
    Ok(out)
}

/// Extracts all entries from a u16-pointer-table MMBN text archive.
fn extract_archive(archive: &[u8], cmap: &Charmap) -> Result<Vec<String>, String> {
    if archive.len() < 2 {
        return Err("archive too small".to_string());
    }
    let first_off = u16::from_le_bytes([archive[0], archive[1]]) as usize;
    if first_off < 2 || (first_off & 1) != 0 || first_off > archive.len() {
        return Err(format!("invalid archive first offset 0x{first_off:X}"));
    }
    let count = first_off / 2;
    let mut offsets = Vec::with_capacity(count);
    for idx in 0..count {
        let off = u16::from_le_bytes([archive[idx * 2], archive[idx * 2 + 1]]) as usize;
        if off > archive.len() {
            return Err(format!("entry {idx} offset 0x{off:X} out of bounds"));
        }
        offsets.push(off);
    }
    let mut entries = Vec::with_capacity(count);
    for idx in 0..count {
        let start = offsets[idx];
        let end = if idx + 1 < count {
            offsets[idx + 1].max(start)
        } else {
            archive.len()
        };
        entries.push(decode_script(&archive[start..end], cmap));
    }
    Ok(entries)
}

/// Builds a u16-pointer-table MMBN text archive from compiled entries.
fn build_archive(entries: &[Vec<u8>]) -> Result<Vec<u8>, String> {
    let header_len = entries.len() * 2;
    let mut out = vec![0u8; header_len];
    for (idx, body) in entries.iter().enumerate() {
        let off = out.len();
        if off > u16::MAX as usize {
            return Err(format!("archive exceeds 64KB at entry {idx}"));
        }
        out[idx * 2..idx * 2 + 2].copy_from_slice(&(off as u16).to_le_bytes());
        out.extend_from_slice(body);
    }
    Ok(out)
}

fn parse_hex_or_dec(s: &str) -> usize {
    let t = s.trim();
    if let Some(h) = t.strip_prefix("0x").or_else(|| t.strip_prefix("0X")) {
        usize::from_str_radix(h, 16).unwrap_or(0)
    } else {
        t.parse().unwrap_or(0)
    }
}

fn main() {
    let args: Vec<String> = env::args().collect();
    if args.len() < 2 {
        eprintln!(
            "usage: mmbn-text <lz77-decomp|lz77-comp|extract|compile> [options]\n\
             \n\
             Subcommands:\n\
               lz77-decomp <in> <out> [--offset <hex>]\n\
               lz77-comp   <in> <out>\n\
               extract     <bin> [--offset <hex>] [--lz77] [--charmap <file>] [--out <txt>]\n\
               compile     <txt> <out.bin> [--lz77] [--charmap <file>]"
        );
        process::exit(2);
    }

    match args[1].as_str() {
        "lz77-decomp" => {
            if args.len() < 4 {
                eprintln!("usage: mmbn-text lz77-decomp <in> <out> [--offset <hex>]");
                process::exit(2);
            }
            let data = fs::read(&args[2]).unwrap_or_else(|e| {
                eprintln!("error reading {}: {e}", args[2]);
                process::exit(1);
            });
            let off = if args.len() >= 6 && args[4] == "--offset" {
                parse_hex_or_dec(&args[5])
            } else {
                0
            };
            match lz77::decompress(&data[off..]) {
                Ok((out, consumed)) => {
                    fs::write(&args[3], &out).unwrap();
                    println!("decompressed {} bytes (consumed {} compressed bytes)", out.len(), consumed);
                }
                Err(e) => {
                    eprintln!("LZ77 decompress failed: {e}");
                    process::exit(1);
                }
            }
        }
        "lz77-comp" => {
            if args.len() < 4 {
                eprintln!("usage: mmbn-text lz77-comp <in> <out>");
                process::exit(2);
            }
            let raw = fs::read(&args[2]).unwrap_or_else(|e| {
                eprintln!("error reading {}: {e}", args[2]);
                process::exit(1);
            });
            let comp = lz77::compress(&raw);
            fs::write(&args[3], &comp).unwrap();
            println!("compressed {} -> {} bytes", raw.len(), comp.len());
        }
        "extract" => {
            if args.len() < 3 {
                eprintln!("usage: mmbn-text extract <bin> [--offset <hex>] [--lz77] [--charmap <file>] [--out <txt>]");
                process::exit(2);
            }
            let data = fs::read(&args[2]).unwrap_or_else(|e| {
                eprintln!("error reading {}: {e}", args[2]);
                process::exit(1);
            });
            let mut off = 0usize;
            let mut use_lz77 = false;
            let mut cmap = Charmap::default_bn4();
            let mut out_path: Option<String> = None;
            let mut i = 3;
            while i < args.len() {
                match args[i].as_str() {
                    "--offset" => {
                        i += 1;
                        if i < args.len() {
                            off = parse_hex_or_dec(&args[i]);
                        }
                    }
                    "--lz77" => use_lz77 = true,
                    "--charmap" => {
                        i += 1;
                        if i < args.len() {
                            cmap = Charmap::from_file(&args[i]).unwrap_or_else(|e| {
                                eprintln!("{e}");
                                process::exit(1);
                            });
                        }
                    }
                    "--out" => {
                        i += 1;
                        if i < args.len() {
                            out_path = Some(args[i].clone());
                        }
                    }
                    _ => {}
                }
                i += 1;
            }
            let raw_archive = if use_lz77 {
                lz77::decompress(&data[off..])
                    .unwrap_or_else(|e| {
                        eprintln!("LZ77 error: {e}");
                        process::exit(1);
                    })
                    .0
            } else {
                data[off..].to_vec()
            };
            let entries = extract_archive(&raw_archive, &cmap).unwrap_or_else(|e| {
                eprintln!("extract failed: {e}");
                process::exit(1);
            });
            let mut rendered = String::new();
            for (idx, e) in entries.iter().enumerate() {
                rendered.push_str(&format!("@script {idx}\n{e}\n\n"));
            }
            if let Some(p) = out_path {
                fs::write(&p, rendered).unwrap();
                println!("extracted {} scripts -> {p}", entries.len());
            } else {
                print!("{rendered}");
            }
        }
        "compile" => {
            if args.len() < 4 {
                eprintln!("usage: mmbn-text compile <txt> <out.bin> [--lz77] [--charmap <file>]");
                process::exit(2);
            }
            let text = fs::read_to_string(&args[2]).unwrap_or_else(|e| {
                eprintln!("error reading {}: {e}", args[2]);
                process::exit(1);
            });
            let mut use_lz77 = false;
            let mut cmap = Charmap::default_bn4();
            let mut i = 4;
            while i < args.len() {
                match args[i].as_str() {
                    "--lz77" => use_lz77 = true,
                    "--charmap" => {
                        i += 1;
                        if i < args.len() {
                            cmap = Charmap::from_file(&args[i]).unwrap_or_else(|e| {
                                eprintln!("{e}");
                                process::exit(1);
                            });
                        }
                    }
                    _ => {}
                }
                i += 1;
            }
            let mut blocks: Vec<String> = Vec::new();
            for line in text.lines() {
                if line.starts_with("@script ") {
                    blocks.push(String::new());
                } else if let Some(cur) = blocks.last_mut() {
                    cur.push_str(line);
                    cur.push('\n');
                }
            }
            let mut compiled = Vec::with_capacity(blocks.len());
            for (idx, b) in blocks.iter().enumerate() {
                let enc = encode_script(b, &cmap).unwrap_or_else(|e| {
                    eprintln!("script {idx} error: {e}");
                    process::exit(1);
                });
                compiled.push(enc);
            }
            let raw = build_archive(&compiled).unwrap_or_else(|e| {
                eprintln!("archive build failed: {e}");
                process::exit(1);
            });
            let final_bytes = if use_lz77 { lz77::compress(&raw) } else { raw };
            fs::write(&args[3], &final_bytes).unwrap();
            println!("compiled {} scripts -> {} ({} bytes)", compiled.len(), args[3], final_bytes.len());
        }
        other => {
            eprintln!("unknown subcommand: {other}");
            process::exit(2);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_lz77_roundtrip() {
        let mut raw = Vec::new();
        for _ in 0..16 {
            raw.extend_from_slice(b"MEGAMAN BATTLE NETWORK 4 VIOLET ECLIPSE! ");
        }
        let comp = lz77::compress(&raw);
        assert!(comp.len() < raw.len());
        let (decomp, _) = lz77::decompress(&comp).unwrap();
        assert_eq!(decomp, raw);
    }

    #[test]
    fn test_archive_roundtrip_lz77() {
        let cmap = Charmap::default_bn4();
        let s0 = encode_script("Duo[nl]Meteor Comp[end]", &cmap).unwrap();
        let s1 = encode_script("GP Power[key]400 DMG![0xFE][end]", &cmap).unwrap();
        let archive = build_archive(&[s0.clone(), s1.clone()]).unwrap();
        let comp = lz77::compress(&archive);
        let (decomp, _) = lz77::decompress(&comp).unwrap();
        let extracted = extract_archive(&decomp, &cmap).unwrap();
        assert_eq!(extracted.len(), 2);
        assert_eq!(encode_script(&extracted[0], &cmap).unwrap(), s0);
        assert_eq!(encode_script(&extracted[1], &cmap).unwrap(), s1);
    }
}
