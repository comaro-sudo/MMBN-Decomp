/// Pure-Rust ARMv4T (GBA) Thumb-1 instruction decoder covering all 19 formats.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct DecodedInsn {
    pub addr: u32,
    pub size: u32,
    pub text: String,
    pub branch_target: Option<u32>,
    pub literal_target: Option<u32>,
    pub is_call: bool,
    pub is_uncond_end: bool,
}

const REG_NAMES: [&str; 16] = [
    "r0", "r1", "r2", "r3", "r4", "r5", "r6", "r7",
    "r8", "r9", "sl", "fp", "ip", "sp", "lr", "pc",
];

const COND_NAMES: [&str; 16] = [
    "eq", "ne", "cs", "cc", "mi", "pl", "vs", "vc",
    "hi", "ls", "ge", "lt", "gt", "le", "al", "nv",
];

const ALU_OPS: [&str; 16] = [
    "and", "eor", "lsl", "lsr", "asr", "adc", "sbc", "ror",
    "tst", "neg", "cmp", "cmn", "orr", "mul", "bic", "mvn",
];

fn reg_list(mask: u8, extra: Option<&str>) -> String {
    let mut parts: Vec<&str> = Vec::new();
    for r in 0..8 {
        if (mask & (1 << r)) != 0 {
            parts.push(REG_NAMES[r]);
        }
    }
    if let Some(ex) = extra {
        parts.push(ex);
    }
    format!("{{{}}}", parts.join(", "))
}

