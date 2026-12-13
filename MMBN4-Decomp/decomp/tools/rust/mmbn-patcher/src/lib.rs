const fn make_crc_table() -> [u32; 256] {
    let mut t = [0u32; 256];
    let mut n = 0;
    while n < 256 {
        let mut c = n as u32;
        let mut k = 0;
        while k < 8 {
            c = if c & 1 != 0 { 0xEDB8_8320 ^ (c >> 1) } else { c >> 1 };
            k += 1;
        }
        t[n] = c;
        n += 1;
    }
    t
}
static CRC_TABLE: [u32; 256] = make_crc_table();

pub fn crc32(data: &[u8]) -> u32 {
    let mut crc = 0xFFFF_FFFFu32;
    for &b in data {
        crc = CRC_TABLE[((crc ^ b as u32) & 0xFF) as usize] ^ (crc >> 8);
    }
    !crc
}

fn encode_vlq(mut n: u64, out: &mut Vec<u8>) {
    loop {
        let x = (n & 0x7F) as u8;
        n >>= 7;
        if n == 0 {
            out.push(0x80 | x);
            break;
        }
        out.push(x);
        n -= 1;
    }
}

fn decode_vlq(data: &[u8], pos: &mut usize) -> Result<u64, String> {
    let mut val = 0u64;
    let mut shift = 1u64;
    loop {
        if *pos >= data.len() {
            return Err("unexpected EOF in BPS VLQ".to_string());
        }
        let b = data[*pos];
        *pos += 1;
        val = val
            .checked_add(((b & 0x7F) as u64).saturating_mul(shift))
            .ok_or_else(|| "BPS VLQ overflow".to_string())?;
        if (b & 0x80) != 0 {
            return Ok(val);
        }
        shift = shift.checked_shl(7).ok_or_else(|| "BPS VLQ shift overflow".to_string())?;
        val = val.checked_add(shift).ok_or_else(|| "BPS VLQ add overflow".to_string())?;
    }
}

#[derive(Debug, Default)]
pub struct BpsInfo {
    pub source_size: u64,
    pub target_size: u64,
    pub metadata: String,
    pub source_reads: usize,
    pub target_reads: usize,
    pub source_copies: usize,
    pub target_copies: usize,
    pub literal_bytes: usize,
    pub source_crc: u32,
    pub target_crc: u32,
    pub patch_crc: u32,
}

pub fn inspect_bps(patch: &[u8]) -> Result<BpsInfo, String> {
    if patch.len() < 16 || &patch[0..4] != b"BPS1" {
        return Err("not a valid BPS1 patch".to_string());
    }
    let body_end = patch.len() - 12;
    let source_crc = u32::from_le_bytes(patch[body_end..body_end + 4].try_into().unwrap());
    let target_crc = u32::from_le_bytes(patch[body_end + 4..body_end + 8].try_into().unwrap());
    let patch_crc = u32::from_le_bytes(patch[body_end + 8..body_end + 12].try_into().unwrap());
    let actual_patch_crc = crc32(&patch[..patch.len() - 4]);
    if actual_patch_crc != patch_crc {
        return Err(format!(
            "patch CRC32 mismatch: expected 0x{patch_crc:08X}, got 0x{actual_patch_crc:08X}"
        ));
    }

    let mut pos = 4usize;
    let source_size = decode_vlq(patch, &mut pos)?;
    let target_size = decode_vlq(patch, &mut pos)?;
    let meta_size = decode_vlq(patch, &mut pos)? as usize;
    if pos + meta_size > body_end {
        return Err("BPS metadata exceeds patch size".to_string());
    }
    let metadata = String::from_utf8_lossy(&patch[pos..pos + meta_size]).to_string();
    pos += meta_size;

    let mut info = BpsInfo {
        source_size,
        target_size,
        metadata,
        source_crc,
        target_crc,
        patch_crc,
        ..Default::default()
    };

    while pos < body_end {
        let cmd = decode_vlq(patch, &mut pos)?;
        let action = cmd & 3;
        let len = ((cmd >> 2) + 1) as usize;
        match action {
            0 => info.source_reads += 1,
            1 => {
                info.target_reads += 1;
                info.literal_bytes += len;
                pos = pos.checked_add(len).ok_or_else(|| "overflow".to_string())?;
                if pos > body_end {
                    return Err("TargetRead exceeds patch body".to_string());
                }
            }
            2 => {
                info.source_copies += 1;
                let _ = decode_vlq(patch, &mut pos)?;
            }
            3 => {
                info.target_copies += 1;
                let _ = decode_vlq(patch, &mut pos)?;
            }
            _ => unreachable!(),
        }
    }
    Ok(info)
}

