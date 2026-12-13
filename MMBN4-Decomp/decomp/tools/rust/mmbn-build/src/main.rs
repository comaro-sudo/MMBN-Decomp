//! mmbn-build: Rust port of patch/build.py and patch/tools/release.py (R-3).
//!
//!   mmbn-build [all|bm|rs] [--hello] [--public] [--check] [--rust-bps] [--build-dir DIR]
//!   mmbn-build release [--no-zip] [--name NAME] [--build-dir DIR]
//!
//! Run from MMBN4-Decomp/ (or anywhere under it). armips, flips and TextPet stay external tools, called
//! exactly as build.py calls them. The BPS is created with flips by default (byte-identical to build.py);
//! `--rust-bps` creates it with the pure-Rust encoder of mmbn-patcher instead (valid, but a different, larger
//! file). The round-trip check always uses mmbn-patcher's apply. Set MMBN_BUILD_DIR (or --build-dir) to write
//! somewhere other than build/. MMBN_PYTHON names the Python used for the chip-art scripts (default `python`).

use mmbn_patcher::{apply_bps, create_bps};
use std::collections::BTreeSet;
use std::env;
use std::fs;
use std::path::{Path, PathBuf};
use std::process::{self, Command};

// ---------------------------------------------------------------- small helpers

fn fail(msg: &str) -> ! {
    eprintln!("ERROR: {msg}");
    process::exit(1);
}

fn posix(p: &Path) -> String {
    p.to_string_lossy().replace('\\', "/")
}

fn clean(p: PathBuf) -> PathBuf {
    let s = p.to_string_lossy().to_string();
    match s.strip_prefix(r"\\?\") {
        Some(r) => PathBuf::from(r),
        None => p,
    }
}

fn read(p: &Path) -> Vec<u8> {
    fs::read(p).unwrap_or_else(|e| fail(&format!("cannot read {}: {e}", p.display())))
}

fn write(p: &Path, d: &[u8]) {
    fs::write(p, d).unwrap_or_else(|e| fail(&format!("cannot write {}: {e}", p.display())));
}

fn mkdir(p: &Path) {
    fs::create_dir_all(p).unwrap_or_else(|e| fail(&format!("cannot create {}: {e}", p.display())));
}

fn rel(root: &Path, p: &Path) -> String {
    p.strip_prefix(root).unwrap_or(p).to_string_lossy().replace('\\', "/")
}

// ---------------------------------------------------------------- SHA-1

fn sha1(data: &[u8]) -> String {
    let mut h: [u32; 5] = [0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0];
    let mut process = |blk: &[u8]| {
        let mut w = [0u32; 80];
        for i in 0..16 {
            w[i] = u32::from_be_bytes([blk[4 * i], blk[4 * i + 1], blk[4 * i + 2], blk[4 * i + 3]]);
        }
        for i in 16..80 {
            w[i] = (w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16]).rotate_left(1);
        }
        let [mut a, mut b, mut c, mut d, mut e] = h;
        for (i, wi) in w.iter().enumerate() {
            let (f, k) = match i {
                0..=19 => ((b & c) | (!b & d), 0x5A827999),
                20..=39 => (b ^ c ^ d, 0x6ED9EBA1),
                40..=59 => ((b & c) | (b & d) | (c & d), 0x8F1BBCDC),
                _ => (b ^ c ^ d, 0xCA62C1D6u32),
            };
            let t = a.rotate_left(5).wrapping_add(f).wrapping_add(e).wrapping_add(k).wrapping_add(*wi);
            e = d;
            d = c;
            c = b.rotate_left(30);
            b = a;
            a = t;
        }
        h[0] = h[0].wrapping_add(a);
        h[1] = h[1].wrapping_add(b);
        h[2] = h[2].wrapping_add(c);
        h[3] = h[3].wrapping_add(d);
        h[4] = h[4].wrapping_add(e);
    };
    let mut chunks = data.chunks_exact(64);
    for blk in &mut chunks {
        process(blk);
    }
    let rem = chunks.remainder();
    let mut tail = rem.to_vec();
    tail.push(0x80);
    while tail.len() % 64 != 56 {
        tail.push(0);
    }
    tail.extend_from_slice(&((data.len() as u64) * 8).to_be_bytes());
    for blk in tail.chunks_exact(64) {
        process(blk);
    }
    h.iter().map(|x| format!("{x:08x}")).collect()
}

