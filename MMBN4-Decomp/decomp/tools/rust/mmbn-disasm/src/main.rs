mod merge;
mod thumb;

use std::collections::{BTreeSet, HashMap};
use std::env;
use std::fs;
use std::process;

fn parse_u32_hex(s: &str) -> Option<u32> {
    let t = s.trim();
    let hex = t.strip_prefix("0x").or_else(|| t.strip_prefix("0X")).unwrap_or(t);
    u32::from_str_radix(hex, 16).ok()
}

fn load_symbols(path: &str) -> HashMap<u32, String> {
    let mut map = HashMap::new();
    if let Ok(text) = fs::read_to_string(path) {
        for line in text.lines() {
            let t = line.trim();
            if t.is_empty() || t.starts_with('#') {
                continue;
            }
            let parts: Vec<&str> = t.split_whitespace().collect();
            if parts.len() >= 5 {
                if let Some(addr) = parse_u32_hex(parts[0]) {
                    map.entry(addr & !1).or_insert_with(|| parts[4].to_string());
                }
            } else if parts.len() >= 2 {
                if let Some(addr) = parse_u32_hex(parts[0]) {
                    map.entry(addr & !1).or_insert_with(|| parts[1].to_string());
                } else if let Some(addr) = parse_u32_hex(parts[1]) {
                    map.entry(addr & !1).or_insert_with(|| parts[0].to_string());
                }
            }
        }
    }
    map
}

fn cmd_disasm(args: &[String]) -> i32 {
    if args.len() < 3 {
        eprintln!(
            "usage: mmbn-disasm disasm <rom> <start_hex> <end_hex> [--symbols <names.txt>]"
        );
        return 2;
    }
    let rom_path = &args[0];
    let start = match parse_u32_hex(&args[1]) {
        Some(v) => v,
        None => {
            eprintln!("invalid start address: {}", args[1]);
            return 2;
        }
    };
    let end = match parse_u32_hex(&args[2]) {
        Some(v) => v,
        None => {
            eprintln!("invalid end address: {}", args[2]);
            return 2;
        }
    };
    let mut syms = HashMap::new();
    let mut i = 3;
    while i < args.len() {
        if args[i] == "--symbols" && i + 1 < args.len() {
            syms = load_symbols(&args[i + 1]);
            i += 1;
        }
        i += 1;
    }

    let rom = match fs::read(rom_path) {
        Ok(d) => d,
        Err(e) => {
            eprintln!("error reading {rom_path}: {e}");
            return 1;
        }
    };
    let off_start = start.saturating_sub(0x0800_0000) as usize;
    let off_end = end.saturating_sub(0x0800_0000).min(rom.len() as u32) as usize;
    if off_start >= off_end || off_end > rom.len() {
        eprintln!("range 0x{start:08X}..0x{end:08X} out of ROM bounds");
        return 1;
    }

    let mut insns = Vec::new();
    let mut local_targets: BTreeSet<u32> = BTreeSet::new();
    let mut pc = start;
    while pc < end {
        let off = (pc - 0x0800_0000) as usize;
        let dec = thumb::decode_thumb(pc, &rom[off..off_end]);
        if let Some(t) = dec.branch_target {
            if t >= start && t < end {
                local_targets.insert(t);
            }
        }
        pc += dec.size.max(2);
        insns.push(dec);
    }

    println!("    .thumb");
    for insn in &insns {
        if let Some(name) = syms.get(&insn.addr) {
            println!("{name}:");
        } else if local_targets.contains(&insn.addr) {
            println!("_{:08X}:", insn.addr);
        }
        let mut line = insn.text.clone();
        if let Some(t) = insn.branch_target {
            if let Some(name) = syms.get(&t) {
                line = line.replace(&format!("0x{t:08X}"), name);
            } else if local_targets.contains(&t) {
                line = line.replace(&format!("0x{t:08X}"), &format!("_{t:08X}"));
            }
        }
        println!("    {line}");
    }
    0
}

fn cmd_merge(args: &[String]) -> i32 {
    if args.len() < 2 {
        eprintln!("usage: mmbn-disasm merge <rs.s> <bm.s> [--delta <hex>] [--out <shared.s>] [--dry-run]");
        return 2;
    }
    let rs_path = &args[0];
    let bm_path = &args[1];
    let mut delta = 0i64;
    let mut out_path: Option<String> = None;
    let mut dry_run = false;
    let mut i = 2;
    while i < args.len() {
        match args[i].as_str() {
            "--delta" => {
                i += 1;
                if i < args.len() {
                    let s = args[i].trim();
                    delta = if let Some(h) = s.strip_prefix("0x").or_else(|| s.strip_prefix("0X")) {
                        i64::from_str_radix(h, 16).unwrap_or(0)
                    } else {
                        s.parse().unwrap_or(0)
                    };
                }
            }
            "--out" => {
                i += 1;
                if i < args.len() {
                    out_path = Some(args[i].clone());
                }
            }
            "--dry-run" => dry_run = true,
            _ => {}
        }
        i += 1;
    }

    let rs_text = match fs::read_to_string(rs_path) {
        Ok(s) => s,
        Err(e) => {
            eprintln!("error reading {rs_path}: {e}");
            return 1;
        }
    };
    let bm_text = match fs::read_to_string(bm_path) {
        Ok(s) => s,
        Err(e) => {
            eprintln!("error reading {bm_path}: {e}");
            return 1;
        }
    };

    let map = merge::ShiftMap::default();
    let bm_norm: Vec<String> = bm_text
        .lines()
        .map(|l| map.normalize_line(l, delta))
        .collect();
    let rs_lines: Vec<&str> = rs_text.lines().collect();
    let bm_refs: Vec<&str> = bm_norm.iter().map(|s| s.as_str()).collect();
    let (merged, stats) = merge::merge_views(&rs_lines, &bm_refs);

    if dry_run {
        println!(
            "merge dry-run: {} shared, {} RS-only, {} BM-only ({} diff blocks)",
            stats.shared_lines, stats.rs_only_lines, stats.bm_only_lines, stats.diff_blocks
        );
    } else if let Some(p) = out_path {
        if let Err(e) = fs::write(&p, merged) {
            eprintln!("error writing {p}: {e}");
            return 1;
        }
        println!(
            "wrote {p}: {} shared, {} RS-only, {} BM-only ({} diff blocks)",
            stats.shared_lines, stats.rs_only_lines, stats.bm_only_lines, stats.diff_blocks
        );
    } else {
        print!("{merged}");
    }
    0
}

