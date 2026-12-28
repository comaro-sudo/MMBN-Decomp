/* HLE hooks: RNG and event flags (C-1, C-2 batch 1). One area of the hook table, joined in registry.c;
 * the shared helpers and the HleDef row format are in hle_util.h. */
#include "hle_util.h"

/* ---- 0x08001AF8 SeedRNG: ldr r0,=seed; ldr r1,=0x02001790; str r0,[r1]; mov pc,lr ---- */

static int hle_seed_rng(Emu* emu, EmuCpu* c, void* user) {
    u32 v = 0;
    SeedRNG(&v);
    if (MUTATE(user)) v ^= 1;
    emu_write32(emu, RNG_ADDR, v);
    c->r[0] = v;
    c->r[1] = RNG_ADDR;
    c->r[15] = c->r[14];
    return HLE_CYCLES_SEED_RNG;
}


static int hle_get_rng(Emu* emu, EmuCpu* c, void* user) { return rng_step(emu, c, user, RNG_ADDR, false); }
static int hle_get_pos_rng(Emu* emu, EmuCpu* c, void* user) { return rng_step(emu, c, user, RNG_ADDR, true); }
static int hle_get_rng2(Emu* emu, EmuCpu* c, void* user) { return rng_step(emu, c, user, RNG2_ADDR, false); }
static int hle_get_pos_rng2(Emu* emu, EmuCpu* c, void* user) { return rng_step(emu, c, user, RNG2_ADDR, true); }
static int hle_get_rng3(Emu* emu, EmuCpu* c, void* user) { return rng_step(emu, c, user, RNG3_ADDR, false); }

/* ---- event flags (sl = gToolkit, [sl+0x48] = flag bytes, MSB first) ----
 * Common head: r3 = base + (id >> 3) (adds: C, V); r1 = 0x80 >> (id & 7).
 * The shifts leave C = 0; V comes from the add. Any 32-bit id (cprep4 A1:
 * RomGbaEventFlag* on EWRAM); declines a flag byte outside EWRAM, where the C
 * does nothing and the asm reads or writes anyway. */
static uint8_t* flags_ewram(Emu* emu) { return ram_ptr(emu, 0x02000000u, 0x40000u); }

static bool flag_head(Emu* emu, const EmuCpu* c, uint32_t* base, uint32_t* addr, uint32_t* mask, uint32_t* cpsr) {
    uint32_t id = c->r[0];
    *base = emu_read32(emu, c->r[10] + 0x48);
    *addr = *base + (id >> 3);
    *mask = 0x80u >> (id & 7);
    if (!flags_ewram(emu) || *addr < 0x02000000u || *addr >= 0x02040000u) return false;
    uint32_t f = flags_add(c->cpsr, *base, id >> 3);
    *cpsr = set_cv(f, 0, !!(f & EMU_CPSR_V));
    return true;
}

/* 0x080250A0 TestEventFlag: ...; ldrb r0,[r3]; tst r0,r1; mov pc,lr (result in Z) */
static int hle_test_event_flag(Emu* emu, EmuCpu* c, void* user) {
    uint32_t base, addr, mask, cpsr;
    if (!flag_head(emu, c, &base, &addr, &mask, &cpsr)) return -1;
    int set = (int) RomGbaEventFlagTest(flags_ewram(emu), base, c->r[0]);
    if (MUTATE(user)) set = !set;
    c->r[0] = emu_read8(emu, addr);
    c->r[1] = mask;
    c->r[3] = addr;
    c->cpsr = nz(cpsr, set ? mask : 0);
    c->r[15] = c->r[14];
    return HLE_CYCLES_TEST_EVENT_FLAG;
}

/* 0x0802504C SetEventFlag: ...; ldrb r0,[r3]; orrs r0,r1; strb r0,[r3]; mov pc,lr */
static int hle_set_event_flag(Emu* emu, EmuCpu* c, void* user) {
    uint32_t base, addr, mask, cpsr;
    if (!flag_head(emu, c, &base, &addr, &mask, &cpsr)) return -1;
    RomGbaEventFlagSet(flags_ewram(emu), base, MUTATE(user) ? c->r[0] + 1 : c->r[0]);
    uint32_t byte = emu_read8(emu, addr);
    c->r[0] = byte;
    c->r[1] = mask;
    c->r[3] = addr;
    c->cpsr = nz(cpsr, byte);
    c->r[15] = c->r[14];
    return HLE_CYCLES_SET_EVENT_FLAG;
}

