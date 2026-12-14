//! Port of tools/disasm.py's Segment: classification (recursive descent) and emission.
//! Every set/dict iteration that influences the output keeps Python's order or is
//! order independent; see comments where a quirk of the Python is reproduced on purpose.

use crate::toml::{self, Val};
use crate::{arm, thumb, Insn};
use std::collections::{BTreeMap, BTreeSet, HashMap, HashSet};
use std::path::Path;

pub const BASE: u32 = 0x0800_0000;
const COND: [&str; 16] = [
    "eq", "ne", "cs", "hs", "cc", "lo", "mi", "pl", "vs", "vc", "hi", "ls", "ge", "lt", "gt", "le",
];

pub fn parse_hex(s: &str) -> Option<u64> {
    let t = s.strip_prefix("0x").or_else(|| s.strip_prefix("0X")).unwrap_or(s);
    if t.is_empty() {
        return None;
    }
    u64::from_str_radix(&t.replace('_', ""), 16).ok()
}

pub fn is_cond_branch(m: &str) -> bool {
    m.len() > 1 && m.as_bytes()[0] == b'b' && COND.contains(&&m[1..])
}
pub fn is_branch(m: &str) -> bool {
    m == "b" || m == "bl" || is_cond_branch(m)
}
fn fname(a: u32) -> String {
    format!("sub_{a:08X}")
}
fn lname(a: u32) -> String {
    format!("_{a:08X}")
}

/// disasm.py TARGET_RE.search: `#(0x[0-9a-f]+|\d+)$` then int(x, 0).
pub fn target(ops: &str) -> Option<u32> {
    let b = ops.as_bytes();
    for (i, &c) in b.iter().enumerate() {
        if c != b'#' {
            continue;
        }
        let rest = &ops[i + 1..];
        if let Some(h) = rest.strip_prefix("0x") {
            if !h.is_empty() && h.bytes().all(|x| x.is_ascii_digit() || (b'a'..=b'f').contains(&x)) {
                return u64::from_str_radix(h, 16).ok().map(|v| v as u32);
            }
        }
        if !rest.is_empty() && rest.bytes().all(|x| x.is_ascii_digit()) {
            return rest.parse::<u64>().ok().map(|v| v as u32);
        }
    }
    None
}

pub struct SegCfg {
    pub name: String,
    pub kind: String,
    pub start: u32,
    pub end: u32,
    pub thumb: bool,
    pub linear: bool,
    pub data_from: u32,
    pub entries: Vec<u32>,
    pub bm_delta: u32,
    pub jumptables: Vec<(u32, u32)>,
    pub arm_ranges: Vec<(u32, u32)>,
    pub data_tables: Vec<DataTable>,
}

#[derive(Clone)]
pub struct DataTable {
    pub start: u32,
    pub end: u32,
    pub fmt: String,
    pub cols: usize,
    pub fields: String,
}

