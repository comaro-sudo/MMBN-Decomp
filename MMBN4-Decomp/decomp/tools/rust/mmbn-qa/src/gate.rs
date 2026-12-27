//! `mmbn-qa gate`: the merge gate of a worktree, checked in (plan/rust-tools-port.md, RT-3).
//!
//! Port of the scratchpad PowerShell gate (gate-r2.ps1, s0-ref.ps1, s0-corpus.ps1, s0-gcc.sh, pet-diff.ps1):
//! same runs, inputs, frame counts, saves and flags. See docs/tests/rust-port-rt3.md.
//!
//! Usage:
//!   mmbn-qa gate <WORKTREE> [--out DIR] [--steps a,b,..] [--base REF] [--ref FILE]
//!
//! Every step writes its output under --out. The summary table goes to stdout and <out>/summary.txt.
//! Exit status: 0 every check passed, 1 a check failed, 2 usage or setup error.

use std::env;
use std::fs::{self, File};
use std::path::{Path, PathBuf};
use std::process::{Command, ExitCode, Stdio};
use std::thread;
use std::time::{Duration, Instant, SystemTime, UNIX_EPOCH};

use crate::{forced_battle_rom, read_sram, E};

const STEPS: [&str; 8] = ["build", "ref", "diff", "gcc", "decomp", "smoke", "pet", "wiiu"];
const DEFAULT_REF: &str = include_str!("../gate-diff-ref.txt");
const WSL_DISTRO: &str = "Ubuntu-24.04";
const EXE: &str = "build/pc-arm64/Release/mmbn4.exe";

// Deadlines per process, in seconds of time the machine was awake (the PowerShell gate had none).
const RUN_S: u64 = 1800; // one mmbn4.exe run
const LONG_S: u64 = 7200; // build, smoke, make
/// A pause this long between two polls means the machine slept.
const SLEEP_GAP: Duration = Duration::from_secs(30);

// ---------- corpus (s0-ref.ps1, s0-corpus.ps1) ----------
const WALK: &str = "1300=RIGHT,1500=LEFT,1700=RIGHT,1900=LEFT,2100=RIGHT,2300=LEFT,2500=";
const RS_WALK: &str = "1300=DOWN,1500=LEFT,1800=UP,2100=RIGHT,2400=DOWN+LEFT,2700=UP+RIGHT,3000=";

/// A at `start`, then every 60 frames, 41 times.
fn fight(start: u32) -> String {
    (0..=40).map(|i| format!("{}=A,{}=", start + 60 * i, start + 6 + 60 * i)).collect::<Vec<_>>().join(",")
}

#[derive(Clone, Copy, PartialEq)]
enum Rom {
    Rs,
    Bm,
    Forced,
}

struct Run {
    name: &'static str,
    rom: Rom,
    save: &'static str,
    frames: u32,
    input: String,
    fuzz: u32,
}

fn corpus() -> Vec<Run> {
    let boot = crate::BOOT;
    let run = |name, rom, save, frames, input, fuzz| Run { name, rom, save, frames, input, fuzz };
    vec![
        run("fuzz_rs", Rom::Rs, "rs_souls", 1300, boot.to_string(), 300),
        run("fuzz_bm", Rom::Bm, "bm_souls", 1300, boot.to_string(), 300),
        run("walk_rs", Rom::Rs, "rs_souls", 3300, format!("{boot},{RS_WALK}"), 0),
        run("battle_bm", Rom::Bm, "bm_souls", 5500, format!("{boot},{WALK},{}", fight(3000)), 0),
        run("forced_rs", Rom::Forced, "rs_early", 4000, format!("{boot},{}", fight(1500)), 0),
    ]
}

/// The corpus saves: raw SRAM of the saves in ref/saves/.
const SAVES: [(&str, &str); 3] = [
    ("rs_souls", "mega-man-battle-network-4.22565.sps"),
    ("bm_souls", "mega-man-battle-network-4.4891.sps"),
    ("rs_early", "mega-man-battle-network-4.4440.sps"),
];