pub fn apply_bps(source: &[u8], patch: &[u8]) -> Result<Vec<u8>, String> {
    if patch.len() < 16 || &patch[0..4] != b"BPS1" {
        return Err("not a valid BPS1 patch".to_string());
    }
    let body_end = patch.len() - 12;
    let expected_src_crc = u32::from_le_bytes(patch[body_end..body_end + 4].try_into().unwrap());
    let expected_tgt_crc = u32::from_le_bytes(patch[body_end + 4..body_end + 8].try_into().unwrap());
    let expected_pat_crc = u32::from_le_bytes(patch[body_end + 8..body_end + 12].try_into().unwrap());

    let actual_pat_crc = crc32(&patch[..patch.len() - 4]);
    if actual_pat_crc != expected_pat_crc {
        return Err(format!(
            "patch CRC32 mismatch: expected 0x{expected_pat_crc:08X}, got 0x{actual_pat_crc:08X}"
        ));
    }
    let actual_src_crc = crc32(source);
    if actual_src_crc != expected_src_crc {
        return Err(format!(
            "source ROM CRC32 mismatch: expected 0x{expected_src_crc:08X}, got 0x{actual_src_crc:08X}"
        ));
    }

    let mut pos = 4usize;
    let src_size = decode_vlq(patch, &mut pos)? as usize;
    let tgt_size = decode_vlq(patch, &mut pos)? as usize;
    if source.len() != src_size {
        return Err(format!(
            "source size mismatch: expected {src_size}, got {}",
            source.len()
        ));
    }
    let meta_size = decode_vlq(patch, &mut pos)? as usize;
    pos += meta_size;

    let mut target = Vec::with_capacity(tgt_size);
    let mut src_rel: isize = 0;
    let mut tgt_rel: isize = 0;

    while pos < body_end {
        let cmd = decode_vlq(patch, &mut pos)?;
        let action = cmd & 3;
        let len = ((cmd >> 2) + 1) as usize;
        match action {
            0 => {
                // SourceRead
                let start = target.len();
                if start + len > source.len() {
                    return Err("SourceRead out of bounds".to_string());
                }
                target.extend_from_slice(&source[start..start + len]);
            }
            1 => {
                // TargetRead
                if pos + len > body_end {
                    return Err("TargetRead out of bounds".to_string());
                }
                target.extend_from_slice(&patch[pos..pos + len]);
                pos += len;
            }
            2 => {
                // SourceCopy
                let d = decode_vlq(patch, &mut pos)?;
                let delta = (d >> 1) as isize;
                src_rel += if (d & 1) != 0 { -delta } else { delta };
                if src_rel < 0 || (src_rel as usize) + len > source.len() {
                    return Err("SourceCopy out of bounds".to_string());
                }
                let s = src_rel as usize;
                target.extend_from_slice(&source[s..s + len]);
                src_rel += len as isize;
            }
            3 => {
                // TargetCopy (byte-by-byte to support overlap RLE)
                let d = decode_vlq(patch, &mut pos)?;
                let delta = (d >> 1) as isize;
                tgt_rel += if (d & 1) != 0 { -delta } else { delta };
                if tgt_rel < 0 {
                    return Err("TargetCopy negative offset".to_string());
                }
                for _ in 0..len {
                    let idx = tgt_rel as usize;
                    if idx >= target.len() {
                        return Err("TargetCopy out of bounds".to_string());
                    }
                    let b = target[idx];
                    target.push(b);
                    tgt_rel += 1;
                }
            }
            _ => unreachable!(),
        }
    }

    if target.len() != tgt_size {
        return Err(format!(
            "target size mismatch: expected {tgt_size}, got {}",
            target.len()
        ));
    }
    let actual_tgt_crc = crc32(&target);
    if actual_tgt_crc != expected_tgt_crc {
        return Err(format!(
            "target CRC32 mismatch: expected 0x{expected_tgt_crc:08X}, got 0x{actual_tgt_crc:08X}"
        ));
    }
    Ok(target)
}