/* 0x08025068 ClearEventFlag (..; bics r0,r1; strb) and 0x08025084 ToggleEventFlag (..; eors r0,r1; strb) */
static int flag_change(Emu* emu, EmuCpu* c, void* user, bool toggle) {
    uint32_t base, addr, mask, cpsr;
    if (!flag_head(emu, c, &base, &addr, &mask, &cpsr)) return -1;
    uint8_t* ew = flags_ewram(emu);
    uint32_t id = c->r[0];
    if (MUTATE(user)) {  /* always visible: clear sets the bit, toggle does nothing */
        if (!toggle) RomGbaEventFlagSet(ew, base, id);
    } else if (toggle) {
        RomGbaEventFlagToggle(ew, base, id);
    } else {
        RomGbaEventFlagClear(ew, base, id);
    }
    uint32_t byte = emu_read8(emu, addr);
    c->r[0] = byte;
    c->r[1] = mask;
    c->r[3] = addr;
    c->cpsr = nz(cpsr, byte);
    c->r[15] = c->r[14];
    return HLE_CYCLES_SET_EVENT_FLAG;
}
static int hle_clear_event_flag(Emu* emu, EmuCpu* c, void* user) { return flag_change(emu, c, user, false); }
static int hle_toggle_event_flag(Emu* emu, EmuCpu* c, void* user) { return flag_change(emu, c, user, true); }

const HleDef hle_defs_rng_flags[] = {
    { "SeedRNG", 0x08001AF8u, 0, 0x4920481Fu, hle_seed_rng, { 0x08001AFEu }, false, true },
    { "GetRNG", 0x08001B00u, 0, 0x4F1FB580u, hle_get_rng, { 0x08001B14u }, false, true },
    { "GetPositiveSignedRNG", 0x08001B16u, 0, 0x4F1BB580u, hle_get_pos_rng, { 0x08001B2Eu }, false, true },
    { "GetSecondaryRNG", 0x08001B30u, 0, 0x4F16B580u, hle_get_rng2, { 0x08001B44u }, false, true },
    { "GetPositiveSignedSecondaryRNG", 0x08001B46u, 0, 0x4F11B580u, hle_get_pos_rng2, { 0x08001B5Eu }, false, true },
    { "GetTertiaryRNG", 0x08001B60u, 0, 0x4F0CB580u, hle_get_rng3, { 0x08001B74u }, false, false },
    { "TestEventFlag", 0x080250A0u, 4, 0x6C9B4653u, hle_test_event_flag, { 0x080250B4u }, false, true },
    { "SetEventFlag", 0x0802504Cu, 4, 0x6C9B4653u, hle_set_event_flag, { 0x08025062u }, false, true },
    { "ClearEventFlag", 0x08025068u, 4, 0x6C9B4653u, hle_clear_event_flag, { 0x0802507Eu }, false, true },
    { "ToggleEventFlag", 0x08025084u, 4, 0x6C9B4653u, hle_toggle_event_flag, { 0x0802509Au }, false, false },
};
const int hle_n_rng_flags = (int) (sizeof hle_defs_rng_flags / sizeof hle_defs_rng_flags[0]);

/* --hle-fuzz inputs for this area's functions: n = the name, c = the registers
 * (r0-r7 random already), sl = the toolkit pointer of the last real call. */
void hle_fuzz_rng_flags(Emu* emu, const char* n, EmuCpu* c, uint32_t sl) {
    (void) emu, (void) n, (void) c, (void) sl;
    if (strstr(n, "RNG")) {
        uint32_t a = strstr(n, "Tertiary") ? RNG3_ADDR : strstr(n, "Secondary") ? RNG2_ADDR : RNG_ADDR;
        emu_write32(emu, a, frand() % 4 ? frand() : frand() % 8);
        return;
    }
    if (strstr(n, "EventFlag")) {
        /* mostly the flag bytes; one in four further (accepted since cprep4). Only the test reads far
         * (ids above 0xFFFF too); the writers stay within 0x1000 bytes so the asm's stores cannot wreck the run. */
        bool test = strstr(n, "Test") != NULL;
        c->r[0] = frand() % 4 ? frand() % 0x4000u : test ? 0x4000u + frand() % 0x40000u : 0x4000u + frand() % 0x4000u;
        return;
    }
}
