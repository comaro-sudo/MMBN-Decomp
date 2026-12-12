//! mmbn-diff: fast frame-by-frame GBA memory differential verifier (Phase C-1 / R3).
//!
//! Compares EWRAM (256 KB), IWRAM (32 KB), PRAM (1 KB), VRAM (96 KB), and OAM (1 KB)
//! between a reference emulator run (mGBA running the matching ROM) and a hybrid C
//! port run, using u64-chunked scanning and configurable ignore-address ranges.

use std::fmt;
use std::io::{self, Read, Write};

pub const MBD1_MAGIC: &[u8; 4] = b"MBD1";

/// Canonical GBA memory regions tracked by the differential runner.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
#[repr(u8)]
pub enum Region {
    Ewram = 0,
    Iwram = 1,
    Pram = 2,
    Vram = 3,
    Oam = 4,
}

impl Region {
    pub const ALL: [Region; 5] = [
        Region::Ewram,
        Region::Iwram,
        Region::Pram,
        Region::Vram,
        Region::Oam,
    ];

    pub const fn name(self) -> &'static str {
        match self {
            Region::Ewram => "EWRAM",
            Region::Iwram => "IWRAM",
            Region::Pram => "PRAM",
            Region::Vram => "VRAM",
            Region::Oam => "OAM",
        }
    }

    pub const fn base_addr(self) -> u32 {
        match self {
            Region::Ewram => 0x0200_0000,
            Region::Iwram => 0x0300_0000,
            Region::Pram => 0x0500_0000,
            Region::Vram => 0x0600_0000,
            Region::Oam => 0x0700_0000,
        }
    }

    pub const fn size(self) -> usize {
        match self {
            Region::Ewram => 0x4_0000, // 256 KB
            Region::Iwram => 0x0_8000, // 32 KB
            Region::Pram => 0x0_0400,  // 1 KB
            Region::Vram => 0x1_8000,  // 96 KB
            Region::Oam => 0x0_0400,   // 1 KB
        }
    }

    pub const fn bit(self) -> u8 {
        1u8 << (self as u8)
    }

    pub fn from_name(s: &str) -> Option<Region> {
        match s.to_ascii_lowercase().as_str() {
            "ewram" => Some(Region::Ewram),
            "iwram" => Some(Region::Iwram),
            "pram" | "palette" => Some(Region::Pram),
            "vram" => Some(Region::Vram),
            "oam" => Some(Region::Oam),
            _ => None,
        }
    }
}

/// Half-open GBA address range `[start, end)` excluded from differential checks.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct IgnoreRange {
    pub start: u32,
    pub end: u32,
}

impl IgnoreRange {
    pub fn new(start: u32, end: u32) -> Result<Self, String> {
        if end <= start {
            return Err(format!(
                "invalid ignore range 0x{:08X}..0x{:08X} (end <= start)",
                start, end
            ));
        }
        Ok(Self { start, end })
    }

    /// Parses `0x02001000..0x02001010` or `0x02001000+0x10`.
    pub fn parse(spec: &str) -> Result<Self, String> {
        let s = spec.trim();
        if let Some((a, b)) = s.split_once("..") {
            let start = parse_hex_u32(a)?;
            let end = parse_hex_u32(b)?;
            return Self::new(start, end);
        }
        if let Some((a, len_s)) = s.split_once('+') {
            let start = parse_hex_u32(a)?;
            let len = parse_hex_u32(len_s)?;
            let end = start
                .checked_add(len)
                .ok_or_else(|| format!("ignore range overflow: {}", spec))?;
            return Self::new(start, end);
        }
        Err(format!(
            "invalid ignore range '{}' (expected 0xSTART..0xEND or 0xSTART+0xLEN)",
            spec
        ))
    }

    #[inline]
    pub fn contains(self, addr: u32) -> bool {
        addr >= self.start && addr < self.end
    }
}

