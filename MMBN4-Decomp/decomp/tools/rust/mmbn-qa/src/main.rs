//! mmbn-qa: QA tools for the Violet Eclipse patch.
//!
//! Parity port of `patch/test/smoke/smoke.py` (the headless PC-port smoke test). The save inspection
//! side of `patch/tools/savetool.py` lives in the `mmbn-save` binary; the save decode/edit code the smoke
//! test needs (docs/re/save-and-flags.md section 1.2) is repeated here so this crate stays one file.
//!
//! Usage (run from MMBN4-Decomp/, or pass --root):
//!   mmbn-qa smoke [--list] [-k NAME] [--exe PATH] [--root DIR]
//!   mmbn-qa gate <WORKTREE> [--out DIR] [--steps ..] [--base REF] [--ref FILE]   (src/gate.rs)
//!
//! Like the Python test, it drives `mmbn4.exe --test N --input SCRIPT --dump FILE [--shot BMP]` on temporary
//! copies of the saves in a temp folder that is deleted at the end. Nothing is written into the repo.

mod deadline;
mod gate;

use deadline::Deadline;

use std::collections::BTreeMap;
use std::env;
use std::fs;
use std::path::{Path, PathBuf};
use std::io::Read;
use std::process::{Command, ExitCode, Stdio};
use std::thread;
use std::time::{Duration, Instant, SystemTime};

const SRAM_USED: usize = 0x73D2;
const KEY_AT: usize = 0x1554;
const SHIFT_AT: usize = 0x1550;
const BLOCK_BASE: usize = 0x2130;
const PROGRESS: usize = 0x84;

const VERSIONS: [&str; 2] = ["rs", "bm"];
const SHOP_STOCK_SIZE: usize = 0xDC0;
const BOOT: &str = "600=START,606=,700=A,706=,800=A,806=,900=A,906=,1000=A,1006=";
/// Seconds per mmbn4.exe run (the hle check with every hook and its fuzz is the longest); smoke.py RUN_TIMEOUT.
const RUN_TIMEOUT_S: u64 = 900;
const BOOT_FRAMES: u32 = 1300;
const STATUS_MENU: &str = ",1300=START,1306=,1360=DOWN,1366=,1380=DOWN,1386=,1400=DOWN,1406=,1430=A,1436=";

fn shop_stock_init(ver: &str) -> usize {
    if ver == "rs" { 0x0804ADA0 } else { 0x0804ADA8 }
}
fn save_file(ver: &str, kind: &str) -> &'static str {
    match (ver, kind) {
        ("rs", "early") => "mega-man-battle-network-4.4440.sps",
        ("bm", "early") => "mega-man-battle-network-4.5779.sps",
        ("rs", "souls") => "mega-man-battle-network-4.22565.sps",
        _ => "mega-man-battle-network-4.4891.sps",
    }
}
fn net_save(ver: &str) -> &'static str {
    if ver == "rs" { "early" } else { "souls" }
}
fn ver_name(ver: &str) -> &'static str {
    if ver == "rs" { "Red Sun" } else { "Blue Moon" }
}

type State = Vec<(usize, u8)>;

enum E {
    Skip(String),
    Fail(String),
}
type R<T> = Result<T, E>;
fn fail<T>(m: String) -> R<T> {
    Err(E::Fail(m))
}

fn u16le(d: &[u8], o: usize) -> u16 {
    u16::from_le_bytes([d[o], d[o + 1]])
}
fn u32le(d: &[u8], o: usize) -> u32 {
    u32::from_le_bytes([d[o], d[o + 1], d[o + 2], d[o + 3]])
}
fn commas(n: u64) -> String {
    let s = n.to_string();
    let mut out = String::new();
    for (i, c) in s.chars().enumerate() {
        if i > 0 && (s.len() - i) % 3 == 0 {
            out.push(',');
        }
        out.push(c);
    }
    out
}

// ---------- saves ----------
fn read_sram(path: &Path) -> Result<Vec<u8>, String> {
    let d = fs::read(path).map_err(|e| format!("{}: {}", path.display(), e))?;
    if d.len() >= 17 && &d[4..17] == b"SharkPortSave" {
        let mut p = 4 + u32le(&d, 0) as usize + 4;
        for _ in 0..3 {
            p += 4 + u32le(&d, p) as usize;
        }
        let size = u32le(&d, p) as usize;
        p += 4;
        if p + size > d.len() || size < 0x1C {
            return Err(format!("{}: truncated SharkPortSave", path.display()));
        }
        return Ok(d[p + 0x1C..p + size].to_vec());
    }
    Ok(d)
}

/// (decoded image, block offset, version name or None)
fn decode(sram: &[u8]) -> (Vec<u8>, usize, Option<&'static str>) {
    let key = sram[KEY_AT];
    let mut dec: Vec<u8> = sram[..SRAM_USED].iter().map(|b| b ^ key).collect();
    dec[KEY_AT..KEY_AT + 4].copy_from_slice(&sram[KEY_AT..KEY_AT + 4]);
    let shift = (u32le(&dec, SHIFT_AT) & 0x1FE) as usize;
    let blk = BLOCK_BASE + shift;
    let prog = blk + PROGRESS;
    let stored = u32le(&dec, prog + 0x34);
    let mut z = dec.clone();
    z[prog + 0x34..prog + 0x38].fill(0);
    let total = z.iter().fold(0u32, |a, &b| a.wrapping_add(b as u32));
    let ver = if total.wrapping_add(0x16) == stored {
        Some("Red Sun")
    } else if total.wrapping_add(0x22) == stored {
        Some("Blue Moon")
    } else {
        None
    };
    (dec, blk, ver)
}

