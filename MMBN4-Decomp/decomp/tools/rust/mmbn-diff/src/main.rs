//! mmbn-diff CLI: compare raw GBA RAM dumps or MBD1 multi-frame snapshot streams.
//!
//! Usage:
//!   mmbn-diff raw <ewram|iwram|pram|vram|oam> <ref.bin> <dut.bin> [--ignore 0xSTART..0xEND]...
//!   mmbn-diff stream <ref.mbd1> <dut.mbd1> [--ignore 0xSTART..0xEND]... [--all]

use mmbn_diff::{diff_region, diff_streams, IgnoreRange, Region};
use std::env;
use std::fs::{self, File};
use std::io::BufReader;
use std::process::ExitCode;

fn usage() {
    eprintln!("Usage:");
    eprintln!("  mmbn-diff raw <ewram|iwram|pram|vram|oam> <ref.bin> <dut.bin> [--ignore 0xSTART..0xEND]...");
    eprintln!("  mmbn-diff stream <ref.mbd1> <dut.mbd1> [--ignore 0xSTART..0xEND]... [--all]");
}

fn main() -> ExitCode {
    let args: Vec<String> = env::args().skip(1).collect();
    if args.is_empty() {
        usage();
        return ExitCode::from(1);
    }

    let mode = args[0].as_str();
    let mut positional: Vec<String> = Vec::new();
    let mut ignores: Vec<IgnoreRange> = Vec::new();
    let mut stop_on_first = true;
    let mut max_spans = 32usize;

    let mut i = 1;
    while i < args.len() {
        match args[i].as_str() {
            "--ignore" => {
                i += 1;
                if i >= args.len() {
                    eprintln!("--ignore requires an argument");
                    return ExitCode::from(1);
                }
                match IgnoreRange::parse(&args[i]) {
                    Ok(r) => ignores.push(r),
                    Err(e) => {
                        eprintln!("{}", e);
                        return ExitCode::from(1);
                    }
                }
            }
            "--all" => stop_on_first = false,
            "--max-spans" => {
                i += 1;
                if i < args.len() {
                    max_spans = args[i].parse().unwrap_or(32);
                }
            }
            s => positional.push(s.to_string()),
        }
        i += 1;
    }

    match mode {
        "raw" => {
            if positional.len() != 3 {
                usage();
                return ExitCode::from(1);
            }
            let Some(reg) = Region::from_name(&positional[0]) else {
                eprintln!("unknown region '{}'", positional[0]);
                return ExitCode::from(1);
            };
            let ref_buf = match fs::read(&positional[1]) {
                Ok(b) => b,
                Err(e) => {
                    eprintln!("{}: {}", positional[1], e);
                    return ExitCode::from(1);
                }
            };
            let dut_buf = match fs::read(&positional[2]) {
                Ok(b) => b,
                Err(e) => {
                    eprintln!("{}: {}", positional[2], e);
                    return ExitCode::from(1);
                }
            };
            match diff_region(reg, &ref_buf, &dut_buf, &ignores, max_spans) {
                Ok((0, _)) => {
                    println!("{}: OK ({} B identical)", reg.name(), ref_buf.len());
                    ExitCode::SUCCESS
                }
                Ok((cnt, spans)) => {
                    println!(
                        "{}: DIVERGED ({} differing bytes, showing {} spans)",
                        reg.name(),
                        cnt,
                        spans.len()
                    );
                    for sp in &spans {
                        println!("  {}", sp);
                    }
                    ExitCode::from(1)
                }
                Err(e) => {
                    eprintln!("error: {}", e);
                    ExitCode::from(1)
                }
            }
        }
        "stream" => {
            if positional.len() != 2 {
                usage();
                return ExitCode::from(1);
            }
            let f1 = match File::open(&positional[0]) {
                Ok(f) => f,
                Err(e) => {
                    eprintln!("{}: {}", positional[0], e);
                    return ExitCode::from(1);
                }
            };
            let f2 = match File::open(&positional[1]) {
                Ok(f) => f,
                Err(e) => {
                    eprintln!("{}: {}", positional[1], e);
                    return ExitCode::from(1);
                }
            };
            match diff_streams(
                &mut BufReader::new(f1),
                &mut BufReader::new(f2),
                &ignores,
                max_spans,
                stop_on_first,
            ) {
                Ok(rep) => {
                    if let Some(frame) = rep.first_divergent_frame {
                        println!(
                            "DIVERGED at frame {} ({} frames checked, {} differing bytes):",
                            frame, rep.frames_compared, rep.total_diff_bytes
                        );
                        for sp in &rep.first_frame_spans {
                            println!("  {}", sp);
                        }
                        ExitCode::from(1)
                    } else {
                        println!("OK: {} frames identical", rep.frames_compared);
                        ExitCode::SUCCESS
                    }
                }
                Err(e) => {
                    eprintln!("error: {}", e);
                    ExitCode::from(1)
                }
            }
        }
        _ => {
            usage();
            ExitCode::from(1)
        }
    }
}
