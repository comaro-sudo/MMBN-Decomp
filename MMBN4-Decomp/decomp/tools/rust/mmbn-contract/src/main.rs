//! mmbn-contract: fast Thumb register & CPSR flag contract analyzer (Phase C-0 / R2).
//!
//! Parity port of `decomp/tools/contract.py`.
//! Usage:
//!   mmbn-contract [--decomp <MMBN4-Decomp/decomp>] <symbol_or_hex_addr>...

use std::collections::{BTreeSet, HashMap};
use std::env;
use std::fs;
use std::path::{Path, PathBuf};
use std::process::ExitCode;

fn is_hex8(s: &str) -> bool {
    s.len() == 8 && s.bytes().all(|b| b.is_ascii_hexdigit())
}

fn load_names(path: &Path) -> (HashMap<String, String>, HashMap<String, String>) {
    let mut name_to_addr = HashMap::new();
    let mut addr_to_name = HashMap::new();
    let Ok(text) = fs::read_to_string(path) else {
        return (name_to_addr, addr_to_name);
    };
    for line in text.lines() {
        let trimmed = line.trim();
        if trimmed.is_empty() || trimmed.starts_with('#') {
            continue;
        }
        let parts: Vec<&str> = trimmed.split_whitespace().collect();
        if parts.len() >= 5 && is_hex8(parts[0]) {
            let addr = parts[0].to_ascii_uppercase();
            let sym = parts[4].to_string();
            name_to_addr.insert(sym.clone(), addr.clone());
            addr_to_name.entry(addr).or_insert(sym);
        }
    }
    (name_to_addr, addr_to_name)
}

fn extract_regs(s: &str) -> Vec<&str> {
    let mut out = Vec::new();
    for tok in s.split(|c: char| !c.is_ascii_alphanumeric()) {
        match tok {
            "r0" | "r1" | "r2" | "r3" | "r4" | "r5" | "r6" | "r7" | "r10" | "sl" | "lr" | "pc" => {
                out.push(tok);
            }
            _ => {}
        }
    }
    out
}

fn is_low_reg(r: &str) -> bool {
    matches!(r, "r0" | "r1" | "r2" | "r3" | "r4" | "r5" | "r6" | "r7")
}

fn is_cond_branch(mnem: &str) -> bool {
    matches!(
        mnem,
        "beq" | "bne" | "bcs" | "bhs" | "bcc" | "blo" | "bmi" | "bpl" | "bvs" | "bvc" | "bhi"
            | "bls" | "bge" | "blt" | "bgt" | "ble"
    )
}

fn clobbers_flags(mnem: &str) -> bool {
    matches!(
        mnem,
        "cmp" | "cmn" | "tst" | "adds" | "subs" | "ands" | "orrs" | "eors" | "bics" | "lsls"
            | "lsrs" | "asrs" | "rors" | "mvns" | "rsbs" | "muls" | "movs"
    )
}

struct AsmFile {
    name: String,
    lines: Vec<String>,
}

fn load_asm_files(asm_dir: &Path) -> Vec<AsmFile> {
    let mut paths: Vec<PathBuf> = fs::read_dir(asm_dir)
        .into_iter()
        .flatten()
        .filter_map(|e| e.ok().map(|e| e.path()))
        .filter(|p| p.extension().and_then(|s| s.to_str()) == Some("s"))
        .collect();
    paths.sort();

    paths
        .into_iter()
        .filter_map(|p| {
            let text = fs::read_to_string(&p).ok()?;
            let name = p.file_name()?.to_string_lossy().to_string();
            let lines = text.lines().map(|l| l.to_string()).collect();
            Some(AsmFile { name, lines })
        })
        .collect()
}

fn find_body<'a>(files: &'a [AsmFile], label: &str) -> Option<(&'a str, Vec<&'a str>)> {
    let prefix = format!("{}:", label);
    for f in files {
        for (i, line) in f.lines.iter().enumerate() {
            if line.starts_with(&prefix) {
                let mut body = vec![line.as_str()];
                let end = (i + 250).min(f.lines.len());
                for nxt in &f.lines[i + 1..end] {
                    if nxt.starts_with("    .global ") || nxt.starts_with(".global ") {
                        break;
                    }
                    body.push(nxt.as_str());
                }
                return Some((&f.name, body));
            }
        }
    }
    None
}

