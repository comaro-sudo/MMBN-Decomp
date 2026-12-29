/*
 * Charge-shot / power-attack handlers (BN4_POWER_ATTACKS 0x0800CA7C: 95 addresses)
 * and form handler tables (0x0800B604, 0x0800B850, 0x0800DB38, 0x0800DCB4, 0x0800DD2C,
 * 0x0800DD9C, 0x0800DFE4, 0x0800E0A0: 25 non-empty + 77 empty = 102 addresses).
 * Total: 197 addresses (RS and BM addresses are identical for all 197).
 * EWRAM-only, ROM-traced C; all ROM tables read from caller's `rom` buffer.
 */
#include "core_ewram_rom.h"

#define ROM_BASE 0x08000000u

static u32 rom_r8(const u8 *rom, u32 romSize, u32 addr) {
    u32 off;
    if (!rom || addr < ROM_BASE) {
        return 0u;
    }
    off = addr - ROM_BASE;
    if (off >= romSize) {
        return 0u;
    }
    return rom[off];
}

static u32 rom_r16(const u8 *rom, u32 romSize, u32 addr) {
    return rom_r8(rom, romSize, addr) | (rom_r8(rom, romSize, addr + 1u) << 8);
}

static u32 rom_r32(const u8 *rom, u32 romSize, u32 addr) {
    return rom_r16(rom, romSize, addr) | (rom_r16(rom, romSize, addr + 2u) << 16);
}

/* =========================================================================
 * Part A: Power-attack handlers (95 addresses, RS == BM)
 * ========================================================================= */

enum PowerAttackKind {
    PA_EMPTY = 0,
    PA_RET_ONLY,
    PA_STAT5,
    PA_REC,
    PA_REC_TBL,
    PA_ID,
    PA_ID_PATCH,
    PA_RANDOM_TBL
};

struct PowerAttackDesc {
    u32 addr;
    u8  kind;
    u8  f2;
    u8  f3;
    u8  retOrFlags;  /* PA_REC/PA_REC_TBL/PA_RET_ONLY/PA_STAT5: retVal; PA_ID_PATCH: patchId */
    u16 f8OrChipId;  /* PA_REC: dmg; PA_ID/PA_ID_PATCH: chipId; PA_STAT5: mul10 flag */
    u16 fA;          /* PA_REC/PA_REC_TBL: [r7+0xA] */
    u32 fCOrTbl;     /* PA_REC/PA_STAT5: [r7+0xC]; PA_REC_TBL: [r7+0xC] (table in tblAddr) */
    u32 tblAddr;     /* PA_REC_TBL/PA_RANDOM_TBL: ROM table address; PA_REC: non-zero => [r6+0x1A]=0x28 */
};