// ---------------------------------------------------------------- configuration

struct Version {
    key: &'static str,
    name: &'static str,
    rom_file: &'static str,
    sha1: &'static str,
    version_file: &'static str,
    chip_table: &'static str,
    reward_rows: u32,
    icon_pal: u32,
    text_archives: &'static [(&'static str, u32)],
}

const VERSIONS: [Version; 2] = [
    Version {
        key: "bm",
        name: "Blue Moon (USA)",
        rom_file: "bn4_bm_us.gba",
        sha1: "5e017c803ddc768efb8010314b46bc17e9757f71",
        version_file: "bm/version.asm",
        chip_table: "bn4b_chip_table.asm",
        reward_rows: 0x080F5F5C,
        icon_pal: 0x08747AEC,
        text_archives: &[("CHIP_NAMES_1", 0x748708), ("CHIP_DESCS_1", 0x74EACC)],
    },
    Version {
        key: "rs",
        name: "Red Sun (USA)",
        rom_file: "bn4_rs_us.gba",
        sha1: "a97e96a7da03abd70f7953328e511b9fa29179f1",
        version_file: "rs/version.asm",
        chip_table: "bn4r_chip_table.asm",
        reward_rows: 0x080F5F50,
        icon_pal: 0x08747FF8,
        text_archives: &[("CHIP_NAMES_1", 0x748C14), ("CHIP_DESCS_1", 0x74F03C)],
    },
];
const REWARD_ROWS_SIZE: usize = 276 * 40;

struct Ctx {
    root: PathBuf,
    patch: PathBuf,
    build: PathBuf,
    armips: PathBuf,
    flips: PathBuf,
    textpet_dir: PathBuf,
    textpet: PathBuf,
    chip_tables: PathBuf,
    rust_bps: bool,
    python: String,
}

impl Ctx {
    fn rom(&self, v: &Version) -> PathBuf {
        self.root.join("roms").join(v.rom_file)
    }
}

fn find_root() -> PathBuf {
    let mut starts = vec![env::current_dir().unwrap_or_default()];
    if let Ok(exe) = env::current_exe() {
        starts.push(exe);
    }
    for s in starts {
        let mut p: Option<&Path> = Some(&s);
        while let Some(d) = p {
            if d.join("patch").join("build.py").exists() {
                return clean(std::path::absolute(d).unwrap_or(d.to_path_buf()));
            }
            p = d.parent();
        }
    }
    fail("run from MMBN4-Decomp/ (patch/build.py not found)");
}

// ---------------------------------------------------------------- running tools

/// Python's run(): fail on non-zero exit, print non-blank output lines except "Please wait".
fn run(cmd: &[String], cwd: &Path) {
    let name = Path::new(&cmd[0]).file_name().map(|s| s.to_string_lossy().to_string()).unwrap_or_default();
    let res = Command::new(&cmd[0])
        .args(&cmd[1..])
        .current_dir(cwd)
        .output()
        .unwrap_or_else(|e| fail(&format!("{name} could not start: {e}")));
    let text = format!("{}{}", String::from_utf8_lossy(&res.stdout), String::from_utf8_lossy(&res.stderr));
    let out: Vec<&str> = text.lines().filter(|l| !l.trim().is_empty() && !l.starts_with("Please wait")).collect();
    let out = out.join("\n");
    let out = out.trim();
    if !res.status.success() {
        fail(&format!("{name} failed ({}):\n{out}", res.status.code().unwrap_or(-1)));
    }
    if !out.is_empty() {
        println!("   {}", out.replace('\n', "\n   "));
    }
}

fn s(p: &Path) -> String {
    p.to_string_lossy().to_string()
}