pub fn parse_hex_u32(s: &str) -> Result<u32, String> {
    let t = s.trim();
    let (digits, radix) = if let Some(h) = t.strip_prefix("0x").or_else(|| t.strip_prefix("0X")) {
        (h, 16)
    } else {
        (t, 10)
    };
    u32::from_str_radix(digits, radix).map_err(|_| format!("invalid integer '{}'", s))
}

/// A single contiguous span of differing bytes within a GBA memory region.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct DiffSpan {
    pub region: Region,
    pub offset: usize,
    pub ref_bytes: Vec<u8>,
    pub dut_bytes: Vec<u8>,
}

impl DiffSpan {
    pub fn gba_addr(&self) -> u32 {
        self.region.base_addr() + self.offset as u32
    }
}

impl fmt::Display for DiffSpan {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(
            f,
            "{} 0x{:08X} ({} B): ref=",
            self.region.name(),
            self.gba_addr(),
            self.ref_bytes.len()
        )?;
        for b in self.ref_bytes.iter().take(16) {
            write!(f, "{:02X}", b)?;
        }
        if self.ref_bytes.len() > 16 {
            write!(f, "..")?;
        }
        write!(f, " dut=")?;
        for b in self.dut_bytes.iter().take(16) {
            write!(f, "{:02X}", b)?;
        }
        if self.dut_bytes.len() > 16 {
            write!(f, "..")?;
        }
        Ok(())
    }
}

/// Fast u64-chunked comparison of two equal-sized region buffers, respecting ignore ranges.
/// Coalesces adjacent differing bytes into `DiffSpan`s up to `max_spans`.
pub fn diff_region(
    region: Region,
    ref_buf: &[u8],
    dut_buf: &[u8],
    ignores: &[IgnoreRange],
    max_spans: usize,
) -> Result<(usize, Vec<DiffSpan>), String> {
    if ref_buf.len() != dut_buf.len() {
        return Err(format!(
            "{} size mismatch: ref={} B vs dut={} B",
            region.name(),
            ref_buf.len(),
            dut_buf.len()
        ));
    }

    let base = region.base_addr();
    let len = ref_buf.len();
    let mut diff_bytes = 0usize;
    let mut spans: Vec<DiffSpan> = Vec::new();

    // Filter ignore ranges relevant to this region to avoid scanning unrelated ranges.
    let region_end = base.saturating_add(len as u32);
    let local_ignores: Vec<IgnoreRange> = ignores
        .iter()
        .copied()
        .filter(|r| r.start < region_end && r.end > base)
        .collect();

    let is_ignored = |off: usize| -> bool {
        if local_ignores.is_empty() {
            return false;
        }
        let addr = base + off as u32;
        local_ignores.iter().any(|r| r.contains(addr))
    };

    let mut push_byte = |off: usize, rb: u8, db: u8| {
        diff_bytes += 1;
        if let Some(last) = spans.last_mut() {
            if last.offset + last.ref_bytes.len() == off {
                last.ref_bytes.push(rb);
                last.dut_bytes.push(db);
                return;
            }
        }
        if spans.len() < max_spans {
            spans.push(DiffSpan {
                region,
                offset: off,
                ref_bytes: vec![rb],
                dut_bytes: vec![db],
            });
        }
    };

    let mut i = 0usize;
    while i + 8 <= len {
        let rw = u64::from_ne_bytes(ref_buf[i..i + 8].try_into().unwrap());
        let dw = u64::from_ne_bytes(dut_buf[i..i + 8].try_into().unwrap());
        if rw != dw {
            for j in i..i + 8 {
                if ref_buf[j] != dut_buf[j] && !is_ignored(j) {
                    push_byte(j, ref_buf[j], dut_buf[j]);
                }
            }
        }
        i += 8;
    }
    while i < len {
        if ref_buf[i] != dut_buf[i] && !is_ignored(i) {
            push_byte(i, ref_buf[i], dut_buf[i]);
        }
        i += 1;
    }

    Ok((diff_bytes, spans))
}

