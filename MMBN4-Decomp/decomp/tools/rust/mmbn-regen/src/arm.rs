//! ARM (32-bit) decoder reproducing Capstone 5.0.6's text for the ARMv4T instruction
//! classes that occur in the BN4 ROMs (crt0 and the m4a ARM ranges). Anything outside
//! those classes returns Err instead of guessing, so a divergence from disasm.py can
//! never be silent; fall back to the Python tools (MMBN_PY_TOOLS=1) in that case.
//! Checked against Capstone with `mmbn-regen dump-arm` (random words per class).

use crate::thumb::imm;
use crate::Insn;

const REGS: [&str; 16] = [
    "r0", "r1", "r2", "r3", "r4", "r5", "r6", "r7", "r8", "sb", "sl", "fp", "ip", "sp", "lr", "pc",
];
const CONDS: [&str; 15] = ["eq", "ne", "hs", "lo", "mi", "pl", "vs", "vc", "hi", "ls", "ge", "lt", "gt", "le", ""];
const DP: [&str; 16] = [
    "and", "eor", "sub", "rsb", "add", "adc", "sbc", "rsc", "tst", "teq", "cmp", "cmn", "orr", "mov", "bic", "mvn",
];

fn r(w: u32, sh: u32) -> &'static str {
    REGS[((w >> sh) & 15) as usize]
}

fn unsupported(addr: u32, w: u32) -> Result<Option<Insn>, String> {
    Err(format!(
        "ARM word 0x{w:08X} at 0x{addr:08X} is outside the classes mmbn-regen decodes; rerun with MMBN_PY_TOOLS=1"
    ))
}

/// Capstone/LLVM printModImmOperand: value when the encoding is the canonical one
/// (smallest rotation), otherwise "#imm8, #rot".
fn mod_imm(w: u32) -> String {
    let bits = w & 0xFF;
    let rot = ((w >> 8) & 15) * 2;
    let val = bits.rotate_right(rot);
    let canon = (0..16).map(|k| k * 2).find(|&i| val.rotate_left(i) < 256).unwrap_or(0);
    if canon == rot {
        imm(val as i64)
    } else {
        format!("#{bits}, #{rot}")
    }
}

fn shift_op(w: u32) -> String {
    // register operand 2 / offset register with its shift
    let rm = r(w, 0);
    let ty = (w >> 5) & 3;
    let name = ["lsl", "lsr", "asr", "ror"][ty as usize];
    if w & 0x10 != 0 {
        return format!("{rm}, {name} {}", r(w, 8));
    }
    let amt = (w >> 7) & 31;
    if ty == 0 && amt == 0 {
        return rm.to_string();
    }
    if ty == 3 && amt == 0 {
        return format!("{rm}, rrx");
    }
    let amt = if (ty == 1 || ty == 2) && amt == 0 { 32 } else { amt };
    format!("{rm}, {name} #{amt}")
}

fn off_imm(v: i64, up: bool) -> String {
    if up { imm(v) } else if v == 0 { "#-0".to_string() } else { imm(-v) }
}

fn reglist(w: u32) -> String {
    let v: Vec<&str> = (0..16).filter(|i| w & (1 << i) != 0).map(|i| REGS[i]).collect();
    format!("{{{}}}", v.join(", "))
}

