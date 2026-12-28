#!/usr/bin/env python3
"""MMBN4 Overhaul build script.

    python patch/build.py              build both versions -> build/*.gba + build/*.bps
    python patch/build.py bm           build Blue Moon only (bm | rs | all)
    python patch/build.py --hello      include the hello-world test patch (Cannon = 99 dmg)
    python patch/build.py --check      run the identity tests and assemble the patch (no output ROMs kept)
    python patch/build.py --public     leave out local-only third-party art (ref/chip-art) for a shareable patch

Pipeline: verify ROM hash -> armips -> TextPet (patch/src/scripts/text/*.tpl, if any)
          -> fix header checksum -> flips .bps
          -> re-apply the .bps to the original and confirm the result matches.

Text (plan/text-insertion.md): patch/src/scripts/text/ holds only OUR scripts, as TextPet
.tpl files (@archive <NAME> + script blocks; UTF-8 without BOM), merged into the archives with --patch;
in place when they still fit, otherwise into FS_TEXT (patch/src/common/defines.asm).
"""
from __future__ import annotations

import argparse
import hashlib
import os
import re
import subprocess
import sys
from pathlib import Path

PATCH = Path(__file__).resolve().parent   # patch/ (Phase 1 ROM patch project)
ROOT = PATCH.parent                        # repo root (roms/, tools/, ext/, build/)
TOOLS = ROOT / "tools"
ARMIPS = TOOLS / "armips" / "armips.exe"
FLIPS = TOOLS / "flips" / "flips.exe"
TEXTPET_DIR = TOOLS / "textpet"
TEXTPET = TEXTPET_DIR / "TextPet.exe"
BUILD = Path(os.environ["MMBN_BUILD_DIR"]).resolve() if os.environ.get("MMBN_BUILD_DIR") else ROOT / "build"
CHIP_TABLES = ROOT / "ext" / "mmbn-chip-tables"

VERSIONS = {
    "bm": {
        "name": "Blue Moon (USA)",
        "rom": ROOT / "roms" / "bn4_bm_us.gba",
        "sha1": "5e017c803ddc768efb8010314b46bc17e9757f71",
        "version_file": PATCH / "src" / "bm" / "version.asm",
        "chip_table": CHIP_TABLES / "bn4b_chip_table.asm",
        "reward_rows": 0x080F5F5C,      # BN4_REWARD_ROWS (RE-06): 276 rows x 40 bytes
        "icon_pal": 0x08747AEC,         # BN4_CHIP_ICON_PAL (CE)
        # TextPet archives our .tpl files patch (offsets from tools/textpet/indexes/mmbn4bm-us.tpi)
        "text_archives": {"CHIP_NAMES_1": 0x748708, "CHIP_DESCS_1": 0x74EACC,
                          "HIGSBY_A": 0x77D3D4, "HIGSBY_B": 0x77DB40,    # Higsby's shop, 2 story phases
                          "NAVICUST_NAMES": 0x6E7ABC, "NAVICUST_DESCS": 0x6E7C98},  # by group (WP-D6)
        "ncp": {"programs": 0x08045644, "handlers": 0x08041A58,   # WP-D6/D7 (version.asm NCP_*)
                "cap_fns": (0x08041B20, 0x08041B38, 0x0804213C, 0x080429E0),
                "hooks": (0x080353D8, 0x08047382)},
    },
    "rs": {
        "name": "Red Sun (USA)",
        "rom": ROOT / "roms" / "bn4_rs_us.gba",
        "sha1": "a97e96a7da03abd70f7953328e511b9fa29179f1",
        "version_file": PATCH / "src" / "rs" / "version.asm",
        "chip_table": CHIP_TABLES / "bn4r_chip_table.asm",
        "reward_rows": 0x080F5F50,
        "icon_pal": 0x08747FF8,
        "text_archives": {"CHIP_NAMES_1": 0x748C14, "CHIP_DESCS_1": 0x74F03C,
                          "HIGSBY_A": 0x77D944, "HIGSBY_B": 0x77E0B0,
                          "NAVICUST_NAMES": 0x6E7FC8, "NAVICUST_DESCS": 0x6E81A4},
        "ncp": {"programs": 0x0804563C, "handlers": 0x08041A50,
                "cap_fns": (0x08041B18, 0x08041B30, 0x08042134, 0x080429D8),
                "hooks": (0x080353D0, 0x0804737A)},
    },
}
REWARD_ROWS_SIZE = 276 * 40