fn armips(c: &Ctx, asm: &Path, rom_in: &Path, rom_out: &Path, version_file: &Path, extra: &[String]) {
    let mut cmd = vec![
        s(&c.armips),
        s(asm),
        "-strequ".into(),
        "ROM_IN".into(),
        posix(rom_in),
        "-strequ".into(),
        "ROM_OUT".into(),
        posix(rom_out),
        "-strequ".into(),
        "VERSION_FILE".into(),
        posix(version_file),
    ];
    cmd.extend_from_slice(extra);
    run(&cmd, asm.parent().unwrap());
}

fn fix_header_checksum(rom: &Path) {
    let mut d = read(rom);
    let sum: u32 = d[0xA0..0xBD].iter().map(|&b| b as u32).sum();
    d[0xBD] = (0u32.wrapping_sub(sum).wrapping_sub(0x19) & 0xFF) as u8;
    write(rom, &d);
}

fn check_inputs(c: &Ctx, v: &Version) {
    for tool in [&c.armips, &c.flips] {
        if !tool.exists() {
            fail(&format!("missing tool {} (see plan/01-setup-and-toolchain.md)", rel(&c.root, tool)));
        }
    }
    let rom = c.rom(v);
    if !rom.exists() {
        fail(&format!("missing ROM {} (see roms/README.md)", rel(&c.root, &rom)));
    }
    let got = sha1(&read(&rom));
    if got != v.sha1 {
        fail(&format!("{}: SHA-1 {got} does not match expected {}", v.rom_file, v.sha1));
    }
}

// ---------------------------------------------------------------- build steps

fn chip_art(c: &Ctx, v: &Version, public: bool) -> Vec<String> {
    let art_dir = c.root.join("ref").join("chip-art");
    let pngs = [("DUO", "duo_image.png"), ("GPP", "gpp_image.png")];
    let out = c.build.join("chipart").join(v.key);
    mkdir(&out);
    let official = !public && pngs.iter().all(|(_, f)| art_dir.join(f).exists());
    let pal = format!("0x{:08X}", v.icon_pal);
    let rom = s(&c.rom(v));
    if official {
        let mut cmd = vec![c.python.clone(), s(&c.patch.join("tools").join("chipart.py")), rom, pal, s(&out)];
        for (k, f) in pngs {
            cmd.push(format!("{}={}", k.to_lowercase(), s(&art_dir.join(f))));
        }
        run(&cmd, &c.root);
    } else {
        run(&[c.python.clone(), s(&c.patch.join("tools").join("chipart_emblem.py")), rom, pal, s(&out)], &c.root);
    }
    let mut args = vec!["-definelabel".to_string(), "CHIP_ART".into(), "1".into()];
    for (k, _) in pngs {
        for part in ["image", "pal", "icon"] {
            args.push("-strequ".into());
            args.push(format!("{k}_{}_BIN", part.to_uppercase()));
            args.push(posix(&out.join(format!("{}_{part}.bin", k.to_lowercase()))));
        }
    }
    args
}

fn other_reward_rows(c: &Ctx, key: &str) -> PathBuf {
    let other = if key == "bm" { "rs" } else { "bm" };
    let o = VERSIONS.iter().find(|v| v.key == other).unwrap();
    check_inputs(c, o);
    let data = read(&c.rom(o));
    let off = (o.reward_rows - 0x08000000) as usize;
    let out = c.build.join(format!("reward_rows_from_{other}.bin"));
    write(&out, &data[off..off + REWARD_ROWS_SIZE]);
    out
}

