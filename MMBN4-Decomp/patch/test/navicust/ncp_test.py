#!/usr/bin/env python3
"""In-game tests for WP-D6 StatMAX and WP-D7 Custom3, driving the PC port headlessly (`mmbn4.exe --test`).

  python patch/test/navicust/ncp_test.py [--ver rs|bm] [-k SUBSTRING] [--shots DIR]   (run from MMBN4-Decomp/)

Needs, as the smoke test does (all gitignored): both patched ROMs (`python patch/build.py`), the PC port
(`python ports/pc/build_pc.py`), `roms/bn4_{rs,bm}_us.gba` and the community saves in `ref/saves/`.
Every run uses copies in a temporary folder that is deleted at the end. Results: docs/tests/wp-d6-d7.md.

Method. A community save is edited (checksum fixed): the Navi Customizer is emptied (grid, placed list, colour
list and colour count), Library flags or inventory counts are changed as the case needs, and the real menus are
driven with timed button presses (START > MegaMan > NaviCust). Values are read from the EWRAM dump.

Two kinds of test-only ROM copies (never written to the repo):
- forced battle (Red Sun): the smoke test's encounter patch, loaded on top of a save state made with the normal
  patched ROM, because the Red Sun net save has no random battles;
- forced Soul (the `clamp` group only): `bl BN4_EMOTION` in CustomScreen_Init replaced by constants, so the first Custom screen sees
  SearchSoul, JunkSoul or NumberSoul. This exercises the hand clamp, not a real Soul Unison.

The `cursor`, `unison`, `junk2`, `dark` and `evil` groups force nothing in RAM: they play the battle's Custom
screens (cursor, picks, UNITE, later turns) from a save state made at the first one. Only the save is edited: the
folder is filled with chips of the wanted kind, so UNITE is offered; `unison` sets a Soul's flag if the save lacks
it (with the pseudo-chip key, and the key of the folder's chip); `evil` lowers the karma and its check word. `boss` uses a third test-only ROM copy (the encounter check returns the Duo story
battle, both versions). `duogrant` (T2) uses a fourth: the encounter check returns the patch's Duo V1 rematch record,
and `--poke16` holds Duo's HP at 0 from the first turn, so his own deletion state pays the grant.
"""
import argparse
import shutil
import struct
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]            # MMBN4-Decomp/
sys.path[:0] = [str(ROOT / "patch" / "test" / "smoke"), str(ROOT / "patch" / "tools")]
import savetool  # noqa: E402
import smoke  # noqa: E402

CUSTOM3, STATMAX, CUSTOM1_GROUP = 0x144, 0x160, range(0xC8, 0xCC)
GIVEN_C3, GIVEN_STATMAX, LIB_FLAGS = 0x0E74, 0x0E73, 0x16C0
INV, GRID, PLACED, PLACED_END, COLOURS, COLOUR_COUNT = 0x14B8, 0x2410, 0x2434, 0x2500, 0x190, 0x14
ITEM_CHECK, ITEM_CHECK_TABLE = 0x3638, 0x240           # block offset / absolute save offset
TOOLKIT = 0x9E70                                       # eToolkit, EWRAM offset
HAND_SIZE, SOUL_STATE, CUSTOM_STATE = 0x36451, 0x3644F, 0x36440
DECK, HAND_QUEUE, BATTLE_PHASE, MOOD = 0x3BE80, 0x33000, 0x35811, 0x3BEC0
FOLDER = 0x4FC                                         # block offset: 3 folders of 30 u16 (id | code << 9)
STAR = 26
SOUL_FLAG0 = 0x17                                      # event flag of Soul 1
CHIP_KEYS, CHIP_KEY_TABLE = 0x37CC, 0x670              # block offset / absolute save offset
KARMA = 0x2D30 + 0x36                                  # block offset: MegaMan's NaviStats +0x36, u16
KARMA_SHADOW = 0x3CE8                                  # u32 = karma ^ key; a mismatch puts the karma back to 500
RECYCLE_COUNT = 0x364A8                                # chips JunkSoul can recycle
# BN4_ENCOUNTER_CHECK and BN4_STORY_BATTLES record 6 (Duo: enemy 0xB4, mode 0x13), per version
DUO_FORCE = {"rs": (0x080F5370, 0x080FA948), "bm": (0x080F537C, 0x080FA954)}
BOSS_FLAG = 0x0416

# menu path, then helpers. "wN" waits N frames, anything else is a key tapped for 6 frames (20 frames apart).
T0 = 1300
OPEN_STATUS = "START w40 DOWN DOWN DOWN w10 A w150"
OPEN_NCP = OPEN_STATUS + " A w280"
QUIT_NCP = "B w100 A w100 A w100 A w200"              # "Quit the NaviCust program?" > Yes; back on MegaMan
CLOSE_MENU = "B w150 B w150"
RUN = "START w20 A w200 A w80 A w80 A w80 A w80"       # Run!, then dismiss the result texts
ENCOUNTER_WALK = " ".join(["HOLD:RIGHT:180 HOLD:LEFT:180"] * 3)


def timeline(tokens, t0=T0, boot=True):
    """(input script, frame after the last token). `HOLD:KEY:N` holds a key for N frames."""
    t, ev = t0, []
    for k in tokens.split():
        if k[0] == "w":
            t += int(k[1:])
        elif k.startswith("HOLD:"):
            _, key, n = k.split(":")
            ev += [f"{t}={key}", f"{t + int(n)}="]
            t += int(n) + 20
        else:
            ev += [f"{t}={k}", f"{t + 6}="]
            t += 20
    return ",".join([smoke.BOOT] * boot + ev), t


