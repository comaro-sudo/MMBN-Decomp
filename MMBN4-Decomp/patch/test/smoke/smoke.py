#!/usr/bin/env python3
"""Violet Eclipse patch smoke test: drives the PC port headlessly and checks a few packages end to end.

  python patch/test/smoke/smoke.py            # run from MMBN4-Decomp/ (or anywhere)
  python patch/test/smoke/smoke.py --list     # list the checks
  python patch/test/smoke/smoke.py -k status  # only checks whose name contains "status"
  python patch/test/smoke/smoke.py --exe PATH # use another mmbn4.exe

Rust port: `decomp/tools/rust/target/release/mmbn-qa smoke [same options]` gives the same PASS/FAIL/SKIP lines.
When that binary is built (`cargo build --release -p mmbn-qa` in decomp/tools/rust), this script hands over to it,
unless MMBN_PY_TOOLS=1 is set (then the Python code below runs; it stays as the reference). See docs/tests/rust-port-r4.md.

Needs (all gitignored, read at run time; nothing from them is written into the repo):
- the patched ROMs `build/bn4_{rs,bm}_overhaul.gba` (`python patch/build.py`) and the PC port
  `build/pc-arm64/Release/mmbn4.exe` or `build/pc-x64/Release/mmbn4.exe` (`python ports/pc/build_pc.py`);
- the player's ROMs `roms/bn4_{rs,bm}_us.gba` (the vanilla side of each comparison);
- the community saves in `ref/saves/*.sps` (`ref/saves/index.md`). A check whose save is missing is skipped.

Every run happens in a temporary folder that is deleted at the end: converted saves, edited saves, EWRAM dumps
and screenshots never reach the repo. Checks:
- shop-table: the new-game shop stock table (BN4_SHOP_STOCK_INIT, read from the ROM files) has HP Memory
  at 40% (207,700Z -> 83,000Z) and the other WP-A3 lines at 40%, and nothing else changed;
- shop-migrate: an existing save loaded in the patched ROM has its HP Memory prices at 40% of vanilla's;
- status-pages: on the MegaMan status screen R/L change the Soul page (vanilla: R does nothing);
- tuner: talking to the Frequency Tuner in Higsby's sets flag 0x0E58 (vanilla: nothing happens); RS and BM;

- mystery-data: the Blue Mystery Data of WP-D2 (Z-Saver in Undernet 1, GP Power in ACDC Area 2): a save placed
  next to each one, walk onto it, open it; its taken flag (0x0E04 / 0x0D0B) is set (vanilla: not); RS and BM.
  It checks the flag only, not the chip that goes into the pack.
- chip-art: in each built ROM, Duo and GP Power's icon, picture and palette pointers point into the WP-D2 art
  block (0x087FAA70) and the art there is not blank (ROM files only; vanilla: EWRAM pointers);
- pet-place: the PC port's `--test` prints the area name the PET panel shows (`place=`), read from the ROM's
  map-name table: Meteor Comp 1 for the Red Sun "early" save (82,00), WaterComp for the Blue Moon "souls" save.
- duo-signal: Red Sun save 4440 (Meteor Comp 1) and the Blue Moon "souls" save moved there with MegaMan at (200,150), with and without flag 0x0500: the
  "Duo's signal" NPC (an active slot in the NPC pool at 0x02006140 whose script pointer is the idle-talk loop)
  exists only with the flag and only on the patched ROM (Red Sun only; Blue Moon uses the same code);
- wildcard-pa: WP-D5 Program Advances made of `*` chips. Folders full of `*` copies, a battle, fixed Custom-screen
  picks (START jumps to OK), then the hand at 0x02033000 in battle phase 0x0C: Cannon * * * gives GigaCan1 (0x143)
  in Blue Moon (a scripted random battle) and Red Sun (its net save has no random battles, so a temporary ROM copy
  whose BN4_ENCOUNTER_CHECK returns a fixed record), vanilla keeps three Cannons; Sword *, WideSwrd *, LongSwrd *
  give LifeSrd (0x158, Blue Moon; no vanilla control, those chips have no `*` there).
- hle: plans C-1/C-2, ROM-traced C proven in the live game. `mmbn4 --hle check` runs each hooked
  functions (ports/common/hle/) as C on a snapshot and then as the original asm, and compares registers,
  NZCV and all of EWRAM/IWRAM at the asm's return, on the vanilla ROMs: a Blue Moon net walk into a random battle
  and the Red Sun forced battle, each followed by 200 synthetic calls per function with random inputs
  (--hle-fuzz). Every call must match, the 14 functions the game calls there must be reached by the game itself,
  and every function by the fuzz; then GetRNG is deliberately broken (--hle-mutate) and must be caught.

The inputs are frame-timed (`--input`), so a check can fail when the ROM boots at a different speed; the
timings have margin. Exit code 0 = all run checks passed (skips are listed), 1 = a check failed.
"""
import argparse
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]            # MMBN4-Decomp/
sys.path.insert(0, str(ROOT / "patch" / "tools"))
import savetool  # noqa: E402