fn edit_save(sram: &[u8], flags: &[usize], state: &State, clear: &[usize]) -> R<Vec<u8>> {
    let (mut dec, blk, ver) = decode(sram);
    let ver = match ver {
        Some(v) => v,
        None => return Err(E::Fail("save checksum invalid".into())),
    };
    for &f in flags {
        dec[blk + 0x118 + (f >> 3)] |= 0x80 >> (f & 7);
    }
    for &f in clear {
        dec[blk + 0x118 + (f >> 3)] &= !(0x80u8 >> (f & 7));
    }
    for &(off, val) in state {
        dec[blk + off] = val;
    }
    let prog = blk + PROGRESS;
    dec[prog + 0x34..prog + 0x38].fill(0);
    let sum = dec.iter().fold(0u32, |a, &b| a.wrapping_add(b as u32));
    let c: u32 = if ver == "Red Sun" { 0x16 } else { 0x22 };
    dec[prog + 0x34..prog + 0x38].copy_from_slice(&sum.wrapping_add(c).to_le_bytes());
    let key = sram[KEY_AT];
    let mut out = sram.to_vec();
    for i in 0..SRAM_USED {
        out[i] = dec[i] ^ key;
    }
    out[KEY_AT..KEY_AT + 4].copy_from_slice(&sram[KEY_AT..KEY_AT + 4]);
    Ok(out)
}

// ---------- RAM helpers ----------
fn block(ram: &[u8]) -> usize {
    0x2130 + (u32le(ram, 0x1550) & 0x1FE) as usize
}
fn flag(ram: &[u8], f: usize) -> bool {
    ram[block(ram) + 0x118 + (f >> 3)] & (0x80 >> (f & 7)) != 0
}
fn hp_memory_prices(ram: &[u8]) -> Vec<(usize, usize, u16)> {
    let st = block(ram) + 0x164C;
    let mut out = vec![];
    for shop in 0..16 {
        for slot in 0..8 {
            let o = st + shop * 0x40 + slot * 8;
            if ram[o] == 1 && u16le(ram, o + 2) == 160 {
                out.push((shop, slot, u16le(ram, o + 6)));
            }
        }
    }
    out
}
fn bmp_region(path: &Path, x0: usize, y0: usize, x1: usize, y1: usize) -> R<Vec<u8>> {
    let d = fs::read(path).map_err(|e| E::Fail(format!("{}: {}", path.display(), e)))?;
    let off = u32le(&d, 10) as usize;
    let w = u32le(&d, 18) as i32;
    let h = u32le(&d, 22) as i32;
    let bpp = (u16le(&d, 28) / 8) as usize;
    let stride = (w as usize * bpp + 3) & !3;
    let mut out = vec![];
    for y in y0..y1 {
        let ry = if h > 0 { (h - 1) as usize - y } else { y };
        out.extend_from_slice(&d[off + ry * stride + x0 * bpp..off + ry * stride + x1 * bpp]);
    }
    Ok(out)
}
fn presses(frame: u32, keys: &[&str], gap: u32) -> String {
    let mut out = vec![];
    for (i, k) in keys.iter().enumerate() {
        let i = i as u32;
        out.push(format!("{}={}", frame + i * gap, k));
        out.push(format!("{}=", frame + i * gap + 6));
    }
    out.join(",")
}
fn pos_state(x: i32, y: i32) -> State {
    let mut b = x.to_le_bytes().to_vec();
    b.extend_from_slice(&y.to_le_bytes());
    b.iter().enumerate().map(|(i, &v)| (0x38 + i, v)).collect()
}
fn tail(s: &str, n: usize) -> String {
    let c: Vec<char> = s.chars().collect();
    c[c.len().saturating_sub(n)..].iter().collect()
}

// ---------- harness ----------
struct Smoke {
    exe: PathBuf,
    work: PathBuf,
    root: PathBuf,
    n: u32,
    rom_cache: BTreeMap<PathBuf, Vec<u8>>,
}

struct Out {
    code: i32,
    stdout: String,
    stderr: String,
}

fn run_exe(cmd: &mut Command) -> Result<Out, String> {
    let start = Instant::now();
    run_exe_with(cmd, RUN_TIMEOUT_S, move || (start.elapsed(), SystemTime::now().duration_since(SystemTime::UNIX_EPOCH).unwrap_or_default()))
}

fn drain(pipe: Option<impl Read + Send + 'static>) -> thread::JoinHandle<std::io::Result<Vec<u8>>> {
    thread::spawn(move || {
        let mut v = vec![];
        match pipe {
            Some(mut p) => p.read_to_end(&mut v).map(|_| v),
            None => Ok(v),
        }
    })
}

/// `clock` gives (monotonic, wall) time; the deadline restarts after the machine slept (src/deadline.rs).
fn run_exe_with(cmd: &mut Command, timeout_s: u64, mut clock: impl FnMut() -> (Duration, Duration)) -> Result<Out, String> {
    let mut child = cmd
        .stdout(Stdio::piped())
        .stderr(Stdio::piped())
        .spawn()
        .map_err(|e| e.to_string())?;
    let out = drain(child.stdout.take());
    let err = drain(child.stderr.take());
    let (mono, wall) = clock();
    let mut deadline = Deadline::new(Duration::from_secs(timeout_s), mono, wall);
    let status = loop {
        if let Some(st) = child.try_wait().map_err(|e| e.to_string())? {
            break st;
        }
        thread::sleep(Duration::from_millis(20));
        let (mono, wall) = clock();
        if deadline.expired(mono, wall) {
            let _ = child.kill();
            let _ = child.wait();
            return Err(format!("timeout after {timeout_s} s"));
        }
    };
    let join = |h: thread::JoinHandle<std::io::Result<Vec<u8>>>| {
        h.join().map_err(|_| "output reader panicked".to_string())?.map_err(|e| e.to_string())
    };
    Ok(Out {
        code: status.code().unwrap_or(-1),
        stdout: String::from_utf8_lossy(&join(out)?).into_owned(),
        stderr: String::from_utf8_lossy(&join(err)?).into_owned(),
    })
}

