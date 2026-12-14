//! mmbn-regen: Rust port of tools/disasm.py (fast and verified passes) and
//! tools/merge_bm.py. Output is byte-identical to the Python tools (see
//! docs/tests/rust-port-r1.md).
//!
//!   mmbn-regen disasm [--no-verify] [--version rs|bm] [--jobs N] [--decomp DIR] seg...
//!   mmbn-regen merge [--dry-run] [--decomp DIR] [seg ...]
//!   mmbn-regen regen [--fast] [--decomp DIR] [seg ...]        (fast + verified + merge)
//!
//! Run from decomp/ (like tools/regen.sh), or pass --decomp.

mod arm;
mod merge;
mod segment;
mod thumb;
mod toml;

use segment::{load_cfg, Common, SegCfg, Segment, BASE};
use std::collections::HashSet;
use std::io::Write;
use std::path::{Path, PathBuf};
use std::process::{Command, ExitCode};
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::Mutex;

#[derive(Debug, Clone)]
pub struct Insn {
    pub addr: u32,
    pub size: u32,
    pub mnem: String,
    pub ops: String,
}

struct Ctx {
    decomp: PathBuf,
    root: PathBuf,
}

fn python() -> String {
    std::env::var("PY").ok().filter(|s| !s.is_empty()).unwrap_or_else(|| "python3".to_string())
}

fn build(ctx: &Ctx, v: &str) -> Result<(bool, String), String> {
    let st = Command::new(python())
        .arg(ctx.decomp.join("tools").join("split.py"))
        .arg(v)
        .stdout(std::process::Stdio::null())
        .status()
        .map_err(|e| format!("split.py: {e}"))?;
    if !st.success() {
        return Err(format!("split.py {v} failed"));
    }
    let out = Command::new("make")
        .arg("-C")
        .arg(&ctx.decomp)
        .arg(format!("VERSION={v}"))
        .output()
        .map_err(|e| format!("make: {e}"))?;
    let mut log = String::from_utf8_lossy(&out.stdout).into_owned();
    log.push_str(&String::from_utf8_lossy(&out.stderr));
    Ok((out.status.success(), log))
}

/// `(?:build/bm/norm/)?<out_rel>:(\d+): Error: ([^\n]*)` over the whole log.
fn find_errors(log: &str, out_rel: &str) -> Vec<(usize, String)> {
    let mut v = Vec::new();
    let mut from = 0;
    while let Some(p) = log[from..].find(out_rel) {
        let s = from + p + out_rel.len();
        let rest = &log[s..];
        let mut ok = false;
        if let Some(r) = rest.strip_prefix(':') {
            let nd = r.bytes().take_while(|c| c.is_ascii_digit()).count();
            if nd > 0 {
                if let Some(m) = r[nd..].strip_prefix(": Error: ") {
                    let msg = m.split('\n').next().unwrap().to_string();
                    v.push((r[..nd].parse().unwrap_or(0), msg.clone()));
                    from = s + 1 + nd + ": Error: ".len() + msg.len();
                    ok = true;
                }
            }
        }
        if !ok {
            from = from + p + 1;
        }
    }
    v
}

fn squash_quotes(m: &str) -> String {
    // re.sub(r"`[^`]*'", "`...'", m)
    let mut out = String::new();
    let b: Vec<char> = m.chars().collect();
    let mut i = 0;
    while i < b.len() {
        if b[i] == '`' {
            let mut j = i + 1;
            while j < b.len() && b[j] != '`' && b[j] != '\'' {
                j += 1;
            }
            if j < b.len() && b[j] == '\'' {
                out.push_str("`...'");
                i = j + 1;
                continue;
            }
        }
        out.push(b[i]);
        i += 1;
    }
    out
}

