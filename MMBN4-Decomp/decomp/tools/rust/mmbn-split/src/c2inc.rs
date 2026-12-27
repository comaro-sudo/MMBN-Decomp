//! `mmbn-split c-to-inc`: port of `decomp/tools/c_to_inc.py`.
//!
//! Compiles a C file (agbcc, old_agbcc or arm-none-eabi-gcc, all external) into a
//! Thumb assembly fragment that `decomp/asm/*.s` can `.include`.
//!
//!   mmbn-split c-to-inc [--decomp DIR] [--agbcc|--old-agbcc] [--O1] <in.c> <out.s>

use std::env;
use std::fs;
use std::path::{Path, PathBuf};
use std::process::{Command, Stdio};

const USAGE: &str =
    "usage: mmbn-split c-to-inc [--agbcc|--old-agbcc] [--O1] <in.c> <out.s>";

const SKIP_DIRECTIVES: [&str; 16] = [
    ".cpu", ".arch", ".fpu", ".eabi_attribute", ".file", ".text", ".section", ".ident", ".code",
    ".syntax", ".size", ".type", ".bss", ".data", ".gcc2_compiled.", ".gcc2_compiled.:",
];

/// `.Lfe<digits>:`, the function-end labels.
fn is_func_end_label(s: &str) -> bool {
    s.strip_prefix(".Lfe")
        .and_then(|r| r.strip_suffix(':'))
        .is_some_and(|d| !d.is_empty() && d.bytes().all(|b| b.is_ascii_digit()))
}

/// Namespaces compiler-generated local labels: `.L1` -> `.L_<stem>_1`.
fn rename_locals(line: &str, stem: &str) -> String {
    let mut out = String::with_capacity(line.len());
    let mut rest = line;
    while let Some(pos) = rest.find(".L") {
        let after = &rest[pos + 2..];
        let n = after
            .bytes()
            .take_while(|b| b.is_ascii_alphanumeric() || *b == b'_')
            .count();
        // Python's `\b` is Unicode-aware: a following non-ASCII letter is not a boundary.
        let boundary = !after[n..].chars().next().is_some_and(char::is_alphanumeric);
        if n > 0 && boundary {
            out.push_str(&rest[..pos]);
            out.push_str(".L_");
            out.push_str(stem);
            out.push('_');
            out.push_str(&after[..n]);
            rest = &after[n..];
        } else {
            out.push_str(&rest[..pos + 1]);
            rest = &rest[pos + 1..];
        }
    }
    out.push_str(rest);
    out
}

/// The text filter: compiler assembly in, include fragment out.
fn filter_asm(raw: &str, src: &str, stem: &str, use_agbcc: bool) -> String {
    // Python reads in text mode (universal newlines).
    let raw = raw.replace("\r\n", "\n").replace('\r', "\n");
    let compiler = if use_agbcc { "agbcc" } else { "arm-none-eabi-gcc" };
    let mut out = format!("@ Compiled from {src} by {compiler} (DC-5 C)\n    .thumb\n");
    if use_agbcc {
        out.push_str("    .syntax divided\n");
    }
    let mut in_rodata = false;
    for line in raw.lines() {
        let s = line.trim();
        if s.is_empty() || s.starts_with('@') {
            continue;
        }
        let first = s.split_whitespace().next().unwrap_or("");
        if first == ".section" {
            in_rodata = s.contains(".rodata");
            continue;
        }
        if first == ".text" {
            in_rodata = false;
            continue;
        }
        if in_rodata || SKIP_DIRECTIVES.contains(&first) || is_func_end_label(s) {
            continue;
        }
        if !use_agbcc && (first == ".align" || first == ".p2align") {
            continue;
        }
        out.push_str(&rename_locals(line, stem));
        out.push('\n');
    }
    if use_agbcc {
        out.push_str("    .syntax unified\n");
    }
    out
}

fn check_run(mut cmd: Command) -> Result<(), String> {
    let status = cmd.status().map_err(|e| format!("{:?}: {}", cmd.get_program(), e))?;
    if !status.success() {
        return Err(format!("{:?} failed: {}", cmd.get_program(), status));
    }
    Ok(())
}

