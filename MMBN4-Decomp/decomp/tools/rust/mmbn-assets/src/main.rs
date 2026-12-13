use std::env;
use std::fs;
use std::path::Path;
use std::process;

/// Pure-Rust FIPS 180-4 SHA-1.
fn sha1(data: &[u8]) -> [u8; 20] {
    let mut h0: u32 = 0x6745_2301;
    let mut h1: u32 = 0xEFCD_AB89;
    let mut h2: u32 = 0x98BA_DCFE;
    let mut h3: u32 = 0x1032_5476;
    let mut h4: u32 = 0xC3D2_E1F0;

    let bit_len = (data.len() as u64) * 8;
    let mut msg = data.to_vec();
    msg.push(0x80);
    while (msg.len() % 64) != 56 {
        msg.push(0);
    }
    msg.extend_from_slice(&bit_len.to_be_bytes());

    for chunk in msg.chunks_exact(64) {
        let mut w = [0u32; 80];
        for i in 0..16 {
            w[i] = u32::from_be_bytes(chunk[i * 4..i * 4 + 4].try_into().unwrap());
        }
        for i in 16..80 {
            w[i] = (w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16]).rotate_left(1);
        }
        let (mut a, mut b, mut c, mut d, mut e) = (h0, h1, h2, h3, h4);
        for (i, &wi) in w.iter().enumerate() {
            let (f, k) = match i {
                0..=19 => ((b & c) | ((!b) & d), 0x5A82_7999u32),
                20..=39 => (b ^ c ^ d, 0x6ED9_EBA1u32),
                40..=59 => ((b & c) | (b & d) | (c & d), 0x8F1B_BCDC),
                _ => (b ^ c ^ d, 0xCA62_C1D6),
            };
            let temp = a
                .rotate_left(5)
                .wrapping_add(f)
                .wrapping_add(e)
                .wrapping_add(k)
                .wrapping_add(wi);
            e = d;
            d = c;
            c = b.rotate_left(30);
            b = a;
            a = temp;
        }
        h0 = h0.wrapping_add(a);
        h1 = h1.wrapping_add(b);
        h2 = h2.wrapping_add(c);
        h3 = h3.wrapping_add(d);
        h4 = h4.wrapping_add(e);
    }

    let mut out = [0u8; 20];
    for (i, h) in [h0, h1, h2, h3, h4].iter().enumerate() {
        out[i * 4..i * 4 + 4].copy_from_slice(&h.to_be_bytes());
    }
    out
}

fn hex_sha1(digest: &[u8; 20]) -> String {
    let mut s = String::with_capacity(40);
    for b in digest {
        s.push_str(&format!("{b:02x}"));
    }
    s
}

/// Converts a 15-bit GBA BGR555 color to RGBA8888.
fn bgr555_to_rgba(c: u16, transparent: bool) -> [u8; 4] {
    if transparent {
        return [0, 0, 0, 0];
    }
    let r5 = (c & 0x1F) as u8;
    let g5 = ((c >> 5) & 0x1F) as u8;
    let b5 = ((c >> 10) & 0x1F) as u8;
    [(r5 << 3) | (r5 >> 2), (g5 << 3) | (g5 >> 2), (b5 << 3) | (b5 >> 2), 255]
}

fn decode_palette(pal_bytes: &[u8]) -> Vec<[u8; 4]> {
    let count = pal_bytes.len() / 2;
    let mut out = Vec::with_capacity(count);
    for i in 0..count {
        let c = u16::from_le_bytes([pal_bytes[i * 2], pal_bytes[i * 2 + 1]]);
        out.push(bgr555_to_rgba(c, i == 0));
    }
    out
}

/// Decodes 4bpp GBA 8x8 tiles into an RGBA8888 sheet of `width_tiles` columns.
fn render_4bpp_tiles(tiles: &[u8], pal: &[[u8; 4]], width_tiles: usize) -> (usize, usize, Vec<u8>) {
    let n_tiles = tiles.len() / 32;
    let cols = width_tiles.max(1);
    let rows = (n_tiles + cols - 1) / cols;
    let w = cols * 8;
    let h = rows.max(1) * 8;
    let mut rgba = vec![0u8; w * h * 4];

    for t in 0..n_tiles {
        let tx = (t % cols) * 8;
        let ty = (t / cols) * 8;
        let tile = &tiles[t * 32..t * 32 + 32];
        for py in 0..8 {
            for px in 0..4 {
                let byte = tile[py * 4 + px];
                let lo = (byte & 0xF) as usize;
                let hi = ((byte >> 4) & 0xF) as usize;
                let c0 = pal.get(lo).copied().unwrap_or([0, 0, 0, 255]);
                let c1 = pal.get(hi).copied().unwrap_or([0, 0, 0, 255]);
                let idx0 = ((ty + py) * w + (tx + px * 2)) * 4;
                let idx1 = idx0 + 4;
                rgba[idx0..idx0 + 4].copy_from_slice(&c0);
                rgba[idx1..idx1 + 4].copy_from_slice(&c1);
            }
        }
    }
    (w, h, rgba)
}