static const struct PowerAttackDesc kPowerAttacks[95] = {
    { 0x0800CC2Cu, PA_EMPTY,      0u, 0u, 0x00u, 0x000u, 0x00u, 0x00000000u, 0u },
    { 0x0800CC2Eu, PA_STAT5,      0u, 0u, 0x08u, 0x000u, 0x00u, 0x00000000u, 0u },
    { 0x0800CC54u, PA_STAT5,      0u, 0u, 0x24u, 0x001u, 0x00u, 0x00000000u, 0u },
    { 0x0800CC7Eu, PA_REC_TBL,    1u, 0u, 0x19u, 0x000u, 0x00u, 0x00001E05u, 0x0800CCA8u },
    { 0x0800CCAEu, PA_REC,        1u, 0u, 0x19u, 0x032u, 0x9Eu, 0x00001E03u, 0u },
    { 0x0800CCD0u, PA_EMPTY,      0u, 0u, 0x00u, 0x000u, 0x00u, 0x00000000u, 0u },
    { 0x0800CCD2u, PA_REC_TBL,    2u, 2u, 0x1Eu, 0x000u, 0x00u, 0x0000000Du, 0x0800CCFCu },
    { 0x0800CD02u, PA_REC_TBL,    3u, 3u, 0x47u, 0x000u, 0x0Au, 0x00000000u, 0x0800CD28u },
    { 0x0800CD2Eu, PA_REC_TBL,    4u, 0u, 0x28u, 0x000u, 0x00u, 0x00200000u, 0x0800CD5Cu },
    { 0x0800CD62u, PA_REC,        0u, 3u, 0x20u, 0x000u, 0x00u, 0x0000005Au, 0u },
    { 0x0800CD7Eu, PA_REC,        0u, 0u, 0x1Cu, 0x014u, 0xA8u, 0x00000000u, 0u },
    { 0x0800CD9Eu, PA_REC,        0u, 0u, 0x12u, 0x03Cu, 0xBCu, 0x04050601u, 0u },
    { 0x0800CDC4u, PA_REC,        0u, 0u, 0x3Eu, 0x00Au, 0x85u, 0x00000000u, 0u },
    { 0x0800CDE2u, PA_STAT5,      0u, 0u, 0x08u, 0x000u, 0x00u, 0x00000005u, 0u },
    { 0x0800CE08u, PA_REC,        0u, 0u, 0x15u, 0x00Au, 0x94u, 0x00000000u, 0u },
    { 0x0800CE28u, PA_REC,        0u, 0u, 0x14u, 0x096u, 0xA8u, 0x06050601u, 0u },
    { 0x0800CE4Cu, PA_ID_PATCH,   0u, 0u, 0x01u, 0x17Du, 0x00u, 0x00000000u, 0u },
    { 0x0800CE5Cu, PA_REC,        0u, 0u, 0x13u, 0x028u, 0xA8u, 0x00000000u, 0u },
    { 0x0800CE7Cu, PA_REC,        0u, 0u, 0x73u, 0x0C8u, 0xB2u, 0x00000001u, 0u },
    { 0x0800CE9Cu, PA_REC,        0u, 0u, 0x0Fu, 0x00Au, 0x00u, 0x00000002u, 0u },
    { 0x0800CEBCu, PA_REC,        1u, 0u, 0x18u, 0x01Eu, 0x9Eu, 0x00000001u, 0u },
    { 0x0800CEDCu, PA_REC,        4u, 0u, 0x16u, 0x014u, 0x94u, 0x00020A00u, 0u },
    { 0x0800CF00u, PA_REC,        4u, 0u, 0x6Bu, 0x050u, 0xBCu, 0x00000000u, 0u },
    { 0x0800CF20u, PA_REC,        0u, 0u, 0x1Bu, 0x01Eu, 0x94u, 0x00000000u, 0u },
    { 0x0800CF42u, PA_REC,        2u, 2u, 0x1Eu, 0x014u, 0x94u, 0x0000000Du, 0u },
    { 0x0800CF62u, PA_REC,        0u, 0u, 0x12u, 0x03Cu, 0xA8u, 0x04050601u, 0u },
    { 0x0800CF88u, PA_REC,        0u, 3u, 0x25u, 0x000u, 0x00u, 0x00000214u, 0u },
    { 0x0800CFA8u, PA_REC,        0u, 4u, 0x25u, 0x064u, 0x00u, 0x00000114u, 1u },
    { 0x0800CFD0u, PA_REC,        2u, 0u, 0x29u, 0x064u, 0x00u, 0x00000000u, 0u },
    { 0x0800CFECu, PA_REC,        0u, 0u, 0x2Au, 0x000u, 0x00u, 0x00000000u, 0u },
    { 0x0800D004u, PA_REC,        0u, 0u, 0x72u, 0x064u, 0x00u, 0x00000000u, 0u },
    { 0x0800D01Eu, PA_RET_ONLY,   0u, 0u, 0x10u, 0x000u, 0x00u, 0x00000000u, 0u },
    { 0x0800D024u, PA_ID,         0u, 0u, 0x00u, 0x001u, 0x00u, 0x00000000u, 0u },
    { 0x0800D02Eu, PA_ID,         0u, 0u, 0x00u, 0x01Du, 0x00u, 0x00000000u, 0u },
    { 0x0800D038u, PA_ID,         0u, 0u, 0x00u, 0x013u, 0x00u, 0x00000000u, 0u },
    { 0x0800D042u, PA_ID,         0u, 0u, 0x00u, 0x016u, 0x00u, 0x00000000u, 0u },
    { 0x0800D04Cu, PA_ID,         0u, 0u, 0x00u, 0x039u, 0x00u, 0x00000000u, 0u },
    { 0x0800D056u, PA_ID,         0u, 0u, 0x00u, 0x030u, 0x00u, 0x00000000u, 0u },
    { 0x0800D060u, PA_ID,         0u, 0u, 0x00u, 0x012u, 0x00u, 0x00000000u, 0u },
    { 0x0800D06Au, PA_ID,         0u, 0u, 0x00u, 0x048u, 0x00u, 0x00000000u, 0u },
    { 0x0800D074u, PA_RANDOM_TBL, 0u, 0u, 0x00u, 0x000u, 0x00u, 0x00000000u, 0x0800D094u },
    { 0x0800D0A4u, PA_ID,         0u, 0u, 0x00u, 0x07Bu, 0x00u, 0x00000000u, 0u },
    { 0x0800D0AEu, PA_ID,         0u, 0u, 0x00u, 0x04Bu, 0x00u, 0x00000000u, 0u },
    { 0x0800D0B8u, PA_STAT5,      0u, 0u, 0x08u, 0x000u, 0x00u, 0x00000007u, 0u },
    { 0x0800D0DEu, PA_STAT5,      0u, 0u, 0x08u, 0x000u, 0x00u, 0x00000008u, 0u },
    { 0x0800D104u, PA_ID,         0u, 0u, 0x00u, 0x05Bu, 0x00u, 0x00000000u, 0u },
    { 0x0800D10Eu, PA_ID,         0u, 0u, 0x00u, 0x094u, 0x00u, 0x00000000u, 0u },
    { 0x0800D118u, PA_ID,         0u, 0u, 0x00u, 0x009u, 0x00u, 0x00000000u, 0u },
    { 0x0800D126u, PA_ID,         0u, 0u, 0x00u, 0x03Au, 0x00u, 0x00000000u, 0u },
    { 0x0800D130u, PA_EMPTY,      0u, 0u, 0x00u, 0x000u, 0x00u, 0x00000000u, 0u },
    { 0x0800D134u, PA_ID,         0u, 0u, 0x00u, 0x05Cu, 0x00u, 0x00000000u, 0u },
    { 0x0800D13Eu, PA_ID,         0u, 0u, 0x00u, 0x085u, 0x00u, 0x00000000u, 0u },
    { 0x0800D148u, PA_ID,         0u, 0u, 0x00u, 0x031u, 0x00u, 0x00000000u, 0u },
    { 0x0800D152u, PA_ID,         0u, 0u, 0x00u, 0x05Eu, 0x00u, 0x00000000u, 0u },
    { 0x0800D15Cu, PA_ID,         0u, 0u, 0x00u, 0x06Bu, 0x00u, 0x00000000u, 0u },
    { 0x0800D166u, PA_ID,         0u, 0u, 0x00u, 0x051u, 0x00u, 0x00000000u, 0u },
    { 0x0800D170u, PA_ID,         0u, 0u, 0x00u, 0x052u, 0x00u, 0x00000000u, 0u },
    { 0x0800D17Au, PA_ID,         0u, 0u, 0x00u, 0x00Au, 0x00u, 0x00000000u, 0u },
    { 0x0800D184u, PA_ID,         0u, 0u, 0x00u, 0x02Fu, 0x00u, 0x00000000u, 0u },
    { 0x0800D18Eu, PA_ID,         0u, 0u, 0x00u, 0x01Eu, 0x00u, 0x00000000u, 0u },
    { 0x0800D198u, PA_ID,         0u, 0u, 0x00u, 0x03Bu, 0x00u, 0x00000000u, 0u },
    { 0x0800D1A2u, PA_ID,         0u, 0u, 0x00u, 0x04Cu, 0x00u, 0x00000000u, 0u },
    { 0x0800D1ACu, PA_ID,         0u, 0u, 0x00u, 0x05Du, 0x00u, 0x00000000u, 0u },
    { 0x0800D1B6u, PA_ID,         0u, 0u, 0x00u, 0x032u, 0x00u, 0x00000000u, 0u },
    { 0x0800D1C0u, PA_STAT5,      0u, 0u, 0x08u, 0x000u, 0x00u, 0x00000009u, 0u },
    { 0x0800D1E6u, PA_ID,         0u, 0u, 0x00u, 0x0D1u, 0x00u, 0x00000000u, 0u },
    { 0x0800D1F0u, PA_ID,         0u, 0u, 0x00u, 0x00Bu, 0x00u, 0x00000000u, 0u },
    { 0x0800D1FAu, PA_ID,         0u, 0u, 0x00u, 0x04Du, 0x00u, 0x00000000u, 0u },
    { 0x0800D204u, PA_ID_PATCH,   0u, 0u, 0x02u, 0x035u, 0x00u, 0x00000000u, 0u },
    { 0x0800D216u, PA_ID,         0u, 0u, 0x00u, 0x035u, 0x00u, 0x00000000u, 0u },
    { 0x0800D220u, PA_ID,         0u, 0u, 0x00u, 0x01Fu, 0x00u, 0x00000000u, 0u },
    { 0x0800D22Au, PA_ID,         0u, 0u, 0x00u, 0x02Cu, 0x00u, 0x00000000u, 0u },
    { 0x0800D234u, PA_ID,         0u, 0u, 0x00u, 0x029u, 0x00u, 0x00000000u, 0u },
    { 0x0800D23Eu, PA_ID,         0u, 0u, 0x00u, 0x033u, 0x00u, 0x00000000u, 0u },
    { 0x0800D248u, PA_ID,         0u, 0u, 0x00u, 0x034u, 0x00u, 0x00000000u, 0u },
    { 0x0800D252u, PA_ID,         0u, 0u, 0x00u, 0x08Au, 0x00u, 0x00000000u, 0u },
    { 0x0800D25Cu, PA_ID,         0u, 0u, 0x00u, 0x07Au, 0x00u, 0x00000000u, 0u },
    { 0x0800D266u, PA_ID,         0u, 0u, 0x00u, 0x049u, 0x00u, 0x00000000u, 0u },
    { 0x0800D270u, PA_REC,        4u, 0u, 0x28u, 0x014u, 0x84u, 0x00200000u, 0u },
    { 0x0800D298u, PA_REC,        3u, 3u, 0x47u, 0x014u, 0x8Au, 0x00000000u, 0u },
    { 0x0800D2B4u, PA_STAT5,      0u, 0u, 0x08u, 0x000u, 0x00u, 0x0000000Au, 0u },
    { 0x0800D2DAu, PA_STAT5,      0u, 0u, 0x08u, 0x000u, 0x00u, 0x0000000Bu, 0u },
    { 0x0800D300u, PA_ID,         0u, 0u, 0x00u, 0x005u, 0x00u, 0x00000000u, 0u },
    { 0x0800D30Au, PA_ID,         0u, 0u, 0x00u, 0x006u, 0x00u, 0x00000000u, 0u },
    { 0x0800D314u, PA_ID,         0u, 0u, 0x00u, 0x02Bu, 0x00u, 0x00000000u, 0u },
    { 0x0800D31Eu, PA_ID,         0u, 0u, 0x00u, 0x073u, 0x00u, 0x00000000u, 0u },
    { 0x0800D328u, PA_ID,         0u, 0u, 0x00u, 0x004u, 0x00u, 0x00000000u, 0u },
    { 0x0800D332u, PA_ID,         0u, 0u, 0x00u, 0x02Au, 0x00u, 0x00000000u, 0u },
    { 0x0800D33Cu, PA_ID,         0u, 0u, 0x00u, 0x058u, 0x00u, 0x00000000u, 0u },
    { 0x0800D346u, PA_ID_PATCH,   0u, 0u, 0x03u, 0x030u, 0x00u, 0x00000000u, 0u },
    { 0x0800D35Cu, PA_ID_PATCH,   0u, 0u, 0x04u, 0x173u, 0x00u, 0x00000000u, 0u },
    { 0x0800D374u, PA_STAT5,      0u, 0u, 0x08u, 0x000u, 0x00u, 0x0000000Du, 0u },
    { 0x0800D39Au, PA_STAT5,      0u, 0u, 0x08u, 0x000u, 0x00u, 0x0000000Eu, 0u },
    { 0x0800D3C0u, PA_REC,        0u, 4u, 0x25u, 0x032u, 0x00u, 0x00000114u, 1u },
    { 0x0800D3E8u, PA_ID_PATCH,   0u, 0u, 0x05u, 0x004u, 0x00u, 0x00000000u, 0u }
};