# ---------- save ----------
class Save:
    def __init__(self, sps):
        src = ROOT / "ref" / "saves" / f"mega-man-battle-network-4.{sps}.sps"
        if not src.exists():
            raise smoke.Skip(f"missing ref/saves/{src.name}")
        sram, _ = savetool.read_sram(src)
        self.sram = bytes(sram[:0x8000])
        self.dec, self.blk, version, _ = savetool.decode(self.sram)
        self.ver = "rs" if version == "Red Sun" else "bm"
        self.flags_on, self.flags_off, self.bytes = [], [], {}
        for o in range(GRID, GRID + 25):
            self.bytes[o] = 0
        for o in range(PLACED, PLACED_END):
            self.bytes[o] = 0
        for a in range(COLOURS, COLOURS + 0x20):       # absolute save offset, not block-relative
            self.bytes[a - self.blk] = 0xFF
        self.bytes[COLOUR_COUNT] = 0

    def inv(self, item):
        return self.bytes.get(INV + item, self.dec[self.blk + INV + item])

    def give(self, item, n=1):
        """Put `n` copies in the inventory, with the matching item check byte (the game reads an item whose
        check byte is wrong as not owned: sub_08006394)."""
        def check_byte(i):
            return self.dec[self.blk + ITEM_CHECK + i] ^ self.dec[ITEM_CHECK_TABLE + i]
        key = check_byte(next(j for j in range(0xC4, 0x17C) if self.dec[self.blk + INV + j]))
        self.bytes[INV + item] = n
        self.bytes[ITEM_CHECK + item] = self.dec[ITEM_CHECK_TABLE + item] ^ key

    def library(self, cls):
        """Chip ids the game's GetLibraryCount{Standard,Mega} counts in this save's version (ids 0..0x13F;
        record +9 bit 0x40, +0x16 bit 0 clear, +8 the class; Mega also skips the other version's chips)."""
        rom = (ROOT / "roms" / f"bn4_{self.ver}_us.gba").read_bytes()
        out = []
        for i in range(0x140):
            r = rom[savetool.CHIP_TABLE + i * savetool.CHIP_SIZE:][:savetool.CHIP_SIZE]
            other = {"rs": 8, "bm": 4}[self.ver] if cls == "mega" else 0
            if r[9] & 0x40 and not r[0x16] & (1 | other) and r[8] == {"standard": 0, "mega": 1}[cls]:
                out.append(i)
        return out

    def owned(self, cls):
        def on(f):
            return f not in self.flags_off and (f in self.flags_on or
                                               bool(self.dec[self.blk + 0x118 + (f >> 3)] & (0x80 >> (f & 7))))
        return [i for i in self.library(cls) if on(LIB_FLAGS + i)]

    def set_library(self, cls, count):
        """Make exactly `count` chips of a class registered."""
        have = self.owned(cls)
        if len(have) > count:
            self.flags_off += [LIB_FLAGS + i for i in have[count:]]
        else:
            rest = [i for i in self.library(cls) if i not in have]
            self.flags_on += [LIB_FLAGS + i for i in rest[:count - len(have)]]
        assert len(self.owned(cls)) == count, (cls, len(self.owned(cls)), count)

    def list_index(self, item, also=()):
        """Position of `item` in the Navi Customizer list (nothing placed): the owned ids below it."""
        return sum(1 for i in range(0xC4, item) if self.inv(i) or i in also)

    def chip_key(self, cid):
        """The anti-cheat key a chip the save never obtained lacks (BN4_CHIP_GATE: [eToolkit +0x84][id] =
        [0x02000670 + id] ^ SAVE_XOR_KEY_1). Without it a folder chip shows no art and offers no UNITE."""
        self.bytes[CHIP_KEYS + cid] = self.dec[CHIP_KEY_TABLE + cid] ^ {"rs": 0x64, "bm": 0x47}[self.ver]

    def give_soul(self, state):
        """Give a Soul the save lacks, as the story does: its event flag and its pseudo-chip key
        (decomp/notes/soul-grant.md)."""
        flag, cid = SOUL_FLAG0 + state - 1, 0x161 + state - 1
        if self.dec[self.blk + 0x118 + (flag >> 3)] & (0x80 >> (flag & 7)):
            return
        self.flags_on.append(flag)
        self.chip_key(cid)

    def set_karma(self, karma):
        """MegaMan's karma and its check word (CheckNaviStatShadow, sub_08006570)."""
        old = struct.unpack_from("<H", self.dec, self.blk + KARMA)[0]
        shadow = struct.unpack_from("<I", self.dec, self.blk + KARMA_SHADOW)[0] ^ old ^ karma
        for off, raw in ((KARMA, struct.pack("<H", karma)), (KARMA_SHADOW, struct.pack("<I", shadow))):
            for i, b in enumerate(raw):
                self.bytes[off + i] = b

    def folder(self, chips):
        """Fill all three folders, repeating `chips` = [(id, code)]."""
        for k in range(90):
            cid, code = chips[k % len(chips)]
            for b, v in enumerate(struct.pack("<H", cid | code << 9)):
                self.bytes[FOLDER + 2 * k + b] = v

    def first_code(self, cid):
        rom = (ROOT / "roms" / f"bn4_{self.ver}_us.gba").read_bytes()
        return rom[savetool.CHIP_TABLE + cid * savetool.CHIP_SIZE]

    def write(self, path):
        path.write_bytes(smoke.edit_save(self.sram, self.flags_on, self.bytes.items(), self.flags_off))
        return path