// ---------- pure helpers ----------
/// (check rows, rows with mismatches) of one `--hle check` output.
fn count_rows(out: &str) -> (usize, usize) {
    let bad_row = |l: &str| {
        l.contains("MISMATCH")
            || l.match_indices("bad=").any(|(i, _)| l[i + 4..].starts_with(|c: char| ('1'..='9').contains(&c)))
    };
    (out.lines().filter(|l| l.starts_with("check ")).count(), out.lines().filter(|l| bad_row(l)).count())
}

#[derive(Debug, PartialEq)]
enum Diff {
    Identical,
    Converged { count: u32, first: u32, last: u32 },
    Diverged(String),
}

fn parse_diff(out: &str) -> Option<Diff> {
    let line = out.lines().find(|l| l.starts_with("diff game="))?;
    if line.contains(": IDENTICAL") {
        Some(Diff::Identical)
    } else if let Some((_, rest)) = line.split_once(": CONVERGED (") {
        let (count, rest) = rest.split_once(" divergent frames, ")?;
        let (first, rest) = rest.split_once("..")?;
        let (last, _) = rest.split_once(';')?;
        Some(Diff::Converged { count: count.parse().ok()?, first: first.parse().ok()?, last: last.parse().ok()? })
    } else {
        line.split_once(": ").map(|(_, r)| Diff::Diverged(r.to_string()))
    }
}

fn parse_ref(text: &str) -> Result<Vec<(String, u32, u32)>, String> {
    let mut v = vec![];
    for l in text.lines().map(str::trim).filter(|l| !l.is_empty() && !l.starts_with('#')) {
        let parsed = l.split_once(char::is_whitespace).and_then(|(n, r)| {
            let (a, b) = r.trim().split_once("..")?;
            Some((n.to_string(), a.parse().ok()?, b.parse().ok()?))
        });
        v.push(parsed.ok_or_else(|| format!("bad reference line: {l}"))?);
    }
    Ok(v)
}

/// Pass/fail of one diff run against its reference range, with the text for the table.
fn judge_diff(code: Option<i32>, out: &str, want: Option<(u32, u32)>) -> (bool, String) {
    let exit = code.map_or("none".to_string(), |c| c.to_string());
    let want_s = want.map_or("no reference".to_string(), |(a, b)| format!("{a}..{b}"));
    match parse_diff(out) {
        None => (false, format!("no diff line (exit {exit})")),
        Some(Diff::Diverged(s)) => (false, s),
        Some(Diff::Identical) => (code == Some(0), format!("identical (exit {exit}; reference {want_s})")),
        Some(Diff::Converged { count, first, last }) => (
            code == Some(3) && want == Some((first, last)),
            format!("converged, {count} frames {first}..{last} (reference {want_s}; exit {exit})"),
        ),
    }
}

/// `C:\a\b` -> `/mnt/c/a/b`.
fn wsl_path(p: &Path) -> String {
    let s = p.to_string_lossy().replace('\\', "/");
    let s = s.strip_prefix("//?/").unwrap_or(&s);
    let b = s.as_bytes();
    if b.len() >= 2 && b[1] == b':' {
        format!("/mnt/{}{}", (b[0] as char).to_ascii_lowercase(), &s[2..])
    } else {
        s.to_string()
    }
}

fn secs(d: Duration) -> String {
    let s = d.as_secs();
    if s >= 60 {
        format!("{}m{:02}s", s / 60, s % 60)
    } else {
        format!("{:.1}s", d.as_secs_f64())
    }
}

// ---------- processes ----------
struct Proc {
    /// Exit code; None if it timed out, was killed or did not start.
    code: Option<i32>,
    out: String,
    err: String,
    slept: Duration,
    time: Duration,
}

fn kill_tree(child: &mut std::process::Child) {
    // Only the process started here and its children.
    if cfg!(windows) {
        let _ = Command::new("taskkill")
            .args(["/T", "/F", "/PID", &child.id().to_string()])
            .stdout(Stdio::null())
            .stderr(Stdio::null())
            .status();
    }
    let _ = child.kill();
    let _ = child.wait();
}

