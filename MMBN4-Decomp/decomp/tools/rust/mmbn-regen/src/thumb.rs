//! Thumb decoder that reproduces Capstone 5.0.6's (CS_ARCH_ARM, CS_MODE_THUMB) text
//! exactly for every 16-bit encoding, plus the 32-bit Thumb-2 `bl`. Any other 32-bit
//! encoding is "not decoded" here: disasm.py drops them (size 4 and mnemonic != "bl").
//! Verified against Capstone over all 65536 halfwords (see `mmbn-regen dump-thumb`).

use crate::Insn;

const REGS: [&str; 16] = [
    "r0", "r1", "r2", "r3", "r4", "r5", "r6", "r7", "r8", "sb", "sl", "fp", "ip", "sp", "lr", "pc",
];

/// Capstone's immediate printer: "#n" up to 9, "#0x.." above, signed.
pub fn imm(v: i64) -> String {
    if v < 0 {
        let m = -v;
        if m > 9 { format!("#-0x{:x}", m) } else { format!("#-{}", m) }
    } else if v > 9 {
        format!("#0x{:x}", v)
    } else {
        format!("#{}", v)
    }
}

fn rlist(mask: u16, extra: Option<&str>) -> String {
    let mut p: Vec<&str> = Vec::new();
    for r in 0..8 {
        if mask & (1 << r) != 0 {
            p.push(REGS[r]);
        }
    }
    if let Some(e) = extra {
        p.push(e);
    }
    format!("{{{}}}", p.join(", "))
}

fn mk(addr: u32, size: u32, m: &str, ops: String) -> Option<Insn> {
    Some(Insn { addr, size, mnem: m.to_string(), ops })
}

const CONDS: [&str; 15] = ["eq", "ne", "hs", "lo", "mi", "pl", "vs", "vc", "hi", "ls", "ge", "lt", "gt", "le", "al"];

