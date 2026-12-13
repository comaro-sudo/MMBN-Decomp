/// GBA BIOS LZ77 (type 0x10) decompressor & compressor.

pub fn decompress(src: &[u8]) -> Result<(Vec<u8>, usize), String> {
    if src.len() < 4 || src[0] != 0x10 {
        return Err("missing GBA LZ77 0x10 header".to_string());
    }
    let out_len = (src[1] as usize) | ((src[2] as usize) << 8) | ((src[3] as usize) << 16);
    let mut out = Vec::with_capacity(out_len);
    let mut pos = 4usize;

    while out.len() < out_len {
        if pos >= src.len() {
            return Err("unexpected EOF in LZ77 flags".to_string());
        }
        let flags = src[pos];
        pos += 1;
        for bit in (0..8).rev() {
            if out.len() >= out_len {
                break;
            }
            if ((flags >> bit) & 1) == 0 {
                if pos >= src.len() {
                    return Err("unexpected EOF in LZ77 literal".to_string());
                }
                out.push(src[pos]);
                pos += 1;
            } else {
                if pos + 2 > src.len() {
                    return Err("unexpected EOF in LZ77 backreference".to_string());
                }
                let b1 = src[pos] as usize;
                let b2 = src[pos + 1] as usize;
                pos += 2;
                let length = ((b1 >> 4) & 0xF) + 3;
                let disp = (((b1 & 0xF) << 8) | b2) + 1;
                if disp > out.len() {
                    return Err(format!("invalid LZ77 disp {disp} at output pos {}", out.len()));
                }
                for _ in 0..length {
                    let b = out[out.len() - disp];
                    out.push(b);
                    if out.len() >= out_len {
                        break;
                    }
                }
            }
        }
    }
    Ok((out, pos))
}

pub fn compress(raw: &[u8]) -> Vec<u8> {
    let len = raw.len();
    let mut out = Vec::with_capacity(len + 16);
    out.push(0x10);
    out.push((len & 0xFF) as u8);
    out.push(((len >> 8) & 0xFF) as u8);
    out.push(((len >> 16) & 0xFF) as u8);

    let mut pos = 0usize;
    while pos < len {
        let flag_idx = out.len();
        out.push(0u8);
        let mut flags = 0u8;
        for bit in (0..8).rev() {
            if pos >= len {
                break;
            }
            // Search sliding window (up to 4096 bytes back, match len 3..=18).
            let win_start = pos.saturating_sub(4096);
            let max_len = (len - pos).min(18);
            let mut best_len = 0usize;
            let mut best_disp = 0usize;
            if max_len >= 3 {
                let mut cand = pos;
                while cand > win_start {
                    cand -= 1;
                    if raw[cand] == raw[pos] {
                        let mut m = 1usize;
                        while m < max_len && raw[cand + m] == raw[pos + m] {
                            m += 1;
                        }
                        if m > best_len {
                            best_len = m;
                            best_disp = pos - cand;
                            if best_len == max_len {
                                break;
                            }
                        }
                    }
                }
            }
            if best_len >= 3 {
                flags |= 1 << bit;
                let disp_m1 = best_disp - 1;
                let b1 = (((best_len - 3) as u8) << 4) | (((disp_m1 >> 8) & 0xF) as u8);
                let b2 = (disp_m1 & 0xFF) as u8;
                out.push(b1);
                out.push(b2);
                pos += best_len;
            } else {
                out.push(raw[pos]);
                pos += 1;
            }
        }
        out[flag_idx] = flags;
    }
    // GBA 4-byte alignment padding
    while (out.len() & 3) != 0 {
        out.push(0);
    }
    out
}