/// Runs `cmd` with stdout in `<log>.txt` and stderr in `<log>.err`. The deadline counts only time the
/// machine was awake: each poll adds at most 1 s, so a sleep does not use it up.
fn run_proc(mut cmd: Command, log: &Path, timeout_s: u64) -> Proc {
    let (op, ep) = (log.with_extension("txt"), log.with_extension("err"));
    let start = Instant::now();
    let fail = |m: String| Proc { code: None, out: String::new(), err: m, slept: Duration::ZERO, time: start.elapsed() };
    let (o, e) = match (File::create(&op), File::create(&ep)) {
        (Ok(o), Ok(e)) => (o, e),
        _ => return fail(format!("cannot write {}", op.display())),
    };
    let mut child = match cmd.stdin(Stdio::null()).stdout(o).stderr(e).spawn() {
        Ok(c) => c,
        Err(e) => return fail(format!("cannot start {:?}: {e}", cmd.get_program())),
    };
    let (mut awake, mut slept) = (Duration::ZERO, Duration::ZERO);
    let (mut mono, mut wall) = (Instant::now(), SystemTime::now());
    let code = loop {
        match child.try_wait() {
            Ok(Some(st)) => break st.code(),
            Ok(None) => {}
            Err(_) => break None,
        }
        thread::sleep(Duration::from_millis(100));
        let gap = mono.elapsed().max(wall.elapsed().unwrap_or_default());
        (mono, wall) = (Instant::now(), SystemTime::now());
        if gap > SLEEP_GAP {
            slept += gap;
        }
        awake += gap.min(Duration::from_secs(1));
        if awake > Duration::from_secs(timeout_s) {
            kill_tree(&mut child);
            let _ = fs::write(log.with_extension("timeout"), format!("killed after {timeout_s} s awake\n"));
            break None;
        }
    };
    let read = |p: &Path| fs::read(p).map(|b| String::from_utf8_lossy(&b).into_owned()).unwrap_or_default();
    Proc { code, out: read(&op), err: read(&ep), slept, time: start.elapsed() }
}

// ---------- the gate ----------
struct Row {
    step: &'static str,
    check: String,
    status: &'static str, // PASS, FAIL or NOTE
    detail: String,
    time: Option<Duration>,
}

struct Gate {
    /// The worktree's repo root and its MMBN4-Decomp folder.
    repo: PathBuf,
    game: PathBuf,
    out: PathBuf,
    base: String,
    reference: Vec<(String, u32, u32)>,
    rows: Vec<Row>,
}

impl Gate {
    fn row(&mut self, step: &'static str, check: &str, ok: bool, detail: String, time: Option<Duration>) {
        let status = if ok { "PASS" } else { "FAIL" };
        println!("{status} {step}/{check}: {detail}");
        self.rows.push(Row { step, check: check.to_string(), status, detail, time });
    }

    fn cmd(&self, program: impl AsRef<std::ffi::OsStr>, cwd: &Path) -> Command {
        let mut c = Command::new(program);
        c.current_dir(cwd).env_remove("MMBN_PY_TOOLS");
        c
    }