/// Writes an uncompressed 32-bit BGRA BMP image (zero external dependencies).
fn encode_bmp_rgba(w: usize, h: usize, rgba: &[u8]) -> Vec<u8> {
    let pixel_bytes = w * h * 4;
    let file_size = 54 + pixel_bytes;
    let mut out = Vec::with_capacity(file_size);
    out.extend_from_slice(b"BM");
    out.extend_from_slice(&(file_size as u32).to_le_bytes());
    out.extend_from_slice(&0u32.to_le_bytes());
    out.extend_from_slice(&54u32.to_le_bytes());
    // BITMAPINFOHEADER (40 bytes)
    out.extend_from_slice(&40u32.to_le_bytes());
    out.extend_from_slice(&(w as i32).to_le_bytes());
    out.extend_from_slice(&(-(h as i32)).to_le_bytes()); // top-down
    out.extend_from_slice(&1u16.to_le_bytes());
    out.extend_from_slice(&32u16.to_le_bytes());
    out.extend_from_slice(&0u32.to_le_bytes());
    out.extend_from_slice(&(pixel_bytes as u32).to_le_bytes());
    out.extend_from_slice(&2835u32.to_le_bytes());
    out.extend_from_slice(&2835u32.to_le_bytes());
    out.extend_from_slice(&0u32.to_le_bytes());
    out.extend_from_slice(&0u32.to_le_bytes());
    for px in rgba.chunks_exact(4) {
        out.extend_from_slice(&[px[2], px[1], px[0], px[3]]);
    }
    out
}

fn lz77_decompress(src: &[u8]) -> Result<Vec<u8>, String> {
    if src.len() < 4 || src[0] != 0x10 {
        return Err("missing GBA LZ77 0x10 header".to_string());
    }
    let out_len = (src[1] as usize) | ((src[2] as usize) << 8) | ((src[3] as usize) << 16);
    let mut out = Vec::with_capacity(out_len);
    let mut pos = 4usize;
    while out.len() < out_len {
        if pos >= src.len() {
            return Err("unexpected EOF in LZ77".to_string());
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
                    return Err("unexpected EOF in LZ77 backref".to_string());
                }
                let b1 = src[pos] as usize;
                let b2 = src[pos + 1] as usize;
                pos += 2;
                let len = ((b1 >> 4) & 0xF) + 3;
                let disp = (((b1 & 0xF) << 8) | b2) + 1;
                if disp > out.len() {
                    return Err("invalid LZ77 disp".to_string());
                }
                for _ in 0..len {
                    let b = out[out.len() - disp];
                    out.push(b);
                    if out.len() >= out_len {
                        break;
                    }
                }
            }
        }
    }
    Ok(out)
}

#[derive(Debug, Default)]
struct AssetEntry {
    name: String,
    kind: String,
    offset: usize,
    size: usize,
    palette_offset: Option<usize>,
    width_tiles: usize,
}

fn parse_u64_hex_or_dec(s: &str) -> Option<u64> {
    let t = s.trim().trim_matches('"').replace('_', "");
    if let Some(h) = t.strip_prefix("0x").or_else(|| t.strip_prefix("0X")) {
        u64::from_str_radix(h, 16).ok()
    } else {
        t.parse().ok()
    }
}

fn parse_manifest(text: &str) -> Vec<AssetEntry> {
    let mut out = Vec::new();
    let mut cur: Option<AssetEntry> = None;
    for raw in text.lines() {
        let line = raw.split('#').next().unwrap_or("").trim();
        if line.is_empty() {
            continue;
        }
        if line == "[[asset]]" {
            if let Some(e) = cur.take() {
                if !e.name.is_empty() {
                    out.push(e);
                }
            }
            cur = Some(AssetEntry {
                width_tiles: 8,
                ..Default::default()
            });
            continue;
        }
        if let Some(ref mut e) = cur {
            if let Some((k, v)) = line.split_once('=') {
                let k = k.trim();
                let v = v.trim();
                match k {
                    "name" => e.name = v.trim_matches('"').to_string(),
                    "kind" => e.kind = v.trim_matches('"').to_string(),
                    "offset" => {
                        if let Some(n) = parse_u64_hex_or_dec(v) {
                            e.offset = if n >= 0x0800_0000 { (n - 0x0800_0000) as usize } else { n as usize };
                        }
                    }
                    "size" => {
                        if let Some(n) = parse_u64_hex_or_dec(v) {
                            e.size = n as usize;
                        }
                    }
                    "palette_offset" => {
                        if let Some(n) = parse_u64_hex_or_dec(v) {
                            e.palette_offset = Some(if n >= 0x0800_0000 { (n - 0x0800_0000) as usize } else { n as usize });
                        }
                    }
                    "width_tiles" => {
                        if let Some(n) = parse_u64_hex_or_dec(v) {
                            e.width_tiles = n as usize;
                        }
                    }
                    _ => {}
                }
            }
        }
    }
    if let Some(e) = cur {
        if !e.name.is_empty() {
            out.push(e);
        }
    }
    out
}

