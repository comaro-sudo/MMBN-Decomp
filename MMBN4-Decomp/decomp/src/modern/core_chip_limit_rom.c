/*
 * core_chip_limit_rom.c — ROM-traced Battle Mega/Giga Chip Limit & Queue Sanitizer
 *
 * Directly traced to MMBN4 US Red Sun / Blue Moon (`code_00.s`, 0x08008592..0x080086FC):
 *   - 0x08008592  BattleCheckChipPickAllowed  (1/1 CPSR-flag caller: Z=1 allowed)
 *   - 0x080085F4  BattleCheckChipPickWithCode (1/1 CPSR-flag caller: Z=1 allowed)
 *   - 0x0800865C  BattleSanitizeQueuedChip    (0 CPSR-flag callers; replaces invalid with 0x0184)
 */

#include "modern_api.h"

#define ROM_CHIP_KEY_MAX_ID     0x0160u
#define ROM_CHIP_FALLBACK_ID    0x0184u

/*
 * 0x08008592 / 0x080085F4: validates whether a packed folder/custom entry
 * (chipId | (code << 9)) passes the Mega/Giga folder limit and anti-cheat key check.
 * Returns 1 if allowed (ROM Z=1), 0 if refused (ROM Z=0).
 */
u32 RomBattleCheckChipLimit(u16 packedEntry,
                            u8 chipClass,
                            u8 usedMega,
                            u8 usedGiga,
                            u8 limitMega,
                            u8 limitGiga,
                            u8 keyValid) {
    u16 chipId = (u16)(packedEntry & 0x01FFu);
    u8 code = (u8)(packedEntry >> 9);

    if (code != 0x1Bu) {
        if (chipClass == 1u && usedMega > limitMega) {
            return 0u;
        }
        if (chipClass == 2u && usedGiga > limitGiga) {
            return 0u;
        }
    }
    if (chipId < ROM_CHIP_KEY_MAX_ID && !keyValid) {
        return 0u;
    }
    return 1u;
}

/*
 * 0x0800865C: sanitizes the currently queued battle chip ID in-place.
 * If invalid (fails key check when not PA-flagged, or exceeds Mega/Giga count),
 * overwrites *ioChipId with 0x0184 and returns 1 (sanitized); else returns 0.
 */
u32 RomBattleSanitizeQueuedChip(u16 *ioChipId,
                                u8 queueFlags,
                                u8 chipClass,
                                u8 usedMega,
                                u8 usedGiga,
                                u8 limitMega,
                                u8 limitGiga,
                                u8 keyValid) {
    u16 id;
    u32 isSpecial;

    if (!ioChipId) {
        return 0u;
    }
    id = *ioChipId;
    if (id == 0xFFFFu) {
        return 0u;
    }
    isSpecial = ((queueFlags & 0x02u) != 0u) ? 1u : 0u;
    if (!isSpecial && !keyValid) {
        *ioChipId = ROM_CHIP_FALLBACK_ID;
        return 1u;
    }
    if (id >= 0x00BBu && id <= 0x00C2u) {
        return 0u;
    }
    if (chipClass == 1u) {
        u32 cap = (u32)limitMega + isSpecial;
        if ((u32)usedMega >= cap) {
            *ioChipId = ROM_CHIP_FALLBACK_ID;
            return 1u;
        }
    } else if (chipClass == 2u) {
        u32 cap = (u32)limitGiga + isSpecial;
        if ((u32)usedGiga >= cap) {
            *ioChipId = ROM_CHIP_FALLBACK_ID;
            return 1u;
        }
    }
    return 0u;
}