/// A single captured frame in an `MBD1` differential stream.
#[derive(Debug, Clone)]
pub struct FrameSnapshot {
    pub frame: u32,
    pub regions: Vec<(Region, Vec<u8>)>,
}

impl FrameSnapshot {
    /// Writes a single frame record in `MBD1` format:
    /// `[u32 frame_le][u8 region_mask][raw bytes for each set bit in Region::ALL order]`
    pub fn write_record<W: Write>(&self, w: &mut W) -> io::Result<()> {
        let mut mask = 0u8;
        for (reg, _) in &self.regions {
            mask |= reg.bit();
        }
        w.write_all(&self.frame.to_le_bytes())?;
        w.write_all(&[mask])?;
        for reg in Region::ALL {
            if (mask & reg.bit()) != 0 {
                let data = self
                    .regions
                    .iter()
                    .find(|(r, _)| *r == reg)
                    .map(|(_, b)| b.as_slice())
                    .unwrap();
                if data.len() != reg.size() {
                    return Err(io::Error::new(
                        io::ErrorKind::InvalidInput,
                        format!("{} snapshot must be {} bytes", reg.name(), reg.size()),
                    ));
                }
                w.write_all(data)?;
            }
        }
        Ok(())
    }

    pub fn read_record<R: Read>(r: &mut R) -> io::Result<Option<Self>> {
        let mut hdr = [0u8; 5];
        match r.read_exact(&mut hdr) {
            Ok(()) => {}
            Err(e) if e.kind() == io::ErrorKind::UnexpectedEof => return Ok(None),
            Err(e) => return Err(e),
        }
        let frame = u32::from_le_bytes([hdr[0], hdr[1], hdr[2], hdr[3]]);
        let mask = hdr[4];
        let mut regions = Vec::new();
        for reg in Region::ALL {
            if (mask & reg.bit()) != 0 {
                let mut buf = vec![0u8; reg.size()];
                r.read_exact(&mut buf)?;
                regions.push((reg, buf));
            }
        }
        Ok(Some(Self { frame, regions }))
    }
}

/// Writes an `MBD1` multi-frame stream (4-byte magic + concatenated frame records).
pub fn write_stream<W: Write>(w: &mut W, frames: &[FrameSnapshot]) -> io::Result<()> {
    w.write_all(MBD1_MAGIC)?;
    for f in frames {
        f.write_record(w)?;
    }
    Ok(())
}

/// Summary of comparing two `MBD1` streams frame-by-frame.
#[derive(Debug, Clone)]
pub struct StreamDiffReport {
    pub frames_compared: usize,
    pub first_divergent_frame: Option<u32>,
    pub total_diff_bytes: usize,
    pub first_frame_spans: Vec<DiffSpan>,
}