static void pa_write_rec(u8 *ewram, u32 r7, u8 f2, u8 f3, u16 dmg, u16 fA, u32 fC) {
    ew_w8(ewram, r7 + 2u, f2);
    ew_w8(ewram, r7 + 3u, f3);
    ew_w8(ewram, r7 + 4u, 0u);
    ew_w8(ewram, r7 + 5u, 0u);
    ew_w16(ewram, r7 + 6u, 0u);
    ew_w16(ewram, r7 + 8u, dmg);
    ew_w16(ewram, r7 + 0xAu, fA);
    ew_w32(ewram, r7 + 0xCu, fC);
}

/*
 * Dispatches any of the 95 BN4_POWER_ATTACKS handlers (RS == BM).
 * Writes the handler's return value (r0) to *outRet when non-NULL.
 * Returns 1 if addr is in the 95-entry table, 0 otherwise.
 */
u32 RomGbaPowerAttackDispatchCb(u8 *ewram, const u8 *rom, u32 romSize,
                                u32 addr, u32 r5, u32 r6, u32 r7,
                                const struct RomGbaPowerAttackCalls *calls, void *ctx,
                                u32 *outRet) {
    u32 a = addr & ~1u;
    u32 i, ret = 0u;
    const struct PowerAttackDesc *d = NULL;
    for (i = 0u; i < 95u; i++) {
        if (kPowerAttacks[i].addr == a) {
            d = &kPowerAttacks[i];
            break;
        }
    }
    if (!d) {
        return 0u;
    }
    switch (d->kind) {
    case PA_EMPTY:
        break;
    case PA_RET_ONLY:
        ret = d->retOrFlags;
        break;
    case PA_STAT5:
        if (ewram && ew_ok(r5, 0x17u, 1u) && ew_ok(r7, 0x10u, 4u)) {
            u32 side = ew_r8(ewram, r5 + 0x16u);
            u32 dmg = (calls && calls->getSideStat8) ? calls->getSideStat8(ctx, side, 5u) : 0u;
            dmg += 1u;
            if (d->f8OrChipId != 0u) {
                dmg *= 10u;
            }
            pa_write_rec(ewram, r7, 0u, 0u, (u16)dmg, 0u, d->fCOrTbl);
        }
        ret = d->retOrFlags;
        break;
    case PA_REC:
        if (ewram && ew_ok(r7, 0x10u, 4u)) {
            pa_write_rec(ewram, r7, d->f2, d->f3, d->f8OrChipId, d->fA, d->fCOrTbl);
            if (d->tblAddr != 0u && ew_ok(r6, 0x1Bu, 1u)) {
                ew_w8(ewram, r6 + 0x1Au, 0x28u);
            }
        }
        ret = d->retOrFlags;
        break;
    case PA_REC_TBL:
        if (ewram && ew_ok(r6, 9u, 1u) && ew_ok(r7, 0x10u, 4u)) {
            u32 idx = ew_r8(ewram, r6 + 8u);
            u32 dmg = rom_r16(rom, romSize, d->tblAddr + idx * 2u);
            pa_write_rec(ewram, r7, d->f2, d->f3, (u16)dmg, d->fA, d->fCOrTbl);
        }
        ret = d->retOrFlags;
        break;
    case PA_ID:
        if (calls && calls->chipAttack) {
            ret = calls->chipAttack(ctx, d->f8OrChipId);
        }
        break;
    case PA_ID_PATCH:
        if (calls && calls->chipAttack) {
            ret = calls->chipAttack(ctx, d->f8OrChipId);
        }
        if (ewram && ew_ok(r7, 0x10u, 4u)) {
            switch (d->retOrFlags) {
            case 1u: /* 0x0800CE4C */
                ew_w16(ewram, r7 + 0xAu, 0x94u);
                break;
            case 2u: /* 0x0800D204 */
                ew_w16(ewram, r7 + 8u, 0x32u);
                ew_w16(ewram, r7 + 0xAu, 0x9Eu);
                break;
            case 3u: /* 0x0800D346 */
                ew_w16(ewram, r7 + 8u, 0x50u);
                ew_w16(ewram, r7 + 0xAu, 0x9Eu);
                ew_w8(ewram, r7 + 3u, 0xCu);
                break;
            case 4u: /* 0x0800D35C: str r1, [r7, #8] writes 32-bit 0x50 */
                ew_w32(ewram, r7 + 8u, 0x50u);
                ew_w8(ewram, r7 + 3u, 2u);
                ew_w8(ewram, r7 + 0xCu, 3u);
                break;
            case 5u: /* 0x0800D3E8 */
                ew_w16(ewram, r7 + 8u, 5u);
                ew_w16(ewram, r7 + 0xAu, 0x85u);
                ew_w8(ewram, r7 + 3u, 1u);
                break;
            default:
                break;
            }
        }
        break;
    case PA_RANDOM_TBL: { /* 0x0800D074 */
        u32 rng = (calls && calls->rngNext) ? calls->rngNext(ctx) : 0u;
        u32 rem = (calls && calls->biosDivMod)
                  ? calls->biosDivMod(ctx, (s32)rng, 8)
                  : (u32)((s32)rng % 8);
        u32 chipId = rom_r16(rom, romSize, d->tblAddr + rem * 2u);
        if (calls && calls->chipAttack) {
            ret = calls->chipAttack(ctx, chipId);
        }
        if (ewram && ew_ok(r7, 0x10u, 1u)) {
            ew_w8(ewram, r7 + 0xFu, 1u);
        }
        break;
    }
    default:
        break;
    }
    if (outRet) {
        *outRet = ret;
    }
    return 1u;
}