fn analyze_body(body: &[&str]) -> (Vec<String>, Vec<String>, bool, Vec<String>) {
    let mut pushed = BTreeSet::new();
    let mut written = BTreeSet::new();
    let mut inputs: Vec<String> = Vec::new();
    let mut uses_sl = false;
    let mut callees: Vec<String> = Vec::new();

    for raw in body.iter().skip(1) {
        let code = raw.split('@').next().unwrap_or("").trim();
        if code.is_empty() || code.starts_with('.') || code.ends_with(':') {
            continue;
        }
        let mut split = code.splitn(2, char::is_whitespace);
        let mnem = split.next().unwrap_or("").to_ascii_lowercase();
        let ops = split.next().unwrap_or("").trim();

        if mnem == "push" {
            for r in extract_regs(ops) {
                pushed.insert(r.to_string());
            }
            continue;
        }
        if mnem == "pop" {
            continue;
        }
        if mnem == "bl" {
            if let Some(target) = ops.split_whitespace().next() {
                if !callees.iter().any(|c| c == target) {
                    callees.push(target.to_string());
                }
            }
            for r in ["r0", "r1", "r2", "r3"] {
                written.insert(r.to_string());
            }
            continue;
        }

        let all_regs = extract_regs(ops);
        if all_regs.iter().any(|&r| r == "sl" || r == "r10") {
            uses_sl = true;
        }

        let op_list: Vec<&str> = if ops.is_empty() {
            Vec::new()
        } else {
            ops.split(',').map(|o| o.trim()).collect()
        };

        let mut reads: Vec<&str> = Vec::new();
        let mut writes: Vec<&str> = Vec::new();

        if mnem.starts_with("str") || matches!(mnem.as_str(), "cmp" | "cmn" | "tst" | "bx" | "stm" | "stmia") {
            reads = all_regs;
        } else if matches!(mnem.as_str(), "ldm" | "ldmia") {
            if let Some(first) = op_list.first() {
                reads = extract_regs(first);
                let rest = op_list[1..].join(",");
                for r in extract_regs(&rest) {
                    if is_low_reg(r) {
                        written.insert(r.to_string());
                    }
                }
            }
        } else if op_list.len() >= 2 {
            let dst_regs = extract_regs(op_list[0]);
            let rest = op_list[1..].join(",");
            let src_regs_owned: Vec<String> = extract_regs(&rest).into_iter().map(|s| s.to_string()).collect();
            writes = dst_regs.clone();
            if matches!(mnem.as_str(), "mov" | "movs" | "ldr" | "ldrb" | "ldrh" | "ldrsb" | "ldrsh" | "mvns")
                || op_list.len() == 3
            {
                for r in &src_regs_owned {
                    if is_low_reg(r) && !written.contains(r) && !inputs.contains(r) {
                        inputs.push(r.clone());
                    }
                }
            } else {
                for r in dst_regs {
                    if is_low_reg(r) && !written.contains(r) && !inputs.iter().any(|x| x == r) {
                        inputs.push(r.to_string());
                    }
                }
                for r in &src_regs_owned {
                    if is_low_reg(r) && !written.contains(r) && !inputs.contains(r) {
                        inputs.push(r.clone());
                    }
                }
            }
        }

        for r in reads {
            if is_low_reg(r) && !written.contains(r) && !inputs.iter().any(|x| x == r) {
                inputs.push(r.to_string());
            }
        }
        for r in writes {
            if is_low_reg(r) {
                written.insert(r.to_string());
            }
        }
    }

    (inputs, pushed.into_iter().collect(), uses_sl, callees)
}

fn find_flag_callers(files: &[AsmFile], label: &str) -> (usize, Vec<String>) {
    let needle = format!("bl {}", label);
    let mut total = 0usize;
    let mut flag_callers = Vec::new();

    for f in files {
        for (i, line) in f.lines.iter().enumerate() {
            let code = line.split('@').next().unwrap_or("").trim();
            if code != needle {
                continue;
            }
            total += 1;
            let end = (i + 5).min(f.lines.len());
            for (offset, nxt_raw) in f.lines[i + 1..end].iter().enumerate() {
                let nxt = nxt_raw.split('@').next().unwrap_or("").trim();
                if nxt.is_empty() || nxt.starts_with('.') || nxt.ends_with(':') {
                    continue;
                }
                let mnem = nxt.split_whitespace().next().unwrap_or("").to_ascii_lowercase();
                if clobbers_flags(&mnem) || mnem == "bl" {
                    break;
                }
                if is_cond_branch(&mnem) {
                    flag_callers.push(format!("{}:{}: {}", f.name, i + 1 + offset + 1, nxt));
                    break;
                }
            }
        }
    }
    (total, flag_callers)
}