CHIP_ART_DIR = ROOT / "ref" / "chip-art"      # local only (gitignored): art that is in no ROM
CHIP_ART = {"DUO": "duo_image.png", "GPP": "gpp_image.png"}


def chip_art(key: str, public: bool) -> list:
    """Duo and Grand Prix Power chip art (docs/completion/chips.md section 3). Their art is in no ROM. A private
    build uses the owner's local ref/chip-art/ PNGs (official art), converted by patch/tools/chipart.py. A
    --public build, or one without the PNGs, uses original placeholder emblems drawn by
    patch/tools/chipart_emblem.py (owner, 2026-11-28; docs/pending/public-chip-art.md option A)."""
    pngs = {k: CHIP_ART_DIR / f for k, f in CHIP_ART.items()}
    out = BUILD / "chipart" / key
    out.mkdir(parents=True, exist_ok=True)
    v = VERSIONS[key]
    official = not public and all(p.exists() for p in pngs.values())
    if official:
        run([sys.executable, PATCH / "tools" / "chipart.py", v["rom"], f"0x{v['icon_pal']:08X}", out,
             *(f"{k.lower()}={p}" for k, p in pngs.items())])
    else:
        run([sys.executable, PATCH / "tools" / "chipart_emblem.py", v["rom"], f"0x{v['icon_pal']:08X}", out])
    args = ["-definelabel", "CHIP_ART", "1"]
    for k in pngs:
        for part in ("image", "pal", "icon"):
            args += ["-strequ", f"{k}_{part.upper()}_BIN", (out / f"{k.lower()}_{part}.bin").as_posix()]
    return args


def other_reward_rows(key: str) -> Path:
    """The other version's drop table, read from the player's own other ROM into build/ (never committed).
    WP-D2 random drops (patch/src/common/wp_d2_random_version_drops.asm) pick between the two tables."""
    other = "rs" if key == "bm" else "bm"
    o = check_inputs(other)
    data = o["rom"].read_bytes()
    off = o["reward_rows"] - 0x08000000
    out = BUILD / f"reward_rows_from_{other}.bin"
    out.write_bytes(data[off:off + REWARD_ROWS_SIZE])
    return out


def wild_shop_stock(key: str) -> Path:
    """WP-D5 Wildcard Order stock (shop 17), built from the player's ROM into build/ (never committed).
    One 8-byte entry {2, 0xFF, id, 0x1A, 0, price} per real chip, then an empty entry. Price (u16, x100 Z,
    owner D3): Giga (Library 280-299) 500,000 Z; others 10 x the chip-order price (shop 16), at least
    50,000 Z. Quantity 0xFF: ShopTakeStock never writes it; the limits live in the list copies (the asm)."""
    data = check_inputs(key)["rom"].read_bytes()
    base, size = 0x197EC, 0x2C
    order = data[0x4ADA0 + (8 if key == "bm" else 0) + 0x400:][:320 * 8]
    price16 = {}
    for j in range(320):
        e = order[8 * j: 8 * j + 8]
        if e[0] == 0:
            break
        price16[e[2] | e[3] << 8] = e[6] | e[7] << 8
    out, n = bytearray(), 0
    for i in range(389):
        rec = data[base + size * i: base + size * (i + 1)]
        number = rec[0x1C] | rec[0x1D] << 8
        if not 1 <= number < 300 or i == 0x184:
            continue
        if number >= 280:
            price = 5000
        elif i in price16:
            price = max(500, 10 * price16[i])
        else:
            fail(f"WP-D5: chip 0x{i:03X} has no chip-order price")
        out += bytes([2, 0xFF, i & 0xFF, i >> 8, 0x1A, 0, price & 0xFF, price >> 8])
        n += 1
    out += bytes(8)
    path = BUILD / f"wild_shop_stock_{key}.bin"
    path.write_bytes(out)
    print(f"   WP-D5: Wildcard Order stock, {n} chips")
    return path


def sha1(path: Path) -> str:
    return hashlib.sha1(path.read_bytes()).hexdigest()


def fail(msg: str) -> None:
    print(f"ERROR: {msg}", file=sys.stderr)
    sys.exit(1)


def run(cmd: list, cwd: Path = ROOT) -> None:
    result = subprocess.run([str(c) for c in cmd], cwd=cwd, capture_output=True, text=True)
    lines = (result.stdout + result.stderr).splitlines()
    out = "\n".join(l for l in lines if l.strip() and not l.startswith("Please wait")).strip()
    if result.returncode != 0:
        fail(f"{Path(str(cmd[0])).name} failed ({result.returncode}):\n{out}")
    if out:
        print("   " + out.replace("\n", "\n   "))