VERSIONS = {"rs": "Red Sun", "bm": "Blue Moon"}
RUN_TIMEOUT = 900  # seconds per mmbn4.exe run (the hle check with every hook and its fuzz is the longest)
POLL = 1.0         # seconds between two deadline checks of a running mmbn4.exe
SLEEP_JUMP = 60.0  # a pause longer than this between two checks means the machine slept
SHOP_STOCK_INIT = {"rs": 0x0804ADA0, "bm": 0x0804ADA8}   # docs/re/shops.md
SHOP_STOCK_SIZE = 0xDC0
SAVE_FILES = {                                           # ref/saves/index.md
    ("rs", "early"): "mega-man-battle-network-4.4440.sps",       # playthrough 1, HP Memories still in the shops
    ("bm", "early"): "mega-man-battle-network-4.5779.sps",       # playthrough 3
    ("rs", "souls"): "mega-man-battle-network-4.22565.sps",      # 11 Souls
    ("bm", "souls"): "mega-man-battle-network-4.4891.sps",       # 9 Souls
}
# From the title screen to the overworld: START, then A through Continue and the load screens.
BOOT = "600=START,606=,700=A,706=,800=A,806=,900=A,906=,1000=A,1006="
BOOT_FRAMES = 1300
HIGSBYS = (0x00, 0x06)                                   # map group, id (wp_b2_frequency_tuner.asm)
# Game-state bytes that put Lan in Higsby's: the map (+4, +5), the real-world mode (+2) and Lan's position
# (+0x38 X, +0x3C Y, 16.16 fixed point, saved with the game state). The Red Sun "souls" save is already
# in ACDC Town at (-22.25, 26), which is a spot inside Higsby's too; the Blue Moon one was saved in the net,
# so its X/Y are net coordinates and the room loads but Lan stands outside it (an "empty room": only the
# background colour and Lan). Setting the same X/Y for both makes the one walk script work in both.
HIGSBYS_STATE = ((2, 0), (4, HIGSBYS[0]), (5, HIGSBYS[1])) + tuple(
    (0x38 + i, b) for i, b in enumerate(struct.pack("<ii", int(-22.25 * 65536), 26 * 65536)))
# Blue Mystery Data added by WP-D2 (patch/src/common/wp_d2_*_md.asm): net map (group, id), the MD's own
# position, and its "taken" event flag.
MYSTERY_DATA = (
    ("Z-Saver, Undernet 1", (0x94, 0x00), (-282, 56), 0x0E04),
    ("GP Power, ACDC Area 2", (0x90, 0x01), (106, 326), 0x0D0B),
)
# A save that was already in the net, so the game-state handler (+0x34) fits a net map: the Red Sun "souls"
# save was in ACDC Town (real world) and a net map edited into it does not work.
NET_SAVE = {"rs": "early", "bm": "souls"}


class Skip(Exception):
    pass


class Deadline:
    """A timeout that restarts after the machine slept. The clocks count through sleep on Windows (monotonic too),
    so a sleep shows as a long pause between two calls of expired(), on either clock."""

    def __init__(self, timeout, mono=time.monotonic, wall=time.time):
        self.timeout, self.mono, self.wall = timeout, mono, wall
        self.start = self.last_mono = mono()
        self.last_wall = wall()

    def expired(self):
        """Call every POLL seconds."""
        mono, wall = self.mono(), self.wall()
        if mono - self.last_mono > SLEEP_JUMP or wall - self.last_wall > SLEEP_JUMP:
            self.start = mono
        self.last_mono, self.last_wall = mono, wall
        return mono - self.start > self.timeout


def run_exe(cmd, timeout=RUN_TIMEOUT, popen=subprocess.Popen, mono=time.monotonic, wall=time.time):
    """subprocess.run(cmd, capture_output=True, text=True, timeout=timeout) with a Deadline instead of the timeout."""
    with popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True) as p:
        try:
            deadline = Deadline(timeout, mono, wall)
            while True:
                try:
                    out, err = p.communicate(timeout=POLL)
                    return subprocess.CompletedProcess(cmd, p.returncode, out, err)
                except subprocess.TimeoutExpired:  # raised after a sleep too, with a negative time: ignore it
                    if deadline.expired():
                        raise RuntimeError(f"timeout after {timeout} s") from None
        except BaseException:
            p.kill()
            raise