fn compile_new_text(c: &Ctx) -> Vec<String> {
    let src = c.patch.join("src").join("scripts").join("new");
    let mut tpls: Vec<PathBuf> = match fs::read_dir(&src) {
        Ok(rd) => rd.filter_map(|e| e.ok()).map(|e| e.path()).filter(|p| p.extension().map_or(false, |x| x == "tpl")).collect(),
        Err(_) => vec![],
    };
    tpls.sort();
    if tpls.is_empty() {
        return vec![];
    }
    if !c.textpet.exists() {
        fail(&format!("missing tool {} (see plan/text-insertion.md)", rel(&c.root, &c.textpet)));
    }
    let out_dir = c.build.join("text");
    mkdir(&out_dir);
    let mut args = vec![];
    for t in &tpls {
        if read(t).starts_with(&[0xef, 0xbb, 0xbf]) {
            fail(&format!("{} starts with a UTF-8 BOM; TextPet rejects it (save as UTF-8 without BOM)", rel(&c.root, t)));
        }
        let stem = t.file_stem().unwrap().to_string_lossy().to_string();
        let out = out_dir.join(format!("{stem}.bin"));
        let _ = fs::remove_file(&out);
        let res = Command::new(&c.textpet)
            .args(["load-plugins", "plugins", "game", "mmbn4", "read-text-archives"])
            .arg(t)
            .args(["--format", "tpl", "write-text-archives"])
            .arg(&out)
            .args(["--format", "bin"])
            .current_dir(&c.textpet_dir)
            .output()
            .unwrap_or_else(|e| fail(&format!("TextPet could not start: {e}")));
        let text = format!("{}{}", String::from_utf8_lossy(&res.stdout), String::from_utf8_lossy(&res.stderr));
        if !res.status.success() || text.contains("FATAL") || !out.exists() {
            let tail: String = text.chars().rev().take(1500).collect::<Vec<_>>().into_iter().rev().collect();
            fail(&format!("TextPet could not compile {}:\n{tail}", t.file_name().unwrap().to_string_lossy()));
        }
        args.push("-strequ".to_string());
        args.push(format!("{}_BIN", stem.to_uppercase()));
        args.push(posix(&out));
    }
    println!("   text: compiled {} new dialogue archive(s)", tpls.len());
    args
}

/// Emulates re.sub(r"^@archive\s+([A-Z0-9_]+)\s*$", ..., flags=re.M) including the greedy `\s*$` behaviour.
fn substitute_archives(text: &str, f: &mut dyn FnMut(&str) -> String) -> String {
    let chars: Vec<char> = text.chars().collect();
    let n = chars.len();
    let mut out = String::new();
    let mut i = 0;
    while i < n {
        let at_line_start = i == 0 || chars[i - 1] == '\n';
        if at_line_start && chars[i..].starts_with(&['@', 'a', 'r', 'c', 'h', 'i', 'v', 'e']) {
            let mut j = i + 8;
            let ws1 = j;
            while j < n && chars[j].is_whitespace() {
                j += 1;
            }
            if j > ws1 {
                let ns = j;
                while j < n && (chars[j].is_ascii_uppercase() || chars[j].is_ascii_digit() || chars[j] == '_') {
                    j += 1;
                }
                if j > ns {
                    let name: String = chars[ns..j].iter().collect();
                    let mut e = j;
                    while e < n && chars[e].is_whitespace() {
                        e += 1;
                    }
                    // backtrack until `$` (end of text or before '\n') holds
                    let mut end = None;
                    let mut k = e;
                    loop {
                        if k == n || chars[k] == '\n' {
                            end = Some(k);
                            break;
                        }
                        if k == j {
                            break;
                        }
                        k -= 1;
                    }
                    if let Some(end) = end {
                        out.push_str(&f(&name));
                        i = end;
                        continue;
                    }
                }
            }
        }
        out.push(chars[i]);
        i += 1;
    }
    out
}