impl Smoke {
    fn rom_path(&self, ver: &str, patched: bool) -> R<PathBuf> {
        let p = if patched {
            self.root.join("build").join(format!("bn4_{}_overhaul.gba", ver))
        } else {
            self.root.join("roms").join(format!("bn4_{}_us.gba", ver))
        };
        if !p.exists() {
            let rel = p.strip_prefix(&self.root).unwrap_or(&p).to_string_lossy().replace('\\', "/");
            return Err(E::Skip(format!("missing {}", rel)));
        }
        Ok(p)
    }
    fn rom_bytes(&mut self, ver: &str, patched: bool) -> R<Vec<u8>> {
        let p = self.rom_path(ver, patched)?;
        if !self.rom_cache.contains_key(&p) {
            let d = fs::read(&p).map_err(|e| E::Fail(e.to_string()))?;
            self.rom_cache.insert(p.clone(), d);
        }
        Ok(self.rom_cache[&p].clone())
    }
    fn save(&mut self, ver: &str, kind: &str, flags: &[usize], state: &State, clear: &[usize]) -> R<PathBuf> {
        let name = save_file(ver, kind);
        let src = self.root.join("ref").join("saves").join(name);
        if !src.exists() {
            return Err(E::Skip(format!("missing ref/saves/{}", name)));
        }
        let sram = read_sram(&src).map_err(E::Fail)?;
        let mut sram = sram[..sram.len().min(0x8000)].to_vec();
        if !flags.is_empty() || !state.is_empty() || !clear.is_empty() {
            sram = edit_save(&sram, flags, state, clear)?;
        }
        self.n += 1;
        let dst = self.work.join(format!("s{}.sav", self.n));
        fs::write(&dst, sram).map_err(|e| E::Fail(e.to_string()))?;
        Ok(dst)
    }
    fn run(&mut self, rom: &Path, sav: &Path, frames: u32, inp: &str, shot: bool) -> R<(Vec<u8>, PathBuf)> {
        self.n += 1;
        let dump = self.work.join(format!("r{}.ram", self.n));
        let bmp = self.work.join(format!("r{}.bmp", self.n));
        let mut cmd = Command::new(&self.exe);
        cmd.arg(rom).arg("--save").arg(sav).arg("--test").arg(frames.to_string()).arg("--input").arg(inp).arg("--dump").arg(&dump);
        if shot {
            cmd.arg("--shot").arg(&bmp);
        }
        let r = run_exe(&mut cmd).map_err(|e| E::Fail(format!("mmbn4.exe failed: {}", e)))?;
        if r.code != 0 || !r.stdout.contains("dump=") {
            return fail(format!("mmbn4.exe failed ({}): {} {}", r.code, tail(&r.stdout, 200), tail(&r.stderr, 200)));
        }
        let ram = fs::read(&dump).map_err(|e| E::Fail(e.to_string()))?;
        Ok((ram, bmp))
    }
    fn sv(&mut self, ver: &str, kind: &str) -> R<PathBuf> {
        self.save(ver, kind, &[], &vec![], &[])
    }
}

// ---------- checks ----------
fn check_shop_table(s: &mut Smoke) -> R<String> {
    let (mut hp_b, mut changed) = (0u64, 0);
    for ver in VERSIONS {
        let a = s.rom_bytes(ver, false)?;
        let b = s.rom_bytes(ver, true)?;
        let at = shop_stock_init(ver) - 0x08000000;
        let (va, vb) = (&a[at..at + SHOP_STOCK_SIZE], &b[at..at + SHOP_STOCK_SIZE]);
        changed = 0;
        let mut hp_a = 0u64;
        hp_b = 0;
        for i in (0..SHOP_STOCK_SIZE).step_by(8) {
            let (ea, eb) = (&va[i..i + 8], &vb[i..i + 8]);
            let (pa, pb) = (u16le(ea, 6) as i64, u16le(eb, 6) as i64);
            if ea[..6] != eb[..6] {
                return fail(format!("{}: stock entry {} changed in more than its price", ver, i / 8));
            }
            if ea[0] == 1 && u16le(ea, 2) == 160 {
                hp_a += pa as u64;
                hp_b += pb as u64;
            }
            if pa != pb {
                changed += 1;
                if (pb * 5 - pa * 2).abs() > 5 {
                    return fail(format!("{}: entry {} price {} -> {} is not 40%", ver, i / 8, pa, pb));
                }
            }
        }
        if hp_a != 2077 || (hp_b as i64 - 830).abs() > 7 {
            return fail(format!(
                "{}: HP Memory total {}Z -> {}Z, expected 207,700Z -> about 83,000Z",
                ver, commas(hp_a * 100), commas(hp_b * 100)
            ));
        }
        if changed != 34 {
            return fail(format!("{}: {} prices changed, expected 34", ver, changed));
        }
    }
    Ok(format!(
        "HP Memory 207,700Z -> {}Z (about 40%) and {} of 34 WP-A3 prices at 40% (RS, BM)",
        commas(hp_b * 100), changed
    ))
}

fn fmt_prices(v: &[(usize, usize, u16)]) -> String {
    let items: Vec<String> = v.iter().map(|(a, b, c)| format!("({}, {}, {})", a, b, c)).collect();
    format!("[{}]", items.join(", "))
}

fn check_shop_migrate(s: &mut Smoke) -> R<String> {
    let mut msg = vec![];
    for ver in VERSIONS {
        let rom = s.rom_path(ver, false)?;
        let sv = s.sv(ver, "early")?;
        let (van, _) = s.run(&rom, &sv, BOOT_FRAMES, BOOT, false)?;
        let rom = s.rom_path(ver, true)?;
        let sv = s.sv(ver, "early")?;
        let (pat, _) = s.run(&rom, &sv, BOOT_FRAMES, BOOT, false)?;
        let (a, b) = (hp_memory_prices(&van), hp_memory_prices(&pat));
        if a.is_empty() {
            return fail(format!("{}: the save has no HP Memory in its shops (pick another save)", ver));
        }
        let sa: Vec<_> = a.iter().map(|x| (x.0, x.1)).collect();
        let sb: Vec<_> = b.iter().map(|x| (x.0, x.1)).collect();
        if sa != sb {
            return fail(format!("{}: shop slots differ: {} vs {}", ver, fmt_prices(&a), fmt_prices(&b)));
        }
        for (x, y) in a.iter().zip(b.iter()) {
            if y.2 as u32 * 5 != x.2 as u32 * 2 {
                return fail(format!("{}: shop {} slot {}: {} -> {}, expected 40%", ver, x.0, x.1, x.2, y.2));
            }
        }
        let ta: u64 = a.iter().map(|x| x.2 as u64).sum::<u64>() * 100;
        let tb: u64 = b.iter().map(|x| x.2 as u64).sum::<u64>() * 100;
        msg.push(format!("{} {} HP Memory lines {}Z -> {}Z", ver.to_uppercase(), a.len(), commas(ta), commas(tb)));
    }
    Ok(msg.join("; "))
}