fn run_segment(ctx: &Ctx, c: &Common, cfg: &SegCfg, verify: bool) -> Result<(), String> {
    let v = c.v.as_str();
    let mut seg = Segment::new(c, cfg);
    seg.classify()?;
    let sub = if v == "rs" { PathBuf::new() } else { PathBuf::from(v) };
    let out_dir = ctx.decomp.join("asm").join(&sub);
    std::fs::create_dir_all(&out_dir).map_err(|e| e.to_string())?;
    let out = out_dir.join(format!("{}.s", cfg.name));
    let out_rel = if v == "rs" { format!("asm/{}.s", cfg.name) } else { format!("asm/{v}/{}.s", cfg.name) };
    for attempt in 1..=8 {
        let (text, line_of) = seg.emit();
        std::fs::write(&out, &text).map_err(|e| format!("{}: {e}", out.display()))?;
        if !verify {
            return Ok(());
        }
        let (ok, log) = build(ctx, v)?;
        if !ok {
            let errs = find_errors(&log, &out_rel);
            let primary: Vec<&(usize, String)> = errs.iter().filter(|e| !e.1.contains("invalid offset")).collect();
            let chosen: Vec<&(usize, String)> = if primary.is_empty() { errs.iter().collect() } else { primary };
            let bad: HashSet<usize> = chosen.iter().map(|e| e.0).collect();
            let hit: HashSet<u32> = line_of.iter().filter(|(_, ln)| bad.contains(ln)).map(|(a, _)| *a).collect();
            if hit.is_empty() {
                let tail: String = log.chars().rev().take(3000).collect::<Vec<_>>().into_iter().rev().collect();
                println!("{tail}");
                return Err("build failed outside known instructions".into());
            }
            println!("attempt {attempt}: {} instruction(s) rejected by as -> raw", hit.len());
            seg.raw.extend(hit);
            let mut seen: Vec<(String, String)> = Vec::new();
            for (_, m) in &errs {
                let key = squash_quotes(m);
                if !seen.iter().any(|s| s.0 == key) {
                    seen.push((key, m.clone()));
                }
            }
            for (_, ex) in seen.iter().take(4) {
                println!("    as: {ex}");
            }
            continue;
        }
        let bp = ctx.decomp.join("build").join(v).join(format!("bn4_{v}.gba"));
        let built = std::fs::read(&bp).map_err(|e| format!("{}: {e}", bp.display()))?;
        let (lo, hi) = ((cfg.start - BASE) as usize, (cfg.end - BASE) as usize);
        let diffs: Vec<u32> = (lo..hi).filter(|&i| built.get(i) != c.rom.get(i)).map(|i| i as u32 + BASE).collect();
        if diffs.is_empty() {
            println!(
                "{}: MATCH ({} instructions, {} raw, {} literals, {} external refs)",
                cfg.name,
                seg.insns.len(),
                seg.raw.len(),
                seg.literals.len(),
                seg.externs.len()
            );
            return Ok(());
        }
        let any_in = |a: u32, n: u32| -> bool {
            let p = diffs.partition_point(|&d| d < a);
            p < diffs.len() && diffs[p] < a + n
        };
        let hit: Vec<u32> = seg.insns.iter().filter(|(a, (i, _))| any_in(**a, i.size)).map(|(a, _)| *a).collect();
        let lits: Vec<u32> = seg.literals.iter().filter(|l| any_in(**l, 4)).copied().collect();
        if hit.is_empty() && lits.is_empty() {
            let d: Vec<String> = diffs.iter().take(8).map(|d| format!("{d:#x}")).collect();
            return Err(format!("mismatch outside instructions at {}", d.join(", ")));
        }
        println!("attempt {attempt}: {} instruction(s) / {} literal(s) differ -> raw", hit.len(), lits.len());
        seg.raw.extend(hit);
        seg.raw_lits.extend(lits);
    }
    Err("did not converge".into())
}

fn load_versions(ctx: &Ctx, versions: &[&str]) -> Result<Vec<(Common, Vec<SegCfg>)>, String> {
    let mut v = Vec::new();
    for ver in versions {
        v.push((Common::load(&ctx.decomp, &ctx.root, ver)?, load_cfg(&ctx.decomp, ver)?));
    }
    Ok(v)
}

fn cmd_disasm(ctx: &Ctx, args: &[String]) -> Result<i32, String> {
    let mut verify = true;
    let mut only: Option<String> = None;
    let mut jobs = std::env::var("MMBN_JOBS").ok().and_then(|s| s.parse::<usize>().ok()).unwrap_or(0);
    let mut segs: Vec<String> = Vec::new();
    let mut i = 0;
    while i < args.len() {
        match args[i].as_str() {
            "--no-verify" => verify = false,
            "--version" => {
                i += 1;
                only = args.get(i).cloned();
            }
            "--jobs" => {
                i += 1;
                jobs = args.get(i).and_then(|s| s.parse().ok()).unwrap_or(0);
            }
            a => segs.push(a.to_string()),
        }
        i += 1;
    }
    let versions: Vec<&str> = match only.as_deref() {
        Some("rs") => vec!["rs"],
        Some("bm") => vec!["bm"],
        None => vec!["rs", "bm"],
        Some(o) => return Err(format!("bad --version {o}")),
    };
    let data = load_versions(ctx, &versions)?;
    // jobs in Python's order: for each segment, rs then bm
    let mut tasks: Vec<(usize, usize)> = Vec::new();
    for s in &segs {
        for (vi, (_, cfgs)) in data.iter().enumerate() {
            match cfgs.iter().position(|c| &c.name == s) {
                Some(ci) => tasks.push((vi, ci)),
                None => return Err(format!("no segment {s}")),
            }
        }
    }
    if verify {
        for (vi, ci) in tasks {
            run_segment(ctx, &data[vi].0, &data[vi].1[ci], true)?;
        }
        return Ok(0);
    }
    let n = if jobs == 0 { std::thread::available_parallelism().map(|n| n.get()).unwrap_or(1) } else { jobs };
    let next = AtomicUsize::new(0);
    let err: Mutex<Option<String>> = Mutex::new(None);
    std::thread::scope(|sc| {
        for _ in 0..n.min(tasks.len()).max(1) {
            sc.spawn(|| loop {
                let k = next.fetch_add(1, Ordering::SeqCst);
                if k >= tasks.len() {
                    break;
                }
                let (vi, ci) = tasks[k];
                if let Err(e) = run_segment(ctx, &data[vi].0, &data[vi].1[ci], false) {
                    *err.lock().unwrap() = Some(e);
                    break;
                }
            });
        }
    });
    match err.into_inner().unwrap() {
        Some(e) => Err(e),
        None => Ok(0),
    }
}