fn insert_text(c: &Ctx, v: &Version, rom: &Path) {
    let mut tpls: Vec<PathBuf> = match fs::read_dir(c.patch.join("src").join("scripts").join("text")) {
        Ok(rd) => rd.filter_map(|e| e.ok()).map(|e| e.path()).filter(|p| p.extension().map_or(false, |x| x == "tpl")).collect(),
        Err(_) => vec![],
    };
    tpls.sort();
    if tpls.is_empty() {
        return;
    }
    if !c.textpet.exists() {
        fail(&format!("missing tool {} (see plan/text-insertion.md)", rel(&c.root, &c.textpet)));
    }
    let out = c.build.join("text").join(v.key);
    mkdir(&out);
    let mut used: BTreeSet<u32> = BTreeSet::new();
    let mut patched = vec![];
    for t in &tpls {
        let raw = read(t);
        if raw.starts_with(&[0xef, 0xbb, 0xbf]) {
            fail(&format!("{} starts with a UTF-8 BOM; TextPet rejects it (save as UTF-8 without BOM)", rel(&c.root, t)));
        }
        let txt = String::from_utf8(raw).unwrap_or_else(|_| fail("tpl is not UTF-8"));
        let tname = rel(&c.root, t);
        let new = substitute_archives(&txt, &mut |name| match v.text_archives.iter().find(|(n, _)| *n == name) {
            Some((_, a)) => {
                used.insert(*a);
                format!("@archive {a:X}")
            }
            None => fail(&format!("{tname}: unknown archive {name} (add it to VERSIONS[...]['text_archives'])")),
        });
        let dst = out.join(t.file_name().unwrap());
        write(&dst, new.as_bytes());
        patched.push(dst);
    }
    let idx_path = c.textpet_dir.join("indexes").join(format!("mmbn4{}-us.tpi", v.key));
    let idx_text = String::from_utf8_lossy(&read(&idx_path)).to_string();
    let wanted: BTreeSet<String> = used.iter().map(|a| format!("0x{a:x}")).collect();
    let picked: Vec<&str> =
        idx_text.lines().filter(|l| wanted.contains(&l.split(':').next().unwrap().trim().to_lowercase())).collect();
    if picked.len() != used.len() {
        fail(&format!("TextPet index lacks some archives: {:?}", used.iter().map(|a| format!("{a:#x}")).collect::<Vec<_>>()));
    }
    let index = out.join("patch.tpi");
    write(&index, format!("{}\n", picked.join("\n")).as_bytes());
    let defines = String::from_utf8_lossy(&read(&c.patch.join("src").join("common").join("defines.asm"))).to_string();
    let free = defines
        .lines()
        .find_map(|l| {
            let l = l.strip_prefix("FS_TEXT")?;
            let l = l.trim_start();
            let l = l.strip_prefix("equ")?.trim_start().strip_prefix("0x")?;
            let hex: String = l.chars().take_while(|ch| ch.is_ascii_hexdigit()).collect();
            u32::from_str_radix(&hex, 16).ok()
        })
        .unwrap_or_else(|| fail("FS_TEXT not found in patch/src/common/defines.asm"))
        - 0x08000000;
    let abs = |p: &Path| clean(std::path::absolute(p).unwrap());
    let mut cmd = Command::new(&c.textpet);
    cmd.args(["load-plugins", "plugins", "game", "mmbn4", "load-file"])
        .arg(abs(rom))
        .arg("load-file-index")
        .arg(abs(&index))
        .arg("read-text-archives")
        .arg(abs(rom));
    for d in &patched {
        cmd.arg("read-text-archives").arg(abs(d)).args(["--format", "tpl", "--patch"]);
    }
    cmd.arg("write-text-archives").arg(abs(rom)).args(["--free-space", &format!("0x{free:X}")]);
    let res = cmd.current_dir(&c.textpet_dir).output().unwrap_or_else(|e| fail(&format!("TextPet could not start: {e}")));
    let text = format!("{}{}", String::from_utf8_lossy(&res.stdout), String::from_utf8_lossy(&res.stderr));
    if !res.status.success() || text.contains("FATAL") {
        let tail: String = text.chars().rev().take(1500).collect::<Vec<_>>().into_iter().rev().collect();
        fail(&format!("TextPet failed:\n{tail}"));
    }
    println!("   text: {} script file(s) patched into {} archive(s) with TextPet", patched.len(), used.len());
}