fn main() {
    let args: Vec<String> = env::args().collect();
    if args.len() < 2 {
        eprintln!(
            "usage: mmbn-assets <verify|unpack> [options]\n\
             \n\
             Subcommands:\n\
               verify <rom.gba>\n\
               unpack <rom.gba> <manifest.toml> <out_dir>"
        );
        process::exit(2);
    }

    match args[1].as_str() {
        "verify" => {
            if args.len() < 3 {
                eprintln!("usage: mmbn-assets verify <rom.gba>");
                process::exit(2);
            }
            let rom = fs::read(&args[2]).unwrap_or_else(|e| {
                eprintln!("error reading {}: {e}", args[2]);
                process::exit(1);
            });
            let digest = hex_sha1(&sha1(&rom));
            let title = if rom.len() >= 0xAC {
                String::from_utf8_lossy(&rom[0xA0..0xAC]).trim_end_matches('\0').to_string()
            } else {
                String::new()
            };
            let code = if rom.len() >= 0xB0 {
                String::from_utf8_lossy(&rom[0xAC..0xB0]).to_string()
            } else {
                String::new()
            };
            println!("ROM:   {} ({} bytes)", args[2], rom.len());
            println!("Title: {title} ({code})");
            println!("SHA-1: {digest}");
        }
        "unpack" => {
            if args.len() < 5 {
                eprintln!("usage: mmbn-assets unpack <rom.gba> <manifest.toml> <out_dir>");
                process::exit(2);
            }
            let rom = fs::read(&args[2]).unwrap_or_else(|e| {
                eprintln!("error reading {}: {e}", args[2]);
                process::exit(1);
            });
            let man_text = fs::read_to_string(&args[3]).unwrap_or_else(|e| {
                eprintln!("error reading {}: {e}", args[3]);
                process::exit(1);
            });
            let out_dir = Path::new(&args[4]);
            fs::create_dir_all(out_dir).unwrap();
            let entries = parse_manifest(&man_text);
            let mut sums = String::new();
            for e in &entries {
                let bytes = match e.kind.as_str() {
                    "raw" => rom[e.offset..(e.offset + e.size).min(rom.len())].to_vec(),
                    "lz77" => lz77_decompress(&rom[e.offset..]).unwrap_or_else(|err| {
                        eprintln!("asset {} LZ77 failed: {err}", e.name);
                        process::exit(1);
                    }),
                    "tiles4bpp" => {
                        let raw_tiles = if e.size == 0 {
                            lz77_decompress(&rom[e.offset..]).unwrap()
                        } else {
                            rom[e.offset..(e.offset + e.size).min(rom.len())].to_vec()
                        };
                        let pal = if let Some(poff) = e.palette_offset {
                            decode_palette(&rom[poff..(poff + 32).min(rom.len())])
                        } else {
                            (0..16u8).map(|i| [i * 17, i * 17, i * 17, if i == 0 { 0 } else { 255 }]).collect()
                        };
                        let (w, h, rgba) = render_4bpp_tiles(&raw_tiles, &pal, e.width_tiles);
                        encode_bmp_rgba(w, h, &rgba)
                    }
                    other => {
                        eprintln!("unknown asset kind '{other}' for {}", e.name);
                        process::exit(1);
                    }
                };
                let dst = out_dir.join(&e.name);
                fs::write(&dst, &bytes).unwrap();
                let h = hex_sha1(&sha1(&bytes));
                sums.push_str(&format!("{h}  {}\n", e.name));
            }
            fs::write(out_dir.join("manifest.sha1"), sums).unwrap();
            println!("unpacked {} asset(s) -> {}", entries.len(), out_dir.display());
        }
        other => {
            eprintln!("unknown subcommand: {other}");
            process::exit(2);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_sha1_fips_vector() {
        assert_eq!(
            hex_sha1(&sha1(b"abc")),
            "a9993e364706816aba3e25717850c26c9cd0d89d"
        );
    }

    #[test]
    fn test_bgr555_and_4bpp_bmp() {
        let pal = decode_palette(&[0x00, 0x00, 0x1F, 0x00]); // idx0=transparent, idx1=pure red
        assert_eq!(pal[0], [0, 0, 0, 0]);
        assert_eq!(pal[1], [255, 0, 0, 255]);
        let tile = vec![0x10u8; 32]; // alternating idx0 and idx1
        let (w, h, rgba) = render_4bpp_tiles(&tile, &pal, 1);
        assert_eq!((w, h), (8, 8));
        assert_eq!(&rgba[0..4], &[0, 0, 0, 0]);
        assert_eq!(&rgba[4..8], &[255, 0, 0, 255]);
        let bmp = encode_bmp_rgba(w, h, &rgba);
        assert_eq!(&bmp[0..2], b"BM");
        assert_eq!(bmp.len(), 54 + 8 * 8 * 4);
    }
}