fn status_icons(s: &mut Smoke, ver: &str, patched: bool, sav: &Path, keys: &[&str]) -> R<Vec<u8>> {
    let mut t = 1640u32;
    let mut ev: Vec<String> = vec![String::new()];
    for k in keys {
        ev.push(format!("{}={}", t, k));
        ev.push(format!("{}=", t + 6));
        t += 40;
    }
    let script = format!("{}{}{}", BOOT, STATUS_MENU, ev.join(","));
    let rom = s.rom_path(ver, patched)?;
    let (_, bmp) = s.run(&rom, sav, t + 120, &script, true)?;
    let mut v = bmp_region(&bmp, 8, 30, 44, 110)?;
    v.extend(bmp_region(&bmp, 76, 30, 100, 110)?);
    Ok(v)
}

fn check_status_pages(s: &mut Smoke) -> R<String> {
    let mut msg = vec![];
    for ver in VERSIONS {
        let sav = s.sv(ver, "souls")?;
        let van0 = status_icons(s, ver, false, &sav, &[])?;
        let van_r = status_icons(s, ver, false, &sav, &["R"])?;
        if van0 != van_r {
            return fail(format!("{}: vanilla changed on R (the check is not valid)", ver));
        }
        let p1 = status_icons(s, ver, true, &sav, &[])?;
        let p2 = status_icons(s, ver, true, &sav, &["R"])?;
        let back = status_icons(s, ver, true, &sav, &["R", "L"])?;
        let wrap2 = status_icons(s, ver, true, &sav, &["R", "R"])?;
        if p2 == p1 {
            return fail(format!("{}: R did not change the page", ver));
        }
        if back != p1 {
            return fail(format!("{}: R then L did not return to page 1", ver));
        }
        if wrap2 != p1 {
            return fail(format!("{}: two R presses did not wrap to page 1 (9/11 Souls)", ver));
        }
        let fl13: Vec<usize> = (0x17..0x24).collect();
        let sav13 = s.save(ver, "souls", &fl13, &vec![], &[])?;
        let q1 = status_icons(s, ver, true, &sav13, &[])?;
        let q2 = status_icons(s, ver, true, &sav13, &["R"])?;
        let q3 = status_icons(s, ver, true, &sav13, &["R", "R"])?;
        let wrap3 = status_icons(s, ver, true, &sav13, &["R", "R", "R"])?;
        if q2 == q1 {
            return fail(format!("{} (13 Souls): R did not change the page", ver));
        }
        if q3 == q1 || q3 == q2 {
            return fail(format!("{} (13 Souls): the third page looks like page 1 or 2", ver));
        }
        if wrap3 != q1 {
            return fail(format!("{} (13 Souls): three R presses did not wrap to page 1", ver));
        }
        msg.push(format!("{} 2 pages (9/11 Souls), 3 pages (13 Souls)", ver.to_uppercase()));
    }
    Ok(msg.join("; "))
}

fn higsbys_state() -> State {
    let mut st: State = vec![(2, 0), (4, 0x00), (5, 0x06)];
    st.extend(pos_state((-22.25f64 * 65536.0) as i32, 26 * 65536));
    st
}

fn check_tuner(s: &mut Smoke) -> R<String> {
    let mut msg = vec![];
    let walk = ",1200=LEFT,1500=DOWN,1700=";
    let talk = format!(",{}", presses(1750, &["A", "A", "A", "A"], 20));
    let script = format!("{}{}{}", BOOT, walk, talk);
    for ver in VERSIONS {
        let sav = s.save(ver, "souls", &[], &higsbys_state(), &[])?;
        let r = s.rom_path(ver, true)?;
        let (pat, _) = s.run(&r, &sav, 2000, &script, false)?;
        let r = s.rom_path(ver, false)?;
        let (van, _) = s.run(&r, &sav, 2000, &script, false)?;
        let r = s.rom_path(ver, true)?;
        let (idle, _) = s.run(&r, &sav, 2000, BOOT, false)?;
        if flag(&idle, 0x0E58) || flag(&idle, 0x0E59) {
            return fail(format!("{}: Tuner flags already set before the talk", ver));
        }
        if flag(&van, 0x0E58) || flag(&van, 0x0E59) {
            return fail(format!("{}: vanilla ROM set a Tuner flag", ver));
        }
        if !flag(&pat, 0x0E58) || flag(&pat, 0x0E59) {
            return fail(format!(
                "{}: expected Tier 1 (0x0E58 set, 0x0E59 clear), got {}/{}",
                ver,
                if flag(&pat, 0x0E58) { "True" } else { "False" },
                if flag(&pat, 0x0E59) { "True" } else { "False" }
            ));
        }
        msg.push(format!("{} Auto -> Tier 1", ver.to_uppercase()));
    }
    Ok(msg.join("; "))
}