pub fn diff_streams<R1: Read, R2: Read>(
    ref_r: &mut R1,
    dut_r: &mut R2,
    ignores: &[IgnoreRange],
    max_spans: usize,
    stop_on_first: bool,
) -> Result<StreamDiffReport, String> {
    let mut m1 = [0u8; 4];
    let mut m2 = [0u8; 4];
    ref_r
        .read_exact(&mut m1)
        .map_err(|e| format!("ref stream header: {}", e))?;
    dut_r
        .read_exact(&mut m2)
        .map_err(|e| format!("dut stream header: {}", e))?;
    if &m1 != MBD1_MAGIC || &m2 != MBD1_MAGIC {
        return Err("expected MBD1 stream magic in both inputs".to_string());
    }

    let mut report = StreamDiffReport {
        frames_compared: 0,
        first_divergent_frame: None,
        total_diff_bytes: 0,
        first_frame_spans: Vec::new(),
    };

    loop {
        let f1 = FrameSnapshot::read_record(ref_r).map_err(|e| format!("ref read: {}", e))?;
        let f2 = FrameSnapshot::read_record(dut_r).map_err(|e| format!("dut read: {}", e))?;
        match (f1, f2) {
            (None, None) => break,
            (Some(a), Some(b)) => {
                if a.frame != b.frame {
                    return Err(format!("frame index mismatch: ref={} vs dut={}", a.frame, b.frame));
                }
                report.frames_compared += 1;
                let mut frame_diffs = 0usize;
                let mut frame_spans = Vec::new();
                for (reg, rbuf) in &a.regions {
                    if let Some((_, dbuf)) = b.regions.iter().find(|(r, _)| r == reg) {
                        let rem = max_spans.saturating_sub(frame_spans.len());
                        let (cnt, spans) = diff_region(*reg, rbuf, dbuf, ignores, rem)?;
                        frame_diffs += cnt;
                        frame_spans.extend(spans);
                    }
                }
                if frame_diffs > 0 {
                    report.total_diff_bytes += frame_diffs;
                    if report.first_divergent_frame.is_none() {
                        report.first_divergent_frame = Some(a.frame);
                        report.first_frame_spans = frame_spans;
                    }
                    if stop_on_first {
                        break;
                    }
                }
            }
            _ => return Err("stream length mismatch (different number of frames)".to_string()),
        }
    }

    Ok(report)
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::io::Cursor;

    #[test]
    fn identical_ewram_reports_zero_diffs() {
        let a = vec![0x5Au8; Region::Ewram.size()];
        let b = a.clone();
        let (cnt, spans) = diff_region(Region::Ewram, &a, &b, &[], 16).unwrap();
        assert_eq!(cnt, 0);
        assert!(spans.is_empty());
    }

    #[test]
    fn detects_single_and_contiguous_byte_diffs_with_ignore_mask() {
        let a = vec![0u8; Region::Iwram.size()];
        let mut b = a.clone();
        // Diverge at 0x03000105..0x03000108 (3 bytes) and 0x03000200 (1 byte, ignored)
        b[0x105] = 0xAA;
        b[0x106] = 0xBB;
        b[0x107] = 0xCC;
        b[0x200] = 0xFF;

        let ign = IgnoreRange::parse("0x03000200+0x4").unwrap();
        let (cnt, spans) = diff_region(Region::Iwram, &a, &b, &[ign], 16).unwrap();
        assert_eq!(cnt, 3);
        assert_eq!(spans.len(), 1);
        assert_eq!(spans[0].gba_addr(), 0x0300_0105);
        assert_eq!(spans[0].dut_bytes, vec![0xAA, 0xBB, 0xCC]);
    }

    #[test]
    fn mbd1_stream_finds_first_divergent_frame() {
        let clean_oam = vec![0u8; Region::Oam.size()];
        let mut bad_oam = clean_oam.clone();
        bad_oam[42] = 0x7E;

        let ref_frames = vec![
            FrameSnapshot { frame: 0, regions: vec![(Region::Oam, clean_oam.clone())] },
            FrameSnapshot { frame: 1, regions: vec![(Region::Oam, clean_oam.clone())] },
        ];
        let dut_frames = vec![
            FrameSnapshot { frame: 0, regions: vec![(Region::Oam, clean_oam.clone())] },
            FrameSnapshot { frame: 1, regions: vec![(Region::Oam, bad_oam)] },
        ];

        let mut s1 = Vec::new();
        let mut s2 = Vec::new();
        write_stream(&mut s1, &ref_frames).unwrap();
        write_stream(&mut s2, &dut_frames).unwrap();

        let rep = diff_streams(&mut Cursor::new(s1), &mut Cursor::new(s2), &[], 8, true).unwrap();
        assert_eq!(rep.frames_compared, 2);
        assert_eq!(rep.first_divergent_frame, Some(1));
        assert_eq!(rep.total_diff_bytes, 1);
        assert_eq!(rep.first_frame_spans[0].gba_addr(), 0x0700_0000 + 42);
    }
}