/* =========================================================================
 * Part B & C: Form handlers (25 non-empty + 77 empty = 102 addresses, RS == BM)
 * ========================================================================= */

/* Shared no-op for all 77 empty form handlers (Part C). */
void RomGbaFormHandlerNoop(void) {
}

static const u32 kEmptyFormHandlers[77] = {
    0x0800DB6Cu, 0x0800DB6Eu, 0x0800DB70u, 0x0800DB9Au, 0x0800DC9Au, 0x0800DCF4u,
    0x0800DCF6u, 0x0800DCF8u, 0x0800DCFAu, 0x0800DD06u, 0x0800DD08u, 0x0800DD0Au,
    0x0800DD0Cu, 0x0800DD0Eu, 0x0800DD10u, 0x0800DD12u, 0x0800DD60u, 0x0800DD62u,
    0x0800DD64u, 0x0800DD66u, 0x0800DD68u, 0x0800DD74u, 0x0800DD76u, 0x0800DD78u,
    0x0800DD7Au, 0x0800DD7Cu, 0x0800DD7Eu, 0x0800DD80u, 0x0800DDD0u, 0x0800DDD2u,
    0x0800DDD4u, 0x0800DDD6u, 0x0800DDD8u, 0x0800DDE4u, 0x0800DDE6u, 0x0800DDE8u,
    0x0800DDEAu, 0x0800DDECu, 0x0800DDEEu, 0x0800DDF0u, 0x0800E018u, 0x0800E01Au,
    0x0800E01Cu, 0x0800E01Eu, 0x0800E020u, 0x0800E024u, 0x0800E026u, 0x0800E038u,
    0x0800E03Au, 0x0800E056u, 0x0800E058u, 0x0800E0E0u, 0x0800E0E2u, 0x0800B638u,
    0x0800B63Au, 0x0800B63Cu, 0x0800B646u, 0x0800B648u, 0x0800B64Au, 0x0800B64Cu,
    0x0800B64Eu, 0x0800B650u, 0x0800B652u, 0x0800B654u, 0x0800B656u, 0x0800B884u,
    0x0800B886u, 0x0800B888u, 0x0800B89Eu, 0x0800B8A0u, 0x0800B8A2u, 0x0800B8A4u,
    0x0800B8A6u, 0x0800B8A8u, 0x0800B8AAu, 0x0800B8ACu, 0x0800B8AEu
};