fn main() {
    let args: Vec<String> = env::args().collect();
    if args.len() < 2 {
        eprintln!(
            "usage: mmbn-disasm <disasm|merge> [options]\n\
             \n\
             Subcommands:\n\
               disasm <rom> <start_hex> <end_hex> [--symbols <names.txt>]\n\
               merge  <rs.s> <bm.s> [--delta <hex>] [--out <shared.s>] [--dry-run]"
        );
        process::exit(2);
    }
    let code = match args[1].as_str() {
        "disasm" => cmd_disasm(&args[2..]),
        "merge" => cmd_merge(&args[2..]),
        other => {
            eprintln!("unknown subcommand: {other}");
            2
        }
    };
    process::exit(code);
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_thumb_core_formats() {
        // push {r4, r5, lr} = 0xB530
        let d = thumb::decode_thumb(0x0800_1000, &0xB530u16.to_le_bytes());
        assert_eq!(d.text, "push {r4, r5, lr}");
        assert!(!d.is_uncond_end);

        // pop {r4, r5, pc} = 0xBD30
        let d = thumb::decode_thumb(0x0800_1002, &0xBD30u16.to_le_bytes());
        assert_eq!(d.text, "pop {r4, r5, pc}");
        assert!(d.is_uncond_end);

        // bx lr = 0x4770
        let d = thumb::decode_thumb(0x0800_1004, &0x4770u16.to_le_bytes());
        assert_eq!(d.text, "bx lr");
        assert!(d.is_uncond_end);

        // mov r0, #0x2a = 0x202A
        let d = thumb::decode_thumb(0x0800_1006, &0x202Au16.to_le_bytes());
        assert_eq!(d.text, "mov r0, #0x2a");

        // swi #0xb = 0xDF0B
        let d = thumb::decode_thumb(0x0800_1008, &0xDF0Bu16.to_le_bytes());
        assert_eq!(d.text, "swi #0xb");

        // ldr r1, [pc, #0x10] = 0x4904 at 0x0800100A -> ((0x0800100E & !3) + 0x10) = 0x0800101C
        let d = thumb::decode_thumb(0x0800_100A, &0x4904u16.to_le_bytes());
        assert_eq!(d.literal_target, Some(0x0800_101C));
    }

    #[test]
    fn test_thumb_bl_32bit() {
        // bl +0x100 from 0x08001000 -> target = 0x08001104
        // off = 0x100 -> hi = 0, lo = 0x80 -> 0xF000, 0xF880
        let bytes = [0x00, 0xF0, 0x80, 0xF8];
        let d = thumb::decode_thumb(0x0800_1000, &bytes);
        assert_eq!(d.size, 4);
        assert!(d.is_call);
        assert_eq!(d.branch_target, Some(0x0800_1104));
        assert_eq!(d.text, "bl 0x08001104");
    }

    #[test]
    fn test_merge_views() {
        let rs = vec!["sub_08001000:", "    mov r0, #0x1", "    bx lr"];
        let bm = vec!["sub_08001000:", "    mov r0, #0x2", "    bx lr"];
        let (out, stats) = merge::merge_views(&rs, &bm);
        assert_eq!(stats.shared_lines, 2);
        assert_eq!(stats.diff_blocks, 1);
        assert!(out.contains(".if VERSION_BM\n    mov r0, #0x2\n.else\n    mov r0, #0x1\n.endif\n"));
    }

    #[test]
    fn test_shift_normalize() {
        let map = merge::ShiftMap {
            code_spans: vec![merge::Span {
                bm_start: 0x0800_2010,
                bm_end: 0x0800_3010,
                delta: 0x10,
                rs_end: 0x0800_3000,
            }],
            data_by_bm: vec![],
        };
        assert_eq!(
            map.normalize_line("    bl sub_08002110", 0x10),
            "    bl sub_08002100"
        );
        assert_eq!(
            map.normalize_line("    incrom 0x2050, 0x10", 0x10),
            "    incrom 0x2040, 0x10"
        );
    }
}