fn check_mystery_data(s: &mut Smoke) -> R<String> {
    let mds: [(&str, (u8, u8), (i32, i32), usize); 2] = [
        ("Z-Saver, Undernet 1", (0x94, 0x00), (-282, 56), 0x0E04),
        ("GP Power, ACDC Area 2", (0x90, 0x01), (106, 326), 0x0D0B),
    ];
    let mut msg = vec![];
    for ver in VERSIONS {
        for (name, (grp, mid), (x, y), fl) in mds {
            let mut state: State = vec![(4, grp), (5, mid)];
            state.extend(pos_state((x - 30) * 65536, y * 65536));
            let sav = s.save(ver, net_save(ver), &[], &state, &[])?;
            let a8 = ["A"; 8];
            let walk = format!(",1300=RIGHT,1342=,{}", presses(1360, &a8, 25));
            let full = format!("{}{}", BOOT, walk);
            let r = s.rom_path(ver, true)?;
            let (idle, _) = s.run(&r, &sav, 1700, BOOT, false)?;
            let (pat, _) = s.run(&r, &sav, 1700, &full, false)?;
            let r = s.rom_path(ver, false)?;
            let (van, _) = s.run(&r, &sav, 1700, &full, false)?;
            if flag(&idle, fl) {
                return fail(format!("{}: {}: flag 0x{:04X} already set before the pickup", ver, name, fl));
            }
            if flag(&van, fl) {
                return fail(format!("{}: {}: the vanilla ROM set flag 0x{:04X}", ver, name, fl));
            }
            if !flag(&pat, fl) {
                return fail(format!("{}: {}: flag 0x{:04X} not set, the Mystery Data was not picked up", ver, name, fl));
            }
        }
        msg.push(format!("{} Z-Saver and GP Power picked up (taken flags set)", ver.to_uppercase()));
    }
    Ok(msg.join("; "))
}

fn check_chip_art(s: &mut Smoke) -> R<String> {
    const CHIP_TABLE: usize = 0x197EC;
    const CHIP_ENTRY: usize = 0x2C;
    const ART_START: u32 = 0x087FAA70;
    const ART_SIZE: u32 = 0xC00;
    let mut msg = vec![];
    for ver in VERSIONS {
        let pat = s.rom_bytes(ver, true)?;
        let van = s.rom_bytes(ver, false)?;
        for (cid, name) in [(0x137usize, "Duo"), (0x138, "GP Power")] {
            let rec = CHIP_TABLE + cid * CHIP_ENTRY + 0x20;
            let (icon, img, pal) = (u32le(&pat, rec), u32le(&pat, rec + 4), u32le(&pat, rec + 8));
            if u32le(&van, rec + 4) >> 24 != 0x02 {
                return fail(format!("{}: vanilla {} picture pointer is not in EWRAM", ver, name));
            }
            for (what, ptr, size) in [("icon", icon, 0x80usize), ("picture", img, 0x540), ("palette", pal, 0x20)] {
                if !(ART_START <= ptr && ptr < ART_START + ART_SIZE) {
                    return fail(format!("{}: {} {} pointer 0x{:08X} is outside the art block", ver, name, what, ptr));
                }
                let o = (ptr - 0x08000000) as usize;
                let data = &pat[o..(o + size).min(pat.len())];
                let mut seen = [false; 256];
                for &b in data {
                    seen[b as usize] = true;
                }
                if seen.iter().filter(|&&x| x).count() < 2 {
                    return fail(format!("{}: {} {} is blank", ver, name, what));
                }
            }
        }
        msg.push(format!("{} Duo and GP Power art present", ver.to_uppercase()));
    }
    Ok(msg.join("; "))
}

fn check_pet_place(s: &mut Smoke) -> R<String> {
    let mut msg = vec![];
    for (ver, kind, want) in [("rs", "early", "82,00 MeteorComp1"), ("bm", "souls", "8D,01 WaterComp")] {
        let sav = s.sv(ver, kind)?;
        let rom = s.rom_path(ver, true)?;
        let mut cmd = Command::new(&s.exe);
        cmd.arg(&rom).arg("--save").arg(&sav).arg("--test").arg(BOOT_FRAMES.to_string()).arg("--input").arg(BOOT);
        let r = run_exe(&mut cmd).map_err(|e| E::Fail(format!("mmbn4.exe failed: {}", e)))?;
        let got = r.stdout.lines().find_map(|l| l.strip_prefix("place="));
        if got != Some(want) {
            let g = match got {
                Some(g) => g.to_string(),
                None => "None".to_string(),
            };
            return fail(format!("{}: expected place={}, got {}", ver, want, g));
        }
        msg.push(format!("{} {}", ver.to_uppercase(), want));
    }
    Ok(msg.join("; "))
}

fn signal_npcs(ram: &[u8], ver: &str) -> u32 {
    const POOL: usize = 0x6140;
    const SIZE: usize = 0xD8;
    let lp: u32 = if ver == "rs" { 0x080A8EE8 } else { 0x080A8EF4 };
    let mut n = 0;
    for i in 0..16 {
        let o = POOL + i * SIZE;
        let ptr = u32le(ram, o + 0x50);
        if ram[o] != 0 && lp <= ptr && ptr < lp + 0x10 {
            n += 1;
        }
    }
    n
}

fn check_duo_signal(s: &mut Smoke) -> R<String> {
    let pos = pos_state(200 * 65536, 150 * 65536);
    let mut bm_state: State = vec![(4, 0x82), (5, 0x00)];
    bm_state.extend(pos.clone());
    let setups: [(&str, &str, State); 2] = [("rs", "early", pos), ("bm", "souls", bm_state)];
    let want = [((true, false), 0u32), ((true, true), 1), ((false, false), 0), ((false, true), 0)];
    let py = |b: bool| if b { "True" } else { "False" };
    for (ver, kind, state) in setups.iter() {
        let mut got: Vec<((bool, bool), u32)> = vec![];
        for patched in [true, false] {
            for on in [false, true] {
                let (fl, cl): (Vec<usize>, Vec<usize>) = if on { (vec![0x0500], vec![]) } else { (vec![], vec![0x0500]) };
                let sav = s.save(ver, kind, &fl, state, &cl)?;
                let rom = s.rom_path(ver, patched)?;
                let (ram, _) = s.run(&rom, &sav, 1500, BOOT, false)?;
                if flag(&ram, 0x0500) != on {
                    return fail(format!("{}: flag 0x0500 is {} (expected {})", ver, py(flag(&ram, 0x0500)), py(on)));
                }
                got.push(((patched, on), signal_npcs(&ram, ver)));
            }
        }
        if got != want {
            let f = |v: &[((bool, bool), u32)]| {
                let items: Vec<String> = v.iter().map(|((a, b), n)| format!("({}, {}): {}", py(*a), py(*b), n)).collect();
                format!("{{{}}}", items.join(", "))
            };
            return fail(format!(
                "{}: signal NPC count (patched/vanilla, flag clear/set) expected {}, got {}",
                ver, f(&want), f(&got)
            ));
        }
    }
    Ok("RS and BM: signal NPC only with flag 0x0500 on the patched ROM (not without it, not on vanilla)".into())
}