fn build(c: &Ctx, v: &Version, hello: bool, public: bool) {
    check_inputs(c, v);
    mkdir(&c.build);
    let suffix = if hello { "_hello" } else { "" };
    let out_rom = c.build.join(format!("bn4_{}_overhaul{suffix}.gba", v.key));
    let out_bps = c.build.join(format!("bn4_{}_overhaul{suffix}.bps", v.key));
    println!("== {}", v.name);

    let mut extra = vec!["-definelabel".to_string(), "HELLO".into(), (if hello { "1" } else { "0" }).into()];
    extra.push("-strequ".into());
    extra.push("OTHER_REWARD_ROWS".into());
    extra.push(posix(&other_reward_rows(c, v.key)));
    extra.extend(compile_new_text(c));
    extra.extend(chip_art(c, v, public));
    let rom_in = c.rom(v);
    armips(c, &c.patch.join("src").join("main.asm"), &rom_in, &out_rom, &c.patch.join("src").join(v.version_file), &extra);
    insert_text(c, v, &out_rom);
    fix_header_checksum(&out_rom);

    let original = read(&rom_in);
    let built = read(&out_rom);
    let changed = original.iter().zip(built.iter()).filter(|(a, b)| a != b).count()
        + original.len().abs_diff(built.len());
    let built_sha = sha1(&built);
    println!("   {}: {changed} byte(s) differ from original, SHA-1 {built_sha}", out_rom.file_name().unwrap().to_string_lossy());

    let _ = fs::remove_file(&out_bps);
    if c.rust_bps {
        write(&out_bps, &create_bps(&original, &built, ""));
    } else {
        run(&[s(&c.flips), "--create".into(), "--bps".into(), s(&rom_in), s(&out_rom), s(&out_bps)], &c.root);
    }

    // Round-trip: applying the patch to the original must reproduce the build.
    let bps = read(&out_bps);
    match apply_bps(&original, &bps) {
        Ok(rt) if rt == built => {}
        Ok(_) => fail(&format!("{}: round-trip mismatch", out_bps.file_name().unwrap().to_string_lossy())),
        Err(e) => fail(&format!("{}: round-trip failed: {e}", out_bps.file_name().unwrap().to_string_lossy())),
    }
    println!("   {}: {} bytes, round-trip OK", out_bps.file_name().unwrap().to_string_lossy(), bps.len());
}

fn check(c: &Ctx, v: &Version) {
    check_inputs(c, v);
    mkdir(&c.build);
    println!("== {} identity tests", v.name);
    let tmp = c.build.join(format!(".identity_{}.gba", v.key));
    armips(
        c,
        &c.patch.join("test").join("chip_table_identity.asm"),
        &c.rom(v),
        &tmp,
        &c.patch.join("src").join(v.version_file),
        &[
            "-strequ".into(),
            "CHIP_MACROS".into(),
            posix(&c.chip_tables.join("bn4_chip_macros.asm")),
            "-strequ".into(),
            "CHIP_TABLE_FILE".into(),
            posix(&c.chip_tables.join(v.chip_table)),
        ],
    );
    let ok = sha1(&read(&tmp)) == v.sha1;
    let _ = fs::remove_file(&tmp);
    println!("   chip table re-assembly: {}", if ok { "PASS (byte-identical)" } else { "FAIL" });
    if !ok {
        process::exit(1);
    }
}

// ---------------------------------------------------------------- release

fn crc32(d: &[u8]) -> u32 {
    mmbn_patcher::crc32(d)
}