class Smoke:
    def __init__(self, exe, work):
        self.exe, self.work = exe, Path(work)
        self.n = 0

    # ---------- files ----------
    def rom(self, ver, patched):
        p = ROOT / "build" / f"bn4_{ver}_overhaul.gba" if patched else ROOT / "roms" / f"bn4_{ver}_us.gba"
        if not p.exists():
            raise Skip(f"missing {p.relative_to(ROOT)}")
        return p

    def save(self, ver, kind, flags=(), state=(), clear=()):
        """A temporary .sav made from a community save, optionally with event flags set (`flags`) or cleared
        (`clear`) and game-state bytes changed (checksum fixed). Returns the path of a fresh copy for each call."""
        src = ROOT / "ref" / "saves" / SAVE_FILES[(ver, kind)]
        if not src.exists():
            raise Skip(f"missing ref/saves/{src.name}")
        sram, _ = savetool.read_sram(src)
        sram = bytearray(sram[:0x8000])
        if flags or state or clear:
            sram = bytearray(edit_save(bytes(sram), flags, state, clear))
        self.n += 1
        dst = self.work / f"s{self.n}.sav"
        dst.write_bytes(sram)
        return dst

    # ---------- emulator ----------
    def run(self, rom, sav, frames, inp, shot=False):
        """Boots `rom` with `sav`, runs `frames` frames with the input script; returns (EWRAM dump, BMP path)."""
        self.n += 1
        dump = self.work / f"r{self.n}.ram"
        bmp = self.work / f"r{self.n}.bmp"
        cmd = [str(self.exe), str(rom), "--save", str(sav), "--test", str(frames), "--input", inp, "--dump", str(dump)]
        if shot:
            cmd += ["--shot", str(bmp)]
        r = run_exe(cmd)
        if r.returncode != 0 or "dump=" not in r.stdout:
            raise RuntimeError(f"mmbn4.exe failed ({r.returncode}): {r.stdout[-200:]} {r.stderr[-200:]}")
        return dump.read_bytes(), bmp


# ---------- save editing ----------
def edit_save(sram, flags, state, clear=()):
    """Set (or clear) event flags and game-state bytes in a decoded save image, fix the checksum, re-scramble.
    Format: docs/re/save-and-flags.md §1.2 (same code path as savetool.decode)."""
    dec, blk, ver, _ = savetool.decode(sram)
    if not ver:
        raise RuntimeError("save checksum invalid")
    dec = bytearray(dec)
    for f in flags:
        dec[blk + 0x118 + (f >> 3)] |= 0x80 >> (f & 7)
    for f in clear:
        dec[blk + 0x118 + (f >> 3)] &= ~(0x80 >> (f & 7)) & 0xFF
    for off, val in state:
        dec[blk + off] = val
    prog = blk + savetool.PROGRESS
    dec[prog + 0x34:prog + 0x38] = b"\0\0\0\0"
    const = {"Red Sun": 0x16, "Blue Moon": 0x22}[ver]
    dec[prog + 0x34:prog + 0x38] = struct.pack("<I", sum(dec) + const)
    key = sram[savetool.KEY_AT]
    out = bytearray(sram)
    for i in range(savetool.SRAM_USED):
        out[i] = dec[i] ^ key
    out[savetool.KEY_AT:savetool.KEY_AT + 4] = sram[savetool.KEY_AT:savetool.KEY_AT + 4]
    return bytes(out)


# ---------- RAM helpers ----------
def block(ram):
    return 0x2130 + (struct.unpack_from("<I", ram, 0x1550)[0] & 0x1FE)


def flag(ram, f):
    return bool(ram[block(ram) + 0x118 + (f >> 3)] & (0x80 >> (f & 7)))


def hp_memory_prices(ram):
    """(shop, slot, price) of every HP Memory (type 1, item 160) in the live shop stock (save slot +0x58)."""
    st = block(ram) + 0x164C
    out = []
    for shop in range(16):
        for slot in range(8):
            e = ram[st + shop * 0x40 + slot * 8: st + shop * 0x40 + slot * 8 + 8]
            if e[0] == 1 and struct.unpack_from("<H", e, 2)[0] == 160:
                out.append((shop, slot, struct.unpack_from("<H", e, 6)[0]))
    return out


def bmp_region(path, x0, y0, x1, y1):
    """Raw pixel bytes of a rectangle of a 24/32-bit uncompressed BMP (SDL_SaveBMP output)."""
    d = Path(path).read_bytes()
    off, w, h, bpp = struct.unpack_from("<I", d, 10)[0], *struct.unpack_from("<ii", d, 18), struct.unpack_from("<H", d, 28)[0]
    bpp //= 8
    stride = (w * bpp + 3) & ~3
    rows = []
    for y in range(y0, y1):
        ry = (h - 1 - y) if h > 0 else y
        rows.append(d[off + ry * stride + x0 * bpp: off + ry * stride + x1 * bpp])
    return b"".join(rows)


def presses(frame, keys, gap=20):
    """Input script text: tap each key in `keys` (a list) every `gap` frames, starting at `frame`."""
    out = []
    for i, k in enumerate(keys):
        out += [f"{frame + i * gap}={k}", f"{frame + i * gap + 6}="]
    return ",".join(out)