def armips(asm: Path, rom_in: Path, rom_out: Path, version_file: Path, extra: list | None = None) -> None:
    cmd = [
        ARMIPS, asm,
        "-strequ", "ROM_IN", rom_in.as_posix(),
        "-strequ", "ROM_OUT", rom_out.as_posix(),
        "-strequ", "VERSION_FILE", version_file.as_posix(),
        *(extra or []),
    ]
    run(cmd, cwd=asm.parent)


def fix_header_checksum(rom: Path) -> None:
    data = bytearray(rom.read_bytes())
    data[0xBD] = (-sum(data[0xA0:0xBD]) - 0x19) & 0xFF
    rom.write_bytes(data)


def verify_wildcards(rom: Path) -> None:
    """WP-D5: every real chip (Library number 1-299, at least one code; not dummy 0x184) lists * (0x1A)
    exactly once, after its letters."""
    data = rom.read_bytes()
    base, size = 0x197EC, 0x2C
    bad, real = [], 0
    for i in range(389):
        rec = data[base + size * i: base + size * (i + 1)]
        number = rec[0x1C] | rec[0x1D] << 8
        if not 1 <= number < 300 or i == 0x184:
            continue
        real += 1
        codes = [c for c in rec[:4] if c != 0xFF]
        if codes.count(0x1A) != 1 or codes[-1] != 0x1A or list(rec[:len(codes)]) != codes:
            bad.append(f"0x{i:03X}")
    if bad:
        fail(f"WP-D5: {len(bad)} chip(s) without a single trailing *: {', '.join(bad[:10])}")
    print(f"   WP-D5: all {real} chips list * once")


def verify_stat_program(key: str, rom: Path) -> None:
    """WP-D6: StatMAX is NaviCust item 0x160 (group 40): a White one-cell plus part whose apply-step
    handler is ours; the other three variants of group 40 stay unobtainable (colour 0)."""
    data, ncp = rom.read_bytes(), VERSIONS[key]["ncp"]
    orig = VERSIONS[key]["rom"].read_bytes()
    rec = lambda d, i: d[ncp["programs"] - 0x08000000 + 16 * i: ncp["programs"] - 0x08000000 + 16 * (i + 1)]
    word = lambda d, a: int.from_bytes(d[a - 0x08000000: a - 0x08000000 + 4], "little")
    ours, speed = rec(data, 0xA0), rec(orig, 0x8C)      # 0x160 StatMAX, 0x14C Speed+1 White
    problems = []
    if ours[:8] != bytes([0, 1, 1, 1, 6, 0xFF, 0xFF, 0xFF]):
        problems.append(f"record 0x160 is {ours[:8].hex()}")
    if ours[8:] != speed[8:]:
        problems.append("record 0x160 does not use Speed+1's one-cell shape")
    if any(rec(data, 0xA0 + v)[3] for v in (1, 2, 3)):
        problems.append("a variant 0x161-0x163 has a colour")
    if any(rec(data, i) != rec(orig, i) for i in range(189) if i not in (0xA0, 0x84)):   # 0x84: WP-D7
        problems.append("another program record changed")
    handler = word(data, ncp["handlers"] + 40 * 4)
    if handler == word(orig, ncp["handlers"] + 40 * 4) or not 0x087F0000 <= handler < 0x08800000 or not handler & 1:
        problems.append(f"handler 40 is 0x{handler:08X}")
    if any(word(data, ncp["handlers"] + 4 * g) != word(orig, ncp["handlers"] + 4 * g) for g in range(47) if g not in (40, 33)):   # 33: WP-D7
        problems.append("another handler entry changed")
    if problems:
        fail("WP-D6: " + "; ".join(problems))
    print(f"   WP-D6: StatMAX record and handler (0x{handler:08X}) OK")


def bl_target(data: bytes, addr: int) -> int:
    """Target of the Thumb BL at addr, or 0 when it is not a BL."""
    o = addr - 0x08000000
    h1, h2 = int.from_bytes(data[o:o + 2], "little"), int.from_bytes(data[o + 2:o + 4], "little")
    if h1 & 0xF800 != 0xF000 or h2 & 0xF800 != 0xF800:
        return 0
    off = ((h1 & 0x7FF) << 12) | ((h2 & 0x7FF) << 1)
    return addr + 4 + (off - 0x800000 if off & 0x400000 else off)