/// Minimal zip writer (method 0, stored). Members are compared by bytes, not by zip container bytes.
fn write_zip(path: &Path, members: &[(String, Vec<u8>)]) {
    let (dos_time, dos_date) = dos_now();
    let mut out: Vec<u8> = vec![];
    let mut central: Vec<u8> = vec![];
    for (name, data) in members {
        let off = out.len() as u32;
        let crc = crc32(data);
        let hdr = |out: &mut Vec<u8>, central_dir: bool| {
            out.extend_from_slice(if central_dir { &[0x50, 0x4b, 1, 2] } else { &[0x50, 0x4b, 3, 4] });
            if central_dir {
                out.extend_from_slice(&20u16.to_le_bytes()); // made by
            }
            out.extend_from_slice(&20u16.to_le_bytes()); // needed
            out.extend_from_slice(&0x0800u16.to_le_bytes()); // UTF-8 names
            out.extend_from_slice(&0u16.to_le_bytes()); // stored
            out.extend_from_slice(&dos_time.to_le_bytes());
            out.extend_from_slice(&dos_date.to_le_bytes());
            out.extend_from_slice(&crc.to_le_bytes());
            out.extend_from_slice(&(data.len() as u32).to_le_bytes());
            out.extend_from_slice(&(data.len() as u32).to_le_bytes());
            out.extend_from_slice(&(name.len() as u16).to_le_bytes());
            out.extend_from_slice(&0u16.to_le_bytes()); // extra
            if central_dir {
                out.extend_from_slice(&[0; 2]); // comment len
                out.extend_from_slice(&[0; 2]); // disk
                out.extend_from_slice(&[0; 2]); // internal attrs
                out.extend_from_slice(&0u32.to_le_bytes()); // external attrs
                out.extend_from_slice(&off.to_le_bytes());
            }
            out.extend_from_slice(name.as_bytes());
        };
        hdr(&mut out, false);
        out.extend_from_slice(data);
        hdr(&mut central, true);
    }
    let cd_off = out.len() as u32;
    out.extend_from_slice(&central);
    out.extend_from_slice(&[0x50, 0x4b, 5, 6, 0, 0, 0, 0]);
    out.extend_from_slice(&(members.len() as u16).to_le_bytes());
    out.extend_from_slice(&(members.len() as u16).to_le_bytes());
    out.extend_from_slice(&(central.len() as u32).to_le_bytes());
    out.extend_from_slice(&cd_off.to_le_bytes());
    out.extend_from_slice(&0u16.to_le_bytes());
    write(path, &out);
}

/// (year, month, day, hour, min, sec) in UTC from the system clock.
fn now_utc() -> (i64, i64, i64, i64, i64, i64) {
    let secs = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map(|d| d.as_secs() as i64).unwrap_or(0);
    let days = secs.div_euclid(86400);
    let rem = secs.rem_euclid(86400);
    let z = days + 719468;
    let era = z.div_euclid(146097);
    let doe = z.rem_euclid(146097);
    let yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    let mp = (5 * doy + 2) / 153;
    let d = doy - (153 * mp + 2) / 5 + 1;
    let m = if mp < 10 { mp + 3 } else { mp - 9 };
    let y = yoe + era * 400 + if m <= 2 { 1 } else { 0 };
    (y, m, d, rem / 3600, rem % 3600 / 60, rem % 60)
}

fn dos_now() -> (u16, u16) {
    let (y, mo, d, h, mi, se) = now_utc();
    (((h << 11) | (mi << 5) | (se / 2)) as u16, (((y - 1980) << 9) | (mo << 5) | d) as u16)
}

