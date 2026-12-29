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
    out.extend_from_slice(&40u32.to_le_bytes());
    out.extend_from_slice(&(w as i32).to_le_bytes());
    out.extend_from_slice(&(-(h as i32)).to_le_bytes());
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

/* --- cov100-a: typed decode / encode round-trip codecs --- */

fn decode_bg_tilemap(raw: &[u8]) -> String {
    let mut s = String::new();
    let pairs = raw.len() / 2;
    for i in 0..pairs {
        let hw = u16::from_le_bytes([raw[i * 2], raw[i * 2 + 1]]);
        let tile = hw & 0x03FF;
        let hflip = (hw >> 10) & 1;
        let vflip = (hw >> 11) & 1;
        let pal = (hw >> 12) & 0xF;
        s.push_str(&format!("tile=0x{tile:03X} pal={pal} h={hflip} v={vflip}\n"));
    }
    if raw.len() % 2 == 1 {
        s.push_str(&format!("tail=0x{:02X}\n", raw[raw.len() - 1]));
    }
    s
}

fn encode_bg_tilemap(text: &str) -> Result<Vec<u8>, String> {
    let mut out = Vec::new();
    for (lineno, raw_line) in text.lines().enumerate() {
        let line = raw_line.trim();
        if line.is_empty() || line.starts_with('#') {
            continue;
        }
        if let Some(rest) = line.strip_prefix("tail=") {
            let b = parse_u64_hex_or_dec(rest)
                .ok_or_else(|| format!("bg_tilemap line {}: bad tail '{rest}'", lineno + 1))?;
            out.push(b as u8);
            continue;
        }
        let mut tile = 0u16;
        let mut pal = 0u16;
        let mut h = 0u16;
        let mut v = 0u16;
        for tok in line.split_whitespace() {
            if let Some((k, val)) = tok.split_once('=') {
                let n = parse_u64_hex_or_dec(val)
                    .ok_or_else(|| format!("bg_tilemap line {}: bad value '{val}'", lineno + 1))?
                    as u16;
                match k {
                    "tile" => tile = n & 0x03FF,
                    "pal" => pal = n & 0xF,
                    "h" => h = n & 1,
                    "v" => v = n & 1,
                    _ => return Err(format!("bg_tilemap line {}: unknown key '{k}'", lineno + 1)),
                }
            }
        }
        let hw = tile | (h << 10) | (v << 11) | (pal << 12);
        out.extend_from_slice(&hw.to_le_bytes());
    }
    Ok(out)
}

fn decode_palette_text(raw: &[u8]) -> String {
    let mut s = String::new();
    let pairs = raw.len() / 2;
    for i in 0..pairs {
        let c = u16::from_le_bytes([raw[i * 2], raw[i * 2 + 1]]);
        let r = c & 0x1F;
        let g = (c >> 5) & 0x1F;
        let b = (c >> 10) & 0x1F;
        let x = (c >> 15) & 1;
        s.push_str(&format!("r={r:02} g={g:02} b={b:02} x={x}\n"));
    }
    if raw.len() % 2 == 1 {
        s.push_str(&format!("tail=0x{:02X}\n", raw[raw.len() - 1]));
    }
    s
}

fn encode_palette_text(text: &str) -> Result<Vec<u8>, String> {
    let mut out = Vec::new();
    for (lineno, raw_line) in text.lines().enumerate() {
        let line = raw_line.trim();
        if line.is_empty() || line.starts_with('#') {
            continue;
        }
        if let Some(rest) = line.strip_prefix("tail=") {
            let b = parse_u64_hex_or_dec(rest)
                .ok_or_else(|| format!("palette line {}: bad tail '{rest}'", lineno + 1))?;
            out.push(b as u8);
            continue;
        }
        let mut r = 0u16;
        let mut g = 0u16;
        let mut b = 0u16;
        let mut x = 0u16;
        for tok in line.split_whitespace() {
            if let Some((k, val)) = tok.split_once('=') {
                let n = parse_u64_hex_or_dec(val)
                    .ok_or_else(|| format!("palette line {}: bad value '{val}'", lineno + 1))?
                    as u16;
                match k {
                    "r" => r = n & 0x1F,
                    "g" => g = n & 0x1F,
                    "b" => b = n & 0x1F,
                    "x" => x = n & 1,
                    _ => return Err(format!("palette line {}: unknown key '{k}'", lineno + 1)),
                }
            }
        }
        let c = r | (g << 5) | (b << 10) | (x << 15);
        out.extend_from_slice(&c.to_le_bytes());
    }
    Ok(out)
}

