//! mmbn-save: inspect and convert MMBN4 saves (.sav raw SRAM or .sps SharkPort).
//!
//! Parity port of `patch/tools/savetool.py` (format in `docs/re/save-and-flags.md`).
//! Usage:
//!   mmbn-save [--root <MMBN4-Decomp>] [--convert] FILE...
//!   mmbn-save list|info|backup|restore|import|export ...   (E-1 save manager, see mgr.rs)

mod mgr;

use std::env;
use std::fs;
use std::path::{Path, PathBuf};
use std::process::ExitCode;

const SRAM_USED: usize = 0x73D2;
const KEY_AT: usize = 0x1554;
const SHIFT_AT: usize = 0x1550;
const BLOCK_BASE: usize = 0x2130;
const PROGRESS: usize = 0x84;
const FLAGS: usize = 0x118;
const GAMESTATE: usize = 0x0;
const CHIP_TABLE: usize = 0x197EC;
const CHIP_SIZE: usize = 0x2C;
const CHIP_COUNT: usize = 389;

const SOUL_NAMES: [&str; 12] = [
    "Roll", "Guts", "Wind", "Search", "Fire", "Thunder",
    "Proto", "Number", "Metal", "Junk", "Aqua", "Wood",
];

fn read_u16_le(d: &[u8], off: usize) -> u16 {
    u16::from_le_bytes([d[off], d[off + 1]])
}

