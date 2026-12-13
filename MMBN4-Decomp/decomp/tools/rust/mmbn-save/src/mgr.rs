//! E-1 save manager: list / backup / restore / info / import / export.
//!
//! Pure `std`. The C port (`ports/pc/src/savemgr.c`) implements the same
//! rules, so a backup made by one is readable by the other:
//!   * backups live in `<dir>/backups/<CODE>_<YYYYMMDD>-<HHMMSS>[_nnn].sav` (UTC),
//!   * every write to a live save makes a backup of the old file first,
//!   * a save is accepted only if magic and checksum pass (`VerifySaveMagic`
//!     and `VerifySaveChecksum` of the game, see docs/re/save-and-flags.md).

use super::{decode_sram, read_sram_bytes, read_u16_le, read_u32_le, SRAM_USED};
use std::env;
use std::fs;
use std::path::{Path, PathBuf};
use std::time::{SystemTime, UNIX_EPOCH};

pub const SAV_SIZE: usize = 0x8000;
pub const DEFAULT_KEEP: usize = 10;
const SPS_SRAM: usize = 0x10000;

const SOUL_NAMES: [&str; 12] = [
    "Roll", "Guts", "Wind", "Search", "Fire", "Thunder",
    "Proto", "Number", "Metal", "Junk", "Aqua", "Wood",
];

/// Violet Eclipse completion flags (from patch/src; tentative labels).
const VE_FLAGS: [(usize, &str); 6] = [
    (0x500, "Game cleared"),
    (0x06F, "Bass defeated"),
    (0xE72, "Duo chip D granted (WP-D2)"),
    (0xE5C, "Boss SP+ unlocked"),
    (0xE58, "Frequency Tuner bit 0"),
    (0xE59, "Frequency Tuner bit 1"),
];