/*
 * Dispatches any of the 102 form handlers (25 non-empty + 77 empty; RS == BM).
 * Returns 1 if addr is handled, 0 if unknown.
 */
u32 RomGbaFormHandlerDispatchCb(u8 *ewram, const u8 *rom, u32 romSize,
                                u32 addr, u32 r5, u32 r7,
                                const struct RomGbaFormHandlerCalls *calls, void *ctx) {
    u32 a = addr & ~1u;
    u32 i;
    switch (a) {
    case 0x0800DB72u: /* Spawn two aura companions (r4=2, r4=3) into [r5+0x64]/[r5+0x68] */
        if (ewram && ew_ok(r5, 0x6Cu, 4u)) {
            u32 obj = (calls && calls->companionSpawn) ? calls->companionSpawn(ctx, 2u) : 0u;
            ew_w32(ewram, r5 + 0x64u, obj);
            if (obj != 0u && ew_ok(obj, 0x64u, 4u)) {
                ew_w32(ewram, obj + 0x60u, r5 + 0x60u);
            }
            obj = (calls && calls->companionSpawn) ? calls->companionSpawn(ctx, 3u) : 0u;
            ew_w32(ewram, r5 + 0x68u, obj);
            if (obj != 0u && ew_ok(obj, 0x64u, 4u)) {
                ew_w32(ewram, obj + 0x60u, r5 + 0x60u);
            }
        }
        return 1u;
    case 0x0800DB9Cu: /* 0x080CC5F4(r4=0x810) -> [r5+0x60] */
        if (ewram && ew_ok(r5, 0x64u, 4u)) {
            u32 obj = (calls && calls->fireCompanionSpawn) ? calls->fireCompanionSpawn(ctx, 0x810u) : 0u;
            ew_w32(ewram, r5 + 0x60u, obj);
        }
        return 1u;
    case 0x0800DBACu: /* Unless stat 0x26 == 2: 0x080C3D84((0x14<<16)|(s25*8), rom[0x0800DBD8+s25]) */
        if (calls && calls->getNaviStat8) {
            if (calls->getNaviStat8(ctx, 0x26u) != 2u) {
                u32 s25 = calls->getNaviStat8(ctx, 0x25u);
                u32 arg0 = (0x14u << 16) | (s25 * 8u);
                u32 arg1 = rom_r8(rom, romSize, 0x0800DBD8u + s25);
                if (calls->thunderCompanion) {
                    calls->thunderCompanion(ctx, arg0, arg1);
                }
            }
        }
        return 1u;
    case 0x0800DBE4u: /* stat25 table -> [r5+0x64], 0x080F30B0(2), [[r5+0x58]+0x78] -> [r5+0x60], [r5+0x6C]=0 */
        if (ewram && ew_ok(r5, 0x70u, 4u)) {
            u32 s25 = (calls && calls->getNaviStat8) ? calls->getNaviStat8(ctx, 0x25u) : 0u;
            u32 sub;
            ew_w32(ewram, r5 + 0x64u, rom_r8(rom, romSize, 0x0800DC0Cu + s25));
            if (calls && calls->helperF30B0) {
                calls->helperF30B0(ctx, 2u);
            }
            sub = ew_r32(ewram, r5 + 0x58u) + 0x70u;
            if (ew_ok(sub, 0xCu, 4u)) {
                ew_w32(ewram, r5 + 0x60u, ew_r32(ewram, sub + 8u));
            }
            ew_w32(ewram, r5 + 0x6Cu, 0u);
        }
        return 1u;
    case 0x0800DC18u: /* 0x080CCF34(r4=0) -> [r5+0x74] */
        if (ewram && ew_ok(r5, 0x78u, 4u)) {
            u32 obj = (calls && calls->companionSpawn) ? calls->companionSpawn(ctx, 0u) : 0u;
            ew_w32(ewram, r5 + 0x74u, obj);
        }
        return 1u;
    case 0x0800DC24u: /* 0x080F3FE8(3), 0x080C795C(stat26), rom[0x0800DC48+stat25] -> [r5+0x60] */
        if (calls && calls->helperF3FE8) {
            calls->helperF3FE8(ctx, 3u);
        }
        if (calls && calls->getNaviStat8) {
            u32 s26 = calls->getNaviStat8(ctx, 0x26u);
            u32 s25;
            if (calls->helperC795C) {
                calls->helperC795C(ctx, s26);
            }
            s25 = calls->getNaviStat8(ctx, 0x25u);
            if (ewram && ew_ok(r5, 0x64u, 4u)) {
                ew_w32(ewram, r5 + 0x60u, rom_r8(rom, romSize, 0x0800DC48u + s25));
            }
        }
        return 1u;
    case 0x0800DC54u: /* 0x080C927C(), 0x080F4400(2, sub), [sub+8] -> [r5+0x68], rom[0x0800DC7C+stat25] -> [r5+0x60] */
        if (calls && calls->helperC927C) {
            calls->helperC927C(ctx);
        }
        if (ewram && ew_ok(r5, 0x6Cu, 4u)) {
            u32 sub = ew_r32(ewram, r5 + 0x58u) + 0x70u;
            u32 s25;
            if (calls && calls->helperF4400) {
                calls->helperF4400(ctx, 2u, sub);
            }
            if (ew_ok(sub, 0xCu, 4u)) {
                ew_w32(ewram, r5 + 0x68u, ew_r32(ewram, sub + 8u));
            }
            s25 = (calls && calls->getNaviStat8) ? calls->getNaviStat8(ctx, 0x25u) : 0u;
            ew_w32(ewram, r5 + 0x60u, rom_r8(rom, romSize, 0x0800DC7Cu + s25));
        }
        return 1u;
    case 0x0800DC88u: /* 0x0800BFFE() -> (v<<8)|1 -> 0x080CCF34 -> [r5+0x74] */
        if (ewram && ew_ok(r5, 0x78u, 4u)) {
            u32 v = (calls && calls->helperBFFE) ? calls->helperBFFE(ctx) : 0u;
            u32 obj = (calls && calls->companionSpawn) ? calls->companionSpawn(ctx, (v << 8) + 1u) : 0u;
            ew_w32(ewram, r5 + 0x74u, obj);
        }
        return 1u;
    case 0x0800DCE8u: /* 0x080CC61A([[r5+0x58]+0x48]) */
        if (ewram && ew_ok(r5, 0x5Cu, 4u)) {
            u32 sub = ew_r32(ewram, r5 + 0x58u);
            if (ew_ok(sub, 0x4Cu, 4u) && calls && calls->fireCompanionTell) {
                calls->fireCompanionTell(ctx, ew_r32(ewram, sub + 0x48u));
            }
        }
        return 1u;
    case 0x0800DCFCu:
    case 0x0800DD6Au:
    case 0x0800DDDAu: /* 0x080CC61A([r5+0x60]) */
        if (ewram && ew_ok(r5, 0x64u, 4u) && calls && calls->fireCompanionTell) {
            calls->fireCompanionTell(ctx, ew_r32(ewram, r5 + 0x60u));
        }
        return 1u;
    case 0x0800E02Au: /* if [r5+0x64] != 0: 0x080C5FFC([r5+0x64]) */
        if (ewram && ew_ok(r5, 0x68u, 4u)) {
            u32 v = ew_r32(ewram, r5 + 0x64u);
            if (v != 0u && calls && calls->helperC5FFC) {
                calls->helperC5FFC(ctx, v);
            }
        }
        return 1u;
    case 0x0800E03Eu: /* 0x080C9498(0x6F), unless stat 0x26 == 2: 0x080C94AE() */
        if (calls && calls->junkmanClear) {
            calls->junkmanClear(ctx, 0x6Fu);
        }
        if (calls && calls->getNaviStat8 && calls->getNaviStat8(ctx, 0x26u) != 2u) {
            if (calls->junkmanJunk) {
                calls->junkmanJunk(ctx);
            }
        }
        return 1u;
    case 0x0800E0E4u: /* 0x0800E1CA(side) */
        if (ewram && ew_ok(r5, 0x17u, 1u) && calls && calls->boostHandNullBreak30) {
            calls->boostHandNullBreak30(ctx, ew_r8(ewram, r5 + 0x16u));
        }
        return 1u;
    case 0x0800E0F4u: /* WindSoul setup */
        if (calls && calls->setStatusBits) {
            calls->setStatusBits(ctx, 0x30u);
        }
        if (calls && calls->collRegionSet) {
            calls->collRegionSet(ctx, 0x10u, 2u, 0u);
        }
        {
            u32 wind = (calls && calls->windSpawn) ? calls->windSpawn(ctx, 1u) : 0u;
            if (ewram && ew_ok(r5, 0x5Cu, 4u)) {
                u32 sub = ew_r32(ewram, r5 + 0x58u);
                if (ew_ok(sub, 0x60u, 4u)) {
                    ew_w32(ewram, sub + 0x5Cu, wind);
                }
            }
        }
        if (ewram && ew_ok(r5, 0x17u, 1u) && calls && calls->boostHandWind10) {
            calls->boostHandWind10(ctx, ew_r8(ewram, r5 + 0x16u));
        }
        return 1u;
    case 0x0800E11Cu: /* 0x080E3604(r4=0x000A0306) */
        if (calls && calls->helperE3604) {
            calls->helperE3604(ctx, 0x000A0306u);
        }
        return 1u;
    case 0x0800E12Cu: /* leaf: *([r5+0x58]) = 0x6A */
        if (ewram && ew_ok(r5, 0x5Cu, 4u)) {
            u32 sub = ew_r32(ewram, r5 + 0x58u);
            if (ew_ok(sub, 1u, 1u)) {
                ew_w8(ewram, sub, 0x6Au);
            }
        }
        return 1u;
    case 0x0800E134u: /* 0x0800E194(side) */
        if (ewram && ew_ok(r5, 0x17u, 1u) && calls && calls->boostHandNull10) {
            calls->boostHandNull10(ctx, ew_r8(ewram, r5 + 0x16u));
        }
        return 1u;
    case 0x0800E13Eu: /* 0x080E6E4C() */
        if (calls && calls->helperE6E4C) {
            calls->helperE6E4C(ctx);
        }
        return 1u;
    case 0x0800E146u: /* 0x080CD81E(col, row, 0, 0, rom_w[0x0800E168 + side*4], 0, 0x2100) */
        if (ewram && ew_ok(r5, 0x17u, 1u) && calls && calls->regionSpawnFrozen) {
            u32 col = ew_r8(ewram, r5 + 0x12u);
            u32 row = ew_r8(ewram, r5 + 0x13u);
            u32 side = ew_r8(ewram, r5 + 0x16u);
            u32 r4Val = rom_r32(rom, romSize, 0x0800E168u + side * 4u);
            calls->regionSpawnFrozen(ctx, col, row, 0u, 0u, r4Val, 0u, 0x2100u);
        }
        return 1u;
    case 0x0800E174u: /* 0x0800E294(side) */
        if (ewram && ew_ok(r5, 0x17u, 1u) && calls && calls->helperE294) {
            calls->helperE294(ctx, ew_r8(ewram, r5 + 0x16u));
        }
        return 1u;
    case 0x0800E17Eu: /* 0x0800F4DE(side, 0), 0x08012F82(0x08000000), 0x0800EAC6() */
        if (ewram && ew_ok(r5, 0x17u, 1u) && calls && calls->helperF4DE) {
            calls->helperF4DE(ctx, ew_r8(ewram, r5 + 0x16u), 0u);
        }
        if (calls && calls->setStatusBits) {
            calls->setStatusBits(ctx, 0x08000000u);
        }
        if (calls && calls->helperEAC6) {
            calls->helperEAC6(ctx);
        }
        return 1u;
    case 0x0800B63Eu: /* 0x080CCF54() */
        if (calls && calls->helperCCF54) {
            calls->helperCCF54(ctx);
        }
        return 1u;
    case 0x0800B88Au: /* 0x080CCF34(r4=0x10002) -> [r7], [obj+0x60]=0 */
        if (ewram && ew_ok(r7, 4u, 4u)) {
            u32 obj = (calls && calls->companionSpawn) ? calls->companionSpawn(ctx, 0x00010002u) : 0u;
            ew_w32(ewram, r7, obj);
            if (obj != 0u && ew_ok(obj, 0x64u, 4u)) {
                ew_w32(ewram, obj + 0x60u, 0u);
            }
        }
        return 1u;
    default:
        break;
    }
    for (i = 0u; i < 77u; i++) {
        if (kEmptyFormHandlers[i] == a) {
            RomGbaFormHandlerNoop();
            return 1u;
        }
    }
    return 0u;
}