/// Decodes one Thumb-1 instruction (2 or 4 bytes) at `pc` from `bytes`.
pub fn decode_thumb(pc: u32, bytes: &[u8]) -> DecodedInsn {
    if bytes.len() < 2 {
        return DecodedInsn {
            addr: pc,
            size: bytes.len() as u32,
            text: ".byte 0x00".to_string(),
            branch_target: None,
            literal_target: None,
            is_call: false,
            is_uncond_end: false,
        };
    }
    let hw = u16::from_le_bytes([bytes[0], bytes[1]]);

    // Format 19: 32-bit BL (prefix 11110 + suffix 11111)
    if (hw & 0xF800) == 0xF000 && bytes.len() >= 4 {
        let hw2 = u16::from_le_bytes([bytes[2], bytes[3]]);
        if (hw2 & 0xF800) == 0xF800 {
            let hi = (hw & 0x07FF) as u32;
            let lo = (hw2 & 0x07FF) as u32;
            let mut off = (hi << 12) | (lo << 1);
            if (off & (1 << 22)) != 0 {
                off |= 0xFF80_0000;
            }
            let target = pc.wrapping_add(4).wrapping_add(off);
            return DecodedInsn {
                addr: pc,
                size: 4,
                text: format!("bl 0x{target:08X}"),
                branch_target: Some(target),
                literal_target: None,
                is_call: true,
                is_uncond_end: false,
            };
        }
    }

    // Format 1: Move shifted register (000 op[12:11] off5[10:6] rs[5:3] rd[2:0], op != 11)
    if (hw & 0xE000) == 0x0000 && (hw & 0x1800) != 0x1800 {
        let op = (hw >> 11) & 3;
        let imm5 = (hw >> 6) & 0x1F;
        let rs = ((hw >> 3) & 7) as usize;
        let rd = (hw & 7) as usize;
        let mnem = match op {
            0 => "lsl",
            1 => "lsr",
            _ => "asr",
        };
        let shift = if imm5 == 0 && op != 0 { 32 } else { imm5 };
        return DecodedInsn {
            addr: pc,
            size: 2,
            text: format!("{mnem} {}, {}, #0x{shift:x}", REG_NAMES[rd], REG_NAMES[rs]),
            branch_target: None,
            literal_target: None,
            is_call: false,
            is_uncond_end: false,
        };
    }

    // Format 2: Add/subtract (00011 I[10] op[9] rn/imm3[8:6] rs[5:3] rd[2:0])
    if (hw & 0xF800) == 0x1800 {
        let is_imm = ((hw >> 10) & 1) != 0;
        let is_sub = ((hw >> 9) & 1) != 0;
        let rn = ((hw >> 6) & 7) as usize;
        let rs = ((hw >> 3) & 7) as usize;
        let rd = (hw & 7) as usize;
        let mnem = if is_sub { "sub" } else { "add" };
        let text = if is_imm {
            format!("{mnem} {}, {}, #0x{rn:x}", REG_NAMES[rd], REG_NAMES[rs])
        } else {
            format!("{mnem} {}, {}, {}", REG_NAMES[rd], REG_NAMES[rs], REG_NAMES[rn])
        };
        return DecodedInsn {
            addr: pc,
            size: 2,
            text,
            branch_target: None,
            literal_target: None,
            is_call: false,
            is_uncond_end: false,
        };
    }

    // Format 3: Move/compare/add/subtract immediate (001 op[12:11] rd[10:8] imm8[7:0])
    if (hw & 0xE000) == 0x2000 {
        let op = (hw >> 11) & 3;
        let rd = ((hw >> 8) & 7) as usize;
        let imm8 = hw & 0xFF;
        let mnem = ["mov", "cmp", "add", "sub"][op as usize];
        return DecodedInsn {
            addr: pc,
            size: 2,
            text: format!("{mnem} {}, #0x{imm8:x}", REG_NAMES[rd]),
            branch_target: None,
            literal_target: None,
            is_call: false,
            is_uncond_end: false,
        };
    }

    // Format 4: ALU operations (010000 op[9:6] rs[5:3] rd[2:0])
    if (hw & 0xFC00) == 0x4000 {
        let op = ((hw >> 6) & 0xF) as usize;
        let rs = ((hw >> 3) & 7) as usize;
        let rd = (hw & 7) as usize;
        return DecodedInsn {
            addr: pc,
            size: 2,
            text: format!("{} {}, {}", ALU_OPS[op], REG_NAMES[rd], REG_NAMES[rs]),
            branch_target: None,
            literal_target: None,
            is_call: false,
            is_uncond_end: false,
        };
    }

    // Format 5: Hi register operations / BX (010001 op[9:8] h1[7] h2[6] rs[5:3] rd[2:0])
    if (hw & 0xFC00) == 0x4400 {
        let op = (hw >> 8) & 3;
        let h1 = ((hw >> 7) & 1) as usize;
        let h2 = ((hw >> 6) & 1) as usize;
        let rs = (((hw >> 3) & 7) as usize) | (h2 << 3);
        let rd = ((hw & 7) as usize) | (h1 << 3);
        if op == 3 {
            return DecodedInsn {
                addr: pc,
                size: 2,
                text: format!("bx {}", REG_NAMES[rs]),
                branch_target: None,
                literal_target: None,
                is_call: false,
                is_uncond_end: true,
            };
        }
        let mnem = ["add", "cmp", "mov"][op as usize];
        let is_uncond_end = op == 2 && rd == 15; // mov pc, rX
        let text = if hw == 0x46C0 {
            "nop".to_string()
        } else {
            format!("{mnem} {}, {}", REG_NAMES[rd], REG_NAMES[rs])
        };
        return DecodedInsn {
            addr: pc,
            size: 2,
            text,
            branch_target: None,
            literal_target: None,
            is_call: false,
            is_uncond_end,
        };
    }

    // Format 6: PC-relative load (01001 rd[10:8] word8[7:0])
    if (hw & 0xF800) == 0x4800 {
        let rd = ((hw >> 8) & 7) as usize;
        let off = ((hw & 0xFF) as u32) << 2;
        let target = ((pc + 4) & !3).wrapping_add(off);
        return DecodedInsn {
            addr: pc,
            size: 2,
            text: format!("ldr {}, [pc, #0x{off:x}] @ =0x{target:08X}", REG_NAMES[rd]),
            branch_target: None,
            literal_target: Some(target),
            is_call: false,
            is_uncond_end: false,
        };
    }

    // Format 7 & 8: Load/store with register offset (0101 op[11:9] ro[8:6] rb[5:3] rd[2:0])
    if (hw & 0xF000) == 0x5000 {
        let op = ((hw >> 9) & 7) as usize;
        let ro = ((hw >> 6) & 7) as usize;
        let rb = ((hw >> 3) & 7) as usize;
        let rd = (hw & 7) as usize;
        let mnem = ["str", "strh", "strb", "ldrsb", "ldr", "ldrh", "ldrb", "ldrsh"][op];
        return DecodedInsn {
            addr: pc,
            size: 2,
            text: format!("{mnem} {}, [{}, {}]", REG_NAMES[rd], REG_NAMES[rb], REG_NAMES[ro]),
            branch_target: None,
            literal_target: None,
            is_call: false,
            is_uncond_end: false,
        };
    }

    // Format 9: Load/store with immediate offset (011 B[12] L[11] off5[10:6] rb[5:3] rd[2:0])
    if (hw & 0xE000) == 0x6000 {
        let is_byte = ((hw >> 12) & 1) != 0;
        let is_load = ((hw >> 11) & 1) != 0;
        let off5 = (hw >> 6) & 0x1F;
        let rb = ((hw >> 3) & 7) as usize;
        let rd = (hw & 7) as usize;
        let imm = if is_byte { off5 } else { off5 << 2 };
        let mnem = match (is_load, is_byte) {
            (false, false) => "str",
            (false, true) => "strb",
            (true, false) => "ldr",
            (true, true) => "ldrb",
        };
        let text = if imm == 0 {
            format!("{mnem} {}, [{}]", REG_NAMES[rd], REG_NAMES[rb])
        } else {
            format!("{mnem} {}, [{}, #0x{imm:x}]", REG_NAMES[rd], REG_NAMES[rb])
        };
        return DecodedInsn {
            addr: pc,
            size: 2,
            text,
            branch_target: None,
            literal_target: None,
            is_call: false,
            is_uncond_end: false,
        };
    }

    // Format 10: Load/store halfword (1000 L[11] off5[10:6] rb[5:3] rd[2:0])
    if (hw & 0xF000) == 0x8000 {
        let is_load = ((hw >> 11) & 1) != 0;
        let imm = ((hw >> 6) & 0x1F) << 1;
        let rb = ((hw >> 3) & 7) as usize;
        let rd = (hw & 7) as usize;
        let mnem = if is_load { "ldrh" } else { "strh" };
        let text = if imm == 0 {
            format!("{mnem} {}, [{}]", REG_NAMES[rd], REG_NAMES[rb])
        } else {
            format!("{mnem} {}, [{}, #0x{imm:x}]", REG_NAMES[rd], REG_NAMES[rb])
        };
        return DecodedInsn {
            addr: pc,
            size: 2,
            text,
            branch_target: None,
            literal_target: None,
            is_call: false,
            is_uncond_end: false,
        };
    }

    // Format 11: SP-relative load/store (1001 L[11] rd[10:8] word8[7:0])
    if (hw & 0xF000) == 0x9000 {
        let is_load = ((hw >> 11) & 1) != 0;
        let rd = ((hw >> 8) & 7) as usize;
        let imm = (hw & 0xFF) << 2;
        let mnem = if is_load { "ldr" } else { "str" };
        let text = if imm == 0 {
            format!("{mnem} {}, [sp]", REG_NAMES[rd])
        } else {
            format!("{mnem} {}, [sp, #0x{imm:x}]", REG_NAMES[rd])
        };
        return DecodedInsn {
            addr: pc,
            size: 2,
            text,
            branch_target: None,
            literal_target: None,
            is_call: false,
            is_uncond_end: false,
        };
    }

    // Format 12: Load address (1010 SP[11] rd[10:8] word8[7:0])
    if (hw & 0xF000) == 0xA000 {
        let is_sp = ((hw >> 11) & 1) != 0;
        let rd = ((hw >> 8) & 7) as usize;
        let imm = (hw & 0xFF) << 2;
        let base = if is_sp { "sp" } else { "pc" };
        return DecodedInsn {
            addr: pc,
            size: 2,
            text: format!("add {}, {base}, #0x{imm:x}", REG_NAMES[rd]),
            branch_target: None,
            literal_target: None,
            is_call: false,
            is_uncond_end: false,
        };
    }

    // Format 13: Add offset to SP (10110000 S[7] sword7[6:0])
    if (hw & 0xFF00) == 0xB000 {
        let is_sub = ((hw >> 7) & 1) != 0;
        let imm = (hw & 0x7F) << 2;
        let mnem = if is_sub { "sub" } else { "add" };
        return DecodedInsn {
            addr: pc,
            size: 2,
            text: format!("{mnem} sp, #0x{imm:x}"),
            branch_target: None,
            literal_target: None,
            is_call: false,
            is_uncond_end: false,
        };
    }

    // Format 14: Push/pop registers (1011 L[11] 10 R[8] rlist[7:0])
    if (hw & 0xF600) == 0xB400 {
        let is_pop = ((hw >> 11) & 1) != 0;
        let has_r = ((hw >> 8) & 1) != 0;
        let rlist = (hw & 0xFF) as u8;
        let extra = match (is_pop, has_r) {
            (false, true) => Some("lr"),
            (true, true) => Some("pc"),
            _ => None,
        };
        let mnem = if is_pop { "pop" } else { "push" };
        return DecodedInsn {
            addr: pc,
            size: 2,
            text: format!("{mnem} {}", reg_list(rlist, extra)),
            branch_target: None,
            literal_target: None,
            is_call: false,
            is_uncond_end: is_pop && has_r,
        };
    }

    // Format 15: Multiple load/store (1100 L[11] rb[10:8] rlist[7:0])
    if (hw & 0xF000) == 0xC000 {
        let is_load = ((hw >> 11) & 1) != 0;
        let rb = ((hw >> 8) & 7) as usize;
        let rlist = (hw & 0xFF) as u8;
        let mnem = if is_load { "ldmia" } else { "stmia" };
        return DecodedInsn {
            addr: pc,
            size: 2,
            text: format!("{mnem} {}!, {}", REG_NAMES[rb], reg_list(rlist, None)),
            branch_target: None,
            literal_target: None,
            is_call: false,
            is_uncond_end: false,
        };
    }

    // Format 17: SWI (11011111 imm8[7:0])
    if (hw & 0xFF00) == 0xDF00 {
        let imm8 = hw & 0xFF;
        return DecodedInsn {
            addr: pc,
            size: 2,
            text: format!("swi #0x{imm8:x}"),
            branch_target: None,
            literal_target: None,
            is_call: false,
            is_uncond_end: false,
        };
    }

    // Format 16: Conditional branch (1101 cond[11:8] soff8[7:0])
    if (hw & 0xF000) == 0xD000 && ((hw >> 8) & 0xF) < 14 {
        let cond = ((hw >> 8) & 0xF) as usize;
        let off = ((hw & 0xFF) as i8 as i32) << 1;
        let target = pc.wrapping_add(4).wrapping_add(off as u32);
        return DecodedInsn {
            addr: pc,
            size: 2,
            text: format!("b{} 0x{target:08X}", COND_NAMES[cond]),
            branch_target: Some(target),
            literal_target: None,
            is_call: false,
            is_uncond_end: false,
        };
    }

    // Format 18: Unconditional branch (11100 soff11[10:0])
    if (hw & 0xF800) == 0xE000 {
        let mut off = ((hw & 0x07FF) as u32) << 1;
        if (off & (1 << 11)) != 0 {
            off |= 0xFFFF_F000;
        }
        let target = pc.wrapping_add(4).wrapping_add(off);
        return DecodedInsn {
            addr: pc,
            size: 2,
            text: format!("b 0x{target:08X}"),
            branch_target: Some(target),
            literal_target: None,
            is_call: false,
            is_uncond_end: true,
        };
    }

    DecodedInsn {
        addr: pc,
        size: 2,
        text: format!(".hword 0x{hw:04X}"),
        branch_target: None,
        literal_target: None,
        is_call: false,
        is_uncond_end: false,
    }
}