fn default_segs() -> Vec<String> {
    "crt0 code_00 code_01 code_02 code_03 code_04 code_04b code_04c code_04d code_05 code_06 code_07 code_08 code_09"
        .split(' ')
        .map(String::from)
        .collect()
}

fn cmd_regen(ctx: &Ctx, args: &[String]) -> Result<i32, String> {
    let fast = args.iter().any(|a| a == "--fast");
    let mut segs: Vec<String> = args.iter().filter(|a| !a.starts_with("--")).cloned().collect();
    if segs.is_empty() {
        segs = default_segs();
    }
    let mut a1 = vec!["--no-verify".to_string()];
    a1.extend(segs.clone());
    cmd_disasm(ctx, &a1)?;
    if !fast {
        cmd_disasm(ctx, &segs)?;
    }
    merge::run(&ctx.decomp, &segs)
}

/// Test helper: lines "mode hexbytes" (mode t|a, bytes in memory order, addr 0x08001000).
fn cmd_decode_list(args: &[String]) -> Result<i32, String> {
    let text = std::fs::read_to_string(&args[0]).map_err(|e| e.to_string())?;
    let stdout = std::io::stdout();
    let mut o = std::io::BufWriter::new(stdout.lock());
    for line in text.lines() {
        let mut it = line.split_whitespace();
        let mode = it.next().unwrap_or("t");
        let hex = it.next().unwrap_or("");
        let bytes: Vec<u8> = (0..hex.len() / 2).map(|i| u8::from_str_radix(&hex[2 * i..2 * i + 2], 16).unwrap()).collect();
        let addr = 0x0800_1000u32;
        let r = if mode == "t" {
            Ok(thumb::decode(addr, &bytes))
        } else {
            arm::decode(addr, &bytes)
        };
        match r {
            Ok(Some(i)) => writeln!(o, "{} {}|{}", i.size, i.mnem, i.ops).unwrap(),
            Ok(None) => writeln!(o, "NONE").unwrap(),
            Err(_) => writeln!(o, "ERR").unwrap(),
        }
    }
    Ok(0)
}

fn find_decomp(arg: Option<String>) -> Result<(PathBuf, PathBuf), String> {
    let d = match arg {
        Some(d) => PathBuf::from(d),
        None => std::env::current_dir().map_err(|e| e.to_string())?,
    };
    let d = d.canonicalize().map_err(|e| format!("{}: {e}", d.display()))?;
    if !d.join("config").join("segments_rs.toml").exists() {
        return Err(format!("{} is not decomp/ (run from decomp/ or pass --decomp)", d.display()));
    }
    let root = d.parent().map(Path::to_path_buf).unwrap_or_else(|| d.clone());
    Ok((d, root))
}

fn real_main() -> Result<i32, String> {
    let mut args: Vec<String> = std::env::args().skip(1).collect();
    if args.is_empty() {
        eprintln!("usage: mmbn-regen <disasm|merge|regen> [options] [segments]  (see source header)");
        return Ok(2);
    }
    let cmd = args.remove(0);
    let mut decomp_arg = None;
    if let Some(p) = args.iter().position(|a| a == "--decomp") {
        decomp_arg = args.get(p + 1).cloned();
        args.drain(p..(p + 2).min(args.len()));
    }
    if cmd == "decode-list" {
        return cmd_decode_list(&args);
    }
    let (decomp, root) = find_decomp(decomp_arg)?;
    let ctx = Ctx { decomp, root };
    match cmd.as_str() {
        "disasm" => cmd_disasm(&ctx, &args),
        "merge" => merge::run(&ctx.decomp, &args),
        "regen" => cmd_regen(&ctx, &args),
        o => Err(format!("unknown subcommand {o}")),
    }
}

fn main() -> ExitCode {
    match real_main() {
        Ok(0) => ExitCode::SUCCESS,
        Ok(c) => ExitCode::from(c as u8),
        Err(e) => {
            eprintln!("mmbn-regen: {e}");
            ExitCode::from(1)
        }
    }
}