/// Fast linear BPS encoder (emits SourceRead for matching spans and TargetRead for diffs).
pub fn create_bps(source: &[u8], target: &[u8], metadata: &str) -> Vec<u8> {
    let mut out = Vec::new();
    out.extend_from_slice(b"BPS1");
    encode_vlq(source.len() as u64, &mut out);
    encode_vlq(target.len() as u64, &mut out);
    encode_vlq(metadata.len() as u64, &mut out);
    out.extend_from_slice(metadata.as_bytes());

    let mut i = 0usize;
    while i < target.len() {
        // Count matching SourceRead bytes at the same offset.
        let mut same = 0usize;
        while i + same < target.len()
            && i + same < source.len()
            && target[i + same] == source[i + same]
        {
            same += 1;
        }
        if same > 0 {
            let cmd = (((same - 1) as u64) << 2) | 0;
            encode_vlq(cmd, &mut out);
            i += same;
            continue;
        }
        // Accumulate differing bytes until a run of >= 4 matching bytes (or EOF).
        let diff_start = i;
        while i < target.len() {
            let mut look = 0usize;
            while look < 4
                && i + look < target.len()
                && i + look < source.len()
                && target[i + look] == source[i + look]
            {
                look += 1;
            }
            if look == 4 {
                break;
            }
            i += 1;
        }
        let diff_len = i - diff_start;
        let cmd = (((diff_len - 1) as u64) << 2) | 1;
        encode_vlq(cmd, &mut out);
        out.extend_from_slice(&target[diff_start..i]);
    }

    out.extend_from_slice(&crc32(source).to_le_bytes());
    out.extend_from_slice(&crc32(target).to_le_bytes());
    let pat_crc = crc32(&out);
    out.extend_from_slice(&pat_crc.to_le_bytes());
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_crc32_standard_vector() {
        assert_eq!(crc32(b"123456789"), 0xCBF4_3926);
    }

    #[test]
    fn test_vlq_roundtrip() {
        for &v in &[0u64, 1, 127, 128, 255, 16384, 1_000_000] {
            let mut buf = Vec::new();
            encode_vlq(v, &mut buf);
            let mut pos = 0;
            assert_eq!(decode_vlq(&buf, &mut pos).unwrap(), v);
            assert_eq!(pos, buf.len());
        }
    }

    #[test]
    fn test_bps_create_apply_roundtrip() {
        let mut src = vec![0u8; 4096];
        for (i, b) in src.iter_mut().enumerate() {
            *b = ((i * 73 + 11) & 0xFF) as u8;
        }
        let mut tgt = src.clone();
        tgt[100..120].copy_from_slice(&[0xDE; 20]);
        tgt.extend_from_slice(b"VIOLET-ECLIPSE-TAIL");

        let patch = create_bps(&src, &tgt, "unit-test");
        let info = inspect_bps(&patch).unwrap();
        assert_eq!(info.source_size, src.len() as u64);
        assert_eq!(info.target_size, tgt.len() as u64);
        assert_eq!(info.metadata, "unit-test");

        let applied = apply_bps(&src, &patch).unwrap();
        assert_eq!(applied, tgt);
    }

    #[test]
    fn test_bps_bad_crc_rejected() {
        let src = b"hello world!".to_vec();
        let tgt = b"hello rust!!".to_vec();
        let mut patch = create_bps(&src, &tgt, "");
        patch[0] ^= 0xFF;
        assert!(apply_bps(&src, &patch).is_err());
    }
}