pub fn decode(addr: u32, b: &[u8]) -> Option<Insn> {
    if b.len() < 2 {
        return None;
    }
    let hw = u16::from_le_bytes([b[0], b[1]]) as u32;
    let rd = (hw & 7) as usize;
    let rs = ((hw >> 3) & 7) as usize;
    let pc4 = addr.wrapping_add(4);
    let r = |i: usize| REGS[i];
    match hw >> 12 {
        0 | 1 => {
            if (hw >> 11) & 3 != 3 {
                let op = (hw >> 11) & 3;
                let off = ((hw >> 6) & 31) as i64;
                match op {
                    0 => {
                        if off == 0 {
                            mk(addr, 2, "movs", format!("{}, {}", r(rd), r(rs)))
                        } else {
                            mk(addr, 2, "lsls", format!("{}, {}, {}", r(rd), r(rs), imm(off)))
                        }
                    }
                    1 => mk(addr, 2, "lsrs", format!("{}, {}, {}", r(rd), r(rs), imm(if off == 0 { 32 } else { off }))),
                    _ => mk(addr, 2, "asrs", format!("{}, {}, {}", r(rd), r(rs), imm(if off == 0 { 32 } else { off }))),
                }
            } else {
                let sub = hw & 0x200 != 0;
                let m = if sub { "subs" } else { "adds" };
                let n = ((hw >> 6) & 7) as usize;
                if hw & 0x400 != 0 {
                    mk(addr, 2, m, format!("{}, {}, {}", r(rd), r(rs), imm(n as i64)))
                } else {
                    mk(addr, 2, m, format!("{}, {}, {}", r(rd), r(rs), r(n)))
                }
            }
        }
        2 | 3 => {
            let rd = ((hw >> 8) & 7) as usize;
            let v = (hw & 0xFF) as i64;
            match (hw >> 11) & 3 {
                0 => mk(addr, 2, "movs", format!("{}, {}", r(rd), imm(v))),
                1 => mk(addr, 2, "cmp", format!("{}, {}", r(rd), imm(v))),
                2 => mk(addr, 2, "adds", format!("{}, {}", r(rd), imm(v))),
                _ => mk(addr, 2, "subs", format!("{}, {}", r(rd), imm(v))),
            }
        }
        4 => {
            if hw & 0x0800 != 0 {
                // F6: ldr rd, [pc, #imm8*4]
                let rd = ((hw >> 8) & 7) as usize;
                let v = ((hw & 0xFF) * 4) as i64;
                return mk(addr, 2, "ldr", format!("{}, [pc, {}]", r(rd), imm(v)));
            }
            if hw & 0x0400 == 0 {
                let ops = ["ands", "eors", "lsls", "lsrs", "asrs", "adcs", "sbcs", "rors", "tst", "rsbs", "cmp", "cmn", "orrs", "muls", "bics", "mvns"];
                let o = ((hw >> 6) & 15) as usize;
                return match o {
                    9 => mk(addr, 2, "rsbs", format!("{}, {}, #0", r(rd), r(rs))),
                    13 => mk(addr, 2, "muls", format!("{}, {}, {}", r(rd), r(rs), r(rd))),
                    _ => mk(addr, 2, ops[o], format!("{}, {}", r(rd), r(rs))),
                };
            }
            // F5: hi register ops
            let h1 = ((hw >> 7) & 1) as usize;
            let rdh = h1 * 8 + rd;
            let rsh = ((hw >> 3) & 15) as usize;
            match (hw >> 8) & 3 {
                0 => {
                    if rsh == 13 {
                        mk(addr, 2, "add", format!("{}, sp, {}", r(rdh), r(rdh)))
                    } else {
                        mk(addr, 2, "add", format!("{}, {}", r(rdh), r(rsh)))
                    }
                }
                1 => mk(addr, 2, "cmp", format!("{}, {}", r(rdh), r(rsh))),
                2 => mk(addr, 2, "mov", format!("{}, {}", r(rdh), r(rsh))),
                _ => {
                    if hw & 0x80 == 0 {
                        mk(addr, 2, if hw & 4 != 0 { "bxns" } else { "bx" }, r(rsh).to_string())
                    } else if hw & 7 == 0 {
                        mk(addr, 2, "blx", r(rsh).to_string())
                    } else if hw & 4 != 0 {
                        mk(addr, 2, "blxns", r(rsh).to_string())
                    } else {
                        None
                    }
                }
            }
        }
        5 => {
            let m = ["str", "strh", "strb", "ldrsb", "ldr", "ldrh", "ldrb", "ldrsh"][((hw >> 9) & 7) as usize];
            let rm = ((hw >> 6) & 7) as usize;
            mk(addr, 2, m, format!("{}, [{}, {}]", r(rd), r(rs), r(rm)))
        }
        6 | 7 => {
            let byte = hw & 0x1000 != 0;
            let load = hw & 0x0800 != 0;
            let o = (hw >> 6) & 31;
            let (m, v) = match (byte, load) {
                (false, false) => ("str", o * 4),
                (false, true) => ("ldr", o * 4),
                (true, false) => ("strb", o),
                (true, true) => ("ldrb", o),
            };
            if v == 0 {
                mk(addr, 2, m, format!("{}, [{}]", r(rd), r(rs)))
            } else {
                mk(addr, 2, m, format!("{}, [{}, {}]", r(rd), r(rs), imm(v as i64)))
            }
        }
        8 => {
            let m = if hw & 0x0800 != 0 { "ldrh" } else { "strh" };
            let v = ((hw >> 6) & 31) * 2;
            if v == 0 {
                mk(addr, 2, m, format!("{}, [{}]", r(rd), r(rs)))
            } else {
                mk(addr, 2, m, format!("{}, [{}, {}]", r(rd), r(rs), imm(v as i64)))
            }
        }
        9 => {
            let m = if hw & 0x0800 != 0 { "ldr" } else { "str" };
            let rd = ((hw >> 8) & 7) as usize;
            let v = (hw & 0xFF) * 4;
            if v == 0 {
                mk(addr, 2, m, format!("{}, [sp]", r(rd)))
            } else {
                mk(addr, 2, m, format!("{}, [sp, {}]", r(rd), imm(v as i64)))
            }
        }
        0xA => {
            let rd = ((hw >> 8) & 7) as usize;
            let v = ((hw & 0xFF) * 4) as i64;
            if hw & 0x0800 != 0 {
                mk(addr, 2, "add", format!("{}, sp, {}", r(rd), imm(v)))
            } else {
                mk(addr, 2, "adr", format!("{}, {}", r(rd), imm(v)))
            }
        }
        0xB => decode_misc(addr, hw, pc4),
        0xC => {
            let rn = ((hw >> 8) & 7) as usize;
            let mask = (hw & 0xFF) as u16;
            if mask == 0 {
                return None;
            }
            if hw & 0x0800 != 0 {
                if mask & (1 << rn) != 0 {
                    mk(addr, 2, "ldm", format!("{}, {}", r(rn), rlist(mask, None)))
                } else {
                    mk(addr, 2, "ldm", format!("{}!, {}", r(rn), rlist(mask, None)))
                }
            } else {
                mk(addr, 2, "stm", format!("{}!, {}", r(rn), rlist(mask, None)))
            }
        }
        0xD => {
            let c = ((hw >> 8) & 15) as usize;
            let v = (hw & 0xFF) as i64;
            if c == 15 {
                return mk(addr, 2, "svc", imm(v));
            }
            if c == 14 {
                if hw == 0xDEF9 {
                    return None;
                }
                return if hw == 0xDEFE { mk(addr, 2, "trap", String::new()) } else { mk(addr, 2, "udf", imm(v)) };
            }
            let off = ((hw & 0xFF) as u8 as i8 as i32) * 2;
            let t = pc4.wrapping_add(off as u32);
            mk(addr, 2, &format!("b{}", CONDS[c]), imm(t as i64))
        }
        0xE => {
            if hw & 0x0800 == 0 {
                let mut off = ((hw & 0x7FF) << 1) as i32;
                if off & 0x800 != 0 {
                    off -= 0x1000;
                }
                let t = pc4.wrapping_add(off as u32);
                mk(addr, 2, "b", imm(t as i64))
            } else {
                decode_bl(addr, hw, b)
            }
        }
        _ => decode_bl(addr, hw, b),
    }
}