# ---------- the checks ----------
def check_shop_table(s):
    """New-game shop stock: read the table straight from the vanilla and the patched ROM files."""
    for ver in VERSIONS:
        a = s.rom(ver, False).read_bytes()
        b = s.rom(ver, True).read_bytes()
        at = SHOP_STOCK_INIT[ver] - 0x08000000
        va, vb = a[at:at + SHOP_STOCK_SIZE], b[at:at + SHOP_STOCK_SIZE]
        changed = 0
        hp_a = hp_b = 0
        for i in range(0, SHOP_STOCK_SIZE, 8):
            ea, eb = va[i:i + 8], vb[i:i + 8]
            pa, pb = struct.unpack_from("<H", ea, 6)[0], struct.unpack_from("<H", eb, 6)[0]
            if ea[:6] != eb[:6]:
                raise AssertionError(f"{ver}: stock entry {i // 8} changed in more than its price")
            if ea[0] == 1 and struct.unpack_from("<H", ea, 2)[0] == 160:
                hp_a += pa
                hp_b += pb
            if pa != pb:
                changed += 1
                # 40%, rounded the way the patch rounds (exact for these prices, within 1 otherwise)
                if abs(pb * 5 - pa * 2) > 5:
                    raise AssertionError(f"{ver}: entry {i // 8} price {pa} -> {pb} is not 40%")
        # 14 lines at 40%, each rounded to 100Z: the total is 83,000Z give or take the rounding
        if hp_a != 2077 or abs(hp_b - 830) > 7:
            raise AssertionError(f"{ver}: HP Memory total {hp_a * 100:,}Z -> {hp_b * 100:,}Z, expected 207,700Z -> about 83,000Z")
        # 14 HP Memories + 12 Zenny programs + 4 Unlockers + 4 LocEnemies = 34 slots (patch/README.md, WP-A3)
        if changed != 34:
            raise AssertionError(f"{ver}: {changed} prices changed, expected 34")
    return f"HP Memory 207,700Z -> {hp_b * 100:,}Z (about 40%) and {changed} of 34 WP-A3 prices at 40% (RS, BM)"


def check_shop_migrate(s):
    """An existing save loaded in the patched ROM gets its shop prices synced (SaveLoad hook, WP-A3)."""
    msg = []
    for ver in VERSIONS:
        van, _ = s.run(s.rom(ver, False), s.save(ver, "early"), BOOT_FRAMES, BOOT)
        pat, _ = s.run(s.rom(ver, True), s.save(ver, "early"), BOOT_FRAMES, BOOT)
        a, b = hp_memory_prices(van), hp_memory_prices(pat)
        if not a:
            raise AssertionError(f"{ver}: the save has no HP Memory in its shops (pick another save)")
        if [(x[0], x[1]) for x in a] != [(x[0], x[1]) for x in b]:
            raise AssertionError(f"{ver}: shop slots differ: {a} vs {b}")
        for (sh, sl, pa), (_, _, pb) in zip(a, b):
            if pb * 5 != pa * 2:
                raise AssertionError(f"{ver}: shop {sh} slot {sl}: {pa} -> {pb}, expected 40%")
        msg.append(f"{ver.upper()} {len(a)} HP Memory lines {sum(x[2] for x in a) * 100:,}Z -> {sum(x[2] for x in b) * 100:,}Z")
    return "; ".join(msg)


STATUS_MENU = ",1300=START,1306=,1360=DOWN,1366=,1380=DOWN,1386=,1400=DOWN,1406=,1430=A,1436="


def status_icons(s, ver, rom_patched, sav, keys):
    """Open Menu > MegaMan and press `keys` (list); returns the pixels of the Soul icon columns."""
    t = 1640
    ev = []
    for k in keys:
        ev += [f"{t}={k}", f"{t + 6}="]
        t += 40
    _, bmp = s.run(s.rom(ver, rom_patched), sav, t + 120, BOOT + STATUS_MENU + ",".join([""] + ev), shot=True)
    # the six icons are in two columns left and right of MegaMan's sprite
    return bmp_region(bmp, 8, 30, 44, 110) + bmp_region(bmp, 76, 30, 100, 110)