// ---------- WP-D5: Program Advances with `*` chips ----------
const STAR: u16 = 0x1A;
const NO_CHIP: u16 = 0xFFFF;
const ENCOUNTER_CHECK: usize = 0x080F5370; // RS; [[[TABLES]+4]] = net 0x80, map 0, record 0
const ENCOUNTER_TABLES: usize = 0x080F54B4;
const PICK3: [&str; 7] = ["A", "RIGHT", "A", "RIGHT", "A", "START", "A"];
const PICK_SWORDS: [&str; 10] = ["A", "RIGHT", "RIGHT", "RIGHT", "A", "LEFT", "LEFT", "A", "START", "A"];

struct PaCase {
    name: &'static str,
    ver: &'static str,
    chips: &'static [u16],
    keys: &'static [&'static str],
    want_patched: [u16; 3],
    want_vanilla: Option<[u16; 3]>,
}

const PA_CASES: [PaCase; 3] = [
    PaCase { name: "GigaCan1 from Cannon * * *", ver: "bm", chips: &[0x01], keys: &PICK3,
             want_patched: [0x143, NO_CHIP, NO_CHIP], want_vanilla: Some([0x01, 0x01, 0x01]) },
    PaCase { name: "LifeSrd from Sword * WideSwrd * LongSwrd *", ver: "bm", chips: &[0x30, 0x31, 0x32], keys: &PICK_SWORDS,
             want_patched: [0x158, NO_CHIP, NO_CHIP], want_vanilla: None },
    PaCase { name: "Red Sun: GigaCan1 from Cannon * * *", ver: "rs", chips: &[0x01], keys: &PICK3,
             want_patched: [0x143, NO_CHIP, NO_CHIP], want_vanilla: Some([0x01, 0x01, 0x01]) },
];

/// (walk, first key frame, frames, forced battle) per version.
fn pa_setup(ver: &str) -> (Vec<String>, u32, u32, bool) {
    if ver == "bm" {
        let mut w: Vec<String> = (0..6).map(|i| format!("{}={}", 1300 + 200 * i, if i % 2 == 0 { "RIGHT" } else { "LEFT" })).collect();
        w.push("2500=".into());
        (w, 3000, 3600, false)
    } else {
        (vec![], 1500, 2000, true)
    }
}

/// Copy of a Red Sun ROM whose encounter check always returns one battle record (test only).
fn forced_battle_rom(src: &Path, dst: &Path) -> R<PathBuf> {
    let mut rom = fs::read(src).map_err(|e| E::Fail(e.to_string()))?;
    let at = |r: &[u8], a: usize| u32le(r, a - 0x08000000) as usize;
    let record = at(&rom, at(&rom, at(&rom, at(&rom, ENCOUNTER_TABLES) + 4)));
    let o = ENCOUNTER_CHECK - 0x08000000;
    rom[o..o + 2].copy_from_slice(&0x4800u16.to_le_bytes()); // ldr r0, [pc]
    rom[o + 2..o + 4].copy_from_slice(&0x4770u16.to_le_bytes()); // bx lr
    rom[o + 4..o + 8].copy_from_slice(&(record as u32).to_le_bytes());
    fs::write(dst, rom).map_err(|e| E::Fail(e.to_string()))?;
    Ok(dst.to_path_buf())
}

fn check_wildcard_pa(s: &mut Smoke) -> R<String> {
    for c in PA_CASES.iter() {
        let (walk, start, frames, forced) = pa_setup(c.ver);
        let mut state: State = vec![];
        for k in 0..90 {
            let v = c.chips[k % c.chips.len()] | STAR << 9;
            state.push((0x4FC + 2 * k, (v & 0xFF) as u8));
            state.push((0x4FC + 2 * k + 1, (v >> 8) as u8));
        }
        let sav = s.save(c.ver, net_save(c.ver), &[], &state, &[])?;
        let mut parts = walk.clone();
        for (i, k) in c.keys.iter().enumerate() {
            let i = i as u32;
            parts.push(format!("{}={}", start + 30 * i, k));
            parts.push(format!("{}=", start + 6 + 30 * i));
        }
        let inp = format!("{},{}", BOOT, parts.join(","));
        for (patched, want) in [(true, Some(c.want_patched)), (false, c.want_vanilla)] {
            let want = match want { Some(w) => w, None => continue };
            let label = if patched { "patched" } else { "vanilla" };
            let mut rom = s.rom_path(c.ver, patched)?;
            if forced {
                let dst = s.work.join(format!("forced_{}_{}.gba", c.ver, label));
                rom = forced_battle_rom(&rom, &dst)?;
            }
            let (ram, _) = s.run(&rom, &sav, frames, &inp, false)?;
            let ids = [u16le(&ram, 0x33000), u16le(&ram, 0x33002), u16le(&ram, 0x33004)];
            let codes = [u16le(&ram, 0x33030), u16le(&ram, 0x33032), u16le(&ram, 0x33034)];
            let phase = ram[0x35811];
            let ok = phase == 0x0C && ids == want && ids.iter().zip(codes.iter()).all(|(&i, &cd)| i == NO_CHIP || cd == STAR);
            if !ok {
                let h: Vec<String> = ids.iter().map(|i| format!("'{:#x}'", i)).collect();
                return fail(format!("{}, {}: phase {:#x}, hand [{}]", c.name, label, phase, h.join(", ")));
            }
        }
    }
    Ok("Cannon * * * -> GigaCan1 (RS, BM; vanilla keeps 3 Cannons), Sword/WideSwrd/LongSwrd * -> LifeSrd (BM)".into())
}