fn find_decomp_dir() -> PathBuf {
    let cwd = env::current_dir().unwrap_or_else(|_| PathBuf::from("."));
    if cwd.join("asm").exists() && cwd.join("symbols").exists() {
        return cwd;
    }
    if cwd.join("decomp").join("asm").exists() {
        return cwd.join("decomp");
    }
    if cwd.join("MMBN4-Decomp").join("decomp").join("asm").exists() {
        return cwd.join("MMBN4-Decomp").join("decomp");
    }
    cwd
}

fn main() -> ExitCode {
    let args: Vec<String> = env::args().skip(1).collect();
    let mut decomp_dir = find_decomp_dir();
    let mut targets: Vec<String> = Vec::new();

    let mut i = 0;
    while i < args.len() {
        if args[i] == "--decomp" {
            i += 1;
            if i < args.len() {
                decomp_dir = PathBuf::from(&args[i]);
            }
        } else {
            targets.push(args[i].clone());
        }
        i += 1;
    }

    if targets.is_empty() {
        eprintln!("Usage: mmbn-contract [--decomp <MMBN4-Decomp/decomp>] <symbol_or_hex_addr>...");
        return ExitCode::from(1);
    }

    let (name_to_addr, addr_to_name) = load_names(&decomp_dir.join("symbols").join("names.txt"));
    let asm_files = load_asm_files(&decomp_dir.join("asm"));

    for arg in &targets {
        let stripped = arg.strip_prefix("0x").or_else(|| arg.strip_prefix("0X")).unwrap_or(arg);
        let (sym, addr) = if is_hex8(stripped) {
            let a = stripped.to_ascii_uppercase();
            let s = addr_to_name.get(&a).cloned().unwrap_or_else(|| format!("sub_{}", a));
            (s, a)
        } else {
            let a = name_to_addr.get(arg).cloned().unwrap_or_default();
            (arg.clone(), a)
        };
        let label = if addr.is_empty() {
            sym.clone()
        } else {
            format!("sub_{}", addr)
        };

        let Some((fname, body)) = find_body(&asm_files, &label) else {
            println!("== {} ({}): NOT FOUND in asm/*.s ==", sym, label);
            continue;
        };
        let (inputs, pushed, uses_sl, callees) = analyze_body(&body);
        let (total, flag_callers) = find_flag_callers(&asm_files, &label);

        println!("== {} (0x{}, {}) ==", sym, if addr.is_empty() { "????????" } else { &addr }, fname);
        let in_str = if inputs.is_empty() { "none".to_string() } else { inputs.join(", ") };
        println!("  inputs (approx): {}{}", in_str, if uses_sl { " + sl (Toolkit)" } else { "" });
        println!("  preserved (push): {}", if pushed.is_empty() { "leaf (none)".to_string() } else { pushed.join(", ") });
        println!("  callees: {}", if callees.is_empty() { "none (leaf)".to_string() } else { callees.join(", ") });
        println!("  callers: {} total, {} branch on CPSR flags", total, flag_callers.len());
        for fc in flag_callers.iter().take(5) {
            println!("    flag-branch: {}", fc);
        }
    }
    ExitCode::SUCCESS
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn analyzes_simple_thumb_leaf() {
        let body = [
            "sub_080017F8:",
            "    subs r0, r0, r2",
            "    subs r1, r1, r3",
            "    adds r2, r4, #0",
            "    mov pc, lr",
        ];
        let (inputs, pushed, uses_sl, callees) = analyze_body(&body);
        assert_eq!(inputs, vec!["r0", "r2", "r1", "r3", "r4"]);
        assert!(pushed.is_empty());
        assert!(!uses_sl);
        assert!(callees.is_empty());
    }
}