# ---------- RAM ----------
class Ram:
    def __init__(self, data):
        self.d = data
        self.blk = smoke.block(data)

    def ptr(self, off):
        return struct.unpack_from("<I", self.d, TOOLKIT + off)[0] - 0x02000000

    def flag(self, f):
        return smoke.flag(self.d, f)

    def inv(self, item):
        return self.d[self.ptr(0x54) + item]

    def placed(self):
        p = self.ptr(0x60)
        return [self.d[p + 8 * i] for i in range(25) if self.d[p + 8 * i]]

    def bugs(self):
        return list(self.d[self.ptr(0x64):self.ptr(0x64) + 16])

    def hp_bonus(self):
        return struct.unpack_from("<H", self.d, self.ptr(0x6C))[0]

    def var(self, n):
        return self.d[self.ptr(0x78) + n]

    def hand(self):
        return self.d[HAND_SIZE]

    def soul(self):
        return self.d[SOUL_STATE]

    def in_battle(self):
        return any(self.d[CUSTOM_STATE:CUSTOM_STATE + 0x68])

    def cs(self, off):                                 # a byte of the Custom screen state
        return self.d[CUSTOM_STATE + off]

    def cursor(self):                                  # (sub-state, row, col): 4 hand, 8 OK, 0xC UNITE
        return self.cs(2), self.cs(0xB), self.cs(0xA)

    def slots(self):                                   # 10 u16: flags << 8 | deck byte offset
        return struct.unpack_from("<10H", self.d, CUSTOM_STATE + 0x20)

    def slot_chip(self, i):
        return struct.unpack_from("<H", self.d, DECK + (self.slots()[i] & 0xFF))[0] & 0x1FF

    def dark_chips(self):                              # the ids SpawnDarkChips chose (0 = none)
        return [v & 0x1FF for v in struct.unpack_from("<2H", self.d, CUSTOM_STATE + 6)]

    def turn(self):
        return (f"Soul {self.cs(0xF)}, emotion {self.cs(0x10)}, mood {self.d[MOOD]:#x}, hand {self.cs(0x11)}, "
                f"slots 8-9 {self.slots()[8]:04x} {self.slots()[9]:04x}")


# ---------- emulator ----------
class Emu:
    def __init__(self, exe, work, shots):
        self.exe, self.work, self.shots, self.n = exe, Path(work), shots, 0

    def rom(self, ver, patched=True):
        p = ROOT / "build" / f"bn4_{ver}_overhaul.gba" if patched else ROOT / "roms" / f"bn4_{ver}_us.gba"
        if not p.exists():
            raise smoke.Skip(f"missing {p.relative_to(ROOT)}")
        return p

    def run(self, rom, sav, inp, frames, name, state_in=None, state_out=None, extra=()):
        self.n += 1
        sav_copy = self.work / f"r{self.n}.sav"       # the port may write the save back
        shutil.copy(sav, sav_copy)
        dump = self.work / f"r{self.n}.ram"
        cmd = [str(self.exe), str(rom), "--save", str(sav_copy), "--test", str(frames), "--dump", str(dump)]
        if inp:
            cmd += ["--input", inp]
        if state_in:
            cmd += ["--state-in", str(state_in)]
        if state_out:
            cmd += ["--state-out", str(state_out)]
        if self.shots:
            cmd += ["--shot", str(self.shots / f"{name}.bmp")]
        cmd += list(extra)
        r = smoke.run_exe(cmd, timeout=900)  # sleep-safe deadline (smoke.Deadline), not subprocess's timeout
        if r.returncode != 0 or "dump=" not in r.stdout or "could not load state" in r.stderr:
            raise RuntimeError(f"mmbn4.exe failed ({r.returncode}): {r.stdout[-200:]} {r.stderr[-200:]}")
        return Ram(dump.read_bytes())

    def play(self, rom, save, tokens, name, tail=60, **kw):
        sav = save.write(self.work / f"{name}.sav")
        inp, end = timeline(tokens)
        return self.run(rom, sav, inp, end + tail, name, **kw)


def forced_soul_rom(src, dst, soul):
    """Test-only copy: CustomScreen_Init gets (emotion 0, `soul`) instead of calling BN4_EMOTION."""
    rom = bytearray(src.read_bytes())
    tail = struct.pack("<HH", 0x7428, 0x73E9)          # strb r0,[r5,#0x10]; strb r1,[r5,#0xf]
    at = rom.find(tail, 0x1DC28, 0x1DD00)
    assert at > 0 and rom.find(tail, at + 1, 0x1DD00) < 0, "CustomScreen_Init site not found"
    rom[at - 4:at] = struct.pack("<HH", 0x2000, 0x2100 | soul)   # movs r0,#0; movs r1,#soul
    dst.write_bytes(rom)
    return dst


# ---------- cases ----------
# Each case yields (row name, ok, values seen).
BATTLE_SAVE = {"rs": "4440", "bm": "4891"}            # both saved in the net
FULL_SAVE = {"rs": "22565", "bm": "4891"}


def ncp_save(ver, sps=None):
    """Battle save with both Libraries at least complete (the RS net save needs flags added)."""
    s = Save(sps or BATTLE_SAVE[ver])
    for cls, full in (("standard", 150), ("mega", 60)):
        if len(s.owned(cls)) < full:
            s.set_library(cls, full)
    return s


def battle(e, ver, save, menu_tokens, name, rom=None):
    """Run `menu_tokens` (from the field), leave the menu, get into a battle; returns (RAM after menu, RAM in battle)."""
    base = rom or e.rom(ver)
    menu = e.play(e.rom(ver), save, menu_tokens, name + "_menu") if menu_tokens else None
    if ver == "bm":
        tokens = (menu_tokens + " " if menu_tokens else "") + ENCOUNTER_WALK
        return menu, e.play(base, save, tokens, name + "_battle", tail=300)
    state = e.work / f"{name}.state"
    e.play(e.rom(ver), save, menu_tokens, name + "_state", state_out=state)
    forced = smoke.forced_battle_rom(base, e.work / f"{name}_forced.gba")
    sav = e.work / f"{name}_state.sav"
    return menu, e.run(forced, sav, None, 900, name + "_battle", state_in=state)