def verify_custom3(key: str, rom: Path) -> None:
    """WP-D7: Custom3 is NaviCust item 0x144 (group 33, was Invisibl): Custom2's parameters, ElecWepn's 2x2
    shapes, our handler; the four var 0x12 caps are 10; the three hooks reach their veneers; DarkChips cuts
    any hand over 8."""
    data, ncp = rom.read_bytes(), VERSIONS[key]["ncp"]
    orig = VERSIONS[key]["rom"].read_bytes()
    rec = lambda d, i: d[ncp["programs"] - 0x08000000 + 16 * i: ncp["programs"] - 0x08000000 + 16 * (i + 1)]
    word = lambda d, a: int.from_bytes(d[a - 0x08000000: a - 0x08000000 + 4], "little")
    half = lambda d, a: int.from_bytes(d[a - 0x08000000: a - 0x08000000 + 2], "little")
    problems = []
    ours = rec(data, 0x84)
    if ours[:8] != rec(orig, 0x0F)[:8]:                     # Custom2, variant 3 (Yellow)
        problems.append(f"record 0x144 is {ours[:8].hex()}")
    if ours[8:] != rec(orig, 0x7C)[8:]:                     # ElecWepn: shapes 61/62 (2x2)
        problems.append("record 0x144 does not use ElecWepn's 2x2 shapes")
    if any(rec(data, 0x84 + v)[3] for v in (1, 2, 3)):
        problems.append("a variant 0x145-0x147 has a colour")
    handler = word(data, ncp["handlers"] + 33 * 4)
    if not 0x087F0000 <= handler < 0x08800000 or not handler & 1:
        problems.append(f"handler 33 is 0x{handler:08X}")
    for fn in ncp["cap_fns"]:
        if (half(orig, fn + 0xA), half(orig, fn + 0xE)) != (0x2908, 0x2108):
            problems.append(f"0x{fn:08X}: original caps are not cmp/mov r1,#8")
        if (half(data, fn + 0xA), half(data, fn + 0xE)) != (0x290A, 0x210A):
            problems.append(f"0x{fn:08X}: caps are not 10")
    for site, veneer in zip((*ncp["hooks"], 0x0801DCAE), (0x0800179C, 0x0800BA50, 0x0800BA58)):
        if bl_target(data, site) != veneer:
            problems.append(f"bl at 0x{site:08X} does not reach veneer 0x{veneer:08X}")
    if data[0x1DF08:0x1DF0E] != bytes.fromhex("687c08280bdd") or orig[0x1DF08:0x1DF0E] != bytes.fromhex("e87b08280bd1"):
        problems.append("DarkChips hand clamp at 0x0801DF08")
    # the worried (1) and dark (5) paths' beq now reach that clamp instead of skipping it
    for at, want, was in ((0x1DEEC, "0cd0", "1bd0"), (0x1DEF8, "06d0", "15d0")):
        if data[at:at + 2] != bytes.fromhex(want) or orig[at:at + 2] != bytes.fromhex(was):
            problems.append(f"DarkChips clamp branch at 0x{0x08000000 + at:08X}")
    if problems:
        fail("WP-D7: " + "; ".join(problems))
    print(f"   WP-D7: Custom3 record, handler (0x{handler:08X}), caps, hooks and clamp OK")


def check_inputs(key: str) -> dict:
    v = VERSIONS[key]
    for tool in (ARMIPS, FLIPS):
        if not tool.exists():
            fail(f"missing tool {tool.relative_to(ROOT)} (see plan/01-setup-and-toolchain.md)")
    if not v["rom"].exists():
        fail(f"missing ROM {v['rom'].relative_to(ROOT)} (see roms/README.md)")
    got = sha1(v["rom"])
    if got != v["sha1"]:
        fail(f"{v['rom'].name}: SHA-1 {got} does not match expected {v['sha1']}")
    return v