def check_status_pages(s):
    """The status screen shows the Souls in pages of 6: 2 pages with 9/11 Souls (R wraps), 3 pages with 13 Souls."""
    msg = []
    for ver in VERSIONS:
        sav = s.save(ver, "souls")
        van_0 = status_icons(s, ver, False, sav, [])
        van_r = status_icons(s, ver, False, sav, ["R"])
        if van_0 != van_r:
            raise AssertionError(f"{ver}: vanilla changed on R (the check is not valid)")
        p1 = status_icons(s, ver, True, sav, [])
        p2 = status_icons(s, ver, True, sav, ["R"])
        back = status_icons(s, ver, True, sav, ["R", "L"])
        wrap2 = status_icons(s, ver, True, sav, ["R", "R"])
        if p2 == p1:
            raise AssertionError(f"{ver}: R did not change the page")
        if back != p1:
            raise AssertionError(f"{ver}: R then L did not return to page 1")
        if wrap2 != p1:
            raise AssertionError(f"{ver}: two R presses did not wrap to page 1 (9/11 Souls)")

        sav13 = s.save(ver, "souls", flags=range(0x17, 0x24))
        q1 = status_icons(s, ver, True, sav13, [])
        q2 = status_icons(s, ver, True, sav13, ["R"])
        q3 = status_icons(s, ver, True, sav13, ["R", "R"])
        wrap3 = status_icons(s, ver, True, sav13, ["R", "R", "R"])
        if q2 == q1:
            raise AssertionError(f"{ver} (13 Souls): R did not change the page")
        if q3 in (q1, q2):
            raise AssertionError(f"{ver} (13 Souls): the third page looks like page 1 or 2")
        if wrap3 != q1:
            raise AssertionError(f"{ver} (13 Souls): three R presses did not wrap to page 1")
        msg.append(f"{ver.upper()} 2 pages (9/11 Souls), 3 pages (13 Souls)")
    return "; ".join(msg)


def check_tuner(s):
    """Talk to the Frequency Tuner NPC in Higsby's: Yes sets flag 0x0E58 (Auto -> Tier 1)."""
    msg = []
    walk = ",1200=LEFT,1500=DOWN,1700="                       # to the Tuner (the room's walls stop the player)
    talk = "," + presses(1750, ["A", "A", "A", "A"])
    for ver in VERSIONS:
        sav = s.save(ver, "souls", state=HIGSBYS_STATE)
        pat, _ = s.run(s.rom(ver, True), sav, 2000, BOOT + walk + talk)
        van, _ = s.run(s.rom(ver, False), sav, 2000, BOOT + walk + talk)
        idle, _ = s.run(s.rom(ver, True), sav, 2000, BOOT)
        if flag(idle, 0x0E58) or flag(idle, 0x0E59):
            raise AssertionError(f"{ver}: Tuner flags already set before the talk")
        if flag(van, 0x0E58) or flag(van, 0x0E59):
            raise AssertionError(f"{ver}: vanilla ROM set a Tuner flag")
        if not flag(pat, 0x0E58) or flag(pat, 0x0E59):
            raise AssertionError(f"{ver}: expected Tier 1 (0x0E58 set, 0x0E59 clear), got "
                                 f"{flag(pat, 0x0E58)}/{flag(pat, 0x0E59)}")
        msg.append(f"{ver.upper()} Auto -> Tier 1")
    return "; ".join(msg)


def check_mystery_data(s):
    """The two Blue Mystery Data (Z-Saver in Undernet 1, GP Power in ACDC Area 2): walk to each and open it."""
    msg = []
    for ver in VERSIONS:
        for name, (grp, mid), (x, y), fl in MYSTERY_DATA:
            # a save moved next to the Mystery Data (map, X, Y in 16.16 fixed point; 30 units left of it)
            state = ((4, grp), (5, mid)) + tuple(
                (0x38 + i, b) for i, b in enumerate(struct.pack("<ii", int((x - 30) * 65536), int(y * 65536))))
            sav = s.save(ver, NET_SAVE[ver], state=state)
            # walk right onto the data (frames 1300-1342), then press A (opens it, text boxes) 8 times
            walk = ",1300=RIGHT,1342=," + presses(1360, ["A"] * 8, gap=25)
            idle, _ = s.run(s.rom(ver, True), sav, 1700, BOOT)
            pat, _ = s.run(s.rom(ver, True), sav, 1700, BOOT + walk)
            van, _ = s.run(s.rom(ver, False), sav, 1700, BOOT + walk)
            if flag(idle, fl):
                raise AssertionError(f"{ver}: {name}: flag 0x{fl:04X} already set before the pickup")
            if flag(van, fl):
                raise AssertionError(f"{ver}: {name}: the vanilla ROM set flag 0x{fl:04X}")
            if not flag(pat, fl):
                raise AssertionError(f"{ver}: {name}: flag 0x{fl:04X} not set, the Mystery Data was not picked up")
        msg.append(f"{ver.upper()} Z-Saver and GP Power picked up (taken flags set)")
    return "; ".join(msg)


CHIP_TABLE, CHIP_ENTRY = 0x197EC, 0x2C                   # same in RS and BM
CHIP_ART_START, CHIP_ART_SIZE = 0x087FAA70, 0xC00        # FS_CHIP_ART (patch/src/common/defines.asm)


