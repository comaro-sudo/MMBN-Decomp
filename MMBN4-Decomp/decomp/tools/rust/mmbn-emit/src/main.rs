mod common;
mod csc;
mod gaps;
mod misc;
mod ms;
mod npc;
mod specs;

use std::collections::HashMap;
use std::env;
use std::fs;
use std::process;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
enum FieldKind {
    U8,
    S8,
    U16,
    S16,
    U32,
    S32,
    Ptr,
}

impl FieldKind {
    fn parse(s: &str) -> Option<Self> {
        match s.trim() {
            "u8" => Some(Self::U8),
            "s8" | "i8" => Some(Self::S8),
            "u16" => Some(Self::U16),
            "s16" | "i16" => Some(Self::S16),
            "u32" => Some(Self::U32),
            "s32" | "i32" => Some(Self::S32),
            "ptr" => Some(Self::Ptr),
            _ => None,
        }
    }

    fn size(self) -> usize {
        match self {
            Self::U8 | Self::S8 => 1,
            Self::U16 | Self::S16 => 2,
            Self::U32 | Self::S32 | Self::Ptr => 4,
        }
    }

    fn directive(self) -> &'static str {
        match self {
            Self::U8 | Self::S8 => ".byte",
            Self::U16 | Self::S16 => ".hword",
            Self::U32 | Self::S32 | Self::Ptr => ".word",
        }
    }
}

#[derive(Debug, Default)]
struct TableSpec {
    label: String,
    addr: u32,
    count: Option<usize>,
    sentinel: Option<u32>,
    fields: Vec<FieldKind>,
    macro_name: Option<String>,
}

fn parse_u32_hex_or_dec(s: &str) -> Option<u32> {
    let t = s.trim().trim_matches('"').replace('_', "");
    if let Some(h) = t.strip_prefix("0x").or_else(|| t.strip_prefix("0X")) {
        u32::from_str_radix(h, 16).ok()
    } else {
        t.parse().ok()
    }
}

fn parse_schema(text: &str) -> Result<Vec<TableSpec>, String> {
    let mut out = Vec::new();
    let mut cur: Option<TableSpec> = None;
    for raw in text.lines() {
        let line = raw.split('#').next().unwrap_or("").trim();
        if line.is_empty() {
            continue;
        }
        if line == "[[table]]" {
            if let Some(t) = cur.take() {
                out.push(t);
            }
            cur = Some(TableSpec::default());
            continue;
        }
        if let Some(ref mut t) = cur {
            if let Some((k, v)) = line.split_once('=') {
                let k = k.trim();
                let v = v.trim();
                match k {
                    "label" => t.label = v.trim_matches('"').to_string(),
                    "addr" => {
                        t.addr = parse_u32_hex_or_dec(v)
                            .ok_or_else(|| format!("invalid addr: {v}"))?;
                    }
                    "count" => {
                        t.count = Some(
                            parse_u32_hex_or_dec(v)
                                .ok_or_else(|| format!("invalid count: {v}"))?
                                as usize,
                        );
                    }
                    "sentinel" => {
                        t.sentinel = Some(
                            parse_u32_hex_or_dec(v)
                                .ok_or_else(|| format!("invalid sentinel: {v}"))?,
                        );
                    }
                    "macro" => t.macro_name = Some(v.trim_matches('"').to_string()),
                    "fields" => {
                        let inner = v.trim_matches('"').trim_matches('[').trim_matches(']');
                        for tok in inner.split(',') {
                            let tok = tok.trim().trim_matches('"');
                            if !tok.is_empty() {
                                let fk = FieldKind::parse(tok)
                                    .ok_or_else(|| format!("unknown field kind: {tok}"))?;
                                t.fields.push(fk);
                            }
                        }
                    }
                    _ => {}
                }
            }
        }
    }
    if let Some(t) = cur {
        out.push(t);
    }
    Ok(out)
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
                if let Some(addr) = u32::from_str_radix(parts[0].trim_start_matches("0x"), 16).ok() {
                    map.entry(addr & !1).or_insert_with(|| parts[4].to_string());
                }
            } else if parts.len() >= 2 {
                if let Some(addr) = u32::from_str_radix(parts[0].trim_start_matches("0x"), 16).ok() {
                    map.entry(addr & !1).or_insert_with(|| parts[1].to_string());
                }
            }
        }
    }
    map
}