pub fn run(args: &[String], mut decomp: PathBuf) -> Result<(), String> {
    let mut args = args;
    let (mut use_agbcc, mut use_old, mut opt) = (false, false, "-O2");
    while let Some(flag) = args.first().filter(|a| a.starts_with("--")) {
        match flag.as_str() {
            "--agbcc" => use_agbcc = true,
            "--old-agbcc" => {
                use_agbcc = true;
                use_old = true;
            }
            "--O1" => opt = "-O1",
            "--decomp" if args.len() > 1 => {
                decomp = PathBuf::from(&args[1]);
                args = &args[1..];
            }
            other => return Err(format!("unknown flag {other}")),
        }
        args = &args[1..];
    }
    let [src, dst] = args else {
        return Err(USAGE.to_string());
    };
    // Like pathlib: drop `.` components and doubled slashes.
    let src: PathBuf = Path::new(src)
        .components()
        .filter(|c| !matches!(c, std::path::Component::CurDir))
        .collect();
    let dst = PathBuf::from(dst);
    if let Some(p) = dst.parent().filter(|p| !p.as_os_str().is_empty()) {
        fs::create_dir_all(p).map_err(|e| format!("mkdir {}: {}", p.display(), e))?;
    }

    let raw_asm = if use_agbcc {
        // Absolute paths, as the Python tool passes them.
        let decomp = env::current_dir()
            .map(|c| c.join(&decomp))
            .and_then(fs::canonicalize)
            .map_err(|e| format!("{}: {}", decomp.display(), e))?;
        let root = decomp.parent().ok_or("decomp dir has no parent")?;
        let cc = root
            .join("tools/agbcc/tools/agbcc/bin")
            .join(if use_old { "old_agbcc" } else { "agbcc" });
        if !cc.exists() {
            return Err(format!("missing agbcc at {}", cc.display()));
        }
        let tmp_i = dst.with_extension("i");
        let tmp_s = dst.with_extension("raw.s");
        let mut cpp = Command::new("arm-none-eabi-cpp");
        cpp.args(["-nostdinc", "-I"])
            .arg(decomp.join("include"))
            .arg(&src)
            .arg("-o")
            .arg(&tmp_i);
        check_run(cpp)?;
        let mut compile = Command::new(&cc);
        compile
            .args([opt, "-mthumb-interwork", "-fhex-asm"])
            .arg(&tmp_i)
            .arg("-o")
            .arg(&tmp_s);
        check_run(compile)?;
        let raw = fs::read_to_string(&tmp_s).map_err(|e| format!("{}: {}", tmp_s.display(), e))?;
        let _ = fs::remove_file(&tmp_i);
        let _ = fs::remove_file(&tmp_s);
        raw
    } else {
        let res = Command::new("arm-none-eabi-gcc")
            .args([
                "-mcpu=arm7tdmi", "-mthumb", "-mthumb-interwork",
                "-O2", "-fno-ident", "-fomit-frame-pointer",
                "-S", "-o", "-",
            ])
            .arg(&src)
            .stdin(Stdio::inherit())
            .output()
            .map_err(|e| format!("arm-none-eabi-gcc: {e}"))?;
        if !res.status.success() {
            eprint!("{}", String::from_utf8_lossy(&res.stderr));
            return Err(format!("arm-none-eabi-gcc failed: {}", res.status));
        }
        String::from_utf8(res.stdout).map_err(|e| format!("arm-none-eabi-gcc output: {e}"))?
    };

    let stem: String = src
        .file_stem()
        .unwrap_or_default()
        .to_string_lossy()
        .chars()
        .map(|c| if c.is_ascii_alphanumeric() || c == '_' { c } else { '_' })
        .collect();
    let out = filter_asm(&raw_asm, &src.to_string_lossy(), &stem, use_agbcc);
    fs::write(&dst, out).map_err(|e| format!("{}: {}", dst.display(), e))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn local_labels_are_namespaced() {
        assert_eq!(rename_locals("\tb\t.L1", "x"), "\tb\t.L_x_1");
        assert_eq!(rename_locals(".L2:\t.word .L3+4", "x"), ".L_x_2:\t.word .L_x_3+4");
        assert_eq!(rename_locals("..L4 .L .Lé", "x"), "..L_x_4 .L .Lé");
    }

    #[test]
    fn filter_drops_directives_and_rodata() {
        let raw = "\t.cpu x\n@ c\n\n\t.section\t.rodata\n\t.word 1\n\t.text\n\t.align 2\nf:\n\tb .L1\n.Lfe1:\n";
        assert_eq!(
            filter_asm(raw, "src/a.c", "a", false),
            "@ Compiled from src/a.c by arm-none-eabi-gcc (DC-5 C)\n    .thumb\nf:\n\tb .L_a_1\n"
        );
        assert!(filter_asm(raw, "src/a.c", "a", true).ends_with("\tb .L_a_1\n    .syntax unified\n"));
        assert!(filter_asm(raw, "src/a.c", "a", true).contains("\t.align 2\n"));
    }
}