def c_grant(e, ver):
    """Custom3 grant on opening the Navi Customizer."""
    sps = FULL_SAVE[ver]

    def vals(r):
        return f"flag 0x0E74={int(r.flag(GIVEN_C3))}, item 0x144={r.inv(CUSTOM3)}"

    def lib(s):
        return f"Library {len(s.owned('standard'))} Standard, {len(s.owned('mega'))} Mega"

    s = Save(sps)
    before = e.play(e.rom(ver), s, OPEN_STATUS, "a_before")
    yield ("2a save complete, before opening the NaviCust", not before.flag(GIVEN_C3) and before.inv(CUSTOM3) == 0,
           f"{lib(s)}; {vals(before)}")
    one = e.play(e.rom(ver), s, OPEN_NCP, "a_open")
    yield ("2a open the NaviCust: granted", one.flag(GIVEN_C3) and one.inv(CUSTOM3) == 1, vals(one))
    two = e.play(e.rom(ver), s, f"{OPEN_NCP} {QUIT_NCP} A w280", "a_reopen")
    yield ("2a quit and reopen: still one", two.flag(GIVEN_C3) and two.inv(CUSTOM3) == 1, vals(two))
    van = e.play(e.rom(ver, False), s, OPEN_NCP, "a_vanilla")
    yield ("2a control, vanilla ROM: nothing", not van.flag(GIVEN_C3) and van.inv(CUSTOM3) == 0, vals(van))

    for label, cls, n, want in (("2b one short: Standard 149", "standard", 149, 0),
                                ("2b one short: Mega 59", "mega", 59, 0),
                                ("2b boundary: Standard 150, Mega 60", "mega", 60, 1)):
        s = Save(sps)
        s.set_library("standard", 150)
        if len(s.owned("mega")) < 60:
            s.set_library("mega", 60)
        s.set_library(cls, n)
        r = e.play(e.rom(ver), s, OPEN_NCP, f"b_{cls}{n}")
        yield (label, int(r.flag(GIVEN_C3)) == want and r.inv(CUSTOM3) == want, f"{lib(s)}; {vals(r)}")

    s = Save(sps)
    s.flags_on.append(GIVEN_C3)
    s.give(CUSTOM3)
    r = e.play(e.rom(ver), s, OPEN_NCP, "c_owned")
    yield ("2c already owned (flag set, 1 copy): still one", r.flag(GIVEN_C3) and r.inv(CUSTOM3) == 1, vals(r))


def place(save, item, moves="", cursor=0):
    """Tokens to pick `item` from the list (cursor at `cursor`), move the piece and drop it."""
    n = save.list_index(item, also=(CUSTOM3,)) - cursor
    keys = ["DOWN" if n > 0 else "UP"] * abs(n)
    return " ".join(keys + ["A w20", moves, "A w20"])


def battle_values(menu, fight):
    return (f"menu: placed {[hex(x) for x in menu.placed()]}, var 0x12={menu.var(0x12)}, bug counters {menu.bugs()[:8]}; "
            f"battle: hand {fight.hand()}, Soul byte {fight.soul()}")


def c_hand(e, ver):
    """10 chips with Custom3; bug with Custom1."""
    s = ncp_save(ver)
    ctl_menu, ctl = battle(e, ver, s, f"{OPEN_NCP} {RUN} {QUIT_NCP} {CLOSE_MENU}", "h_control")
    yield ("3 control, empty NaviCust: 5 chips", ctl.in_battle() and ctl.hand() == 5, battle_values(ctl_menu, ctl))

    steps = f"{OPEN_NCP} {place(s, CUSTOM3)} {RUN} {QUIT_NCP} {CLOSE_MENU}"
    menu, fight = battle(e, ver, s, steps, "h_c3")
    ok = menu.placed() == [0x84] and menu.var(0x12) == 10 and not any(menu.bugs())
    yield ("3 Custom3 alone, Run: var 0x12 = 10, no bug", ok, battle_values(menu, fight))
    yield ("3 first Custom screen: 10 chips", fight.in_battle() and fight.hand() == 10, f"hand {fight.hand()}")

    s = ncp_save(ver)
    custom1 = next(i for i in CUSTOM1_GROUP if s.inv(i))
    index1 = s.list_index(custom1)
    one_copy = s.inv(custom1) == 1
    first = place(s, custom1, "RIGHT")
    # after dropping Custom1 the cursor stays at its row; a single copy leaves the list
    second = place(s, CUSTOM3, "LEFT", cursor=index1 + int(one_copy))
    menu, fight = battle(e, ver, s, f"{OPEN_NCP} {first} {second} {RUN} {QUIT_NCP} {CLOSE_MENU}", "h_c1c3")
    both = sorted(x >> 2 for x in menu.placed()) == [2, 33]
    yield ("3 Custom1 + Custom3, Run: bug class 3 >= 1", both and menu.bugs()[3] >= 1, battle_values(menu, fight))
    yield ("3 Custom1 + Custom3: hand stays 10", both and fight.hand() == 10, f"hand {fight.hand()}")


def c_clamp(e, ver):
    """Hand clamp, with the Soul byte forced in a test-only ROM."""
    s = ncp_save(ver)
    steps = f"{OPEN_NCP} {place(s, CUSTOM3)} {RUN} {QUIT_NCP} {CLOSE_MENU}"
    for soul, label, want in ((4, "SearchSoul (4)", 8), (0x0A, "JunkSoul (0x0A)", 8), (8, "NumberSoul (8)", 10),
                              (0, "no Soul (0)", 10)):
        rom = forced_soul_rom(e.rom(ver), e.work / f"soul{soul}_{ver}.gba", soul)
        menu, fight = battle(e, ver, s, steps, f"k_soul{soul}", rom=rom)
        ok = menu.var(0x12) == 10 and fight.in_battle() and fight.soul() == soul and fight.hand() == want
        yield (f"4 forced {label}: hand {want}", ok, f"var 0x12={menu.var(0x12)}, Soul byte {fight.soul()}, hand {fight.hand()}")