// ---------- plans C-1/C-2: ROM-traced C in the live game ----------
/// The hooks the game itself must reach in the runs (`mmbn4 --hle-required`, the table's `required` flags);
/// the others (IncPlaythrough at game clear, the iso camera, ...) only get the synthetic calls.
fn hle_required(s: &Smoke) -> R<Vec<String>> {
    let r = run_exe(Command::new(&s.exe).arg("--hle-required")).map_err(|e| E::Fail(format!("mmbn4.exe failed: {}", e)))?;
    let names: Vec<String> = r.stdout.trim().split(',').filter(|n| !n.is_empty()).map(String::from).collect();
    if r.code != 0 || names.is_empty() {
        return fail(format!("mmbn4 --hle-required failed (exit {})", r.code));
    }
    Ok(names)
}
const HLE_RUNS: [(&str, u32); 2] = [("bm", 5500), ("rs", 4000)]; // net walk + random battle; forced battle
const HLE_FUZZ: u64 = 200; // synthetic calls per function after each run

/// Runs `mmbn4 --hle check` on the vanilla ROM; returns (exit code, [(function, calls, ok, bad)]).
fn hle_run(s: &mut Smoke, ver: &str, frames: u32, mutate: Option<&str>, fuzz: u64) -> R<(i32, Vec<(String, u64, u64, u64)>)> {
    let (walk, start, _, forced) = pa_setup(ver);
    let sav = s.sv(ver, net_save(ver))?;
    let mut rom = s.rom_path(ver, false)?;
    if forced {
        let dst = s.work.join(format!("forced_{}_hle.gba", ver));
        rom = forced_battle_rom(&rom, &dst)?;
    }
    let mut parts: Vec<String> = vec![BOOT.to_string()];
    parts.extend(walk);
    for i in 0..41u32 {
        parts.push(format!("{}=A,{}=", start + 60 * i, start + 6 + 60 * i));
    }
    let inp = parts.join(",");
    let mut cmd = Command::new(&s.exe);
    cmd.arg(&rom).arg("--save").arg(&sav).arg("--test").arg(frames.to_string()).arg("--input").arg(&inp).arg("--hle").arg("check");
    if let Some(m) = mutate {
        cmd.arg("--hle-mutate").arg(m);
    }
    if fuzz > 0 {
        cmd.arg("--hle-fuzz").arg(fuzz.to_string());
    }
    let r = run_exe(&mut cmd).map_err(|e| E::Fail(format!("mmbn4.exe failed: {}", e)))?;
    let mut res = Vec::new();
    for line in r.stdout.lines() {
        let f: Vec<&str> = line.split_whitespace().collect();
        if f.len() >= 3 && f[0] == "check" && f[2].starts_with("calls=") {
            let get = |k: &str| -> u64 {
                f[2..].iter().find_map(|x| x.strip_prefix(k).and_then(|v| v.strip_prefix('='))).and_then(|v| v.parse().ok()).unwrap_or(0)
            };
            res.push((f[1].to_string(), get("calls"), get("ok"), get("bad")));
        }
    }
    if res.is_empty() {
        return fail(format!("mmbn4.exe --hle check gave no report ({}): {}", r.code, tail(&r.stderr, 200)));
    }
    Ok((r.code, res))
}

fn check_hle(s: &mut Smoke) -> R<String> {
    let mut total = 0u64;
    let mut reached: Vec<String> = vec![];
    let mut funcs: Vec<String> = vec![];
    for (ver, frames) in HLE_RUNS {
        let (code, res) = hle_run(s, ver, frames, None, HLE_FUZZ)?;
        let bad: Vec<String> = res.iter().filter(|v| v.3 != 0).map(|v| format!("'{}': ({}, {}, {})", v.0, v.1, v.2, v.3)).collect();
        if code != 0 || !bad.is_empty() {
            return fail(format!("{}: mismatches {{{}}} (exit {})", ver, bad.join(", "), code));
        }
        let short: Vec<String> = res.iter().filter(|v| v.1 < HLE_FUZZ).map(|v| format!("'{}'", v.0)).collect();
        if !short.is_empty() {
            return fail(format!("{}: no synthetic calls for [{}]", ver, short.join(", ")));
        }
        total += res.iter().map(|v| v.1).sum::<u64>();
        for v in &res {
            if v.1 > HLE_FUZZ && !reached.contains(&v.0) {
                reached.push(v.0.clone());
            }
            if !funcs.contains(&v.0) {
                funcs.push(v.0.clone());
            }
        }
    }
    let required = hle_required(s)?;
    let missing: Vec<String> = required.iter().filter(|n| !reached.iter().any(|r| r == *n)).map(|n| format!("'{}'", n)).collect();
    if !missing.is_empty() {
        return fail(format!("not reached by the game: [{}]", missing.join(", ")));
    }
    let (code, res) = hle_run(s, "bm", HLE_RUNS[0].1, Some("GetRNG"), 0)?;
    let g = res.iter().find(|v| v.0 == "GetRNG");
    if code == 0 || g.map_or(true, |v| v.3 == 0) {
        let shown = g.map_or("None".to_string(), |v| format!("({}, {}, {})", v.1, v.2, v.3));
        return fail(format!("mutated GetRNG not caught (exit {}, {})", code, shown));
    }
    Ok(format!(
        "{} calls of {} functions match the asm (RS, BM; the {} required reached by the game, {} random calls each per run); a broken GetRNG is caught",
        total,
        funcs.len(),
        required.len(),
        HLE_FUZZ
    ))
}