fn format_field(kind: FieldKind, data: &[u8], syms: &HashMap<u32, String>) -> (String, u32) {
    match kind {
        FieldKind::U8 => (format!("0x{:02X}", data[0]), data[0] as u32),
        FieldKind::S8 => {
            let v = data[0] as i8;
            (format!("{v}"), data[0] as u32)
        }
        FieldKind::U16 => {
            let v = u16::from_le_bytes([data[0], data[1]]);
            (format!("0x{v:04X}"), v as u32)
        }
        FieldKind::S16 => {
            let v = i16::from_le_bytes([data[0], data[1]]);
            (format!("{v}"), v as u16 as u32)
        }
        FieldKind::U32 => {
            let v = u32::from_le_bytes([data[0], data[1], data[2], data[3]]);
            (format!("0x{v:08X}"), v)
        }
        FieldKind::S32 => {
            let v = i32::from_le_bytes([data[0], data[1], data[2], data[3]]);
            (format!("{v}"), v as u32)
        }
        FieldKind::Ptr => {
            let v = u32::from_le_bytes([data[0], data[1], data[2], data[3]]);
            if v == 0 {
                return ("0".to_string(), 0);
            }
            let thumb = (v & 1) != 0;
            let base = v & !1;
            if let Some(name) = syms.get(&base) {
                let s = if thumb { format!("{name} + 1") } else { name.clone() };
                (s, v)
            } else {
                (format!("0x{v:08X}"), v)
            }
        }
    }
}

fn emit_table(rom: &[u8], spec: &TableSpec, syms: &HashMap<u32, String>) -> Result<String, String> {
    if spec.fields.is_empty() {
        return Err("table has no fields".to_string());
    }
    let row_size: usize = spec.fields.iter().map(|f| f.size()).sum();
    let start_off = if spec.addr >= 0x0800_0000 {
        (spec.addr - 0x0800_0000) as usize
    } else {
        spec.addr as usize
    };
    let label = if spec.label.is_empty() {
        format!("dat_{:08X}", spec.addr)
    } else {
        spec.label.clone()
    };

    let mut out = String::new();
    out.push_str(&format!("{label}:\n"));

    let max_rows = spec.count.unwrap_or(10_000);
    let mut pos = start_off;
    for _ in 0..max_rows {
        if pos + row_size > rom.len() {
            break;
        }
        // Check sentinel on the first field if sentinel-terminated.
        if let Some(sent) = spec.sentinel {
            let (_, first_raw) = format_field(spec.fields[0], &rom[pos..], syms);
            if first_raw == sent {
                out.push_str(&format!(
                    "    {} 0x{:X} @ sentinel\n",
                    spec.fields[0].directive(),
                    sent
                ));
                break;
            }
        }
        let mut vals = Vec::with_capacity(spec.fields.len());
        let mut off = pos;
        for &fk in &spec.fields {
            let (s, _) = format_field(fk, &rom[off..off + fk.size()], syms);
            vals.push((fk, s));
            off += fk.size();
        }
        if let Some(ref m) = spec.macro_name {
            let joined: Vec<&str> = vals.iter().map(|(_, s)| s.as_str()).collect();
            out.push_str(&format!("    {m} {}\n", joined.join(", ")));
        } else {
            // Group homogeneous consecutive fields onto one directive line.
            let mut idx = 0usize;
            while idx < vals.len() {
                let dir = vals[idx].0.directive();
                let mut group = vec![vals[idx].1.as_str()];
                idx += 1;
                while idx < vals.len() && vals[idx].0.directive() == dir {
                    group.push(vals[idx].1.as_str());
                    idx += 1;
                }
                out.push_str(&format!("    {dir} {}\n", group.join(", ")));
            }
        }
        pos += row_size;
    }
    Ok(out)
}

const GENERIC: &[&str] = &[
    "coverage",
    "emit_spawn_lists",
    "emit_cutscenes",
    "emit_map_scripts",
    "emit_cutscene_scripts",
    "emit_ptr_tables",
    "emit_npc_scripts",
    "emit_desc_tables",
    "emit_versioned_npcs",
    "emit_script_gaps",
    "emit_assets",
];