fn release(c: &Ctx, no_zip: bool, name: Option<String>) {
    let readme_src = c.root.join("docs").join("player-readme-draft.md");
    let license_src = c.patch.join("LICENSE");
    for src in [&readme_src, &license_src] {
        if !src.exists() {
            fail(&format!("missing {}", rel(&c.root, src)));
        }
    }
    let name = name.unwrap_or_else(|| {
        let (y, m, d, ..) = now_utc();
        format!("violet-eclipse-{y:04}-{m:02}-{d:02}")
    });
    // Python's key order: dict order of VERSIONS = bm, rs
    for v in &VERSIONS {
        build(c, v, false, true);
    }
    for v in &VERSIONS {
        check(c, v);
    }
    let out_dir = c.build.join("release");
    if out_dir.exists() {
        fs::remove_dir_all(&out_dir).unwrap_or_else(|e| fail(&format!("cannot clear release dir: {e}")));
    }
    mkdir(&out_dir);

    let mut lines: Vec<String> = vec!["Mega Man Battle Network 4: Violet Eclipse - release checksums (SHA-1)".into(), String::new()];
    for v in &VERSIONS {
        let bps = c.build.join(format!("bn4_{}_overhaul.bps", v.key));
        let rom = c.build.join(format!("bn4_{}_overhaul.gba", v.key));
        let bps_name = bps.file_name().unwrap().to_string_lossy().to_string();
        let rom_name = rom.file_name().unwrap().to_string_lossy().to_string();
        let bps_data = read(&bps);
        write(&out_dir.join(&bps_name), &bps_data);
        lines.push(format!("[{}]", v.name));
        lines.push(format!("  input ROM (yours, must match): {}  {}", v.sha1, v.rom_file));
        lines.push(format!("  patch:                         {}  {bps_name}", sha1(&bps_data)));
        lines.push(format!("  patched ROM (expected result): {}  {rom_name}", sha1(&read(&rom))));
        lines.push(String::new());
    }
    write(&out_dir.join("RELEASE-SHA1.txt"), lines.join("\n").as_bytes());
    write(&out_dir.join("README.md"), &read(&readme_src));
    write(&out_dir.join("LICENSE"), &read(&license_src));

    println!("== release contents");
    let mut files: Vec<PathBuf> = fs::read_dir(&out_dir).unwrap().filter_map(|e| e.ok()).map(|e| e.path()).collect();
    files.sort_by_key(|p| p.file_name().unwrap().to_string_lossy().to_lowercase()); // Windows Path order is case-insensitive
    for f in &files {
        println!("   {}  ({} bytes)", f.file_name().unwrap().to_string_lossy(), fs::metadata(f).map(|m| m.len()).unwrap_or(0));
    }
    for l in &lines {
        println!("   {l}");
    }

    if !no_zip {
        let zpath = c.build.join(format!("{name}.zip"));
        let members: Vec<(String, Vec<u8>)> = files
            .iter()
            .map(|f| (format!("{name}/{}", f.file_name().unwrap().to_string_lossy()), read(f)))
            .collect();
        write_zip(&zpath, &members);
        let zb = read(&zpath);
        println!("== {} ({} bytes, sha1 {})", rel(&c.root, &zpath), zb.len(), sha1(&zb));
    }
}

// ---------------------------------------------------------------- main

fn main() {
    let mut args: Vec<String> = env::args().skip(1).collect();
    let mut version = "all".to_string();
    let (mut hello, mut check_only, mut public, mut rust_bps, mut do_release, mut no_zip) = (false, false, false, false, false, false);
    let mut name = None;
    let mut build_dir = env::var("MMBN_BUILD_DIR").ok().filter(|s| !s.is_empty());
    let mut i = 0;
    while i < args.len() {
        match args[i].as_str() {
            "--hello" => hello = true,
            "--check" => check_only = true,
            "--public" => public = true,
            "--rust-bps" => rust_bps = true,
            "--no-zip" => no_zip = true,
            "release" => do_release = true,
            "--name" => {
                i += 1;
                name = args.get(i).cloned();
            }
            "--build-dir" => {
                i += 1;
                build_dir = args.get(i).cloned();
            }
            "all" | "bm" | "rs" => version = args[i].clone(),
            "-h" | "--help" => {
                println!("usage: mmbn-build [all|bm|rs] [--hello] [--check] [--public] [--rust-bps] [--build-dir DIR]\n       mmbn-build release [--no-zip] [--name NAME] [--build-dir DIR]");
                return;
            }
            other => fail(&format!("unknown argument {other}")),
        }
        i += 1;
    }
    args.clear();

    let root = find_root();
    let tools = root.join("tools");
    let c = Ctx {
        patch: root.join("patch"),
        build: build_dir.map(|d| clean(std::path::absolute(d).unwrap())).unwrap_or_else(|| root.join("build")),
        armips: tools.join("armips").join("armips.exe"),
        flips: tools.join("flips").join("flips.exe"),
        textpet_dir: tools.join("textpet"),
        textpet: tools.join("textpet").join("TextPet.exe"),
        chip_tables: root.join("ext").join("mmbn-chip-tables"),
        rust_bps,
        python: env::var("MMBN_PYTHON").unwrap_or_else(|_| "python".into()),
        root,
    };
    if do_release {
        release(&c, no_zip, name);
        return;
    }
    for v in VERSIONS.iter().filter(|v| version == "all" || v.key == version) {
        if check_only {
            check(&c, v);
        } else {
            build(&c, v, hello, public);
        }
    }
}
