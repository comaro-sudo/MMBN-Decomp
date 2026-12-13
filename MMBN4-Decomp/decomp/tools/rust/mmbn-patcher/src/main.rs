use std::env;
use std::fs;
use std::process;
use mmbn_patcher::{apply_bps, create_bps, crc32, inspect_bps};

fn main() {
    let args: Vec<String> = env::args().collect();
    if args.len() < 2 {
        eprintln!(
            "usage: mmbn-patcher <create|apply|verify|info> [options]\n\
             \n\
             Subcommands:\n\
               create <source> <target> <out.bps> [--metadata <str>]\n\
               apply  <source> <patch.bps> <out>\n\
               verify <source> <patch.bps> [expected_target]\n\
               info   <patch.bps>"
        );
        process::exit(2);
    }

    match args[1].as_str() {
        "create" => {
            if args.len() < 5 {
                eprintln!("usage: mmbn-patcher create <source> <target> <out.bps> [--metadata <str>]");
                process::exit(2);
            }
            let src = fs::read(&args[2]).unwrap_or_else(|e| {
                eprintln!("error reading {}: {e}", args[2]);
                process::exit(1);
            });
            let tgt = fs::read(&args[3]).unwrap_or_else(|e| {
                eprintln!("error reading {}: {e}", args[3]);
                process::exit(1);
            });
            let meta = if args.len() >= 7 && args[5] == "--metadata" {
                args[6].as_str()
            } else {
                ""
            };
            let patch = create_bps(&src, &tgt, meta);
            fs::write(&args[4], &patch).unwrap_or_else(|e| {
                eprintln!("error writing {}: {e}", args[4]);
                process::exit(1);
            });
            println!(
                "created {} ({} bytes; src CRC 0x{:08X}, tgt CRC 0x{:08X})",
                args[4],
                patch.len(),
                crc32(&src),
                crc32(&tgt)
            );
        }
        "apply" => {
            if args.len() < 5 {
                eprintln!("usage: mmbn-patcher apply <source> <patch.bps> <out>");
                process::exit(2);
            }
            let src = fs::read(&args[2]).unwrap_or_else(|e| {
                eprintln!("error reading {}: {e}", args[2]);
                process::exit(1);
            });
            let pat = fs::read(&args[3]).unwrap_or_else(|e| {
                eprintln!("error reading {}: {e}", args[3]);
                process::exit(1);
            });
            match apply_bps(&src, &pat) {
                Ok(out) => {
                    fs::write(&args[4], &out).unwrap_or_else(|e| {
                        eprintln!("error writing {}: {e}", args[4]);
                        process::exit(1);
                    });
                    println!("applied OK -> {} ({} bytes, CRC 0x{:08X})", args[4], out.len(), crc32(&out));
                }
                Err(e) => {
                    eprintln!("apply failed: {e}");
                    process::exit(1);
                }
            }
        }
        "verify" => {
            if args.len() < 4 {
                eprintln!("usage: mmbn-patcher verify <source> <patch.bps> [expected_target]");
                process::exit(2);
            }
            let src = fs::read(&args[2]).unwrap_or_else(|e| {
                eprintln!("error reading {}: {e}", args[2]);
                process::exit(1);
            });
            let pat = fs::read(&args[3]).unwrap_or_else(|e| {
                eprintln!("error reading {}: {e}", args[3]);
                process::exit(1);
            });
            match apply_bps(&src, &pat) {
                Ok(out) => {
                    if args.len() >= 5 {
                        let exp = fs::read(&args[4]).unwrap_or_else(|e| {
                            eprintln!("error reading {}: {e}", args[4]);
                            process::exit(1);
                        });
                        if out != exp {
                            eprintln!("verify FAILED: output differs from {}", args[4]);
                            process::exit(1);
                        }
                    }
                    println!("verify OK ({} bytes, CRC 0x{:08X})", out.len(), crc32(&out));
                }
                Err(e) => {
                    eprintln!("verify FAILED: {e}");
                    process::exit(1);
                }
            }
        }
        "info" => {
            if args.len() < 3 {
                eprintln!("usage: mmbn-patcher info <patch.bps>");
                process::exit(2);
            }
            let pat = fs::read(&args[2]).unwrap_or_else(|e| {
                eprintln!("error reading {}: {e}", args[2]);
                process::exit(1);
            });
            match inspect_bps(&pat) {
                Ok(info) => {
                    println!("BPS1 patch: {}", args[2]);
                    println!("  source size:   {} (CRC 0x{:08X})", info.source_size, info.source_crc);
                    println!("  target size:   {} (CRC 0x{:08X})", info.target_size, info.target_crc);
                    println!("  patch CRC:     0x{:08X}", info.patch_crc);
                    println!("  actions:       {} SourceRead, {} TargetRead ({} literal B), {} SourceCopy, {} TargetCopy",
                        info.source_reads, info.target_reads, info.literal_bytes, info.source_copies, info.target_copies);
                    if !info.metadata.is_empty() {
                        println!("  metadata:      {}", info.metadata);
                    }
                }
                Err(e) => {
                    eprintln!("invalid BPS: {e}");
                    process::exit(1);
                }
            }
        }
        other => {
            eprintln!("unknown subcommand: {other}");
            process::exit(2);
        }
    }
}