def check_chip_art(s):
    """Duo / GP Power art pointers lead to non-blank art in the WP-D2 block (vanilla: EWRAM pointers)."""
    msg = []
    for ver in VERSIONS:
        pat, van = s.rom(ver, True).read_bytes(), s.rom(ver, False).read_bytes()
        for cid, name in ((0x137, "Duo"), (0x138, "GP Power")):
            rec = CHIP_TABLE + cid * CHIP_ENTRY + 0x20
            icon, img, pal = struct.unpack_from("<III", pat, rec)
            if struct.unpack_from("<I", van, rec + 4)[0] >> 24 != 0x02:
                raise AssertionError(f"{ver}: vanilla {name} picture pointer is not in EWRAM")
            for what, ptr, size in (("icon", icon, 0x80), ("picture", img, 0x540), ("palette", pal, 0x20)):
                if not CHIP_ART_START <= ptr < CHIP_ART_START + CHIP_ART_SIZE:
                    raise AssertionError(f"{ver}: {name} {what} pointer 0x{ptr:08X} is outside the art block")
                data = pat[ptr - 0x08000000:ptr - 0x08000000 + size]
                if len(set(data)) < 2:
                    raise AssertionError(f"{ver}: {name} {what} is blank")
        msg.append(f"{ver.upper()} Duo and GP Power art present")
    return "; ".join(msg)


def check_pet_place(s):
    """The PC port's PET area name (read from the ROM) for two saves."""
    msg = []
    for ver, kind, want in (("rs", "early", "82,00 MeteorComp1"), ("bm", "souls", "8D,01 WaterComp")):
        sav = s.save(ver, kind)
        r = run_exe([str(s.exe), str(s.rom(ver, True)), "--save", str(sav), "--test", str(BOOT_FRAMES), "--input", BOOT])
        got = next((l[6:] for l in r.stdout.splitlines() if l.startswith("place=")), None)
        if got != want:
            raise AssertionError(f"{ver}: expected place={want}, got {got}")
        msg.append(f"{ver.upper()} {want}")
    return "; ".join(msg)

NPC_POOL, NPC_SLOT_SIZE, NPC_SLOTS = 0x6140, 0xD8, 16    # EWRAM 0x02006140 (offset in the dump)
NPC_IDLE_TALK_LOOP = {"rs": 0x080A8EE8, "bm": 0x080A8EF4}  # patch/src/*/version.asm; slot +0x50 holds it (+2 once running)


def signal_npcs(ram, ver):
    """Active NPC-pool slots whose script pointer (+0x50) is the idle-talk loop: only Duo's signal in Meteor Comp 1
    (the three vanilla NPCs there run their own scripts; the hidden signal sits on its hide script)."""
    n = 0
    for i in range(NPC_SLOTS):
        o = NPC_POOL + i * NPC_SLOT_SIZE
        ptr = struct.unpack_from("<I", ram, o + 0x50)[0]
        loop = NPC_IDLE_TALK_LOOP[ver]
        if ram[o] != 0 and loop <= ptr < loop + 0x10:
            n += 1
    return n


def check_duo_signal(s):
    """Duo's signal NPC in Meteor Comp 1 (200,150): only with Game Clear flag 0x0500 and only on the patched ROM."""
    pos = tuple((0x38 + i, b) for i, b in enumerate(struct.pack("<ii", 200 * 65536, 150 * 65536)))
    # RS: save 4440 is already in Meteor Comp 1 (82,00), not cleared. BM: the "souls" save (cleared, in the net)
    # moved to (82,00); flag 0x0500 is cleared for the "without" case.
    setups = {"rs": ("early", pos), "bm": ("souls", ((4, 0x82), (5, 0x00)) + pos)}
    want = {(True, False): 0, (True, True): 1, (False, False): 0, (False, True): 0}
    for ver, (kind, state) in setups.items():
        got = {}
        for patched in (True, False):
            for on in (False, True):
                sav = s.save(ver, kind, flags=(0x0500,) if on else (), clear=() if on else (0x0500,), state=state)
                ram, _ = s.run(s.rom(ver, patched), sav, 1500, BOOT)
                if flag(ram, 0x0500) != on:
                    raise AssertionError(f"{ver}: flag 0x0500 is {flag(ram, 0x0500)} (expected {on})")
                got[(patched, on)] = signal_npcs(ram, ver)
        if got != want:
            raise AssertionError(f"{ver}: signal NPC count (patched/vanilla, flag clear/set) expected {want}, got {got}")
    return "RS and BM: signal NPC only with flag 0x0500 on the patched ROM (not without it, not on vanilla)"