pub fn decode(addr: u32, b: &[u8]) -> Result<Option<Insn>, String> {
    if b.len() < 4 {
        return Ok(None);
    }
    let w = u32::from_le_bytes([b[0], b[1], b[2], b[3]]);
    let c = (w >> 28) as usize;
    if c == 15 {
        return unsupported(addr, w);
    }
    let cc = CONDS[c];
    let mk = |m: String, ops: String| Ok(Some(Insn { addr, size: 4, mnem: m, ops }));
    let s = if w & (1 << 20) != 0 { "s" } else { "" };
    let rd = r(w, 12);
    let rn = r(w, 16);
    match (w >> 25) & 7 {
        0 | 1 => {
            let is_imm = (w >> 25) & 1 == 1;
            if !is_imm {
                if w & 0x0FFF_FFF0 == 0x012F_FF10 {
                    return mk(format!("bx{cc}"), r(w, 0).to_string());
                }
                if w & 0x0FFF_FFF0 == 0x012F_FF30 {
                    return mk(format!("blx{cc}"), r(w, 0).to_string());
                }
                if w & 0x0FC0_00F0 == 0x0000_0090 {
                    let rdm = r(w, 16);
                    let (rm, rs, rnn) = (r(w, 0), r(w, 8), r(w, 12));
                    return if w & (1 << 21) != 0 {
                        mk(format!("mla{s}{cc}"), format!("{rdm}, {rm}, {rs}, {rnn}"))
                    } else {
                        mk(format!("mul{s}{cc}"), format!("{rdm}, {rm}, {rs}"))
                    };
                }
                if w & 0x0F80_00F0 == 0x0080_0090 {
                    let m = ["umull", "umlal", "smull", "smlal"][((w >> 21) & 3) as usize];
                    return mk(format!("{m}{s}{cc}"), format!("{}, {}, {}, {}", r(w, 12), r(w, 16), r(w, 0), r(w, 8)));
                }
                if w & 0x0FB0_0FF0 == 0x0100_0090 {
                    let m = if w & (1 << 22) != 0 { "swpb" } else { "swp" };
                    return mk(format!("{m}{cc}"), format!("{}, {}, [{}]", rd, r(w, 0), rn));
                }
                if w & 0x90 == 0x90 && w & 0x60 != 0 {
                    // halfword / signed byte transfer
                    let load = w & (1 << 20) != 0;
                    let m = match ((w >> 5) & 3, load) {
                        (1, false) => "strh",
                        (1, true) => "ldrh",
                        (2, true) => "ldrsb",
                        (3, true) => "ldrsh",
                        _ => return unsupported(addr, w),
                    };
                    let pre = w & (1 << 24) != 0;
                    let up = w & (1 << 23) != 0;
                    let wb = w & (1 << 21) != 0;
                    if !pre && wb {
                        return unsupported(addr, w);
                    }
                    let off = if w & (1 << 22) != 0 {
                        let v = (((w >> 8) & 15) << 4 | (w & 15)) as i64;
                        off_imm(v, up)
                    } else {
                        format!("{}{}", if up { "" } else { "-" }, r(w, 0))
                    };
                    let ops = if pre {
                        let body = if w & (1 << 22) != 0 && up && off == "#0" && !wb {
                            format!("[{rn}]")
                        } else {
                            format!("[{rn}, {off}]")
                        };
                        format!("{rd}, {body}{}", if wb { "!" } else { "" })
                    } else {
                        format!("{rd}, [{rn}], {off}")
                    };
                    return mk(format!("{m}{cc}"), ops);
                }
                if w & 0x90 == 0x90 {
                    return unsupported(addr, w);
                }
            }
            let op = ((w >> 21) & 15) as usize;
            let test = (8..=11).contains(&op);
            if test && w & (1 << 20) == 0 {
                // mrs / msr / misc
                if w & 0x0FBF_0FFF == 0x010F_0000 {
                    let ps = if w & (1 << 22) != 0 { "spsr" } else { "cpsr" };
                    return mk(format!("mrs{cc}"), format!("{rd}, {ps}"));
                }
                if w & 0x0FB0_FFF0 == 0x0120_F000 || w & 0x0FB0_F000 == 0x0320_F000 {
                    let ps = if w & (1 << 22) != 0 { "spsr" } else { "cpsr" };
                    let mask = (w >> 16) & 15;
                    let spsr = w & (1 << 22) != 0;
                    if mask == 0 && !spsr {
                        return Ok(None);
                    }
                    let fld = if !spsr && mask == 8 {
                        "apsr_nzcvq".to_string()
                    } else if !spsr && mask == 4 {
                        "apsr_g".to_string()
                    } else if !spsr && mask == 12 {
                        "apsr_nzcvqg".to_string()
                    } else {
                        let mut f = ps.to_string();
                        if mask != 0 {
                            f.push('_');
                            for (bit, ch) in [(8, 'f'), (4, 's'), (2, 'x'), (1, 'c')] {
                                if mask & bit != 0 {
                                    f.push(ch);
                                }
                            }
                        }
                        f
                    };
                    let src = if is_imm {
                        mod_imm(w)
                    } else {
                        r(w, 0).to_string()
                    };
                    return mk(format!("msr{cc}"), format!("{fld}, {src}"));
                }
                return unsupported(addr, w);
            }
            let op2 = if is_imm {
                mod_imm(w)
            } else {
                shift_op(w)
            };
            let name = DP[op];
            let plain_movs = op == 13 && !is_imm && w & 0xFF0 == 0 && w & (1 << 20) != 0;
            if (op == 13 || (op == 15 && is_imm)) && (w >> 16) & 15 != 0 && !plain_movs {
                return Ok(None);
            }
            if op == 13 && !is_imm {
                // mov with a shifted register prints as the shift mnemonic
                let ty = (w >> 5) & 3;
                let sname = ["lsl", "lsr", "asr", "ror"][ty as usize];
                let amt = (w >> 7) & 31;
                if w & 0x10 != 0 {
                    return mk(format!("{sname}{s}{cc}"), format!("{rd}, {}, {}", r(w, 0), r(w, 8)));
                }
                if ty == 0 && amt == 0 {
                    return mk(format!("mov{s}{cc}"), format!("{rd}, {}", r(w, 0)));
                }
                if ty == 3 && amt == 0 {
                    return mk(format!("rrx{s}{cc}"), format!("{rd}, {}", r(w, 0)));
                }
                let amt = if (ty == 1 || ty == 2) && amt == 0 { 32 } else { amt };
                return mk(format!("{sname}{s}{cc}"), format!("{rd}, {}, {}", r(w, 0), imm(amt as i64)));
            }
            if test {
                mk(format!("{name}{cc}"), format!("{rn}, {op2}"))
            } else if op == 13 || op == 15 {
                mk(format!("{name}{s}{cc}"), format!("{rd}, {op2}"))
            } else {
                mk(format!("{name}{s}{cc}"), format!("{rd}, {rn}, {op2}"))
            }
        }
        2 | 3 => {
            if (w >> 25) & 7 == 3 && w & 0x10 != 0 {
                return unsupported(addr, w); // media / undefined space
            }
            let reg = (w >> 25) & 1 == 1;
            let pre = w & (1 << 24) != 0;
            let up = w & (1 << 23) != 0;
            let byte = w & (1 << 22) != 0;
            let wb = w & (1 << 21) != 0;
            let load = w & (1 << 20) != 0;
            if !reg && rn == "sp" && !byte && (w & 0xFFF) == 4 {
                if load && !pre && up && !wb {
                    return mk(format!("pop{cc}"), format!("{{{rd}}}"));
                }
                if !load && pre && !up && wb {
                    return mk(format!("push{cc}"), format!("{{{rd}}}"));
                }
            }
            let mut m = String::from(if load { "ldr" } else { "str" });
            if byte {
                m.push('b');
            }
            if !pre && wb {
                m.push('t');
            }
            m.push_str(cc);
            let off = if reg {
                let sh = shift_op(w & !0x10);
                format!("{}{}", if up { "" } else { "-" }, sh)
            } else {
                let v = (w & 0xFFF) as i64;
                off_imm(v, up)
            };
            let ops = if pre {
                let body = if !reg && (w & 0xFFF) == 0 && up && !wb { format!("[{rn}]") } else { format!("[{rn}, {off}]") };
                format!("{rd}, {body}{}", if wb { "!" } else { "" })
            } else {
                format!("{rd}, [{rn}], {off}")
            };
            mk(m, ops)
        }
        4 => {
            let load = w & (1 << 20) != 0;
            let pre = w & (1 << 24) != 0;
            let up = w & (1 << 23) != 0;
            let wb = w & (1 << 21) != 0;
            let hat = w & (1 << 22) != 0;
            let mode = match (pre, up) {
                (false, true) => "",
                (true, true) => "ib",
                (false, false) => "da",
                (true, false) => "db",
            };
            let base = r(w, 16);
            let list = reglist(w);
            if w & 0xFFFF == 0 {
                return Ok(None);
            }
            if base == "sp" && wb && !hat {
                if !load && mode == "db" {
                    return mk(format!("push{cc}"), list);
                }
                if load && mode.is_empty() {
                    return mk(format!("pop{cc}"), list);
                }
            }
            let name = if load { "ldm" } else { "stm" };
            mk(format!("{name}{mode}{cc}"), format!("{base}{}, {list}{}", if wb { "!" } else { "" }, if hat { " ^" } else { "" }))
        }
        5 => {
            let off = (((w & 0x00FF_FFFF) << 8) as i32 >> 8) << 2;
            let t = addr.wrapping_add(8).wrapping_add(off as u32);
            let m = if w & (1 << 24) != 0 { "bl" } else { "b" };
            mk(format!("{m}{cc}"), imm(t as i64))
        }
        7 if w & (1 << 24) != 0 => mk(format!("svc{cc}"), imm((w & 0x00FF_FFFF) as i64)),
        _ => unsupported(addr, w),
    }
}