fn decode_bl(addr: u32, hw: u32, b: &[u8]) -> Option<Insn> {
    // Only Thumb-2 BL (11110 S imm10 : 11 J1 1 J2 imm11) is kept; all else is dropped.
    if hw & 0xF800 != 0xF000 || b.len() < 4 {
        return None;
    }
    let hw2 = u16::from_le_bytes([b[2], b[3]]) as u32;
    if hw2 & 0xD000 != 0xD000 {
        return None;
    }
    let s = (hw >> 10) & 1;
    let i1 = 1 ^ (((hw2 >> 13) & 1) ^ s);
    let i2 = 1 ^ (((hw2 >> 11) & 1) ^ s);
    let v = (s << 24) | (i1 << 23) | (i2 << 22) | ((hw & 0x3FF) << 12) | ((hw2 & 0x7FF) << 1);
    let off = ((v << 7) as i32) >> 7;
    let t = addr.wrapping_add(4).wrapping_add(off as u32);
    mk(addr, 4, "bl", imm(t as i64))
}

fn decode_misc(addr: u32, hw: u32, pc4: u32) -> Option<Insn> {
    let rd = (hw & 7) as usize;
    let rs = ((hw >> 3) & 7) as usize;
    let r = |i: usize| REGS[i];
    match (hw >> 8) & 15 {
        0 => {
            let v = ((hw & 0x7F) * 4) as i64;
            mk(addr, 2, if hw & 0x80 != 0 { "sub" } else { "add" }, format!("sp, {}", imm(v)))
        }
        1 | 3 | 9 | 11 => {
            let m = if hw & 0x800 != 0 { "cbnz" } else { "cbz" };
            let off = (((hw >> 9) & 1) << 6) | (((hw >> 3) & 31) << 1);
            mk(addr, 2, m, format!("{}, {}", r(rd), imm(pc4.wrapping_add(off) as i64)))
        }
        2 => {
            let m = ["sxth", "sxtb", "uxth", "uxtb"][((hw >> 6) & 3) as usize];
            mk(addr, 2, m, format!("{}, {}", r(rd), r(rs)))
        }
        4 | 5 => {
            let mask = (hw & 0xFF) as u16;
            let lr = hw & 0x100 != 0;
            if mask == 0 && !lr {
                return None;
            }
            mk(addr, 2, "push", rlist(mask, if lr { Some("lr") } else { None }))
        }
        0xC | 0xD => {
            let mask = (hw & 0xFF) as u16;
            let pc = hw & 0x100 != 0;
            if mask == 0 && !pc {
                return None;
            }
            mk(addr, 2, "pop", rlist(mask, if pc { Some("pc") } else { None }))
        }
        6 => {
            if hw & 0xFFF7 == 0xB650 {
                return mk(addr, 2, "setend", if hw & 8 != 0 { "be" } else { "le" }.to_string());
            }
            if hw & 0xFFE8 == 0xB660 || hw & 0xFFE8 == 0xB670 {
                let m = if hw & 0x10 != 0 { "cpsid" } else { "cpsie" };
                let mut f = String::new();
                if hw & 4 != 0 { f.push('a'); }
                if hw & 2 != 0 { f.push('i'); }
                if hw & 1 != 0 { f.push('f'); }
                if f.is_empty() { f.push_str("none"); }
                return mk(addr, 2, m, f);
            }
            None
        }
        0xA => {
            let m = match (hw >> 6) & 3 {
                0 => "rev",
                1 => "rev16",
                3 => "revsh",
                _ => return None,
            };
            mk(addr, 2, m, format!("{}, {}", r(rd), r(rs)))
        }
        0xE => mk(addr, 2, "bkpt", imm((hw & 0xFF) as i64)),
        0xF => {
            let mask = hw & 15;
            let fc = ((hw >> 4) & 15) as usize;
            if mask == 0 {
                return match fc {
                    0 => mk(addr, 2, "nop", String::new()),
                    1 => mk(addr, 2, "yield", String::new()),
                    2 => mk(addr, 2, "wfe", String::new()),
                    3 => mk(addr, 2, "wfi", String::new()),
                    4 => mk(addr, 2, "sev", String::new()),
                    n => mk(addr, 2, "hint", imm(n as i64)),
                };
            }
            let n = 4 - mask.trailing_zeros() as usize;
            let mut m = String::from("it");
            for k in 1..n {
                let bit = (mask >> (4 - k)) & 1;
                let fc0 = if fc == 15 { 0 } else { fc as u32 & 1 };
                m.push(if bit == fc0 { 't' } else { 'e' });
            }
            mk(addr, 2, &m, CONDS[fc.min(14)].to_string())
        }
        _ => None,
    }
}