# ---------- WP-D5: Program Advances with `*` chips ----------
STAR, NO_CHIP = 0x1A, 0xFFFF
ENCOUNTER_CHECK, ENCOUNTER_TABLES = 0x080F5370, 0x080F54B4   # RS; [ [ [TABLES]+4 ] ] = net 0x80, map 0, record 0
PA_WALK = [f"{1300 + 200 * i}={'RIGHT' if i % 2 == 0 else 'LEFT'}" for i in range(6)] + ["2500="]
PA_SETUPS = {"bm": (PA_WALK, 3000, 3600, False), "rs": ([], 1500, 2000, True)}  # walk, first key, frames, forced
PICK3 = ["A", "RIGHT", "A", "RIGHT", "A", "START", "A"]
PA_CASES = [  # name, version, folder chip ids (cycled over 90 slots), keys, hand (patched), hand (vanilla or None)
    ("GigaCan1 from Cannon * * *", "bm", [0x01], PICK3, (0x143, NO_CHIP, NO_CHIP), (0x01, 0x01, 0x01)),
    ("LifeSrd from Sword * WideSwrd * LongSwrd *", "bm", [0x30, 0x31, 0x32],
     ["A", "RIGHT", "RIGHT", "RIGHT", "A", "LEFT", "LEFT", "A", "START", "A"], (0x158, NO_CHIP, NO_CHIP), None),
    ("Red Sun: GigaCan1 from Cannon * * *", "rs", [0x01], PICK3, (0x143, NO_CHIP, NO_CHIP), (0x01, 0x01, 0x01)),
]


def forced_battle_rom(src, dst):
    """Copy of a Red Sun ROM whose encounter check always returns one battle record (test only)."""
    rom = bytearray(src.read_bytes())
    u32 = lambda a: struct.unpack_from("<I", rom, a - 0x08000000)[0]  # noqa: E731
    record = u32(u32(u32(u32(ENCOUNTER_TABLES) + 4)))
    o = ENCOUNTER_CHECK - 0x08000000
    rom[o:o + 8] = struct.pack("<HHI", 0x4800, 0x4770, record)        # ldr r0, [pc]; bx lr; .word record
    dst.write_bytes(rom)
    return dst


def wildcard_cases(s, shot_dir=None):
    """Runs PA_CASES; yields (name, label, phase, hand ids, ok)."""
    for n, (name, ver, chips, keys, want_p, want_v) in enumerate(PA_CASES):
        walk, start, frames, forced = PA_SETUPS[ver]
        folder = [chips[k % len(chips)] | STAR << 9 for k in range(90)]
        sav = s.save(ver, NET_SAVE[ver], state=tuple((0x4FC + 2 * k + b, (folder[k] >> 8 * b) & 0xFF)
                                                     for k in range(90) for b in (0, 1)))
        inp = ",".join(walk + [f"{start + 30 * i}={k},{start + 6 + 30 * i}=" for i, k in enumerate(keys)])
        for patched, want in ((True, want_p), (False, want_v)):
            if want is None:
                continue
            label = "patched" if patched else "vanilla"
            rom = s.rom(ver, patched)
            if forced:
                rom = forced_battle_rom(rom, s.work / f"forced_{ver}_{label}.gba")
            ram, bmp = s.run(rom, sav, frames, BOOT + "," + inp, shot=shot_dir is not None)
            if shot_dir is not None:
                shutil.copy(bmp, Path(shot_dir) / f"pa{n}_{label}.bmp")
            ids = struct.unpack_from("<3H", ram, 0x33000)
            codes = struct.unpack_from("<3H", ram, 0x33030)
            ok = ram[0x35811] == 0x0C and ids == want and all(c == STAR for c, i in zip(codes, ids) if i != NO_CHIP)
            yield name, label, ram[0x35811], ids, ok


def check_wildcard_pa(s):
    """WP-D5: three `*` chips form a PA in battle (GigaCan1 in RS and BM, LifeSrd in BM); vanilla keeps the chips."""
    for name, label, phase, ids, ok in wildcard_cases(s):
        if not ok:
            raise AssertionError(f"{name}, {label}: phase {phase:#x}, hand {[hex(i) for i in ids]}")
    return "Cannon * * * -> GigaCan1 (RS, BM; vanilla keeps 3 Cannons), Sword/WideSwrd/LongSwrd * -> LifeSrd (BM)"


# ---------- plans C-1/C-2: ROM-traced C in the live game ----------
# Functions the game itself must reach in the runs; the others (IncPlaythrough at game clear, the iso
# camera, ...) only get the synthetic calls.
def hle_required(s):
    """The hooks the game itself must reach in the runs (`mmbn4 --hle-required`, the table's `required` flags);
    the others (IncPlaythrough at game clear, the iso camera, ...) only get the synthetic calls."""
    r = run_exe([str(s.exe), "--hle-required"], timeout=60)
    names = [n for n in r.stdout.strip().split(",") if n]
    if r.returncode != 0 or not names:
        raise AssertionError(f"mmbn4 --hle-required failed (exit {r.returncode})")
    return names


HLE_RUNS = (("bm", 5500), ("rs", 4000))  # net walk + random battle; forced battle
HLE_FUZZ = 200  # synthetic calls per function after each run