def c_statmax(e, ver):
    """StatMAX apply step (the item is put into the inventory by the save edit)."""
    def vals(menu, fight):
        return (f"menu: placed {[hex(x) for x in menu.placed()]}, bug counters {menu.bugs()[:8]}; battle: vars 5-7="
                f"{[fight.var(i) for i in (5, 6, 7)]}, HP bonus {fight.hp_bonus()}")

    s = ncp_save(ver)
    s.give(STATMAX)
    ctl_menu, ctl = battle(e, ver, s, f"{OPEN_NCP} {RUN} {QUIT_NCP} {CLOSE_MENU}", "s_control")
    base = ctl.hp_bonus()
    yield ("5 control, not placed", ctl.in_battle() and [ctl.var(i) for i in (5, 6, 7)] == [0, 0, 0],
           vals(ctl_menu, ctl))
    menu, fight = battle(e, ver, s, f"{OPEN_NCP} {place(s, STATMAX, 'UP')} {RUN} {QUIT_NCP} {CLOSE_MENU}", "s_off")
    ok = menu.placed() == [0xA0] and not any(menu.bugs()) and fight.in_battle()
    yield ("5 off the Command Line: vars 5-7 = 4, no bug", ok and [fight.var(i) for i in (5, 6, 7)] == [4, 4, 4],
           vals(menu, fight))
    yield ("5 off the Command Line: HP bonus +400", ok and fight.hp_bonus() - base == 400,
           f"HP bonus {base} -> {fight.hp_bonus()}")
    menu, fight = battle(e, ver, s, f"{OPEN_NCP} {place(s, STATMAX)} {RUN} {QUIT_NCP} {CLOSE_MENU}", "s_on")
    yield ("5 on the Command Line: bug class 6", menu.placed() == [0xA0] and menu.bugs()[6] >= 1, vals(menu, fight))


# ---------- the battle's Custom screens ----------
def first_screen(e, ver, save, name, custom3=True, dark=False):
    """Play to the first Custom screen of a battle and keep a save state there. Returns (RAM, play): `play(tokens)`
    continues from that state (cursor first moved to slot 0) and returns the RAM."""
    steps = place(save, CUSTOM3) if custom3 else ""
    menu = f"{OPEN_NCP} {steps} {RUN} {QUIT_NCP} {CLOSE_MENU}"
    state = e.work / f"{name}.state"
    if ver == "bm":
        rom = e.rom(ver)
        first = e.play(rom, save, f"{menu} {ENCOUNTER_WALK}", name, tail=300, state_out=state)
        sav = e.work / f"{name}.sav"
    else:
        field = e.work / f"{name}_field.state"
        e.play(e.rom(ver), save, menu, name + "_field", state_out=field)
        rom = smoke.forced_battle_rom(e.rom(ver), e.work / f"{name}_forced.gba")
        sav = e.work / f"{name}_field.sav"
        first = e.run(rom, sav, None, 900, name, state_in=field, state_out=state)
    # a dark MegaMan's cursor starts on a DarkChip (slot 8), so only the screen itself is checked then
    if (first.cursor()[0] not in (4, 8) or not first.cs(0x11)) if dark else first.cursor()[:2] != (4, 0):
        raise RuntimeError(f"no Custom screen: cursor {first.cursor()}, phase {first.d[BATTLE_PHASE]:#x}")
    home = "LEFT " * first.cs(0xA)                     # the Blue Moon walk keys also move the cursor

    def play(tokens, label, tail=250):
        inp, end = timeline(f"{home} {tokens}", t0=60, boot=False)
        return e.run(rom, sav, inp, end + tail, f"{name}_{label}", state_in=state)

    return first, play


SLOT_PATHS = ["", "RIGHT", "RIGHT RIGHT", "RIGHT RIGHT RIGHT", "RIGHT RIGHT RIGHT RIGHT", "DOWN", "DOWN RIGHT",
              "DOWN RIGHT RIGHT", "DOWN RIGHT RIGHT RIGHT", "DOWN RIGHT RIGHT RIGHT RIGHT"]