fn decode_tiles_4bpp_text(raw: &[u8]) -> String {
    let mut s = String::new();
    let n_tiles = raw.len() / 32;
    for t in 0..n_tiles {
        s.push_str(&format!("tile {t}\n"));
        for row in 0..8 {
            let base = t * 32 + row * 4;
            for col in 0..4 {
                let byte = raw[base + col];
                let lo = byte & 0xF;
                let hi = (byte >> 4) & 0xF;
                s.push_str(&format!("{lo:X}{hi:X}"));
            }
            s.push('\n');
        }
    }
    let rem = n_tiles * 32;
    if rem < raw.len() {
        s.push_str("tail");
        for &b in &raw[rem..] {
            s.push_str(&format!(" {b:02X}"));
        }
        s.push('\n');
    }
    s
}

fn encode_tiles_4bpp_text(text: &str) -> Result<Vec<u8>, String> {
    let mut out = Vec::new();
    for (lineno, raw_line) in text.lines().enumerate() {
        let line = raw_line.trim();
        if line.is_empty() || line.starts_with('#') || line.starts_with("tile ") {
            continue;
        }
        if let Some(rest) = line.strip_prefix("tail") {
            for tok in rest.split_whitespace() {
                let b = u8::from_str_radix(tok, 16)
                    .map_err(|_| format!("tiles_4bpp line {}: bad tail byte '{tok}'", lineno + 1))?;
                out.push(b);
            }
            continue;
        }
        let chars: Vec<char> = line.chars().collect();
        if chars.len() != 8 {
            return Err(format!(
                "tiles_4bpp line {}: expected 8 hex pixels, got {}",
                lineno + 1,
                chars.len()
            ));
        }
        for pair in chars.chunks_exact(2) {
            let lo = pair[0]
                .to_digit(16)
                .ok_or_else(|| format!("tiles_4bpp line {}: bad nibble '{}'", lineno + 1, pair[0]))?
                as u8;
            let hi = pair[1]
                .to_digit(16)
                .ok_or_else(|| format!("tiles_4bpp line {}: bad nibble '{}'", lineno + 1, pair[1]))?
                as u8;
            out.push((hi << 4) | lo);
        }
    }
    Ok(out)
}

fn decode_text_escaped(raw: &[u8]) -> String {
    let mut s = String::with_capacity(raw.len() * 2);
    for &b in raw {
        match b {
            b'\\' => s.push_str("\\\\"),
            b'\n' => s.push_str("\\n"),
            b'\r' => s.push_str("\\r"),
            0x20..=0x7E => s.push(b as char),
            _ => s.push_str(&format!("\\x{b:02X}")),
        }
    }
    s.push('\n');
    s
}

fn encode_text_escaped(text: &str) -> Result<Vec<u8>, String> {
    let body = text.strip_suffix('\n').unwrap_or(text);
    let bytes = body.as_bytes();
    let mut out = Vec::with_capacity(bytes.len());
    let mut i = 0usize;
    while i < bytes.len() {
        if bytes[i] == b'\\' {
            if i + 1 >= bytes.len() {
                return Err("text: trailing backslash".to_string());
            }
            match bytes[i + 1] {
                b'\\' => {
                    out.push(b'\\');
                    i += 2;
                }
                b'n' => {
                    out.push(b'\n');
                    i += 2;
                }
                b'r' => {
                    out.push(b'\r');
                    i += 2;
                }
                b'x' => {
                    if i + 4 > bytes.len() {
                        return Err("text: truncated \\x escape".to_string());
                    }
                    let hex = std::str::from_utf8(&bytes[i + 2..i + 4])
                        .map_err(|_| "text: invalid utf8 in \\x".to_string())?;
                    let b = u8::from_str_radix(hex, 16)
                        .map_err(|_| format!("text: bad \\x{hex}"))?;
                    out.push(b);
                    i += 4;
                }
                other => {
                    return Err(format!("text: unknown escape \\{}", other as char));
                }
            }
        } else {
            out.push(bytes[i]);
            i += 1;
        }
    }
    Ok(out)
}