pub fn load_cfg(decomp: &Path, v: &str) -> Result<Vec<SegCfg>, String> {
    let p = decomp.join("config").join(format!("segments_{v}.toml"));
    let text = std::fs::read_to_string(&p).map_err(|e| format!("{}: {e}", p.display()))?;
    let (_, arrays) = toml::parse(&text)?;
    let segs: Vec<Val> = arrays.iter().find(|(n, _)| n == "segment").map(|(_, v)| v.clone()).unwrap_or_default();
    let mut out = Vec::new();
    for s in segs {
        let gi = |k: &str| s.get(k).and_then(|v| v.int());
        let name = s.get("name").and_then(|v| v.str()).ok_or("segment without name")?.to_string();
        let end = gi("end").ok_or("segment without end")? as u32;
        let pair = |v: &Val, a: &str, b: &str| (v.get(a).unwrap().int().unwrap() as u32, v.get(b).unwrap().int().unwrap() as u32);
        let mut dts: Vec<DataTable> = s
            .get("data_tables")
            .map(|v| {
                v.arr()
                    .iter()
                    .map(|j| DataTable {
                        start: j.get("start").unwrap().int().unwrap() as u32,
                        end: j.get("end").unwrap().int().unwrap() as u32,
                        fmt: j.get("fmt").and_then(|x| x.str()).unwrap_or("word").to_string(),
                        cols: j.get("cols").and_then(|x| x.int()).unwrap_or(10) as usize,
                        fields: j.get("fields").and_then(|x| x.str()).unwrap_or("").to_string(),
                    })
                    .collect()
            })
            .unwrap_or_default();
        dts.sort_by_key(|x| x.start); // stable, like sorted(key=start)
        out.push(SegCfg {
            kind: s.get("kind").and_then(|v| v.str()).unwrap_or("").to_string(),
            start: gi("start").ok_or("segment without start")? as u32,
            end,
            thumb: s.get("mode").and_then(|v| v.str()).unwrap_or("thumb") == "thumb",
            linear: s.get("linear").and_then(|v| v.boolean()).unwrap_or(false),
            data_from: gi("data_from").map(|x| x as u32).unwrap_or(end),
            entries: s.get("entries").map(|v| v.arr().iter().filter_map(|x| x.int()).map(|x| x as u32).collect()).unwrap_or_default(),
            bm_delta: gi("bm_delta").unwrap_or(0) as u32,
            jumptables: s.get("jumptables").map(|v| v.arr().iter().map(|j| pair(j, "addr", "count")).collect()).unwrap_or_default(),
            arm_ranges: s.get("arm_ranges").map(|v| v.arr().iter().map(|j| pair(j, "start", "end")).collect()).unwrap_or_default(),
            data_tables: dts,
            name,
        });
    }
    Ok(out)
}

/// Per-version data shared by every segment (ROM, symbol files).
pub struct Common {
    pub v: String,
    pub rom: Vec<u8>,
    pub allfuncs: HashMap<u32, bool>,
    pub datarefs: HashSet<u64>,
    pub names: HashMap<u32, String>,
}

impl Common {
    pub fn load(decomp: &Path, root: &Path, v: &str) -> Result<Common, String> {
        let rp = root.join("roms").join(if v == "rs" { "bn4_rs_us.gba" } else { "bn4_bm_us.gba" });
        let rom = std::fs::read(&rp).map_err(|e| format!("{}: {e}", rp.display()))?;
        let mut allfuncs = HashMap::new();
        let fpath = decomp.join("symbols").join(format!("functions_{v}.txt"));
        if let Ok(t) = std::fs::read_to_string(&fpath) {
            for line in t.lines() {
                if line.starts_with('#') || line.trim().is_empty() {
                    continue;
                }
                let mut it = line.split_whitespace();
                let a = it.next().and_then(parse_hex).ok_or_else(|| format!("bad functions line {line:?}"))?;
                let mode = it.next().ok_or_else(|| format!("bad functions line {line:?}"))?;
                allfuncs.insert(a as u32, mode == "T");
            }
        }
        let mut datarefs = HashSet::new();
        let dpath = decomp.join("symbols").join(format!("datarefs_{v}.txt"));
        if let Ok(t) = std::fs::read_to_string(&dpath) {
            // Python: every whitespace token not starting with '#' that is all hex digits
            // (this includes hex-looking words inside comments, on purpose).
            for tok in t.split_whitespace() {
                if !tok.starts_with('#') && tok.bytes().all(|c| c.is_ascii_hexdigit()) {
                    if let Ok(x) = u64::from_str_radix(tok, 16) {
                        datarefs.insert(x);
                    }
                }
            }
        }
        let mut names = HashMap::new();
        let npath = decomp.join("symbols").join("names.txt");
        if let Ok(t) = std::fs::read_to_string(&npath) {
            for line in t.lines() {
                if line.starts_with('#') || line.trim().is_empty() {
                    continue;
                }
                let parts: Vec<&str> = line.split_whitespace().collect();
                if parts.len() >= 5 {
                    let addr_str = if v == "rs" { parts[0] } else { parts[1] };
                    if let Some(a) = parse_hex(addr_str) {
                        names.insert(a as u32, parts[4].to_string());
                    }
                }
            }
        }
        Ok(Common { v: v.to_string(), rom, allfuncs, datarefs, names })
    }
}