def hle_run(s, ver, frames, mutate=None, fuzz=0):
    """Runs `mmbn4 --hle check` on the vanilla ROM; returns (exit code, {function: (calls, ok, bad)})."""
    walk, start, _, forced = PA_SETUPS[ver]
    sav = s.save(ver, NET_SAVE[ver])
    rom = s.rom(ver, False)
    if forced:
        rom = forced_battle_rom(rom, s.work / f"forced_{ver}_hle.gba")
    fight = [f"{start + 60 * i}=A,{start + 6 + 60 * i}=" for i in range(41)]
    inp = ",".join([BOOT] + walk + fight)
    cmd = [str(s.exe), str(rom), "--save", str(sav), "--test", str(frames), "--input", inp, "--hle", "check"]
    if mutate:
        cmd += ["--hle-mutate", mutate]
    if fuzz:
        cmd += ["--hle-fuzz", str(fuzz)]
    r = run_exe(cmd)
    res = {}
    for line in r.stdout.splitlines():
        f = line.split()
        if len(f) >= 3 and f[0] == "check" and f[2].startswith("calls="):
            kv = dict(x.split("=", 1) for x in f[2:] if "=" in x)
            res[f[1]] = (int(kv["calls"]), int(kv.get("ok", 0)), int(kv.get("bad", 0)))
    if not res:
        raise RuntimeError(f"mmbn4.exe --hle check gave no report ({r.returncode}): {r.stderr[-200:]}")
    return r.returncode, res


def check_hle(s):
    """Plans C-1 to C-4: the hooked C functions match the asm call for call (RS, BM, game and random inputs), and a broken one is caught."""
    total, reached, funcs = 0, set(), set()
    for ver, frames in HLE_RUNS:
        code, res = hle_run(s, ver, frames, fuzz=HLE_FUZZ)
        bad = {n: v for n, v in res.items() if v[2]}
        if code != 0 or bad:
            raise AssertionError(f"{ver}: mismatches {bad} (exit {code})")
        short = [n for n, v in res.items() if v[0] < HLE_FUZZ]
        if short:
            raise AssertionError(f"{ver}: no synthetic calls for {short}")
        total += sum(v[0] for v in res.values())
        reached |= {n for n, v in res.items() if v[0] > HLE_FUZZ}
        funcs |= set(res)
    required = hle_required(s)
    missing = [n for n in required if n not in reached]
    if missing:
        raise AssertionError(f"not reached by the game: {missing}")
    code, res = hle_run(s, "bm", HLE_RUNS[0][1], mutate="GetRNG")
    if code == 0 or not res.get("GetRNG", (0, 0, 0))[2]:
        raise AssertionError(f"mutated GetRNG not caught (exit {code}, {res.get('GetRNG')})")
    return (f"{total} calls of {len(funcs)} functions match the asm (RS, BM; the {len(required)} required reached by the game, "
            f"{HLE_FUZZ} random calls each per run); a broken GetRNG is caught")


CHECKS = [
    ("shop-table", check_shop_table),
    ("shop-migrate", check_shop_migrate),
    ("status-pages", check_status_pages),
    ("tuner", check_tuner),
    ("mystery-data", check_mystery_data),
    ("chip-art", check_chip_art),
    ("pet-place", check_pet_place),
    ("duo-signal", check_duo_signal),
    ("wildcard-pa", check_wildcard_pa),
    ("hle", check_hle),
]


def find_exe():
    for a in ("arm64", "x64"):
        p = ROOT / "build" / f"pc-{a}" / "Release" / "mmbn4.exe"
        if p.exists():
            return p
    return None


def rust_binary():
    """The built mmbn-qa binary, or None (also None when MMBN_PY_TOOLS=1 asks for the Python path)."""
    if os.environ.get("MMBN_PY_TOOLS") == "1":
        return None
    exe = "mmbn-qa.exe" if os.name == "nt" else "mmbn-qa"
    p = ROOT / "decomp" / "tools" / "rust" / "target" / "release" / exe
    return p if p.exists() else None


def main():
    rs = rust_binary()
    if rs:
        return subprocess.call([str(rs), "smoke", "--root", str(ROOT)] + sys.argv[1:])
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("-k", help="only checks whose name contains this")
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--exe")
    a = ap.parse_args()
    if a.list:
        for n, f in CHECKS:
            print(f"{n}: {(f.__doc__ or '').strip().splitlines()[0]}")
        return 0
    exe = Path(a.exe) if a.exe else find_exe()
    if not exe or not exe.exists():
        print("mmbn4.exe not found: run python ports/pc/build_pc.py (or pass --exe)")
        return 1
    work = tempfile.mkdtemp(prefix="ve-smoke-")
    s = Smoke(exe, work)
    fails = 0
    try:
        for name, fn in CHECKS:
            if a.k and a.k not in name:
                continue
            try:
                print(f"PASS {name}: {fn(s)}")
            except Skip as e:
                print(f"SKIP {name}: {e}")
            except Exception as e:  # noqa: BLE001
                fails += 1
                print(f"FAIL {name}: {e}")
    finally:
        shutil.rmtree(work, ignore_errors=True)
    print("smoke test:", "FAILED" if fails else "ok")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