def c_cursor(e, ver):
    """Cursor over all 10 slots; pick slots 8 and 9; OK."""
    s = ncp_save(ver)
    s.folder([(cid, STAR) for cid in (1, 4, 5, 7)])    # four different `*` chips: any two can be picked
    first, play = first_screen(e, ver, s, "cur")
    seen = [play(path, f"slot{i}", tail=30).cursor() for i, path in enumerate(SLOT_PATHS)]
    want = [(4, i // 5, i % 5) for i in range(10)]
    yield ("3 cursor reaches all 10 slots", first.cs(0x11) == 10 and seen == want,
           f"hand {first.cs(0x11)}; (sub-state, row, col) = {seen}")

    pick = "DOWN RIGHT RIGHT RIGHT A RIGHT A"
    r = play(pick, "pick", tail=60)
    ids = [r.slot_chip(8), r.slot_chip(9)]
    flags = [r.slots()[i] >> 8 for i in (8, 9)]
    yield ("3 pick the chips in slots 8 and 9", r.cs(0x12) == 2 and all(f & 2 for f in flags),
           f"picked {r.cs(0x12)}, slots 8-9 {r.slots()[8]:04x} {r.slots()[9]:04x}, chips {[hex(i) for i in ids]}")
    ok = play(f"{pick} START w20 A", "ok", tail=400)
    queue = struct.unpack_from("<3H", ok.d, HAND_QUEUE)
    yield ("3 OK: slots 8 and 9 arrive in the battle hand",
           ok.d[BATTLE_PHASE] == 0x0C and list(queue) == ids + [0xFFFF],
           f"phase {ok.d[BATTLE_PHASE]:#x}, hand queue {[hex(i) for i in queue]}")


# (version, Soul, Soul state, chip of that Soul's kind, hand it must deal with Custom3, hand without it)
UNISONS = (("rs", "RollSoul", 1, 0x6B, 10, 5), ("rs", "GutsSoul", 2, 0x7B, 10, 5),
           ("rs", "WindSoul", 3, 0x35, 10, 5), ("rs", "SearchSoul", 4, 0xE6, 8, 5),
           ("rs", "FireSoul", 5, 0x06, 10, 5), ("rs", "ThunderSoul", 6, 0x23, 10, 5),
           ("bm", "ProtoSoul", 7, 0x30, 10, 5), ("bm", "NumberSoul", 8, 0x7F, 10, 10),
           ("bm", "MetalSoul", 9, 0x2C, 10, 5), ("bm", "JunkSoul", 10, 0x07, 8, 5),
           ("bm", "AquaSoul", 11, 0x05, 10, 5), ("bm", "WoodSoul", 12, 0x2B, 10, 5))


def dealt_as(high, soul, hand):
    """The slot flags of a Custom screen with `hand` chips: slots below it dealt, the rest empty, except the
    SHUFFLE button (SearchSoul) and recycled chips (JunkSoul) in slots 8-9."""
    n = min(hand, 8) if soul in ("SearchSoul", "JunkSoul") else hand
    ok = all(h == 1 for h in high[:n]) and all(h == 0 for h in high[n:8])
    if soul == "SearchSoul":
        return ok and high[8] == high[9] == 0x09
    if soul == "JunkSoul":
        return ok and high[8] == 0x11 and high[9] in (0, 0x11)
    return ok and all(h == (1 if i < hand else 0) for i, h in enumerate(high[8:], 8))


def soul_setup(e, ver, soul, state, chip, custom3, name):
    """Save with a folder of the Soul's chip, at the first Custom screen; returns (first, play, slot to unite)."""
    s = ncp_save(ver)
    s.give_soul(state)
    s.chip_key(chip)
    # SearchSoul's two Standard chips (0x85, 0x86) show no art and get no UNITE: use a Mega one, 5 a folder.
    mix = [(1, STAR)] * 5 if soul == "SearchSoul" else []
    s.folder([(chip, s.first_code(chip))] + mix)
    first, play = first_screen(e, ver, s, name, custom3=custom3)
    # slot 0 holds the regular chip, which can't unite.
    i = next((i for i in range(1, 8) if first.slot_chip(i) == chip and i % 5 <= 2), None)
    if i is None:
        raise RuntimeError(f"{soul}: chip {chip:#x} is not in the first hand")
    return first, play, "DOWN " * (i // 5) + "RIGHT " * (i % 5)


def c_unison(e, ver):
    """A real Soul Unison, then the next Custom screen in that Soul: with Custom3, and the control without it."""
    for v, soul, state, chip, want3, want0 in UNISONS:
        if v != ver:
            continue
        for custom3, want in ((True, want3), (False, want0)):
            tag = "" if custom3 else " control, no Custom3"
            try:
                first, play, path = soul_setup(e, ver, soul, state, chip, custom3,
                                               soul.lower() + ("" if custom3 else "_ctl"))
                # JunkSoul also picks a chip to use in battle, so that there is one to recycle on the next turn.
                junk = soul == "JunkSoul"
                unite = path + ("A RIGHT A" if junk else "A") + " START w20 DOWN A w120"
                r = play(unite, "unite", tail=60)
                yield (f"3 UNITE{tag} ({soul})",
                       r.cs(0x11) == (10 if custom3 else 5) and r.cs(0xC) == 2 and r.cs(0x48) == state,
                       f"hand {r.cs(0x11)}, UNITE state {r.cs(0xC)}, picked entry {r.cs(0x48):#x}")
                use = "w400 A w500" if junk else "w900"
                r = play(f"{unite} START w20 A {use} R", "turn2")
                high = [x >> 8 for x in r.slots()]
                ok = r.cs(0xF) == state and r.cursor()[0] == 4 and r.cs(0x11) == want and dealt_as(high, soul, want)
                yield (f"4 real {soul} Unison{tag}, next turn: hand {want}", ok,
                       f"{r.turn()}, slot flags {''.join(f'{h:02x} ' for h in high).strip()}")
            except RuntimeError as ex:
                yield (f"4 real {soul} Unison{tag}", False, str(ex))


def c_junk2(e, ver):
    """JunkSoul with two chips to recycle: unite, use two chips in battle, next Custom screen."""
    if ver != "bm":
        return
    for custom3, want in ((True, 8), (False, 5)):
        tag = "" if custom3 else " control, no Custom3"
        _, play, path = soul_setup(e, ver, "JunkSoul", 10, 0x07, custom3, "junk2" + ("" if custom3 else "_ctl"))
        unite = path + "A RIGHT A RIGHT A START w20 DOWN A w120"       # two to use, the last one unites
        r = play(f"{unite} START w20 A w400 A w200 A w500 R", "turn2")
        high = [x >> 8 for x in r.slots()]
        ok = (r.cs(0xF) == 10 and r.cursor()[0] == 4 and r.cs(0x11) == want and r.d[RECYCLE_COUNT] == 2
              and high[8] == high[9] == 0x11 and dealt_as(high, "JunkSoul", want))
        yield (f"4 JunkSoul, two recycled chips{tag}: slots 8-9 filled, hand {want}", ok,
               f"{r.turn()}, chips to recycle {r.d[RECYCLE_COUNT]}, slot flags "
               f"{''.join(f'{h:02x} ' for h in high).strip()}")


def c_evil(e, ver):
    """Dark MegaMan (emotion 5). Reached by play after a save edit: karma under 470 starts a battle at mood 0."""
    for label, custom3, hand in (("control, no Custom3", False, 5), ("Custom3", True, 8)):
        s = ncp_save(ver)
        s.folder([(1, STAR)])
        s.set_karma(400)
        first, play = first_screen(e, ver, s, "evil" + ("" if custom3 else "_ctl"), custom3=custom3, dark=True)
        for turn, r in ((1, first), (2, play("START w20 A w900 R", "turn2"))):
            ok = (r.cs(0x10) == 5 and r.d[MOOD] == 0 and r.cursor()[0] in (4, 8) and all(r.dark_chips())
                  and [x >> 8 for x in r.slots()[8:]] == [0x21, 0x21] and r.cs(0x11) == hand)
            yield (f"4 dark MegaMan, {label}, turn {turn}: DarkChips in slots 8-9, hand {hand}", ok,
                   f"{r.turn()}, cursor {r.cursor()}, DarkChips chosen {[hex(i) for i in r.dark_chips()]}")


def duo_rom(src, dst, ver):
    """Test-only copy: the encounter check returns the Duo story battle record."""
    check, record = DUO_FORCE[ver]
    rom = bytearray(src.read_bytes())
    formation = struct.unpack_from("<I", rom, record + 8 - 0x08000000)[0] - 0x08000000
    assert rom[formation + 4] == 0xB4, "record 6 is not Duo"
    rom[check - 0x08000000:check - 0x08000000 + 8] = struct.pack("<HHI", 0x4800, 0x4770, record)
    dst.write_bytes(rom)
    return dst


def c_boss(e, ver):
    """The boss path (r4 == 3): Duo (0xB4), flag 0x0416, turn 3 or later. A worried MegaMan is offered Duo's
    DarkChips by the emotion path already, so the path on its own is checked in a Soul (emotion 4)."""
    soul, state_id, chip = {"rs": ("RollSoul", 1, 0x6B), "bm": ("AquaSoul", 11, 0x05)}[ver]
    for in_soul in (False, True):
        for custom3 in (False, True):
            s = ncp_save(ver)
            s.folder([(chip, s.first_code(chip))] if in_soul else [(1, STAR)])
            s.flags_on.append(BOSS_FLAG)
            name = f"boss{int(in_soul)}{int(custom3)}"
            steps = place(s, CUSTOM3) if custom3 else ""
            field = e.work / f"{name}_field.state"
            e.play(e.rom(ver), s, f"{OPEN_NCP} {steps} {RUN} {QUIT_NCP} {CLOSE_MENU}", name + "_field",
                   state_out=field)
            rom = duo_rom(e.rom(ver), e.work / f"{name}_{ver}_duo.gba", ver)
            sav, state = e.work / f"{name}_field.sav", e.work / f"{name}.state"
            screens = [e.run(rom, sav, None, 1500, name + "_t1", state_in=field, state_out=state)]
            unite = ""
            if in_soul:
                i = next((i for i in range(1, 8) if screens[0].slot_chip(i) == chip), None)
                if i is None:
                    raise RuntimeError(f"{soul}: chip {chip:#x} is not in the first hand")
                home = "LEFT " * screens[0].cs(0xA)
                unite = f"{home}" + "DOWN " * (i // 5) + "RIGHT " * (i % 5) + "A START w20 DOWN A w120 "
            for turn in (2, 3):
                out = e.work / f"{name}_t{turn}.state"
                inp, end = timeline((unite if turn == 2 else "") + "START w20 A w900 R", t0=60, boot=False)
                screens.append(e.run(rom, sav, inp, end + 250, f"{name}_t{turn}", state_in=state, state_out=out))
                state = out
            label = (f"in {soul}, " if in_soul else "") + ("Custom3" if custom3 else "control, no Custom3")
            for turn, r in enumerate(screens, 1):
                battle_state = r.ptr(0x18)
                count = r.d[battle_state + 8]
                emotion = r.cs(0x10)
                chips = turn >= 3 or emotion in (1, 5)
                hand = (8 if chips else 10) if custom3 else 5
                high = [x >> 8 for x in r.slots()[8:]]
                ok = count == turn and r.cursor()[0] in (4, 8) and r.flag(BOSS_FLAG) and r.cs(0x11) == hand
                if in_soul and turn > 1:
                    ok &= emotion == 4 and r.cs(0xF) == state_id
                if chips:
                    ok &= r.dark_chips() == [0xBC, 0xBC] and high == [0x21, 0x21]
                else:
                    ok &= r.dark_chips() == [0, 0] and 0x21 not in high
                what = "DarkChips in slots 8-9" if chips else "no DarkChips"
                yield (f"4 Duo, {label}, turn {turn}: {what}, hand {hand}", ok,
                       f"{r.turn()}, battle mode {r.d[battle_state + 0xF]:#x}, turn count {count}, DarkChips chosen "
                       f"{[hex(i) for i in r.dark_chips()]}")


def duo_v1_rom(src, dst, ver):
    """Test-only copy: the encounter check returns the patch's Duo V1 rematch record (WP-D3, `duo_rematch_recs`),
    found by its header and its object list (MegaMan, then Duo 0xE0)."""
    rom = bytearray(src.read_bytes())
    head, objs = bytes([0, 0, 0x64, 0x16, 0x33, 0x17, 0x9F, 0]), bytes([0, 2, 2, 0, 0xE0, 5, 2, 1, 0xFF])
    i = rom.find(head)
    while i >= 0:
        p = struct.unpack_from("<I", rom, i + 8)[0] - 0x08000000
        if 0 <= p < len(rom) and rom[p:p + len(objs)] == objs:
            break
        i = rom.find(head, i + 1)
    assert i >= 0, "the Duo V1 record is not in the patched ROM"
    check = DUO_FORCE[ver][0] - 0x08000000
    rom[check:check + 8] = struct.pack("<HHI", 0x4800, 0x4770, 0x08000000 + i)
    dst.write_bytes(rom)
    return dst


def c_duo_grant(e, ver):
    """T2: beating Duo V1 gives one StatMAX and sets 0x0E73; with 0x0E73 already set, no copy. The win is scripted:
    Duo's HP (+0x24) is held at 0 from the first turn on (`--poke16`), so his own deletion state runs the grant."""
    for name, preset in (("duo1", False), ("duo2", True)):
        s = ncp_save(ver, FULL_SAVE[ver])
        if preset:
            s.flags_on.append(GIVEN_STATMAX)
        field = e.work / f"{name}_field.state"
        before = e.play(e.rom(ver), s, "w60", name + "_field", state_out=field)
        rom = duo_v1_rom(e.rom(ver), e.work / f"{name}_{ver}_duov1.gba", ver)
        sav, state = e.work / f"{name}_field.sav", e.work / f"{name}.state"
        fight = e.run(rom, sav, None, 1500, name + "_t1", state_in=field, state_out=state)
        bs = fight.ptr(0x18)
        duo = struct.unpack_from("<I", fight.d, bs + 0x48)[0]
        if not 0x02000000 <= duo < 0x02040000:
            yield (f"T2 {name}: Duo V1 in battle", False, f"enemy slot 0 = {duo:#x}")
            continue
        hp = struct.unpack_from("<H", fight.d, duo - 0x02000000 + 0x24)[0]
        inp, end = timeline("START w20 A w60", t0=60, boot=False)
        r = e.run(rom, sav, inp, end + 1500, name + "_win", state_in=state, extra=("--poke16", f"{end}:{duo + 0x24:x}=0"))
        seen = (f"Duo HP {hp}; before: flag {before.flag(GIVEN_STATMAX)}, StatMAX {before.inv(STATMAX)}; after: flag "
                f"{r.flag(GIVEN_STATMAX)}, StatMAX {r.inv(STATMAX)}, Duo Soul flag 0x0E72 {r.flag(0x0E72)}")
        if preset:
            yield ("T2 flag 0x0E73 already set: beating Duo V1 gives no StatMAX",
                   hp == 2000 and r.flag(0x0E72) and r.inv(STATMAX) == before.inv(STATMAX), seen)
        else:
            yield ("T2 first win against Duo V1: flag 0x0E73 set, one StatMAX",
                   hp == 2000 and not before.flag(GIVEN_STATMAX) and before.inv(STATMAX) == 0
                   and r.flag(GIVEN_STATMAX) and r.inv(STATMAX) == 1, seen)


def c_dark(e, ver):
    """DarkChips offered to a worried MegaMan: hit for a while, then the next Custom screen."""
    for label, custom3, name in (("control, no Custom3", False, "dark_ctl"), ("hand of 10", True, "dark")):
        s = ncp_save(ver)
        s.folder([(1, STAR)])
        _, play = first_screen(e, ver, s, name, custom3=custom3)
        r = play("START w20 A w1500 R", "turn2")
        offered = r.cs(0x10) in (1, 5) and all(r.dark_chips())
        in_slots = [x >> 8 for x in r.slots()[8:]] == [0x21, 0x21]
        hand = 8 if custom3 else 5
        yield (f"4 DarkChips, {label}: offered in slots 8-9, hand {hand}",
               offered and in_slots and r.cs(0x11) == hand,
               f"{r.turn()}, DarkChips chosen {[hex(i) for i in r.dark_chips()]}")


CASES = [("grant", c_grant), ("hand", c_hand), ("clamp", c_clamp), ("statmax", c_statmax), ("cursor", c_cursor),
         ("unison", c_unison), ("junk2", c_junk2), ("dark", c_dark), ("evil", c_evil),
         ("boss", c_boss), ("duogrant", c_duo_grant)]


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--ver", choices=("rs", "bm"))
    ap.add_argument("-k", default="", help="only case groups whose name contains this: " + ", ".join(n for n, _ in CASES))
    ap.add_argument("--shots", type=Path, help="keep a screenshot of every run here")
    ap.add_argument("--exe", type=Path)
    a = ap.parse_args()
    exe = a.exe or smoke.find_exe()
    if not exe or not exe.exists():
        print("mmbn4.exe not found: run python ports/pc/build_pc.py (or pass --exe)")
        return 1
    if a.shots:
        a.shots.mkdir(parents=True, exist_ok=True)
    fails = 0
    work = tempfile.mkdtemp(prefix="ve-ncp-")
    try:
        for ver in [a.ver] if a.ver else ["rs", "bm"]:
            e = Emu(exe, work, a.shots and a.shots.resolve())
            if a.shots:
                e.shots = a.shots.resolve() / ver
                e.shots.mkdir(exist_ok=True)
            for name, fn in CASES:
                if a.k not in name:
                    continue
                try:
                    for row, ok, values in fn(e, ver):
                        fails += not ok
                        print(f"{'PASS' if ok else 'FAIL'} {ver.upper()} {row}: {values}", flush=True)
                except smoke.Skip as ex:
                    print(f"SKIP {ver.upper()} {name}: {ex}", flush=True)
                except Exception as ex:  # noqa: BLE001
                    fails += 1
                    print(f"FAIL {ver.upper()} {name}: {type(ex).__name__}: {ex}", flush=True)
    finally:
        shutil.rmtree(work, ignore_errors=True)
    print("ncp test:", "FAILED" if fails else "ok")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