def compile_new_text() -> list:
    """Compile our new dialogue archives (patch/src/scripts/new/<name>.tpl) to build/text/<name>.bin, the game's
    archive format (u16 offset table + encoded scripts), for the asm to .incbin as <NAME>_BIN. Version-neutral.
    Returns the extra armips arguments."""
    src = PATCH / "src" / "scripts" / "new"
    tpls = sorted(src.glob("*.tpl")) if src.is_dir() else []
    if not tpls:
        return []
    if not TEXTPET.exists():
        fail(f"missing tool {TEXTPET.relative_to(ROOT)} (see plan/text-insertion.md)")
    out_dir = BUILD / "text"
    out_dir.mkdir(parents=True, exist_ok=True)
    args = []
    for t in tpls:
        if t.read_bytes()[:3] == b"\xef\xbb\xbf":
            fail(f"{t.relative_to(ROOT)} starts with a UTF-8 BOM; TextPet rejects it (save as UTF-8 without BOM)")
        out = out_dir / f"{t.stem}.bin"
        if out.exists():
            out.unlink()
        cmd = [TEXTPET, "load-plugins", "plugins", "game", "mmbn4",
               "read-text-archives", t, "--format", "tpl", "write-text-archives", out, "--format", "bin"]
        result = subprocess.run([str(c) for c in cmd], cwd=TEXTPET_DIR, capture_output=True, text=True)
        text = result.stdout + result.stderr
        if result.returncode != 0 or "FATAL" in text or not out.exists():
            fail(f"TextPet could not compile {t.name}:\n{text[-1500:]}")
        args += ["-strequ", f"{t.stem.upper()}_BIN", out.as_posix()]
    print(f"   text: compiled {len(tpls)} new dialogue archive(s)")
    return args


def insert_text(key: str, rom: Path) -> None:
    """Patch our scripts (patch/src/scripts/text/*.tpl) into existing text archives of the built ROM.

    The .tpl files hold only our scripts and name their archive symbolically (`@archive CHIP_NAMES_1`);
    VERSIONS[key]["text_archives"] gives each version's offset. TextPet gets an index with only those
    archives, reads them from the ROM, merges our scripts in with --patch (every other script is kept),
    and writes them back, moving any that grew to FS_TEXT and repointing them (Gemini,
    decomp/notes/chip-text-design.md). No Capcom text is committed."""
    tpls = sorted((PATCH / "src" / "scripts" / "text").glob("*.tpl"))
    if not tpls:
        return
    if not TEXTPET.exists():
        fail(f"missing tool {TEXTPET.relative_to(ROOT)} (see plan/text-insertion.md)")
    archives = VERSIONS[key]["text_archives"]
    out = BUILD / "text" / key
    out.mkdir(parents=True, exist_ok=True)
    used, patched = set(), []
    for t in tpls:
        raw = t.read_bytes()
        if raw[:3] == b"\xef\xbb\xbf":
            fail(f"{t.relative_to(ROOT)} starts with a UTF-8 BOM; TextPet rejects it (save as UTF-8 without BOM)")
        def sub(m):
            name = m.group(1)
            if name not in archives:
                fail(f"{t.relative_to(ROOT)}: unknown archive {name} (add it to VERSIONS[...]['text_archives'])")
            used.add(archives[name])
            return f"@archive {archives[name]:X}"
        text = re.sub(r"^@archive\s+([A-Z0-9_]+)\s*$", sub, raw.decode("utf-8"), flags=re.M)
        dst = out / t.name
        dst.write_bytes(text.encode("utf-8"))
        patched.append(dst)
    index_lines = (TEXTPET_DIR / "indexes" / f"mmbn4{key}-us.tpi").read_text(encoding="utf-8").splitlines()
    picked = [l for l in index_lines if l.split(":")[0].strip().lower() in {f"0x{a:x}" for a in used}]
    if len(picked) != len(used):
        fail(f"TextPet index lacks some archives: {sorted(hex(a) for a in used)}")
    index = out / "patch.tpi"
    index.write_text("\n".join(picked) + "\n", encoding="utf-8")
    defines = (PATCH / "src" / "common" / "defines.asm").read_text(encoding="utf-8")
    m = re.search(r"^FS_TEXT\s+equ\s+0x([0-9A-Fa-f]+)", defines, re.M)
    if not m:
        fail("FS_TEXT not found in patch/src/common/defines.asm")
    free = int(m.group(1), 16) - 0x08000000
    cmd = [TEXTPET, "load-plugins", "plugins", "game", "mmbn4", "load-file", rom.resolve(),
           "load-file-index", index.resolve(), "read-text-archives", rom.resolve()]
    for d in patched:
        cmd += ["read-text-archives", d.resolve(), "--format", "tpl", "--patch"]
    cmd += ["write-text-archives", rom.resolve(), "--free-space", f"0x{free:X}"]
    result = subprocess.run([str(c) for c in cmd], cwd=TEXTPET_DIR, capture_output=True, text=True)
    out_txt = result.stdout + result.stderr
    if result.returncode != 0 or "FATAL" in out_txt:
        fail(f"TextPet failed:\n{out_txt[-1500:]}")
    print(f"   text: {len(patched)} script file(s) patched into {len(used)} archive(s) with TextPet")