/// `mmbn-emit <tool> [--decomp DIR] [rs|bm]`: ports of coverage.py and the generic
/// emitters tools/regen.sh loops over. Run from decomp/ (or pass --decomp).
fn generic_main(tool: &str, rest: &[String]) {
    let mut decomp = std::path::PathBuf::from(".");
    let mut version = String::from("rs");
    let mut i = 0;
    while i < rest.len() {
        if rest[i] == "--decomp" && i + 1 < rest.len() {
            decomp = std::path::PathBuf::from(&rest[i + 1]);
            i += 1;
        } else {
            version = rest[i].clone();
        }
        i += 1;
    }
    let ctx = common::Ctx::new(&decomp, tool != "coverage");
    match tool {
        "coverage" => misc::run_coverage(&ctx, &version),
        "emit_spawn_lists" => misc::run_spawn_lists(&ctx),
        "emit_cutscenes" => misc::run_cutscenes(&ctx),
        "emit_map_scripts" => ms::run(&ctx),
        "emit_cutscene_scripts" => csc::run(&ctx),
        "emit_ptr_tables" => misc::run_ptr_tables(&ctx),
        "emit_npc_scripts" => npc::run(&ctx),
        "emit_desc_tables" => misc::run_desc_tables(&ctx),
        "emit_versioned_npcs" => npc::run_versioned(&ctx),
        "emit_script_gaps" => gaps::run(&ctx),
        "emit_assets" => misc::run_emit_assets(&ctx),
        _ => unreachable!(),
    }
}

fn main() {
    let args: Vec<String> = env::args().collect();
    if args.len() >= 2 && GENERIC.contains(&args[1].as_str()) {
        generic_main(&args[1], &args[2..]);
        return;
    }
    schema_main(args);
}

fn schema_main(args: Vec<String>) {
    if args.len() < 3 {
        eprintln!(
            "usage: mmbn-emit <rom.gba> <schema.toml> [--symbols <names.txt>] [--out <file.s>]
       mmbn-emit <coverage|emit_spawn_lists|emit_cutscenes|emit_map_scripts|emit_cutscene_scripts|emit_ptr_tables|emit_npc_scripts|emit_desc_tables|emit_versioned_npcs|emit_script_gaps> [--decomp DIR] [rs|bm]"
        );
        process::exit(2);
    }
    let rom = fs::read(&args[1]).unwrap_or_else(|e| {
        eprintln!("error reading {}: {e}", args[1]);
        process::exit(1);
    });
    let schema_text = fs::read_to_string(&args[2]).unwrap_or_else(|e| {
        eprintln!("error reading {}: {e}", args[2]);
        process::exit(1);
    });
    let mut syms = HashMap::new();
    let mut out_path: Option<String> = None;
    let mut i = 3;
    while i < args.len() {
        match args[i].as_str() {
            "--symbols" => {
                i += 1;
                if i < args.len() {
                    syms = load_symbols(&args[i]);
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

    let specs = parse_schema(&schema_text).unwrap_or_else(|e| {
        eprintln!("schema error: {e}");
        process::exit(1);
    });
    let mut rendered = String::new();
    for spec in &specs {
        let block = emit_table(&rom, spec, &syms).unwrap_or_else(|e| {
            eprintln!("emit error for {}: {e}", spec.label);
            process::exit(1);
        });
        rendered.push_str(&block);
        rendered.push('\n');
    }

    if let Some(p) = out_path {
        fs::write(&p, rendered).unwrap();
        println!("emitted {} table(s) -> {p}", specs.len());
    } else {
        print!("{rendered}");
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_emit_macro_and_ptr_symbol() {
        let mut rom = vec![0u8; 64];
        // Row 0: u8=0x05, u8=0x0A, u16=0x0100, ptr=0x08001AF9 (Thumb SeedRNG + 1)
        rom[0] = 0x05;
        rom[1] = 0x0A;
        rom[2..4].copy_from_slice(&0x0100u16.to_le_bytes());
        rom[4..8].copy_from_slice(&0x0800_1AF9u32.to_le_bytes());

        let schema = r#"
[[table]]
label = "gTestRows"
addr = 0x08000000
count = 1
fields = "u8,u8,u16,ptr"
macro = "test_row"
"#;
        let specs = parse_schema(schema).unwrap();
        let mut syms = HashMap::new();
        syms.insert(0x0800_1AF8, "SeedRNG".to_string());
        let out = emit_table(&rom, &specs[0], &syms).unwrap();
        assert_eq!(out, "gTestRows:\n    test_row 0x05, 0x0A, 0x0100, SeedRNG + 1\n");
    }

    #[test]
    fn test_emit_sentinel_table() {
        let rom = vec![0x11, 0x22, 0xFF, 0x00];
        let schema = r#"
[[table]]
label = "gByteList"
addr = 0x08000000
sentinel = 0xFF
fields = "u8"
"#;
        let specs = parse_schema(schema).unwrap();
        let out = emit_table(&rom, &specs[0], &HashMap::new()).unwrap();
        assert!(out.contains("    .byte 0x11\n    .byte 0x22\n    .byte 0xFF @ sentinel\n"));
    }
}