type Prev = Option<(String, String)>;
fn prev_is(p: &Prev, m: &str, o: &str) -> bool {
    matches!(p, Some((a, b)) if a == m && b == o)
}

pub struct Segment<'a> {
    pub c: &'a Common,
    pub cfg: &'a SegCfg,
    pub funcs: BTreeMap<u32, bool>,
    pub jumptables: BTreeMap<u32, Vec<u32>>,
    pub datalabels: HashSet<u32>,
    pub insns: HashMap<u32, (Insn, bool)>,
    pub literals: BTreeSet<u32>,
    pub labels: HashSet<u32>,
    pub externs: HashSet<u32>,
    pub raw: HashSet<u32>,
    pub raw_lits: HashSet<u32>,
}

impl<'a> Segment<'a> {
    pub fn new(c: &'a Common, cfg: &'a SegCfg) -> Segment<'a> {
        let mut funcs = BTreeMap::new();
        for (&a, &t) in &c.allfuncs {
            if cfg.start <= a && a < cfg.data_from {
                funcs.insert(a, t);
            }
        }
        for &e in &cfg.entries {
            funcs.entry(e).or_insert(cfg.thumb);
        }
        let mut jumptables = BTreeMap::new();
        for &(addr, count) in &cfg.jumptables {
            let mut t = Vec::new();
            for i in 0..count {
                let off = (addr - BASE + i * 4) as usize;
                t.push(u32::from_le_bytes(c.rom[off..off + 4].try_into().unwrap()));
            }
            jumptables.insert(addr, t);
        }
        Segment {
            c,
            cfg,
            funcs,
            jumptables,
            datalabels: HashSet::new(),
            insns: HashMap::new(),
            literals: BTreeSet::new(),
            labels: HashSet::new(),
            externs: HashSet::new(),
            raw: HashSet::new(),
            raw_lits: HashSet::new(),
        }
    }

    fn inside(&self, a: u32) -> bool {
        self.cfg.start <= a && a < self.cfg.data_from
    }

    fn decode(&self, a: u32, thumb_mode: bool) -> Result<Option<Insn>, String> {
        let off = (a - BASE) as usize;
        let rom = &self.c.rom;
        let sl = &rom[off..(off + 4).min(rom.len())];
        if !thumb_mode {
            return arm::decode(a, sl);
        }
        let insn = match thumb::decode(a, sl) {
            Some(i) => i,
            None => return Ok(None),
        };
        if insn.size == 4 && insn.mnem != "bl" {
            return Ok(None);
        }
        let hw = u16::from_le_bytes([rom[off], rom[off + 1]]);
        if hw & 0xFFC0 == 0x0800 {
            return Ok(None);
        }
        let (m, ops) = (insn.mnem.as_str(), insn.ops.as_str());
        if m == "bkpt" || m == "udf" {
            return Ok(None);
        }
        if m == "cmp" && (ops.contains("pc") || ops.contains("sp")) {
            return Ok(None);
        }
        if m == "stm" && ops.contains('!') && ops.contains('{') {
            let base_r = ops.split('!').next().unwrap().trim();
            let inner = ops.split('{').nth(1).unwrap().trim_end_matches('}');
            let rl: Vec<&str> = inner.split(',').map(|x| x.trim()).collect();
            if rl.contains(&base_r) && rl[0] != base_r {
                return Ok(None);
            }
        }
        Ok(Some(insn))
    }

    fn note_refs(&mut self, insn: &Insn, thumb_mode: bool) {
        let (m, ops) = (insn.mnem.as_str(), insn.ops.as_str());
        if is_branch(m) {
            let t = match target(ops) {
                Some(t) => t,
                None => return,
            };
            if self.cfg.start <= t && t < self.cfg.end {
                self.labels.insert(t);
            } else {
                self.externs.insert(t);
            }
        } else if m == "ldr" && ops.contains("[pc") {
            let imm = target(ops.trim_end_matches(']')).unwrap_or(0);
            let lit = ((insn.addr + if thumb_mode { 4 } else { 8 }) & !3).wrapping_add(imm);
            if self.cfg.start <= lit && lit < self.cfg.end {
                self.literals.insert(lit);
                self.labels.insert(lit);
            }
        }
    }

    pub fn classify(&mut self) -> Result<(), String> {
        let cfg = self.cfg;
        if cfg.linear {
            let mut a = cfg.start;
            while a < cfg.data_from {
                let insn = match self.decode(a, cfg.thumb)? {
                    Some(i) => i,
                    None => break,
                };
                self.note_refs(&insn, cfg.thumb);
                let sz = insn.size;
                self.insns.insert(a, (insn, cfg.thumb));
                a += sz;
            }
            return Ok(());
        }
        let mut jt_targets: BTreeSet<u32> = BTreeSet::new();
        let jts: Vec<(u32, Vec<u32>)> = self.jumptables.iter().map(|(k, v)| (*k, v.clone())).collect();
        for (jt_addr, targets) in &jts {
            self.labels.insert(*jt_addr);
            for &t in targets {
                self.labels.insert(t);
                jt_targets.insert(t);
            }
        }
        let arm_starts: Vec<u32> = cfg.arm_ranges.iter().map(|r| r.0).collect();

        let funcs: Vec<(u32, bool)> = self.funcs.iter().map(|(a, t)| (*a, *t)).collect();
        for (f, thumb_mode) in funcs {
            let mut work = vec![f];
            let mut seen: HashSet<u32> = HashSet::new();
            while let Some(mut a) = work.pop() {
                let mut prev: Prev = None;
                while self.inside(a) && !seen.contains(&a) {
                    let insn = match self.decode(a, thumb_mode)? {
                        Some(i) if !self.literals.contains(&a) => i,
                        _ => break,
                    };
                    seen.insert(a);
                    self.note_refs(&insn, thumb_mode);
                    let (m, ops) = (insn.mnem.clone(), insn.ops.clone());
                    let sz = insn.size;
                    self.insns.insert(a, (insn, thumb_mode));
                    if m == "b" || is_cond_branch(&m) {
                        if let Some(t) = target(&ops) {
                            if self.inside(t) && !seen.contains(&t) {
                                work.push(t);
                            }
                        }
                        if m == "b" {
                            break;
                        }
                    } else if m == "bx" && prev_is(&prev, "mov", "lr, pc") {
                        // call through a register: returns here
                    } else if m == "bx" && matches!(&prev, Some((p, _)) if p == "adr") && arm_starts.contains(&(a + sz)) {
                        // Thumb-to-ARM inline switch
                    } else if m == "bx"
                        || (m == "pop" && ops.contains("pc"))
                        || ((m == "mov" || m == "add" || m == "ldr") && ops.starts_with("pc"))
                    {
                        break;
                    }
                    prev = Some((m, ops));
                    a += sz;
                    for &(s, e) in &cfg.arm_ranges {
                        if a == s {
                            a = e;
                            break;
                        }
                    }
                }
            }
            // trailing alignment nop on 2-byte bx trampolines
            if let Some((i0, _)) = self.insns.get(&f) {
                if i0.mnem == "bx" && !self.insns.contains_key(&(f + 2)) && f + 2 < cfg.data_from {
                    let o = (f + 2 - BASE) as usize;
                    if u16::from_le_bytes([self.c.rom[o], self.c.rom[o + 1]]) == 0x46C0 {
                        if let Some(n) = self.decode(f + 2, thumb_mode)? {
                            self.insns.insert(f + 2, (n, thumb_mode));
                        }
                    }
                }
            }
        }

        // Trace jump table targets within this segment
        let mut work: Vec<u32> = jt_targets.iter().copied().collect();
        while let Some(mut a) = work.pop() {
            let mut prev: Prev = None;
            let thumb_mode = cfg.thumb;
            while self.inside(a) && !self.insns.contains_key(&a) {
                let insn = match self.decode(a, thumb_mode)? {
                    Some(i) if !self.literals.contains(&a) => i,
                    _ => break,
                };
                self.note_refs(&insn, thumb_mode);
                let (m, ops) = (insn.mnem.clone(), insn.ops.clone());
                let sz = insn.size;
                self.insns.insert(a, (insn, thumb_mode));
                if m == "b" || is_cond_branch(&m) {
                    if let Some(t) = target(&ops) {
                        if self.inside(t) {
                            work.push(t);
                        }
                    }
                    if m == "b" {
                        break;
                    }
                } else if m == "bx" && prev_is(&prev, "mov", "lr, pc") {
                } else if m == "bx"
                    || (m == "pop" && ops.contains("pc"))
                    || ((m == "mov" || m == "add" || m == "ldr") && ops.starts_with("pc"))
                {
                    break;
                }
                prev = Some((m, ops));
                a += sz;
            }
        }
        // Linearly decode explicit ARM ranges
        for &(arm_s, arm_e) in &cfg.arm_ranges {
            let mut a = arm_s;
            while a < arm_e {
                let insn = match self.decode(a, false)? {
                    Some(i) => i,
                    None => break,
                };
                self.note_refs(&insn, false);
                let is_bx = insn.mnem == "bx";
                let sz = insn.size;
                self.insns.insert(a, (insn, false));
                if is_bx && a + 4 == arm_e && self.inside(arm_e) {
                    let mut work = vec![arm_e];
                    let mut seen_cont: HashSet<u32> = HashSet::new();
                    while let Some(mut ca) = work.pop() {
                        let mut cprev: Prev = None;
                        while self.inside(ca) && !seen_cont.contains(&ca) && !self.insns.contains_key(&ca) {
                            if cfg.arm_ranges.iter().any(|&(rs, re)| rs <= ca && ca < re) {
                                break;
                            }
                            let cinsn = match self.decode(ca, true)? {
                                Some(i) if !self.literals.contains(&ca) => i,
                                _ => break,
                            };
                            seen_cont.insert(ca);
                            self.note_refs(&cinsn, true);
                            let (cm, cops) = (cinsn.mnem.clone(), cinsn.ops.clone());
                            let csz = cinsn.size;
                            self.insns.insert(ca, (cinsn, true));
                            if cm == "b" || is_cond_branch(&cm) {
                                if let Some(ct) = target(&cops) {
                                    if self.inside(ct) && !seen_cont.contains(&ct) {
                                        work.push(ct);
                                    }
                                }
                                if cm == "b" {
                                    break;
                                }
                            } else if cm == "bx" && prev_is(&cprev, "mov", "lr, pc") {
                            } else if cm == "bx"
                                || (cm == "pop" && cops.contains("pc"))
                                || ((cm == "mov" || cm == "add" || cm == "ldr") && cops.starts_with("pc"))
                            {
                                break;
                            }
                            cprev = Some((cm, cops));
                            ca += csz;
                        }
                    }
                }
                a += sz;
            }
        }
        // Drop instructions that overlap a literal (descent ran into a pool).
        let lits = &self.literals;
        self.insns.retain(|&a, (insn, _)| {
            let lo = a.saturating_sub(3);
            let hi = a + insn.size - 1;
            lits.range(lo..=hi).next().is_none()
        });
        self.place_datalabels();
        Ok(())
    }

    fn place_datalabels(&mut self) {
        let n = (self.cfg.end - self.cfg.start) as usize + 8;
        let mut covered = vec![false; n];
        for (&a, (insn, _)) in &self.insns {
            for x in a..a + insn.size {
                if x >= self.cfg.start {
                    let i = (x - self.cfg.start) as usize;
                    if i < n {
                        covered[i] = true;
                    }
                }
            }
        }
        let mut dl = HashSet::new();
        for &d in &self.c.datarefs {
            if d >= self.cfg.start as u64 && d < self.cfg.end as u64 && !covered[(d as u32 - self.cfg.start) as usize] {
                dl.insert(d as u32);
            }
        }
        for &d in &dl {
            self.labels.insert(d);
        }
        self.datalabels = dl;
    }

    fn name_comment(&self, a: u32) -> String {
        match self.c.names.get(&a) {
            Some(n) => format!("   @ {n}"),
            None => String::new(),
        }
    }

    fn label_for(&self, a: u32) -> String {
        if self.funcs.contains_key(&a) {
            fname(a)
        } else {
            lname(a)
        }
    }

    fn raw_line(&self, a: u32, size: u32, comment: &str) -> String {
        let off = (a - BASE) as usize;
        let b = &self.c.rom[off..off + size as usize];
        let is_arm = !self.insns.get(&a).map(|x| x.1).unwrap_or(true);
        if size == 4 && is_arm {
            return format!("    .word 0x{:08X}   @ {}", u32::from_le_bytes(b.try_into().unwrap()), comment);
        }
        let hws: Vec<String> = b.chunks(2).map(|c| format!("0x{:04X}", u16::from_le_bytes([c[0], c[1]]))).collect();
        format!("    .hword {}   @ {}", hws.join(", "), comment)
    }

    fn render(&self, a: u32, insn: &Insn, thumb_mode: bool) -> String {
        let (m, ops) = (insn.mnem.as_str(), insn.ops.as_str());
        let comment = format!("{m} {ops}");
        let raw = self.raw_line(a, insn.size, comment.trim_end());
        if self.raw.contains(&a) {
            return raw;
        }
        let cfg = self.cfg;
        if is_branch(m) {
            let t = match target(ops) {
                Some(t) => t,
                None => return raw,
            };
            if cfg.start <= t && t < cfg.end {
                if !self.insns.contains_key(&t) {
                    return raw;
                }
                return format!("    {m} {}", self.label_for(t));
            }
            if m != "bl" || self.c.allfuncs.get(&t) != Some(&thumb_mode) {
                return raw;
            }
            return format!("    {m} {}{}", fname(t), self.name_comment(t));
        }
        if m == "ldr" && ops.contains("[pc") {
            let imm = target(ops.trim_end_matches(']')).unwrap_or(0);
            let lit = ((a + if thumb_mode { 4 } else { 8 }) & !3).wrapping_add(imm);
            if self.literals.contains(&lit) {
                let reg = ops.split(',').next().unwrap();
                return format!("    ldr {reg}, {}", lname(lit));
            }
            return raw;
        }
        if (ops.contains("pc") && (m == "add" || m == "adr" || m == "sub")) || m == "adr" {
            return raw;
        }
        if thumb_mode && m == "add" {
            let o: Vec<&str> = ops.split(',').map(|x| x.trim()).collect();
            if o.len() == 3 && !o[2].starts_with('#') {
                if o[0] == o[2] {
                    return format!("    add {}, {}", o[0], o[1]);
                }
                if o[0] == o[1] {
                    return format!("    add {}, {}", o[0], o[2]);
                }
            }
        }
        format!("    {m} {ops}").trim_end().to_string()
    }

    fn sym_word(&self, w: u32) -> String {
        if (BASE..BASE + 0x12_0000).contains(&w) {
            return format!("dat_{w:08X}");
        }
        if (0x0812_0000..0x0880_0000).contains(&w) {
            return format!("dat_{w:08X}");
        }
        if (0x8812_0000..0x8880_0000).contains(&w) {
            return format!("dat_{:08X} + 0x80000000", w & 0x7FFF_FFFF);
        }
        format!("0x{w:08X}")
    }

    fn func_sym(&self, w: u32) -> Option<String> {
        let target = w & !1;
        let thumb_bit = w & 1 == 1;
        if self.c.allfuncs.get(&target) == Some(&thumb_bit) && (BASE..BASE + 0x12_0000).contains(&target) {
            return Some(format!("{}{}", fname(target), self.name_comment(target)));
        }
        None
    }

    fn literal_value(&self, a: u32, w: u32) -> String {
        if self.literals.contains(&a) && !self.raw_lits.contains(&a) {
            if let Some(s) = self.func_sym(w) {
                return s;
            }
            if self.c.datarefs.contains(&(w as u64)) {
                return format!("dat_{w:08X}{}", self.name_comment(w));
            }
        }
        if !self.raw_lits.contains(&a) {
            return self.sym_word(w);
        }
        format!("0x{w:08X}")
    }

    fn table_word(&self, w: u32) -> String {
        if let Some(s) = self.func_sym(w) {
            return s;
        }
        if self.c.datarefs.contains(&(w as u64)) {
            return format!("dat_{w:08X}{}", self.name_comment(w));
        }
        self.sym_word(w)
    }

    fn find_data_table(&self, a: u32) -> Option<&DataTable> {
        self.cfg.data_tables.iter().find(|t| t.start <= a && a < t.end)
    }

    fn rd32(&self, a: u32) -> u32 {
        let o = (a - BASE) as usize;
        u32::from_le_bytes(self.c.rom[o..o + 4].try_into().unwrap())
    }
    fn rd16(&self, a: u32) -> u16 {
        let o = (a - BASE) as usize;
        u16::from_le_bytes(self.c.rom[o..o + 2].try_into().unwrap())
    }

    fn data_table_chunk(&self, mut a: u32, end: u32, t: &DataTable, lines: &mut Vec<String>, line_of: &mut HashMap<u32, usize>) -> u32 {
        match t.fmt.as_str() {
            "word" => {
                while a + 4 <= end && a % 4 == 0 {
                    let w = self.rd32(a);
                    lines.push(format!("    .word {}", self.table_word(w)));
                    line_of.insert(a, lines.len());
                    a += 4;
                }
            }
            "hword" => {
                let cols = t.cols;
                while a + 2 <= end && a % 2 == 0 {
                    let n = cols.min(((end - a) / 2) as usize);
                    let vals: Vec<String> = (0..n).map(|i| format!("0x{:04X}", self.rd16(a + 2 * i as u32))).collect();
                    lines.push(format!("    .hword {}", vals.join(", ")));
                    line_of.insert(a, lines.len());
                    a += (n * 2) as u32;
                }
            }
            "record" => {
                let f = t.fields.as_bytes();
                let rec_sz: u32 = f.iter().map(|&c| if c == b'w' || c == b'u' { 4 } else if c == b'h' { 2 } else { 1 }).sum();
                while a + rec_sz <= end {
                    let mut i = 0;
                    while i < f.len() {
                        match f[i] {
                            b'w' => {
                                let w = self.rd32(a);
                                lines.push(format!("    .word {}", self.table_word(w)));
                                line_of.insert(a, lines.len());
                                a += 4;
                                i += 1;
                            }
                            b'u' => {
                                lines.push(format!("    .word 0x{:08X}", self.rd32(a)));
                                line_of.insert(a, lines.len());
                                a += 4;
                                i += 1;
                            }
                            b'h' => {
                                let mut j = i;
                                while j < f.len() && f[j] == b'h' {
                                    j += 1;
                                }
                                let n = j - i;
                                let vals: Vec<String> = (0..n).map(|k| format!("0x{:04X}", self.rd16(a + 2 * k as u32))).collect();
                                lines.push(format!("    .hword {}", vals.join(", ")));
                                line_of.insert(a, lines.len());
                                a += (n * 2) as u32;
                                i = j;
                            }
                            b'b' => {
                                let mut j = i;
                                while j < f.len() && f[j] == b'b' {
                                    j += 1;
                                }
                                let n = j - i;
                                let o = (a - BASE) as usize;
                                let vals: Vec<String> = self.c.rom[o..o + n].iter().map(|v| format!("0x{v:02X}")).collect();
                                lines.push(format!("    .byte {}", vals.join(", ")));
                                line_of.insert(a, lines.len());
                                a += n as u32;
                                i = j;
                            }
                            _ => {
                                // disasm.py would loop forever on an unknown field char
                                eprintln!("data_table: unknown record field {:?}", f[i] as char);
                                std::process::exit(1);
                            }
                        }
                    }
                }
            }
            _ => {}
        }
        a
    }

    pub fn emit(&self) -> (String, HashMap<u32, usize>) {
        let cfg = self.cfg;
        let mut lines: Vec<String> = vec![
            format!("@ {}: 0x{:08X}-0x{:08X} ({})", cfg.name, cfg.start, cfg.end, self.c.v.to_uppercase()),
            "@ GENERATED by tools/disasm.py, then verified byte-identical.".to_string(),
            String::new(),
            format!("    .set SEG_BM_DELTA, 0x{:X}   @ Blue Moon = RS + this, inside this segment", cfg.bm_delta),
            String::new(),
        ];
        let mut line_of: HashMap<u32, usize> = HashMap::new();
        let mut mode: Option<bool> = None;
        let mut a = cfg.start;
        while a < cfg.end {
            if let Some((insn, thumb_mode)) = self.insns.get(&a) {
                let thumb_mode = *thumb_mode;
                if mode != Some(thumb_mode) {
                    lines.push(if thumb_mode { "    .thumb" } else { "    .arm" }.to_string());
                    mode = Some(thumb_mode);
                }
                if self.funcs.contains_key(&a) {
                    let n = fname(a);
                    lines.push(String::new());
                    lines.push(format!("    .global {n}"));
                    if thumb_mode {
                        lines.push("    .thumb_func".to_string());
                    }
                    lines.push(format!("{n}:{}", self.name_comment(a)));
                } else if self.labels.contains(&a) {
                    lines.push(format!("{}:", lname(a)));
                }
                lines.push(self.render(a, insn, thumb_mode));
                line_of.insert(a, lines.len());
                a += insn.size;
                continue;
            }
            // data
            if self.datalabels.contains(&a) {
                lines.push(format!("    .global dat_{a:08X}"));
                lines.push(format!("dat_{a:08X}:{}", self.name_comment(a)));
            }
            if self.labels.contains(&a) && (self.literals.contains(&a) || !self.datalabels.contains(&a)) {
                lines.push(format!("{}:", lname(a)));
            }
            if let Some(entries) = self.jumptables.get(&a) {
                for &t in entries {
                    lines.push(format!("    .word {}{}", lname(t), self.name_comment(t)));
                    line_of.insert(a, lines.len());
                    a += 4;
                }
                continue;
            }
            let mut run_end = a + 1;
            while run_end < cfg.end && !self.insns.contains_key(&run_end) && !self.labels.contains(&run_end) {
                run_end += 1;
            }
            if let Some(dt) = self.find_data_table(a) {
                let chunk_end = run_end.min(dt.end);
                let new_a = self.data_table_chunk(a, chunk_end, dt, &mut lines, &mut line_of);
                if new_a > a {
                    a = new_a;
                    continue;
                }
            }
            for t in &cfg.data_tables {
                if a < t.start && t.start < run_end {
                    run_end = t.start;
                    break;
                }
            }
            if !self.literals.contains(&a) && run_end - a >= 8 {
                lines.push(format!("    incrom 0x{:X}, 0x{:X}", a - BASE, run_end - a));
                a = run_end;
                continue;
            }
            if a % 4 == 0 && a + 4 <= cfg.end && !(a + 1..a + 4).any(|x| self.insns.contains_key(&x)) {
                let w = self.rd32(a);
                lines.push(format!("    .word {}", self.literal_value(a, w)));
                line_of.insert(a, lines.len());
                a += 4;
            } else if a % 2 == 0 && a + 2 <= cfg.end && !self.insns.contains_key(&(a + 1)) {
                lines.push(format!("    .hword 0x{:04X}", self.rd16(a)));
                a += 2;
            } else {
                lines.push(format!("    .byte 0x{:02X}", self.c.rom[(a - BASE) as usize]));
                a += 1;
            }
        }
        lines.push(String::new());
        (lines.join("\n"), line_of)
    }
}