fn is_roundtrip_kind(kind: &str) -> bool {
    matches!(kind, "bg_tilemap" | "tiles_4bpp" | "palette" | "text")
}

#[derive(Debug, Default)]
struct AssetEntry {
    name: String,
    kind: String,
    offset: usize,
    bm_offset: Option<usize>,
    size: usize,
    version: Option<String>,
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
                    "version" => e.version = Some(v.trim_matches('"').to_string()),
                    "offset" => {
                        if let Some(n) = parse_u64_hex_or_dec(v) {
                            e.offset = if n >= 0x0800_0000 { (n - 0x0800_0000) as usize } else { n as usize };
                        }
                    }
                    "bm_offset" => {
                        if let Some(n) = parse_u64_hex_or_dec(v) {
                            e.bm_offset = Some(if n >= 0x0800_0000 { (n - 0x0800_0000) as usize } else { n as usize });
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

fn run_extract(rom_path: &str, manifest_path: &str, out_dir: &Path, version: &str) {
    if version != "rs" && version != "bm" {
        eprintln!("--version must be rs or bm, got '{version}'");
        process::exit(2);
    }
    let rom = fs::read(rom_path).unwrap_or_else(|e| {
        eprintln!("error reading {rom_path}: {e}");
        process::exit(1);
    });
    let man_text = fs::read_to_string(manifest_path).unwrap_or_else(|e| {
        eprintln!("error reading {manifest_path}: {e}");
        process::exit(1);
    });
    fs::create_dir_all(out_dir).unwrap_or_else(|e| {
        eprintln!("error creating {}: {e}", out_dir.display());
        process::exit(1);
    });
    let entries = parse_manifest(&man_text);
    let mut rt_count = 0usize;
    let mut rt_bytes = 0usize;
    let mut raw_count = 0usize;

    for e in &entries {
        if let Some(ref v) = e.version {
            if v != version {
                continue;
            }
        }
        let off = if version == "bm" {
            e.bm_offset.unwrap_or(e.offset)
        } else {
            e.offset
        };
        if off + e.size > rom.len() {
            eprintln!(
                "asset {} out of ROM bounds: 0x{:06X} + {} > {}",
                e.name,
                off,
                e.size,
                rom.len()
            );
            process::exit(1);
        }
        let raw = &rom[off..off + e.size];
        if is_roundtrip_kind(&e.kind) {
            let (typed_text, reencoded) = match e.kind.as_str() {
                "bg_tilemap" => {
                    let t = decode_bg_tilemap(raw);
                    let r = encode_bg_tilemap(&t);
                    (t, r)
                }
                "tiles_4bpp" => {
                    let t = decode_tiles_4bpp_text(raw);
                    let r = encode_tiles_4bpp_text(&t);
                    (t, r)
                }
                "palette" => {
                    let t = decode_palette_text(raw);
                    let r = encode_palette_text(&t);
                    (t, r)
                }
                "text" => {
                    let t = decode_text_escaped(raw);
                    let r = encode_text_escaped(&t);
                    (t, r)
                }
                _ => unreachable!(),
            };
            let reencoded = reencoded.unwrap_or_else(|err| {
                eprintln!("round-trip encode failed for {} ({}): {err}", e.name, e.kind);
                process::exit(1);
            });
            if reencoded != raw {
                eprintln!(
                    "ROUND-TRIP MISMATCH for {} ({}): got {} bytes, expected {} bytes",
                    e.name,
                    e.kind,
                    reencoded.len(),
                    raw.len()
                );
                process::exit(1);
            }
            fs::write(out_dir.join(format!("{}.src", e.name)), typed_text).unwrap();
            fs::write(out_dir.join(format!("{}.bin", e.name)), &reencoded).unwrap();
            rt_count += 1;
            rt_bytes += e.size;
        } else {
            // Raw fallback for kinds not yet decoded (m4a_*, unknown, table); not counted as covered.
            raw_count += 1;
        }
    }
    println!(
        "mmbn-assets extract ({version}): {rt_count} typed assets ({rt_bytes} B) round-trip OK; {raw_count} raw/deferred"
    );
}

fn main() {
    let args: Vec<String> = env::args().collect();
    if args.len() < 2 {
        eprintln!(
            "usage: mmbn-assets <verify|unpack|extract> [options]\n\
             \n\
             Subcommands:\n\
               verify <rom.gba>\n\
               unpack <rom.gba> <manifest.toml> <out_dir>\n\
               extract <rom.gba> <manifest.toml> <out_dir> --version <rs|bm>"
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
        "extract" => {
            if args.len() < 5 {
                eprintln!("usage: mmbn-assets extract <rom.gba> <manifest.toml> <out_dir> [--version rs|bm]");
                process::exit(2);
            }
            let mut version = "rs".to_string();
            let mut i = 5usize;
            while i < args.len() {
                if args[i] == "--version" && i + 1 < args.len() {
                    version = args[i + 1].clone();
                    i += 2;
                } else {
                    i += 1;
                }
            }
            run_extract(&args[2], &args[3], Path::new(&args[4]), &version);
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
        let pal = decode_palette(&[0x00, 0x00, 0x1F, 0x00]);
        assert_eq!(pal[0], [0, 0, 0, 0]);
        assert_eq!(pal[1], [255, 0, 0, 255]);
        let tile = vec![0x10u8; 32];
        let (w, h, rgba) = render_4bpp_tiles(&tile, &pal, 1);
        assert_eq!((w, h), (8, 8));
        assert_eq!(&rgba[0..4], &[0, 0, 0, 0]);
        assert_eq!(&rgba[4..8], &[255, 0, 0, 255]);
        let bmp = encode_bmp_rgba(w, h, &rgba);
        assert_eq!(&bmp[0..2], b"BM");
        assert_eq!(bmp.len(), 54 + 8 * 8 * 4);
    }

    #[test]
    fn test_roundtrip_bg_tilemap_synthetic() {
        // Synthetic: even entries with flips + palette banks, plus an odd trailing byte.
        let raw: Vec<u8> = vec![0x01, 0x00, 0xFF, 0xF7, 0x23, 0x4C, 0xAB];
        let txt = decode_bg_tilemap(&raw);
        let enc = encode_bg_tilemap(&txt).unwrap();
        assert_eq!(enc, raw);
    }

    #[test]
    fn test_roundtrip_palette_synthetic() {
        // Synthetic BGR555 colors including bit-15 set and odd trailing byte.
        let raw: Vec<u8> = vec![0x00, 0x00, 0xFF, 0x7F, 0x1F, 0x80, 0x55];
        let txt = decode_palette_text(&raw);
        let enc = encode_palette_text(&txt).unwrap();
        assert_eq!(enc, raw);
    }

    #[test]
    fn test_roundtrip_tiles_4bpp_synthetic() {
        // Synthetic: 1 full 32-byte tile + 3 trailing bytes.
        let mut raw: Vec<u8> = (0u8..32).map(|i| i.wrapping_mul(13)).collect();
        raw.extend_from_slice(&[0xDE, 0xAD, 0xBE]);
        let txt = decode_tiles_4bpp_text(&raw);
        let enc = encode_tiles_4bpp_text(&txt).unwrap();
        assert_eq!(enc, raw);
    }

    #[test]
    fn test_roundtrip_text_synthetic() {
        // Synthetic ASCII + NUL + newline + backslash + high bytes.
        let raw: Vec<u8> = b"HELLO\\WORLD\n\r\x00\x01\xFFTEST".to_vec();
        let txt = decode_text_escaped(&raw);
        let enc = encode_text_escaped(&txt).unwrap();
        assert_eq!(enc, raw);
    }
}
