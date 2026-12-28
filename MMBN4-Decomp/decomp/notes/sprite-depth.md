# Sprite / OBJ Depth Cues & Cull Bounds (cprep46 — 3DS Stereo & Widescreen Reference)

**All findings below are Verified (V)** against `code_00.s` and the ROM IWRAM payload at `0x08212CC0` (`bn4_rs_us.gba`).

---

## 1. Sprite Object Depth & Mode Fields

Every sprite-bearing actor stores its sub-sprite offset in `[actor+2] & 0xF0`, yielding `sprite = actor + ([actor+2] & 0xF0)`.

| Field | Bits | Meaning | Setters |
|---|---:|---|---|
| `[sprite+0x11]` | `2..3` (`0x0C`) | OAM Attr0 Mode: `0` = Normal, `4` = Semi-Transparent, `8` = OBJ Window | `SpriteObj_SetBlendMode` (`0x08002CEA`), `SpriteObj_SetSemiTransparent` (`0x08002D22`), `SpriteObj_DisableAlphaBlend` (`0x08002D3A`) |
| `[sprite+0x14]` / Attr2 | `10..11` | OAM BG Priority (`0..3`: 0 = in front of BG0 HUD, 1 = behind BG0 / in front of BG1–3, 2 = behind BG0/2, 3 = behind BG0–2 / in front of BG3) | `core_oam_rom.c` sprite priority setters |
| `[sl+0x20]` (`0x0200A220`) | 4 B | Blend shadow written by `SpriteObj_SetBlendMode`: `BLDCNT = 0x3F00`, `BLDALPHA = eva \| ((16 - eva) << 8)` | `SpriteObj_SetBlendMode` (`0x08002CEA`) |

---

## 2. OAM Queue & Shadow Layout

- **Queue count:** `0x03002038` (IWRAM u32) — reset to `0` each frame by `OamQueue_Reset` (`0x080078CC`).
- **Queue entries:** `0x03003260` (IWRAM array of 16-byte entries `{w0, w1, w2, w3}`), appended in submission order by `OamQueue_Push` (`0x080078A8`) from the object lists (`ObjectKind1_RenderAll` `0x08003BA0`, `ObjectKind3_RenderAll` `0x08003ED4`, etc.).
- **3DS stereo depth mapping:** Each queued sprite inherits its depth plane from its **OAM priority (0..3)** plus its **source object list** (HUD/UI = screen plane `z=0`; T1/T3 battle actors/projectiles = field depth by row `1..3`; overworld NPCs/player = map plane). Semi-transparent (`mode == 4`) sprites should match their parent actor's depth plane to avoid stereo ghosting.

---

## 3. IWRAM Object Cull (`0x03005DC0`, ROM Source `0x08212CC0`)

Disassembled directly from ROM `0x08212CC0..0x08212DC0` (`arm-none-eabi-objdump -M force-thumb`):
- **Horizontal (X) bounds:** `x >= sl - 64` (`-0x40`) and `x < sl + 240 + 65` (`sl + 305`, i.e., `<= sl + 304`).
- **Vertical (Y) bounds:** `y >= -32` (`-0x20`) and `y < 160 + 33` (`+193`, i.e., `<= 192`).
- **Per-sub-OAM loop (`0x03005E32` / ROM `0x08212D32`):** Iterates 5-byte sub-OAM entries (terminated by `0xFF`), applies `hflip`/`vflip` negation to signed `(dx, dy)` at `+1/+2`, and builds a 32-bit visibility mask (`0x80000000 >> i`).
- **Widescreen impact (`plan/widescreen-field.md`):**
  - **Vanilla GBA (240×160):** `X ∈ [sl - 64, sl + 305)`, `Y ∈ [-32, 193)`.
  - **PC / Wii U 16:9 (384×216):** Expand to `X ∈ [sl - 64, sl + 449)` (or centered `[sl - 136, sl + 377)`), `Y ∈ [-32, 249)`.
  - **3DS 16:9 (400×224):** Expand to `X ∈ [sl - 64, sl + 465)` (or centered `[sl - 144, sl + 385)`), `Y ∈ [-32, 257)`.