def assemble_patch(key: str, v: dict, out_rom: Path, hello: bool = False, public: bool = False) -> None:
    """Assemble the whole patch into out_rom, insert the text, fix the header and run the byte checks.
    Shared by build() and check(), so --check fails on the same errors a real build does."""
    armips(PATCH / "src" / "main.asm", v["rom"], out_rom, v["version_file"],
           ["-definelabel", "HELLO", "1" if hello else "0",
            "-strequ", "OTHER_REWARD_ROWS", other_reward_rows(key).as_posix(),
            "-strequ", "WILD_SHOP_STOCK", wild_shop_stock(key).as_posix(),
            *compile_new_text(), *chip_art(key, public)])
    insert_text(key, out_rom)
    fix_header_checksum(out_rom)
    verify_wildcards(out_rom)
    verify_stat_program(key, out_rom)
    verify_custom3(key, out_rom)


def build(key: str, hello: bool, public: bool = False) -> None:
    v = check_inputs(key)
    BUILD.mkdir(exist_ok=True)
    suffix = "_hello" if hello else ""
    out_rom = BUILD / f"bn4_{key}_overhaul{suffix}.gba"
    out_bps = BUILD / f"bn4_{key}_overhaul{suffix}.bps"
    print(f"== {v['name']}")
    assemble_patch(key, v, out_rom, hello, public)

    original = v["rom"].read_bytes()
    built = out_rom.read_bytes()
    changed = sum(1 for a, b in zip(original, built) if a != b) + abs(len(original) - len(built))
    print(f"   {out_rom.name}: {changed} byte(s) differ from original, SHA-1 {sha1(out_rom)}")

    if out_bps.exists():
        out_bps.unlink()
    run([FLIPS, "--create", "--bps", v["rom"], out_rom, out_bps])

    # Round-trip: applying the patch to the original must reproduce the build.
    roundtrip = BUILD / f".roundtrip_{key}.gba"
    run([FLIPS, "--apply", out_bps, v["rom"], roundtrip])
    if sha1(roundtrip) != sha1(out_rom):
        fail(f"{out_bps.name}: round-trip mismatch")
    roundtrip.unlink()
    print(f"   {out_bps.name}: {out_bps.stat().st_size} bytes, round-trip OK")


def check(key: str) -> None:
    v = check_inputs(key)
    BUILD.mkdir(exist_ok=True)
    print(f"== {v['name']} identity tests")
    tmp = BUILD / f".identity_{key}.gba"
    armips(PATCH / "test" / "chip_table_identity.asm", v["rom"], tmp, v["version_file"],
           ["-strequ", "CHIP_MACROS", (CHIP_TABLES / "bn4_chip_macros.asm").as_posix(),
            "-strequ", "CHIP_TABLE_FILE", v["chip_table"].as_posix()])
    ok = sha1(tmp) == v["sha1"]
    tmp.unlink()
    print(f"   chip table re-assembly: {'PASS (byte-identical)' if ok else 'FAIL'}")
    if not ok:
        sys.exit(1)

    # The whole patch, into a temporary ROM: armips errors and failed byte checks stop here
    # (fail() exits). build/*.gba and *.bps are not touched.
    tmp = BUILD / f".check_{key}.gba"
    try:
        assemble_patch(key, v, tmp)
    finally:
        if tmp.exists():
            tmp.unlink()
    print("   patch assembly and byte checks: PASS")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("version", nargs="?", default="all", choices=["all", *VERSIONS])
    ap.add_argument("--hello", action="store_true", help="include the hello-world test patch")
    ap.add_argument("--check", action="store_true", help="identity tests plus a full patch assembly and its byte checks; keeps no ROMs")
    ap.add_argument("--public", action="store_true",
                    help="leave out local-only third-party art (ref/chip-art) for a shareable patch")
    args = ap.parse_args()

    keys = list(VERSIONS) if args.version == "all" else [args.version]
    for key in keys:
        check(key) if args.check else build(key, args.hello, args.public)


if __name__ == "__main__":
    main()