fn read_u32_le(d: &[u8], off: usize) -> u32 {
    u32::from_le_bytes([d[off], d[off + 1], d[off + 2], d[off + 3]])
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
enum ChipClass {
    Standard,
    Secret,
    Mega,
    Giga,
    Pa,
}

/// Extracts the SRAM from raw bytes: a SharkPort .sps is unwrapped, anything
/// else is taken as a raw .sav. Bounds-checked (a truncated .sps is an error).
fn read_sram_bytes(d: &[u8]) -> Result<Vec<u8>, String> {
    Ok(read_sram_full(d)?.0)
}

fn read_sram_full(d: &[u8]) -> Result<(Vec<u8>, Option<String>), String> {
    if d.len() >= 17 && &d[4..17] == b"SharkPortSave" {
        let trunc = || "truncated SharkPortSave".to_string();
        let u32_at = |p: usize| -> Result<usize, String> {
            d.get(p..p + 4).map(|b| u32::from_le_bytes([b[0], b[1], b[2], b[3]]) as usize).ok_or_else(trunc)
        };
        let mut p = 4 + u32_at(0)? + 4;
        for _ in 0..3 {
            p = p.checked_add(4 + u32_at(p)?).ok_or_else(trunc)?;
        }
        let size = u32_at(p)?;
        p += 4;
        if size < 0x1C || p + size > d.len() {
            return Err(trunc());
        }
        let header = &d[p..p + 0x1C];
        let code = String::from_utf8_lossy(&header[12..16]).to_string();
        Ok((d[p + 0x1C..p + size].to_vec(), Some(code)))
    } else {
        Ok((d.to_vec(), None))
    }
}

fn read_sram(path: &Path) -> Result<(Vec<u8>, Option<String>), String> {
    let d = fs::read(path).map_err(|e| format!("{}: {}", path.display(), e))?;
    read_sram_full(&d).map_err(|e| format!("{}: {}", path.display(), e))
}

fn decode_sram(sram: &[u8]) -> Result<(Vec<u8>, usize, Option<&'static str>), String> {
    if sram.len() < SRAM_USED {
        return Err(format!("save too small ({} bytes < {})", sram.len(), SRAM_USED));
    }
    let key = sram[KEY_AT];
    let mut dec: Vec<u8> = sram[..SRAM_USED].iter().map(|&b| b ^ key).collect();
    dec[KEY_AT..KEY_AT + 4].copy_from_slice(&sram[KEY_AT..KEY_AT + 4]);

    let shift = (read_u32_le(&dec, SHIFT_AT) & 0x1FE) as usize;
    let blk = BLOCK_BASE + shift;
    let prog = blk + PROGRESS;
    if prog + 0x60 > dec.len() {
        return Err(format!("invalid save shift 0x{:X}", shift));
    }

    let stored = read_u32_le(&dec, prog + 0x34);
    let mut total: u32 = 0;
    for (i, &b) in dec.iter().enumerate() {
        if !(prog + 0x34..prog + 0x38).contains(&i) {
            total = total.wrapping_add(b as u32);
        }
    }
    let version = if total.wrapping_add(0x16) == stored {
        Some("Red Sun")
    } else if total.wrapping_add(0x22) == stored {
        Some("Blue Moon")
    } else {
        None
    };
    Ok((dec, blk, version))
}

fn load_chip_classes(root: &Path) -> Option<Vec<Option<ChipClass>>> {
    let rom_path = root.join("roms").join("bn4_rs_us.gba");
    let d = fs::read(rom_path).ok()?;
    if d.len() < CHIP_TABLE + CHIP_COUNT * CHIP_SIZE {
        return None;
    }
    let mut out = Vec::with_capacity(CHIP_COUNT);
    for i in 0..CHIP_COUNT {
        let r = &d[CHIP_TABLE + i * CHIP_SIZE..CHIP_TABLE + (i + 1) * CHIP_SIZE];
        let number = read_u16_le(r, 0x1C);
        let lib = r[8];
        let cls = if lib == 0 && number > 150 {
            Some(ChipClass::Secret)
        } else {
            match lib {
                0 => Some(ChipClass::Standard),
                1 => Some(ChipClass::Mega),
                2 => Some(ChipClass::Giga),
                4 => Some(ChipClass::Pa),
                _ => None,
            }
        };
        let keep = (r[9] & 0x40) != 0 || cls == Some(ChipClass::Pa);
        out.push(if keep { cls } else { None });
    }
    Some(out)
}

fn format_summary(path: &Path, classes: Option<&[Option<ChipClass>]>) -> Result<String, String> {
    let (sram, code) = read_sram(path)?;
    let (dec, blk, version) = decode_sram(&sram)?;
    let name = path.file_name().and_then(|s| s.to_str()).unwrap_or("?");
    let prog = blk + PROGRESS;
    let gs = blk + GAMESTATE;

    if &dec[prog + 0x54..prog + 0x54 + 11] != b"ROCKMANEXE4" {
        return Ok(format!("{}: not a BN4 save (magic missing)", name));
    }

    let flags = &dec[blk + FLAGS..blk + FLAGS + 0x3E0];
    let fl = |n: usize| -> bool { (flags[n >> 3] & (0x80u8 >> (n & 7))) != 0 };

    let secs = read_u32_le(&dec, prog + 0x2C) / 60;
    let souls: Vec<&str> = (0..12).filter(|&i| fl(0x17 + i)).map(|i| SOUL_NAMES[i]).collect();
    let souls_str = if souls.is_empty() {
        "-".to_string()
    } else {
        souls.join(",")
    };

    let libtxt = if let Some(cls_list) = classes {
        let (mut std_c, mut sec_c, mut meg_c, mut gig_c, mut pa_c) = (0u32, 0u32, 0u32, 0u32, 0u32);
        for (i, c) in cls_list.iter().enumerate() {
            if let Some(kind) = c {
                if fl(0x16C0 + i) {
                    match kind {
                        ChipClass::Standard => std_c += 1,
                        ChipClass::Secret => sec_c += 1,
                        ChipClass::Mega => meg_c += 1,
                        ChipClass::Giga => gig_c += 1,
                        ChipClass::Pa => pa_c += 1,
                    }
                }
            }
        }
        format!("standard={} secret={} mega={} giga={} pa={}", std_c, sec_c, meg_c, gig_c, pa_c)
    } else {
        "(no ROM)".to_string()
    };

    let ver_str = version.unwrap_or("CHECKSUM MISMATCH");
    let code_str = code.map(|c| format!(" [{}]", c)).unwrap_or_default();
    Ok(format!(
        "{}: {}{} playthrough={} time={}:{:02} zenny={} bugfrags={} hp={}/{} (base {}) cleared={} souls={}:{} library: {}",
        name,
        ver_str,
        code_str,
        dec[prog + 0xD] as u32 + 1,
        secs / 3600,
        (secs / 60) % 60,
        read_u32_le(&dec, gs + 0x74),
        read_u32_le(&dec, gs + 0x78),
        read_u16_le(&dec, gs + 0x20),
        read_u16_le(&dec, prog + 0x14),
        read_u16_le(&dec, prog + 0x16),
        if fl(0x500) { "yes" } else { "no" },
        souls.len(),
        souls_str,
        libtxt
    ))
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
    if let Some(cmd) = args.first() {
        if ["list", "info", "backup", "restore", "import", "export"].contains(&cmd.as_str()) {
            return match mgr::run(cmd, &args[1..]) {
                Ok(()) => ExitCode::SUCCESS,
                Err(e) => {
                    eprintln!("error: {}", e);
                    ExitCode::from(1)
                }
            };
        }
    }
    let mut root = find_root();
    let mut convert = false;
    let mut files: Vec<PathBuf> = Vec::new();

    let mut i = 0;
    while i < args.len() {
        match args[i].as_str() {
            "--convert" => convert = true,
            "--root" => {
                i += 1;
                if i < args.len() {
                    root = PathBuf::from(&args[i]);
                }
            }
            _ => files.push(PathBuf::from(&args[i])),
        }
        i += 1;
    }

    if files.is_empty() {
        eprintln!("Usage: mmbn-save [--root <MMBN4-Decomp>] [--convert] FILE...
{}", mgr::USAGE);
        return ExitCode::from(1);
    }

    let classes = load_chip_classes(&root);
    let out_dir = root.join("build").join("saves");

    for f in &files {
        match format_summary(f, classes.as_deref()) {
            Ok(line) => println!("{}", line),
            Err(e) => {
                eprintln!("error: {}", e);
                return ExitCode::from(1);
            }
        }
        if convert {
            match read_sram(f) {
                Ok((sram, _)) => {
                    let _ = fs::create_dir_all(&out_dir);
                    let stem = f.file_stem().and_then(|s| s.to_str()).unwrap_or("save");
                    let dst = out_dir.join(format!("{}.sav", stem));
                    let slice = &sram[..sram.len().min(0x8000)];
                    if let Err(e) = fs::write(&dst, slice) {
                        eprintln!("write error {}: {}", dst.display(), e);
                        return ExitCode::from(1);
                    }
                    println!("  -> {}", dst.display());
                }
                Err(e) => {
                    eprintln!("error: {}", e);
                    return ExitCode::from(1);
                }
            }
        }
    }
    ExitCode::SUCCESS
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn checksum_roundtrip_rs_and_bm() {
        let mut sram = vec![0u8; 0x8000];
        let key = 0x5Au8;
        let shift = 0x20u32;
        let blk = BLOCK_BASE + shift as usize;
        let prog = blk + PROGRESS;

        sram[SHIFT_AT..SHIFT_AT + 4].copy_from_slice(&shift.to_le_bytes());
        sram[KEY_AT..KEY_AT + 4].copy_from_slice(&[key, 0x11, 0x22, 0x33]);
        sram[prog + 0x54..prog + 0x54 + 11].copy_from_slice(b"ROCKMANEXE4");

        let sum: u32 = sram[..SRAM_USED].iter().map(|&b| b as u32).sum();
        for (bonus, expected) in [(0x16u32, "Red Sun"), (0x22u32, "Blue Moon")] {
            let mut s = sram.clone();
            let chk = sum + bonus;
            s[prog + 0x34..prog + 0x38].copy_from_slice(&chk.to_le_bytes());
            let mut enc: Vec<u8> = s.iter().map(|&b| b ^ key).collect();
            enc[KEY_AT..KEY_AT + 4].copy_from_slice(&[key, 0x11, 0x22, 0x33]);

            let (_, got_blk, ver) = decode_sram(&enc).unwrap();
            assert_eq!(got_blk, blk);
            assert_eq!(ver, Some(expected));
        }
    }
}