type CheckFn = fn(&mut Smoke) -> R<String>;
const CHECKS: [(&str, &str, CheckFn); 10] = [
    ("shop-table", "New-game shop stock: read the table straight from the vanilla and the patched ROM files.", check_shop_table),
    ("shop-migrate", "An existing save loaded in the patched ROM gets its shop prices synced (SaveLoad hook, WP-A3).", check_shop_migrate),
    ("status-pages", "The status screen shows the Souls in pages of 6: 2 pages with 9/11 Souls (R wraps), 3 pages with 13 Souls.", check_status_pages),
    ("tuner", "Talk to the Frequency Tuner NPC in Higsby's: Yes sets flag 0x0E58 (Auto -> Tier 1).", check_tuner),
    ("mystery-data", "The two Blue Mystery Data (Z-Saver in Undernet 1, GP Power in ACDC Area 2): walk to each and open it.", check_mystery_data),
    ("chip-art", "Duo / GP Power art pointers lead to non-blank art in the WP-D2 block (vanilla: EWRAM pointers).", check_chip_art),
    ("pet-place", "The PC port's PET area name (read from the ROM) for two saves.", check_pet_place),
    ("duo-signal", "Duo's signal NPC in Meteor Comp 1 (200,150): only with Game Clear flag 0x0500 and only on the patched ROM.", check_duo_signal),
    ("wildcard-pa", "WP-D5: three `*` chips form a PA in battle (GigaCan1 in RS and BM, LifeSrd in BM); vanilla keeps the chips.", check_wildcard_pa),
    ("hle", "Plans C-1 to C-4: the hooked C functions match the asm call for call (RS, BM, game and random inputs), and a broken one is caught.", check_hle),
];

fn find_root(arg: Option<PathBuf>) -> PathBuf {
    if let Some(r) = arg {
        return r;
    }
    let cwd = env::current_dir().unwrap_or_else(|_| PathBuf::from("."));
    let mut d: Option<&Path> = Some(&cwd);
    while let Some(p) = d {
        if p.join("patch").join("build.py").exists() {
            return p.to_path_buf();
        }
        if p.join("MMBN4-Decomp").join("patch").join("build.py").exists() {
            return p.join("MMBN4-Decomp");
        }
        d = p.parent();
    }
    cwd
}

fn find_exe(root: &Path) -> Option<PathBuf> {
    for a in ["arm64", "x64"] {
        let p = root.join("build").join(format!("pc-{}", a)).join("Release").join("mmbn4.exe");
        if p.exists() {
            return Some(p);
        }
    }
    None
}

fn smoke(args: &[String]) -> ExitCode {
    let (mut k, mut list, mut exe, mut root) = (None::<String>, false, None::<PathBuf>, None::<PathBuf>);
    let mut i = 0;
    while i < args.len() {
        match args[i].as_str() {
            "-k" => { i += 1; k = args.get(i).cloned(); }
            "--list" => list = true,
            "--exe" => { i += 1; exe = args.get(i).map(PathBuf::from); }
            "--root" => { i += 1; root = args.get(i).map(PathBuf::from); }
            o => { eprintln!("unknown option {}", o); return ExitCode::from(2); }
        }
        i += 1;
    }
    if list {
        for (n, d, _) in CHECKS.iter() {
            println!("{}: {}", n, d);
        }
        return ExitCode::SUCCESS;
    }
    let root = find_root(root);
    let exe = exe.or_else(|| find_exe(&root));
    let exe = match exe {
        Some(e) if e.exists() => e,
        _ => {
            println!("mmbn4.exe not found: run python ports/pc/build_pc.py (or pass --exe)");
            return ExitCode::from(1);
        }
    };
    let work = env::temp_dir().join(format!(
        "ve-smoke-rs-{}-{}",
        std::process::id(),
        std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map(|d| d.as_nanos()).unwrap_or(0)
    ));
    if let Err(e) = fs::create_dir_all(&work) {
        eprintln!("cannot create {}: {}", work.display(), e);
        return ExitCode::from(1);
    }
    let mut s = Smoke { exe, work: work.clone(), root, n: 0, rom_cache: BTreeMap::new() };
    let mut fails = 0;
    for (name, _, f) in CHECKS.iter() {
        if let Some(k) = &k {
            if !name.contains(k.as_str()) {
                continue;
            }
        }
        match f(&mut s) {
            Ok(m) => println!("PASS {}: {}", name, m),
            Err(E::Skip(m)) => println!("SKIP {}: {}", name, m),
            Err(E::Fail(m)) => {
                fails += 1;
                println!("FAIL {}: {}", name, m);
            }
        }
    }
    let _ = fs::remove_dir_all(&work);
    println!("smoke test: {}", if fails > 0 { "FAILED" } else { "ok" });
    ExitCode::from(if fails > 0 { 1 } else { 0 })
}

fn main() -> ExitCode {
    let args: Vec<String> = env::args().skip(1).collect();
    let _ = ver_name;
    match args.first().map(|s| s.as_str()) {
        Some("smoke") => smoke(&args[1..]),
        Some("gate") => gate::gate(&args[1..]),
        _ => {
            eprintln!("Usage: mmbn-qa smoke [--list] [-k NAME] [--exe PATH] [--root DIR]\n       mmbn-qa gate <WORKTREE> [--out DIR] [--steps ..] [--base REF] [--ref FILE]");
            ExitCode::from(2)
        }
    }
}

#[cfg(all(test, windows))]
mod run_tests {
    use super::*;

    /// A command that runs for about a second.
    fn ping(count: &str) -> Command {
        let mut c = Command::new("ping");
        c.args(["-n", count, "127.0.0.1"]);
        c
    }

    #[test]
    fn run_survives_a_sleep() {
        let mut t = 0;
        // the machine sleeps 6 h right after the start; the child is still running at the first check
        let r = run_exe_with(&mut ping("2"), 900, move || {
            t = if t == 0 { 1 } else { 21_600 };
            (Duration::from_secs(t), Duration::from_secs(t))
        })
        .unwrap();
        assert_eq!(r.code, 0);
        assert!(r.stdout.contains("127.0.0.1"));
    }

    #[test]
    fn hung_run_is_killed() {
        let mut t = 0;
        let start = Instant::now();
        let r = run_exe_with(&mut ping("30"), 100, move || {
            t += 30;
            (Duration::from_secs(t), Duration::from_secs(t))
        });
        assert_eq!(r.err(), Some("timeout after 100 s".to_string()));
        assert!(start.elapsed() < Duration::from_secs(20));
    }
}