#[derive(Debug)]
pub struct SaveInfo {
    pub version: &'static str,
    pub code: &'static str,
    pub playthrough: u32,
    pub frames: u32,
    pub zenny: u32,
    pub bugfrags: u32,
    pub hp: u16,
    pub max_hp: u16,
    pub souls: Vec<&'static str>,
    pub library: usize,
    pub folder_chips: usize,
    pub ve: Vec<(&'static str, bool)>,
}

/// Strict validation: size, magic, checksum. Returns a plain-language error.
pub fn validate(sram: &[u8]) -> Result<SaveInfo, String> {
    if sram.len() < SRAM_USED {
        return Err(format!("too small to be a BN4 save ({} bytes, need at least {})", sram.len(), SRAM_USED));
    }
    if sram.len() != SAV_SIZE && sram.len() != SPS_SRAM {
        return Err(format!("unexpected save size {} (expected 32768)", sram.len()));
    }
    let (dec, blk, version) = decode_sram(sram)?;
    let prog = blk + 0x84;
    if &dec[prog + 0x54..prog + 0x54 + 20] != b"ROCKMANEXE4 20031022" {
        return Err("magic number missing (not a BN4 save, or corrupted)".into());
    }
    let version = version.ok_or("checksum mismatch (the save is corrupted or from another game)")?;
    let fl = |n: usize| (dec[blk + 0x118 + (n >> 3)] & (0x80u8 >> (n & 7))) != 0;
    let souls: Vec<&'static str> = (0..12).filter(|&i| fl(0x17 + i)).map(|i| SOUL_NAMES[i]).collect();
    let folder_chips = (0..90)
        .filter(|&i| read_u16_le(&dec, blk + 0x4FC + i * 2) & 0x1FF != 0)
        .count();
    Ok(SaveInfo {
        version,
        code: if version == "Red Sun" { "B4WE" } else { "B4BE" },
        playthrough: dec[prog + 0xD] as u32 + 1,
        frames: read_u32_le(&dec, prog + 0x2C),
        zenny: read_u32_le(&dec, blk + 0x74),
        bugfrags: read_u32_le(&dec, blk + 0x78),
        hp: read_u16_le(&dec, blk + 0x20),
        max_hp: read_u16_le(&dec, prog + 0x14),
        souls,
        library: (0..512).filter(|&i| fl(0x16C0 + i)).count(),
        folder_chips,
        ve: VE_FLAGS.iter().map(|&(f, n)| (n, fl(f))).collect(),
    })
}

pub fn summary(i: &SaveInfo) -> String {
    let s = i.frames / 60;
    format!(
        "{} [{}] playthrough {} time {}:{:02}:{:02} zenny {} souls {}/12 library {}/512",
        i.version, i.code, i.playthrough, s / 3600, (s / 60) % 60, s % 60, i.zenny, i.souls.len(), i.library
    )
}

fn print_info(i: &SaveInfo) {
    let s = i.frames / 60;
    println!("Version:       {} ({})", i.version, i.code);
    println!("Playthrough:   {}", i.playthrough);
    println!("Play time:     {}:{:02}:{:02}", s / 3600, (s / 60) % 60, s % 60);
    println!("Zenny/BugFrag: {} / {}", i.zenny, i.bugfrags);
    println!("HP:            {}/{}", i.hp, i.max_hp);
    println!(
        "Souls:         {}/12 {}",
        i.souls.len(),
        if i.souls.is_empty() { "-".to_string() } else { i.souls.join(",") }
    );
    println!("Chips:         {} obtained in the Library, {} filled folder slots", i.library, i.folder_chips);
    println!("Violet Eclipse flags:");
    for (n, on) in &i.ve {
        println!("  [{}] {}", if *on { "x" } else { " " }, n);
    }
}

// ---------- time ----------

/// (y, m, d, hh, mm, ss) in UTC.
pub fn utc_now() -> (i64, u32, u32, u32, u32, u32) {
    let secs = SystemTime::now().duration_since(UNIX_EPOCH).map(|d| d.as_secs()).unwrap_or(0) as i64;
    let days = secs.div_euclid(86400);
    let rem = secs.rem_euclid(86400);
    let z = days + 719468;
    let era = z.div_euclid(146097);
    let doe = z.rem_euclid(146097);
    let yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    let mp = (5 * doy + 2) / 153;
    let d = (doy - (153 * mp + 2) / 5 + 1) as u32;
    let m = if mp < 10 { mp + 3 } else { mp - 9 } as u32;
    let y = yoe + era * 400 + if m <= 2 { 1 } else { 0 };
    (y, m, d, (rem / 3600) as u32, ((rem / 60) % 60) as u32, (rem % 60) as u32)
}

fn stamp() -> String {
    let (y, mo, d, h, mi, s) = utc_now();
    format!("{:04}{:02}{:02}-{:02}{:02}{:02}", y, mo, d, h, mi, s)
}

// ---------- data dir ----------

pub fn default_dir() -> PathBuf {
    if let Ok(d) = env::var("MMBN4_DATA_DIR") {
        return PathBuf::from(d);
    }
    match env::var("APPDATA") {
        Ok(a) => PathBuf::from(a).join("MMBN4Overhaul").join("PC"),
        Err(_) => PathBuf::from("."),
    }
}

fn is_code(s: &str) -> bool {
    s.len() == 4 && s.bytes().all(|b| b.is_ascii_alphanumeric())
}

/// Writes through a temp file and a rename so a crash never leaves half a save.
fn write_atomic(path: &Path, data: &[u8]) -> Result<(), String> {
    let tmp = path.with_extension("sav.tmp");
    fs::write(&tmp, data).map_err(|e| format!("{}: {}", tmp.display(), e))?;
    fs::rename(&tmp, path).map_err(|e| format!("{}: {}", path.display(), e))
}

/// Copies `src` to `<dir>/backups/<code>_<stamp>.sav` and keeps the newest `keep`.
pub fn backup_file(dir: &Path, code: &str, src: &Path, keep: usize) -> Result<Option<PathBuf>, String> {
    if !src.exists() {
        return Ok(None);
    }
    let bdir = dir.join("backups");
    fs::create_dir_all(&bdir).map_err(|e| format!("{}: {}", bdir.display(), e))?;
    let base = format!("{}_{}", code, stamp());
    let mut dst = bdir.join(format!("{}.sav", base));
    let mut n = 1;
    while dst.exists() {
        dst = bdir.join(format!("{}_{:03}.sav", base, n));
        n += 1;
    }
    fs::copy(src, &dst).map_err(|e| format!("backup {}: {}", dst.display(), e))?;
    prune(&bdir, code, keep);
    Ok(Some(dst))
}

pub fn list_backups(dir: &Path, code: Option<&str>) -> Vec<PathBuf> {
    let mut v: Vec<PathBuf> = fs::read_dir(dir.join("backups"))
        .map(|rd| rd.filter_map(|e| e.ok()).map(|e| e.path()).collect())
        .unwrap_or_default();
    v.retain(|p| {
        let n = p.file_name().and_then(|s| s.to_str()).unwrap_or("");
        n.ends_with(".sav") && n.len() > 5 && n.as_bytes()[4] == b'_' && code.map_or(true, |c| n.starts_with(c))
    });
    v.sort();
    v
}

fn prune(bdir: &Path, code: &str, keep: usize) {
    let all = list_backups(bdir.parent().unwrap(), Some(code));
    if all.len() > keep {
        for p in &all[..all.len() - keep] {
            let _ = fs::remove_file(p);
        }
    }
}

fn live_saves(dir: &Path) -> Vec<(String, PathBuf)> {
    let mut v: Vec<(String, PathBuf)> = fs::read_dir(dir)
        .map(|rd| {
            rd.filter_map(|e| e.ok())
                .map(|e| e.path())
                .filter_map(|p| {
                    let st = p.file_stem()?.to_str()?.to_string();
                    (p.extension()?.to_str()? == "sav" && is_code(&st)).then(|| (st, p))
                })
                .collect()
        })
        .unwrap_or_default();
    v.sort();
    v
}

// ---------- SharkPort ----------

fn push_str(out: &mut Vec<u8>, s: &str) {
    out.extend_from_slice(&(s.len() as u32).to_le_bytes());
    out.extend_from_slice(s.as_bytes());
}

fn crc32(data: &[u8]) -> u32 {
    let mut c = 0xFFFF_FFFFu32;
    for &b in data {
        c ^= b as u32;
        for _ in 0..8 {
            c = if c & 1 != 0 { (c >> 1) ^ 0xEDB8_8320 } else { c >> 1 };
        }
    }
    !c
}

/// Builds a SharkPort .sps from a 32 KB save. The 4-byte trailer's algorithm
/// is not documented; we write CRC-32 of the payload (importers don't check it).
pub fn to_sps(sav: &[u8], version: &str) -> Vec<u8> {
    let (title, tag) = if version == "Red Sun" { ("MEGAMANBN4RS", 0x3078u16) } else { ("MEGAMANBN4BM", 0x30A3u16) };
    let code = if version == "Red Sun" { "B4WE" } else { "B4BE" };
    let (y, mo, d, h, mi, s) = utc_now();
    let date = format!("{:02}/{:02}/{:04} {:02}:{:02}:{:02} {}.m.", d, mo, y, (h + 11) % 12 + 1, mi, s, if h < 12 { "a" } else { "p" });
    let mut o = Vec::new();
    push_str(&mut o, "SharkPortSave");
    o.extend_from_slice(&0x000F_0000u32.to_le_bytes());
    push_str(&mut o, title);
    push_str(&mut o, &date);
    push_str(&mut o, "MMBN4 Violet Eclipse");
    o.extend_from_slice(&((0x1C + SPS_SRAM) as u32).to_le_bytes());
    o.extend_from_slice(title.as_bytes());
    o.extend_from_slice(code.as_bytes());
    o.extend_from_slice(&[0, 0]);
    o.extend_from_slice(&tag.to_le_bytes());
    o.extend_from_slice(&1u32.to_le_bytes());
    o.extend_from_slice(&[0u8; 4]);
    let mut payload = sav.to_vec();
    payload.resize(SPS_SRAM, 0);
    o.extend_from_slice(&payload);
    let c = crc32(&payload);
    o.extend_from_slice(&c.to_le_bytes());
    o
}

/// Reads any supported file and returns the 32 KB save (validated).
pub fn load_any(path: &Path) -> Result<(Vec<u8>, SaveInfo), String> {
    let raw = fs::read(path).map_err(|e| format!("{}: {}", path.display(), e))?;
    let sram = read_sram_bytes(&raw).map_err(|e| format!("{}: {}", path.display(), e))?;
    let sav = sram[..sram.len().min(SAV_SIZE)].to_vec();
    let info = validate(&sav).map_err(|e| format!("{}: refused: {}", path.display(), e))?;
    if sram.len() > SAV_SIZE && sram[SAV_SIZE..].iter().any(|&b| b != 0) {
        eprintln!("note: bytes after 32 KB are not zero; they are dropped (BN4 uses 32 KB)");
    }
    Ok((sav, info))
}

// ---------- commands ----------

struct Opts {
    dir: PathBuf,
    keep: usize,
    force: bool,
    code: Option<String>,
    rest: Vec<String>,
}

fn parse(args: &[String]) -> Result<Opts, String> {
    let mut o = Opts { dir: default_dir(), keep: DEFAULT_KEEP, force: false, code: None, rest: vec![] };
    let mut i = 0;
    while i < args.len() {
        let need = |i: usize| args.get(i + 1).cloned().ok_or(format!("{} needs a value", args[i]));
        match args[i].as_str() {
            "--dir" => { o.dir = PathBuf::from(need(i)?); i += 1; }
            "--keep" => { o.keep = need(i)?.parse().map_err(|_| "bad --keep")?; i += 1; }
            "--code" => { o.code = Some(need(i)?); i += 1; }
            "--force" => o.force = true,
            a => o.rest.push(a.to_string()),
        }
        i += 1;
    }
    Ok(o)
}

pub const USAGE: &str = "\
mmbn-save subcommands (all take [--dir DIR]; default %APPDATA%\\MMBN4Overhaul\\PC or $MMBN4_DATA_DIR):
  list                          live saves and backups with a one-line summary
  info FILE|CODE                full details (version, time, Souls, chips, Violet Eclipse flags)
  backup [--keep N]             back up every live save now (default keeps the last 10 per save)
  restore BACKUP               put a backup back (the current save is backed up first)
  import FILE [--code CODE] [--force]   .sav / .sps / 3DS / Wii U save -> live save (validated)
  export CODE|FILE DST          DST ending in .sps writes SharkPort, anything else raw .sav";

pub fn run(cmd: &str, args: &[String]) -> Result<(), String> {
    let o = parse(args)?;
    let resolve = |s: &str| -> PathBuf {
        if is_code(s) && !Path::new(s).exists() { o.dir.join(format!("{}.sav", s)) } else { PathBuf::from(s) }
    };
    match cmd {
        "list" => {
            println!("Saves in {}", o.dir.display());
            let live = live_saves(&o.dir);
            if live.is_empty() { println!("  (none)"); }
            for (c, p) in &live {
                match fs::read(p).map_err(|e| e.to_string()).and_then(|d| validate(&d)) {
                    Ok(i) => println!("  {}  {}", c, summary(&i)),
                    Err(e) => println!("  {}  INVALID: {}", c, e),
                }
            }
            println!("Backups:");
            let bs = list_backups(&o.dir, None);
            if bs.is_empty() { println!("  (none)"); }
            for p in bs {
                let n = p.file_name().unwrap().to_string_lossy().to_string();
                match fs::read(&p).map_err(|e| e.to_string()).and_then(|d| validate(&d)) {
                    Ok(i) => println!("  {}  {}", n, summary(&i)),
                    Err(e) => println!("  {}  INVALID: {}", n, e),
                }
            }
            Ok(())
        }
        "info" => {
            let f = o.rest.first().ok_or("info needs a FILE or a save code")?;
            let (_, i) = load_any(&resolve(f))?;
            print_info(&i);
            Ok(())
        }
        "backup" => {
            let live = live_saves(&o.dir);
            if live.is_empty() { return Err(format!("no saves in {}", o.dir.display())); }
            for (c, p) in live {
                if let Err(e) = fs::read(&p).map_err(|e| e.to_string()).and_then(|d| validate(&d)) {
                    eprintln!("warning: {}.sav does not validate ({}); backing it up anyway", c, e);
                }
                if let Some(b) = backup_file(&o.dir, &c, &p, o.keep)? { println!("backup: {}", b.display()); }
            }
            Ok(())
        }
        "restore" => {
            let b = o.rest.first().ok_or("restore needs a backup file (see `list`)")?;
            let mut bp = PathBuf::from(b);
            if !bp.exists() { bp = o.dir.join("backups").join(b); }
            let (sav, info) = load_any(&bp)?;
            let dst = o.dir.join(format!("{}.sav", info.code));
            fs::create_dir_all(&o.dir).map_err(|e| e.to_string())?;
            if let Some(b) = backup_file(&o.dir, info.code, &dst, o.keep)? { println!("current save backed up: {}", b.display()); }
            write_atomic(&dst, &sav)?;
            println!("restored {} -> {}", bp.display(), dst.display());
            Ok(())
        }
        "import" => {
            let f = o.rest.first().ok_or("import needs a file")?;
            let (sav, info) = load_any(Path::new(f))?;
            let code = o.code.clone().unwrap_or(info.code.to_string());
            if !is_code(&code) { return Err("bad --code".into()); }
            if code != info.code && !o.force {
                return Err(format!("the save is {} ({}) but --code says {}; use --force to override", info.version, info.code, code));
            }
            let dst = o.dir.join(format!("{}.sav", code));
            fs::create_dir_all(&o.dir).map_err(|e| e.to_string())?;
            if let Some(b) = backup_file(&o.dir, &code, &dst, o.keep)? { println!("current save backed up: {}", b.display()); }
            write_atomic(&dst, &sav)?;
            println!("imported {} -> {} ({})", f, dst.display(), summary(&info));
            Ok(())
        }
        "export" => {
            if o.rest.len() < 2 { return Err("export needs a source (CODE or file) and a destination".into()); }
            let (sav, info) = load_any(&resolve(&o.rest[0]))?;
            let dst = PathBuf::from(&o.rest[1]);
            let bytes = if dst.extension().map_or(false, |e| e.eq_ignore_ascii_case("sps")) { to_sps(&sav, info.version) } else { sav };
            if let Some(p) = dst.parent() { if !p.as_os_str().is_empty() { let _ = fs::create_dir_all(p); } }
            fs::write(&dst, bytes).map_err(|e| format!("{}: {}", dst.display(), e))?;
            println!("exported {} ({})", dst.display(), summary(&info));
            Ok(())
        }
        _ => Err(format!("unknown subcommand {}\n{}", cmd, USAGE)),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::{BLOCK_BASE, KEY_AT, SHIFT_AT};

    fn synth(bonus: u32) -> Vec<u8> {
        let (key, shift) = (0x5Au8, 0x20u32);
        let prog = BLOCK_BASE + shift as usize + 0x84;
        let mut s = vec![0u8; SAV_SIZE];
        s[SHIFT_AT..SHIFT_AT + 4].copy_from_slice(&shift.to_le_bytes());
        s[KEY_AT..KEY_AT + 4].copy_from_slice(&[key, 1, 2, 3]);
        s[prog + 0x54..prog + 0x54 + 20].copy_from_slice(b"ROCKMANEXE4 20031022");
        let sum: u32 = s[..SRAM_USED].iter().map(|&b| b as u32).sum();
        s[prog + 0x34..prog + 0x38].copy_from_slice(&(sum + bonus).to_le_bytes());
        let mut enc: Vec<u8> = s.iter().map(|&b| b ^ key).collect();
        enc[KEY_AT..KEY_AT + 4].copy_from_slice(&[key, 1, 2, 3]);
        enc
    }

    #[test]
    fn validates_and_refuses_corruption() {
        assert_eq!(validate(&synth(0x16)).unwrap().code, "B4WE");
        assert_eq!(validate(&synth(0x22)).unwrap().code, "B4BE");
        let mut bad = synth(0x16);
        bad[0x3000] ^= 0xFF;
        assert!(validate(&bad).unwrap_err().contains("checksum"));
        assert!(validate(&bad[..100]).is_err());
    }

    #[test]
    fn sps_roundtrip_is_byte_identical() {
        let sav = synth(0x22);
        let sps = to_sps(&sav, "Blue Moon");
        let back = read_sram_bytes(&sps).unwrap();
        assert_eq!(&back[..SAV_SIZE], &sav[..]);
        assert!(back[SAV_SIZE..].iter().all(|&b| b == 0));
        assert!(read_sram_bytes(&sps[..60]).is_err());
    }
}