    /// Runs a process and judges it. A failure in a run during which the machine slept is run once more
    /// (smoke.py's own subprocess timeouts do not survive a sleep). Returns the last process.
    fn check<M, J>(&mut self, step: &'static str, name: &str, log: &str, timeout_s: u64, make: M, judge: J) -> Proc
    where
        M: Fn(&Self) -> Command,
        J: Fn(&Proc) -> (bool, String),
    {
        let log = self.out.join(log);
        let mut p = run_proc(make(self), &log, timeout_s);
        let (mut ok, mut detail) = judge(&p);
        if !ok && !p.slept.is_zero() {
            println!("     {step}/{name}: failed after the machine slept {}; running it again", secs(p.slept));
            p = run_proc(make(self), &log, timeout_s);
            (ok, detail) = judge(&p);
            detail.push_str(" (rerun after a sleep)");
        }
        if !ok && p.code.is_none() {
            detail.push_str(&format!("; timed out or did not start {}", crate::tail(&p.err, 200)));
        }
        self.row(step, name, ok, detail, Some(p.time));
        p
    }

    fn exit_ok(p: &Proc) -> String {
        p.code.map_or("no exit code".to_string(), |c| format!("exit {c}"))
    }

    fn build(&mut self) -> bool {
        let rust = self.game.join("decomp/tools/rust");
        let p = self.check("build", "cargo", "build_cargo", LONG_S,
            |g| { let mut c = g.cmd("cargo", &rust); c.args(["build", "--release", "-q"]); c },
            |p| (p.code == Some(0), Self::exit_ok(p)));
        if p.code != Some(0) {
            return false;
        }
        let exe = self.game.join(EXE);
        if exe.exists() {
            if let Err(e) = fs::remove_file(&exe) {
                self.row("build", "pc port", false, format!("cannot delete the old mmbn4.exe: {e}"), None);
                return false;
            }
        }
        let p = self.check("build", "pc port", "build_pc", LONG_S,
            |g| { let mut c = g.cmd("python", &g.game); c.arg("ports/pc/build_pc.py"); c },
            |p| (p.code == Some(0) && exe.exists(), format!("{}, mmbn4.exe {}", Self::exit_ok(p), if exe.exists() { "built" } else { "missing" })));
        p.code == Some(0) && exe.exists()
    }

    /// Writes the corpus saves and the forced-battle ROM under <out>/inputs.
    fn inputs(&mut self) -> Result<PathBuf, String> {
        let dir = self.out.join("inputs");
        fs::create_dir_all(&dir).map_err(|e| e.to_string())?;
        for (name, sps) in SAVES {
            let sram = read_sram(&self.game.join("ref/saves").join(sps))?;
            fs::write(dir.join(format!("{name}.sav")), &sram[..sram.len().min(0x8000)]).map_err(|e| e.to_string())?;
        }
        match forced_battle_rom(&self.game.join("roms/bn4_rs_us.gba"), &dir.join("rs_forced.gba")) {
            Ok(_) => Ok(dir),
            Err(E::Fail(m) | E::Skip(m)) => Err(m),
        }
    }

    /// An mmbn4.exe command on a fresh copy of the run's save. Always --test or --diff, output to files.
    fn emu(&self, inputs: &Path, r: &Run, log: &str, mode: &[&str]) -> Command {
        let sav = self.out.join(format!("{log}.sav"));
        let _ = fs::copy(inputs.join(format!("{}.sav", r.save)), &sav); // a missing save fails the run
        let mut c = self.cmd(self.game.join(EXE), &self.game);
        match r.rom {
            Rom::Rs => c.arg("roms/bn4_rs_us.gba"),
            Rom::Bm => c.arg("roms/bn4_bm_us.gba"),
            Rom::Forced => c.arg(inputs.join("rs_forced.gba")),
        };
        c.args(mode).arg("--save").arg(sav).arg("--input").arg(&r.input);
        if mode[0] == "--test" && r.fuzz > 0 {
            c.args(["--hle-fuzz", &r.fuzz.to_string()]);
        }
        c
    }

    fn want(&self, run: &str) -> Option<(u32, u32)> {
        self.reference.iter().find(|r| r.0 == run).map(|r| (r.1, r.2))
    }

    fn ref_runs(&mut self, inputs: &Path) {
        for r in corpus() {
            let frames = r.frames.to_string();
            let mode = ["--test", frames.as_str(), "--hle", "check"];
            self.check("ref", r.name, r.name, RUN_S,
                |g| g.emu(inputs, &r, r.name, &mode),
                |p| {
                    let (rows, bad) = count_rows(&p.out);
                    let skipped = r.fuzz > 0 && (p.out.contains("fuzz: no real call") || p.err.contains("fuzz: no real call"));
                    let note = if skipped { ", fuzz skipped" } else { "" };
                    (p.code == Some(0) && rows > 0 && bad == 0 && !skipped, format!("rows={rows} badrows={bad} {}{note}", Self::exit_ok(p)))
                });
        }
    }

    fn diff_runs(&mut self, inputs: &Path) {
        for r in corpus().into_iter().filter(|r| r.fuzz == 0) {
            let frames = r.frames.to_string();
            let log = format!("diff_{}", r.name);
            let want = self.want(r.name);
            self.check("diff", r.name, &log, RUN_S,
                |g| g.emu(inputs, &r, &log, &["--diff", &frames, "--hle", "all"]),
                |p| judge_diff(p.code, &p.out, want));
        }
    }

    /// pet-diff.ps1: the Red Sun PET input of docs/tests/hle-c2-gate.md, on both versions.
    fn pet(&mut self, inputs: &Path) {
        let doc = fs::read_to_string(self.game.join("docs/tests/hle-c2-gate.md")).unwrap_or_default();
        let input = doc.lines().find(|l| l.starts_with("600=START,") && l.contains("1300=START")).map(|l| l.trim().to_string());
        let Some(input) = input else {
            self.row("pet", "input", false, "no PET input line in docs/tests/hle-c2-gate.md".into(), None);
            return;
        };
        for (name, rom, save) in [("pet_rs", Rom::Rs, "rs_souls"), ("pet_bm", Rom::Bm, "bm_souls")] {
            let r = Run { name, rom, save, frames: 6000, input: input.clone(), fuzz: 0 };
            let log = format!("{name}_check");
            self.check("pet", &log, &log, RUN_S,
                |g| g.emu(inputs, &r, &log, &["--test", "6000", "--hle", "check"]),
                |p| {
                    let (rows, bad) = count_rows(&p.out);
                    let game = p.out.lines().any(|l| l.starts_with("game="));
                    (p.code == Some(0) && rows > 0 && bad == 0 && game, format!("rows={rows} badrows={bad} {}", Self::exit_ok(p)))
                });
            let log = format!("{name}_diff");
            let want = self.want(name);
            self.check("pet", &log, &log, RUN_S,
                |g| g.emu(inputs, &r, &log, &["--diff", "6000", "--hle", "all"]),
                |p| judge_diff(p.code, &p.out, want));
        }
    }

    /// s0-gcc.sh: GCC syntax check of the hook sources.
    fn gcc(&mut self) {
        let script = format!(
            "cd '{}' || exit 1\n\
             command -v gcc >/dev/null || {{ echo 'gcc not found'; exit 1; }}\n\
             n=0; fails=0\n\
             for f in ports/common/hle/*.c; do\n\
             \x20 [ -f \"$f\" ] || continue\n\
             \x20 n=$((n+1))\n\
             \x20 all=$(gcc -std=c11 -fsyntax-only -Wall -Wextra -Iports/common -Iports/common/hle -Idecomp/include \"$f\" 2>&1); rc=$?\n\
             \x20 out=$(printf '%s\\n' \"$all\" | grep -E 'error|warning')\n\
             \x20 if [ -n \"$out\" ] || [ $rc -ne 0 ]; then fails=$((fails+1)); echo \"== $f\"; printf '%s\\n' \"$out\" | head -10; fi\n\
             done\n\
             echo \"done files=$n fails=$fails\"\n",
            wsl_path(&self.game).replace('\'', "'\\''")
        );
        let path = self.out.join("gcc.sh");
        if let Err(e) = fs::write(&path, script) {
            self.row("gcc", "hle/*.c", false, e.to_string(), None);
            return;
        }
        self.check("gcc", "hle/*.c", "gcc", RUN_S,
            |g| { let mut c = g.cmd("wsl.exe", &g.game); c.args(["-d", WSL_DISTRO, "--", "bash"]).arg(wsl_path(&path)); c },
            |p| {
                let last = p.out.lines().rev().find(|l| l.starts_with("done files=")).unwrap_or("no result line");
                let clean = last.ends_with(" fails=0") && !last.starts_with("done files=0 ");
                (p.code == Some(0) && clean, format!("{last}, {}", Self::exit_ok(p)))
            });
    }

    fn decomp(&mut self) {
        let dir = wsl_path(&self.game.join("decomp")).replace('\'', "'\\''");
        for (name, target, want) in [
            ("modern-check", "modern-check", "modern-check: OK"),
            ("modern-test", "modern-test", "ALL PASSED"),
            ("compare rs", "-B compare VERSION=rs", "bn4_rs.gba: OK"),
            ("compare bm", "-B compare VERSION=bm", "bn4_bm.gba: OK"),
        ] {
            let log = format!("decomp_{}", name.replace(' ', "_"));
            let line = format!("cd '{dir}' && make {target} 2>&1");
            self.check("decomp", name, &log, LONG_S,
                |g| { let mut c = g.cmd("wsl.exe", &g.game); c.args(["-d", WSL_DISTRO, "--", "bash", "-lc", line.as_str()]); c },
                |p| {
                    let last = p.out.lines().rev().find(|l| !l.trim().is_empty()).unwrap_or("").trim();
                    (p.code == Some(0) && last.contains(want), format!("{last} ({})", Self::exit_ok(p)))
                });
        }
    }

    fn smoke(&mut self) {
        let qa = self.game.join("decomp/tools/rust/target/release/mmbn-qa.exe");
        let hle = |s: &str| s.lines().filter(|l| l.to_ascii_lowercase().contains("hle")).map(String::from).collect::<Vec<_>>();
        let judge = |p: &Proc| {
            let lines = hle(&p.out);
            let pass = lines.iter().any(|l| l.starts_with("PASS hle:"));
            let shown = lines.first().map_or("no hle line".to_string(), |l| l.chars().take(90).collect());
            (p.code == Some(0) && pass, format!("{} {shown}", Self::exit_ok(p)))
        };
        let py = self.check("smoke", "python", "smoke_py", LONG_S,
            |g| {
                let mut c = g.cmd("python", &g.game);
                c.args(["patch/test/smoke/smoke.py", "-k", "hle"]).env("MMBN_PY_TOOLS", "1");
                c
            },
            judge);
        let rs = self.check("smoke", "rust", "smoke_rs", LONG_S,
            |g| { let mut c = g.cmd(&qa, &g.game); c.args(["smoke", "-k", "hle"]); c },
            judge);
        let (a, b) = (hle(&py.out), hle(&rs.out));
        let same = !a.is_empty() && a == b;
        self.row("smoke", "python = rust", same, format!("{} / {} hle lines, {}", a.len(), b.len(), if same { "equal" } else { "differ" }), None);
    }

    /// The Wii U build is only needed when emu_mgba.c changed: a note, not a failure.
    fn wiiu(&mut self) {
        let file = "MMBN4-Decomp/ports/common/emu_mgba.c";
        let p = run_proc(
            { let mut c = self.cmd("git", &self.repo); c.args(["diff", "--stat", &self.base, "--", file]); c },
            &self.out.join("wiiu"),
            RUN_S,
        );
        if p.code != Some(0) {
            self.row("wiiu", "emu_mgba.c", false, format!("git diff failed: {}", crate::tail(&p.err, 200)), Some(p.time));
            return;
        }
        let detail = if p.out.trim().is_empty() {
            format!("unchanged since {}", self.base)
        } else {
            format!("CHANGED since {}: also build the Wii U port", self.base)
        };
        println!("NOTE wiiu/emu_mgba.c: {detail}");
        self.rows.push(Row { step: "wiiu", check: "emu_mgba.c".into(), status: "NOTE", detail, time: Some(p.time) });
    }

    fn summary(&self, total: Duration) -> (String, bool) {
        let fails = self.rows.iter().filter(|r| r.status == "FAIL").count();
        let passes = self.rows.iter().filter(|r| r.status == "PASS").count();
        let mut s = format!("{:<6} {:<15} {:<6} {:>8}  detail\n", "step", "check", "result", "time");
        for r in &self.rows {
            let t = r.time.map_or("-".to_string(), secs);
            s.push_str(&format!("{:<6} {:<15} {:<6} {t:>8}  {}\n", r.step, r.check, r.status, r.detail));
        }
        let ok = fails == 0 && passes > 0;
        s.push_str(&format!("gate: {} ({passes} passed, {fails} failed, {})\n", if ok { "PASS" } else { "FAIL" }, secs(total)));
        (s, ok)
    }
}

fn usage(m: &str) -> ExitCode {
    eprintln!("{m}\nusage: mmbn-qa gate <WORKTREE> [--out DIR] [--steps {}] [--base REF] [--ref FILE]", STEPS.join(","));
    ExitCode::from(2)
}

/// If this binary sits in the target directory that the build step rebuilds, Windows would not let cargo
/// replace it: run a copy from --out instead.
fn run_from_copy(rust: &Path, out: &Path, args: &[String]) -> Option<ExitCode> {
    let me = env::current_exe().ok()?;
    let inside = fs::canonicalize(&me).ok()?.starts_with(fs::canonicalize(rust.join("target")).ok()?);
    if !inside {
        return None;
    }
    let copy = out.join("mmbn-qa-gate.exe");
    if let Err(e) = fs::copy(&me, &copy) {
        return Some(usage(&format!("cannot copy the gate to {}: {e}", copy.display())));
    }
    let st = Command::new(&copy).arg("gate").args(args).status();
    Some(ExitCode::from(st.ok().and_then(|s| s.code()).unwrap_or(2) as u8))
}

pub fn gate(args: &[String]) -> ExitCode {
    let (mut tree, mut out, mut steps, mut base, mut refpath) = (None, None, None::<String>, "origin/main".to_string(), None);
    let mut it = args.iter();
    while let Some(a) = it.next() {
        let mut val = || it.next().cloned().ok_or_else(|| format!("{a} needs a value"));
        let r = match a.as_str() {
            "--out" => val().map(|v| out = Some(PathBuf::from(v))),
            "--steps" => val().map(|v| steps = Some(v)),
            "--base" => val().map(|v| base = v),
            "--ref" => val().map(|v| refpath = Some(PathBuf::from(v))),
            o if o.starts_with('-') => Err(format!("unknown option {o}")),
            _ if tree.is_some() => Err("more than one worktree".to_string()),
            _ => {
                tree = Some(PathBuf::from(a));
                Ok(())
            }
        };
        if let Err(e) = r {
            return usage(&e);
        }
    }
    let Some(tree) = tree else { return usage("missing <WORKTREE>") };
    let steps: Vec<String> = match steps {
        Some(s) => s.split(',').map(|x| x.trim().to_string()).collect(),
        None => STEPS.iter().map(|s| s.to_string()).collect(),
    };
    if let Some(bad) = steps.iter().find(|s| !STEPS.contains(&s.as_str())) {
        return usage(&format!("unknown step {bad}"));
    }
    let Ok(tree) = std::path::absolute(&tree) else { return usage("bad worktree path") };
    let game = if tree.join("patch/build.py").exists() { tree.clone() } else { tree.join("MMBN4-Decomp") };
    if !game.join("patch/build.py").exists() {
        return usage(&format!("{} is not a worktree of this repo", tree.display()));
    }
    let repo = game.parent().map(Path::to_path_buf).unwrap_or_else(|| tree.clone());
    let out = out.unwrap_or_else(|| {
        let t = SystemTime::now().duration_since(UNIX_EPOCH).map(|d| d.as_secs()).unwrap_or(0);
        env::temp_dir().join(format!("mmbn-gate-{t}"))
    });
    let Ok(out) = std::path::absolute(&out) else { return usage("bad --out path") };
    if let Err(e) = fs::create_dir_all(&out) {
        return usage(&format!("cannot create {}: {e}", out.display()));
    }
    let want = |s: &str| steps.iter().any(|x| x == s);
    if want("build") {
        if let Some(code) = run_from_copy(&game.join("decomp/tools/rust"), &out, args) {
            return code;
        }
    }
    // the reference of the gated tree, so a merge that moves a range carries it
    let own = game.join("decomp/tools/rust/mmbn-qa/gate-diff-ref.txt");
    let refpath = refpath.or_else(|| own.exists().then_some(own));
    let text = match &refpath {
        Some(p) => match fs::read_to_string(p) {
            Ok(t) => t,
            Err(e) => return usage(&format!("{}: {e}", p.display())),
        },
        None => DEFAULT_REF.to_string(),
    };
    let reference = match parse_ref(&text) {
        Ok(r) => r,
        Err(e) => return usage(&e),
    };
    println!("gate: {}", game.display());
    println!("out:  {}", out.display());
    println!("ref:  {}", refpath.map_or("built in".to_string(), |p| p.display().to_string()));

    let start = Instant::now();
    let mut g = Gate { repo, game, out, base, reference, rows: vec![] };
    if !want("build") || g.build() {
        // the runs of mmbn4.exe need the build and the corpus saves
        let emu = want("ref") || want("diff") || want("pet");
        let inputs = if !emu {
            None
        } else if !g.game.join(EXE).exists() {
            g.row("build", "mmbn4.exe", false, format!("{EXE} is missing: run the build step"), None);
            None
        } else {
            g.inputs().map_err(|e| g.row("ref", "inputs", false, e, None)).ok()
        };
        if let Some(inputs) = &inputs {
            if want("ref") {
                g.ref_runs(inputs);
            }
            if want("diff") {
                g.diff_runs(inputs);
            }
        }
        if want("gcc") {
            g.gcc();
        }
        if want("decomp") {
            g.decomp();
        }
        if want("smoke") {
            g.smoke();
        }
        if let (Some(inputs), true) = (&inputs, want("pet")) {
            g.pet(inputs);
        }
        if want("wiiu") {
            g.wiiu();
        }
    } else {
        g.row("build", "stop", false, "BUILD FAILED: the other steps did not run".into(), None);
    }
    let (table, ok) = g.summary(start.elapsed());
    print!("\n{table}");
    if let Err(e) = fs::write(g.out.join("summary.txt"), &table) {
        eprintln!("cannot write summary.txt: {e}");
        return ExitCode::from(2);
    }
    if steps.len() < STEPS.len() {
        println!("note: only the steps {} ran; this is not the full gate", steps.join(","));
    }
    ExitCode::from(if ok { 0 } else { 1 })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn rows_and_bad_rows() {
        let out = "check GetRNG calls=10 ok=10 bad=0 (irq-split 0) declined=0\n\
                   check SeedRNG                  calls=0 (not reached)\n\
                   check X calls=12 ok=2 bad=10 (irq-split 0) declined=0 first: r0\n\
                   game=AGB-B4WE\n";
        assert_eq!(count_rows(out), (3, 1));
        assert_eq!(count_rows(""), (0, 0));
    }

    #[test]
    fn diff_lines_and_reference() {
        let c = "diff game=AGB-B4WE frames=3300: CONVERGED (12 divergent frames, 6..2185; identical from frame 2186 on; EWRAM)\n";
        assert_eq!(parse_diff(c), Some(Diff::Converged { count: 12, first: 6, last: 2185 }));
        assert!(judge_diff(Some(3), c, Some((6, 2185))).0);
        assert!(!judge_diff(Some(3), c, Some((6, 802))).0);
        assert!(!judge_diff(Some(3), c, None).0);
        assert!(!judge_diff(Some(1), c, Some((6, 2185))).0);
        let d = "diff game=AGB-B4WE frames=10: DIVERGED at frame 6 (4 divergent frames; EWRAM)\n";
        assert!(!judge_diff(Some(1), d, Some((6, 9))).0);
        let i = "diff game=AGB-B4WE frames=10: IDENTICAL (EWRAM; stack-only frames: 0)\n";
        assert!(judge_diff(Some(0), i, Some((6, 9))).0);
        assert!(!judge_diff(Some(0), "", Some((6, 9))).0);
    }

    #[test]
    fn built_in_reference_has_every_diff_run() {
        let r = parse_ref(DEFAULT_REF).unwrap();
        let names: Vec<&str> = r.iter().map(|x| x.0.as_str()).collect();
        assert_eq!(names, ["walk_rs", "battle_bm", "forced_rs", "pet_rs", "pet_bm"]);
        assert!(parse_ref("walk_rs 6-2185").is_err());
    }

    #[test]
    fn corpus_inputs() {
        // same script as s0-ref.ps1's $fight
        let f = fight(3000);
        assert!(f.starts_with("3000=A,3006=,3060=A,"));
        assert!(f.ends_with("5400=A,5406="));
        assert_eq!(corpus().len(), 5);
    }

    #[test]
    fn wsl_paths() {
        assert_eq!(wsl_path(Path::new(r"C:\a\b c")), "/mnt/c/a/b c");
        assert_eq!(wsl_path(Path::new(r"\\?\D:\x")), "/mnt/d/x");
    }

    #[cfg(windows)]
    #[test]
    fn process_output_exit_and_deadline() {
        let dir = env::temp_dir().join(format!("mmbn-gate-test-{}", std::process::id()));
        fs::create_dir_all(&dir).unwrap();
        let mut c = Command::new("cmd");
        c.args(["/c", "echo hi& exit 3"]);
        let p = run_proc(c, &dir.join("a"), 60);
        assert_eq!((p.code, p.out.trim()), (Some(3), "hi"));
        let mut c = Command::new("ping");
        c.args(["-n", "30", "127.0.0.1"]);
        let p = run_proc(c, &dir.join("b"), 1);
        assert_eq!(p.code, None);
        assert!(p.time < Duration::from_secs(20));
        let _ = fs::remove_dir_all(&dir);
    }
}
