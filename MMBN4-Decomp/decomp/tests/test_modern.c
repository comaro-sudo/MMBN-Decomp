/* Host unit test suite for MMBN4 portable C modules (Phase E2).
 * Built and executed natively via `make modern-test`. */

#include <assert.h>
#include <stdio.h>
#include <string.h>


#include "modern_api.h"

static u8 gTestSaveBlock[SAVE_BLOCK_SIZE + 0x200];
static u8 gTestEwramImage[0x73D2];
static void test_progress_and_flags(void) {
    struct Toolkit tk;
    u32 rng = 0;

    memset(&tk, 0, sizeof(tk));
    memset(gTestSaveBlock, 0, sizeof(gTestSaveBlock));
    RebuildSavePointers(&tk, gTestSaveBlock, 0x16C);

    /* Verify save-block relocation offsets */
    assert((u8 *)tk.gameState == gTestSaveBlock + 0x16C + 0x0000);
    assert((u8 *)tk.progress  == gTestSaveBlock + 0x16C + 0x0084);
    assert(tk.eventFlags      == gTestSaveBlock + 0x16C + 0x0118);
    assert((u8 *)tk.naviStatShadow == gTestSaveBlock + 0x16C + 0x3CE8);

    /* Playthrough tier capping */
    assert(GetPlaythrough(&tk) == 0 && GetPlaythroughTier(&tk) == 0);
    IncPlaythrough(&tk);
    assert(GetPlaythrough(&tk) == 1 && GetPlaythroughTier(&tk) == 1);
    IncPlaythrough(&tk);
    assert(GetPlaythrough(&tk) == 2 && GetPlaythroughTier(&tk) == 2);
    IncPlaythrough(&tk);
    assert(GetPlaythrough(&tk) == 3 && GetPlaythroughTier(&tk) == 2);

    /* Game time capping */
    tk.progress->gameTimeFrames = 0x014988EFu;
    CapIncrementGameTimeFrames(&tk);
    assert(tk.progress->gameTimeFrames == 0x014988F0u);
    CapIncrementGameTimeFrames(&tk);
    assert(tk.progress->gameTimeFrames == 0x014988F0u);

    /* MSB-first event flag bitfield */
    assert(!EventFlagTest(&tk, 0x0017));
    EventFlagSet(&tk, 0x0017);
    assert(EventFlagTest(&tk, 0x0017));
    assert(tk.eventFlags[0x0017 >> 3] == (0x80u >> (0x0017 & 7)));
    EventFlagToggle(&tk, 0x0017);
    assert(!EventFlagTest(&tk, 0x0017));
    EventFlagSet(&tk, 0x1166);
    assert(EventFlagTest(&tk, 0x1166));
    EventFlagClear(&tk, 0x1166);
    assert(!EventFlagTest(&tk, 0x1166));

    /* RNG exact bit-rotation + XOR step */
    SeedRNG(&rng);
    assert(rng == RNG_INIT_SEED);
    assert(StepRNG(&rng) == ((((RNG_INIT_SEED << 1) | (RNG_INIT_SEED >> 31)) + 1u) ^ RNG_XOR_MASK));
    assert(StepPositiveSignedRNG(&rng) >= 0);
}

static void test_input_and_memory(void) {
    struct Toolkit tk;
    struct MainState ms;
    struct JoypadState jp;
    u32 src[4] = {0x11223344u, 0x55667788u, 0x99AABBCCu, 0xDDEEFF00u};
    u32 dst[4] = {0};

    memset(&tk, 0, sizeof(tk));
    memset(&ms, 0, sizeof(ms));
    memset(&jp, 0, sizeof(jp));
    tk.mainState = &ms;
    tk.joypad = &jp;

    /* Press A+B+Start+Select (active-low in REG_KEYINPUT) */
    Joypad_Poll(&jp, (u16)~(KEY_A | KEY_B | KEY_SELECT | KEY_START));
    assert(jp.held == (KEY_A | KEY_B | KEY_SELECT | KEY_START));
    assert(jp.pressed == (KEY_A | KEY_B | KEY_SELECT | KEY_START));
    assert(CheckSoftReset(&tk, 1) == 1);
    assert(ms.softResetTimer == 10);
    assert(CheckSoftReset(&tk, 1) == 0); /* cooled down */

    CopyWords(src, dst, sizeof(src));
    assert(memcmp(src, dst, sizeof(src)) == 0);
    ZeroFillByWord(dst, sizeof(dst));
    assert(dst[0] == 0 && dst[3] == 0);
}

static void test_save_inventory_and_souls(void) {
    struct Toolkit tk;
    struct BattleChipData chip;
    u32 keySlot = 0x1234565Au;
    u32 sum1, sum2;

    memset(&tk, 0, sizeof(tk));
    memset(gTestSaveBlock, 0, sizeof(gTestSaveBlock));
    memset(gTestEwramImage, 0, sizeof(gTestEwramImage));
    RebuildSavePointers(&tk, gTestSaveBlock, 0x0BC);

    /* Save magic + checksum + XOR round-trip */
    WriteSaveMagic(tk.progress);
    assert(VerifySaveMagic(tk.progress) == 1);
    gTestEwramImage[0] = 0x42;
    gTestEwramImage[0x73D1] = 0x10;
    sum1 = ComputeSaveChecksum(gTestEwramImage, tk.progress, 0x16);
    assert(sum1 == 0x42 + 0x10 + 0x16);

    XorSaveImage(gTestEwramImage, sizeof(gTestEwramImage), &keySlot);
    assert(gTestEwramImage[0] == (0x42 ^ 0x5A));
    XorSaveImage(gTestEwramImage, sizeof(gTestEwramImage), &keySlot);
    assert(gTestEwramImage[0] == 0x42);
    sum2 = ComputeSaveChecksum(gTestEwramImage, tk.progress, 0x16);
    assert(sum2 == sum1);

    /* Folder encoding & Zenny/BugFrags/Pack */
    u16 entry = FolderMakeEntry(149, 26); /* chip 149, '*' code */
    assert(FolderEntryChipId(entry) == 149);
    assert(FolderEntryChipCode(entry) == 26);

    tk.chipPack[1][0] = 2;
    tk.chipPack[1][1] = 3;
    assert(ChipPackCountById(&tk, 1) == 5);
    assert(AddZenny(&tk, 1500000) == 999999u);
    assert(AddBugFrags(&tk, 50000) == 9999u);
    assert(AddItemClamped(&tk, 0xB0, 10, 4) == 4);
    assert(GetItemCount(&tk, 0xB0) == 4);

    /* Double Soul unite check (Roll Soul = flag 0x17, kind 0x04; Wood Soul = flag 0x22, kind 0x03) */
    memset(&chip, 0, sizeof(chip));
    chip.kind = 0x04; /* Roll Soul */
    assert(FindDoubleSoulForChip(&tk, &chip, GetAllDoubleSoulFlags(), 0) == SOUL_NONE);
    EventFlagSet(&tk, 0x17);
    assert(FindDoubleSoulForChip(&tk, &chip, GetAllDoubleSoulFlags(), 0) == SOUL_ROLL);
    assert(FindDoubleSoulForChip(&tk, &chip, GetAllDoubleSoulFlags(), 1u << 0) == SOUL_NONE);

    chip.kind = 0x03; /* Wood Soul */
    EventFlagSet(&tk, 0x22);
    assert(FindDoubleSoulForChip(&tk, &chip, GetAllDoubleSoulFlags(), 0) == SOUL_WOOD);
}

static void test_battle_score_and_id_raise(void) {
    /* Virus scaling: +2 per tier, capped by (5 - rankField) */
    assert(RaiseEnemyIdForPlaythrough(0x10, 0, 0, 0) == 0x10);
    assert(RaiseEnemyIdForPlaythrough(0x10, 0, 1, 0) == 0x12);
    assert(RaiseEnemyIdForPlaythrough(0x10, 0, 2, 0) == 0x14);
    assert(RaiseEnemyIdForPlaythrough(0x10, 0, 5, 0) == 0x14); /* tier capped at 2 */
    assert(RaiseEnemyIdForPlaythrough(0x10, 4, 2, 0) == 0x11); /* maxRaise = 1 */
    assert(RaiseEnemyIdForPlaythrough(0x10, 0, 2, 0x80) == 0x10); /* fixed-tier flag */

    /* Navi scaling: +1 per tier, capped by (2 - rankField) */
    assert(RaiseEnemyIdForPlaythrough(0x90, 0, 1, 0) == 0x91);
    assert(RaiseEnemyIdForPlaythrough(0x90, 0, 2, 0) == 0x92);
    assert(RaiseEnemyIdForPlaythrough(0x90, 1, 2, 0) == 0x91);
    assert(RaiseEnemyIdForPlaythrough(0xE4, 0, 2, 0) == 0xE4); /* >= 0xE4 untouched */

    /* Busting Level sub-scores */
    assert(ScoreBustingFlinch(0) == 1);
    assert(ScoreBustingFlinch(1) == 0);
    assert(ScoreBustingFlinch(4) == -3);
    assert(ScoreBustingMovement(2) == 1);
    assert(ScoreBustingMovement(3) == 0);
    assert(ScoreBustingMultiDelete(1) == 0);
    assert(ScoreBustingMultiDelete(3) == 4);
    assert(ScoreBustingHpRatio(49, 100) == 0);
    assert(ScoreBustingHpRatio(50, 100) == 1);
    assert(ScoreBustingHpRatio(75, 100) == 2);
    assert(ScoreBustingHpRatio(100, 100) == 3);
    assert(ClampBustingLevel(-5) == 1);
    assert(ClampBustingLevel(15) == 11);
}

static void test_world_tournaments_and_md(void) {
    struct Toolkit tk;
    u8 entered[3] = {0, 1, 1};
    struct TournamentBracketSlot brackets[3][8];
    struct MysteryDataEntry mdList[4] = {
        {1, 0, 0x0D05, 0, 0},
        {5, 0, 0x0D06, 0, 0}, /* type 5 skipped */
        {2, 0, 0x0D07, 0, 0},
        {0, 0, 0, 0, 0},      /* terminator */
    };

    memset(&tk, 0, sizeof(tk));
    memset(gTestSaveBlock, 0, sizeof(gTestSaveBlock));
    memset(brackets, 0, sizeof(brackets));
    RebuildSavePointers(&tk, gTestSaveBlock, 0x040);

    /* TournamentGetRound */
    assert(TournamentGetRound(entered, brackets, 0) == 4); /* not entered */
    brackets[1][3].entrantId = 0x1E;
    brackets[1][3].roundBits = 0x00;
    assert(TournamentGetRound(entered, brackets, 1) == 0);
    brackets[1][3].roundBits = 0x01;
    assert(TournamentGetRound(entered, brackets, 1) == 1);
    brackets[1][3].roundBits = 0x03;
    assert(TournamentGetRound(entered, brackets, 1) == 2);
    brackets[1][3].roundBits = 0x07;
    assert(TournamentGetRound(entered, brackets, 1) == 3);

    /* Mystery Data slots & list reset */
    assert(MysteryDataSetSlot(&tk, 0x0D05, 0x34, 0x12) == 1);
    assert(MysteryDataGetSlot(&tk, 0x0D05) == 0x1234);
    assert(MysteryDataSetSlot(&tk, 0x0100, 0, 0) == 0); /* out of range */

    EventFlagSet(&tk, 0x0D05);
    EventFlagSet(&tk, 0x0D06);
    EventFlagSet(&tk, 0x0D07);
    assert(MysteryDataResetList(&tk, mdList) == 2);
    assert(!EventFlagTest(&tk, 0x0D05));
    assert(EventFlagTest(&tk, 0x0D06)); /* type 5 stayed set */
    assert(!EventFlagTest(&tk, 0x0D07));
}

static void test_shop_and_navicust(void) {
    struct Toolkit tk;
    struct ShopStockEntry *s0;

    memset(&tk, 0, sizeof(tk));
    memset(gTestSaveBlock, 0, sizeof(gTestSaveBlock));
    RebuildSavePointers(&tk, gTestSaveBlock, 0x020);

    /* Shop pricing & stock */
    assert(ShopPriceToMoney(0, 76) == 7600u);
    assert(ShopPriceToMoney(1, 100) == 100u);

    s0 = ShopGetStock(&tk, 0);
    s0[0].type = 1; s0[0].qty = 1; s0[0].id = 160; s0[0].code = 0xFF; s0[0].price = 25;
    s0[1].type = 2; s0[1].qty = 0xFF; s0[1].id = 1; s0[1].code = 0; s0[1].price = 8;
    assert(ShopHasStock(s0, 8) == 1);
    assert(ShopTakeStock(s0, 8, 1, 160, 0xFF, 1) == 1);
    assert(s0[0].type == 2 && s0[0].id == 1); /* shifted up */
    assert(ShopTakeStock(s0, 8, 2, 1, 0, 1) == 1);
    assert(s0[0].qty == 0xFF); /* unlimited stays 0xFF */
    s0[0].qty = 2;
    assert(ShopRestockItem(s0, 8, 1) == 1);
    assert(s0[0].qty == 3);

    /* NaviCust 5x5 grid & command line */
    NaviCustClearGrid(&tk);
    assert(NaviCustSetCell(&tk, 2, 2, 1) == 1);
    assert(NaviCustSetCell(&tk, 5, 0, 1) == 0);
    assert(NaviCustGetCell(&tk, 2, 2) == 1);
    assert(NaviCustOnCommandLine(&tk, 1) == 1);
    assert(NaviCustOnCommandLine(&tk, 2) == 0);
    tk.naviCustPlaced[0] = 0xC0;
    tk.naviCustPlaced[8] = 0xC1;
    assert(NaviCustCountPlaced(&tk) == 2);
}

static void test_battle_grid_and_damage(void) {
    struct BattlePanel grid[18];

    assert(!BattleGridInBounds(0, 1));
    assert(!BattleGridInBounds(7, 1));
    assert(BattleGridInBounds(1, 1) && BattleGridIndex(1, 1) == 0);
    assert(BattleGridInBounds(6, 3) && BattleGridIndex(6, 3) == 17);

    BattleGridInitDefault(grid);
    assert(grid[BattleGridIndex(3, 2)].owner == 0);
    assert(grid[BattleGridIndex(4, 2)].owner == 1);

    /* Element triangle & panel multipliers */
    assert(BattleIsElementWeakness(1, 4) == 1); /* Fire > Wood */
    assert(BattleIsElementWeakness(4, 3) == 1); /* Wood > Elec */
    assert(BattleIsElementWeakness(3, 2) == 1); /* Elec > Aqua */
    assert(BattleIsElementWeakness(2, 1) == 1); /* Aqua > Fire */
    assert(BattleIsElementWeakness(1, 2) == 0);

    assert(BattleCalcHitDamage(100, 1, 4, 0) == 200); /* Fire vs Wood */
    assert(BattleCalcHitDamage(100, 1, 4, 4) == 400); /* Fire vs Wood on Grass */
    assert(BattleCalcHitDamage(100, 3, 0, 5) == 200); /* Elec on Ice */
    assert(BattleCalcHitDamage(100, 0, 0, 7) == 50);  /* Holy panel halves */

    /* Panel cracking & AirShoes */
    BattlePanelCrack(&grid[0], 0);
    assert(grid[0].state == 1 && BattlePanelIsWalkable(&grid[0], 0, 0) == 1);
    BattlePanelCrack(&grid[0], 0);
    assert(grid[0].state == 2 && BattlePanelIsWalkable(&grid[0], 0, 0) == 0);
    assert(BattlePanelIsWalkable(&grid[0], 1, 0) == 1);
}

static void test_custom_screen_and_pa(void) {
    u16 gauge = 0x3FE0u;
    struct CustomChipSlot sel[4] = {
        {1, 0, 1},  /* Cannon A */
        {1, 1, 1},  /* Cannon B */
        {1, 2, 1},  /* Cannon C */
        {29, 26, 1} /* AreaGrab * */
    };
    struct ProgramAdvanceRecipe recipes[1] = {
        {500, {1, 1, 1}, {0xFF, 0xFF, 0xFF}}, /* GigaCannon (Cannon A-B-C) */
    };
    u32 paStart = 99;

    /* Custom Gauge */
    assert(CustomGaugeStep(&gauge, 16) == 0 && gauge == 0x3FF0u);
    assert(CustomGaugeStep(&gauge, 32) == 1 && gauge == 0x4000u);

    /* Selection compatibility */
    assert(CustomCanSelectChip(sel, 1, 1, 1) == 1);   /* same ID, diff code */
    assert(CustomCanSelectChip(sel, 1, 29, 0) == 1);  /* diff ID, same code A */
    assert(CustomCanSelectChip(sel, 1, 29, 26) == 1); /* diff ID, '*' wildcard */
    assert(CustomCanSelectChip(sel, 1, 29, 1) == 0);  /* diff ID, diff code B */
    assert(CustomCanSelectChip(sel, 2, 29, 26) == 0); /* already mixed codes A+B -> must stay same ID */

    /* Program Advance detection */
    assert(CustomFindPA(sel, 4, recipes, 1, &paStart) == 500 && paStart == 0);
    sel[2].code = 4; /* break A-B-C sequence */
    assert(CustomFindPA(sel, 4, recipes, 1, &paStart) == 0);
}

static void test_emotion_and_karma(void) {
    s16 karma = 512;

    karma = EmotionAdjustKarma(karma, -400);
    assert(karma == 112 && EmotionIsEvilKarma(karma) == 1);
    assert(EmotionOnCounterHit(EMOTION_NORMAL, karma) == EMOTION_NORMAL); /* Evil cannot Full Synchro */

    karma = EmotionAdjustKarma(karma, 500);
    assert(karma == 612 && EmotionIsEvilKarma(karma) == 0);
    assert(EmotionOnCounterHit(EMOTION_NORMAL, karma) == EMOTION_FULL_SYNCHRO);
    assert(EmotionChipDamageMultiplier(EMOTION_FULL_SYNCHRO) == 2);
    assert(EmotionOnTakeHit(EMOTION_FULL_SYNCHRO, 10, 100) == EMOTION_NORMAL);
    assert(EmotionOnTakeHit(EMOTION_NORMAL, 30, 100) == EMOTION_ANGER);
    assert(EmotionChipDamageMultiplier(EMOTION_ANGER) == 2);
    assert(EmotionChipDamageMultiplier(EMOTION_NORMAL) == 1);
}

static void test_enemy_ai_and_sp_scaling(void) {
    assert(BossCalcSpRecordBonus(0) == 0);
    assert(BossCalcSpRecordBonus(600) == 100);  /* 10.0s -> +100 */
    assert(BossCalcSpRecordBonus(1200) == 50);  /* 20.0s -> +50 */
    assert(BossCalcSpRecordBonus(1800) == 0);   /* 30.0s -> +0 */

    assert(BossScaleSpPlusHp(2500) == 4095);
    assert(BossScaleSpPlusHp(1200) == 2400);
    assert(BossScaleSpPlusAtk(200) == 300);
    assert(BossScaleSpPlusSpeed(100) == 125);

    assert(BossAdvanceRematchRank(0, 10, 1) == 0); /* needs S-rank */
    assert(BossAdvanceRematchRank(0, 11, 1) == 1);
    assert(BossAdvanceRematchRank(4, 11, 1) == 4); /* capped at SP+ */
}

static void test_text_script_decoder(void) {
    struct Toolkit tk;
    struct TextScriptState st;
    u8 glyph = 0;
    /* Mugshot(5), 'A'(0x0A), Newline, WaitKey, SetFlag(0x0123), Ext(0x0C, 0x0D), End */
    const u8 script[] = {
        0xEB, 0x05,
        0x0A,
        0xE7,
        0xE8,
        0xF2, 0x02, 0x23, 0x01,
        0xFC, 0x0C, 0x0D,
        0xE6
    };
    const u8 branchScript[] = {
        0xF2, 0x00, 0x23, 0x01, 0x42,
        0xE6
    };

    memset(&tk, 0, sizeof(tk));
    memset(gTestSaveBlock, 0, sizeof(gTestSaveBlock));
    RebuildSavePointers(&tk, gTestSaveBlock, 0x040);

    TextScriptInit(&st, script, sizeof(script));
    assert(TextScriptInstrLen(script, sizeof(script), 0) == 2);
    assert(TextScriptStep(&st, &tk, &glyph) == 1 && st.mugshotId == 5);
    assert(TextScriptStep(&st, &tk, &glyph) == 0 && glyph == 0x0A);
    assert(TextScriptStep(&st, &tk, &glyph) == 1 && st.lineCount == 1);
    assert(TextScriptStep(&st, &tk, &glyph) == 2); /* WaitKey */
    assert(TextScriptStep(&st, &tk, &glyph) == 1 && EventFlagTest(&tk, 0x0123) == 1);
    assert(TextScriptStep(&st, &tk, &glyph) == 1 && st.lastExtArg == 0x0C0Du);
    assert(TextScriptStep(&st, &tk, &glyph) == 3); /* End */
    assert(TextScriptStep(&st, &tk, &glyph) == 4); /* EOF error */

    /* Flag-set branch jumps to 0x42 */
    TextScriptInit(&st, branchScript, sizeof(branchScript));
    assert(TextScriptStep(&st, &tk, &glyph) == 3 && st.lastExtArg == 0x42u);
}

static void test_lz77_and_battle_loop(void) {
    /*
     * GBA LZ77 stream encoding "ABABABAB" (8 bytes):
     *   header: 0x10, 0x08, 0x00, 0x00
     *   flags:  0x20 (bit 0=0 literal 'A', bit 1=0 literal 'B',
     *                 bit 2=1 back-ref len=6 (nibble=3), disp=2 (raw=1))
     */
    const u8 lzStream[] = { 0x10, 0x08, 0x00, 0x00, 0x20, 'A', 'B', 0x30, 0x01 };
    u8 out[16];
    struct BattleActorState navi;

    assert(Lz77GetUncompressedSize(lzStream, sizeof(lzStream)) == 8u);
    assert(Lz77Decompress(lzStream, sizeof(lzStream), out, sizeof(out)) == 8u);
    assert(memcmp(out, "ABABABAB", 8) == 0);
    assert(Lz77Decompress(lzStream, sizeof(lzStream), out, 4) == 0u); /* dst too small */

    /* BattleActorState: Aura, Barrier, Invis, Wind, Flinch, Heal, Deletion */
    memset(&navi, 0, sizeof(navi));
    navi.hp = 500;
    navi.maxHp = 500;
    navi.barrierKind = 2; /* Aura 100 */
    navi.barrierHp = 100;

    assert(BattleActorApplyHit(&navi, 80, 0) == 0 && navi.barrierKind == 2);  /* Aura blocks < 100 */
    assert(BattleActorApplyHit(&navi, 100, 0) == 0 && navi.barrierKind == 0); /* Aura breaks at 100 */

    navi.barrierKind = 1; /* Barrier 50 */
    navi.barrierHp = 50;
    assert(BattleActorApplyHit(&navi, 40, (1u << 1)) == 40 && navi.hp == 460 && navi.barrierKind == 0); /* Wind strips & hits */

    assert(BattleActorApplyHit(&navi, 60, (1u << 4)) == 60 && navi.hp == 400 && navi.invFrames == 120u);
    assert(BattleActorApplyHit(&navi, 60, 0) == 0); /* flashing i-frames */
    BattleActorTickTimers(&navi);
    assert(navi.invFrames == 119u && navi.hitstunFrames == 15u);

    assert(BattleActorHeal(&navi, 150) == 100 && navi.hp == 500);
    navi.invFrames = 0;
    assert(BattleActorApplyHit(&navi, 999, 0) == 500 && navi.hp == 0 && navi.deleted == 1);
    assert(BattleActorHeal(&navi, 100) == 0);
}

static void test_chips_and_map(void) {
    u16 maxHp = 100, curHp = 100;
    struct GameState gs;
    struct MapWarpTarget warp = { 0x90, 0x02, 10, 20, 0, 1 };
    u16 steps = 0;

    /* Buster stats & DarkChip penalty */
    assert(BusterClampStat(0) == 1 && BusterClampStat(9) == 5);
    assert(BusterChargeDamage(3) == 30u);
    assert(BusterChargeFrames(1) == 90u && BusterChargeFrames(5) == 30u);
    assert(DarkChipApplyHpPenalty(&maxHp, &curHp) == 1 && maxHp == 99u && curHp == 99u);
    maxHp = 1;
    assert(DarkChipApplyHpPenalty(&maxHp, &curHp) == 0 && maxHp == 1u);

    /* DoubleSoul sacrifice eligibility */
    assert(ChipCanSacrificeForSoul(1, 0, 1) == 1u); /* Fire Standard for FireSoul */
    assert(ChipCanSacrificeForSoul(1, 1, 1) == 0u); /* Mega chip rejected */
    assert(ChipCanSacrificeForSoul(2, 0, 1) == 0u); /* Wrong element */

    /* Map key, cyberworld check, warp, encounter counter & SneakRun */
    assert(MapPackKey(0x90, 0x02) == 0x9002u);
    assert(MapIsCyberworld(0x01) == 0u && MapIsCyberworld(0x90) == 1u);
    memset(&gs, 0, sizeof(gs));
    MapApplyWarp(&gs, &warp);
    assert(gs.mapGroup == 0x90 && gs.mapNumber == 0x02);

    assert(MapStepEncounter(&steps, 40, 100, 0, 500, 200) == 0u && steps == 40u);
    assert(MapStepEncounter(&steps, 70, 100, 1, 500, 200) == 0u && steps == 0u); /* SneakRun suppresses */
    assert(MapStepEncounter(&steps, 100, 100, 1, 200, 500) == 1u); /* stronger enemy triggers */
}

static void test_oam_dma_and_folder(void) {
    struct OamAttr oam[4];
    struct DmaQueue dq;
    struct FolderChipMeta folder[30];
    u8 deck[30];
    u8 seen[30];
    u32 seed = 0x12345678u;
    u32 i;

    /* OAM & DMA queue */
    OamClearBuffer(oam, 4);
    assert(oam[0].attr0 == 0x0200u && oam[3].attr0 == 0x0200u);
    OamSetSprite(&oam[0], 120, 80, 1, 2, 0x40, 3, 1, 1, 0);
    assert((oam[0].attr0 & 0xFFu) == 80u && (oam[0].attr0 >> 14) == 1u);
    assert((oam[0].attr1 & 0x1FFu) == 120u && (oam[0].attr1 & (1u << 12)) != 0u);
    assert((oam[0].attr2 & 0x3FFu) == 0x40u && (oam[0].attr2 >> 12) == 3u);

    DmaQueueReset(&dq);
    assert(DmaQueuePush(&dq, oam, oam, 0x84000010u) == 1u && dq.count == 1u);

    /* Folder validation */
    for (i = 0; i < 30; i++) {
        folder[i].chipId = (u16)(1 + (i / 4)); /* max 4 copies each */
        folder[i].code = 0;
        folder[i].chipClass = 0;
    }
    folder[28].chipId = 200; folder[28].chipClass = 1; /* 1 Mega */
    folder[29].chipId = 250; folder[29].chipClass = 2; /* 1 Giga */
    assert(FolderValidate(folder, 30, 5, 1) == 0u);

    folder[27].chipId = 251; folder[27].chipClass = 2; /* 2nd Giga -> rejected */
    assert(FolderValidate(folder, 30, 5, 1) == 4u);
    folder[27].chipClass = 3; /* DarkChip -> banned */
    assert(FolderValidate(folder, 30, 5, 1) == 5u);

    assert(FolderCanSetRegular(12, 16) == 1u);
    assert(FolderCanSetRegular(20, 16) == 0u);

    /* Deck shuffle preserves Regular Chip at slot 0 & is a valid permutation */
    FolderShuffleDeck(deck, 17, &seed);
    assert(deck[0] == 17u);
    memset(seen, 0, sizeof(seen));
    for (i = 0; i < 30; i++) {
        assert(deck[i] < 30u);
        seen[deck[i]]++;
    }
    for (i = 0; i < 30; i++) {
        assert(seen[i] == 1u);
    }
}

static void test_library_and_status(void) {
    u8 stdBits[20];
    struct BattleStatusState st;

    /* Library bitfields & Violet Eclipse 12-Soul star */
    memset(stdBits, 0, sizeof(stdBits));
    assert(LibraryBitSet(stdBits, 0, 150) == 1u);
    assert(LibraryBitSet(stdBits, 0, 150) == 0u); /* duplicate */
    assert(LibraryBitSet(stdBits, 149, 150) == 1u);
    assert(LibraryBitSet(stdBits, 150, 150) == 0u); /* out of bounds */
    assert(LibraryBitTest(stdBits, 149, 150) == 1u);
    assert(LibraryCountRecorded(stdBits, 150) == 2u);

    assert(LibraryHasSoulStar(0x003Fu, 6) == 1u);  /* 6 Souls (vanilla) */
    assert(LibraryHasSoulStar(0x0FFEu, 12) == 0u); /* 11 Souls */
    assert(LibraryHasSoulStar(0x0FFFu, 12) == 1u); /* 12 Souls (Violet Eclipse) */
    assert(LibraryHasSoulStar(0x1FFEu, 12) == 0u); /* Duo Soul bit 12 doesn't replace base Soul */

    /* Status effects, StatusGuard & Freeze+Break / Bubble+Elec 2x shatter */
    memset(&st, 0, sizeof(st));
    st.statusGuard = 1;
    assert(StatusInflict(&st, 1, 60) == 0u); /* blocked by StatusGuard */
    st.statusGuard = 0;

    assert(StatusInflict(&st, 2, 2) == 1u); /* Freeze for 2 frames */
    assert(StatusIsImmobilized(&st) == 1u);
    assert(StatusApplyHitBonus(&st, 100, 1, 0) == 200 && st.activeStatus == 0u); /* Break shatters */

    assert(StatusInflict(&st, 3, 2) == 1u); /* Bubble for 2 frames */
    assert(StatusApplyHitBonus(&st, 80, 0, 3) == 160 && st.activeStatus == 0u); /* Elec pops */

    assert(StatusInflict(&st, 4, 2) == 1u); /* Confuse (not immobilized) */
    assert(StatusIsImmobilized(&st) == 0u);
    StatusTick(&st);
    assert(st.activeStatus == 4u && st.durationFrames == 1u);
    StatusTick(&st);
    assert(st.activeStatus == 0u);
}

static void test_subchips_and_battle_turn(void) {
    struct SubChipState sc;
    u16 hp = 120;
    struct BattleTurnState bt;

    /* SubChips */
    memset(&sc, 0, sizeof(sc));
    sc.maxPerSlot = 4;
    assert(SubChipAdd(&sc, 0, 6) == 4u && sc.qty[0] == 4u); /* MiniEnrg clamped to 4 */
    assert(SubChipUseRecovery(&sc, 0, &hp, 200) == 1u && hp == 170u && sc.qty[0] == 3u);
    assert(SubChipAdd(&sc, 1, 1) == 1u); /* FullEnrg */
    assert(SubChipUseRecovery(&sc, 1, &hp, 200) == 1u && hp == 200u && sc.qty[1] == 0u);
    assert(SubChipUseRecovery(&sc, 0, &hp, 200) == 0u); /* already at max HP */
    assert(SubChipAdd(&sc, 2, 1) == 1u); /* SneakRun */
    assert(SubChipActivateField(&sc, 2) == 1u && sc.sneakRunActive == 1u && sc.qty[2] == 0u);

    /* Battle Turn Coordinator & DoubleSoul 3-turn expiration */
    BattleTurnInit(&bt, 2, 0x2000u);
    assert(bt.phase == 0u);
    BattleTurnEnterCustom(&bt);
    assert(bt.phase == 1u && bt.turnNumber == 1u);
    BattleTurnStartCombat(&bt, 13); /* Duo Soul (3 turns) */
    assert(bt.phase == 2u && bt.activeSoul == 13u && bt.soulTurnsLeft == 3u);
    assert(BattleTurnStepCombat(&bt) == 0u && bt.totalCombatFrames == 1u);
    assert(BattleTurnStepCombat(&bt) == 1u && bt.customGauge == 0x4000u);

    /* Turn 2 -> 3 -> 4 reverts Duo Soul */
    BattleTurnEnterCustom(&bt); assert(bt.soulTurnsLeft == 2u && bt.activeSoul == 13u);
    BattleTurnStartCombat(&bt, 0);
    BattleTurnEnterCustom(&bt); assert(bt.soulTurnsLeft == 1u && bt.activeSoul == 13u);
    BattleTurnStartCombat(&bt, 0);
    BattleTurnEnterCustom(&bt); assert(bt.soulTurnsLeft == 0u && bt.activeSoul == 0u);

    /* Victory transition when enemiesAlive hits 0 */
    BattleTurnStartCombat(&bt, 0);
    bt.enemiesAlive = 0;
    assert(BattleTurnStepCombat(&bt) == 0u && bt.phase == 3u);
}

static void test_sound_and_trader(void) {
    struct SoundMgrState sm;
    struct GameState gs;
    const struct TraderPoolEntry pool[3] = {
        { 1, 0, 50 },
        { 29, 26, 30 },
        { 200, 1, 20 }
    };
    u32 seed = 0xCAFEBABEu;
    const struct TraderPoolEntry *pick;

    /* Sound manager: play, dedup, fanfare save/resume, fade */
    memset(&gs, 0, sizeof(gs));
    SoundMgrInit(&sm);
    assert(SoundMgrPlayBgm(&sm, &gs, 0x05) == 1u && gs.currentBgm == 0x05);
    assert(SoundMgrPlayBgm(&sm, &gs, 0x05) == 0u); /* already playing */
    SoundMgrPlayFanfare(&sm, 0x20);
    assert(sm.activeBgm == 0x20 && sm.fanfareActive == 1u);
    assert(SoundMgrResumeBgm(&sm, &gs) == 0x05 && gs.currentBgm == 0x05);
    sm.fadeFrames = 2;
    assert(SoundMgrTickFade(&sm) == 0u);
    assert(SoundMgrTickFade(&sm) == 1u && sm.activeBgm == 0xFFu);

    /* Chip Trader */
    assert(TraderRequiredCost(0) == 3u && TraderRequiredCost(1) == 10u && TraderRequiredCost(2) == 10u);
    assert(TraderCanSpin(0, 2) == 0u && TraderCanSpin(0, 3) == 1u);
    assert(TraderCanSpin(2, 10) == 1u);
    pick = TraderRoll(pool, 3, &seed);
    assert(pick != 0 && (pick->chipId == 1 || pick->chipId == 29 || pick->chipId == 200));
}

static void test_mail_stats_and_projectiles(void) {
    struct MailState ms;
    struct NaviBuildBonuses b;
    struct BattleProjectile proj;

    /* PET Mail */
    memset(&ms, 0, sizeof(ms));
    assert(MailDeliver(&ms, 3) == 1u && MailDeliver(&ms, 3) == 0u);
    assert(MailDeliver(&ms, 7) == 1u && MailCountUnread(&ms) == 2u);
    assert(MailMarkRead(&ms, 3) == 1u && MailCountUnread(&ms) == 1u);
    assert(MailClaimAttachment(&ms, 3) == 1u && MailClaimAttachment(&ms, 3) == 0u);

    /* MegaMan Stat Aggregation */
    memset(&b, 0, sizeof(b));
    b.hpMemoryCount = 45;     /* +900 -> 1000 */
    b.naviCustHpBonus = 500;  /* 1500 */
    b.darkChipPenalty = 10;   /* 1490 */
    b.customPlus = 2;         /* 7 */
    b.megaFolderPlus = 2;     /* 7 */
    b.gigaFolderPlus = 1;     /* 2 */
    assert(NaviCalcMaxHp(&b) == 1490u);
    assert(NaviCalcCustomHandSize(&b) == 7u);
    assert(NaviCalcMegaLimit(&b) == 7u);
    assert(NaviCalcGigaLimit(&b) == 2u);

    /* Battle Projectiles */
    ProjectileSpawn(&proj, 0, 2, 2, 1, 60, 2, 0);
    assert(ProjectileStep(&proj) == 0u && proj.x == 2); /* timer 2->1 */
    assert(ProjectileStep(&proj) == 1u && proj.x == 3); /* moves to x=3 */
    assert(ProjectileCheckHit(&proj, 0, 3, 2) == 0u);   /* friendly fire ignored */
    assert(ProjectileCheckHit(&proj, 1, 3, 2) == 60u && proj.active == 0u);

    /* Piercing wave exits right edge (x=6 -> x=7 deactivates) */
    ProjectileSpawn(&proj, 0, 5, 1, 1, 80, 1, 1);
    assert(ProjectileStep(&proj) == 1u && proj.x == 6);
    assert(ProjectileCheckHit(&proj, 1, 6, 1) == 80u && proj.active == 1u);
    assert(ProjectileStep(&proj) == 0u && proj.active == 0u);
}

static void test_camera_rewards_and_virus_ai(void) {
    struct CameraState cam;
    struct SpPlusReward rew;
    struct VirusAiState met;
    u32 seed = 0x13572468u;
    s8 rx = 0, ry = 0;

    /* Camera clamping & screen shake */
    memset(&cam, 0, sizeof(cam));
    cam.mapWidth = 480;
    cam.mapHeight = 320;
    CameraCenterOn(&cam, 50, 40);
    assert(cam.x == 0 && cam.y == 0);
    CameraCenterOn(&cam, 450, 300);
    assert(cam.x == 240 && cam.y == 160);
    CameraStartShake(&cam, 4, 2);
    assert(CameraTickShakeOffset(&cam) == -4);
    assert(CameraTickShakeOffset(&cam) == 4);
    assert(CameraTickShakeOffset(&cam) == 0);

    /* Battle rewards & Violet Eclipse 1.5x Zenny / SP+ roll */
    assert(BattleRewardTierFromBusting(3) == 0u);
    assert(BattleRewardTierFromBusting(6) == 1u);
    assert(BattleRewardTierFromBusting(8) == 2u);
    assert(BattleRewardTierFromBusting(10) == 3u);
    assert(BattleRewardTierFromBusting(11) == 4u);
    assert(BattleScaleZenny(1000u, 0) == 1000u);
    assert(BattleScaleZenny(1000u, 1) == 1500u);
    rew = BattleRollSpPlusReward(&seed);
    assert((rew.zenny == 15000u && rew.bugFrags == 0u)
        || (rew.zenny == 0u && rew.bugFrags == 50u));

    /* Virus AI row tracking, Mettaur guard cycle & enemy-side hop */
    memset(&met, 0, sizeof(met));
    met.x = 5; met.y = 1; met.attackCooldown = 1;
    assert(VirusIsAlignedRow(&met, 3) == 0u);
    assert(VirusTrackRow(&met, 3) == 1u && met.y == 2);
    assert(VirusTrackRow(&met, 3) == 1u && met.y == 3);
    assert(VirusIsAlignedRow(&met, 3) == 1u);
    assert(VirusTickMettaurCycle(&met, 60) == 0u && met.guarding == 1u);
    assert(VirusTickMettaurCycle(&met, 60) == 1u && met.guarding == 0u && met.attackCooldown == 60u);
    VirusPickRandomEnemyPanel(&seed, &rx, &ry);
    assert(rx >= 4 && rx <= 6 && ry >= 1 && ry <= 3);
}

static void test_boss_patterns_and_fade(void) {
    struct BossPatternState boss;
    u16 palSrc[2];
    u16 palDst[2];

    /* Boss phase-2 enrage, Bass Aura regen, counter-hit window */
    memset(&boss, 0, sizeof(boss));
    boss.hp = 1200; boss.maxHp = 2000;
    boss.auraRegenTimer = 2; boss.auraRegenPeriod = 180;
    boss.counterWindow = 8;
    assert(BossUpdatePhase(&boss) == 0u);
    boss.hp = 1000;
    assert(BossUpdatePhase(&boss) == 1u);
    assert(BossTickAuraRegen(&boss, 1) == 0u); /* Aura still active */
    assert(BossTickAuraRegen(&boss, 0) == 0u && boss.auraRegenTimer == 1u);
    assert(BossTickAuraRegen(&boss, 0) == 1u && boss.auraRegenTimer == 180u);
    assert(BossCheckCounterHit(&boss) == 1u && boss.counterWindow == 0u);
    assert(BossCheckCounterHit(&boss) == 0u);

    /* RGB555 palette fade */
    palSrc[0] = Rgb555Pack(31, 0, 0);
    palSrc[1] = Rgb555Pack(0, 16, 31);
    assert(Rgb555FadeColor(palSrc[0], 0, 0) == palSrc[0]);
    assert(Rgb555FadeColor(palSrc[0], 16, 0) == 0u);
    assert(Rgb555FadeColor(palSrc[0], 16, 1) == 0x7FFFu);
    Rgb555FadePalette(palSrc, palDst, 2, 8, 0);
    assert(palDst[0] == Rgb555Pack(15, 0, 0) && palDst[1] == Rgb555Pack(0, 8, 15));
}

static void test_fixed_math(void) {
    s8 dx = 0, dy = 0;

    assert(Fx16Mul(1 << 16, 3 << 16) == (3 << 16));
    assert(Fx16Mul(3 << 15, 2 << 16) == (3 << 16)); /* 1.5 * 2.0 = 3.0 */
    assert(Fx16Lerp(10 << 16, 20 << 16, 1 << 15) == (15 << 16));
    assert(MathAbsS32(-42) == 42 && MathAbsS32(42) == 42);
    assert(MathManhattan(1, 1, 6, 3) == 7);
    MathFacingToDelta(1, &dx, &dy); /* NE */
    assert(dx == 1 && dy == -1);
    MathFacingToDelta(5, &dx, &dy); /* SW */
    assert(dx == -1 && dy == 1);
}

static void test_chip_effects_souls_and_npc(void) {
    struct BattlePanel grid[18];

    /* AreaGrab, Geddon1, Sanctuary */
    BattleGridInitDefault(grid);
    assert(ChipApplyAreaGrab(grid, 0) == 3u); /* steals col 4 */
    assert(grid[BattleGridIndex(4, 2)].owner == 0u);
    assert(ChipApplyAreaGrab(grid, 0) == 3u); /* steals col 5 */
    assert(ChipApplyAreaGrab(grid, 0) == 0u); /* col 6 preserved for enemy */
    assert(ChipApplySanctuary(grid, 0) == 15u);
    assert(grid[BattleGridIndex(1, 1)].state == 7u);
    ChipApplyGeddon1(grid);
    assert(grid[BattleGridIndex(1, 1)].state == 1u); /* cracked */

    /* DoubleSoul & Violet Eclipse Duo Soul passives */
    assert((SoulGetPassiveFlags(13) & ((1u << 0) | (1u << 1) | (1u << 3)))
        == ((1u << 0) | (1u << 1) | (1u << 3))); /* Duo: Air+Float+Reflect */
    assert(SoulGetNullChipBonus(SOUL_GUTS) == 30u);
    assert(SoulGetNullChipBonus(SOUL_NUMBER) == 10u);

    /* Overworld AABB & NPC talk-ray */
    assert(OverworldAabbOverlap(10, 10, 8, 8, 20, 10, 8, 8) == 1u);
    assert(OverworldAabbOverlap(10, 10, 4, 4, 30, 10, 4, 4) == 0u);
    assert(OverworldCanTalkToNpc(100, 100, 2, 114, 100, 12, 8) == 1u); /* facing East toward NPC */
    assert(OverworldCanTalkToNpc(100, 100, 6, 114, 100, 12, 8) == 0u); /* facing West away from NPC */
}

static void test_chip_combo_and_net_security(void) {
    struct Toolkit tk;

    /* Chip combo damage pipeline: (100 + 30) * 2 (FullSynchro) * 2 (Fire vs Wood) * 2 (Grass) = 1040 */
    assert(ChipApplyFlatModifiers(100, 30, 3) == 160u);
    assert(ChipCalcFinalDamage(100, 30, EMOTION_FULL_SYNCHRO, 1, 4, 4) == 1040u);
    assert(ChipCalcFinalDamage(100, 0, EMOTION_NORMAL, 0, 0, 7) == 50u); /* Holy halves */

    /* Black Earth gate, security cube & Violet Eclipse Frequency Tuner */
    memset(&tk, 0, sizeof(tk));
    memset(gTestSaveBlock, 0, sizeof(gTestSaveBlock));
    RebuildSavePointers(&tk, gTestSaveBlock, 0x040);

    assert(NetCanOpenBlackEarthGate(&tk, 0x001Fu, 6, 0) == 0u); /* only 5 Souls */
    assert(NetCanOpenBlackEarthGate(&tk, 0x003Fu, 6, 0) == 1u); /* 6 Souls OK */
    assert(NetCanUnlockSecurityCube(&tk, 0x0200, 12) == 0u);
    AddItemClamped(&tk, 12, 1, 1);
    assert(NetCanUnlockSecurityCube(&tk, 0x0200, 12) == 1u);

    tk.progress->playthrough = 0;
    assert(NetResolveTunerTier(&tk, 0) == 0u); /* Auto -> 1st run */
    assert(NetResolveTunerTier(&tk, 3) == 2u); /* Forced SuperHard -> tier 2 */
}

static void test_link_battle_and_pet_upgrades(void) {
    u8 p1w = 0, p2w = 0;
    u8 regMem = 48;
    u8 subCap = 7;

    /* NetBattle tiebreak & best-of-3 */
    assert(NetBattleResolveTiebreak(300, 1000, 400, 1000) == 2u);
    assert(NetBattleResolveTiebreak(500, 500, 800, 1000) == 1u);
    assert(NetBattleResolveTiebreak(500, 1000, 250, 500) == 0u);
    assert(NetBattleIsTurnLimitReached(14) == 0u && NetBattleIsTurnLimitReached(15) == 1u);
    assert(NetBattleRecordRoundWin(&p1w, &p2w, 1, 2) == 0u);
    assert(NetBattleRecordRoundWin(&p1w, &p2w, 1, 2) == 1u);

    /* PET RegUP, SubMem & SpinParts */
    assert(PetApplyRegUp(&regMem, 3) == 50u && regMem == 50u);
    assert(PetApplySubMem(&subCap) == 1u && subCap == 8u);
    assert(PetApplySubMem(&subCap) == 0u);
    assert(PetCanRotateColor(0x05u, 0) == 1u);
    assert(PetCanRotateColor(0x05u, 1) == 0u);
    assert(PetCanRotateColor(0x05u, 2) == 1u);
}

static void test_friendly_matches_and_navicust_bugs(void) {
    struct Toolkit tk;
    u8 pids[25];
    u8 cols[25];
    struct NaviCustPartDesc prog = { 1, 1, 0 };  /* textured program */
    struct NaviCustPartDesc solid = { 2, 2, 1 }; /* solid stat part */

    memset(&tk, 0, sizeof(tk));
    memset(gTestSaveBlock, 0, sizeof(gTestSaveBlock));
    RebuildSavePointers(&tk, gTestSaveBlock, 0x040);

    /* Friendly matches: round-gated, retry-on-loss, win grants Soul & hides NPC */
    assert(FriendlyMatchIsAvailable(&tk, 0, 1, 0x0310) == 0u);
    assert(FriendlyMatchIsAvailable(&tk, 1, 1, 0x0310) == 1u);
    assert(FriendlyMatchResolve(&tk, 0, 0x0310, 0x0320) == 0u); /* loss -> retry */
    assert(FriendlyMatchIsAvailable(&tk, 1, 1, 0x0310) == 1u);
    assert(FriendlyMatchResolve(&tk, 1, 0x0310, 0x0320) == 1u); /* win -> grants Soul */
    assert(FriendlyMatchIsAvailable(&tk, 1, 1, 0x0310) == 0u);
    assert(EventFlagTest(&tk, 0x0320) == 1);

    /* Lobby vs Duo rematch ladders */
    assert(RematchLadderOnWin(0, 8, 0) == 1u);  /* Lobby advances on any win */
    assert(RematchLadderOnWin(0, 10, 1) == 0u); /* Duo needs S-rank (11) */
    assert(RematchLadderOnWin(0, 11, 1) == 1u);

    /* NaviCust bug detection */
    memset(pids, 0, sizeof(pids));
    memset(cols, 0, sizeof(cols));
    pids[12] = 1; cols[12] = 1; /* center (row 2) */
    assert(NaviCustEvalPartBugs(&prog, 1, pids, cols) == 0u);  /* OK on command line */
    assert(NaviCustEvalPartBugs(&prog, 0, pids, cols) == (1u << 1)); /* off cmd line bug */
    assert(NaviCustEvalPartBugs(&solid, 1, pids, cols) == (1u << 2)); /* solid on cmd line bug */

    /* Same-color adjacent parts clash */
    pids[13] = 2; cols[13] = 1;
    assert(NaviCustHasColorClash(pids, cols) == 1u);

    /* 5 distinct colors -> too many colors bug */
    cols[0] = 1; cols[1] = 2; cols[2] = 3; cols[3] = 4; cols[4] = 5;
    assert(NaviCustCountDistinctColors(cols) == 5u);
    assert((NaviCustEvalPartBugs(&prog, 1, pids, cols) & (1u << 3)) != 0u);
}

static void test_anim_bracket_and_counter(void) {
    struct SpriteAnimState anim;
    const u16 durs[3] = { 2, 1, 2 };
    struct TournamentBracketSlot br[8];
    struct BossPatternState boss;
    struct BattleStatusState bst;
    enum EmotionState emo = EMOTION_NORMAL;

    /* SpriteAnim */
    SpriteAnimInit(&anim, 3, durs[0], 0);
    assert(SpriteAnimStep(&anim, durs) == 0u && anim.frameIndex == 0u);
    assert(SpriteAnimStep(&anim, durs) == 1u && anim.frameIndex == 1u);
    assert(SpriteAnimStep(&anim, durs) == 1u && anim.frameIndex == 2u);
    assert(SpriteAnimStep(&anim, durs) == 0u && anim.finished == 0u);
    assert(SpriteAnimStep(&anim, durs) == 0u && anim.finished == 1u);

    /* Tournament bracket */
    memset(br, 0, sizeof(br));
    br[2].entrantId = 0x1E;
    assert(BracketQfOpponentSlot(2) == 3u);
    assert(BracketGetChampion(br) == 0xFFu);
    BracketMarkRoundWin(br, 2, 0);
    BracketMarkRoundWin(br, 2, 1);
    BracketMarkRoundWin(br, 2, 2);
    assert(BracketHasWonRound(br, 2, 2) == 1u);
    assert(BracketGetChampion(br) == 0x1Eu);

    /* DarkChip offer & Counter-Hit resolution */
    assert(DarkChipShouldOffer(600, 1000, EMOTION_NORMAL, 0) == 0u);
    assert(DarkChipShouldOffer(500, 1000, EMOTION_NORMAL, 0) == 1u);
    assert(DarkChipShouldOffer(500, 1000, EMOTION_NORMAL, 1) == 0u); /* banned */
    assert(BattleCalcHpPercent(250, 1000) == 25u && BattleIsLowHp(250, 1000) == 1u);

    memset(&boss, 0, sizeof(boss));
    memset(&bst, 0, sizeof(bst));
    boss.counterWindow = 5;
    assert(BattleResolveCounterHit(&boss, &bst, &emo, 512) == 1u);
    assert(bst.activeStatus == 1u && bst.durationFrames == 90u);
    assert(emo == EMOTION_FULL_SYNCHRO && BattleIsDoubleDamageEmotion(emo) == 1u);
    assert(BattleShouldTriggerDarkSoul(100, 1) == 1u);
}

static void test_obstacle_save_slots_and_cutscene_vm(void) {
    struct BattleObstacle cube;
    u8 hrs = 0, mins = 0, secs = 0;
    struct ProgressState prog;
    struct CutsceneVmState vm;
    /* Wait 2 frames, then Halt (0x00) */
    const u8 script[] = { 0x02, 0x02, 0x00, 0x00 };

    /* RockCube obstacle damage & AirShot 200-damage push collision */
    ObstacleSpawn(&cube, 3, 2, 200, 200);
    assert(ObstacleTakeDamage(&cube, 50) == 0u && cube.hp == 150);
    assert(ObstaclePushSlide(&cube, 1, 5, 2) == 200u && cube.active == 0u);

    ObstacleSpawn(&cube, 2, 1, 100, 200);
    assert(ObstacleTakeDamage(&cube, 100) == 1u && cube.active == 0u);

    /* Save playtime formatting, integrity check & title stars */
    SaveFormatPlaytime((3661u) * 60u, &hrs, &mins, &secs);
    assert(hrs == 1u && mins == 1u && secs == 1u);
    SaveFormatPlaytime(0x0FFFFFFFu, &hrs, &mins, &secs);
    assert(hrs == 99u && mins == 59u && secs == 59u);

    memset(&prog, 0, sizeof(prog));
    memset(gTestEwramImage, 0, sizeof(gTestEwramImage));
    WriteSaveMagic(&prog);
    prog.checksum = ComputeSaveChecksum(gTestEwramImage, &prog, 0x16u);
    assert(SaveValidateIntegrity(gTestEwramImage, &prog, 0x16u) == 1u);
    prog.checksum ^= 1u;
    assert(SaveValidateIntegrity(gTestEwramImage, &prog, 0x16u) == 0u);
    assert(SaveCountTitleStars(0x3Fu) == 6u);

    /* Cutscene VM */
    CutsceneVmInit(&vm, script, sizeof(script));
    assert(CutsceneVmStep(&vm) == 0u && CutsceneVmGetWaitFrames(&vm) == 2u);
    assert(CutsceneVmStep(&vm) == 0u && CutsceneVmGetWaitFrames(&vm) == 1u);
    assert(CutsceneVmStep(&vm) == 0u && CutsceneVmGetWaitFrames(&vm) == 0u);
    assert(CutsceneVmStep(&vm) == 1u && CutsceneVmIsHalted(&vm) == 1u);
    CutsceneVmReset(&vm);
    assert(CutsceneVmIsHalted(&vm) == 0u);
    CutsceneVmHalt(&vm);
    assert(CutsceneVmIsHalted(&vm) == 1u);
}

static void test_chip_attacks_and_duo_bass(void) {
    const s8 tx[3] = { 6, 4, 5 };
    const s8 ty[3] = { 2, 2, 1 };
    const u8 alive[3] = { 1, 1, 1 };
    struct BattlePanel grid[18];

    /* Concrete chip hitboxes: Cannon, WideSword, LongSword, MiniBomb */
    assert(ChipCannonFindTarget(2, 2, tx, ty, alive, 3) == 1); /* hits closest x=4 before x=6 */
    assert(ChipCannonFindTarget(2, 3, tx, ty, alive, 3) == -1);
    assert(ChipWideSwordHits(3, 2, 4, 1) == 1u && ChipWideSwordHits(3, 2, 4, 3) == 1u);
    assert(ChipWideSwordHits(3, 2, 5, 2) == 0u);
    assert(ChipLongSwordHits(3, 2, 4, 2) == 1u && ChipLongSwordHits(3, 2, 5, 2) == 1u);
    assert(ChipLongSwordHits(3, 2, 4, 1) == 0u);
    assert(ChipLobBombHits(2, 2, 3, 5, 2) == 1u);
    assert(ChipLobBombHits(4, 2, 3, 7, 2) == 0u); /* out of bounds */

    /* Duo & Bass attack patterns */
    BattleGridInitDefault(grid);
    assert(BossDuoMeteorImpact(grid, 2, 2, 2, 2) == 1u);
    assert(grid[BattleGridIndex(2, 2)].state == 1u); /* panel cracked */
    assert(BossDuoGigaLaserHits(2, 3, 2) == 1u && BossDuoGigaLaserHits(2, 3, 1) == 0u);
    assert(BossBassDarkArmBladeHits(4, 2, 1) == 1u && BossBassDarkArmBladeHits(4, 1, 1) == 0u);
    assert(BossBassAuraBreaks(180, 200, 0) == 0u);
    assert(BossBassAuraBreaks(200, 200, 0) == 1u);
    assert(BossBassAuraBreaks(10, 200, 1) == 1u); /* Wind strips Aura */
}

static void test_map_collision_and_pet_menu(void) {
    /* 3x3 overworld tile map: 0=walk, 1=wall, 2=warp */
    const u8 tiles[9] = {
        0, 1, 2,
        0, 0, 0,
        1, 0, 0
    };
    struct MapCollisionGrid map = { tiles, 3, 3 };
    s32 px = 0, py = 1;
    struct MenuCursorState mc;

    /* Map collision & step */
    assert(MapGridIsWalkable(&map, 1, 0) == 0u);
    assert(MapGridIsWarpTile(&map, 2, 0) == 1u);
    assert(MapGridTryStep(&map, &px, &py, 2) == 1u && px == 1 && py == 1); /* East */
    assert(MapGridTryStep(&map, &px, &py, 0) == 0u && px == 1 && py == 1); /* North blocked by wall */
    assert(MapGridTryStep(&map, &px, &py, 2) == 1u && px == 2 && py == 1); /* East */
    assert(MapGridTryStep(&map, &px, &py, 0) == 1u && px == 2 && py == 0); /* North -> warp tile */
    assert(MapGridIsWarpTile(&map, px, py) == 1u);

    /* PET scrolling list cursor */
    MenuCursorInit(&mc, 12, 5);
    MenuCursorMove(&mc, -1); /* wrap to bottom */
    assert(mc.cursor == 11u && mc.scrollTop == 7u && MenuCursorVisibleRow(&mc) == 4u);
    MenuCursorMove(&mc, 1); /* wrap to top */
    assert(mc.cursor == 0u && mc.scrollTop == 0u);
    MenuCursorPage(&mc, 1); /* R page down */
    assert(mc.cursor == 5u && mc.scrollTop == 1u && MenuCursorVisibleRow(&mc) == 4u);
}

static void test_soul_navi_ai_and_npc_vm(void) {
    struct BattlePanel grid[18];
    s8 px = 0, py = 0;
    struct Toolkit tk;
    struct NpcVmState npc;
    /* SetSprite(0x10), SetPos(0x38, 0x28, 0x40), SetFacing(1), SetTalk(3), SetFlag(0x0210), End */
    const u8 npcScript[] = {
        0x17, 0x10,
        0x14, 0x38, 0x00, 0x28, 0x00, 0x40, 0x00,
        0x16, 0x01,
        0x18, 0x03,
        0x06, 0x10, 0x02,
        0x00
    };

    /* Soul Navi AI helpers */
    BattleGridInitDefault(grid);
    assert(BossGutsPunchCrack(grid, 4, 2) == 2u);
    assert(grid[BattleGridIndex(3, 2)].state == 1u && grid[BattleGridIndex(2, 2)].state == 1u);
    assert(BossProtoStepTarget(2, 2, &px, &py) == 1u && px == 3 && py == 2);
    assert(BossProtoStepTarget(6, 2, &px, &py) == 0u);
    assert(BossCrossExplosionHits(2, 2, 2, 1) == 1u && BossCrossExplosionHits(2, 2, 3, 3) == 0u);
    assert(BossSearchScopeLocks(2, 3, 2, 3) == 1u);

    /* NpcRunScript VM */
    memset(&tk, 0, sizeof(tk));
    memset(gTestSaveBlock, 0, sizeof(gTestSaveBlock));
    RebuildSavePointers(&tk, gTestSaveBlock, 0x040);

    NpcVmInit(&npc, npcScript, sizeof(npcScript));
    assert(NpcVmRun(&npc, &tk, 32) == 6u);
    assert(npc.halted == 1u && npc.spriteId == 0x10u);
    assert(npc.x == 0x38 && npc.y == 0x28 && npc.z == 0x40);
    assert(npc.facing == 1u && npc.talkIdx == 3u);
    assert(EventFlagTest(&tk, 0x0210) == 1);
}

static void test_map_vm_pa_catalog_and_battle_sim(void) {
    struct Toolkit tk;
    struct MapScriptVmState mvm;
    /* SetFlag(0x0155), ClearFlag(0x0156), End */
    const u8 mscript[] = { 0x1C, 0xFF, 0x55, 0x01, 0x1D, 0xFF, 0x56, 0x01, 0x00 };
    const struct CustomChipSlot ls[3] = { { 35, 18, 1 }, { 36, 18, 1 }, { 37, 18, 1 } };
    u32 paStart = 99;
    s8 ox = 5, oy = 1;
    u8 chips = 3;
    u32 seed = 0x55AA1234u;
    struct BattleSimState sim;

    /* MapScript VM */
    memset(&tk, 0, sizeof(tk));
    memset(gTestSaveBlock, 0, sizeof(gTestSaveBlock));
    RebuildSavePointers(&tk, gTestSaveBlock, 0x040);
    EventFlagSet(&tk, 0x0156);
    MapScriptVmInit(&mvm, mscript, sizeof(mscript));
    assert(MapScriptVmRun(&mvm, &tk, 16) == 3u && mvm.flagsTouched == 2u);
    assert(EventFlagTest(&tk, 0x0155) == 1 && EventFlagTest(&tk, 0x0156) == 0);

    /* Built-in P.A. Catalog (LifeSword) */
    assert(PaCatalogMatch(ls, 3, &paStart) == 501u && paStart == 0u);

    /* Extended Soul Navi AI */
    assert(BossWindApplyGust(3, 1) == 3 && BossWindApplyGust(2, -1) == 1);
    BossThunderOrbStep(&ox, &oy, 2, 2);
    assert(ox == 4 && oy == 1);
    assert(BossRollDestroyChip(&chips) == 1u && chips == 2u);
    assert(BossNumberRollDiceDamage(&seed, 30) >= 30u);
    assert(BossAquaHoseHits(3, 2, 2, 2) == 1u && BossAquaHoseHits(3, 2, 1, 2) == 0u);

    /* End-to-end 1v1 headless battle simulation */
    BattleSimInit(&sim, 500, 300, 0x2000u);
    BattleTurnEnterCustom(&sim.turn);
    BattleTurnStartCombat(&sim.turn, 0);
    assert(BattleSimTick(&sim) == 0u);
    assert(BattleSimPlayerAttack(&sim, 300, 0) == 300 && sim.enemy.deleted == 1u);
    assert(BattleSimTick(&sim) == 0u && sim.turn.phase == 3u); /* VICTORY */
}

static void test_chip_attacks2(void) {
    struct BattlePanel grid[18];
    s8 wx = 1, bx = 1, by = 3;
    s16 barrier = 100;
    u16 invis = 2;

    /* AreaGrab steals col 4, then col 5, preserves col 6 unless allowLastColumn=1 */
    BattleGridInitDefault(grid);
    assert(ChipAreaGrabStealColumn(grid, 0) == 3u);
    assert(ChipAreaGrabStealColumn(grid, 0) == 3u);
    assert(ChipAreaGrabStealColumn(grid, 0) == 0u);
    assert(ChipAreaGrabStealColumn(grid, 1) == 3u);

    /* ShockWave stops on broken panel */
    BattleGridInitDefault(grid);
    grid[BattleGridIndex(3, 2)].state = 2u;
    assert(ChipShockWaveStep(grid, &wx, 2, 1) == 1u && wx == 2);
    assert(ChipShockWaveStep(grid, &wx, 2, 1) == 0u && wx == 2);

    /* Boomerang perimeter sweep: (1,3)->(6,3)->(6,1)->(1,1) = 12 steps then 0 */
    {
        u32 steps = 0u;
        while (ChipBoomerangPerimeterStep(&bx, &by)) {
            steps++;
        }
        assert(steps == 12u && bx == 1 && by == 1);
    }

    /* Barrier absorb + overflow + wind shatter */
    assert(ChipBarrierAbsorbHit(&barrier, 40, 0) == 0 && barrier == 60);
    assert(ChipBarrierAbsorbHit(&barrier, 80, 0) == 20 && barrier == 0);
    barrier = 200;
    assert(ChipBarrierAbsorbHit(&barrier, 10, 1) == 0 && barrier == 0); /* Wind shatters */

    /* Invisible timer */
    assert(ChipInvisTick(&invis) == 1u && invis == 1u);
    assert(ChipInvisTick(&invis) == 0u && invis == 0u);
}

static void test_panel_hazards(void) {
    struct BattlePanel grid[18];
    s8 px = 1, py = 2;
    s16 hp = 120;
    u16 timer = 0;
    u32 i;

    BattleGridInitDefault(grid);

    /* Cracked -> Broken on step-off */
    grid[BattleGridIndex(1, 1)].state = 1u;
    assert(PanelStepOffCrack(grid, 1, 1) == 1u);
    assert(grid[BattleGridIndex(1, 1)].state == 2u);
    assert(PanelStepOffCrack(grid, 1, 1) == 0u);

    /* Ice slide across (1,2) -> (2,2) -> (3,2) stopping at Normal (3,2) */
    grid[BattleGridIndex(1, 2)].state = 3u;
    grid[BattleGridIndex(2, 2)].state = 3u;
    assert(PanelIceSlideStep(grid, &px, &py, 1, 0, 0, 0) == 2u);
    assert(px == 3 && py == 2);
    /* FloatShoes prevents sliding */
    px = 1;
    assert(PanelIceSlideStep(grid, &px, &py, 1, 0, 0, 1) == 0u && px == 1);

    /* Lava deals 50 unless Fire (1) or FloatShoes */
    grid[BattleGridIndex(2, 3)].state = 5u;
    assert(PanelApplyLavaDamage(grid, 2, 3, &hp, 0, 0) == 50 && hp == 70);
    assert(PanelApplyLavaDamage(grid, 2, 3, &hp, 1, 0) == 0 && hp == 70);
    assert(PanelApplyLavaDamage(grid, 2, 3, &hp, 0, 1) == 0 && hp == 70);

    /* Poison drains 1 HP every 10 frames */
    grid[BattleGridIndex(3, 3)].state = 6u;
    for (i = 0; i < 9; i++) {
        assert(PanelTickPoisonDamage(grid, 3, 3, &hp, &timer, 0) == 0u);
    }
    assert(PanelTickPoisonDamage(grid, 3, 3, &hp, &timer, 0) == 1u && hp == 69);

    /* Grass heals Wood-element (4) 1 HP every 10 frames */
    grid[BattleGridIndex(1, 3)].state = 4u;
    timer = 0;
    for (i = 0; i < 9; i++) {
        assert(PanelTickGrassHeal(grid, 1, 3, &hp, 100, &timer, 4) == 0u);
    }
    assert(PanelTickGrassHeal(grid, 1, 3, &hp, 100, &timer, 4) == 1u && hp == 70);
}

static void obj_bump_counter(struct RomObjectNode *node) {
    u32 *cnt = (u32 *)node->userData;
    (*cnt)++;
}

static void screen_fx_bump(void *arg) {
    u32 *cnt = (u32 *)arg;
    (*cnt)++;
}

static void overlay_task_bump(struct RomOverlayTaskState *ov) {
    ov->param++;
}

static u32 gTestSoundSum = 0u;
static void sound_queue_accum(u32 a0, u32 a1, u32 a2) {
    gTestSoundSum += a0 + a1 + a2;
}

static void tile_anim_record(struct RomTileAnimSlot *slot,
                             const struct RomTileAnimFrame *frame,
                             void *userCtx) {
    u32 *acc = (u32 *)userCtx;
    (void)slot;
    *acc = (*acc * 10u) + frame->cmdOrData;
}

static u32 save_gate_test_flag(void *ctx, u32 flagId) {
    const u32 *setFlags = (const u32 *)ctx;
    return (flagId == setFlags[0] || flagId == setFlags[1]) ? 1u : 0u;
}

static void hblank_test_cb(void *ctx) {
    u32 *cnt = (u32 *)ctx;
    *cnt += 1u;
}

static void test_rom_traced_engine(void) {
    s32 sx = 0, sy = 0;
    struct RomCylinderQueue cq;
    u32 hitA = 0, hitB = 0;
    struct RomObjectList ol;
    struct RomObjectNode n1, n2, n3;
    u32 c1 = 0, c2 = 0, c3 = 0;
    struct BattlePanel grid[18];
    /* Layout 145 from docs/re/panel-types.md: row1=lava(8), row2=normal(2), row3=ice(7) */
    const u32 layout145[3] = { 0x00888888u, 0x00222222u, 0x00777777u };
    u16 ptimer = 0;

    /* 0x08003578 Ortho & 0x080035E0 Iso projection */
    assert(RomWorldToScreenOrtho(10 << 16, 20 << 16, 5 << 16, 0, 0, 0, 0, &sx, &sy) == 1u);
    assert(sx == 0x78 + 10 && sy == 0x50 + 20 - 5);
    assert(RomWorldToScreenOrtho(10 << 16, 0, 0, 0, 0, 0, 1, &sx, &sy) == 1u && sx == 0x78 - 10);
    assert(RomWorldToScreenOrtho(500 << 16, 0, 0, 0, 0, 0, 0, &sx, &sy) == 0u && sx == 0xA0 && sy == 0x50);

    assert(RomWorldToScreenIso(16 << 16, 8 << 16, 4 << 16, 0, 0, 0, &sx, &sy) == 1u);
    assert(sx == 0x78 + 24 && sy == 0x52 - 4 - 4);

    /* 0x08003650..0x08003728 3D cylinder collision queue */
    RomCylinderColClear(&cq);
    assert(RomCylinderColPush(&cq, 10 << 16, 10 << 16, 0, 8, 16, 0x01u, 0x02u, &hitA) == 1u);
    assert(RomCylinderColPush(&cq, 15 << 16, 10 << 16, 8 << 16, 8, 16, 0x02u, 0x01u, &hitB) == 1u);
    RomCylinderColResolveAll(&cq);
    assert(cq.count == 0u && hitA == 0x02u && hitB == 0x01u);

    /* 0x0800312C..0x080033D4 doubly-linked object list & runner */
    RomObjectListInit(&ol);
    memset(&n1, 0, sizeof(n1)); memset(&n2, 0, sizeof(n2)); memset(&n3, 0, sizeof(n3));
    n1.flags = 0x01u; n1.updateFn = obj_bump_counter; n1.userData = &c1;
    n2.flags = 0x05u; n2.updateFn = obj_bump_counter; n2.userData = &c2; /* bit 0x04 runs while paused */
    n3.flags = 0x11u; n3.updateFn = obj_bump_counter; n3.userData = &c3; /* bit 0x10 runs during hitstop */
    RomObjectListInsertTail(&ol, &n1);
    RomObjectListInsertHead(&ol, &n2);
    RomObjectListInsertTail(&ol, &n3);
    assert(RomObjectListRunAll(&ol, 0, 0) == 3u && c1 == 1u && c2 == 1u && c3 == 1u);
    assert(RomObjectListRunAll(&ol, 1, 0) == 1u && c2 == 2u); /* paused: only n2 */
    assert(RomObjectListRunAll(&ol, 0, 1) == 1u && c3 == 2u); /* hitstop: only n3 */
    RomObjectListUnlink(&n2);
    assert(n2.flags == 0u && RomObjectListRunAll(&ol, 0, 0) == 2u);

    /* 0x080091BC / 0x0800A3A8 / 0x08009740 ROM-verified panel layout & timers */
    assert(RomPanelBaseFlags(ROM_PANEL_METAL) == 0x00030010u);
    assert(RomPanelBaseFlags(ROM_PANEL_ICE) == 0x00010810u);
    assert(RomPanelBaseFlags(ROM_PANEL_LAVA) == 0x00011010u);
    RomBattleLoadFieldLayout(grid, layout145);
    assert(grid[BattleGridIndex(1, 1)].state == ROM_PANEL_LAVA && grid[BattleGridIndex(1, 1)].owner == 0u);
    assert(grid[BattleGridIndex(4, 2)].state == ROM_PANEL_NORMAL && grid[BattleGridIndex(4, 2)].owner == 1u);
    assert(grid[BattleGridIndex(6, 3)].state == ROM_PANEL_ICE && grid[BattleGridIndex(6, 3)].owner == 1u);

    grid[BattleGridIndex(2, 2)].state = ROM_PANEL_CRACKED;
    assert(RomPanelStep(&grid[BattleGridIndex(2, 2)], &ptimer, 1) == 1u);
    assert(grid[BattleGridIndex(2, 2)].state == ROM_PANEL_BROKEN && ptimer == 600u);
    ptimer = 1u;
    assert(RomPanelStep(&grid[BattleGridIndex(2, 2)], &ptimer, 0) == 1u);
    assert(grid[BattleGridIndex(2, 2)].state == ROM_PANEL_NORMAL);

    /* 0x08000A94 / 0x08000CD6 / 0x08000CFC / 0x080017DE / 0x080017F8 */
    {
        u8 bArr[5] = { 0xFF, 3, 0xFF, 7, 1 };
        u16 hArr[4] = { 0xFFFF, 0x1234, 0xFFFF, 0x5678 };
        assert(RomCountBcdDigits(0u) == 1u);
        assert(RomCountBcdDigits(0x00012345u) == 5u);
        assert(RomCountBcdDigits(0x90000000u) == 8u);
        RomCompactByteArrayFF(bArr, 5);
        assert(bArr[0] == 3 && bArr[1] == 7 && bArr[2] == 1 && bArr[3] == 0xFF && bArr[4] == 0xFF);
        RomCompactHalfwordArrayFFFF(hArr, 4);
        assert(hArr[0] == 0x1234 && hArr[1] == 0x5678 && hArr[2] == 0xFFFF && hArr[3] == 0xFFFF);
        assert(RomIsPointInSquareRadius(14, 14, 10, 10, 5) == 1u);
        assert(RomIsPointInSquareRadius(15, 10, 10, 10, 5) == 0u);
        assert(RomIsPointInCircleRadius(13, 14, 10, 10, 5) == 1u); /* 3^2 + 4^2 == 5^2 */
        assert(RomIsPointInCircleRadius(14, 14, 10, 10, 5) == 0u); /* 4^2 + 4^2 > 5^2 */
    }

    /* 0x08002514..0x0800266C & 0x080037FC..0x080038C0 */
    {
        struct RomPalFxTable pft;
        struct RomScreenFxState sfx;
        u32 sfxTicks = 0u;
        struct RomOverlayTaskState ov;
        const struct RomOverlayTaskDesc ovTbl[1] = {
            { overlay_task_bump, overlay_task_bump, 10u, 1u }
        };

        RomPalFxClearAll(&pft);
        assert(RomPalFxAnyActive(&pft) == 0u);
        RomPalFxSet(&pft, 3, 2, 0x08123456u, 4, 1u);
        RomPalFxSet(&pft, 20, 1, 0x08123456u, 2, 0u);
        assert(RomPalFxIsActive(&pft, 3) == 1u && RomPalFxAnyActive(&pft) == 1u);
        RomPalFxClearFirst18(&pft);
        assert(RomPalFxIsActive(&pft, 3) == 0u && RomPalFxIsActive(&pft, 20) == 1u);
        RomPalFxStop(&pft, 20);
        assert(RomPalFxAnyActive(&pft) == 0u);

        RomScreenFxStart(&sfx, screen_fx_bump, screen_fx_bump, &sfxTicks);
        assert(RomScreenFxIsActive(&sfx) == 1u);
        RomScreenFxUpdate(&sfx);
        assert(sfxTicks == 1u);
        RomScreenFxStop(&sfx);
        assert(sfxTicks == 2u && RomScreenFxIsActive(&sfx) == 0u);

        RomOverlayTaskStart(&ov, 0, ovTbl);
        assert(RomOverlayTaskIsActive(&ov) == 1u && ov.param == 10u);
        RomOverlayTaskUpdate(&ov, ovTbl);
        assert(ov.param == 11u);
        RomOverlayTaskPause(&ov);
        RomOverlayTaskUpdate(&ov, ovTbl);
        assert(ov.param == 11u); /* paused */
        RomOverlayTaskResume(&ov);
        RomOverlayTaskUpdate(&ov, ovTbl);
        assert(ov.param == 12u);
        RomOverlayTaskStop(&ov, ovTbl);
        assert(RomOverlayTaskIsActive(&ov) == 0u);
    }

    /* core_util_rom.c: Joypad_Poll, BCD, BCD_TIME, HMS, Sort, Shuffle, WeightedRandomIndex */
    {
        struct RomJoypadState joy;
        u8 arr[5] = { 9, 1, 5, 1, 3 };
        u16 harr[4] = { 10, 20, 30, 40 };
        const u8 weights[3] = { 1, 2, 7 };
        u32 rng = 0u;
        s32 h = 0, m = 0, s = 0, f = 0;
        u32 i;
        u32 repHits = 0u;

        memset(&joy, 0, sizeof(joy));
        /* Frame 1: A button pressed (active-low bit 0 cleared -> 0x03FE) */
        RomJoypadPoll(&joy, 0x03FEu);
        assert((joy.held & 1u) == 1u && (joy.pressed & 1u) == 1u && (joy.repeat & 1u) == 0u);
        /* Frame 2: A held -> holdCount becomes 1, initial repeat fires */
        RomJoypadPoll(&joy, 0x03FEu);
        assert((joy.pressed & 1u) == 0u && (joy.repeat & 1u) == 1u && joy.holdCount[0] == 1u);
        /* Frames 3..25: hold A -> after 16 frames, repeats every 5 frames */
        for (i = 0u; i < 25u; ++i) {
            RomJoypadPoll(&joy, 0x03FEu);
            if ((joy.repeat & 1u) != 0u) {
                repHits += 1u;
            }
        }
        assert(joy.holdCount[0] == 16u && repHits >= 2u);
        /* Release A -> holdCount resets to 0 */
        RomJoypadPoll(&joy, 0x03FFu);
        assert((joy.held & 1u) == 0u && joy.holdCount[0] == 0u);

        /* BCD & BCD_TIME & HMS */
        assert(RomBcdConvert(0) == 0u);
        assert(RomBcdConvert(12345678) == 0x12345678u);
        assert(RomBcdConvert(0x05F5E0FF) == 0x99999999u);
        assert(RomBcdTime(0) == 0u);
        /* (30 * 0x1AAAA) >> 16 == 49 -> 01:02:03.49 in ROM fixed-point */
        assert(RomBcdTime(216000 + 3600 * 2 + 60 * 3 + 30) == 0x01020349u);
        assert(RomBcdTime(0x01499700) == 0x99595999u);
        assert(RomCapIncrementGameTimeFrames(0x014988EFu) == 0x014988F0u);
        assert(RomCapIncrementGameTimeFrames(0x014988F0u) == 0x014988F0u);
        RomFramesToHms(216000 * 2 + 3600 * 15 + 60 * 42 + 7, &h, &m, &s, &f);
        assert(h == 2 && m == 15 && s == 42 && f == 7);

        /* Sort, Shuffle, Pick, WeightedRandomIndex */
        RomSortByteArrayAscending(arr, 5);
        assert(arr[0] == 1 && arr[1] == 1 && arr[2] == 3 && arr[3] == 5 && arr[4] == 9);
        SeedRNG(&rng);
        RomShuffleByteList(arr, 5, 10u, &rng);
        RomShuffleHalfwordList(harr, 4, 8u, &rng);
        assert(RomPickRandomByte(arr, 5, &rng) <= 9u);
        for (i = 0u; i < 16u; ++i) {
            assert(RomWeightedRandomIndex(weights, 3, &rng) < 3u);
        }
    }

    /* core_queues_rom.c: SoundQueue (0x08000702..0x08000754) & DmaQueue (0x08000800..0x080008F4) */
    {
        struct RomSoundQueue sq;
        struct RomDmaQueue dq;
        const u8 srcA[4] = { 0x11, 0x22, 0x33, 0x44 };
        const u8 srcB[4] = { 0xAA, 0xBB, 0xCC, 0xDD };
        u8 dstA[4] = { 0, 0, 0, 0 };
        u8 dstB[4] = { 0, 0, 0, 0 };
        struct RomDmaListItem list[3];

        gTestSoundSum = 0u;
        RomSoundQueueClear(&sq);
        assert(sq.count == 0u);
        assert(RomSoundQueueEnqueue(&sq, 10u, 20u, 30u, sound_queue_accum) == 1u);
        assert(RomSoundQueueEnqueue(&sq, 1u, 2u, 3u, sound_queue_accum) == 1u);
        assert(RomSoundQueueProcess(&sq) == 2u);
        assert(sq.count == 0u && gTestSoundSum == 66u);

        RomDmaQueueClear(&dq);
        list[0].src = srcA; list[0].dst = dstA; list[0].sizeBytes = 4u;
        list[1].src = srcB; list[1].dst = dstB; list[1].sizeBytes = 4u;
        list[2].src = NULL; list[2].dst = NULL; list[2].sizeBytes = 0u;
        assert(RomDmaQueuePushList(&dq, list, 0u) == 2u);
        assert(dq.entries[0].ctrl == 0x84000000u && dq.entries[0].mode == 0u);
        assert(RomDmaQueueProcess(&dq, NULL) == 2u);
        assert(dq.count == 0u);
        assert(memcmp(dstA, srcA, 4u) == 0 && memcmp(dstB, srcB, 4u) == 0);
    }

    /* core_tilemap_rom.c: BG tilemap wrap writers, 4bpp tile flip, 18-slot TileAnim */
    {
        static u16 bgMaps[4][1024];
        const u16 strip[3] = { 0x1001u, 0x1002u, 0x1003u };
        const u32 tileSrc[8] = {
            0x12345678u, 0x00000001u, 0x00000002u, 0x00000003u,
            0x00000004u, 0x00000005u, 0x00000006u, 0xFEDCBA98u
        };
        u32 tileDst[8];
        struct RomTileAnimTable tat;
        const struct RomTileAnimFrame frames[3] = {
            { 5u, 2u, NULL },
            { 7u, 1u, NULL },
            { 0u, 0u, NULL } /* stop */
        };
        u32 seq = 0u;

        memset(bgMaps, 0, sizeof(bgMaps));
        RomBgTilemapSetEntry(bgMaps, 1u, 3u, 2u, 0x00AAu);
        assert(bgMaps[1][(2u << 5) | 3u] == 0x00AAu);
        RomBgTilemapWriteRowWrap(bgMaps, 0u, 30u, 1u, strip, 3);
        assert(bgMaps[0][(1u << 5) | 30u] == 0x1001u
            && bgMaps[0][(1u << 5) | 31u] == 0x1002u
            && bgMaps[0][(1u << 5) | 0u]  == 0x1003u);
        RomBgTilemapWriteColWrap(bgMaps, 2u, 4u, 31u, strip, 2);
        assert(bgMaps[2][(31u << 5) | 4u] == 0x1001u
            && bgMaps[2][(0u << 5) | 4u]  == 0x1002u);

        RomCopyTile4bpp(tileSrc, tileDst, 0u);
        assert(tileDst[0] == 0x12345678u && tileDst[7] == 0xFEDCBA98u);
        RomCopyTile4bpp(tileSrc, tileDst, 1u); /* HFlip */
        assert(tileDst[0] == 0x87654321u && tileDst[7] == 0x89ABCDEFu);
        RomCopyTile4bpp(tileSrc, tileDst, 2u); /* VFlip */
        assert(tileDst[0] == 0xFEDCBA98u && tileDst[7] == 0x12345678u);
        RomCopyTile4bpp(tileSrc, tileDst, 3u); /* HVFlip */
        assert(tileDst[0] == 0x89ABCDEFu && tileDst[7] == 0x87654321u);

        RomTileAnimClearAll(&tat);
        RomTileAnimStart(&tat, 2u, 0u, frames, tile_anim_record, &seq);
        assert(RomTileAnimIsActive(&tat, 2u) == 1u && seq == 5u);
        assert(RomTileAnimUpdateAll(&tat, tile_anim_record, &seq) == 0u); /* timer 2->1 */
        assert(RomTileAnimUpdateAll(&tat, tile_anim_record, &seq) == 1u && seq == 57u); /* frame 1 */
        assert(RomTileAnimUpdateAll(&tat, tile_anim_record, &seq) == 0u); /* stop */
        assert(RomTileAnimIsActive(&tat, 2u) == 0u);
    }

    /* core_physics_rom.c: isqrt, Atan2_8Bit, PolarToCartesian, parabolic arc solvers */
    {
        const s32 origin[3] = { 0, 0, 0 };
        s32 dx = 0, dy = 0, vx = 0, vy = 0, vz = 0, g = 0, frames = 0;
        u32 dir8 = 0u;

        assert(RomIsqrtU32(0u) == 0u && RomIsqrtU32(64u) == 8u && RomIsqrtU32(65536u) == 256u);
        assert(RomAtan2_8Bit(0, 10 << 16) == 0u);          /* +X -> 0 */
        assert(RomAtan2_8Bit(10 << 16, 0) == 64u);         /* +Y -> 64 */
        assert(RomAtan2_8Bit(0, -(10 << 16)) == 128u);     /* -X -> 128 */
        assert(RomAtan2_8Bit(-(10 << 16), 0) == 192u);     /* -Y -> 192 */
        assert(RomVecToCardinalDir4(0, 0) == 0u);
        assert(RomVecToCardinalDir4(0, 10 << 16) == 1u);   /* +X -> 1 */
        assert(RomVecToCardinalDir4(10 << 16, 0) == 2u);   /* +Y -> 2 */

        RomPolarToCartesian(0u, 100, &dx, &dy);
        assert(dx == 100 && dy == 0);
        RomCardinalDirToVec(2u, 100, &dx, &dy);
        assert(dx == 0 && dy == 100);

        /* Parabolic arc solvers: 120 px along +X in 20 frames (apex 32 px, halfFrames=10) */
        RomCalcArcVelocityByApex(origin, 120 << 16, 0, 32, 10, &vx, &vy, &vz, &g, &dir8);
        assert(vx == (6 << 16) && vy == 0 && vz > 0 && g < 0 && dir8 == 1u);

        RomCalcArcVelocityByFrames(origin, 120 << 16, 0, 0, 20, -(1 << 15), &vx, &vy, &vz);
        assert(vx == (6 << 16) && vy == 0 && vz == (5 << 16));

        RomCalcParabolaVzAndFrames(origin, 120 << 16, 0, 0, 6 << 16, -(1 << 15), &vz, &frames);
        assert(frames == 20 && vz == (5 << 16));

        RomCalcParabolaVelFromVz(origin, 120 << 16, 0, 5 << 16, -(1 << 15), &frames, &vx, &vy);
        assert(frames == 20 && vx == (6 << 16) && vy == 0);
    }

    /* core_bgscroll_rom.c: RenderRegs, BlendRegs, 10 BgScroll modes */
    {
        struct RomBlendRegs bld;
        struct RomRenderRegs regs;
        struct RomBgScrollState st;
        u32 i;

        bld.bldcnt = 0x1234u; bld.bldalpha = 0x0808u; bld.bldy = 0x10u;
        RomBlendRegsClear(&bld);
        assert(bld.bldcnt == 0u && bld.bldalpha == 0u && bld.bldy == 0u);

        RomRenderRegsClear(&regs);
        RomBgScrollReset(&st);
        /* 2 steps of Bg1Right (+8/16 each -> +1 px) */
        RomBgScrollStep(&st, &regs, ROM_BGSCROLL_BG1_RIGHT);
        assert(regs.bgOfs[1][0] == 0u);
        RomBgScrollStep(&st, &regs, ROM_BGSCROLL_BG1_RIGHT);
        assert(regs.bgOfs[1][0] == 1u);

        /* 4 steps of Bg3Down (+4/16 each -> +1 px) */
        RomBgScrollReset(&st);
        for (i = 0u; i < 4u; ++i) {
            RomBgScrollStep(&st, &regs, ROM_BGSCROLL_BG3_DOWN);
        }
        assert(regs.bgOfs[3][1] == 1u);

        /* Bg1AccelLeft clamps accumulator at -0x40000 (-4 px/frame) */
        RomBgScrollReset(&st);
        regs.bgOfs[1][0] = 100u;
        for (i = 0u; i < 80u; ++i) {
            RomBgScrollStep(&st, &regs, ROM_BGSCROLL_BG1_ACCEL_LEFT);
        }
        assert(st.acc0 == -0x40000);
    }

    /* core_oam_rom.c: SpriteObj (0x080028C4..0x0800309C) & 8-slot SpriteCache (0x08002A18..0x08002ACA) */
    {
        struct RomSpriteObj sp;
        struct RomSpriteCache cache;
        const u8 dummyArchive[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };

        RomSpriteObjInit(&sp, dummyArchive);
        assert(sp.spriteData == dummyArchive + 4 && sp.lastTileOffset == -1);
        assert(sp.attr2Hi == 8u && sp.flags16 == 8u);

        RomSpriteObjSetPaletteIndex(&sp, 3u);
        assert(RomSpriteObjGetPaletteIndex(&sp) == 3u);
        RomSpriteObjSetPaletteBank(&sp, 11u);
        assert(RomSpriteObjGetPaletteBank(&sp) == 0xB0u);
        RomSpriteObjSetPriority(&sp, 1u);
        assert((sp.attr2Hi & 0xFCu) == 0xB4u);
        RomSpriteObjClearPaletteBank(&sp);
        assert(RomSpriteObjGetPaletteBank(&sp) == 0u && (sp.attr2Hi & 0x0Cu) == 0x04u);

        sp.animStatus = 0xC5u; sp.animDelay = 2u;
        assert(RomSpriteObjGetAnimFrameStatus(&sp) == 0x05u);
        sp.animDelay = 0u;
        assert(RomSpriteObjGetAnimFrameStatus(&sp) == 0xC5u);

        RomSpriteObjPauseAnim(&sp);
        assert((sp.flags & 0x05u) == 0x01u);
        RomSpriteObjResumeAnim(&sp);
        assert((sp.flags & 0x05u) == 0x00u);

        RomSpriteObjSetFlashColor(&sp, 0x7FFFu);
        assert(RomSpriteObjGetFlashColor(&sp) == 0x7FFFu);
        RomSpriteObjSetMosaic(&sp, 1u);
        assert((sp.attr0Hi & 0x10u) == 0x10u);
        RomSpriteObjSetMosaic(&sp, 0u);
        assert((sp.attr0Hi & 0x10u) == 0u);

        RomSpriteObjSetFlip(&sp, 3u);
        assert(RomSpriteObjGetFlip(&sp) == 3u && (sp.attr1Hi & 0x30u) == 0x30u);
        RomSpriteObjSetSubOamBit(&sp, 0u);
        RomSpriteObjSetSubOamBit(&sp, 3u);
        assert(sp.subOamMask == 0x90000000u);
        RomSpriteObjClearSubOamBit(&sp, 0u);
        assert(sp.subOamMask == 0x10000000u);

        RomSpriteCacheInit(&cache);
        assert(cache.count == 0u && RomSpriteCacheLookup(&cache, 0x0405u) == NULL);
        assert(RomSpriteCacheInsert(&cache, 0x0405u, dummyArchive) == 1u);
        assert(RomSpriteCacheLookup(&cache, 0x0405u) == dummyArchive);
        assert(RomSpriteCacheLookup(&cache, 0x0406u) == NULL);
    }

    /* core_battle_field_rom.c: BN4_PANEL_CRACK/BREAK, BN4_OBSTACLE_ADD/REMOVE, BN4_BARRIER_KINDS */
    {
        u8 pt = (u8)ROM_PANEL_NORMAL;
        u32 pf = RomPanelBaseFlags(ROM_PANEL_NORMAL);
        struct RomObstacleRegistry oreg;
        int obs1 = 1, obs2 = 2, obs3 = 3, obsS = 4;
        struct RomBarrierSpec bspec;

        /* Normal -> Cracked -> Broken */
        assert(RomPanelCrack(&pt, &pf, 0u) == 1u && pt == (u8)ROM_PANEL_CRACKED && (pf & 0x40u) != 0u);
        assert(RomPanelCrack(&pt, &pf, 0u) == 1u && pt == (u8)ROM_PANEL_BROKEN);

        /* Metal panel refused unless ignoreMetal=1 */
        pt = (u8)ROM_PANEL_METAL;
        pf = RomPanelBaseFlags(ROM_PANEL_METAL);
        assert(RomPanelCrack(&pt, &pf, 0u) == 0u && pt == (u8)ROM_PANEL_METAL);
        assert(RomPanelCrack(&pt, &pf, 1u) == 1u && pt == (u8)ROM_PANEL_CRACKED);

        /* BN4_PANEL_BREAK with occupant flag (0x00080000) cracks instead of breaking (returns 0) */
        pt = (u8)ROM_PANEL_NORMAL;
        pf = RomPanelBaseFlags(ROM_PANEL_NORMAL) | 0x00080000u;
        assert(RomPanelBreak(&pt, &pf) == 0u && pt == (u8)ROM_PANEL_CRACKED);
        /* BN4_PANEL_BREAK_FREE on empty normal panel breaks directly */
        pt = (u8)ROM_PANEL_NORMAL;
        pf = RomPanelBaseFlags(ROM_PANEL_NORMAL);
        assert(RomPanelBreakFree(&pt, &pf) == 1u && pt == (u8)ROM_PANEL_BROKEN);

        /* 6-slot obstacle registry: 2-slot FIFO eviction + 1 special slot per side */
        RomObstacleRegistryClear(&oreg);
        assert(RomObstacleRegistryAdd(&oreg, &obs1, 0u, 0u) == NULL);
        assert(RomObstacleRegistryAdd(&oreg, &obs2, 0u, 0u) == NULL);
        assert(RomObstacleRegistryAdd(&oreg, &obs3, 0u, 0u) == &obs1); /* evicts oldest */
        assert(oreg.slots[0] == &obs2 && oreg.slots[1] == &obs3);
        assert(RomObstacleRegistryAdd(&oreg, &obsS, 0u, 1u) == NULL);
        assert(RomObstacleRegistryRemove(&oreg, &obs2) == 1u && oreg.slots[0] == NULL);

        /* BN4_BARRIER_KINDS */
        bspec = RomBarrierGetSpec(6u); /* LifeAura */
        assert(bspec.hp == 1u && bspec.auraThreshold == 200u && bspec.durationFrames == 3000u);
        bspec = RomBarrierGetSpec(3u); /* Barrier200 */
        assert(bspec.hp == 200u && bspec.auraThreshold == 0u && bspec.durationFrames == 0xFFFFu);
    }

    /* core_form_rom.c: Soul pseudo-chips, form timers, turn count, counter window, loadouts */
    {
        struct RomBattleAiFormState sides[2];
        const u8 gutsLoadout[4] = { 0xFFu, 0u, 0xFFu, 36u };

        memset(sides, 0, sizeof(sides));
        assert(RomChipIdToSoulId(0x161u, 0x0Fu) == 1u); /* RollSoul */
        assert(RomChipIdToSoulId(0x161u, 0x01u) == 0u); /* non-unite class */
        assert(RomFormGetMaxTurns(0u) == 0u && RomFormGetMaxTurns(2u) == 3u);
        assert(RomFormGetDurationFrames(2u) == 600u && RomFormGetDurationFrames(15u) == 960u);

        RomBattleApplyFormTimers(&sides[0], 2u);
        assert(sides[0].activeForm == 2u && sides[0].maxTurns == 3u && sides[0].durationFrames == 600u);
        sides[1].turnCount = 0xFFu;
        RomBattleIncrementTurnCounts(sides);
        assert(sides[0].turnCount == 1u && sides[1].turnCount == 0xFFu);

        assert(RomBattleCounterWindowFrames(0x45u) == 0u);
        assert(RomBattleCounterWindowFrames(0x46u) == 0x10u);

        RomBattleLoadFormLoadout(&sides[0], 2u, gutsLoadout, 0u, 1u);
        assert(sides[0].loadout[3] == 36u);
        RomBattleLoadFormLoadout(&sides[0], 0u, gutsLoadout, 0u, 1u);
        assert(sides[0].loadout[0] == 0xFFu && sides[0].loadout[3] == 1u);

        sides[0].attackState = 1u; sides[0].attackTimerA = 30u; sides[0].aiRequests = 0xFFu;
        RomBattleAttackEndClear(&sides[0]);
        RomBattleAiRequestsClear(&sides[0], 0x3Fu);
        assert(sides[0].attackState == 0u && sides[0].attackTimerA == 0u && sides[0].aiRequests == 0xC0u);
    }

    /* core_actor_status_rom.c: SubHP, CanMove, Confuse, Direction, Invis, FormElements */
    {
        u16 ctimer = 2u;
        u32 sflags = 0x8000u;
        u16 itimer = 0u;
        u8 oflags = 0x07u;

        assert(RomBattleSubHpClamped(120, 50) == 70);
        assert(RomBattleSubHpClamped(120, 200) == 0);
        assert(RomBattleSubHpClamped(120, -5) == 125);
        assert(RomBattleCanMove(0u, 0x5040u, 0u, 0u) == 1u);
        assert(RomBattleCanMove(0x40u, 0x5040u, 0u, 0u) == 0u);
        assert(RomBattleCanMove(0u, 0x5040u, 1u, 0u) == 0u); /* Sand/Hold blocks grounded */
        assert(RomBattleCanMove(0u, 0x5040u, 1u, 1u) == 1u); /* FloatShoes OK */

        assert(RomBattleConfuseStep(&ctimer, &sflags, 0x8000u) == 1u && ctimer == 1u);
        assert(RomBattleConfuseStep(&ctimer, &sflags, 0x8000u) == 0u && sflags == 0u);

        assert(RomBattlePanelDirection(3, 2, 3, 2) == 0u);
        assert(RomBattlePanelDirection(3, 1, 3, 2) == 1u); /* up */
        assert(RomBattlePanelDirection(3, 3, 3, 2) == 2u); /* down */
        assert(RomBattlePanelDirection(2, 2, 3, 2) == 3u); /* left */
        assert(RomBattlePanelDirection(4, 2, 3, 2) == 4u); /* right */

        sflags = 0u;
        RomBattleActorHide(&itimer, &sflags, &oflags, 2u);
        assert(itimer == 2u && (sflags & 4u) == 4u && (oflags & 2u) == 0u);
        assert(RomBattleActorInvisStep(&itimer, &sflags, 0u) == 0u && itimer == 1u);
        assert(RomBattleActorInvisStep(&itimer, &sflags, 0u) == 1u && itimer == 0u); /* SFX 0xB0 */
        assert(RomBattleActorInvisStep(&itimer, &sflags, 0u) == 0u && (sflags & 4u) == 0u);

        RomBattleActorHide(&itimer, &sflags, &oflags, 60u);
        RomBattleActorInvisOnHit(&itimer, 1u);
        assert(itimer == 0u);
        RomBattleActorShow(&itimer, &sflags);
        assert((sflags & 4u) == 0u);

        /* BN4_FORM_ELEMENTS: FireSoul=5->1, ThunSoul=6->3, AquaSoul=11->2, WoodSoul=12->4 */
        assert(RomFormGetElement(0u) == 0u && RomFormGetElement(5u) == 1u
            && RomFormGetElement(6u) == 3u && RomFormGetElement(11u) == 2u
            && RomFormGetElement(12u) == 4u);
    }

    /* core_battle_col_rom.c: BN4_BARRIER_SET/WIND, StatusBits, WoodSoul & Poison/Grass step */
    {
        struct RomBattleColState col;
        u32 i;

        RomBattleColClear(&col);
        RomBattleBarrierSet(&col, 6u); /* LifeAura */
        assert(col.barrierKind == 6u && col.barrierAura == 200u && col.barrierFrames == 3000u);
        assert(RomBattleBarrierCheckWindStrip(&col, 0x10u) == 0u && col.barrierKind == 6u);
        assert(RomBattleBarrierCheckWindStrip(&col, 0x20u) == 1u && col.barrierKind == 0u);

        RomBattleSetStatusBits(&col, 0x10u);
        RomBattleSetStatusBits2(&col, 0x80u);
        assert(RomBattleGetStatusBits(&col) == 0x10u && RomBattleGetStatusBits2(&col) == 0x80u);
        RomBattleClearStatusBits(&col, 0x10u);
        RomBattleClearStatusBits2(&col, 0x80u);
        assert(RomBattleGetStatusBits(&col) == 0u && RomBattleGetStatusBits2(&col) == 0u);

        assert(RomBattleWoodSoulGrassHeal(0u, (u8)ROM_PANEL_GRASS, 12u, 0u) == 1u);
        assert(RomBattleWoodSoulGrassHeal(1u, (u8)ROM_PANEL_GRASS, 12u, 0u) == 0u);

        /* Poison panel ticks +1 pending damage every 7 frames (starts at 0 -> immediate tick + reload 6) */
        for (i = 0u; i < 8u; ++i) {
            assert(RomBattlePoisonAndGrassStep(&col, 0u, 1u, (u8)ROM_PANEL_POISON, 0u, 0u) == 0u);
        }
        assert(col.pendingPoisonDmg == 2u);
        /* Grass panel heals Wood element (4) when timer == 0 */
        assert(RomBattlePoisonAndGrassStep(&col, 0u, 1u, (u8)ROM_PANEL_GRASS, 4u, 0u) == 1u);
    }

    /* core_chip_pack_rom.c: ChipPack give/take/count & SP/DS power tiers */
    {
        static struct RomChipPack pack;

        RomChipPackInit(&pack);
        assert(RomChipPackCountById(&pack, 5u) == 0u);
        assert(RomChipPackGive(&pack, 5u, 0u, 3u) == 3u);
        assert(RomChipPackGive(&pack, 5u, 2u, 120u) == 99u); /* clamp */
        assert(RomChipPackCount(&pack, 5u, 0u) == 3u);
        assert(RomChipPackCountById(&pack, 5u) == 102u);
        assert(RomChipPackTake(&pack, 5u, 0u, 5u) == 2u);    /* insufficient */
        assert(RomChipPackTake(&pack, 5u, 0u, 3u) == 0u && RomChipPackCount(&pack, 5u, 0u) == 0u);
        assert(RomChipPackTake(&pack, 5u, 0u, 1u) == 1u);    /* empty */

        assert(RomSpChipPowerTier(600u, 0u) == 0u);   /* 10.00s */
        assert(RomSpChipPowerTier(1500u, 0u) == 8u);  /* 25.00s */
        assert(RomSpChipPowerTier(2000u, 0u) == 10u); /* 33.33s */
        assert(RomSpChipPowerTier(2000u, 1u) == 5u);  /* forced */
        assert(RomDsChipPowerColumn(0u) == 10u && RomDsChipPowerColumn(3u) == 7u
            && RomDsChipPowerColumn(14u) == 0u);
    }

    /* core_battle_queue_rom.c: 2P battle input, time-stop, side count, 8-slot turn queue */
    {
        struct RomBattleInputState binp[2];
        struct RomBattleTurnQueue bq;
        u8 alive[2] = { 1u, 3u };

        assert(RomBattleIsTimeStop(0x06u) == 4u && RomBattleIsTimeStop(0x02u) == 0u);
        RomBattleInputClear(binp);
        RomBattleInputUpdate(binp, 0u, 0x0003u);
        assert(binp[0].held == 0x0003u && binp[0].pressed == 0x0003u && binp[0].released == 0u);
        RomBattleInputUpdate(binp, 0u, 0x0002u);
        assert(binp[0].held == 0x0002u && binp[0].pressed == 0u && binp[0].released == 0x0001u);

        RomBattleSideCountDown(alive, 1u);
        assert(alive[1] == 2u);
        assert(RomBattleScaleByPlaythrough(10u, 0u, 0u) == 10u);
        assert(RomBattleScaleByPlaythrough(10u, 0u, 2u) == 10u + 0x78u);
        assert(RomBattleScaleByPlaythrough(10u, 0x80u, 2u) == 10u);

        RomBattleQueueClear(&bq);
        assert(RomBattleQueueEnter(&bq, 2u) == 1u);
        assert(RomBattleQueueEnter(&bq, 2u) == 0u); /* duplicate refused */
        assert(RomBattleQueueEnter(&bq, 5u) == 1u);
        assert(RomBattleQueueIsHead(&bq, 2u) == 1u && RomBattleQueueIsHead(&bq, 5u) == 0u);
        RomBattleQueueLeave(&bq, 2u);
        assert(RomBattleQueueIsHead(&bq, 5u) == 1u && bq.slots[1] == 5u && bq.slots[7] == 0xFFu);
    }

    /* 0x08007EEC..0x08008558 core_busting_rom.c (mode flags, stats, multi-delete, busting level) */
    {
        struct RomBattleStats st;
        struct RomMultiDeleteState md;
        struct RomBustingInput bi;
        u32 i;

        assert(RomBattleGetModeFlags(0u) == 0x0006u);
        assert(RomBattleGetModeFlags(1u) == 0x000Eu); /* bit 3 = boss */
        assert(RomBattleGetModeFlags(74u) == 0x00A1u);
        assert(RomBattleGetModeFlags(75u) == 0u);

        RomBattleStatsClear(&st);
        RomBattleStatSet(&st, 0u, 3u, 250u);
        RomBattleStatAdd(&st, 0u, 3u, 20u);
        assert(RomBattleStatGet(&st, 0u, 3u) == 255u);
        RomBattleStatSub(&st, 0u, 3u, 255u);
        assert(RomBattleStatGet(&st, 0u, 3u) == 0u);
        RomBattleStatSub(&st, 0u, 3u, 5u);
        assert(RomBattleStatGet(&st, 0u, 3u) == 0u);

        memset(&md, 0, sizeof(md));
        RomMultiDeleteRecordKill(&md);
        assert(RomMultiDeleteStep(&md) == -1 && md.maxMultiDelete == 1u && md.windowFrames == 9u);
        RomMultiDeleteRecordKill(&md);
        assert(RomMultiDeleteStep(&md) == 0 && md.maxMultiDelete == 2u); /* Double Delete */
        RomMultiDeleteRecordKill(&md);
        assert(RomMultiDeleteStep(&md) == 1 && md.maxMultiDelete == 3u); /* Triple Delete */
        for (i = 0u; i < 10u; ++i) {
            assert(RomMultiDeleteStep(&md) == -1);
        }
        assert(md.curMultiDelete == 0u && md.maxMultiDelete == 3u);

        assert(RomBattleFindBossIndex(0x83u) == 0u);
        assert(RomBattleFindBossIndex(0xE3u) == 21u);
        assert(RomBattleFindBossIndex(0x00u) == 0xFFu);

        assert(RomBattleEval3RoundMatch(2u, 0u, 2u) == 1);
        assert(RomBattleEval3RoundMatch(0u, 2u, 2u) == -1);
        assert(RomBattleEval3RoundMatch(1u, 1u, 3u) == 2);
        assert(RomBattleEval3RoundMatch(1u, 0u, 1u) == 0);

        /* Virus S-rank: <=5s (7) + 0 hits (+1) + 2 steps (+1) + double delete (+2) = 11 */
        RomBattleStatsClear(&st);
        RomBattleStatSet(&st, 0u, 4u, 2u);
        memset(&bi, 0, sizeof(bi));
        bi.category = 0u;
        bi.side = 0u;
        bi.elapsedFrames = 240;
        bi.maxMultiDelete = 2u;
        assert(RomBattleScoreBustingLevel(&st, &bi) == 11u);

        /* Virus slow + 4 hits (-3) + 5 steps (0) + 1 delete (0): 4 - 3 = 1 */
        RomBattleStatSet(&st, 0u, 3u, 4u);
        RomBattleStatSet(&st, 0u, 4u, 5u);
        bi.elapsedFrames = 2400;
        bi.maxMultiDelete = 1u;
        assert(RomBattleScoreBustingLevel(&st, &bi) == 1u);

        /* Boss routing via BattleCalcBustingLevel (mode 1 has bit 3 set) */
        RomBattleStatsClear(&st);
        bi.elapsedFrames = 1500; /* 25s -> boss base 10, +1 hit +1 step = 12 -> clamp 11 */
        bi.maxMultiDelete = 1u;
        assert(RomBattleCalcBustingLevel(&st, &bi, 0x10u, 1u, 0u, 1u) == 11u);

        /* PvP: 35s (base 8), half HP (+1), stat5=1 (-1), overdog by 500 HP (-4) => 4 */
        RomBattleStatsClear(&st);
        RomBattleStatSet(&st, 1u, 5u, 1u);
        memset(&bi, 0, sizeof(bi));
        bi.elapsedFrames = 2100;
        bi.hasSelfActor = 1u;
        bi.hasOppActor = 1u;
        bi.selfHp = 500u;
        bi.selfMaxHp = 1000u;
        bi.oppMaxHp = 500u;
        assert(RomBattleCalcBustingLevel(&st, &bi, 0x46u, 0u, 0u, 0u) == 4u);

        /* PvP underdog (+2 for 250 HP deficit), full HP (+3), stat5=2 (-2): 8+3-2+2 = 11 */
        RomBattleStatSet(&st, 0u, 5u, 2u);
        bi.selfHp = 500u;
        bi.selfMaxHp = 500u;
        bi.oppMaxHp = 750u;
        assert(RomBattleCalcBustingLevel(&st, &bi, 0x46u, 0u, 0u, 1u) == 11u);
    }

    /* 0x08006338..0x08006642 core_save_gate_rom.c (scramble, RS/BM keys, shadows, chip gate) */
    {
        struct RomSaveXorKeys rs = RomSaveGetXorKeys(0u);
        struct RomSaveXorKeys bm = RomSaveGetXorKeys(1u);
        u8 img[16] = { 1, 2, 3, 4, 0, 0, 0, 0, 0xAA, 0xBB, 0xCC, 0xDD, 9, 8, 7, 6 };
        u8 orig[16];
        u8 chipKeys[512], chipShadow[512], libKeys[512], libShadow[512];
        const u8 codes[4] = { 0u, 2u, 18u, 26u }; /* A, C, S, * */
        u32 flags[2] = { 0x18C0u + 10u, 0x16C0u + 25u };
        u32 shadow;

        assert(rs.key0 == 0x2Cu && rs.key1 == 0x64u && rs.key2 == 0x38u && rs.key3 == 0x43u);
        assert(bm.key0 == 0x71u && bm.key1 == 0x47u && bm.key2 == 0x8Eu && bm.key3 == 0x31u);

        memcpy(orig, img, sizeof(img));
        RomSaveScrambleImage(img, 16u, 4u, 0x1234565Au);
        assert(img[0] == (u8)(1u ^ 0x5Au) && img[4] == 0x5Au && img[7] == 0x12u);
        RomSaveScrambleImage(img, 16u, 4u, 0x1234565Au);
        assert(img[0] == orig[0] && img[8] == orig[8] && img[15] == orig[15]);

        memset(chipKeys, 0x11, sizeof(chipKeys));
        memset(chipShadow, 0, sizeof(chipShadow));
        memset(libKeys, 0x22, sizeof(libKeys));
        memset(libShadow, 0, sizeof(libShadow));

        assert(RomSaveCheckXorKey(chipKeys, chipShadow, 25u, rs.key1) == 1u);
        RomSaveWriteXorKey(chipKeys, chipShadow, 25u, rs.key1);
        assert(RomSaveCheckXorKey(chipKeys, chipShadow, 25u, rs.key1) == 0u);
        RomSaveRevokeXorKey(chipKeys, chipShadow, 25u, rs.key1);
        assert(RomSaveCheckXorKey(chipKeys, chipShadow, 25u, rs.key1) == 1u);
        RomSaveWriteXorKey(chipKeys, chipShadow, 25u, rs.key1);

        assert(RomSaveCheckChipGateCode(chipKeys, chipShadow, 25u, codes, 18u, rs.key1) == 0u);
        assert(RomSaveCheckChipGateCode(chipKeys, chipShadow, 25u, codes, 5u, rs.key1) == 1u);
        assert(RomSaveCheckChipGateCode(chipKeys, chipShadow, 25u, codes, 0xFFu, rs.key1) == 0u);
        assert(RomSaveCheckChipGateCodeOwned(chipKeys, chipShadow, 25u, codes, 18u, 1u, rs.key1) == 0u);
        assert(RomSaveCheckChipGateCodeOwned(chipKeys, chipShadow, 25u, codes, 18u, 0u, rs.key1) == 1u);

        /* Lib-only chip 10 passes ChipOrLibGate via key2 */
        RomSaveWriteXorKey(libKeys, libShadow, 10u, rs.key2);
        assert(RomSaveCheckLibChipGateCode(chipKeys, chipShadow, libKeys, libShadow,
                                           10u, codes, 26u, rs.key1, rs.key2) == 0u);

        shadow = RomSaveComputeU32Shadow(12345u, 0xCAFEBABEu);
        assert(RomSaveCheckU32Shadow(12345u, 0xCAFEBABEu, shadow) == 0u);
        assert(RomSaveCheckU32Shadow(12346u, 0xCAFEBABEu, shadow) == 1u);

        assert(RomSaveCheckAllChipKeys(chipKeys, chipShadow, libKeys, libShadow,
                                       rs.key1, rs.key2, save_gate_test_flag, flags) == 0u);
        chipShadow[25] ^= 1u; /* tamper range 3 chip */
        assert(RomSaveCheckAllChipKeys(chipKeys, chipShadow, libKeys, libShadow,
                                       rs.key1, rs.key2, save_gate_test_flag, flags) == 1u);
    }

    /* 0x0800F49C..0x0800F730 core_karma_rom.c (emotion, mood, karma, DarkChip HP drain) */
    {
        struct RomKarmaUpdateInput ki;
        u16 maxHp = 100u, drained = 0u;

        assert(RomBattleGetEmotion(0x80u, 1u, 0u) == ROM_EMOTION_FORM);
        assert(RomBattleGetEmotion(0x80u, 15u, 5u) == ROM_EMOTION_ANGER);
        assert(RomBattleGetEmotion(0x00u, 0u, 0u) == ROM_EMOTION_EVIL);
        assert(RomBattleGetEmotion(0xFFu, 0u, 0u) == ROM_EMOTION_FULL_SYNCHRO);
        assert(RomBattleGetEmotion(0x41u, 0u, 0u) == ROM_EMOTION_NORMAL);
        assert(RomBattleGetEmotion(0x40u, 0u, 0u) == ROM_EMOTION_ANXIOUS);

        assert(RomMoodSet(0u, 0x80u, 0u) == 0u);
        assert(RomMoodSet(0x80u, 0xA0u, 1u) == 0x80u);
        assert(RomMoodSet(0x80u, 0xA0u, 0u) == 0xA0u);
        assert(RomMoodAddClampedFF(0xF0u, 0x20u, 0u) == 0xFFu);
        assert(RomMoodAddClampedFE(0xF0u, 0x20u, 0u) == 0xFEu);
        assert(RomMoodAddClampedFE(0xFFu, 0x10u, 0u) == 0xFFu);
        assert(RomMoodSubClamped1(0x10u, 0x50u, 0u) == 1u);

        assert(RomKarmaToInitialMood(469, 0u) == 0u);
        assert(RomKarmaToInitialMood(500, 1u) == 0xFFu);
        assert(RomKarmaToInitialMood(1000, 0u) == 0xBEu);
        assert(RomKarmaToInitialMood(500, 0u) == (u8)(25 + 0x80));

        memset(&ki, 0, sizeof(ki));
        ki.curKarma = 600u;
        ki.darkAttackUsed = 1u;
        assert(RomKarmaPostBattleUpdate(&ki) == 480u);
        ki.curKarma = 480u;
        assert(RomKarmaPostBattleUpdate(&ki) == 470u);
        ki.darkAttackUsed = 0u;
        ki.darkSupportUsed = 1u;
        ki.curKarma = 480u;
        assert(RomKarmaPostBattleUpdate(&ki) == 476u);

        ki.darkSupportUsed = 0u;
        ki.soulUsed = 1u;
        ki.curKarma = 480u;
        ki.baseMaxHp = 100u;
        ki.scaledBgOrMode = 30u; /* (100+4)/5 = 20 <= 30 -> +3 */
        assert(RomKarmaPostBattleUpdate(&ki) == 483u);

        assert(RomDarkChipDrainMaxHp(&maxHp, &drained, 0u, 0x10u, 1u, 0u) == 1u);
        assert(maxHp == 99u && drained == 1u);
        drained = 0x1F3u;
        assert(RomDarkChipDrainMaxHp(&maxHp, &drained, 0u, 0x10u, 1u, 0u) == 0u);
    }

    /* 0x08009E98..0x0800A2AA core_panel_query_rom.c (bounds, masks, collectors, frontline) */
    {
        struct RomPanelGrid pg;
        u8 out[18];
        s32 x, y;

        assert(RomPanelInBounds(1, 1) == 1u && RomPanelInBounds(6, 3) == 1u);
        assert(RomPanelInBounds(0, 1) == 0u && RomPanelInBounds(7, 1) == 0u && RomPanelInBounds(1, 4) == 0u);
        assert(RomPanelMatchesMasks(0x13u, 0x11u, 0x04u) == 1u);
        assert(RomPanelMatchesMasks(0x15u, 0x11u, 0x04u) == 0u);
        assert(RomPanelMatchesMasks(0u, 0u, 0u) == 0u);
        assert(RomPanelIsFloor(0x1010u) == 0x10u && RomPanelIsFloor(0x0Fu) == 0u);

        memset(&pg, 0, sizeof(pg));
        for (y = 1; y <= 3; ++y) {
            for (x = 1; x <= 6; ++x) {
                pg.cells[y - 1][x - 1].type = 2u;
                pg.cells[y - 1][x - 1].owner = (x <= 3) ? 0u : 1u;
                pg.cells[y - 1][x - 1].flags = (x <= 3) ? 0x11u : 0x12u;
            }
        }
        /* Give side 0 panel (4, 2) via AreaGrab and mark (3, 1) broken (no floor bit) */
        pg.cells[1][3].owner = 0u;
        pg.cells[1][3].flags = 0x11u;
        pg.cells[0][2].type = 0u;
        pg.cells[0][2].flags = 0x01u;

        assert(RomPanelCountByTypeOwner(&pg, 2u, 0u) == 9u);
        assert(RomPanelCountNotTypeByOwner(&pg, 2u, 0u) == 1u);
        assert(RomPanelCollectMatching(&pg, 0x11u, 0x02u, out) == 9u);
        assert(RomPanelCollectMatchingExcept(&pg, 0x11u, 0x02u, 4, 2, out) == 8u);
        assert(RomPanelCollectRow(&pg, 2, 0x11u, 0u, out) == 4u);
        assert(RomPanelCollectCol(&pg, 4, 0x11u, 0u, out) == 1u && out[0] == 0x24u);
        assert(RomPanelCollectColExceptRow(&pg, 1, 2, 0x11u, 0u, out) == 2u);
        assert(RomPanelCollectExceptRow(&pg, 2, 0x11u, 0u, out) == 5u);
        assert(RomPanelCollectExceptCol(&pg, 1, 0x11u, 0u, out) == 6u);

        assert(RomPanelFindFrontmostInRow(&pg, 0u, 2, 0x11u, 0u) == 4u);
        assert(RomPanelFindFrontmostInRow(&pg, 1u, 2, 0x12u, 0u) == 5u);
        assert(RomPanelFindFrontmostCol(&pg, 0u, 0x11u, 0u) == 4u);
        assert(RomPanelFindFrontmostCol(&pg, 1u, 0x12u, 0u) == 4u);

        /* Frontline owned by side 0 with floor bit: row1=(3,1) lacks floor, row2=(4,2), row3=(3,3) */
        assert(RomPanelCollectFrontlineOwned(&pg, 0u, 0x10u, 0u, out) == 2u);
        assert(out[0] == 0x24u && out[1] == 0x33u);
    }

    /* 0x0800F734..0x0800FC94 core_battle_target_rom.c (random/pattern/row-across targeting) */
    {
        struct RomPanelGrid tg;
        const s8 relCross[] = { 1, 0, 0, -1, 0, 1, 0x7F, 0 };
        const u8 absList[] = { 2, 1, 5, 3, 0x7F, 0 };
        s32 x, y, px = 0, py = 0;

        memset(&tg, 0, sizeof(tg));
        for (y = 1; y <= 3; ++y) {
            for (x = 1; x <= 6; ++x) {
                tg.cells[y - 1][x - 1].type = 2u;
                tg.cells[y - 1][x - 1].owner = (x <= 3) ? 0u : 1u;
                /* side 0 floor=0x10, side 1 floor+side1=0x30 */
                tg.cells[y - 1][x - 1].flags = (x <= 3) ? 0x00000010u : 0x00000030u;
            }
        }
        /* Mark an enemy on (5, 3) with detect bit 0x04000000 & occupied bit 0x00200000 */
        tg.cells[2][4].flags |= 0x04200000u;

        assert(RomBattlePickRandomPanel(&tg, 0u, 2, 2, 0u, &px, &py) == 8u);
        assert(px >= 1 && px <= 3 && !(px == 2 && py == 2));

        assert(RomBattlePickRandomRelPattern(&tg, 0u, 2, 2, relCross, 0x10u, 0x20u, 0u, &px, &py) == 3u);
        assert(px == 3 && py == 2); /* dx=+1 for side 0 */
        assert(RomBattlePickRandomAbsList(&tg, absList, 0x10u, 0x20u, 0u, &px, &py) == 1u);
        assert(px == 2 && py == 1);

        assert(RomBattlePickPanelNearestEnemyRow(&tg, 0u, 2, 2, 0u, &px, &py) == 3u);
        assert(py == 3 && px >= 1 && px <= 3);

        assert(RomBattlePickRandomAdjVertical(&tg, 0u, 2, 2, 1u, &px, &py) == 2u);
        assert(px == 2 && py == 3);

        assert(RomBattlePickRandomFreePanel(&tg, 0u, 0x10u, 0u, 1u, &px, &py) == 3u);
        assert(px == 3 && py == 2);

        assert(RomBattlePickRandomEnemyPanel(&tg, 0u, 0u, &px, &py) == 1u);
        assert(px == 5 && py == 3);

        /* Row 3 has occupied enemy at (5,3) -> primary returns 5; row 1 has none -> fallback returns 4 */
        assert(RomBattleRowPanelAcross(&tg, 0u, 3) == 5u);
        assert(RomBattleRowPanelAcross(&tg, 0u, 1) == 4u);
    }

    /* 0x0800D742..0x0800DB1C core_navi_stats_rom.c (2x64B Navi stats & passives) */
    {
        struct RomNaviBattleStatsTable nt;
        struct RomNaviPassiveOut po;
        u32 bits = 0u;

        RomNaviBattleStatsClear(&nt);
        RomNaviStatSetU8(&nt, 0u, 0x0Au, 5u);
        RomNaviStatSetU8(&nt, 0u, 0x0Bu, 3u);
        RomNaviStatSetU8(&nt, 0u, 0x0Cu, 4u);
        RomNaviStatSetU8(&nt, 0u, 0x01u, 1u); /* SuperArmor */
        RomNaviStatSetU8(&nt, 0u, 0x02u, 1u); /* AirShoes */
        RomNaviStatSetU8(&nt, 0u, 0x03u, 1u); /* FloatShoes */
        RomNaviStatSetU8(&nt, 0u, 0x04u, 1u); /* StatusGuard */
        RomNaviStatSetU8(&nt, 0u, 0x28u, 1u); /* Undershirt */
        RomNaviStatSetU16(&nt, 0u, 0x36u, 512u);
        assert(RomNaviStatGetU16(&nt, 0u, 0x36u) == 512u);

        memset(&po, 0, sizeof(po));
        po.statusBits = 0x08000000u;
        RomBattleResetFormPassives(&nt, 0u, &po);
        assert(po.busterAtk == 5u && po.busterSpd == 3u && po.busterChg == 4u);
        assert(po.collRegion == 0x10u);
        assert((po.statusBits & 0x08000000u) == 0u);
        assert((po.statusBits & 0x02060031u) == 0x02060031u);

        RomNaviStatSetU8(&nt, 0u, 0x00u, 0xFFu); /* Full Synchro */
        assert(RomBattleStepFullSynchroAndUndershirt(&nt, 0u, 0u, 100u, 0u, &bits) == 1u);
        assert(RomNaviStatGetU8(&nt, 0u, 0x22u) == 1u && (bits & 1u) == 1u);

        /* Soul passives jump table: naviId 9 -> SuperArmor + AirShoes */
        RomNaviBattleStatsClear(&nt);
        RomNaviStatSetU8(&nt, 1u, 0x23u, 9u);
        memset(&po, 0, sizeof(po));
        RomBattleApplySoulPassives(&nt, 1u, &po);
        assert((po.statusBits & 0x00020020u) == 0x00020020u && po.collRegion == 0x10u);
        assert(RomNaviStatGetU8(&nt, 1u, 0x01u) == 1u && RomNaviStatGetU8(&nt, 1u, 0x02u) == 1u);
    }

    /* 0x08046F68..0x0804767A core_navicust_rom.c (5x5 grid, 4-way rotation, 5 bug rules) */
    {
        u8 grid[25];
        u8 shapeDot[25];
        u8 shapeL[25];
        u8 rotOut[25];
        struct RomNaviCustProgramDesc progs[96];
        struct RomNaviCustPlaced placed[25];
        u8 bugs[16];

        memset(grid, 0, sizeof(grid));
        memset(shapeDot, 0, sizeof(shapeDot));
        shapeDot[2 * 5 + 2] = 1u; /* single cell at center (2,2) */
        memset(shapeL, 0, sizeof(shapeL));
        shapeL[1 * 5 + 2] = 1u; /* (2,1) -> rot 90 CW moves to (3,2) */
        shapeL[2 * 5 + 2] = 1u;

        RomNaviCustRotateShape5x5(shapeL, 1u, rotOut);
        assert(rotOut[2 * 5 + 3] == 1u && rotOut[2 * 5 + 2] == 1u && rotOut[1 * 5 + 2] == 0u);
        RomNaviCustRotateShape5x5(shapeL, 2u, rotOut);
        assert(rotOut[3 * 5 + 2] == 1u && rotOut[2 * 5 + 2] == 1u);
        RomNaviCustRotateShape5x5(shapeL, 3u, rotOut);
        assert(rotOut[2 * 5 + 1] == 1u && rotOut[2 * 5 + 2] == 1u);

        memset(progs, 0, sizeof(progs));
        memset(placed, 0, sizeof(placed));
        /* prog 1: Plus part on row 2 -> Rule 1 (bug 2) */
        progs[1].isPlusPart = 1u; progs[1].color = 1u; progs[1].bugId = 2u;
        memcpy(progs[1].shape, shapeDot, 25u);
        /* prog 2: Solid program off row 2 -> Rule 2 (bug 4) */
        progs[2].isPlusPart = 0u; progs[2].color = 2u; progs[2].bugId = 4u;
        memcpy(progs[2].shape, shapeDot, 25u);
        /* prog 3: Same color (2) adjacent to prog 2 -> Rule 3 (bug 5 & bug 4) */
        progs[3].isPlusPart = 1u; progs[3].color = 2u; progs[3].bugId = 5u;
        memcpy(progs[3].shape, shapeDot, 25u);
        /* prog 0x5C (92): Inherent bug ((92>>2)==0x17) -> Rule 4 (bug 6) */
        progs[0x5C].isPlusPart = 1u; progs[0x5C].color = 3u; progs[0x5C].bugId = 6u;
        memcpy(progs[0x5C].shape, shapeDot, 25u);

        placed[0].progId = 1u; placed[0].x = 2u; placed[0].y = 2u;
        RomNaviCustPlaceOnGrid(grid, 0u, progs[1].shape, 0u, 2, 2);
        placed[1].progId = 2u; placed[1].x = 0u; placed[1].y = 0u;
        RomNaviCustPlaceOnGrid(grid, 1u, progs[2].shape, 0u, 0, 0);
        placed[2].progId = 3u; placed[2].x = 1u; placed[2].y = 0u;
        RomNaviCustPlaceOnGrid(grid, 2u, progs[3].shape, 0u, 1, 0);
        placed[3].progId = 0x5Cu; placed[3].x = 4u; placed[3].y = 4u;
        RomNaviCustPlaceOnGrid(grid, 3u, progs[0x5C].shape, 0u, 4, 4);

        assert(RomNaviCustGetCell(grid, 2, 2) == 1u);
        /* colorCount = 5 -> Rule 5 (+1 to bugs 1 & 3) */
        RomNaviCustCompileBugs(grid, placed, progs, 96u, 5u, bugs);
        assert(bugs[2] == 1u); /* Rule 1 */
        assert(bugs[4] == 2u); /* Rule 2 (+1) + Rule 3 from prog 3 (+1) */
        assert(bugs[5] == 1u); /* Rule 3 from prog 2 */
        assert(bugs[6] == 1u); /* Rule 4 */
        assert(bugs[1] == 1u && bugs[3] == 1u); /* Rule 5 */

        RomNaviCustRemoveFromGrid(grid, 0u);
        assert(RomNaviCustGetCell(grid, 2, 2) == 0u);
    }

    /* 0x0801F390..0x0801F547 core_pa_rom.c (Program Advance ROW & LISTED matcher) */
    {
        const struct RomPaRecipe recipes[2] = {
            { 3u, 0u, 0x0141u, { 0x0013u, 0u, 0u, 0u, 0u } },          /* GigaCan1: 3x 0x13 sequential */
            { 3u, 1u, 0x0158u, { 0x0030u, 0x0031u, 0x0032u, 0u, 0u } } /* LifeSwrd: Sword+Wide+Long */
        };
        struct RomPaMatch m;
        /* Hand: [Cannon A, 0x13 *, 0x13 B, 0x13 C, 0x05 D] -> matches at start=1 with leading '*' */
        const u16 handRowStar[5] = {
            (u16)(0x0001u | (0u << 9)),
            (u16)(0x0013u | (0x1Au << 9)),
            (u16)(0x0013u | (1u << 9)),
            (u16)(0x0013u | (2u << 9)),
            (u16)(0x0005u | (3u << 9))
        };
        /* Two '*' wildcards must fail */
        const u16 handTwoStars[3] = {
            (u16)(0x0013u | (0x1Au << 9)),
            (u16)(0x0013u | (1u << 9)),
            (u16)(0x0013u | (0x1Au << 9))
        };
        /* Listed PA (LifeSwrd): codes ignored */
        const u16 handListed[3] = {
            (u16)(0x0030u | (18u << 9)),
            (u16)(0x0031u | (4u << 9)),
            (u16)(0x0032u | (25u << 9))
        };

        assert(RomPaCheckHand(handRowStar, 5u, recipes, 2u, &m) == 1u);
        assert(m.matchStart == 1u && m.matchLen == 3u && m.resultChipId == 0x0141u);
        assert(m.libraryFlag == 0x1801u && m.collapsedCount == 3u);
        assert(m.collapsedIds[0] == 0x0001u && m.collapsedIds[1] == 0x0141u && m.collapsedIds[2] == 0x0005u);

        assert(RomPaCheckHand(handTwoStars, 3u, recipes, 2u, &m) == 0u);

        assert(RomPaCheckHand(handListed, 3u, recipes, 2u, &m) == 1u);
        assert(m.matchStart == 0u && m.resultChipId == 0x0158u && m.libraryFlag == 0x1818u);
        assert(m.collapsedCount == 1u && m.collapsedIds[0] == 0x0158u && m.collapsedIds[1] == 0xFFFFu);
    }

    /* 0x08012C94..0x080131E2 core_damage_rom.c (weakness, panel bonus, barrier/aura, lava) */
    {
        struct RomBarrierState b;
        const u16 dmg80[5] = { 0u, 80u, 0u, 0u, 0u };
        const u16 dmg101[5] = { 101u, 0u, 0u, 0u, 0u };
        const u16 dmg0[5] = { 0u, 0u, 0u, 0u, 0u };
        u8 resetPanel = 0u;

        /* Aqua > Fire > Wood > Elec > Aqua */
        assert(RomElemWeaknessShift(1u, 2u) == 1u && RomElemWeaknessShift(2u, 1u) == 0u);
        assert(RomElemWeaknessShift(2u, 3u) == 1u && RomElemWeaknessShift(3u, 4u) == 1u);
        assert(RomElemWeaknessShift(4u, 1u) == 1u && RomElemWeaknessShift(0u, 1u) == 0u);

        assert(RomEmotionDamageScaleQ4(1u, 1u, ROM_EMOTION_FULL_SYNCHRO) == 0x18u);
        assert(RomEmotionDamageScaleQ4(0u, 1u, ROM_EMOTION_FULL_SYNCHRO) == 0x10u);
        assert(RomPanelElemBonusDamage(6u, 1u, 60u) == 60u); /* Fire on Grass */
        assert(RomPanelElemBonusDamage(7u, 3u, 40u) == 40u); /* Elec on Ice */
        assert(RomPanelElemBonusDamage(2u, 1u, 60u) == 0u);

        /* HolyPanel (9) halves with +1 rounding: (101+1)>>1 == 51 */
        assert(RomSumElemDamages(dmg101, 9u) == 51u);

        /* Aura with minThreshold=100 ignores 80 dmg, breaks on 101 dmg */
        b.kind = 3u; b.pad = 0u; b.hp = 100u; b.minThreshold = 100u; b.timer = 0xFFFFu;
        assert(RomBarrierStepAndAbsorb(&b, 0u, dmg80, 2u, 0u) == 1u && b.hp == 100u && b.kind == 3u);
        assert(RomBarrierStepAndAbsorb(&b, 0u, dmg101, 2u, 0u) == 1u && b.hp == 0u && b.kind == 0u);

        /* Kind 4 regenerating aura: at timer 179 -> 180 restores 150 HP */
        b.kind = 4u; b.hp = 0u; b.minThreshold = 100u; b.timer = 179u;
        assert(RomBarrierStepAndAbsorb(&b, 0u, dmg0, 2u, 0u) == 0u && b.hp == 150u);

        /* Lava panel: Wood takes 100, Fire immune, FireSoul heals -50 */
        assert(RomLavaPanelStep(8u, 1u, 4u, 0u, 0u, 0u, &resetPanel) == 100 && resetPanel == 1u);
        assert(RomLavaPanelStep(8u, 1u, 1u, 0u, 0u, 0u, &resetPanel) == 0 && resetPanel == 0u);
        assert(RomLavaPanelStep(8u, 1u, 1u, 5u, 0u, 0u, &resetPanel) == -50 && resetPanel == 1u);
    }

    /* 0x080F5370 / 0x08018960 / 0x080189E8 core_encounter_rom.c (random encounters) */
    {
        struct RomEncounterStepState es = { 0u, 0u };

        assert(RomEncounterGetRateClass(0x00u, 0u) == 7u); /* real world: no encounters */
        assert(RomEncounterGetRateClass(0x88u, 5u) == 7u); /* safe net group */
        assert(RomEncounterGetRateClass(0x90u, 0u) == 5u); /* ACDC 1 */
        assert(RomEncounterGetRateClass(0x90u, 3u) == 7u); /* ACDC safe map */
        assert(RomEncounterGetRateClass(0x86u, 0u) == 3u);

        assert(RomEncounterGetThreshold(0x0040u, 0u) == 0u);  /* row 1: always 0 */
        assert(RomEncounterGetThreshold(0x0080u, 0u) == 6u);  /* row 2, class 0: 6/32 */
        assert(RomEncounterGetThreshold(0xFFFFu, 0u) == 28u); /* clamped row 16: 28/32 */
        assert(RomEncounterGetThreshold(0x0400u, 6u) == 12u); /* row 16, class 6: 12/32 */

        es.stepCounter = 0x3Fu;
        assert(RomEncounterCheckStep(&es, 0x90u, 0u, 1u, 0u) == 0u && es.lastCheckStep == 0u);
        es.stepCounter = 0x80u; /* delta >= 0x40, row 2 -> class 0 threshold 6 */
        assert(RomEncounterCheckStep(&es, 0x90u, 0u, 1u, 5u) == 1u && es.lastCheckStep == 0x80u);
        es.stepCounter = 0xC0u; /* row 3 -> class 0 threshold 7, rng=7 fails */
        assert(RomEncounterCheckStep(&es, 0x90u, 0u, 1u, 7u) == 0u && es.lastCheckStep == 0xC0u);

        assert(RomEncounterIsEnemyWeak(100u, 19u) == 1u); /* (100+4)/5 = 20 > 19 */
        assert(RomEncounterIsEnemyWeak(100u, 20u) == 0u);
    }

    /* 0x0801F9E0..0x0802033C core_custom_pick_rom.c (Custom Screen chip pick & refill rules) */
    {
        const u16 hand[10] = {
            (u16)(1u | (0u << 9)),     /* 0: Cannon A */
            (u16)(1u | (1u << 9)),     /* 1: Cannon B */
            (u16)(5u | (0u << 9)),     /* 2: Sword A */
            (u16)(5u | (2u << 9)),     /* 3: Sword C */
            (u16)(9u | (0x1Au << 9)),  /* 4: Recov10 * */
            (u16)(200u | (0x1Bu << 9)),/* 5: DarkChip (code 0x1B) */
            0u, 0u, 0u, 0u
        };
        u8 flags[10] = { 1, 1, 1, 1, 1, 1, 8, 8, 8, 8 }; /* slots 6..9 special buttons */
        const u16 picked1[1] = { (u16)(1u | (0u << 9)) }; /* Cannon A */
        const u16 picked2[2] = { (u16)(1u | (0u << 9)), (u16)(1u | (1u << 9)) }; /* Cannon A + B */
        const u16 pickedStar[1] = { (u16)(9u | (0x1Au << 9)) }; /* Recov10 * */
        const u16 pickedSoul[1] = { (u16)(355u | (0u << 9)) };
        const u8 isSoul[1] = { 1u };
        u8 regLocked = 0u;

        /* Picked Cannon A: Cannon A/B (same ID), Sword A (same code), Recov10 * allowed; Sword C & DarkChip greyed */
        RomCustomRecomputeSelectable(picked1, 0, 1u, hand, flags);
        assert((flags[0] & 4u) == 0u && (flags[1] & 4u) == 0u && (flags[2] & 4u) == 0u);
        assert((flags[3] & 4u) == 4u && (flags[4] & 4u) == 0u && (flags[5] & 4u) == 4u);
        assert(flags[6] == 8u); /* untouched button */

        /* Picked Cannon A + Cannon B: codeMismatch=1, so only Cannon (id=1) allowed; even '*' greyed! */
        RomCustomRecomputeSelectable(picked2, 0, 2u, hand, flags);
        assert((flags[0] & 4u) == 0u && (flags[1] & 4u) == 0u);
        assert((flags[2] & 4u) == 4u && (flags[4] & 4u) == 4u);

        /* Picked Recov10 *: matches A/B/C/star, but NOT DarkChip 0x1B! */
        RomCustomRecomputeSelectable(pickedStar, 0, 1u, hand, flags);
        assert((flags[0] & 4u) == 0u && (flags[3] & 4u) == 0u && (flags[5] & 4u) == 4u);

        /* Picked only Soul pseudo-chip (kind 15): everything remains selectable */
        RomCustomRecomputeSelectable(pickedSoul, isSoul, 1u, hand, flags);
        assert((flags[5] & 4u) == 0u && (flags[3] & 4u) == 0u);

        assert(RomCustomComputeRefillCount(5u, 30u, 2u, 1u, 0u, &regLocked) == 2u && regLocked == 1u);
        assert(RomCustomComputeRefillCount(5u, 30u, 2u, 1u, 1u, &regLocked) == 3u && regLocked == 0u);
        assert(RomCustomPickGate(0x01FFu, 0u, 0u) == 0x01FFu);
        assert(RomCustomPickGate(0x0010u, 0u, 0u) == 0x3784u);
    }

    /* 0x080ADD8C..0x080AE048 core_mystery_data_rom.c (MD save slots, GMD roll, NG+ advance) */
    {
        struct RomMysteryDataSaveState mds;
        const struct RomMysteryDataPlacement pl[3] = {
            { 1u, 0u, 10, 20, 0 },
            { 1u, 100u, 30, 40, 0 },
            { 0u, 0u, 0, 0, 0 }
        };
        const struct RomMysteryDataContent co[3] = {
            { 1u, 0u, 0u, 0u, 100u },
            { 2u, 100u, 0u, 0u, 500u },
            { 0u, 0u, 0u, 0u, 0u }
        };
        u32 rng = 0x12345678u;
        u8 pIdx = 0u, cIdx = 0u;

        RomMysteryDataInitState(&mds);
        RomMysteryDataSetSlot(&mds, 0x0D09u, 1u, 2u);
        RomMysteryDataGetSlot(&mds, 0x0D09u, &pIdx, &cIdx);
        assert(pIdx == 1u && cIdx == 2u);

        assert(RomMysteryDataContentByteOffset(5u, 0u) == 0u);
        assert(RomMysteryDataContentByteOffset(5u, 2u) == 0x88u);
        assert(RomMysteryDataContentByteOffset(5u, 5u) == 0x88u);
        assert(RomMysteryDataContentByteOffset(1u, 2u) == 0u);

        RomMysteryDataRollGreen(pl, co, &rng, &pIdx, &cIdx);
        assert(pIdx == 1u && cIdx == 1u);

        /* Type 1: advances only when flagSet==1, clamped to count-1 */
        RomMysteryDataNextIndices(&mds, 1u, 0x0D09u, 0u, 0u, 3u, 3u, &pIdx, &cIdx);
        assert(pIdx == 1u && cIdx == 2u);
        RomMysteryDataNextIndices(&mds, 1u, 0x0D09u, 1u, 0u, 3u, 3u, &pIdx, &cIdx);
        assert(pIdx == 2u && cIdx == 2u);

        /* Type 2: playthrough-indexed, clamped to count-1 */
        RomMysteryDataNextIndices(&mds, 2u, 0x0D09u, 0u, 4u, 2u, 3u, &pIdx, &cIdx);
        assert(pIdx == 1u && cIdx == 2u);
    }

    /* 0x080438C4..0x080447D0 core_tournament_rom.c (bracket, Soul pairs, 3-round progression) */
    {
        struct RomTourneyBracket tb;
        u8 pair[2] = { 0xFFu, 0xFFu };
        u32 i;

        RomTourneyPickSoulPair(pair, 0u, 0u, 0u, 0u, 1u); /* RS tourney 0 -> {0, 1} */
        assert(pair[0] == 0x00u && pair[1] == 0x01u);
        RomTourneyPickSoulPair(pair, 0u, 0u, 1u, 0u, 0u); /* firstSoulDone -> swap */
        assert(pair[0] == 0x01u && pair[1] == 0x00u);
        pair[0] = 0xFFu;
        RomTourneyPickSoulPair(pair, 2u, 1u, 0u, 1u, 1u); /* BM tourney 2 {0x0A,0x0B} swapped */
        assert(pair[0] == 0x0Bu && pair[1] == 0x0Au);

        RomTourneyClearAll(&tb);
        assert(RomTourneyGetMegaManRound(&tb) == 4u);
        tb.entered = 1u;
        for (i = 0u; i < 8u; ++i) {
            tb.entrants[i].id    = (i == 0u) ? 0x1Eu : (u8)(0x10u + i);
            tb.entrants[i].flags = 0x40u;
            tb.entrants[i].rank  = (u8)(8u - i); /* higher index = lower rank = stronger */
        }
        assert(RomTourneyGetMegaManRound(&tb) == 0u);
        assert(RomTourneyNextOpponent(&tb) == 0x11u);

        RomTourneyAdvanceRound(&tb, 0u); /* R1: 0x1E beats 0x11; 0x13 beats 0x12; 0x15 beats 0x14; 0x17 beats 0x16 */
        assert(RomTourneyGetMegaManRound(&tb) == 1u);
        assert(RomTourneyNextOpponent(&tb) == 0x13u);

        RomTourneyAdvanceRound(&tb, 0u); /* R2: 0x1E beats 0x13; 0x17 beats 0x15 */
        assert(RomTourneyGetMegaManRound(&tb) == 2u);
        assert(RomTourneyNextOpponent(&tb) == 0x17u);

        RomTourneyAdvanceRound(&tb, 0u); /* R3 Finals: 0x1E beats 0x17 -> Champion (round 3) */
        assert(RomTourneyGetMegaManRound(&tb) == 3u);
        assert(RomTourneyNextOpponent(&tb) == 0xFFu);
    }

    /* 0x0802D59A..0x0802D6AA & 0x0804BB34..0x0804BBF6 core_economy_rom.c */
    {
        struct RomWallet w;
        struct RomShopSlot shop[4];
        struct RomShopSlot item1 = { 1u, 3u, 0x0010u, 2u, 0u, 15u };
        struct RomShopSlot item2 = { 1u, 254u, 0x0010u, 2u, 0u, 15u };

        RomWalletInit(&w, 999900u, 0x13572468u, 9990u, 0xCAFEBABEu);
        assert(RomWalletAddZenny(&w, 50u) == 0u && RomWalletGetZenny(&w) == 999950u);
        assert(RomWalletAddZenny(&w, 100u) == 2u && RomWalletGetZenny(&w) == 999999u);
        assert(RomWalletAddZenny(&w, 1u) == 1u);
        assert(RomWalletSubZenny(&w, 999999u) == 0u && RomWalletGetZenny(&w) == 0u);
        assert(RomWalletSubZenny(&w, 1u) == 1u);
        RomWalletSetZenny(&w, 500u);
        assert(RomWalletSubZenny(&w, 600u) == 2u && RomWalletGetZenny(&w) == 500u);

        assert(RomWalletAddBugFrags(&w, 20u) == 2u && RomWalletGetBugFrags(&w) == 9999u);
        w.bugFrags ^= 1u; /* tamper */
        assert(RomWalletGetBugFrags(&w) == 0u);
        assert(RomWalletAddBugFrags(&w, 1u) == 1u);
        assert(RomWalletSubBugFrags(&w, 1u) == 2u);

        memset(shop, 0, sizeof(shop));
        assert(RomShopHasStock(shop, 4u) == 0u);
        assert(RomShopAddStockEntry(shop, 4u, &item1) == 1u && RomShopHasStock(shop, 4u) == 1u);
        assert(RomShopAddStockEntry(shop, 4u, &item2) == 1u && shop[0].qty == 255u && shop[1].type == 0u);
    }

    /* 0x0801881D & 0x080F5924..0x080F5F50 core_drop_rom.c (post-battle drop tables) */
    {
        u16 row[20];
        struct RomRewardDrop d;
        u32 i;

        assert(RomRewardBustingTableByte(4u, 7u) == 0x00u && RomRewardBustingTableByte(4u, 8u) == 0x04u);
        assert(RomRewardBustingTableByte(9u, 14u) == 0x0Cu && RomRewardBustingTableByte(9u, 15u) == 0x10u);
        assert(RomRewardBustingTableByte(11u, 0u) == 0x10u);

        /* HP <= (800>>3)*3 = 300 adds +0x14; S-rank (11) mode 0 rng bit8=1 -> 0x10 + 2 + 0x14 = 0x26 */
        assert(RomRewardPickBustingOffset(11u, 300u, 800u, 0u, 0x00000100u) == 0x26u);
        assert(RomRewardPickBustingOffset(11u, 301u, 800u, 0u, 0x00000000u) == 0x10u);
        assert(RomRewardPickBustingOffset(11u, 800u, 800u, 2u, 0x00000000u) == 0x12u);

        for (i = 0u; i < 20u; ++i) row[i] = 0x4032u; /* 50z */
        assert(RomRewardRowKindMask(row) == 0x02u);
        row[19] = 0x3430u; /* chip 0x30 code 0x1A (*) */
        assert(RomRewardRowKindMask(row) == 0x03u);

        d = RomRewardDecodeEntry(0x3430u);
        assert(d.kind == ROM_REWARD_CHIP && d.value == 0x30u && d.code == 0x1Au);
        d = RomRewardDecodeEntry(0x4064u);
        assert(d.kind == ROM_REWARD_ZENNY && d.value == 100u);

        /* Boss 0x83 (idx 0): Evil karma (469) -> DS drop row 0x100; Normal karma (500) -> baseRow */
        assert(RomRewardRowForEncounter(5u, 0x83u, 469u, 0u, 0u) == 0x100u);
        assert(RomRewardRowForEncounter(5u, 0x83u, 500u, 0u, 0u) == 5u);
        assert(RomRewardRowForEncounter(5u, 0x83u, 500u, 1u, 0u) == 0x100u);
    }

    /* 0x0802D410..0x0802D730 core_inventory_rom.c (items, SubMemory, RegMem, HubBatch MaxHP) */
    {
        struct RomInventoryState inv;
        u16 curHp = 800u;
        u8 v99 = 95u;

        RomInventoryInit(&inv);
        assert(RomInventoryGetItem(&inv, 0xA5u, 1u) == 4u);
        assert(RomInventoryGetItem(&inv, 0xA5u, 0u) == 0u); /* tampered */

        /* SubChip 0xB0 capped by SubMemory (4) */
        assert(RomInventoryAddItem(&inv, 0xB0u, 6u) == 2u && inv.items[0xB0u] == 4u);
        assert(RomInventoryAddItem(&inv, 0xB0u, 1u) == 1u);
        assert(RomInventorySubItem(&inv, 0xB0u, 2u) == 0u && inv.items[0xB0u] == 2u);
        assert(RomInventorySubItem(&inv, 0xB0u, 5u) == 2u && inv.items[0xB0u] == 2u);

        /* NaviCust program >= 0xC0 capped at 9 */
        assert(RomInventorySetItem(&inv, 0xC5u, 12u) == 2u && inv.items[0xC5u] == 9u);

        /* RegMem = RegUP1 + 2*RegUP2 + 3*RegUP3 */
        RomInventoryAddItem(&inv, 0xA2u, 2u);
        RomInventoryAddItem(&inv, 0xA3u, 3u);
        RomInventoryAddItem(&inv, 0xA4u, 4u);
        assert(inv.regMem == 20u);

        /* HubBatch halves baseMaxHp (800 -> 400) + 150 NaviCust HP = 550, clamps curHp */
        assert(RomInventoryRecomputeMaxHp(800u, 1u, 150u, &curHp) == 550u && curHp == 550u);
        assert(RomInventoryRecomputeMaxHp(1u, 1u, 0u, 0) == 1u); /* min 1 */

        assert(RomInventoryAddCap99(&v99, 10u) == 2u && v99 == 99u);
        assert(RomInventoryAddCap99(&v99, 1u) == 1u);
    }

    /* 0x08001E7C, 0x08002678, 0x080060A4 core_hblank_rom.c */
    {
        struct RomHBlankDma hdma;
        struct RomDisplayCallbacks dcb;
        struct RomWindowBoxOut wb;
        u32 cbCount = 0u;

        RomHBlankDmaSet(&hdma, 0x02009440u, 0x04000052u, 1u, 0xA2600001u);
        assert(hdma.flags == 1u && hdma.count == 1u && hdma.controlHi == 0xA260u);
        assert(hdma.srcAddr == 0x02009440u && hdma.dstReg == 0x04000052u);
        RomHBlankDmaStop(&hdma);
        assert(hdma.flags == 0x80u);

        RomDisplayCallbacksSet(&dcb, hblank_test_cb, hblank_test_cb, 0, &cbCount);
        RomDisplayRunHBlankPrep(&dcb);
        RomDisplayRunFadeUpdate(&dcb);
        assert(cbCount == 2u);
        RomDisplayCallbacksReset(&dcb);
        RomDisplayRunHBlankPrep(&dcb);
        assert(cbCount == 2u);

        /* Centered 80x40 window at (120, 80) -> [80,160] x [60,100], hofs=-80, vofs=-60 */
        RomComputeCenteredWindowBox(120, 80, 80u, 40u, &wb);
        assert(wb.winLeft == 80u && wb.winRight == 160u && wb.winTop == 60u && wb.winBottom == 100u);
        assert(wb.bgHofs == (u16)(-80) && wb.bgVofs == (u16)(-60));

        /* Off-screen clamp at (10, 150) with 40x40 -> left=0, right=30, top=130, bottom=160 */
        RomComputeCenteredWindowBox(10, 150, 40u, 40u, &wb);
        assert(wb.winLeft == 0u && wb.winRight == 30u && wb.winTop == 130u && wb.winBottom == 160u);
    }

    /* 0x08024FFC..0x080251D6 & 0x0804DFC8..0x0804E040 core_number_trader_rom.c */
    {
        struct RomEventFlags ef;
        u8 logBuf[0x80];
        u32 logCount = 0u;
        const u8 digitsOk[8]  = { 1, 2, 3, 4, 5, 6, 7, 8 };
        const u8 digitsBad[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
        struct RomNumberTraderEntry tbl[2];
        struct RomNumberTraderResult res;
        u32 i;

        RomEventFlagsClearAll(&ef);
        RomEventFlagSetRange(&ef, 0x17u, 6u); /* RS 6 DoubleSouls */
        assert(RomEventFlagTestRangeAll(&ef, 0x17u, 6u) == 1u);
        RomEventFlagToggle(&ef, 0x19u);
        assert(RomEventFlagTestRangeAll(&ef, 0x17u, 6u) == 0u);
        RomEventFlagToggleRange(&ef, 0x19u, 1u);
        assert(RomEventFlagTestRangeAll(&ef, 0x17u, 6u) == 1u);
        RomEventFlagClearRange(&ef, 0x17u, 6u);
        assert(RomEventFlagTest(&ef, 0x17u) == 0u);

        memset(logBuf, 0x80, sizeof(logBuf));
        RomEventFlagSetLogged15C0(&ef, 0x15C5u, logBuf, &logCount);
        assert(RomEventFlagTest(&ef, 0x15C5u) == 1u && RomEventFlagTest(&ef, 0x1645u) == 1u);
        assert(logCount == 1u && logBuf[0] == 5u);

        tbl[0].kind = 1u; tbl[0].param = 2u; tbl[0].rewardId = 0x0055u;
        for (i = 0u; i < 8u; ++i) tbl[0].encodedCode[i] = RomNumberTraderEncodeDigit(digitsOk[i]);
        tbl[1].kind = 0xFFu;

        assert(RomNumberTraderCheckCode(&ef, digitsBad, tbl, &res) == 0u);
        assert(RomNumberTraderCheckCode(&ef, digitsOk, tbl, &res) == 1u);
        assert(res.kind == 1u && res.param == 2u && res.rewardId == 0x0055u && res.flagId == 0x1EC0u);
        assert(RomEventFlagTest(&ef, 0x1EC0u) == 1u);
        assert(RomNumberTraderCheckCode(&ef, digitsOk, tbl, &res) == 2u); /* already used */
    }

    /* core_library_rom.c: GetLibraryCount{Standard,Mega,Giga,Secret,PA} & GetCompletionStars */
    {
        struct RomEventFlags ef;
        struct RomLibraryChipMeta chips[240];
        struct RomCompletionStars stars;
        const u16 rsSouls[7] = { 0x17u, 0x18u, 0x19u, 0x1Au, 0x1Bu, 0x1Cu, 0u };
        u32 i;

        RomEventFlagsClearAll(&ef);
        memset(chips, 0, sizeof(chips));
        /* 150 Standard chips (0..149) */
        for (i = 0u; i < 150u; i++) {
            chips[i].chipClass = 0u;
            chips[i].flags09 = 0x40u;
            RomLibraryMarkChip(&ef, (u16)i);
        }
        /* 60 RS Mega chips (150..209), plus 1 BM-only Mega chip (210) excluded in RS */
        for (i = 150u; i < 210u; i++) {
            chips[i].chipClass = 1u;
            chips[i].flags09 = 0x40u;
            RomLibraryMarkChip(&ef, (u16)i);
        }
        chips[210].chipClass = 1u;
        chips[210].flags09 = 0x40u;
        chips[210].flags16 = 0x08u; /* BM-only */
        RomLibraryMarkChip(&ef, 210u);
        /* 5 Giga chips (211..215) */
        for (i = 211u; i < 216u; i++) {
            chips[i].chipClass = 2u;
            chips[i].flags09 = 0x40u;
            RomLibraryMarkChip(&ef, (u16)i);
        }
        /* 2 Secret chips (216..217) + 1 unlisted e-Reader chip (218: Duo) */
        chips[216].chipClass = 1u; chips[216].flags09 = 0x40u; chips[216].flags16 = 0x01u;
        chips[217].chipClass = 2u; chips[217].flags09 = 0x40u; chips[217].flags16 = 0x01u;
        chips[218].chipClass = 2u; chips[218].flags09 = 0x00u; /* unlisted */
        RomLibraryMarkChip(&ef, 216u);
        RomLibraryMarkChip(&ef, 217u);
        RomLibraryMarkChip(&ef, 218u);

        assert(RomLibraryHasChip(&ef, 218u) == 1u);
        assert(RomLibraryCountStandard(&ef, chips, 240u) == 150u);
        assert(RomLibraryCountMega(&ef, chips, 240u, 0u) == 60u); /* RS skips 210 */
        assert(RomLibraryCountMega(&ef, chips, 240u, 1u) == 61u); /* BM includes 210 */
        assert(RomLibraryCountGiga(&ef, chips, 240u, 0u) == 5u);  /* skips unlisted 218 */
        assert(RomLibraryCountSecret(&ef, chips, 240u) == 2u);

        /* Mark 30 PAs + Story clear + 6 RS Souls + BassXX -> all 7 stars */
        RomEventFlagSetRange(&ef, 0x1800u, 30u);
        assert(RomLibraryCountPA(&ef) == 30u);
        RomEventFlagSet(&ef, 0x0500u);
        RomEventFlagSetRange(&ef, 0x17u, 6u);
        RomEventFlagSet(&ef, 0x006Fu);

        RomGetCompletionStars(&ef, chips, 240u, 0u, rsSouls, 6u, &stars);
        assert(stars.count == 7u && stars.mask == 0xFEu);

        /* Exact equality check: in BM (Mega == 61 != 60), Mega star is NOT awarded */
        RomGetCompletionStars(&ef, chips, 240u, 1u, rsSouls, 6u, &stars);
        assert(stars.count == 6u && stars.mask == 0xEEu);
    }

    /* core_folder_rom.c: Regular-chip rotate/restore, pack backup/deduct, UI commit */
    {
        u16 folders[3][30];
        u8 regSlots[3] = { 4u, 0xFFu, 2u };
        u8 pack[320][12];
        u8 backup[320][12];
        u8 codes[8][4];
        u8 uiEntries[30][0x20];
        u32 i;

        memset(folders, 0, sizeof(folders));
        memset(pack, 0, sizeof(pack));
        memset(backup, 0, sizeof(backup));
        memset(codes, 0xFF, sizeof(codes));
        memset(uiEntries, 0, sizeof(uiEntries));

        for (i = 0u; i < 30u; i++) {
            folders[0][i] = (u16)(100u + i);
            folders[1][i] = (u16)(200u + i);
            folders[2][i] = (u16)(300u + i);
        }
        RomFoldersPromoteAllRegularChips(folders, regSlots);
        /* Folder 0: index 4 moved to 0, 0..3 shifted right */
        assert(folders[0][0] == 104u && folders[0][1] == 100u && folders[0][4] == 103u && folders[0][5] == 105u);
        /* Folder 1: 0xFF unchanged */
        assert(folders[1][0] == 200u);
        /* Folder 2: index 2 moved to 0 */
        assert(folders[2][0] == 302u && folders[2][1] == 300u && folders[2][2] == 301u);

        RomFoldersRestoreAllRegularChips(folders, regSlots);
        for (i = 0u; i < 30u; i++) {
            assert(folders[0][i] == (u16)(100u + i));
            assert(folders[2][i] == (u16)(300u + i));
        }

        /* Pack backup + deduct across 1 folder */
        codes[5][0] = 0u; /* A */
        codes[5][1] = 2u; /* C */
        pack[5][0] = 4u;
        pack[5][1] = 3u;
        memset(folders[0], 0, sizeof(folders[0]));
        folders[0][0] = (u16)(5u | (0u << 9)); /* chip 5 code A */
        folders[0][1] = (u16)(5u | (2u << 9)); /* chip 5 code C */
        folders[0][2] = (u16)(5u | (0u << 9)); /* chip 5 code A */
        RomFolderBackupAndDeductPack(pack, backup, folders[0], 1u, codes, 8u);
        assert(backup[5][0] == 4u && backup[5][1] == 3u);
        assert(pack[5][0] == 2u && pack[5][1] == 2u);

        /* UI commit: 0x20-byte stride u16 copy */
        for (i = 0u; i < 30u; i++) {
            u16 v = (u16)(0x0200u + i);
            uiEntries[i][0] = (u8)(v & 0xFFu);
            uiEntries[i][1] = (u8)(v >> 8);
        }
        RomFolderCommitFromUiEntries(folders[1], uiEntries);
        assert(folders[1][0] == 0x0200u && folders[1][29] == 0x021Du);
    }

    /* core_sram_save_rom.c: Save checksum, magic & SystemBlock (0x08048960..0x08048A5A) */
    {
        static u8 saveImg[0x73D2];
        u8 sysBlock[0x1C];
        u8 sramSys[0x1C];
        struct RomEventFlags ef;
        const u8 magic[20] = {
            'M','M','B','N','4','_','S','A','V','E',
            '_','T','E','S','T','_','2','0','2','6'
        };
        u32 csumRs;

        memset(saveImg, 0, sizeof(saveImg));
        saveImg[0] = 0x10u;
        saveImg[0x100] = 0x25u;
        RomSramWriteSaveMagic(saveImg, 0x2184u, magic);
        assert(RomSramVerifySaveMagic(saveImg, 0x2184u, magic) == 0u);
        csumRs = RomSramComputeSaveChecksum(saveImg, 0x2164u, 0u);
        assert(csumRs != 0u);
        assert(RomSramVerifySaveChecksum(saveImg, 0x2164u, 0u) == 0u);
        /* Re-store checksum and verify BM key rejects RS checksum */
        RomSramComputeSaveChecksum(saveImg, 0x2164u, 0u);
        assert(RomSramVerifySaveChecksum(saveImg, 0x2164u, 1u) == 1u);

        /* SystemBlock round-trip & flag 0x1188 */
        RomEventFlagsClearAll(&ef);
        memset(sysBlock, 0, sizeof(sysBlock));
        memset(sramSys, 0, sizeof(sramSys));
        sysBlock[0x18] = 0x77u;
        sysBlock[0x1B] = 0x01u;
        assert(RomSramSaveSystemBlock(sysBlock, sramSys, &ef, magic) == 0u);
        assert(RomEventFlagTest(&ef, 0x1188u) == 1u);

        memset(sysBlock, 0, sizeof(sysBlock));
        assert(RomSramLoadSystemBlock(sysBlock, sramSys, &ef, magic) == 0u);
        assert(sysBlock[0x18] == 0x77u && RomEventFlagTest(&ef, 0x1188u) == 1u);

        /* Corrupt 1 byte in SRAM -> load fails and clears flag 0x1188 */
        sramSys[0x19] ^= 0xFFu;
        assert(RomSramLoadSystemBlock(sysBlock, sramSys, &ef, magic) == 1u);
        assert(RomEventFlagTest(&ef, 0x1188u) == 0u);
    }

    /* core_toolkit_rom.c: InitToolkit, RelocateSaveBlock & RebuildSavePointers */
    {
        static u8 region[0x3EEC];
        u32 fixedAddrs[16];
        void *ptrs[23];
        u32 shift = 0x20u;
        u32 newShift;

        RomToolkitInitFixedAddrs(fixedAddrs);
        assert(fixedAddrs[0] == 0x0200A7E0u && fixedAddrs[15] == 0x02001460u);
        assert(RomToolkitSaveSlotOffset(0u) == 0x0000u && RomToolkitSaveSlotOffset(22u) == 0x3CE8u);

        memset(region, 0, sizeof(region));
        RomToolkitRebuildSavePointers(region, shift, ptrs);
        ((u8 *)ptrs[0])[0] = 0xAAu;
        ((u8 *)ptrs[22])[0] = 0x55u;

        /* Overlapping relocation from 0x20 -> 0x144 (0xFFFF0147 & 0x1FC == 0x144) */
        newShift = RomToolkitRelocateSaveBlock(region, &shift, 0xFFFF0147u, ptrs);
        assert(newShift == 0x144u && shift == 0x144u);
        assert(((u8 *)ptrs[0])[0] == 0xAAu);
        assert(((u8 *)ptrs[22])[0] == 0x55u);
    }

    /* core_battle_deck_rom.c: BN4_BATTLE_DECK init/shuffle, top-15 Giga check, col count, bg scale */
    {
        u16 folder[30];
        u16 deck[30];
        u8 classes[64];
        u32 rng = 0x12345678u;
        u8 hasReg = 0u;
        u32 attempts;
        u8 cols[4] = { 1u, 3u, 5u, 2u };
        u8 act[4] = { 1u, 1u, 1u, 0u };
        u32 i;

        memset(classes, 0, sizeof(classes));
        classes[50] = 2u; /* Giga chip */
        for (i = 0u; i < 30u; i++) {
            folder[i] = (u16)(1u + i);
        }
        folder[0] = 42u; /* Regular chip at slot 0 */
        folder[29] = 50u;

        attempts = RomBattleDeckInitAndShuffle(deck, folder, 1u, 0u, classes, 64u, &rng, &hasReg);
        assert(attempts >= 1u && attempts <= 2u);
        assert(hasReg == 1u && deck[0] == 42u);

        /* Count actors in cols [1..3]: idx 0 (col 1) and idx 1 (col 3), idx 3 inactive */
        assert(RomBattleCountActorsInColRange(cols, act, 4u, 1u, 3u) == 2u);

        /* Side input bits */
        assert(RomBattleCheckFleeOrPauseInput(0u, 0x0080u) == 1u);
        assert(RomBattleCheckFleeOrPauseInput(1u, 0x0040u) == 8u);
        assert(RomBattleCheckFleeOrPauseInput(0u, 0x0000u) == 0u);

        /* Background scaling by playthrough * 0x3C (clamped at playthrough 2, 0xFF) */
        assert(RomBattleGetBackgroundOrMode(0x10u, 0x00u, 0u) == 0x10u);
        assert(RomBattleGetBackgroundOrMode(0x10u, 0x00u, 1u) == 0x4Cu);
        assert(RomBattleGetBackgroundOrMode(0x10u, 0x00u, 5u) == 0x88u);
        assert(RomBattleGetBackgroundOrMode(0x10u, 0x80u, 2u) == 0x10u);
    }

    /* core_fade_rom.c: 2-channel ScreenFade (0x08005AFC..0x08005C34) */
    {
        struct RomScreenFadeState st;
        struct RomScreenFadeDesc descOut = { 0xFFFFFFFFu, 0xFFFFFFFFu, 0u, 0u, 2u, 16u };
        struct RomScreenFadeDesc descIn  = { 0xFFFFFFFFu, 0xFFFFFFFFu, 0u, 0u, 2u, 0u };
        u16 gray = 0u;

        RomScreenFadeClearAll(&st);
        assert(RomScreenFadeIsBusy(&st, 0u) == 0u);

        /* Fade out to alpha 16 (Q4 = 0x100) with speed 0x80 (2 steps) */
        RomScreenFadeStart(&st, 0u, 4u, 0x80u, &descOut);
        assert(RomScreenFadeIsBusy(&st, 0u) == 1u && st.ch[0].targetAlpha == 0x100u);
        assert(RomScreenFadeStepOut(&st, 0u, &gray) == 1u);
        assert(st.ch[0].alpha == 0x80u && gray == (8u | (8u << 5) | (8u << 10)));
        assert(RomScreenFadeStepOut(&st, 0u, &gray) == 0u);
        assert(st.ch[0].alpha == 0x100u && RomScreenFadeIsBusy(&st, 0u) == 0u);

        /* Fade in from 0x100 down to 0 with speed 0xFF (-> 0x100) */
        RomScreenFadeStart(&st, 0u, 0u, 0xFFu, &descIn);
        assert(st.ch[0].step == 0x100u && RomScreenFadeIsBusy(&st, 0u) == 1u);
        st.ch[0].alpha = 0x100u;
        assert(RomScreenFadeStepIn(&st, 0u, &gray) == 1u && st.ch[0].alpha == 0x100u); /* 1st tick sets started=1 */
        assert(RomScreenFadeStepIn(&st, 0u, &gray) == 1u && st.ch[0].alpha == 0x000u);
        assert(RomScreenFadeStepIn(&st, 0u, &gray) == 0u && RomScreenFadeIsBusy(&st, 0u) == 0u);
    }

    /* core_camera_rom.c: BN4_CAMERA_SHAKE & BN4_APPEAR_BITS */
    {
        struct RomCameraShakeState cam;
        u32 rng = 0xA338244Fu;
        u32 appear = 0u;

        memset(&cam, 0, sizeof(cam));
        cam.baseX = 0x00500000;
        cam.baseY = 0x00300000;
        cam.baseZ = 0x00100000;
        RomCameraShakeSet(&cam, 2u, 2u);
        assert(cam.shakeStrength == 2u && cam.shakeFrames == 2u);

        /* Paused in battle suppresses shake and resets output to base */
        RomCameraShakeStep(&cam, 1u, 0u, 1u, 0u, &rng);
        assert(cam.shakeFrames == 2u && cam.outX == cam.baseX && cam.mirrorDeltaX == 0);

        /* Unpaused with flipX=1 decrements frames and sets mirrorDeltaX = -2*dx */
        RomCameraShakeStep(&cam, 1u, 0u, 0u, 1u, &rng);
        assert(cam.shakeFrames == 1u && cam.outZ == cam.baseZ);
        assert(cam.mirrorDeltaX == -(cam.outX - cam.baseX) * 2);

        /* Appear bits */
        RomAppearBitsWrite(&appear, 0x01u);
        RomAppearBitsSet(&appear, 0x02u);
        assert(RomAppearBitsGet(&appear) == 0x03u);
        RomAppearBitsClear(&appear, 0x01u);
        assert(RomAppearBitsGet(&appear) == 0x02u);
    }

    /* core_battle_coll_rom.c: BattleColl helpers & BN4_ID_RAISE (0x0800AFBC..0x0800B0F4) */
    {
        struct RomBattleCollData cd;

        memset(&cd, 0, sizeof(cd));
        /* Counter blocked for player + thunderDerived + battleKind < 0x46 */
        RomBattleCollSetCounter(&cd, 0u, 1u, 0x44u, 0x10u);
        assert(cd.counterByte == 0u);
        RomBattleCollSetCounter(&cd, 0u, 1u, 0x46u, 0x10u);
        assert(cd.counterByte == 0x10u);

        RomBattleCollSetGuardTimer(&cd, 90u);
        assert(cd.guardTimer1C == 90u && (cd.statusBits & 0x08u) != 0u);
        RomBattleCollClearGuardTimer(&cd);
        assert(cd.guardTimer1C == 0u && (cd.statusBits & 0x08u) == 0u);

        cd.statusBits2 = 0xFFFFu;
        cd.timer28 = 5u; cd.timer34 = 9u;
        RomBattleCollClearTimers(&cd, 0u);
        assert(cd.timer28 == 0u && cd.timer34 == 9u && (cd.statusBits2 & 0x1FEu) == 0u);
        RomBattleCollClearTimers(&cd, 1u);
        assert(cd.timer34 == 0u);

        cd.hitsWord54 = 0x40u;
        cd.statusBits2 = 0x06u;
        assert(RomBattleCollCheckStunHit(&cd) == 1u);
        assert(cd.stunTimer0F == 0x12u && cd.statusBits2 == 0x8000u);

        assert(RomBattleCollCheckOppositeFlag(1u, 0u, 1u, 0x2000u) == 0u);
        assert(RomBattleCollCheckOppositeFlag(0u, 0u, 1u, 0x2000u) == 1u);

        /* BN4_ID_RAISE: virus tier 0 + pt 2 -> +4; boss tier 0 + pt 2 -> +2; flag 0x80 skips */
        assert(RomBattleIdRaise(0x01u, 0u, 0x00u, 2u) == 0x05u);
        assert(RomBattleIdRaise(0x01u, 4u, 0x00u, 2u) == 0x02u); /* headroom 1 */
        assert(RomBattleIdRaise(0x84u, 0u, 0x00u, 2u) == 0x86u);
        assert(RomBattleIdRaise(0x84u, 0u, 0x80u, 2u) == 0x84u);
    }

    /* core_battle_fx_rom.c: JitterXZ, RelDirMask, PausedBlink & HP-bug drain */
    {
        s32 x = 0x00200000;
        s32 z = 0x00100000;
        u32 rng = 0xA338244Fu;
        u8 flags = 0x02u;
        u16 hp = 3u;
        u8 timer = 0u;

        RomBattleJitterXZ(0x0Fu, &x, &z, &rng);
        assert(x >= 0x00190000 && x <= 0x00280000);
        assert(z >= 0x00090000 && z <= 0x00180000);

        assert(RomBattleRelDirMask(5, 2, 3, 4) == (8u | 1u));
        assert(RomBattleRelDirMask(2, 4, 5, 2) == (4u | 2u));
        assert(RomBattleRelDirMask(3, 3, 3, 3) == 0u);

        RomBattlePausedBlink(&flags, 0x20u, 0u, 0u);
        assert((flags & 0x02u) == 0u);
        RomBattlePausedBlink(&flags, 0x20u, 1u, 0u);
        assert((flags & 0x02u) != 0u);

        assert(RomBattleHpBugDrainStep(&hp, &timer, 2u, 0u) == 0u && hp == 3u && timer == 1u);
        assert(RomBattleHpBugDrainStep(&hp, &timer, 2u, 0u) == 1u && hp == 2u && timer == 0u);
        assert(RomBattleHpBugDrainStep(&hp, &timer, 1u, 0u) == 1u && hp == 1u);
        assert(RomBattleHpBugDrainStep(&hp, &timer, 1u, 0u) == 0u && hp == 1u); /* stops at 1 HP */
    }

    /* core_battle_coord_rom.c: Panel <-> World Q16.16 round-trip & SideFacingDir */
    {
        s32 wx = 0, wy = 0;
        s32 col = 0, row = 0;
        u8 px = 0u, py = 0u;
        s8 c, r;

        for (c = 1; c <= 6; c++) {
            for (r = 1; r <= 3; r++) {
                RomBattlePanelToWorld(c, r, &wx, &wy);
                RomBattleWorldToPanel(wx, wy, &col, &row);
                assert(col == (s32)c && row == (s32)r);
            }
        }
        RomBattleActorSyncWorldFromPanel(2, 2, &wx, &wy);
        assert(wx == -(60 << 16) && wy == (28 << 16));
        RomBattleActorSyncPanelFromWorld(wx, wy, &px, &py);
        assert(px == 2u && py == 2u);
        assert(RomBattleSideFacingDir(0u) == 1 && RomBattleSideFacingDir(1u) == -1);
    }

    /* core_knockback_rom.c: Panel push checks & BattleResolveKnockback */
    {
        u32 pflags[3][6];
        struct RomKnockbackVec kv;

        memset(pflags, 0, sizeof(pflags));
        pflags[1][2] = 0x00000010u; /* valid floor */
        pflags[1][3] = 0x00000090u; /* floor + broken/hole bit 0x80 */
        assert(RomPanelCanPushTarget(pflags, 3, 2) == 1u);
        assert(RomPanelCanPushTarget(pflags, 4, 2) == 0u);
        assert(RomPanelCanPushTargetAir(pflags, 4, 2) == 1u); /* air ignores 0x80 */
        assert(RomPanelCanPushTargetStrict(pflags, 3, 2) == 1u);
        assert(RomPanelCanPushTarget(pflags, 0, 2) == 0u); /* OOB */

        /* Wind right (bit 2 = 0x04) with right-side force 0x51000000 -> (+1, 0, 6) */
        RomBattleResolveKnockback(0x01000000u, 0u, 0x04u, &kv);
        assert(kv.dx == 1 && kv.dy == 0 && kv.maxDist == 6u);

        /* Same bit with no 0x51000000 -> flipped sign (-1, 0, 6) */
        RomBattleResolveKnockback(0u, 0u, 0x04u, &kv);
        assert(kv.dx == -1 && kv.dy == 0 && kv.maxDist == 6u);

        /* Opposing forces (0x51000000 & 0xA2000000 both set) cancel to (0, 0, 0) */
        RomBattleResolveKnockback(0x01000000u, 0x02000000u, 0x04u, &kv);
        assert(kv.dx == 0 && kv.dy == 0 && kv.maxDist == 0u);
    }

    /* core_soul_bonus_rom.c: BN4_FIND_PLAYER & DoubleSoul chip bonus flags */
    {
        int p0 = 1, e1 = 2, e2 = 3;
        void *opps[3] = { NULL, &e1, &e2 };
        u16 t18 = 0u;
        u32 sb = 0u;
        u32 cnt = 0u;

        assert(RomBattleFindPlayer(0u, 0u, &p0, opps) == &p0);
        assert(RomBattleFindPlayer(1u, 0u, &p0, opps) == &e1);
        opps[1] = NULL; opps[2] = NULL;
        assert(RomBattleFindPlayer(1u, 0u, &p0, opps) == NULL);

        assert(RomSoulChipSpecialBonus(0x0Bu, 9u) == 0x8000u);  /* ThunderSoul */
        assert(RomSoulChipSpecialBonus(1u, 11u) == 0x8000u);    /* MetalSoul */
        assert(RomSoulChipSpecialBonus(6u, 7u) == 0x8000u);     /* AquaSoul */
        assert(RomSoulChipSpecialBonus(6u, 1u) == 0u);

        assert(RomSoulProtoSwordBonus(2u, 0x02u, 6u) == 0x4000u);
        assert(RomSoulProtoSwordBonus(2u, 0x03u, 6u) == 0u);    /* bit 0 set blocks */

        assert(RomBattleApplyAutoBarrier3(0x0Fu, &t18, &sb) == 1u && t18 == 3u && sb == 2u);
        RomBattleIncSoulCounter(&cnt);
        assert(cnt == 1u);
        RomBattleResetSoulCounter(&cnt);
        assert(cnt == 0u);
    }

    /* core_battle_hp_rom.c: AddHP, SumHitSlots, HolyPanel ceil-half & BN4_HIT_TAKEN */
    {
        u16 hp = 80u;
        u16 slots[5] = { 15u, 20u, 0u, 5u, 1u };
        u16 tot = 0u;
        s16 actorHp = 50;
        u8 flash = 0u;

        assert(RomBattleActorAddHP(&hp, 100u, 35u) == 100u && hp == 100u);
        assert(RomBattleSumHitSlots(slots, &tot) == 41u && tot == 41u);
        /* Holy Panel (9): ceil-half each slot: 8 + 10 + 0 + 3 + 1 = 22 */
        assert(RomBattleSumHitSlotsHolyPanel(slots, 9u, &tot) == 22u && tot == 22u);
        assert(slots[0] == 8u && slots[4] == 1u);

        assert(RomBattleHitTaken(&actorHp, slots, 1u, &flash, &tot) == 1 && actorHp == 50 && flash == 1u);
        assert(RomBattleHitTaken(&actorHp, slots, 0u, &flash, &tot) == 0 && actorHp == 28 && flash == 1u);
        assert(RomBattleHitTaken(&actorHp, slots, 0u, &flash, &tot) == 0 && actorHp == 6);
        assert(RomBattleHitTaken(&actorHp, slots, 0u, &flash, &tot) == -1 && actorHp == -16);
    }

    /* core_panel_grid_rom.c: 8x5 padded grid pointer/flags/snapshot (0x08009A38..0x0800A3D8) */
    {
        struct RomPanelGridCell grid[40];
        u8 types[40];
        u8 owners[40];
        struct RomPanelGridCell *p;

        memset(grid, 0, sizeof(grid));
        assert(RomPanelGridGetPtr(grid, 0, 1) == NULL);
        assert(RomPanelGridGetPtr(grid, 7, 1) == NULL);
        assert(RomPanelGridGetPtr(grid, 1, 4) == NULL);
        p = RomPanelGridGetPtr(grid, 3, 2);
        assert(p == &grid[(2u << 3) + 3u]);
        p->type = 9u;
        p->owner = 1u;

        RomPanelGridWriteFlags(grid, 3, 2, 0x10u);
        RomPanelGridSetFlags(grid, 3, 2, 0x40u);
        assert(RomPanelGridGetFlags(grid, 3, 2) == 0x50u);
        RomPanelGridClearFlags(grid, 3, 2, 0x10u);
        assert(RomPanelGridGetFlags(grid, 3, 2) == 0x40u);
        assert(RomPanelGridGetFlags(grid, 0, 0) == 0u);

        RomPanelGridSnapshotTypesAndOwners(grid, types, owners);
        assert(types[(2u << 3) + 3u] == 9u && owners[(2u << 3) + 3u] == 1u);
    }

    /* core_area_revert_rom.c: AreaGrab column reversion & 90-frame blink */
    {
        struct RomPanelGridCell grid[40];
        struct RomAreaColTimer timers[6];
        u8 dispOwners[40];
        s32 col, row;

        memset(grid, 0, sizeof(grid));
        memset(timers, 0, sizeof(timers));
        memset(dispOwners, 0, sizeof(dispOwners));

        /* Initialize default owners, then steal col 4 for player (owner=0) with timer=2 */
        for (row = 1; row <= 3; row++) {
            for (col = 1; col <= 6; col++) {
                RomPanelGridGetPtr(grid, col, row)->owner = RomAreaDefaultOwnerForCol(col);
            }
            RomPanelGridGetPtr(grid, 4, row)->owner = 0u;
        }
        timers[3].stealTimer = 2u; /* col 4 */

        /* Tick 1: timer 2 -> 1 (not expired, stays stolen) */
        assert(RomBattleAreaRevertStep(grid, timers, dispOwners) == 0u);
        assert(timers[3].stealTimer == 1u && RomPanelGridGetPtr(grid, 4, 2)->owner == 0u);

        /* Tick 2: timer 1 -> 0, unblocked -> all 3 panels in col 4 revert to enemy (1) */
        assert(RomBattleAreaRevertStep(grid, timers, dispOwners) == 3u);
        assert(RomPanelGridGetPtr(grid, 4, 2)->owner == 1u);
    }

    /* core_panel_mut_rom.c: BreakOrCrack, Poison, Highlight, SetType, SetOwner, ArmStealTimer */
    {
        struct RomPanelGridCell grid[40];
        struct RomAreaColTimer timers[6];
        u8 hi[40];
        struct RomPanelGridCell *p;

        memset(grid, 0, sizeof(grid));
        memset(timers, 0, sizeof(timers));
        memset(hi, 0, sizeof(hi));
        p = RomPanelGridGetPtr(grid, 2, 2);
        p->type = 2u;
        p->flags = 0x00020010u; /* Metal floor */

        assert(RomPanelBreakOrCrack(grid, 2, 2, 1u) == 0u); /* Metal blocks when respectMetal=1 */
        assert(RomPanelBreakOrCrack(grid, 2, 2, 0u) == 1u && p->type == 3u); /* 0x20000 in 0x0F8A0080 -> Cracked */
        p->flags = 0x00000010u;
        assert(RomPanelBreakOrCrack(grid, 2, 2, 1u) == 1u && p->type == 1u); /* unoccupied floor -> Broken */

        p->type = 2u;
        p->flags = 0x00000010u;
        assert(RomPanelMakePoison(grid, 2, 2) == 1u && p->type == 4u && (p->flags & 0x114u) == 0x114u);
        assert(RomPanelSetTypeIfNormal(grid, 2, 2, 7u) == 0u); /* not Normal */
        assert(RomPanelSetType(grid, 2, 2, 7u) == 1u && p->type == 7u && p->rest[10] == 0xBEu);
        assert(RomPanelSetOwner(grid, 2, 2, 1u) == 1u && p->owner == 1u);

        RomPanelHighlight(hi, 2, 2);
        assert(hi[(2u << 3) + 2u] == 1u);
        RomAreaArmColStealTimer(timers, 4);
        assert(timers[3].stealTimer == 1800u);
    }

    /* core_battle_pause_rom.c: DrawCmdQueue, BN4_PAUSE_BYTE & START poll */
    {
        struct RomDrawCmdQueue q;
        u8 pauseByte = 0u;
        u16 inp[2] = { 0u, 0x0008u };

        RomDrawCmdQueueClear(&q);
        assert(q.count == 0u);
        assert(RomDrawCmdQueuePush(&q, 1u, 2u, 3u, 4u) == 1u && q.count == 1u);
        assert(q.entries[0].w[0] == 1u && q.entries[0].w[3] == 4u);

        RomBattlePauseSet(&pauseByte);
        assert(RomBattlePauseGet(&pauseByte) == 1u);
        RomBattlePauseClear(&pauseByte);
        assert(RomBattlePauseGet(&pauseByte) == 0u);

        assert(RomBattleSidePressedStart(0u, inp) == 0u);
        assert(RomBattleSidePressedStart(1u, inp) == 1u);
        assert(RomBattlePollPauseTrigger(0u, 0u, inp) == 1u);
        assert(RomBattlePollPauseTrigger(1u, 0u, inp) == 0xFFu);
        assert(RomBattlePollPauseTrigger(0u, 1u, inp) == 0xFFu);
        inp[0] = 0x0008u;
        assert(RomBattlePollPauseTrigger(0u, 0u, inp) == 0u); /* P1 priority */
    }

    /* core_chip_limit_rom.c: Mega/Giga battle limit & queued-chip sanitizer */
    {
        u16 qid = 0x0100u;

        /* Mega chip within limit & valid key -> allowed; over limit -> refused */
        assert(RomBattleCheckChipLimit((u16)(0x0100u | (0u << 9)), 1u, 5u, 0u, 5u, 1u, 1u) == 1u);
        assert(RomBattleCheckChipLimit((u16)(0x0100u | (0u << 9)), 1u, 6u, 0u, 5u, 1u, 1u) == 0u);
        /* DarkChip (code 0x1B) bypasses Mega/Giga cap */
        assert(RomBattleCheckChipLimit((u16)(0x0100u | (0x1Bu << 9)), 1u, 9u, 0u, 5u, 1u, 1u) == 1u);

        /* Sanitizer replaces invalid-key chip with 0x0184 */
        assert(RomBattleSanitizeQueuedChip(&qid, 0u, 1u, 0u, 0u, 5u, 1u, 0u) == 1u && qid == 0x0184u);
        /* Chips 0xBB..0xC2 bypass cap */
        qid = 0x00BEu;
        assert(RomBattleSanitizeQueuedChip(&qid, 0u, 2u, 5u, 5u, 5u, 1u, 1u) == 0u && qid == 0x00BEu);
        /* Exceeded Giga limit -> sanitized to 0x0184 */
        qid = 0x0120u;
        assert(RomBattleSanitizeQueuedChip(&qid, 0u, 2u, 0u, 1u, 5u, 1u, 1u) == 1u && qid == 0x0184u);
    }

    /* core_navi_pal_rom.c: Karma/Color palette & side-slot address helpers */
    {
        u8 qbuf[0x50];

        assert(RomBattleChipQueueAddr(0u) == 0x02035CB0u);
        assert(RomBattleChipQueueAddr(1u) == 0x02035D00u);
        assert(RomBattleAiAddrOfSide(0u) == 0x02035B20u);
        assert(RomBattleAiAddrOfSide(1u) == 0x02035BE0u);

        memset(qbuf, 0, sizeof(qbuf));
        qbuf[0] = 2u; /* index 2 -> offset 6 */
        qbuf[6] = 0x37u;
        qbuf[7] = 0x01u;
        assert(RomBattleCurrentQueuedChip(qbuf) == 0x0137u);

        assert(RomKarmaToPaletteIndex(1000) == 4u);
        assert(RomKarmaToPaletteIndex(500) == 0u);
        assert(RomKarmaToPaletteIndex(470) == 3u);
        assert(RomKarmaToPaletteIndex(469) == 2u);

        assert(RomNaviGetBasePaletteIndex(0u, 0u, 0u, 500, 2u) == 10u);  /* Normal + color 2*5 */
        assert(RomNaviGetBasePaletteIndex(0u, 0u, 0u, 100, 1u) == 7u);   /* Dark (2) + color 1*5 */
        assert(RomNaviGetBasePaletteIndex(0u, 1u, 0u, 100, 3u) == 0u);   /* stat24 != 0 -> 0 */
        assert(RomNaviGetBasePaletteIndex(1u, 0u, 0u, 100, 1u) == 6u);   /* altFlag -> 1 + 5 */
    }

    /* core_records_rom.c: BN4_GET_CHIP (0x2C), BN4_ENEMY_RECORD (0x0C), folder entry codec */
    {
        struct RomChipRecord44 chips[4];
        struct RomEnemyRecord12 enemies[2];
        u8 hist[0x100];
        u8 histCnt = 9u;
        u16 packed;
        u16 cid = 0u;
        u8 code = 0u;

        assert(sizeof(struct RomChipRecord44) == 0x2Cu);
        assert(sizeof(struct RomEnemyRecord12) == 0x0Cu);
        memset(chips, 0, sizeof(chips));
        memset(enemies, 0, sizeof(enemies));
        chips[2].power = 400u;
        enemies[1].hpElem = (u16)(4095u | (3u << 12));

        assert(RomGetChipRecord(chips, 4u, 2u)->power == 400u);
        assert(RomGetChipRecord(chips, 4u, 4u) == NULL);
        assert(RomEnemyRecordGetHP(RomGetEnemyRecord(enemies, 2u, 1u)) == 4095u);
        assert(RomEnemyRecordGetElement(RomGetEnemyRecord(enemies, 2u, 1u)) == 3u);

        packed = RomPackFolderEntry(0x137u, 3u); /* Duo D */
        RomUnpackFolderEntry(packed, &cid, &code);
        assert(cid == 0x137u && code == 3u);

        RomResetChipSelectHistory(hist, &histCnt);
        assert(hist[0] == 0xFFu && hist[0xFF] == 0xFFu && histCnt == 0u);
    }
}

static u32 test_unite_flag_cb(const void *ctx, u16 flag) {
    const u32 *mask = (const u32 *)ctx;
    if (flag < 0x17u || flag > 0x22u) {
        return 0u;
    }
    return ((*mask) & (1u << (flag - 0x17u))) != 0u ? 1u : 0u;
}

static u32 g_test_m4a_calls = 0u;
static u32 g_test_m4a_last0 = 0u;
static void test_m4a_stub(u32 a0, u32 a1, u32 a2) {
    (void)a1; (void)a2;
    g_test_m4a_calls++;
    g_test_m4a_last0 = a0;
}

struct TestClearCtx { u32 loadRet; u32 flagsSet; u32 saved; };
static u32 test_clear_load(void *ctx) { return ((struct TestClearCtx *)ctx)->loadRet; }
static void test_clear_flag(u16 flag, void *ctx) {
    struct TestClearCtx *c = (struct TestClearCtx *)ctx;
    if (flag == 0x0500u) c->flagsSet |= 1u;
    if (flag == 0x006Eu) c->flagsSet |= 2u;
}
static void test_clear_save(void *ctx) { ((struct TestClearCtx *)ctx)->saved = 1u; }

static void test_custom_unite_rom(void) {
    u8 customRam[0x60];
    u16 deck[30];
    u16 darkPool[8];
    u16 extraPool[4];
    u8 extraCnt = 0u;
    u8 fromDark = 0u;
    u8 poolCnt = 4u;
    u16 tileDst[0x28];
    u16 btnTiles[3][6] = {
        { 1u, 2u, 3u, 4u, 5u, 6u },
        { 11u, 12u, 13u, 14u, 15u, 16u },
        { 21u, 22u, 23u, 24u, 25u, 26u }
    };
    u8 order[6] = { 0u, 3u, 7u, 0x0Fu, 0u, 0u };
    struct RomChipRecord44 chips[4];
    u32 ownedSoulFlags = 0xFFFu; /* all 12 flags 0x17..0x22 set */
    u8 didCopy = 0u;

    memset(customRam, 0, sizeof(customRam));
    memset(deck, 0xFF, sizeof(deck));
    memset(darkPool, 0xFF, sizeof(darkPool));
    memset(extraPool, 0, sizeof(extraPool));
    memset(tileDst, 0, sizeof(tileDst));
    memset(chips, 0, sizeof(chips));

    /* Setup deck & pools */
    deck[0] = RomPackFolderEntry(1u, 0u); /* Fire subKind 0x00 -> FireSoul (index 4 -> id 5) */
    deck[1] = RomPackFolderEntry(2u, 1u); /* Wood subKind 0x03 -> WoodSoul (index 11 -> id 12) */
    deck[2] = RomPackFolderEntry(3u, 2u);
    deck[3] = 0xFFFFu;
    darkPool[0] = RomPackFolderEntry(1u, 0u);
    darkPool[1] = 0u;
    darkPool[2] = RomPackFolderEntry(2u, 1u);
    darkPool[3] = 0u;
    darkPool[4] = 0xFFFFu;
    extraPool[0] = RomPackFolderEntry(3u, 2u);

    /* Slot 0x20: deck[0], Slot 0x22: deck[1], Slot 0x24: darkPool[0] (flag 0x10), Slot 0x26: extraPool[0] (flag 0x20) */
    customRam[0x11] = 2u; /* 2 hand slots in deck */
    customRam[0x20] = 0u; customRam[0x21] = 0x00u;
    customRam[0x22] = 2u; customRam[0x23] = 0x00u;
    customRam[0x24] = 0u; customRam[0x25] = 0x10u;
    customRam[0x26] = 0u; customRam[0x27] = 0x20u;

    assert(RomCustomSlotReadChip(customRam, 0x20u, deck, darkPool, extraPool, &fromDark) == deck[0]);
    assert(fromDark == 0u); /* CPSR Z=1 */
    assert(RomCustomSlotReadChip(customRam, 0x24u, deck, darkPool, extraPool, &fromDark) == darkPool[0]);
    assert(fromDark == 1u); /* CPSR Z=0 */
    assert(RomCustomSlotReadChip(customRam, 0x26u, deck, darkPool, extraPool, &fromDark) == extraPool[0]);
    assert(fromDark == 0u); /* CPSR Z=1 */

    /* BN4_UNITE_CHECK (RS vs BM vs Violet Eclipse) */
    chips[1].subKind = 0x00u; /* Fire -> Soul index 4 (RS flag 0x1B) */
    chips[2].subKind = 0x03u; /* Wood -> Soul index 11 (BM flag 0x22) */
    customRam[0x0C] = 1u;
    customRam[0x12] = 1u;
    customRam[0x48] = 0x20u; /* last pick = slot 0x20 (deck[0], chip 1 Fire) */
    assert(RomCustomCheckSoulUnite(customRam, 0u, 0u, 0u, 0u, deck, darkPool, extraPool, chips, 4u, test_unite_flag_cb, &ownedSoulFlags) == 5u);
    assert(RomCustomCheckSoulUnite(customRam, 0u, 0u, 0u, 1u, deck, darkPool, extraPool, chips, 4u, test_unite_flag_cb, &ownedSoulFlags) == 0u); /* Fire blocked in BM */
    assert(RomCustomCheckSoulUnite(customRam, 0u, 0u, (1u << 4), 0u, deck, darkPool, extraPool, chips, 4u, test_unite_flag_cb, &ownedSoulFlags) == 0u); /* already used */
    assert(RomCustomCheckSoulUnite(customRam, 0u, 1u, 0u, 0u, deck, darkPool, extraPool, chips, 4u, test_unite_flag_cb, &ownedSoulFlags) == 0u); /* battleStateFlag17 blocks slot 0x20 */

    customRam[0x48] = 0x22u; /* last pick = slot 0x22 (deck[1], chip 2 Wood) */
    assert(RomCustomCheckSoulUnite(customRam, 0u, 0u, 0u, 0u, deck, darkPool, extraPool, chips, 4u, test_unite_flag_cb, &ownedSoulFlags) == 0u); /* Wood blocked in RS */
    assert(RomCustomCheckSoulUnite(customRam, 0u, 0u, 0u, 1u, deck, darkPool, extraPool, chips, 4u, test_unite_flag_cb, &ownedSoulFlags) == 12u); /* Wood in BM */
    assert(RomCustomCheckSoulUnite(customRam, 0u, 0u, 0u, 2u, deck, darkPool, extraPool, chips, 4u, test_unite_flag_cb, &ownedSoulFlags) == 12u); /* Wood in VE */

    /* Slot consume + deck shift + dark pool compact */
    RomCustomSlotConsume(customRam, 0x26u, deck, darkPool, &extraCnt);
    assert(extraCnt == 1u);
    RomCustomSlotConsume(customRam, 0x20u, deck, darkPool, &extraCnt);
    assert(deck[0] == RomPackFolderEntry(2u, 1u) && customRam[0x22] == 0u);
    assert(RomDarkPoolCompact(darkPool, 8u, &poolCnt) == 2u && poolCnt == 2u);
    assert(darkPool[0] == RomPackFolderEntry(1u, 0u) && darkPool[1] == RomPackFolderEntry(2u, 1u) && darkPool[2] == 0xFFFFu && darkPool[3] == 0xFFFFu);

    /* Cursor scan & button state & unite arrow animation */
    customRam[0x21u + (7u << 1)] = 1u; /* slot 7 -> row 1, col 2 -> 0x0102 */
    assert(RomCustomScanActiveSlot(customRam, order) == 0x0102u);
    assert(RomCustomSelectButtonState(0u, 0u, tileDst, btnTiles) == 2u && tileDst[0x0F] == 24u);
    assert(RomCustomSelectButtonState(1u, 5u, tileDst, btnTiles) == 1u && tileDst[0x00] == 11u);
    assert(RomCustomSelectButtonState(1u, 0u, tileDst, btnTiles) == 0u && tileDst[0x00] == 1u);
    assert(RomCustomSelectButtonState(2u, 5u, tileDst, btnTiles) == 0u);

    assert(RomCustomStepUniteArrowAnim(0u, 0u, tileDst, &didCopy) == 1u && didCopy == 1u && tileDst[0x00] == 0x905Eu && tileDst[0x1F] == 0x9063u);
    assert(RomCustomStepUniteArrowAnim(4u, 0u, tileDst, &didCopy) == 5u && didCopy == 0u); /* hold frame */
    assert(RomCustomStepUniteArrowAnim(18u, 0u, tileDst, &didCopy) == 0u && didCopy == 0u); /* end sentinel */

    /* core_side_tick_rom.c: BN4_SIDE_RECORD, BN4_PLAYER_TICK, BN4_MARKING & BN4_HUD_PLUS_ICON */
    {
        struct RomSideRecord sides[2];
        struct RomSideRecord *s0;
        struct RomPlayerAiTimers ai;
        struct RomBattleCollData cd;
        u16 lut[3] = { 0x0120u, 0x0170u, 0x0200u };
        u8 hudSlot = 0u;

        assert(RomSideRecordsInitAll(sides, 2u) == 0x10u);
        assert(RomSideRecordsInitAll(sides, 0u) == 0u);
        s0 = RomSideRecordGet(sides, 0u);
        assert(s0 == &sides[0] && RomSideRecordGet(sides, 2u) == NULL);

        RomSideRecordReset(s0);
        assert(s0->timer02 == 0xB4u && s0->word18 == 0xFFFFFFFFu && s0->word20 == 0xFFFFFFFFu);

        RomSideSetModeTimer480(s0, 3u);
        RomSideSetFlag0F(s0);
        assert(s0->mode0B == 3u && s0->timer2E == 0x01E0u && s0->flag0F == 1u);
        RomSideClearModeIf3(s0);
        assert(s0->mode0B == 0xFFu && s0->timer2E == 0u && s0->flag0F == 0u);

        RomSideSetModeTimer480(s0, 2u);
        RomSideClearModeIf3(s0);
        assert(s0->mode0B == 2u); /* untouched when != 3 */
        RomSideClearMode(s0);
        assert(s0->mode0B == 0xFFu);

        memset(&ai, 0, sizeof(ai));
        memset(&cd, 0, sizeof(cd));
        ai.plusTimers[2] = 10u;
        ai.timer3A = 5u;
        ai.timer1A = 3u;
        RomSideActivateMarking(s0);
        assert(s0->markingTimer16 == 600u);

        /* Inactive side (active00 == 0): Marking doesn't tick, AI timers do */
        assert(RomPlayerTickStep(0u, &ai, s0, &cd) == 0u);
        assert(ai.plusTimers[2] == 9u && ai.timer3A == 4u && ai.timer1A == 2u && s0->markingTimer16 == 600u);

        /* Active side (active00 == 1): Marking ticks & pulses guardTimer1C = 2 */
        s0->active00 = 1u;
        s0->timer2E = 10u; s0->timer3A = 4u; s0->timer3C = 2u;
        assert(RomPlayerTickStep(0u, &ai, s0, &cd) == 1u);
        assert(s0->markingTimer16 == 599u && s0->timer2E == 9u && cd.guardTimer1C == 2u && (cd.statusBits & 8u) != 0u);

        /* TimeStop freezes all timers */
        assert(RomPlayerTickStep(1u, &ai, s0, &cd) == 0u && s0->markingTimer16 == 599u && ai.plusTimers[2] == 8u);

        /* BN4_HUD_PLUS_ICON & threshold lookup */
        assert(RomHudSelectPlusIcon(ai.plusTimers, &hudSlot) == 2u && hudSlot == 8u);
        ai.plusTimers[2] = 0u;
        assert(RomHudSelectPlusIcon(ai.plusTimers, &hudSlot) == 0xFFu && hudSlot == 0x10u);
        assert(RomSideLookupThreshold0170(lut, 3u, 0u) == 0x0120u);
        assert(RomSideLookupThreshold0170(lut, 3u, 1u) == 0u);
    }

    /* core_battle_action_rom.c: BN4_SET_ACTION, BN4_CHIP_ATTACK_END, BN4_ATTACK_END, AI requests & BN4_NAVI_PALETTE */
    {
        struct RomBattleActionState act;
        u32 aiReq = 0x1FFu;
        u16 aiTimer3A = 0u;
        u32 statusBits = (1u << 22) | 0x05u;
        u8 palNums[4] = { 1u, 2u, 3u, 4u };

        memset(&act, 0, sizeof(act));
        act.subState0A = 0x1234u;
        act.atkState00 = 0x5678u;
        RomBattleSetAction(&act, 9u);
        assert(act.curAction09 == 9u && act.subState0A == 0u && act.atkState00 == 0u);

        RomBattleQueueAction7(&act, 0x11u, 0x22u, 0x3344u);
        assert(act.curAction09 == 7u && act.atkParam16 == 0x11u && act.atkParam17 == 0x22u && act.atkParam18 == 0x3344u);

        RomAiRequestsSet(&aiReq, 0x200u);
        assert(RomAiRequestsGet(&aiReq) == 0x3FFu);
        act.atkLockout05 = 18u;
        act.actorFlag10 = 1u;
        act.aiField09 = 1u; act.aiField30 = 9u; act.atkState00 = 4u;
        RomBattleChipAttackEnd(&act, &aiReq, &aiTimer3A, &statusBits);
        assert(aiReq == 0x3C0u && aiTimer3A == 18u && statusBits == 0x05u);
        assert(act.curAction09 == 6u && act.actorFlag10 == 0u && act.aiField09 == 0u && act.aiField30 == 0u && act.atkState00 == 0u);

        aiReq = 0x7Fu; statusBits = (1u << 22) | 2u; act.actorFlag10 = 1u; act.curAction09 = 8u;
        RomBattleAttackEnd(&act, &aiReq, &statusBits);
        assert(aiReq == 0x40u && statusBits == 2u && act.curAction09 == 6u && act.actorFlag10 == 0u);

        act.actorFlag10 = 1u; act.curAction09 = 10u; act.atkState00 = 3u;
        RomBattleAttackEndBare(&act);
        assert(act.actorFlag10 == 0u && act.curAction09 == 6u && act.atkState00 == 0u);

        /* BN4_NAVI_PALETTE: V1..V3 = 0, SP(3) = *2, DS(4) = *3 */
        assert(RomNaviPaletteIndex(2u, 0u, palNums, 4u) == 0u);
        assert(RomNaviPaletteIndex(2u, 3u, palNums, 4u) == 6u);
        assert(RomNaviPaletteIndex(2u, 4u, palNums, 4u) == 9u);
        assert(RomNaviPaletteIndexForPlayer(1u, 2u, 1u, palNums, 4u) == 0u);
        assert(RomNaviPaletteIndexForPlayer(0u, 2u, 1u, palNums, 4u) == 9u);
        assert(RomNaviPaletteBaseStep(2u, palNums, 4u) == 3u);
    }

    /* core_panel_fx_rom.c: BN4_PANEL_BLINK_SET, BN4_ON_FLOOR, BN4_PANEL_PATTERN & BN4_PANEL_COUNT */
    {
        u8 blinkTypes[40];
        u8 blinkSides[40];
        u8 hiMap[40];
        struct RomPanelGridCell grid[40];
        const s8 wideSwrd[7] = { 1, -1, 1, 0, 1, 1, 0x7F };

        memset(blinkTypes, 0, sizeof(blinkTypes));
        memset(blinkSides, 0, sizeof(blinkSides));
        memset(hiMap, 0, sizeof(hiMap));
        memset(grid, 0, sizeof(grid));

        RomPanelBlinkSetBit40(blinkTypes, 2u, 1u);
        RomPanelBlinkSet(blinkTypes, blinkSides, 2u, 1u, 0x05u, 1u);
        /* Preserves bit 0x40 in high nibble while setting 0x80 | 0x05 */
        assert(blinkTypes[(1u << 3) + 2u] == 0xC5u && blinkSides[(1u << 3) + 2u] == 0x81u);
        RomPanelBlinkClearBit40(blinkTypes, 2u, 1u);
        assert(blinkTypes[(1u << 3) + 2u] == 0x85u);

        grid[(2u << 3) + 3u].flags = 0x10u;
        assert(RomPanelGridIsFloor(grid, 3, 2) == 0x10u);
        assert(RomActorOnFloor(grid, 3u, 2u) == 0x10u);
        assert(RomActorOnFloor(grid, 4u, 2u) == 0u);

        /* WideSword pattern from (2,2) facing right (side 0) -> (3,1), (3,2), (3,3) */
        assert(RomPanelHighlightPattern(hiMap, 2, 2, wideSwrd, 0u) == 3u);
        assert(hiMap[(1u << 3) + 3u] == 1u && hiMap[(2u << 3) + 3u] == 1u && hiMap[(3u << 3) + 3u] == 1u);
        /* Same pattern from (4,2) facing left (side 1) -> (3,1), (3,2), (3,3) */
        memset(hiMap, 0, sizeof(hiMap));
        assert(RomPanelHighlightPattern(hiMap, 4, 2, wideSwrd, 1u) == 3u);
        assert(hiMap[(2u << 3) + 3u] == 1u);

        /* BN4_PANEL_COUNT: count Hole (0x0B) on side 1 */
        grid[(1u << 3) + 4u].owner = 1u; grid[(1u << 3) + 4u].type = 0x0Bu;
        grid[(3u << 3) + 6u].owner = 1u; grid[(3u << 3) + 6u].type = 0x0Bu;
        grid[(1u << 3) + 2u].owner = 0u; grid[(1u << 3) + 2u].type = 0x0Bu;
        assert(RomPanelCountByTypeAndSide(grid, 0x0Bu, 1u) == 2u);
        assert(RomPanelCountByTypeAndSide(grid, 0x0Bu, 0u) == 1u);
    }

    /* core_sound_rom.c: BN4_PLAY_SOUND, BN4_PLAY_MUSIC, fade-in & StopAll (0x08000560..0x08000701) */
    {
        struct RomSoundQueue sq;
        struct RomM4aBackend m4a;
        u8 bgm = 0xFFu;

        RomSoundQueueClear(&sq);
        m4a.songNumStart = test_m4a_stub;
        m4a.mplayAllStop = test_m4a_stub;
        m4a.mplayVolumeControl = test_m4a_stub;
        m4a.mplayFadeOut = test_m4a_stub;
        m4a.mplayImmInit = test_m4a_stub;
        m4a.songNumStop = test_m4a_stub;
        m4a.mplayFadeIn = test_m4a_stub;
        g_test_m4a_calls = 0u;

        assert(RomPlaySoundEffect(&sq, &m4a, 0x95u) == 1u);
        assert(RomPlayMusic(&sq, &m4a, &bgm, 0x05u) == 1u && bgm == 0x05u);
        assert(RomPlayMusic(&sq, &m4a, &bgm, 0x05u) == 0u); /* deduplicated */
        assert(RomPlayMusicAgain(&sq, &m4a, &bgm, 0x05u) == 1u); /* forced */
        assert(RomSoundMPlayVolumeControl(&sq, &m4a, 0u, 0xFFu, 0x80u) == 1u);
        assert(RomSoundMPlayFadeOut(&sq, &m4a, 0u, 4u) == 1u);
        assert(RomSoundPlayMusicFadedIn(&sq, &m4a, &bgm, 0x10u, 8u, 0u) == 5u && bgm == 0x10u);
        assert(RomSoundStopAllAndClearBgm(&sq, &m4a, &bgm) == 1u && bgm == 0xFFu);
        assert(RomSoundSongNumStop(&sq, &m4a, 0x95u) == 1u);
        assert(RomSoundQueueProcess(&sq) == 12u && g_test_m4a_calls == 12u && g_test_m4a_last0 == 0x95u);
    }

    /* core_timefreeze_rom.c: Time-Freeze Turn Arbiter & Support-Object lifecycle (cprep52 EWRAM) */
    {
        static u8 tfEwram[0x40000];
        u32 pObj = 0x02036000u;
        u32 eObj = 0x02036100u;
        u32 s0 = 0x0203BF90u;
        u32 s1 = 0x0203BF90u + 0x50u;
        u8 clearFlag = 0u;

        memset(tfEwram, 0, sizeof(tfEwram));
        RomTimeFreezeClearAll(tfEwram);
        tfEwram[(pObj + 0x16u) - 0x02000000u] = 0u;
        tfEwram[(eObj + 0x16u) - 0x02000000u] = 1u;

        tfEwram[(s0 + 3u) - 0x02000000u] = 0u;
        tfEwram[(s0 + 8u) - 0x02000000u] = (u8)(pObj & 0xFFu);
        tfEwram[(s0 + 9u) - 0x02000000u] = (u8)((pObj >> 8) & 0xFFu);
        tfEwram[(s0 + 10u) - 0x02000000u] = (u8)((pObj >> 16) & 0xFFu);
        tfEwram[(s0 + 11u) - 0x02000000u] = (u8)((pObj >> 24) & 0xFFu);
        tfEwram[(s1 + 8u) - 0x02000000u] = (u8)(eObj & 0xFFu);
        tfEwram[(s1 + 9u) - 0x02000000u] = (u8)((eObj >> 8) & 0xFFu);
        tfEwram[(s1 + 10u) - 0x02000000u] = (u8)((eObj >> 16) & 0xFFu);
        tfEwram[(s1 + 11u) - 0x02000000u] = (u8)((eObj >> 24) & 0xFFu);

        RomTimeFreezeSetActiveSide(tfEwram, 0u);
        assert(RomTimeFreezeIsActiveSide(tfEwram, 0u) == 1u && RomTimeFreezeIsActiveSide(tfEwram, 1u) == 0u);
        assert(RomTimeFreezeIsInitiator(tfEwram, 0u) == 1u && RomTimeFreezeIsInitiator(tfEwram, 1u) == 0u);

        assert(RomSupportObjBegin(tfEwram, pObj) == 0x04u && tfEwram[(pObj + 8u) - 0x02000000u] == 4u);
        assert(RomSupportObjWait(tfEwram, pObj, 1u) == 1u && tfEwram[(pObj + 0x0Bu) - 0x02000000u] == 4u &&
               tfEwram[(pObj + 0x20u) - 0x02000000u] == 1u);
        assert(RomSupportObjWait(tfEwram, pObj, 0u) == 0u && tfEwram[(pObj + 9u) - 0x02000000u] == 4u &&
               tfEwram[(pObj + 0x0Bu) - 0x02000000u] == 0u && tfEwram[(pObj + 0x20u) - 0x02000000u] == 2u);

        /* Opponent counter-dimming (state 2): Done skips undim straight to state 8, End waits */
        RomTimeFreezeSetState(tfEwram, 1u, 2u);
        assert(RomSupportObjDone(tfEwram, pObj, 1u) == 0u && tfEwram[(pObj + 8u) - 0x02000000u] == 8u);
        assert(RomSupportObjEnd(tfEwram, pObj, &clearFlag) == 0u && RomTimeFreezeGetState(tfEwram, 0u) == 5u);

        /* Once opponent reaches state 5, initiator frees both & clears time-stop flag 0x04 */
        RomTimeFreezeSetState(tfEwram, 1u, 5u);
        assert(RomSupportObjEnd(tfEwram, pObj, &clearFlag) == 1u && clearFlag == 0x04u);
        assert(tfEwram[(eObj + 8u) - 0x02000000u] == 8u && tfEwram[(eObj + 0x0Bu) - 0x02000000u] == 4u);
        assert(tfEwram[(s0 + 8u) - 0x02000000u] == 0u && tfEwram[(s1 + 8u) - 0x02000000u] == 0u);
        assert(RomSupportObjEnd(tfEwram, eObj, &clearFlag) == 1u && clearFlag == 0u);
    }

    /* core_turn_transition_rom.c: BN4_FORM_TURN_START, HandQueueAdvance, ClearPanelsAhead & Battle/Bracket transitions */
    {
        struct RomBattleHandQueue hq;
        struct RomChipRecord44 chips[368];
        s16 darkFrames = 2;
        u8 pending = 0xFFu;
        u32 aiReq = 0u;
        struct RomPanelGridCell grid[40];
        struct RomGameTransitionState gs;
        struct RomBracketLaunchParams br;
        struct RomPlayerOverworldPos pos = { 10, 20, 30, 2u };
        u8 entered[16];
        u8 freeList[14];

        memset(&hq, 0, sizeof(hq));
        memset(chips, 0, sizeof(chips));
        memset(grid, 0, sizeof(grid));
        memset(&gs, 0, sizeof(gs));
        memset(&br, 0, sizeof(br));
        memset(entered, 0, sizeof(entered));
        memset(freeList, 0xFF, sizeof(freeList));

        /* Soul pseudo-chip 353 (RollSoul) -> pending form 1 */
        chips[353].subKind = 0x0Fu;
        hq.cursor = 0u;
        hq.chips[0] = 353u;
        hq.chips[1] = 0xFFFFu;
        assert(RomFormTurnStart(0u, 0u, &hq, chips, 368u, 0u, 0u, 3u, &darkFrames, &pending, &aiReq) == 1u);
        assert(pending == 1u);
        assert(RomHandQueueAdvance(&hq) == 1u && hq.cursor == 1u);
        assert(RomHandQueueAdvance(&hq) == 0u && hq.cursor == 1u); /* stops at 0xFFFF */

        /* DoubleSoul expiry (turnsUsed 3 >= maxTurns 3) -> pending 0 + AI request 0x40 */
        assert(RomFormTurnStart(0u, 0u, &hq, chips, 368u, 5u, 3u, 3u, &darkFrames, &pending, &aiReq) == 0u);
        assert(pending == 0u && (aiReq & 0x40u) != 0u);

        /* DarkSoul frame countdown: 2 -> 1 (still active), 1 -> 0 (expires + AI request 0x40) */
        aiReq = 0u;
        assert(RomFormTurnStart(0u, 0u, &hq, chips, 368u, 0x0Fu, 0u, 0u, &darkFrames, &pending, &aiReq) == 0xFFu);
        assert(darkFrames == 1);
        assert(RomFormTurnStart(0u, 0u, &hq, chips, 368u, 0x0Fu, 0u, 0u, &darkFrames, &pending, &aiReq) == 0u);
        assert(darkFrames == 0 && (aiReq & 0x40u) != 0u);

        /* Clear panels ahead: 3 clear floor panels then blocked at col 5 */
        grid[(2u << 3) + 2u].flags = 0x10u;
        grid[(2u << 3) + 3u].flags = 0x10u;
        grid[(2u << 3) + 4u].flags = 0x10u;
        grid[(2u << 3) + 5u].flags = 0x90u; /* blocked by 0x80 */
        assert(RomBattleCountClearPanelsAhead(grid, 2, 2, 0u, 0u, NULL) == 3u);

        /* Battle & Bracket transitions */
        assert(RomStartBattleTransition(&gs, 0x1234u, 0x81u, 1u, 1u, 2u, &pos) == 0x07u);
        assert(gs.mode00 == 8u && gs.battleRecord2C == 0x1234u && gs.lastBattleRecord38 == 0x1234u && gs.savedPos.x == 10);

        RomOpenBracketTransition(&gs, entered, &br, 2u, 1u, 5u, &pos);
        assert(gs.mode00 == 0x1Cu && entered[2] == 1u && br.tournamentId05 == 2u && br.scriptArg07 == 5u);

        assert(RomOpenFreeBracketTransition(&gs, entered, &br, freeList, &pos) == 0u);
        freeList[4] = 4u;
        assert(RomOpenFreeBracketTransition(&gs, entered, &br, freeList, &pos) == 1u);
        assert(gs.mode00 == 0x2Cu && entered[4] == 1u && br.tournamentId05 == 3u && br.scriptArg07 == 3u);
    }

    /* core_field_hud_rom.c: BN4_PANEL_FIELD_STEP, BN4_PANEL_ANIMATE, BN4_FACE_STEP & SaveGameClear */
    {
        struct RomPanelGridCell grid[40];
        struct RomPanelPaletteAnimState palAnim;
        struct RomFaceWindowState fw;
        struct TestClearCtx cctx;
        u8 formTurns[16];
        u32 clearTime = 0u;
        u8 dirty;

        memset(grid, 0, sizeof(grid));
        grid[(2u << 3) + 3u].type = 3u; /* cracked */
        grid[(2u << 3) + 3u].flags = 0x12340010u;
        grid[(2u << 3) + 4u].type = 0u; /* normal */
        grid[(2u << 3) + 4u].flags = 0x00000010u;

        assert(RomPanelFieldStep(grid, 1u, 0u, NULL, NULL) == 0u);
        assert(RomPanelFieldStep(grid, 0u, 1u, NULL, NULL) == 2u);
        assert(RomPanelFieldStep(grid, 0u, 0u, NULL, NULL) == 1u);
        assert(RomPanelGridGetFlagsLast(grid, 3, 2) == 0x12340010u);
        assert(RomPanelGridGetFlagsLast(grid, 4, 2) == 0u);

        /* Panel palette animate: ch 2 wraps mod 6, ch 0 wraps mod 10, reload = 0x0E */
        memset(&palAnim, 0, sizeof(palAnim));
        palAnim.delay[0] = 1u; palAnim.frame[0] = 9u;
        palAnim.delay[1] = 2u;
        palAnim.delay[2] = 1u; palAnim.frame[2] = 5u;
        palAnim.delay[3] = 2u; palAnim.delay[4] = 2u; palAnim.delay[5] = 2u;
        dirty = RomPanelPaletteAnimateStep(&palAnim);
        assert(dirty == ((1u << 0) | (1u << 2)));
        assert(palAnim.frame[0] == 0u && palAnim.delay[0] == 0x0Eu);
        assert(palAnim.frame[2] == 0u && palAnim.delay[2] == 0x0Eu);

        /* Face window step: init -> mood change (12f blink) -> RS/BM soul override */
        memset(&fw, 0, sizeof(fw));
        memset(formTurns, 0, sizeof(formTurns));
        formTurns[1] = 3u; /* RS face 5 -> idx 1 */
        formTurns[7] = 4u; /* BM face 5 -> idx 7 */
        fw.blinkTimer17 = 0xFFu;
        fw.overrideFace03 = 0xFFu;
        assert(RomFaceWindowStep(&fw, 0u, 0u, formTurns, 16u, 0u) == 0u && fw.blinkTimer17 == 0u);
        /* Change mood 0 -> 1: arms blinkTimer17 = 0x0C, t=0x0C has bit 1 clear -> returns 1, timer -> 0x0B */
        assert(RomFaceWindowStep(&fw, 1u, 0u, formTurns, 16u, 0u) == 1u && fw.blinkTimer17 == 0x0Bu);
        /* Next frame t=0x0B has bit 1 set -> flashes prevFace15 (0) */
        assert(RomFaceWindowStep(&fw, 1u, 0u, formTurns, 16u, 0u) == 0u && fw.blinkTimer17 == 0x0Au);
        /* Override Soul face 5: RS reads formTurns[1]=3, BM reads formTurns[7]=4 */
        fw.overrideFace03 = 5u;
        assert(RomFaceWindowStep(&fw, 0u, 0u, formTurns, 16u, 0u) == 5u && fw.curTurns02 == 3u);
        assert(RomFaceWindowStep(&fw, 0u, 0u, formTurns, 16u, 1u) == 5u && fw.curTurns02 == 4u);

        /* SaveGameClear */
        cctx.loadRet = 1u; cctx.flagsSet = 0u; cctx.saved = 0u;
        assert(RomSaveGameClear(12345u, test_clear_load, test_clear_flag, test_clear_save, &clearTime, &cctx) == 0u);
        cctx.loadRet = 0u;
        assert(RomSaveGameClear(12345u, test_clear_load, test_clear_flag, test_clear_save, &clearTime, &cctx) == 1u);
        assert(cctx.flagsSet == 3u && cctx.saved == 1u && clearTime == 12345u);
    }

    /* core_battle_state_rom.c: BattleState flags, BN4_STORY_BATTLE, meta init & SideCanAct */
    {
        u16 bflags = 0u;
        u32 clock40 = 420u;
        struct RomBattleRecord12 recs[2];
        struct RomBattleInitMeta meta;

        memset(recs, 0, sizeof(recs));
        recs[1].bg01 = 7u;
        recs[1].bgm04 = 0x15u;

        RomBattleFlagsSet(&bflags, 0x0014u);
        assert(RomBattleFlagsGet(&bflags) == 0x0014u);
        RomBattleFlagsClear(&bflags, 0x0004u);
        assert(RomBattleFlagsGet(&bflags) == 0x0010u);

        assert(RomBattleRecord12Get(recs, 2u, 1u) == &recs[1]);
        assert(RomBattleRecord12Get(recs, 2u, 2u) == NULL);

        RomBattleInitMetaFromGameState(&meta, 1u, 2u, 350u, 0xFFu, &recs[1]);
        assert(meta.metaTier25 == 3u && meta.bgm0F == 0x15u && meta.bg06 == 7u && meta.recordPtr3C == &recs[1]);
        RomBattleInitMetaFromGameState(&meta, 1u, 2u, 50u, 0x09u, &recs[1]);
        assert(meta.metaTier25 == 1u && meta.bgm0F == 0x09u);

        assert(RomBattleGetClock(&clock40) == 420u);
        assert(RomBattleIsNotFightingMode8(8u, 0u) == 0u);
        assert(RomBattleIsNotFightingMode8(8u, 2u) == 1u);
        assert(RomBattleIsNotFightingMode8(4u, 0u) == 1u);

        assert(RomBattleSideCanAppear(0x04u, 0u) == 1u && RomBattleSideCanAppear(0x04u, 1u) == 0u);
        assert(RomBattleSideCanAppear(0x08u, 1u) == 1u);
        assert(RomBattleSideCanAct(0x04u, 0u, 0u) == 1u);
        assert(RomBattleSideCanAct(0x04u, 5u, 0u) == 0u); /* lockout blocks */
    }

    /* core_obj_hud_rom.c: BN4_RESERVE_PANEL, T1/T3 sprite step, BN4_HP_LOW_STEP & BN4_FACE_GET */
    {
        struct RomPanelGridCell grid[40];
        void *reservers[40];
        int actorA = 1, actorB = 2;
        u8 animCur = 0u;
        struct RomHudHpGaugeState hud;
        u8 turnsLeft = 0u;

        memset(grid, 0, sizeof(grid));
        memset(reservers, 0, sizeof(reservers));
        assert(RomPanelReserve(grid, reservers, 3, 2, &actorA) == 1u);
        assert((grid[(2u << 3) + 3u].flags & 0x80u) != 0u);
        assert(RomPanelGetReserver(grid, reservers, 3, 2) == &actorA);
        assert(RomPanelReserve(grid, reservers, 3, 2, &actorB) == 0u); /* already reserved */
        assert(RomPanelUnreserve(grid, reservers, 3, 2, &actorB) == 0u); /* wrong owner */
        assert(RomPanelUnreserve(grid, reservers, 3, 2, &actorA) == 1u);
        assert((grid[(2u << 3) + 3u].flags & 0x80u) == 0u && RomPanelGetReserver(grid, reservers, 3, 2) == NULL);

        /* T1 vs T3 sprite step difference */
        assert(RomObjSpriteStepT1(0u, 1u, 0x01u, 0u, 0u, 2u, &animCur) == 0u); /* blocked by timeStop */
        assert(RomObjSpriteStepT1(0u, 0u, 0x01u, 0u, 0u, 2u, &animCur) == 3u && animCur == 2u); /* setAnim+update */
        assert(RomObjSpriteStepT3(0u, 0x01u, 5u, &animCur) == 2u && animCur == 5u); /* setAnim ONLY */
        assert(RomObjSpriteStepT3(0u, 0x01u, 5u, &animCur) == 1u); /* update only */

        /* HP Gauge smooth roll & low-HP beep */
        memset(&hud, 0, sizeof(hud));
        hud.displayHp22 = 100u;
        hud.lowHpTimer19 = 0x2Cu;
        assert(RomHudHpGaugeStep(&hud, 20u, 100u, 0u, 0u) == 1u); /* 45th frame -> beep 0x82 */
        assert(hud.lowHpTimer19 == 0u && hud.colorState04 == 2u && hud.displayHp22 == 86u && hud.colorHold06 == 0x0Fu);
        hud.displayHp22 = 20u; hud.colorHold06 = 1u;
        assert(RomHudHpGaugeStep(&hud, 20u, 100u, 0u, 0u) == 0u && hud.colorState04 == 2u); /* stays red at <=25% */
        hud.displayHp22 = 80u; hud.colorHold06 = 1u;
        assert(RomHudHpGaugeStep(&hud, 80u, 100u, 0u, 0u) == 0u && hud.colorState04 == 0u); /* returns normal */

        /* BN4_FACE_GET (RS vs BM Soul face & turns left) */
        assert(RomHudFaceGet(1u, 0u, 0u, 0, 0u, &turnsLeft) == 2u && turnsLeft == 0u);
        assert(RomHudFaceGet(4u, 1u, 1u, 3, 0u, &turnsLeft) == 5u && turnsLeft == 2u); /* RS RollSoul */
        assert(RomHudFaceGet(4u, 7u, 0xFFu, 3, 1u, &turnsLeft) == 5u && turnsLeft == 5u); /* BM ProtoSoul inf */
    }
}

/* C-2 batch 6: object list, object allocation and sprite cache on an EWRAM image */
static u32 t_r32(const u8 *ew, u32 a) {
    const u8 *p = ew + (a - 0x02000000u);
    return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;
}

struct TestNc15Ctx {
    u32 customHitAddr;
    u32 callCount;
};

static void test_nc15_dispatch(u32 handlerGbaAddr, u8 *ewram, u32 slAddr, u32 flagsBaseAddr, void *ctx) {
    struct TestNc15Ctx *c = (struct TestNc15Ctx *)ctx;
    c->callCount++;
    if (handlerGbaAddr == 0x087F0001u) {
        c->customHitAddr = handlerGbaAddr;
        return;
    }
    RomGbaNaviCustApplyHandlerByAddr(handlerGbaAddr, ewram, slAddr, flagsBaseAddr, 0u);
}

static u32 test_cprep16_r32(u32 alignedAddr, void *ctx) {
    const u8 *buf = (const u8 *)ctx;
    u32 o = alignedAddr & 0xFFFu;
    return ((u32)buf[o]) | ((u32)buf[o + 1u] << 8) | ((u32)buf[o + 2u] << 16) | ((u32)buf[o + 3u] << 24);
}

static u8 test_cprep16_r8(u32 addr, void *ctx) {
    const u8 *buf = (const u8 *)ctx;
    return buf[addr & 0xFFFu];
}

static u32 test_cprep18_rng(void *ctx) {
    u32 *st = (u32 *)ctx;
    *st = (*st * 1103515245u) + 12345u;
    return (*st >> 16) & 0x7FFFu;
}

static u32 test_cprep20_inject_5_folds(void *ctx) {
    u8 *ew = (u8 *)ctx;
    u32 base = 0x02033000u - 0x02000000u;
    u32 i;
    /* Max valid 0x02033000 layout (6 slots = 0x0C B before dmg[] at +0x0C):
     * slot 0 = chip 1, slots 1..4 = 0x95 (Atk+10, dmg=10 each), slot 5 = 0xFFFF */
    memset(ew + base, 0, 0x48u);
    ew[base + 0u] = 1u; ew[base + 1u] = 0u;
    ew[base + 0x0Cu] = 40u; /* chip 1 base dmg = 40 */
    for (i = 1u; i < 5u; i++) {
        ew[base + (i << 1)] = 0x95u;
        ew[base + (i << 1) + 1u] = 0u;
        ew[base + 0x0Cu + (i << 1)] = 10u; /* Atk+10 power = 10 */
    }
    ew[base + 10u] = 0xFFu; ew[base + 11u] = 0xFFu;
    return 0u;
}

static u32 test_cprep21_spawn_aura(u8 kindId, void *ctx) {
    assert(kindId == 0x5Eu);
    return *(u32 *)ctx;
}

static void test_cprep21_delete_obj(u32 objAddr, void *ctx) {
    *(u32 *)ctx = objAddr;
}

static void test_cprep21_barrier_cb(u8 kind, u32 actorAddr, void *ctx) {
    (void)actorAddr;
    *(u8 *)ctx = kind;
}

struct TestCprep22Ctx {
    u32 dispatchTarget;
    u32 spawnCount;
    u8  spawnKinds[8];
    u32 spawnObjAddr;
    u32 sfxCount;
    u32 lastSfx;
    u32 freezeCount;
    u32 bubbleCount;
    u32 stateCount;
    u8  lastState;
};

static void test_cprep22_dispatch_cb(u32 targetAddr, u32 actorAddr, void *ctx) {
    (void)actorAddr;
    ((struct TestCprep22Ctx *)ctx)->dispatchTarget = targetAddr;
}

static u32 test_cprep22_spawn4_cb(u8 kindId, u32 r1, u32 r2, u32 r3, u32 r4, void *ctx) {
    struct TestCprep22Ctx *c = (struct TestCprep22Ctx *)ctx;
    (void)r1; (void)r2; (void)r3; (void)r4;
    if (c->spawnCount < 8u) {
        c->spawnKinds[c->spawnCount] = kindId;
    }
    c->spawnCount++;
    return c->spawnObjAddr;
}

static void test_cprep22_sfx_cb(u32 sfxId, void *ctx) {
    struct TestCprep22Ctx *c = (struct TestCprep22Ctx *)ctx;
    c->sfxCount++;
    c->lastSfx = sfxId;
}

static void test_cprep22_freeze_cb(u32 actorAddr, void *ctx) {
    (void)actorAddr;
    ((struct TestCprep22Ctx *)ctx)->freezeCount++;
}

static void test_cprep22_bubble_cb(u32 actorAddr, void *ctx) {
    (void)actorAddr;
    ((struct TestCprep22Ctx *)ctx)->bubbleCount++;
}

static void test_cprep22_state_cb(u32 stateTableAddr, u8 state, u32 actorAddr, void *ctx) {
    struct TestCprep22Ctx *c = (struct TestCprep22Ctx *)ctx;
    (void)stateTableAddr; (void)actorAddr;
    c->stateCount++;
    c->lastState = state;
}

static void test_cprep24_bitmask_cb(u32 mask, void *ctx) {
    *(u32 *)ctx |= mask;
}

struct TestCprep26Ctx {
    u32 explosionsCount;
    u32 spawnFxCount;
    u32 spawnFxAddr;
    u32 fadeStarted;
    u32 fadeBusy;
    u32 bossIdx;
    u32 lastEventFlag;
    u32 deletedAddr;
};

static void test_cprep26_explosions_cb(u32 actorAddr, u32 kindR4, void *ctx) {
    (void)actorAddr; (void)kindR4;
    ((struct TestCprep26Ctx *)ctx)->explosionsCount++;
}

static u32 test_cprep26_spawn_fx_cb(u32 x, u32 y, u32 z, u32 kind, void *ctx) {
    struct TestCprep26Ctx *c = (struct TestCprep26Ctx *)ctx;
    (void)x; (void)y; (void)z; (void)kind;
    c->spawnFxCount++;
    return c->spawnFxAddr;
}

static void test_cprep26_fade_start_cb(u32 mode, u32 speed, void *ctx) {
    (void)mode; (void)speed;
    ((struct TestCprep26Ctx *)ctx)->fadeStarted++;
}

static u32 test_cprep26_fade_busy_cb(void *ctx) {
    return ((struct TestCprep26Ctx *)ctx)->fadeBusy;
}

static u32 test_cprep26_boss_idx_cb(u32 actorAddr, void *ctx) {
    (void)actorAddr;
    return ((struct TestCprep26Ctx *)ctx)->bossIdx;
}

static void test_cprep26_set_flag_cb(u32 flagId, void *ctx) {
    ((struct TestCprep26Ctx *)ctx)->lastEventFlag = flagId;
}

static void test_cprep26_delete_cb(u32 actorAddr, void *ctx) {
    ((struct TestCprep26Ctx *)ctx)->deletedAddr = actorAddr;
}

struct TestCprep27Ctx {
    u32 phaseInitCount;
    u32 startMoveCount;
    u32 syncPanelCount;
    u32 releaseObj;
    u32 auraCount;
    u32 shakeCount;
    u32 lastSfx;
};

static void test_cprep27_phase_init_cb(u32 actorAddr, u32 phase, void *ctx) {
    (void)actorAddr; (void)phase;
    ((struct TestCprep27Ctx *)ctx)->phaseInitCount++;
}

static void test_cprep27_start_move_cb(u32 actorAddr, void *ctx) {
    (void)actorAddr;
    ((struct TestCprep27Ctx *)ctx)->startMoveCount++;
}

static u32 test_cprep27_pick_panel_cb(u8 curCol, u8 curRow, u8 *outCol, u8 *outRow, void *ctx) {
    (void)curRow; (void)ctx;
    *outCol = curCol;
    *outRow = 3u;
    return 1u;
}

static void test_cprep27_sync_panel_cb(u32 actorAddr, void *ctx) {
    (void)actorAddr;
    ((struct TestCprep27Ctx *)ctx)->syncPanelCount++;
}

static void test_cprep27_release_cb(u32 objAddr, void *ctx) {
    ((struct TestCprep27Ctx *)ctx)->releaseObj = objAddr;
}

static void test_cprep27_aura_cb(u32 actorAddr, void *ctx) {
    (void)actorAddr;
    ((struct TestCprep27Ctx *)ctx)->auraCount++;
}

static void test_cprep27_shake_cb(u32 kind, u32 frames, void *ctx) {
    (void)kind; (void)frames;
    ((struct TestCprep27Ctx *)ctx)->shakeCount++;
}

static void test_cprep27_sfx_cb(u32 sfxId, void *ctx) {
    ((struct TestCprep27Ctx *)ctx)->lastSfx = sfxId;
}

static void test_cprep34_shake_copy_cb(u32 slAddr, void *ctx) {
    u8 *ew = (u8 *)ctx;
    u32 cam = (u32)ew[(slAddr + 0x0Cu) - 0x02000000u] |
              ((u32)ew[(slAddr + 0x0Du) - 0x02000000u] << 8) |
              ((u32)ew[(slAddr + 0x0Eu) - 0x02000000u] << 16) |
              ((u32)ew[(slAddr + 0x0Fu) - 0x02000000u] << 24);
    memcpy(&ew[(cam + 0x38u) - 0x02000000u], &ew[(cam + 0x2Cu) - 0x02000000u], 12u);
}

static void test_cprep28_hl_cb(u8 col, u8 row, void *ctx) {
    (void)col; (void)row;
    (*(u32 *)ctx)++;
}

static u32 test_cprep28_barrage_cb(u32 actorAddr, void *ctx) {
    (void)actorAddr;
    return *(u32 *)ctx;
}

static void test_cprep23_set_emo_cb(u32 side, u32 val, void *ctx) {
    (void)side; (void)val;
    (*(u32 *)ctx)++;
}

static void test_cprep23_clear_anger_cb(void *ctx) {
    (*(u32 *)ctx) += 10u;
}

static u32 test_cprep23_ret_one_cb(u32 actorAddr, void *ctx) {
    (void)actorAddr; (void)ctx;
    return 1u;
}

static u32 test_cprep23_dim_check_cb(u16 chipId, u32 actorAddr, void *ctx) {
    (void)chipId; (void)actorAddr; (void)ctx;
    return 1u;
}

static u32 test_cprep23_dim_run_cb(u16 chipId, u32 actorAddr, void *ctx) {
    (void)chipId; (void)actorAddr;
    return *(u32 *)ctx;
}

static u32 test_cprep30_spawn1_cb(u8 objType, u32 x, u32 y, u32 z, u32 paramR4, void *ctx) {
    (void)objType; (void)x; (void)y; (void)z; (void)paramR4;
    return *(u32 *)ctx;
}

static u32 test_cprep30_free_panels_cb(u8 side, u8 *outPacked, u32 maxCount, void *ctx) {
    (void)side; (void)ctx;
    if (maxCount >= 1u) {
        outPacked[0] = (u8)((2u << 4) | 5u); /* col=5, row=2 */
        return 1u;
    }
    return 0u;
}

static s32 test_cprep36_ground_z_cb(u32 posAddr, void *ctx) {
    (void)posAddr;
    return *(const s32 *)ctx;
}

static u32 test_cprep36_spawn_k2_cb(u8 subType, void *ctx) {
    u32 *next = (u32 *)ctx;
    u32 ret = *next;
    (void)subType;
    *next += 0x80u;
    return ret;
}

struct TestCprep29Ctx {
    u32 lastDmg;
    u32 lastR4;
    u32 lastFx;
    u32 spawnCount;
    u32 crackCount;
    u32 hlCount;
    u32 shakeCount;
    u32 armAddr;
};

static u32 test_cprep29_spawn_atk_cb(u8 col, u8 row, u32 r2, u32 r3, u32 r4, u32 r6, u32 r7, void *ctx) {
    struct TestCprep29Ctx *c = (struct TestCprep29Ctx *)ctx;
    (void)col; (void)row; (void)r2; (void)r3; (void)r7;
    c->lastDmg = r6 & 0xFFFFu;
    c->lastR4 = r4;
    c->spawnCount++;
    return 1u;
}

static u32 test_cprep29_spawn_fx_cb(u32 wx, u32 wy, u32 wz, u32 fxType, void *ctx) {
    struct TestCprep29Ctx *c = (struct TestCprep29Ctx *)ctx;
    (void)wx; (void)wy; (void)wz;
    c->lastFx = fxType;
    return 0u;
}

static u32 test_cprep29_panel_flags_cb(u8 col, u8 row, void *ctx) {
    (void)col; (void)row; (void)ctx;
    return 0x10u; /* solid, not broken */
}

static void test_cprep29_crack_cb(u8 col, u8 row, void *ctx) {
    (void)col; (void)row;
    ((struct TestCprep29Ctx *)ctx)->crackCount++;
}

static void test_cprep29_hl_cb(u8 col, u8 row, void *ctx) {
    (void)col; (void)row;
    ((struct TestCprep29Ctx *)ctx)->hlCount++;
}

static void test_cprep29_shake_cb(u32 type, u32 frames, void *ctx) {
    (void)type; (void)frames;
    ((struct TestCprep29Ctx *)ctx)->shakeCount++;
}

static u32 test_cprep29_spawn_obj3_cb(u8 objType, u32 r4, void *ctx) {
    struct TestCprep29Ctx *c = (struct TestCprep29Ctx *)ctx;
    (void)objType;
    c->lastR4 = r4;
    return c->armAddr;
}

static void test_cprep29_pick_target_cb(u32 actorAddr, u16 *outCol, u16 *outRow, void *ctx) {
    (void)actorAddr; (void)ctx;
    *outCol = 5u; /* clamps to 3 */
    *outRow = 2u;
}

static u8 test_cprep25_bus_read8_cb(u32 addr, void *ctx) {
    (void)addr;
    return *(const u8 *)ctx;
}

struct TestCprep25MarkCtx {
    u32 lastR0;
    u32 lastR1;
    u32 count;
};

static u32 test_cprep25_panel_check_cb(u32 col, u32 row, u32 m0, u32 m1, void *ctx) {
    (void)m0; (void)m1; (void)ctx;
    return (col == 2u && row == 3u) ? 1u : 0u;
}

static void test_cprep25_panel_mark_cb(u32 r0, u32 r1, void *ctx) {
    struct TestCprep25MarkCtx *c = (struct TestCprep25MarkCtx *)ctx;
    c->lastR0 = r0;
    c->lastR1 = r1;
    c->count++;
}

static void test_cprep16_noop(void *ctx) { (void)ctx; }

/* cprep32: boss setAction callback */
static void test_cprep32_set_act_cb(u8 actionId, u32 actorAddr, void *ctx) {
    (void)actorAddr;
    *(u8 *)ctx = actionId;
}

/* cprep32b */
struct TestCprep32bCtx {
    u32 spawnCount;
    u32 lastSpawner;
    u32 sfxCount;
    u32 endCount;
    u32 chipEndCount;
    u32 statusMask;
};
static u32 test_cprep32b_can_move(void *ctx, u32 actorAddr) { (void)ctx; (void)actorAddr; return 1u; }
static void test_cprep32b_pick_panel(void *ctx, u32 actorAddr, u32 picker, u8 a0, u8 a1, u8 *c, u8 *r) {
    (void)ctx; (void)actorAddr; (void)picker; (void)a0; (void)a1; *c = 5u; *r = 2u;
}
static void test_cprep32b_set_st(void *ctx, u32 actorAddr, u32 m) { (void)actorAddr; ((struct TestCprep32bCtx *)ctx)->statusMask |= m; }
static void test_cprep32b_clr_st(void *ctx, u32 actorAddr, u32 m) { (void)actorAddr; ((struct TestCprep32bCtx *)ctx)->statusMask &= ~m; }
static void test_cprep32b_end(void *ctx, u32 actorAddr) { (void)actorAddr; ((struct TestCprep32bCtx *)ctx)->endCount++; }
static void test_cprep32b_chip_end(void *ctx, u32 actorAddr) { (void)actorAddr; ((struct TestCprep32bCtx *)ctx)->chipEndCount++; }
static void test_cprep32b_sfx(void *ctx, u16 id) { (void)id; ((struct TestCprep32bCtx *)ctx)->sfxCount++; }
static u32 test_cprep32b_pcheck(void *ctx, u8 col, u8 row, u32 req, u32 forb) {
    (void)ctx; (void)req; (void)forb; return (col >= 1u && col <= 6u && row >= 1u && row <= 3u) ? 1u : 0u;
}
static u8 test_cprep32b_pick_row(void *ctx, u8 side, u8 row, u32 req, u32 forb) {
    (void)ctx; (void)side; (void)row; (void)req; (void)forb; return 4u;
}
static u32 test_cprep32b_find_player(void *ctx, u8 side) { (void)ctx; (void)side; return 0x02006300u; }
static u32 test_cprep32b_spawn_custom(void *ctx, u32 sp, u32 act, u32 a0, u32 a1, u32 a2, u32 a3, u32 dmg, u32 ex) {
    struct TestCprep32bCtx *tc = (struct TestCprep32bCtx *)ctx;
    (void)act; (void)a0; (void)a1; (void)a2; (void)a3; (void)dmg; (void)ex;
    tc->spawnCount++;
    tc->lastSpawner = sp;
    return 0x02006800u;
}
static u32 test_cprep32b_spawn_obj(void *ctx, u32 objType, u32 r1, u32 r2, u32 r3, u32 r4) {
    (void)objType; (void)r1; (void)r2; (void)r3; (void)r4;
    return *(u32 *)ctx;
}
/* cprep39: mock GBA I/O bus for MultiSio tests */
struct TestCprep39Io {
    u16 siocnt;
    u16 mlt_send;
    u16 rcnt;
    u16 tm3l;
    u16 tm3h;
    u16 ie;
    u16 ime;
};

static u16 test_cprep39_r16(u32 reg, void *ctx) {
    struct TestCprep39Io *io = (struct TestCprep39Io *)ctx;
    if (reg == 0x04000128u) return io->siocnt;
    if (reg == 0x0400012Au) return io->mlt_send;
    if (reg == 0x04000134u) return io->rcnt;
    if (reg == 0x0400010Cu) return io->tm3l;
    if (reg == 0x0400010Eu) return io->tm3h;
    if (reg == 0x04000200u) return io->ie;
    if (reg == 0x04000208u) return io->ime;
    return 0u;
}

static void test_cprep39_w16(u32 reg, u16 val, void *ctx) {
    struct TestCprep39Io *io = (struct TestCprep39Io *)ctx;
    if (reg == 0x04000128u) io->siocnt = val;
    else if (reg == 0x0400012Au) io->mlt_send = val;
    else if (reg == 0x04000134u) io->rcnt = val;
    else if (reg == 0x0400010Cu) io->tm3l = val;
    else if (reg == 0x0400010Eu) io->tm3h = val;
    else if (reg == 0x04000200u) io->ie = val;
    else if (reg == 0x04000208u) io->ime = val;
}
/* cprep44 */
struct TestCprep44Io {
    u32 writeCount;
    u32 lastReg;
    u32 firstReg;
    u16 dispcnt;
    u16 mosaic;
    u16 bldcnt;
    u16 bldy;
    u16 ime;
    u32 dma0sad;
    u32 dma0dad;
    u32 dma0cnt;
    u32 zeroFills;
    u32 dmaCopies;
    u32 lastInvoked;
};
static void test_cprep44_w16(u32 reg, u16 val, void *ctx) {
    struct TestCprep44Io *io = (struct TestCprep44Io *)ctx;
    if (io->writeCount == 0u) io->firstReg = reg;
    io->writeCount++;
    io->lastReg = reg;
    if (reg == 0x04000000u) io->dispcnt = val;
    else if (reg == 0x0400004Cu) io->mosaic = val;
    else if (reg == 0x04000050u) io->bldcnt = val;
    else if (reg == 0x04000054u) io->bldy = val;
    else if (reg == 0x04000208u) io->ime = val;
}
static void test_cprep44_w32(u32 reg, u32 val, void *ctx) {
    struct TestCprep44Io *io = (struct TestCprep44Io *)ctx;
    if (io->writeCount == 0u) io->firstReg = reg;
    io->writeCount++;
    io->lastReg = reg;
    if (reg == 0x04000050u) io->bldcnt = (u16)(val & 0xFFFFu);
    else if (reg == 0x040000B0u) io->dma0sad = val;
    else if (reg == 0x040000B4u) io->dma0dad = val;
    else if (reg == 0x040000B8u) io->dma0cnt = val;
}
static u32 test_cprep44_r32(u32 reg, void *ctx) {
    struct TestCprep44Io *io = (struct TestCprep44Io *)ctx;
    return (reg == 0x040000B8u) ? io->dma0cnt : 0u;
}
static void test_cprep44_zero(u32 dst, u32 sz, void *ctx) { (void)dst; (void)sz; ((struct TestCprep44Io *)ctx)->zeroFills++; }
static void test_cprep44_copy(u32 s, u32 d, u32 sz, void *ctx) { (void)s; (void)d; (void)sz; ((struct TestCprep44Io *)ctx)->dmaCopies++; }
static void test_cprep44_invoke(u32 fn, void *ctx) { ((struct TestCprep44Io *)ctx)->lastInvoked = fn; }

static void test_ewram_list_and_sprite_cache(void) {
    static u8 ew[0x40000];
    const u32 a = 0x02001000u, b = 0x02001200u, c = 0x02001400u;
    const u32 head = ROM_OBJLIST_HEAD_ADDR, tail = ROM_OBJLIST_TAIL_ADDR;
    u32 cur = 0u, other = 0u, data = 0u, key = 0u;

    memset(ew, 0, sizeof(ew));
    RomGbaObjListInit(ew);
    assert(t_r32(ew, head + 4u) == tail && t_r32(ew, tail) == head);
    assert(RomGbaObjListInsertTail(ew, a, &other) == 1 && other == head);
    assert(RomGbaObjListInsertHead(ew, b, &other) == 1 && other == a);
    /* no current object: the tail path */
    assert(RomGbaObjListInsertAfterCurrent(ew, c, &cur, &other) == ROM_OBJLIST_TAIL && cur == 0u && other == a);
    assert(t_r32(ew, head + 4u) == b && t_r32(ew, b + 4u) == a && t_r32(ew, a + 4u) == c && t_r32(ew, c + 4u) == tail);
    /* bad pointers write nothing */
    assert(RomGbaObjListInsertTail(ew, 0x03000000u, NULL) == 0 && RomGbaObjListInsertHead(ew, a + 2u, NULL) == 0);
    assert(t_r32(ew, tail) == c);

    {
        /* delete a's object: pool bit, neighbours, affine slot; a's own links stay */
        struct RomGbaObjDelete res;
        const u32 obj = a + 0x10u, mask = 0x02002000u;
        u8 *o = ew + (obj - 0x02000000u);
        o[0] = 0x19u; o[2] = 0x21u; o[3] = 1u;
        o[0x20 + 0x11] = 0x43u; o[0x20 + 0x13] = 0xC5u; /* slot 2 */
        memset(ew + 0x2000, 0xFF, 4);
        memset(ew + (ROM_AFFINE_ALLOC_ADDR - 0x02000000u), 0xFF, 4);
        assert(RomGbaObjDelete(ew, obj, mask, &res) == 1);
        assert(o[0] == 0u && t_r32(ew, mask) == 0xBFFFFFFFu);
        assert(t_r32(ew, b + 4u) == c && t_r32(ew, c) == b && t_r32(ew, a) == b && t_r32(ew, a + 4u) == c);
        assert(res.freedAffine == 1u && res.affineSlot == 2u && o[0x31] == 0x40u && o[0x33] == 0xC1u);
        assert(t_r32(ew, ROM_AFFINE_ALLOC_ADDR) == 0xDFFFFFFFu);
    }
    {
        const struct RomGbaObjPool pool = { 0x02002004u, 0x02003000u, 0x02003200u, 0x80u, 0x40u, 0x19u };
        const u32 params[5] = { 0x1234u, 1u, 2u, 3u, 4u };
        struct RomGbaObjSpawn res;
        memset(ew + 0x2004, 0, 4);
        ew[0x2004 + 3] = 0x80u; /* element 0 taken */
        memset(ew + 0x3000, 0xAA, 0x200);
        assert(RomGbaObjSpawnCommon(ew, &pool, params, &res) == 1 && res.obj == 0x02003090u);
        assert(ew[0x3090] == 0x19u && ew[0x3091] == 0x34u && ew[0x3092] == 0xAAu && t_r32(ew, 0x02003094u) == 4u);
        assert(t_r32(ew, 0x020030C4u) == 1u && t_r32(ew, 0x020030CCu) == 3u && t_r32(ew, 0x02002004u) == 0xC0000000u);
        memset(ew + 0x2004, 0xFF, 4);
        assert(RomGbaObjSpawnCommon(ew, &pool, params, &res) == 1 && res.obj == 0u && res.scanEnd == pool.end);
    }

    assert(RomObjectRunnerGate(0u, 0u, 0) == 1 && RomObjectRunnerGate(0x10u, 1u, 0) == 0);
    assert(RomObjectRunnerGate(0x14u, 1u, 1) == 1 && RomObjectRunnerGate(0x04u, 0u, 1) == 0);

    assert(RomGbaSpriteCacheInit(ew, ROM_SPRITE_CACHE_ADDR, 0x02030000u) == 1);
    assert(t_r32(ew, ROM_SPRITE_CACHE_ADDR + 4u) == 0x7FFF7FFFu);
    assert(t_r32(ew, ROM_SPRITE_CACHE_ADDR + 0x14u) == 0xFFFFFFFFu);
    assert(t_r32(ew, ROM_SPRITE_CACHE_ADDR + 0x34u) == 0x02030000u);
    assert(RomGbaSpriteCacheLookup(ew, ROM_SPRITE_CACHE_ADDR, 0x0102u, &data, &key) == 8 && data == 0u && key == 0x7FFFu);
    assert(RomGbaSpriteCacheLookup(ew, ROM_SPRITE_CACHE_ADDR, 0x7FFFu, &data, &key) == 0 && data == 0xFFFFFFFFu);
    assert(RomGbaSpriteCacheClearNextSlot(ew, ROM_SPRITE_CACHE_ADDR) == 1);
    assert(RomGbaSpriteCacheLookup(ew, ROM_SPRITE_CACHE_ADDR, 0xFF7Fu, &data, &key) == 0);
}

/* cprep33 — test helpers for Roll, WindMan, and ThunderMan */
struct TestCprep33Ctx {
    u32 dispatchTarget;
    u32 runnerTable;
    u32 lastAction;
    u32 endCount;
    u32 statusMask;
    u32 rngVal;
    u32 lastSpawner;
    u32 spawnCount;
    u32 windCount;
    u32 windEndCount;
    u32 sfxCount;
    u32 oppAddr;
    u8  pickCol;
    u8  pickRow;
};
static void tc33_dispatch(void *ctx, u32 t, u32 a) { (void)a; ((struct TestCprep33Ctx *)ctx)->dispatchTarget = t; }
static void tc33_runner(void *ctx, u32 a, u32 tbl) { (void)a; ((struct TestCprep33Ctx *)ctx)->runnerTable = tbl; }
static void tc33_set_act(void *ctx, u32 a, u8 act) { (void)a; ((struct TestCprep33Ctx *)ctx)->lastAction = act; }
static void tc33_end(void *ctx, u32 a) { (void)a; ((struct TestCprep33Ctx *)ctx)->endCount++; }
static u32  tc33_rng(void *ctx) { return ((struct TestCprep33Ctx *)ctx)->rngVal; }
static u32  tc33_get_st(void *ctx, u32 a) { (void)a; return ((struct TestCprep33Ctx *)ctx)->statusMask; }
static void tc33_set_st(void *ctx, u32 a, u32 m) { (void)a; ((struct TestCprep33Ctx *)ctx)->statusMask |= m; }
static void tc33_clr_st(void *ctx, u32 a, u32 m) { (void)a; ((struct TestCprep33Ctx *)ctx)->statusMask &= ~m; }
static u32  tc33_yes(void *ctx, u32 a) { (void)ctx; (void)a; return 1u; }
static s32  tc33_dir(void *ctx, u32 a) { (void)ctx; (void)a; return -1; }
static u32  tc33_find_player(void *ctx, u8 s) { (void)s; return ((struct TestCprep33Ctx *)ctx)->oppAddr; }
static u8   tc33_opp_row(void *ctx, u32 a) { (void)ctx; (void)a; return 2u; }
static void tc33_opp_panel(void *ctx, u32 a, u8 *c, u8 *r) { (void)ctx; (void)a; *c = 2u; *r = 2u; }
static u32  tc33_check_panel(void *ctx, u8 c, u8 r, u32 w, u32 f) { (void)ctx; (void)w; (void)f; return (c >= 1u && c <= 6u && r >= 1u && r <= 3u) ? 1u : 0u; }
static u32  tc33_free_row(void *ctx, u8 row, u32 w, u32 f, u8 *buf) { (void)ctx; (void)w; (void)f; buf[0] = (u8)((row << 4) | 5u); return 1u; }
static u32  tc33_free_other(void *ctx, u8 skipRow, u32 w, u32 f, u8 *buf) { (void)ctx; (void)w; (void)f; buf[0] = (u8)((((skipRow == 1u) ? 2u : 1u) << 4) | 4u); return 1u; }
static u32  tc33_free_all(void *ctx, u32 w, u32 f, u8 *buf) { (void)ctx; (void)w; (void)f; buf[0] = 0x24u; return 1u; }
static void tc33_pick_panel(void *ctx, u32 p, u32 a, u8 *c, u8 *r) { (void)p; (void)a; *c = ((struct TestCprep33Ctx *)ctx)->pickCol; *r = ((struct TestCprep33Ctx *)ctx)->pickRow; }
static u32  tc33_reserve(void *ctx, u32 a, u8 c, u8 r) { (void)ctx; (void)a; (void)c; (void)r; return 1u; }
static void tc33_sfx(void *ctx, u16 id) { (void)id; ((struct TestCprep33Ctx *)ctx)->sfxCount++; }
static u32  tc33_spawn_obj(void *ctx, u32 sp, u32 a, u32 a0, u32 a1, u32 a2, u32 a3, u32 a4) {
    struct TestCprep33Ctx *tc = (struct TestCprep33Ctx *)ctx;
    (void)a; (void)a0; (void)a1; (void)a2; (void)a3; (void)a4;
    tc->lastSpawner = sp; tc->spawnCount++; return 0x02006900u;
}
static u32  tc33_spawn_enemy(void *ctx, u32 a, u8 eid) { (void)ctx; (void)a; (void)eid; return 0x02006A00u; }
static u32  tc33_wind_spawn(void *ctx, u32 a, u32 d) { (void)a; (void)d; ((struct TestCprep33Ctx *)ctx)->windCount++; return 0x02006B00u; }
static void tc33_wind_end(void *ctx, u32 w) { (void)w; ((struct TestCprep33Ctx *)ctx)->windEndCount++; }

/* cprep57 test helpers */
struct TestCprep57Ctx {
    u32 logTarget[16];
    u32 logArg[16];
    u32 n;
};
static u32 tc57_spawn_common(void *ctx, u32 kind, const u32 params[5]) {
    struct TestCprep57Ctx *c = (struct TestCprep57Ctx *)ctx;
    (void)params;
    c->logTarget[c->n] = kind;
    c->logArg[c->n] = 1u;
    c->n++;
    return 0x02010010u;
}
static void tc57_insert(void *ctx, u32 node) {
    struct TestCprep57Ctx *c = (struct TestCprep57Ctx *)ctx;
    c->logTarget[c->n] = 0x99u;
    c->logArg[c->n] = node;
    c->n++;
}
static u32 tc57_ind_spawn(void *ctx, u32 target, u32 r0, u32 r1, u32 r2, u32 r3, u32 r4) {
    struct TestCprep57Ctx *c = (struct TestCprep57Ctx *)ctx;
    (void)r1; (void)r2; (void)r3; (void)r4;
    c->logTarget[c->n] = target;
    c->logArg[c->n] = r0;
    c->n++;
    return 0x02010010u;
}
static void tc57_ind_del(void *ctx, u32 target, u32 objAddr) {
    struct TestCprep57Ctx *c = (struct TestCprep57Ctx *)ctx;
    c->logTarget[c->n] = target;
    c->logArg[c->n] = objAddr;
    c->n++;
}
static void tc57_tile_start(void *ctx, u32 desc) {
    struct TestCprep57Ctx *c = (struct TestCprep57Ctx *)ctx;
    c->logArg[c->n++] = desc;
}
static u32 tc57_spawn4_cb(void *ctx, const u32 params[5]) {
    struct TestCprep57Ctx *c = (struct TestCprep57Ctx *)ctx;
    c->logTarget[c->n] = params[0];
    c->logArg[c->n] = params[4];
    c->n++;
    return 0x02011010u;
}

/* cprep58 test helpers */
struct TestCprep58Ctx {
    u8 *ewram;
    u32 flag7B;
    u32 flag81;
    u32 lastList;
    u32 lastFlags[8];
    u32 flagCnt;
    u32 log[16];
    u32 n;
};
static void tc58_fade(void *ctx, u32 m, u32 s) { (void)m; (void)s; ((struct TestCprep58Ctx *)ctx)->log[((struct TestCprep58Ctx *)ctx)->n++] = 1u; }
static void tc58_stop(void *ctx) { ((struct TestCprep58Ctx *)ctx)->log[((struct TestCprep58Ctx *)ctx)->n++] = 2u; }
static void tc58_sfx(void *ctx, u32 id) { (void)id; ((struct TestCprep58Ctx *)ctx)->log[((struct TestCprep58Ctx *)ctx)->n++] = 3u; }
static void tc58_del(void *ctx, u32 mask) { (void)mask; ((struct TestCprep58Ctx *)ctx)->log[((struct TestCprep58Ctx *)ctx)->n++] = 10u; }
static void tc58_clr_hl(void *ctx, u32 hi, u32 lo) {
    struct TestCprep58Ctx *c = (struct TestCprep58Ctx *)ctx;
    (void)hi;
    if (lo == 0x7Bu) { c->flag7B = 0u; }
    if (lo == 0x81u) { c->flag81 = 0u; }
    c->log[c->n++] = 20u + (lo & 0xFu);
}
static u32 tc58_tst_hl(void *ctx, u32 hi, u32 lo) {
    struct TestCprep58Ctx *c = (struct TestCprep58Ctx *)ctx;
    (void)hi;
    c->log[c->n++] = 30u;
    return (lo == 0x7Bu) ? c->flag7B : c->flag81;
}
static void tc58_copy16(void *ctx, u32 src, u32 dst) {
    struct TestCprep58Ctx *c = (struct TestCprep58Ctx *)ctx;
    c->log[c->n++] = 11u;
    memcpy(c->ewram + (dst - 0x02000000u), c->ewram + (src - 0x02000000u), 16u);
}
static void tc58_leave(void *ctx, u32 g, u32 m) { (void)g; (void)m; ((struct TestCprep58Ctx *)ctx)->log[((struct TestCprep58Ctx *)ctx)->n++] = 12u; }
static void tc58_spawn_npc(void *ctx, u32 ptr) {
    struct TestCprep58Ctx *c = (struct TestCprep58Ctx *)ctx;
    c->lastList = ptr;
    c->log[c->n++] = 40u;
}
static void tc58_set_flag(void *ctx, u32 f) {
    struct TestCprep58Ctx *c = (struct TestCprep58Ctx *)ctx;
    c->lastFlags[c->flagCnt++] = f;
}

/* cprep59 test helpers */
struct TestCprep59Ctx {
    u8 *ewram;
    const u8 *rom;
    u32 romSize;
    u32 log[16];
    u32 n;
};
static void tc59_zero_w(void *ctx, u32 dst, u32 sz) {
    struct TestCprep59Ctx *c = (struct TestCprep59Ctx *)ctx;
    c->log[c->n++] = 1u;
    if (c->ewram && dst >= 0x02000000u && dst + sz <= 0x02040000u) memset(c->ewram + (dst - 0x02000000u), 0, sz);
}
static void tc59_copy_hw(void *ctx, u32 src, u32 dst, u32 sz) {
    struct TestCprep59Ctx *c = (struct TestCprep59Ctx *)ctx;
    u32 i;
    c->log[c->n++] = 2u;
    for (i = 0u; i + 2u <= sz; i += 2u) {
        u32 off = src + i - 0x08000000u;
        c->ewram[dst + i - 0x02000000u] = c->rom[off];
        c->ewram[dst + i + 1u - 0x02000000u] = c->rom[off + 1u];
    }
}
static void tc59_set_flags(void *ctx, u32 mask) {
    struct TestCprep59Ctx *c = (struct TestCprep59Ctx *)ctx;
    c->log[c->n++] = 3u;
    RomGbaDialogueSetFlags(c->ewram, mask);
}
static void tc59_clear_bufs(void *ctx, u32 dlg) {
    struct TestCprep59Ctx *c = (struct TestCprep59Ctx *)ctx;
    c->log[c->n++] = 4u;
    RomGbaDialogueClearTextBuffers(c->ewram, dlg, NULL, NULL);
}
static void tc59_set_sub(void *ctx, u32 dlg, u32 mask) {
    struct TestCprep59Ctx *c = (struct TestCprep59Ctx *)ctx;
    c->log[c->n++] = 5u;
    RomGbaDialogueSetSubFlags(c->ewram, dlg, mask);
}
static void tc59_dma(void *ctx, u32 src, u32 dst, u32 sz) {
    struct TestCprep59Ctx *c = (struct TestCprep59Ctx *)ctx;
    (void)src; (void)dst; (void)sz;
    c->log[c->n++] = 6u;
}
static void tc59_copy8w(void *ctx, u32 src, u32 dst, u32 sz) {
    struct TestCprep59Ctx *c = (struct TestCprep59Ctx *)ctx;
    (void)src; (void)sz;
    c->log[c->n++] = (dst == 0x03002C30u) ? 7u : 8u;
}
static void tc59_zero8w(void *ctx, u32 dst, u32 sz) {
    struct TestCprep59Ctx *c = (struct TestCprep59Ctx *)ctx;
    (void)sz;
    c->log[c->n++] = dst;
}

/* cprep60 test helpers */
struct TestCprep60Ctx {
    u32 rngState;
    u32 flagMask;
    u32 log[16];
    u32 n;
};
static u32 tc60_rng_tert(void *ctx) {
    struct TestCprep60Ctx *c = (struct TestCprep60Ctx *)ctx;
    c->rngState = c->rngState * 1103515245u + 12345u;
    return c->rngState;
}
static s32 tc60_rng_pos(void *ctx) {
    return (s32)(tc60_rng_tert(ctx) & 0x7FFFFFFFu);
}
static u32 tc60_test_flag(void *ctx, u32 f) {
    struct TestCprep60Ctx *c = (struct TestCprep60Ctx *)ctx;
    return (f < 32u && ((c->flagMask >> f) & 1u) != 0u) ? 1u : 0u;
}
static u32 tc60_test_flag_hl(void *ctx, u32 hi, u32 lo) {
    (void)hi;
    return tc60_test_flag(ctx, lo);
}
static void tc60_set_flag(void *ctx, u32 f) {
    struct TestCprep60Ctx *c = (struct TestCprep60Ctx *)ctx;
    if (f < 32u) { c->flagMask |= (1u << f); }
}
static void tc60_set_flag_hl(void *ctx, u32 hi, u32 lo) { (void)hi; tc60_set_flag(ctx, lo); }
static void tc60_cb_free(void *ctx) { struct TestCprep60Ctx *c = (struct TestCprep60Ctx *)ctx; c->log[c->n++] = 10u; }
static void tc60_cb_soul(void *ctx) { struct TestCprep60Ctx *c = (struct TestCprep60Ctx *)ctx; c->log[c->n++] = 1u; }
static void tc60_cb_entr(void *ctx) { struct TestCprep60Ctx *c = (struct TestCprep60Ctx *)ctx; c->log[c->n++] = 2u; }
static void tc60_cb_pa(void *ctx)   { struct TestCprep60Ctx *c = (struct TestCprep60Ctx *)ctx; c->log[c->n++] = 3u; }
static void tc60_cb_pb(void *ctx)   { struct TestCprep60Ctx *c = (struct TestCprep60Ctx *)ctx; c->log[c->n++] = 4u; }
static void tc60_cb_draw(void *ctx) { struct TestCprep60Ctx *c = (struct TestCprep60Ctx *)ctx; c->log[c->n++] = 5u; }
static void tc60_cb_in(void *ctx)   { struct TestCprep60Ctx *c = (struct TestCprep60Ctx *)ctx; c->log[c->n++] = 6u; }
static u32  tc60_cb_next(void *ctx) { struct TestCprep60Ctx *c = (struct TestCprep60Ctx *)ctx; c->log[c->n++] = 7u; return 0xFFu; }

/* cprep54 test callback helpers */
struct TestCprep54Ctx {
    u8 *ewram;
    u32 slAddr;
    u32 log[16];
    u32 nLog;
};
static u8 tc54_side_flag(void *ctx, u32 side) {
    struct TestCprep54Ctx *c = (struct TestCprep54Ctx *)ctx;
    if (c->nLog < 16u) c->log[c->nLog++] = 1u;
    return RomGbaBattleGetSideFlagByte(c->ewram, c->slAddr, side);
}
static u8 tc54_navi_byte_side(void *ctx, u32 side, u8 off) {
    struct TestCprep54Ctx *c = (struct TestCprep54Ctx *)ctx;
    if (c->nLog < 16u) c->log[c->nLog++] = 0x200u + off;
    return c->ewram[(0x0203BEC0u + side * 0x40u + off) - 0x02000000u];
}
static u32 tc54_find_player(void *ctx, u32 side) {
    struct TestCprep54Ctx *c = (struct TestCprep54Ctx *)ctx;
    u32 bs = (u32)c->ewram[(c->slAddr + 0x18u) - 0x02000000u] |
             ((u32)c->ewram[(c->slAddr + 0x19u) - 0x02000000u] << 8) |
             ((u32)c->ewram[(c->slAddr + 0x1Au) - 0x02000000u] << 16) |
             ((u32)c->ewram[(c->slAddr + 0x1Bu) - 0x02000000u] << 24);
    u32 p = bs + 0x44u + (side << 2);
    if (c->nLog < 16u) c->log[c->nLog++] = 3u;
    return (u32)c->ewram[p - 0x02000000u] | ((u32)c->ewram[(p + 1u) - 0x02000000u] << 8) |
           ((u32)c->ewram[(p + 2u) - 0x02000000u] << 16) | ((u32)c->ewram[(p + 3u) - 0x02000000u] << 24);
}
static void tc54_sub_hp(void *ctx, u32 actorAddr, u32 amount) {
    struct TestCprep54Ctx *c = (struct TestCprep54Ctx *)ctx;
    u16 hp = (u16)((u16)c->ewram[(actorAddr + 0x24u) - 0x02000000u] |
                   ((u16)c->ewram[(actorAddr + 0x25u) - 0x02000000u] << 8));
    if (c->nLog < 16u) c->log[c->nLog++] = 4u;
    hp = (hp > amount) ? (u16)(hp - amount) : 0u;
    c->ewram[(actorAddr + 0x24u) - 0x02000000u] = (u8)(hp & 0xFFu);
    c->ewram[(actorAddr + 0x25u) - 0x02000000u] = (u8)((hp >> 8) & 0xFFu);
}
static void tc54_draw_vis(void *ctx, u32 actorAddr) {
    struct TestCprep54Ctx *c = (struct TestCprep54Ctx *)ctx;
    if (c->nLog < 16u) c->log[c->nLog++] = 10u;
    RomGbaBattleActorUpdateDrawVis(c->ewram, c->slAddr, actorAddr);
}
static void tc54_jitter_xz(void *ctx, u32 mask, s32 *ioX, s32 *ioZ) {
    struct TestCprep54Ctx *c = (struct TestCprep54Ctx *)ctx;
    u32 rng = (u32)c->ewram[0x02001790u - 0x02000000u] |
              ((u32)c->ewram[0x02001791u - 0x02000000u] << 8) |
              ((u32)c->ewram[0x02001792u - 0x02000000u] << 16) |
              ((u32)c->ewram[0x02001793u - 0x02000000u] << 24);
    if (c->nLog < 16u) c->log[c->nLog++] = 11u;
    RomBattleJitterXZ(mask, ioX, ioZ, &rng);
    c->ewram[0x02001790u - 0x02000000u] = (u8)(rng & 0xFFu);
    c->ewram[0x02001791u - 0x02000000u] = (u8)((rng >> 8) & 0xFFu);
    c->ewram[0x02001792u - 0x02000000u] = (u8)((rng >> 16) & 0xFFu);
    c->ewram[0x02001793u - 0x02000000u] = (u8)((rng >> 24) & 0xFFu);
}

/* cprep53 test callback helpers */
struct TestCprep53Ctx {
    u8 *ewram;
    u32 flagsBase;
    u32 log[16];
    u32 nLog;
};
static u8 tc53_navi_byte(void *ctx, u32 actorAddr, u8 off) {
    struct TestCprep53Ctx *c = (struct TestCprep53Ctx *)ctx;
    u8 side = c->ewram[(actorAddr + 0x16u) - 0x02000000u];
    if (c->nLog < 16u) c->log[c->nLog++] = 0x100u + off;
    return c->ewram[(0x0203BEC0u + (u32)side * 0x40u + off) - 0x02000000u];
}
static u8 tc53_emotion(void *ctx, u8 side) {
    struct TestCprep53Ctx *c = (struct TestCprep53Ctx *)ctx;
    u32 na = 0x0203BEC0u + (u32)side * 0x40u;
    if (c->nLog < 16u) c->log[c->nLog++] = 2u;
    return (u8)RomBattleGetEmotion(c->ewram[na - 0x02000000u], c->ewram[(na + 0x24u) - 0x02000000u], 0u);
}
static u32 tc53_get_st(void *ctx, u32 actorAddr) {
    struct TestCprep53Ctx *c = (struct TestCprep53Ctx *)ctx;
    if (c->nLog < 16u) c->log[c->nLog++] = 3u;
    return RomStatusGetBits(c->ewram, actorAddr);
}
static u32 tc53_get_ail(void *ctx, u32 actorAddr) {
    struct TestCprep53Ctx *c = (struct TestCprep53Ctx *)ctx;
    if (c->nLog < 16u) c->log[c->nLog++] = 4u;
    return RomStatusGetAilmentBits(c->ewram, actorAddr);
}
static void tc53_clr_ail(void *ctx, u32 actorAddr, u32 mask) {
    struct TestCprep53Ctx *c = (struct TestCprep53Ctx *)ctx;
    if (c->nLog < 16u) c->log[c->nLog++] = 5u;
    RomStatusClearAilmentBits(c->ewram, actorAddr, mask);
}
static void tc53_set_st(void *ctx, u32 actorAddr, u32 mask) {
    struct TestCprep53Ctx *c = (struct TestCprep53Ctx *)ctx;
    if (c->nLog < 16u) c->log[c->nLog++] = 6u;
    RomStatusSetBits(c->ewram, actorAddr, mask);
}
static void tc53_mood_set(void *ctx, u8 side, u8 mood) {
    struct TestCprep53Ctx *c = (struct TestCprep53Ctx *)ctx;
    u32 na = 0x0203BEC0u + (u32)side * 0x40u;
    if (c->nLog < 16u) c->log[c->nLog++] = 7u;
    c->ewram[na - 0x02000000u] = RomMoodSet(c->ewram[na - 0x02000000u], mood, 0u);
}
static void tc53_clear_anger(void *ctx, u32 actorAddr) {
    struct TestCprep53Ctx *c = (struct TestCprep53Ctx *)ctx;
    if (c->nLog < 16u) c->log[c->nLog++] = 8u;
    RomGbaBattleCalmAnger(c->ewram, c->flagsBase, actorAddr);
}
static void tc53_clr_st(void *ctx, u32 actorAddr, u32 mask) {
    struct TestCprep53Ctx *c = (struct TestCprep53Ctx *)ctx;
    if (c->nLog < 16u) c->log[c->nLog++] = 9u;
    RomStatusClearBits(c->ewram, actorAddr, mask);
}

/* cprep62 test helpers */
struct TestCprep62Ctx {
    u8 *ewram;
    u32 logA[16];
    u32 logB[16];
    u32 n;
};
static void tc62_swi(void *ctx, u32 a, u32 b, u32 ctrl) {
    struct TestCprep62Ctx *c = (struct TestCprep62Ctx *)ctx;
    (void)a; (void)b;
    c->logA[c->n++] = ctrl;
}
static void tc62_del_mask(void *ctx, u32 mask) {
    struct TestCprep62Ctx *c = (struct TestCprep62Ctx *)ctx;
    c->logA[c->n] = 1u; c->logB[c->n] = mask; c->n++;
}
static u32 tc62_spawn_k2(void *ctx, u32 r0) {
    struct TestCprep62Ctx *c = (struct TestCprep62Ctx *)ctx;
    u32 p[5] = { r0, 0u, 0u, 0u, 0u };
    return RomGbaObjKind2Spawn(c->ewram, p);
}
static u32 tc62_spawn_entry(void *ctx, u32 lp, u32 idx, u32 sp) {
    struct TestCprep62Ctx *c = (struct TestCprep62Ctx *)ctx;
    (void)lp;
    c->logA[c->n] = 2u + idx; c->logB[c->n] = sp; c->n++;
    return RomGbaNpcSpawnEntryCb(c->ewram, idx, sp, tc62_spawn_k2, c);
}
static void tc62_ind(void *ctx, u32 target, u32 off) {
    struct TestCprep62Ctx *c = (struct TestCprep62Ctx *)ctx;
    c->logA[c->n] = target; c->logB[c->n] = off; c->n++;
}
static void tc62_clear_list(void *ctx, u32 addr) {
    struct TestCprep62Ctx *c = (struct TestCprep62Ctx *)ctx;
    c->logA[c->n++] = addr;
}

/* cprep65 test helpers */
struct TestCprep65Ctx {
    u8 vars[0x40];
    u32 logOp[16];
    u32 logA[16];
    u32 logB[16];
    u32 n;
};
static void tc65_set8(void *ctx, u32 off, u32 val) {
    struct TestCprep65Ctx *c = (struct TestCprep65Ctx *)ctx;
    if (off < 0x40u) { c->vars[off] = (u8)val; }
    if (c->n < 16u) { c->logOp[c->n] = 1u; c->logA[c->n] = off; c->logB[c->n] = val; c->n++; }
}
static u32 tc65_get8(void *ctx, u32 off) {
    struct TestCprep65Ctx *c = (struct TestCprep65Ctx *)ctx;
    if (c->n < 16u) { c->logOp[c->n] = 2u; c->logA[c->n] = off; c->logB[c->n] = 0u; c->n++; }
    return (off < 0x40u) ? c->vars[off] : 0u;
}
static void tc65_add_bug(void *ctx, u32 bid, u32 amt) {
    struct TestCprep65Ctx *c = (struct TestCprep65Ctx *)ctx;
    if (c->n < 16u) { c->logOp[c->n] = 3u; c->logA[c->n] = bid; c->logB[c->n] = amt; c->n++; }
}
static void tc65_clr_bug(void *ctx, u32 bid) {
    struct TestCprep65Ctx *c = (struct TestCprep65Ctx *)ctx;
    if (c->n < 16u) { c->logOp[c->n] = 4u; c->logA[c->n] = bid; c->logB[c->n] = 0u; c->n++; }
}
static void tc65_navi_set(void *ctx, u32 slot, u32 off, u32 val) {
    struct TestCprep65Ctx *c = (struct TestCprep65Ctx *)ctx;
    if (c->n < 16u) { c->logOp[c->n] = 5u; c->logA[c->n] = (slot << 8) | off; c->logB[c->n] = val; c->n++; }
}

/* cprep63 test helpers */
struct TestCprep63Ctx {
    u8 *ewram;
    const u8 *rom;
    u32 romSize;
    u32 shapeRet;
    u32 flagRet;
    u32 lastArg;
    u32 log[16];
    u32 n;
};
static u32 tc63_anim_st(void *ctx, u32 pl) { ((struct TestCprep63Ctx *)ctx)->lastArg = pl; return 7u; }
static void tc63_music(void *ctx, u32 id) { ((struct TestCprep63Ctx *)ctx)->lastArg = id; }
static void tc63_sfx(void *ctx, u32 id) { ((struct TestCprep63Ctx *)ctx)->lastArg = id; }
static u16 tc63_cell(void *ctx, u32 cs, u32 pos) {
    struct TestCprep63Ctx *c = (struct TestCprep63Ctx *)ctx;
    return RomGbaMapColCellIndex(c->ewram, cs, pos);
}
static u32 tc63_bsearch(void *ctx, u32 cs, u16 idx) {
    struct TestCprep63Ctx *c = (struct TestCprep63Ctx *)ctx;
    return RomGbaMapColBinSearch(c->ewram, c->rom, c->romSize, cs, idx);
}
static u32 tc63_shape(void *ctx, u32 tgt, u32 pos, u32 shp) {
    struct TestCprep63Ctx *c = (struct TestCprep63Ctx *)ctx;
    (void)tgt; (void)pos; (void)shp;
    return c->shapeRet;
}
static u32 tc63_flag(void *ctx, u32 f) { (void)f; return ((struct TestCprep63Ctx *)ctx)->flagRet; }
static u32 tc63_flag_hl(void *ctx, u32 hi, u32 lo) { (void)hi; (void)lo; return ((struct TestCprep63Ctx *)ctx)->flagRet; }
static const u8 *tc63_codes(void *ctx, u32 cid) {
    static const u8 kC[4] = { 1u, 2u, 3u, 0x1Au };
    (void)ctx; (void)cid;
    return kC;
}
static void tc63_pf_dec(void *ctx, u8 a) { (void)a; ((struct TestCprep63Ctx *)ctx)->log[((struct TestCprep63Ctx *)ctx)->n++] = 1u; }
static void tc63_pf_load(void *ctx, u8 a) { (void)a; ((struct TestCprep63Ctx *)ctx)->log[((struct TestCprep63Ctx *)ctx)->n++] = 2u; }
static void tc63_pf_copy(void *ctx, u32 s, u32 d) { (void)s; (void)d; ((struct TestCprep63Ctx *)ctx)->log[((struct TestCprep63Ctx *)ctx)->n++] = 3u; }

/* cprep64 test helpers */
struct TestCprep64Ctx {
    u8 *ewram;
    u32 sl;
    u8 refusedCard;
    u32 log[32];
    u32 n;
};
static void tc64_zero_w(void *ctx, u32 dst, u32 sz) {
    struct TestCprep64Ctx *c = (struct TestCprep64Ctx *)ctx;
    memset(c->ewram + (dst - 0x02000000u), 0, sz);
}
static u32 tc64_get8(void *ctx, u32 off) {
    struct TestCprep64Ctx *c = (struct TestCprep64Ctx *)ctx;
    return c->ewram[0x2500u + off];
}
static u16 tc64_get16(void *ctx, u32 off) {
    struct TestCprep64Ctx *c = (struct TestCprep64Ctx *)ctx;
    return (u16)(c->ewram[0x2500u + off] | ((u16)c->ewram[0x2500u + off + 1u] << 8));
}
static void tc64_set8(void *ctx, u32 off, u32 v) {
    struct TestCprep64Ctx *c = (struct TestCprep64Ctx *)ctx;
    c->ewram[0x2500u + off] = (u8)v;
}
static void tc64_set16(void *ctx, u32 off, u16 v) {
    struct TestCprep64Ctx *c = (struct TestCprep64Ctx *)ctx;
    RomGbaNaviStatSet16(c->ewram, c->sl, off, v);
}
static void tc64_init_def(void *ctx, u32 addr) {
    struct TestCprep64Ctx *c = (struct TestCprep64Ctx *)ctx;
    RomGbaNaviStatsInitDefaultsCb(c->ewram, addr, tc64_zero_w, c);
}
static void tc64_init_slot(void *ctx, u32 slot) {
    struct TestCprep64Ctx *c = (struct TestCprep64Ctx *)ctx;
    RomGbaSaveNaviStatsInitCb(c->ewram, c->sl, slot, tc64_init_def, c);
}
static void tc64_log1(void *ctx) { struct TestCprep64Ctx *c = (struct TestCprep64Ctx *)ctx; c->log[c->n++] = 1u; }
static void tc64_log2(void *ctx) { struct TestCprep64Ctx *c = (struct TestCprep64Ctx *)ctx; c->log[c->n++] = 2u; }
static void tc64_log3(void *ctx) { struct TestCprep64Ctx *c = (struct TestCprep64Ctx *)ctx; c->log[c->n++] = 3u; }
static void tc64_log4(void *ctx, u32 hi, u32 lo) { (void)hi; (void)lo; ((struct TestCprep64Ctx *)ctx)->log[((struct TestCprep64Ctx *)ctx)->n++] = 4u; }
static void tc64_log5(void *ctx) { struct TestCprep64Ctx *c = (struct TestCprep64Ctx *)ctx; c->log[c->n++] = 5u; }
static void tc64_log6(void *ctx) { struct TestCprep64Ctx *c = (struct TestCprep64Ctx *)ctx; c->log[c->n++] = 6u; }
static void tc64_log7(void *ctx) { struct TestCprep64Ctx *c = (struct TestCprep64Ctx *)ctx; c->log[c->n++] = 7u; }
static u32  tc64_refuse(void *ctx, u8 card) {
    struct TestCprep64Ctx *c = (struct TestCprep64Ctx *)ctx;
    c->log[c->n++] = 800u + card;
    return (card == c->refusedCard) ? 1u : 0u;
}
static void tc64_apply_card(void *ctx, u8 card) {
    struct TestCprep64Ctx *c = (struct TestCprep64Ctx *)ctx;
    c->log[c->n++] = 900u + card;
}
static void tc64_log10(void *ctx) { struct TestCprep64Ctx *c = (struct TestCprep64Ctx *)ctx; c->log[c->n++] = 10u; }
static void tc64_log11(void *ctx, u32 hi, u32 lo) { (void)hi; (void)lo; ((struct TestCprep64Ctx *)ctx)->log[((struct TestCprep64Ctx *)ctx)->n++] = 11u; }

/* cprep101 test helpers */
struct TestCprep101Ctx {
    u32 n;
    u32 logOp[64];
    u32 logA[64];
    u32 logB[64];
    u32 logC[64];
    u32 mapAddr;
    u32 boundsRet;
    u32 overlapRet;
    u32 overlapPart;
    u32 keyHit;
    u32 rngSeq[4];
    u32 rngIdx;
    u32 cost1Ret;
    u32 cost2Ret;
    u32 type2Ret;
    u32 acf4R0, acf4R1, acf4R3;
    u32 flagRet;
    u32 menuObjRet;
};

static u32 tc101_memmap(void *ctx, u32 progId) {
    struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx;
    u32 i = c->n++; c->logOp[i] = 1u; c->logA[i] = progId;
    return c->mapAddr;
}
static u32 tc101_bounds(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3) {
    struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx;
    u32 i = c->n++; c->logOp[i] = 2u; c->logA[i] = r0; c->logB[i] = r1; c->logC[i] = (r2 << 8) | r3;
    return c->boundsRet;
}
static u32 tc101_overlap(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3, u32 *outPart) {
    struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx;
    u32 i = c->n++; c->logOp[i] = 3u; c->logA[i] = r0; c->logB[i] = r1; c->logC[i] = (r2 << 8) | r3;
    if (outPart) *outPart = c->overlapPart;
    return c->overlapRet;
}
static void tc101_oam(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3) {
    struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx;
    u32 i = c->n++; c->logOp[i] = 4u; c->logA[i] = r0; c->logB[i] = r1; c->logC[i] = (r2 << 8) | r3;
}
static void tc101_sfx(void *ctx, u32 sfx) {
    struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx;
    u32 i = c->n++; c->logOp[i] = 5u; c->logA[i] = sfx;
}
static u32 tc101_keytest(void *ctx, u32 bOff, u32 fOff, u32 r5) {
    struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx;
    u32 i = c->n++; c->logOp[i] = 6u; c->logA[i] = (bOff << 8) | fOff; c->logB[i] = r5;
    return c->keyHit;
}
static void tc101_setflag(void *ctx, u32 hi, u32 lo) {
    struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx;
    u32 i = c->n++; c->logOp[i] = 7u; c->logA[i] = (hi << 8) | lo;
}
static void tc101_clrflag(void *ctx, u32 hi, u32 lo) {
    struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx;
    u32 i = c->n++; c->logOp[i] = 8u; c->logA[i] = (hi << 8) | lo;
}
static void tc101_v0(void *ctx) { struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx; c->logOp[c->n++] = 10u; }
static void tc101_v1(void *ctx) { struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx; c->logOp[c->n++] = 11u; }
static void tc101_redraw(void *ctx, u32 s, u32 r5) { struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx; u32 i = c->n++; c->logOp[i] = 12u; c->logA[i] = s; c->logB[i] = r5; }
static u32 tc101_cursor(void *ctx, u32 x, u32 y, u32 r2, u32 r3) {
    struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx;
    u32 i = c->n++; c->logOp[i] = 13u; c->logA[i] = (x << 16) | y; c->logB[i] = r2; c->logC[i] = r3;
    return r2 + 1u;
}
static void tc101_r5a(void *ctx, u32 r5) { struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx; u32 i = c->n++; c->logOp[i] = 14u; c->logA[i] = r5; }
static void tc101_v2(void *ctx) { struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx; c->logOp[c->n++] = 15u; }
static void tc101_scroll(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3, u32 r4, u32 r6, u32 r7) {
    struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx;
    u32 i = c->n++; c->logOp[i] = 16u; c->logA[i] = (r0 << 8) | r1; c->logB[i] = (r2 << 8) | r3; c->logC[i] = (r4 << 16) | (r6 << 8) | r7;
}
static void tc101_dma(void *ctx, u32 src, u32 dst, u32 sz) {
    struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx;
    u32 i = c->n++; c->logOp[i] = 17u; c->logA[i] = src; c->logB[i] = dst; c->logC[i] = sz;
}
static void tc101_copyw(void *ctx, u32 src, u32 dst, u32 sz) {
    struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx;
    u32 i = c->n++; c->logOp[i] = 18u; c->logA[i] = src; c->logB[i] = dst; c->logC[i] = sz;
}
static u32 tc101_rng(void *ctx) {
    struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx;
    u32 v = c->rngSeq[c->rngIdx++];
    u32 i = c->n++; c->logOp[i] = 19u; c->logA[i] = v;
    return v;
}
static u32 tc101_cost1(void *ctx, u32 r0, u32 r1, u32 cnt, u32 rec) {
    struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx;
    u32 i = c->n++; c->logOp[i] = 20u; c->logA[i] = (r0 << 16) | r1; c->logB[i] = cnt; c->logC[i] = rec;
    return c->cost1Ret;
}
static u32 tc101_cost2(void *ctx, u32 r0, u32 r1, u32 cnt, u32 rec) {
    struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx;
    u32 i = c->n++; c->logOp[i] = 21u; c->logA[i] = (r0 << 16) | r1; c->logB[i] = cnt; c->logC[i] = rec;
    return c->cost2Ret;
}
static void tc101_zf(void *ctx, u32 dst, u32 sz) {
    struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx;
    u32 i = c->n++; c->logOp[i] = 22u; c->logA[i] = dst; c->logB[i] = sz;
}
static u32 tc101_type2(void *ctx, u32 r0, u32 r1) {
    struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx;
    u32 i = c->n++; c->logOp[i] = 23u; c->logA[i] = r0; c->logB[i] = r1;
    return c->type2Ret;
}
static void tc101_acf4(void *ctx, u32 r0, u32 r2, u32 r4, u32 r5, u32 *o0, u32 *o1, u32 *o3) {
    struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx;
    u32 i = c->n++; c->logOp[i] = 24u; c->logA[i] = (r0 << 16) | r2; c->logB[i] = r4; c->logC[i] = r5;
    *o0 = c->acf4R0; *o1 = c->acf4R1; *o3 = c->acf4R3;
}
static u32 tc101_testflag(void *ctx, u32 flagId) {
    struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx;
    u32 i = c->n++; c->logOp[i] = 25u; c->logA[i] = flagId;
    return c->flagRet;
}
static void tc101_drawtext(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3, u32 w, u32 h, u32 font, u32 r7) {
    struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx;
    u32 i = c->n++; c->logOp[i] = 26u; c->logA[i] = (r1 << 16) | (w << 8) | h; c->logB[i] = r2; c->logC[i] = font | r7 | (r0 ^ r0) | (r3 ^ r3);
}
static void tc101_r5b(void *ctx, u32 r5) { struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx; u32 i = c->n++; c->logOp[i] = 27u; c->logA[i] = r5; }
static void tc101_r5c(void *ctx, u32 r5) { struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx; u32 i = c->n++; c->logOp[i] = 28u; c->logA[i] = r5; }
static void tc101_r5d(void *ctx, u32 r5) { struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx; u32 i = c->n++; c->logOp[i] = 29u; c->logA[i] = r5; }
static u32 tc101_menuobj(void *ctx, u32 objId) {
    struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx;
    u32 i = c->n++; c->logOp[i] = 30u; c->logA[i] = objId;
    return c->menuObjRet;
}
static void tc101_arrow(void *ctx, u32 x, u32 y, u32 r2) {
    struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx;
    u32 i = c->n++; c->logOp[i] = 31u; c->logA[i] = (x << 8) | y; c->logB[i] = r2;
}
static void tc101_ind(void *ctx, u32 target, u32 r0, u32 origR0) {
    struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx;
    u32 i = c->n++; c->logOp[i] = 32u; c->logA[i] = target; c->logB[i] = r0; c->logC[i] = origR0;
}
static void tc101_c6c0(void *ctx, u32 r1) {
    struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx;
    u32 i = c->n++; c->logOp[i] = 33u; c->logA[i] = r1;
}
static u32 tc101_divmod(void *ctx, u32 num, u32 den) {
    struct TestCprep101Ctx *c = (struct TestCprep101Ctx *)ctx;
    u32 i = c->n++; c->logOp[i] = 34u; c->logA[i] = num; c->logB[i] = den;
    return den ? (num % den) : 0u;
}

int main(void) {
    test_progress_and_flags();
    test_input_and_memory();
    test_save_inventory_and_souls();
    test_battle_score_and_id_raise();
    test_world_tournaments_and_md();
    test_shop_and_navicust();
    test_battle_grid_and_damage();
    test_custom_screen_and_pa();
    test_emotion_and_karma();
    test_enemy_ai_and_sp_scaling();
    test_text_script_decoder();
    test_lz77_and_battle_loop();
    test_chips_and_map();
    test_oam_dma_and_folder();
    test_library_and_status();
    test_subchips_and_battle_turn();
    test_sound_and_trader();
    test_mail_stats_and_projectiles();
    test_camera_rewards_and_virus_ai();
    test_boss_patterns_and_fade();
    test_fixed_math();
    test_chip_effects_souls_and_npc();
    test_chip_combo_and_net_security();
    test_link_battle_and_pet_upgrades();
    test_friendly_matches_and_navicust_bugs();
    test_anim_bracket_and_counter();
    test_obstacle_save_slots_and_cutscene_vm();
    test_chip_attacks_and_duo_bass();
    test_map_collision_and_pet_menu();
    test_soul_navi_ai_and_npc_vm();
    test_map_vm_pa_catalog_and_battle_sim();
    test_chip_attacks2();
    test_panel_hazards();
    test_rom_traced_engine();
    test_custom_unite_rom();

    /* C4-B2 & C3-B4 C-prep: ROM-traced MapScript VM, NPC VM, Cutscene VM & Soul/Emotion rules */
    {
        /* 1. core_map_script_vm_rom.c */
        struct RomMapScriptVmRam msVm;
        struct RomMapScriptMemView mem;
        struct RomEventFlags ef;
        u8 romBuf[64];
        u8 ewramBuf[256];
        u8 gs[0x60];
        u8 prog[0x40];
        u8 unOp = 0u;

        memset(&msVm, 0, sizeof(msVm));
        memset(&mem, 0, sizeof(mem));
        RomEventFlagsClearAll(&ef);
        memset(romBuf, 0, sizeof(romBuf));
        memset(ewramBuf, 0, sizeof(ewramBuf));
        memset(gs, 0, sizeof(gs));
        memset(prog, 0, sizeof(prog));

        /* Script at 0x08000000:
         *  0x00: 0x1C 0xFF 0x17 0x00  (SetFlag 0x0017)
         *  0x04: 0x03 0xFF 0x17 0x00 0x10 0x00 0x00 0x08 (JumpIfFlagSet 0x17 -> 0x08000010)
         *  0x10: 0x24 0x04 0x00 0x00 0x02 0xAB (WriteMemU8 0x02000004 = 0xAB)
         *  0x16: 0x00 (End) */
        romBuf[0] = 0x1Cu; romBuf[1] = 0xFFu; romBuf[2] = 0x17u; romBuf[3] = 0x00u;
        romBuf[4] = 0x03u; romBuf[5] = 0xFFu; romBuf[6] = 0x17u; romBuf[7] = 0x00u;
        romBuf[8] = 0x10u; romBuf[9] = 0x00u; romBuf[10] = 0x00u; romBuf[11] = 0x08u;
        romBuf[0x10] = 0x24u; romBuf[0x11] = 0x04u; romBuf[0x12] = 0x00u; romBuf[0x13] = 0x00u;
        romBuf[0x14] = 0x02u; romBuf[0x15] = 0xABu;
        romBuf[0x16] = 0x00u;

        mem.rom = romBuf; mem.romSize = sizeof(romBuf);
        mem.ewram = ewramBuf; mem.eventFlags = &ef;
        mem.gameState = gs; mem.progress = prog;
        assert(RomMapScriptInitAndRun(&msVm, &mem, 0x08000000u, 0u, 16u, &unOp) == 4u);
        assert(unOp == 0xFFu && RomEventFlagTest(&ef, 0x17u) == 1u && ewramBuf[4] == 0xABu);

        /* 2. core_npc_vm_rom.c */
        {
            struct RomNpcObjRam npc;
            struct RomNpcVmMemView nmem;
            u8 npcRom[32];
            memset(&npc, 0, sizeof(npc));
            memset(&nmem, 0, sizeof(nmem));
            memset(npcRom, 0, sizeof(npcRom));
            /* 0x00: 0x16 0x03 (SetFacing 3), 0x02: 0x18 0x07 (SetTalk 7), 0x04: 0x06 0x20 0x00 (SetFlag 0x20), 0x07: 0x00 (Yield) */
            npcRom[0] = 0x16u; npcRom[1] = 0x03u;
            npcRom[2] = 0x18u; npcRom[3] = 0x07u;
            npcRom[4] = 0x06u; npcRom[5] = 0x20u; npcRom[6] = 0x00u;
            npcRom[7] = 0x00u;
            nmem.rom = npcRom; nmem.romSize = sizeof(npcRom); nmem.eventFlags = &ef;
            RomNpcInitScript(&npc, 0x08000000u);
            assert(RomNpcRunPrimary(&npc, &nmem, 16u, &unOp) == 4u && unOp == 0xFFu);
            assert(npc.raw[0x14] == 3u && npc.raw[0x1C] == 7u && npc.raw[0x19] == 1u && RomEventFlagTest(&ef, 0x20u) == 1u);
            npc.raw[0x1F] = 1u; npc.raw[0x22] = 2u; npc.raw[0x23] = 0u;
            RomNpcWaitTimerStep(&npc); assert(npc.raw[0x1F] == 1u && npc.raw[0x22] == 1u);
            RomNpcWaitTimerStep(&npc); assert(npc.raw[0x1F] == 0u && npc.raw[0x22] == 0u);
        }

        /* 3. core_cutscene_vm_rom.c */
        {
            struct RomCutsceneVmRam csVm;
            u8 csRom[32];
            memset(csRom, 0, sizeof(csRom));
            /* 0x00: 0x02 0xFF 0x01 (WaitFramesU8 = 1: waits 2 frames because signed >= 0), 0x03: 0x00 (End) */
            csRom[0] = 0x02u; csRom[1] = 0xFFu; csRom[2] = 0x01u;
            csRom[3] = 0x00u;
            mem.rom = csRom; mem.romSize = sizeof(csRom);
            RomCutsceneStart(&csVm, 0x08000000u, 0x42u, 0u);
            assert(RomCutsceneIsActive(&csVm) == 0x08000000u);
            assert(csVm.raw[0x20] == 0xDCu && csVm.raw[0x34] == 0x44u); /* RS idle/init34 */
            RomCutsceneStepFrame(&csVm, &mem, 0u, 0u, 16u, NULL, NULL, &unOp); /* rem 1->0 (>=0: waits) */
            assert(unOp == 0xFFu && RomCutsceneTestWaitBit(&csVm, 0u) == 1u && RomCutsceneIsActive(&csVm) == 0x08000000u);
            assert(csVm.raw[0x12] == 4u);
            RomCutsceneStepFrame(&csVm, &mem, 0u, 0u, 16u, NULL, NULL, &unOp); /* rem 0->-1 (<0: advances to 0x00 End) */
            assert(unOp == 0xFFu && RomCutsceneIsActive(&csVm) == 1u);
            RomCutsceneFinishIfEnded(&csVm);
            assert(RomCutsceneIsActive(&csVm) == 0u);
            /* BM versioned addresses (+4): idle=0x0802C2E0, init34=0x0802BD48 */
            RomCutsceneStart(&csVm, 0x08000000u, 0x42u, 1u);
            assert(csVm.raw[0x20] == 0xE0u && csVm.raw[0x34] == 0x48u);
            RomCutsceneEnd(&csVm, 1u);
            assert(csVm.raw[0x20] == 0xE0u);
        }

        /* 4. core_soul_rules_rom.c */
        {
            struct RomChipRecord44 ctab[4];
            struct RomBattleHandQueueDmg hq;
            const u8 rsFlags[12] = { 0x17u,0x18u,0x19u,0x1Au,0x1Bu,0x1Cu, 0xFFu,0xFFu,0xFFu,0xFFu,0xFFu,0xFFu };
            u16 dmg = 100u;
            u8 mood = 0xFFu, clrAng = 0u, fail = 0u, syn = 0u;
            u32 sbits = 0u;

            memset(ctab, 0, sizeof(ctab));
            memset(&hq, 0, sizeof(hq));
            ctab[1].flags09 = 0x02u; ctab[1].subKind = 0x0Cu; /* Null */
            ctab[2].flags09 = 0x02u; ctab[2].subKind = 0x08u; /* Break */
            ctab[3].flags09 = 0x02u; ctab[3].subKind = 0x0Au; /* Wind */
            hq.chips[0] = 1u; hq.dmg[0] = 40u;
            hq.chips[1] = 2u; hq.dmg[1] = 80u;
            hq.chips[2] = 3u; hq.dmg[2] = 50u;
            hq.chips[3] = 0xFFFFu;

            assert(RomSoulUniteFindForKind(0x04u, &ef, rsFlags, 0u) == 1u); /* RollSoul (flag 0x17 already set) */
            assert(RomSoulBoostHandNull10(&hq, ctab, 4u) == 1u && hq.dmg[0] == 50u);
            assert(RomSoulBoostHandNullBreak30(&hq, ctab, 4u) == 2u && hq.dmg[0] == 80u && hq.dmg[1] == 110u);
            assert(RomSoulBoostHandWind10(&hq, ctab, 4u) == 1u && hq.dmg[2] == 60u);

            assert(RomEmotionApplyChip2xRule(0x02u, 2u, &dmg, &mood, &clrAng) == 2u && dmg == 0x8064u && mood == 0x99u);
            assert(RomChipCheckKarmaUse470(469, 1u, 0x05u, &fail) == 0x20u && fail == 1u);
            assert(RomChipCheckKarmaUse470(470, 1u, 0x05u, &fail) == 0x05u && fail == 0u);
            assert(RomChipCheckKarmaHeld480(479, 1u) == 0u && RomChipCheckKarmaHeld480(480, 1u) == 1u);
            assert(RomChipCheckKarmaHeld480(479, 2u) == 1u && RomChipCheckKarmaHeld480(480, 2u) == 0u);
            assert(RomEmotionCheckSynchroAura(0u, 0u, 0u, 100u, 2u, 1u, 0u, &syn, &sbits) == 1u && syn == 1u && sbits == 1u);
        }
    }
    test_ewram_list_and_sprite_cache();

    /* cprep2 A1-A6 fixes verification */
    {
        u8 alive[2] = { 0u, 1u };
        u16 tmaps[4][1024];
        u16 tileSrc[2] = { 0x1234u, 0x5678u };
        struct RomPanelStepCellState pc;
        u8 disp = 0u, ref = 0u, sfx = 0u;
        struct RomSpriteObj sp;

        /* A1: RomBattleSideCountDown wraps 0 -> 0xFF */
        RomBattleSideCountDown(alive, 0u);
        assert(alive[0] == 0xFFu);

        /* A2: RomBattleScaleByPlaythrough caps at 0xFF */
        assert(RomBattleScaleByPlaythrough(200u, 0u, 2u) == 0xFFu);
        assert(RomBattleScaleByPlaythrough(200u, 0x80u, 2u) == 200u);

        /* A3: RomPanelStepCell (type 8 lava +0xE & type 0xA sand +0x12) */
        memset(&pc, 0, sizeof(pc));
        pc.type00 = 8u; pc.lavaTimer0E = 1u;
        assert(RomPanelStepCell(&pc, &disp, &ref, &sfx) == 2u && pc.type00 == 2u && ref == 1u && sfx == 0u);
        memset(&pc, 0, sizeof(pc));
        pc.type00 = 0x0Au; pc.sandTimer12 = 0x8001u; pc.flags04 = 0x00800000u; /* armed + occupant -> clears bit 15, dec 1->0 -> reverts */
        assert(RomPanelStepCell(&pc, &disp, &ref, &sfx) == 2u && pc.type00 == 2u && ref == 1u);

        /* A4: RomBgTilemapWriteRowWrap / ColWrap do-while writes 1 entry for count <= 0 */
        memset(tmaps, 0, sizeof(tmaps));
        RomBgTilemapWriteRowWrap(tmaps, 0u, 1u, 2u, tileSrc, 0);
        assert(tmaps[0][(2u << 5) | 1u] == 0x1234u);
        RomBgTilemapWriteColWrap(tmaps, 1u, 3u, 4u, tileSrc, -1);
        assert(tmaps[1][(4u << 5) | 3u] == 0x1234u);

        /* A6: Sprite setters unmasked OR */
        memset(&sp, 0, sizeof(sp));
        RomSpriteObjSetPriority(&sp, 0x05u); /* (5 << 2) = 0x14 unmasked */
        assert(sp.attr2Hi == 0x14u);
        RomSpriteObjSetPaletteBankRaw(&sp, 0x31u); /* clears 0xF0, ORs 0x31 unmasked */
        assert(sp.attr2Hi == (0x04u | 0x31u));
        RomSpriteObjSetFlip(&sp, 0x05u); /* attr1Hi gets 0x50 unmasked; flags16 gets 0x50 & 0x30 = 0x10 */
        assert(sp.attr1Hi == 0x50u && sp.flags16 == 0x10u);
    }

    /* cprep2 B1: core_ngplus_rom.c (15 NG+ Backup/Restore pairs) */
    {
        static u8 ngEwram[0x40000];
        u32 sl = 0x02009000u;
        u32 r7 = 0x0202A000u;
        u32 r7End;
        u32 efAddr = 0x02003000u;
        u32 gsAddr = 0x02008000u;
        u32 prAddr = 0x02008200u;

        memset(ngEwram, 0, sizeof(ngEwram));
        /* Populate Toolkit slots */
        ngEwram[(sl + 0x40u) - 0x02000000u] = (u8)(gsAddr & 0xFFu); ngEwram[(sl + 0x41u) - 0x02000000u] = (u8)(gsAddr >> 8);
        ngEwram[(sl + 0x42u) - 0x02000000u] = (u8)(gsAddr >> 16);   ngEwram[(sl + 0x43u) - 0x02000000u] = (u8)(gsAddr >> 24);
        ngEwram[(sl + 0x44u) - 0x02000000u] = (u8)(prAddr & 0xFFu); ngEwram[(sl + 0x45u) - 0x02000000u] = (u8)(prAddr >> 8);
        ngEwram[(sl + 0x46u) - 0x02000000u] = (u8)(prAddr >> 16);   ngEwram[(sl + 0x47u) - 0x02000000u] = (u8)(prAddr >> 24);
        ngEwram[(sl + 0x48u) - 0x02000000u] = (u8)(efAddr & 0xFFu); ngEwram[(sl + 0x49u) - 0x02000000u] = (u8)(efAddr >> 8);
        ngEwram[(sl + 0x4Au) - 0x02000000u] = (u8)(efAddr >> 16);   ngEwram[(sl + 0x4Bu) - 0x02000000u] = (u8)(efAddr >> 24);

        /* Set RS SoulPool flag 0x18 (byte 3, bit 7 = 0x80) and tournament flag 0x15D0 + 0x2D */
        ngEwram[(efAddr + (0x18u >> 3)) - 0x02000000u] |= (u8)(0x80u >> (0x18u & 7u));
        ngEwram[(efAddr + (0x15D0u >> 3)) - 0x02000000u] |= (u8)(0x80u >> (0x15D0u & 7u));
        ngEwram[(efAddr + (0x2Du >> 3)) - 0x02000000u] |= (u8)(0x80u >> (0x2Du & 7u));
        ngEwram[0x020073A0u - 0x02000000u] = 0x5Au;
        ngEwram[(prAddr + 0x0Du) - 0x02000000u] = 3u; /* playthrough */

        r7End = RomNgPlusBackupTournamentFlags(ngEwram, sl, r7);
        assert(r7End == r7 + 14u);
        assert(RomNgPlusBackupSoulPool(ngEwram, sl, r7End, 0u) == r7End + 0x30u);
        assert(RomNgPlusBackupSoulPool(ngEwram, sl, r7End, 1u) == r7End); /* BM flag 0x21 clear */
        assert(RomNgPlusBackupCoreStats(ngEwram, sl, 0x0202B000u) == 0x0202B068u);

        /* Wipe and restore */
        ngEwram[0x020073A0u - 0x02000000u] = 0u;
        ngEwram[(prAddr + 0x0Du) - 0x02000000u] = 0u;
        assert(RomNgPlusRestoreTournamentFlags(ngEwram, sl, r7) == r7End);
        assert((ngEwram[(efAddr + (0x75u >> 3)) - 0x02000000u] & (u8)(0x80u >> (0x75u & 7u))) != 0u);
        assert((ngEwram[(efAddr + (0x81u >> 3)) - 0x02000000u] & (u8)(0x80u >> (0x81u & 7u))) != 0u);
        assert(RomNgPlusRestoreSoulPool(ngEwram, sl, r7End, 0u) == r7End + 0x30u);
        assert(ngEwram[0x020073A0u - 0x02000000u] == 0x5Au);
        assert(RomNgPlusRestoreCoreStats(ngEwram, sl, 0x0202B000u) == 0x0202B068u);
        assert(ngEwram[(prAddr + 0x0Du) - 0x02000000u] == 3u);

        /* cprep2 B3: core_camera_scroll_rom.c (0x080260BC..0x08026142) */
        {
            u32 rndAddr = 0x02008400u;
            u32 camAddr = 0x02008500u;
            ngEwram[(sl + 8u) - 0x02000000u] = (u8)(rndAddr & 0xFFu); ngEwram[(sl + 9u) - 0x02000000u] = (u8)(rndAddr >> 8);
            ngEwram[(sl + 10u) - 0x02000000u] = (u8)(rndAddr >> 16);  ngEwram[(sl + 11u) - 0x02000000u] = (u8)(rndAddr >> 24);
            ngEwram[(sl + 12u) - 0x02000000u] = (u8)(camAddr & 0xFFu); ngEwram[(sl + 13u) - 0x02000000u] = (u8)(camAddr >> 8);
            ngEwram[(sl + 14u) - 0x02000000u] = (u8)(camAddr >> 16);   ngEwram[(sl + 15u) - 0x02000000u] = (u8)(camAddr >> 24);
            ngEwram[(camAddr + 4u) - 0x02000000u] = 0x34u; ngEwram[(camAddr + 5u) - 0x02000000u] = 0x12u;
            ngEwram[(camAddr + 6u) - 0x02000000u] = 0x78u; ngEwram[(camAddr + 7u) - 0x02000000u] = 0x56u;
            RomCameraApplyScrollAll3(ngEwram, sl);
            assert(ngEwram[(rndAddr + 0x10u) - 0x02000000u] == 0x34u && ngEwram[(rndAddr + 0x1Au) - 0x02000000u] == 0x78u);
            RomCameraApplyScrollBg01(ngEwram, sl);
            assert(ngEwram[(rndAddr + 0x14u) - 0x02000000u] == 0x34u && ngEwram[(rndAddr + 0x18u) - 0x02000000u] == 0u);
            RomCameraApplyScrollBg1Only(ngEwram, sl);
            assert(ngEwram[(rndAddr + 0x10u) - 0x02000000u] == 0u && ngEwram[(rndAddr + 0x14u) - 0x02000000u] == 0x34u);
            RomCameraApplyScrollBg0Only(ngEwram, sl);
            assert(ngEwram[(rndAddr + 0x10u) - 0x02000000u] == 0x34u && ngEwram[(rndAddr + 0x14u) - 0x02000000u] == 0u);
        }

        /* cprep2 B2: core_sprite_loader_rom.c (LoadList) */
        {
            u8 fakeRom[64];
            memset(fakeRom, 0, sizeof(fakeRom));
            /* spriteLists[0] = 0x08000010; subTable[0] = 0x88000020 (compressed); lzHdr at 0x20 = 0x00004010 (64B) */
            fakeRom[0] = 0x10u; fakeRom[3] = 0x08u;
            fakeRom[0x10] = 0x20u; fakeRom[0x13] = 0x88u;
            fakeRom[0x20] = 0x10u; fakeRom[0x21] = 0x40u; /* size 0x40 */
            /* list at 0x30: (0, 0), 0xFF */
            fakeRom[0x30] = 0x00u; fakeRom[0x31] = 0x00u; fakeRom[0x32] = 0xFFu;
            u32 dataOut = 0u, lastKeyOut = 0u;
            RomGbaSpriteCacheInit(ngEwram, 0x0200F720u, 0x02020000u);
            assert(RomGbaSpriteCacheLoadList(ngEwram, fakeRom, sizeof(fakeRom), 0x08000000u, 0x08000030u, NULL, NULL) == 1u);
            assert(ngEwram[0x0200F720u - 0x02000000u] == 1u);
            assert(RomGbaSpriteCacheLookup(ngEwram, 0x0200F720u, 0x0000u, &dataOut, &lastKeyOut) == 0);
            assert(dataOut == 0x02020004u);
        }

        /* cprep2 B4: core_status_effects_rom.c */
        {
            u32 act = 0x02014000u;
            u32 col = 0x02014100u;
            u8 fxMask = 0u;
            memset(ngEwram + (act - 0x02000000u), 0, 0x200u);
            /* [act + 0x54] = col */
            ngEwram[(act + 0x54u) - 0x02000000u] = (u8)(col & 0xFFu);
            ngEwram[(act + 0x55u) - 0x02000000u] = (u8)((col >> 8) & 0xFFu);
            ngEwram[(act + 0x56u) - 0x02000000u] = (u8)((col >> 16) & 0xFFu);
            ngEwram[(act + 0x57u) - 0x02000000u] = (u8)((col >> 24) & 0xFFu);

            RomStatusBarrierSet(ngEwram, act, 6u); /* LifeAura: hp=1, thresh=200, dur=0xBB8 */
            assert(ngEwram[(col + 4u) - 0x02000000u] == 6u);
            assert(ngEwram[(col + 0x20u) - 0x02000000u] == 1u);
            assert(ngEwram[(col + 0x22u) - 0x02000000u] == 200u);

            RomStatusApplyAilmentCode(ngEwram, act, act, 0x10u); /* Group 1 tier 0: 90f stun, mask 0x08 */
            assert(RomStatusGetAilmentBits(ngEwram, act) == 0x08u);
            assert(ngEwram[(col + 0x10u) - 0x02000000u] == 90u);

            RomStatusStepAllTimed(ngEwram, act, &fxMask);
            assert((RomStatusGetBits(ngEwram, act) & 0x0800u) != 0u);
            assert(ngEwram[(act + 9u) - 0x02000000u] == 4u);
            assert(ngEwram[(col + 0x10u) - 0x02000000u] == 89u);
            assert(fxMask == 0u);

            /* Shadow timer: trigger via ailment bit 2 -> 120f, decrement to 0 -> playSfx if status&2 */
            RomStatusSetAilmentBits(ngEwram, act, 2u);
            assert(RomStatusStepShadowTimer(ngEwram, act) == 0u);
            assert((RomStatusGetBits(ngEwram, act) & 0x0200u) != 0u);
            ngEwram[(col + 0x18u) - 0x02000000u] = 1u;
            ngEwram[(col + 0x19u) - 0x02000000u] = 0u;
            RomStatusSetBits(ngEwram, act, 2u);
            assert(RomStatusStepShadowTimer(ngEwram, act) == 1u);
            assert((RomStatusGetBits(ngEwram, act) & 0x0202u) == 0u);

            RomStatusClearAllAilments(ngEwram, act);
            assert((RomStatusGetBits(ngEwram, act) & 0xE800u) == 0u);
            assert(ngEwram[(col + 0x10u) - 0x02000000u] == 0u);
        }

        /* cprep2 B5: core_custom_screen_rom.c */
        {
            u32 idx = 0u;
            memset(ngEwram + (0x02036170u - 0x02000000u), 0, 0x300u);
            memset(ngEwram + (0x0203BE80u - 0x02000000u), 0, 0x120u);

            RomCustomTilemapFillRect(ngEwram, 1u, 1u, 0x100u, 2u, 2u, 0u);
            assert(ngEwram[(0x02036170u + 0x1Eu + 2u) - 0x02000000u] == 0x00u);
            assert(ngEwram[(0x02036170u + 0x1Eu + 3u) - 0x02000000u] == 0x01u);

            RomCustomMarkUsedSoulBit(ngEwram, 3u); /* bit (1<<3)>>1 = 4 */
            assert(ngEwram[0x0203BF88u - 0x02000000u] == 4u);

            assert(RomCustomCodeTileAddr(0x1B, 0x0870C3C0u, 0x08020EDCu) == 0x08020EDCu);
            assert(RomCustomCodeTileAddr(2, 0x0870C3C0u, 0x08020EDCu) == 0x0870C440u);
            assert(RomCustomChipNameBank(0x0105u, 0x087481D8u, 0x08748C14u, &idx) == 0x08748C14u);
            assert(idx == 5u);

            /* Deal 3 chips from deck 0x0203BE80 into hand 0x02036440 */
            ngEwram[(0x02036440u + 0x11u) - 0x02000000u] = 3u;
            ngEwram[(0x0203BE80u + 0u) - 0x02000000u] = 0x01u;
            ngEwram[(0x0203BE80u + 2u) - 0x02000000u] = 0x02u;
            ngEwram[(0x0203BE80u + 4u) - 0x02000000u] = 0x03u;
            ngEwram[(0x0203BE80u + 6u) - 0x02000000u] = 0xFFu;
            ngEwram[(0x0203BE80u + 7u) - 0x02000000u] = 0xFFu;
            RomCustomDealHandFromDeck(ngEwram);
            assert(ngEwram[(0x02036440u + 0x20u) - 0x02000000u] == 0u);
            assert(ngEwram[(0x02036440u + 0x21u) - 0x02000000u] == 1u);
            assert(ngEwram[(0x02036440u + 0x22u) - 0x02000000u] == 2u);
            assert(ngEwram[(0x02036440u + 0x24u) - 0x02000000u] == 4u);
        }

        /* cprep2 B6: core_enemy_ai_rom.c */
        {
            u32 act = 0x02015000u;
            memset(ngEwram + (act - 0x02000000u), 0, 0x100u);
            memset(ngEwram + (0x02035B20u - 0x02000000u), 0, 0x200u);
            ngEwram[(act + 0x16u) - 0x02000000u] = 1u; /* side 1 */
            RomAiTakeSideData(ngEwram, act);
            assert(RomAiOfSideAddr(1u) == 0x02035BE0u);
            RomAiSetRequestBits(ngEwram, act, 0x15u);
            assert(RomAiGetRequestBits(ngEwram, act) == 0x15u);
            RomAiClearRequestBits(ngEwram, act, 0x05u);
            assert(RomAiGetRequestBits(ngEwram, act) == 0x10u);
            assert(RomAiKarmaPaletteTier(1000) == 4u);
            assert(RomAiKarmaPaletteTier(500) == 0u);
            assert(RomAiKarmaPaletteTier(470) == 3u);
            assert(RomAiKarmaPaletteTier(469) == 2u);
            assert(RomAiInRangeExclusiveLow(2, 5, 2) == 0u);
            assert(RomAiInRangeExclusiveLow(2, 5, 5) == 1u);
            assert(RomAiInRangeInclusive(2, 5, 2) == 1u);

            /* Mettaur: not queue head + V2 (version=1) -> guard state 0xA */
            ngEwram[(act + 4u) - 0x02000000u] = 1u;
            RomMettaurDecideState(ngEwram, act, 0u, 0u, 2u);
            assert(ngEwram[(act + 9u) - 0x02000000u] == 0x0Au);
            /* Mettaur: queue head, first turn -> wait state 7, timer 0x1E */
            RomMettaurDecideState(ngEwram, act, 1u, 0u, 2u);
            assert(ngEwram[(act + 9u) - 0x02000000u] == 7u);
            assert(ngEwram[(act + 7u) - 0x02000000u] == 0x1Eu);
            /* Mettaur: queue head, same row -> shockwave attack state 9 */
            ngEwram[(act + 0x13u) - 0x02000000u] = 2u;
            RomMettaurDecideState(ngEwram, act, 1u, 0u, 2u);
            assert(ngEwram[(act + 9u) - 0x02000000u] == 9u);
            assert(RomMettaurNextChaseRow(2u, 1u) == 1u);
            assert(RomMettaurNextChaseRow(2u, 3u) == 3u);

            /* cprep3 A8 (SetFlip mask on flags16) & B1-B3 */
            {
                struct RomSpriteObj sp;
                struct RomChipRecord44 rec;
                u8 csRam[128];
                u16 deck[4] = { 0x0011u, 0x0022u, 0xFFFFu, 0xFFFFu };
                memset(&sp, 0, sizeof(sp));
                RomSpriteObjSetFlip(&sp, 0x0Fu); /* attr1Hi gets 0xF0 unmasked; flags16 gets 0x30 masked */
                assert(sp.attr1Hi == 0xF0u && sp.flags16 == 0x30u);

                memset(&rec, 0, sizeof(rec));
                assert(RomCustomChipIsSoulKind(&rec) == 0u);
                rec.subKind = 0x0Fu;
                assert(RomCustomChipIsSoulKind(&rec) == 1u);

                memset(csRam, 0, sizeof(csRam));
                csRam[0x48] = 0x05u; /* < 0x20 -> 0x165 */
                assert(RomCustomReadHandOrSpecialChip(csRam, 0x48u, deck, NULL, NULL, NULL) == 0x165u);
                csRam[0x49] = 0x20u; /* >= 0x20 -> slot 0x20 -> deck[0] */
                csRam[0x20] = 0x02u; /* byteOff 2 -> deck[1] */
                assert(RomCustomReadHandOrSpecialChip(csRam, 0x49u, deck, NULL, NULL, NULL) == 0x0022u);

                assert(RomNaviGetSpecialPalette(0u) == 2u);
                assert(RomNaviGetSpecialPalette(1u) == 2u);
                assert(RomNaviGetSpecialPalette(2u) == 1u);
                assert(RomNaviGetPaletteNumber(0u) == 1u);
            }

            /* cprep4: A1-A6, B1-B5, and core_karma_record_rom.c */
            {
                struct RomEventFlags ef4;
                u32 flBase = 0x02016000u;
                u32 vmBase = 0x02016800u;
                u32 stBase = 0x0203BEC0u;
                u8 rec16[16];
                u8 opBuf[16];
                u32 pc4 = 0u;
                struct RomMapScriptMemView mv4;

                /* A1/A2: count <= 0 do-while semantics */
                RomEventFlagsClearAll(&ef4);
                RomEventFlagSetRange(&ef4, 10u, 0);
                assert(RomEventFlagTest(&ef4, 10u) == 1u && RomEventFlagTest(&ef4, 11u) == 0u);
                assert(RomEventFlagTestRangeAll(&ef4, 10u, 0) == 0u); /* 1 set != 0 */
                RomEventFlagClearRange(&ef4, 10u, -5);
                assert(RomEventFlagTest(&ef4, 10u) == 0u);
                assert(RomEventFlagTestRangeAll(&ef4, 10u, 0) == 1u); /* 0 set == 0 */

                /* A3: GBA EWRAM flags >= 0x1F00 */
                memset(ngEwram + (flBase - 0x02000000u), 0, 0x500u);
                RomGbaEventFlagSetRange(ngEwram, flBase, 0x1F00u, 0);
                assert(RomGbaEventFlagTest(ngEwram, flBase, 0x1F00u) == 1u);
                assert(RomGbaEventFlagTestRangeAll(ngEwram, flBase, 0x1F00u, 0) == 0u);
                RomGbaEventFlagClearRange(ngEwram, flBase, 0x1F00u, 1);
                assert(RomGbaEventFlagTest(ngEwram, flBase, 0x1F00u) == 0u);

                /* A4: past-VM + odd ldrh rotation */
                memset(ngEwram + (vmBase - 0x02000000u), 0, 0x100u);
                ngEwram[(vmBase + 0x40u) - 0x02000000u] = 0x34u;
                ngEwram[(vmBase + 0x41u) - 0x02000000u] = 0x12u;
                assert(RomGbaVmReadRegU16(ngEwram, vmBase, 0x40u) == 0x00001234u);
                assert(RomGbaVmReadRegU16(ngEwram, vmBase, 0x41u) == 0x34000012u);

                /* A5/A6: ARM7TDMI rotated ldrh/ldr and aligned strh/str */
                memset(&mv4, 0, sizeof(mv4));
                mv4.ewram = ngEwram;
                ngEwram[(vmBase + 0x80u) - 0x02000000u] = 0x78u;
                ngEwram[(vmBase + 0x81u) - 0x02000000u] = 0x56u;
                ngEwram[(vmBase + 0x82u) - 0x02000000u] = 0x34u;
                ngEwram[(vmBase + 0x83u) - 0x02000000u] = 0x12u;
                /* op 0x07 sizeMode=2 addr=vmBase+0x81 target=0x08001234 imm=0x78123456 (ror 8) */
                memset(opBuf, 0, sizeof(opBuf));
                opBuf[0] = 0x07u; opBuf[1] = 2u;
                opBuf[2] = (u8)((vmBase + 0x81u) & 0xFFu); opBuf[3] = (u8)(((vmBase + 0x81u) >> 8) & 0xFFu);
                opBuf[4] = (u8)(((vmBase + 0x81u) >> 16) & 0xFFu); opBuf[5] = (u8)(((vmBase + 0x81u) >> 24) & 0xFFu);
                opBuf[6] = 0x34u; opBuf[7] = 0x12u; opBuf[8] = 0x00u; opBuf[9] = 0x08u;
                opBuf[10] = 0x56u; opBuf[11] = 0x34u; opBuf[12] = 0x12u; opBuf[13] = 0x78u;
                pc4 = 0u;
                RomMsOp07_JumpIfMemEq(opBuf, &mv4, &pc4);
                assert(pc4 == 0x08001234u);
                /* op 0x25 WriteMemU16 at odd addr aligns down */
                opBuf[0] = 0x25u;
                opBuf[1] = (u8)((vmBase + 0x85u) & 0xFFu); opBuf[2] = (u8)(((vmBase + 0x85u) >> 8) & 0xFFu);
                opBuf[3] = (u8)(((vmBase + 0x85u) >> 16) & 0xFFu); opBuf[4] = (u8)(((vmBase + 0x85u) >> 24) & 0xFFu);
                opBuf[5] = 0xCDu; opBuf[6] = 0xABu;
                RomMsOp25_WriteMemU16(opBuf, &mv4, &pc4);
                assert(ngEwram[(vmBase + 0x84u) - 0x02000000u] == 0xCDu && ngEwram[(vmBase + 0x85u) - 0x02000000u] == 0xABu);

                /* B1/B2: GBA NaviStat past side>=2, offset>=0x40, odd ldrh/strh */
                memset(ngEwram + (stBase - 0x02000000u), 0, 0x120u);
                RomGbaNaviStatSetU16(ngEwram, stBase, 2u, 0x45u, 0xBEEFu);
                assert(RomGbaNaviStatGetU16(ngEwram, stBase, 2u, 0x44u) == 0x0000BEEFu);
                assert(RomGbaNaviStatGetU16(ngEwram, stBase, 2u, 0x45u) == 0xEF0000BEu);

                /* B3/B4/B5: full u32 delta, side, chipId */
                assert(RomMoodAddClampedFF(0x80u, 0x00000100u, 0u) == 0xFFu);
                assert(RomMoodAddClampedFF(0x80u, 0xFFFFFFF0u, 0u) == 0x70u); /* signed -16 */
                assert(RomMoodSubClamped1(0x80u, 0x00000200u, 0u) == 1u);
                assert(RomBattleChipQueueAddr(0x100u) == 0x02035CB0u + 0x100u * 0x50u);
                assert(RomBattleAiAddrOfSide(0x100u) == 0x02035B20u + 0x100u * 0xC0u);
                assert(RomGbaChipRecordAddr(0x080197ECu, 0x400u) == 0x080197ECu + 0x400u * 0x2Cu);

                /* core_karma_record_rom.c */
                memset(rec16, 0xAA, sizeof(rec16));
                RomEmotionRecordArm(rec16, 0x1234u, 0xDEADBEEFu);
                assert(rec16[0] == 0u && rec16[1] == 0u && rec16[2] == 0xAAu && rec16[3] == 0u);
                assert(rec16[4] == 0x34u && rec16[5] == 0x12u && rec16[8] == 0xEFu && rec16[11] == 0xDEu);
            }

            /* cprep5: A1-A3 (Custom Screen OAM/DMA, Status CollRegion) & B1-B3 */
            {
                static u8 iw5[0x8000];
                u8 fakeRom5[128];
                u32 cAddr = 0x02017000u;
                u32 sl5   = 0x02017200u;
                u32 p8    = 0x02017300u;
                u32 act5  = 0x02017400u;
                u32 col5  = 0x02017500u;

                memset(iw5, 0, sizeof(iw5));
                memset(fakeRom5, 0, sizeof(fakeRom5));
                memset(ngEwram + (cAddr - 0x02000000u), 0, 0x600u);

                /* 0x0801EECC: [[sl+8]+0x18] = 0x10 (<= 0x28) -> pushes 1 draw cmd */
                ngEwram[(sl5 + 8u) - 0x02000000u] = (u8)(p8 & 0xFFu);
                ngEwram[(sl5 + 9u) - 0x02000000u] = (u8)((p8 >> 8) & 0xFFu);
                ngEwram[(sl5 + 10u) - 0x02000000u] = (u8)((p8 >> 16) & 0xFFu);
                ngEwram[(sl5 + 11u) - 0x02000000u] = (u8)((p8 >> 24) & 0xFFu);
                ngEwram[(p8 + 0x18u) - 0x02000000u] = 0x10u;
                RomCustomDrawGaugeScroll(ngEwram, iw5, sl5);
                assert(iw5[0x2038] == 1u);

                /* 0x0801EF00: state=4 (not 0x18/0x1C) -> pushes 1 more draw cmd */
                ngEwram[(cAddr + 2u) - 0x02000000u] = 4u;
                RomCustomDrawOkButton(ngEwram, iw5, cAddr, 0x08707820u, NULL, NULL);
                assert(iw5[0x2038] == 2u);

                /* 0x0801F59C: 0x1FF -> blankIconAddr */
                assert(RomCustomGetChipIconAddr(0x01FFu, fakeRom5, sizeof(fakeRom5), 0x08000000u, 0x0870CAC0u) == 0x0870CAC0u);

                /* 0x08012ED0 / 0x08012860: CollRegionSet + NormalizeHitPower (bit 15 doubles, bit 14 sets +0x0E=0x12) */
                ngEwram[(act5 + 0x54u) - 0x02000000u] = (u8)(col5 & 0xFFu);
                ngEwram[(act5 + 0x55u) - 0x02000000u] = (u8)((col5 >> 8) & 0xFFu);
                ngEwram[(act5 + 0x56u) - 0x02000000u] = (u8)((col5 >> 16) & 0xFFu);
                ngEwram[(act5 + 0x57u) - 0x02000000u] = (u8)((col5 >> 24) & 0xFFu);
                ngEwram[(act5 + 0x2Cu) - 0x02000000u] = 0x32u;
                ngEwram[(act5 + 0x2Du) - 0x02000000u] = 0xC0u; /* bit 15 + bit 14 + 0x0032 */
                fakeRom5[8] = 0x55u; /* region=1, side=0 */
                RomStatusCollRegionSet(ngEwram, fakeRom5, sizeof(fakeRom5), 0x08000000u, act5, 1u, 2u, 7u);
                assert(ngEwram[(col5 + 0x58u) - 0x02000000u] == 0x55u);
                assert(ngEwram[(col5 + 0x0Eu) - 0x02000000u] == 0x12u && ngEwram[(col5 + 0x0Cu) - 0x02000000u] == 0u);
                assert(ngEwram[(col5 + 0x1Eu) - 0x02000000u] == 0x64u); /* (0x0032 << 1) = 0x0064 */

                /* B1: 0x0800DA9A, B2: 0x0800F5A6/F5B0, B3: 0x08022D68 */
                RomGbaApplySoulPassives02(ngEwram, act5);
                assert(RomGbaNaviStatGetU8(ngEwram, 0x0203BEC0u, 0u, 1u) == 1u);
                assert(RomGbaNaviStatGetU8(ngEwram, 0x0203BEC0u, 0u, 4u) == 1u);
                RomBattleSetSideKarma(ngEwram, 0u, 520u);
                assert(RomBattleGetSideKarma(ngEwram, 0u) == 520u);
                ngEwram[(0x020374B0u + 0x28u) - 0x02000000u] = 50u;
                ngEwram[(0x020374B0u + 0x29u) - 0x02000000u] = 0u;
                assert(RomGbaSideRecordSubHp28(ngEwram, 0u, 30) == 20u);
                assert(RomGbaSideRecordSubHp28(ngEwram, 0u, 100) == 0u);
            }

            /* cprep6 Part A: A1-A7 */
            {
                u32 dst6 = 0x02018000u;
                u32 col6 = 0x02018100u;
                u32 sl6  = 0x02018200u;
                u32 st6  = 0x02018300u;
                u32 fl6  = 0x02018400u;
                u8 cs6[64];
                u16 dk6[4] = { 0x0105u, 0xFFFFu, 0xFFFFu, 0xFFFFu };
                u32 outIdx = 0u;

                memset(ngEwram + (dst6 - 0x02000000u), 0xAA, 16u);
                RomGbaZeroFillByHalfword(ngEwram, dst6, 10u);
                assert(ngEwram[(dst6 + 0u) - 0x02000000u] == 0u && ngEwram[(dst6 + 9u) - 0x02000000u] == 0u);
                assert(ngEwram[(dst6 + 10u) - 0x02000000u] == 0xAAu);

                memset(ngEwram + (col6 - 0x02000000u), 0, 0x80u);
                memset(ngEwram + (0x020360C0u - 0x02000000u), 0, 0xA0u);
                ngEwram[(col6 + 0x78u) - 0x02000000u] = 0x40u;
                RomStatusPanelBitOr(ngEwram, 2u, 1u, col6);
                assert(RomStatusPanelBitClear(ngEwram, 2u, 1u, col6) == 0x40u);
                assert(RomStatusPanelBitClear(ngEwram, 2u, 1u, col6) == 0u);

                memset(ngEwram + (sl6 - 0x02000000u), 0, 0x600u);
                ngEwram[(sl6 + 0x18u) - 0x02000000u] = (u8)(st6 & 0xFFu);
                ngEwram[(sl6 + 0x19u) - 0x02000000u] = (u8)((st6 >> 8) & 0xFFu);
                ngEwram[(sl6 + 0x1Au) - 0x02000000u] = (u8)((st6 >> 16) & 0xFFu);
                ngEwram[(sl6 + 0x1Bu) - 0x02000000u] = (u8)((st6 >> 24) & 0xFFu);
                assert(RomBattleIsBlockedByState(ngEwram, sl6) == 1u);
                ngEwram[(st6 + 0x12u) - 0x02000000u] = 1u;
                ngEwram[(st6 + 0x13u) - 0x02000000u] = 1u;
                assert(RomBattleIsBlockedByState(ngEwram, sl6) == 0u);
                ngEwram[(st6 + 0x0Fu) - 0x02000000u] = 0x46u;
                ngEwram[(st6 + 0x08u) - 0x02000000u] = 0x0Fu;
                assert(RomBattleCanShowAddButton(ngEwram, sl6, fl6) == 1u);
                RomGbaEventFlagSet(ngEwram, fl6, 0x1187u);
                assert(RomBattleCanShowAddButton(ngEwram, sl6, fl6) == 0u);

                memset(cs6, 0, sizeof(cs6));
                assert(RomCustomGetCursorDescBank(cs6, dk6, NULL, NULL, 1u, 1u, 0x0874CBE0u, 0x0874F03Cu, &outIdx) == 0x0874F03Cu);
                assert(outIdx == 5u);
            }

            /* cprep6 Part B: 36 remaining map script opcodes */
            {
                struct RomMapScriptVmRam vmB;
                struct RomMapScriptMemView memB;
                u8 gsB[0x60];
                u8 progB[0x20];
                u8 unOp = 0xFFu;
                u32 pcB;
                /* Pure opcodes script in EWRAM at 0x02019000:
                 * +0: 0x0A 0x05 -> jump +12 (0x0201900C) if gs[0x10]==5
                 * +6: 0x00 End (skipped)
                 * +12: 0x10 0x07 -> jump +20 (0x02019014) if gs[0x0A]==7
                 * +18: 0x00 End (skipped)
                 * +20: 0x11 0x09 -> jump +28 (0x0201901C) if prog[0x0A]!=9
                 * +26: 0x00 End (skipped)
                 * +28: 0x3E 0x05 0x12 0x00 -> do-while sets flag 0x1205 once even with count=0
                 * +32: 0x00 End
                 */
                const u8 scriptPure[] = {
                    0x0Au, 0x05u, 0x0Cu, 0x90u, 0x01u, 0x02u,
                    0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u,
                    0x10u, 0x07u, 0x14u, 0x90u, 0x01u, 0x02u,
                    0x00u, 0x00u,
                    0x11u, 0x09u, 0x1Cu, 0x90u, 0x01u, 0x02u,
                    0x00u, 0x00u,
                    0x3Eu, 0x05u, 0x12u, 0x00u,
                    0x00u
                };
                /* Unhooked opcode 0x2C (PlaySfx) with ext=NULL must report unhandled 0x2C */
                const u8 scriptExt[] = { 0x2Cu, 0x66u, 0x00u, 0x00u };

                memset(&vmB, 0, sizeof(vmB));
                memset(&memB, 0, sizeof(memB));
                memset(gsB, 0, sizeof(gsB));
                memset(progB, 0, sizeof(progB));
                memset(ngEwram + (0x02000180u - 0x02000000u), 0, 0x400u);
                memset(ngEwram + (0x02001500u - 0x02000000u), 0, 0x400u);
                memcpy(ngEwram + (0x02019000u - 0x02000000u), scriptPure, sizeof(scriptPure));
                memcpy(ngEwram + (0x02019100u - 0x02000000u), scriptExt, sizeof(scriptExt));

                gsB[0x10] = 5u;
                gsB[0x0A] = 7u;
                progB[0x0A] = 2u;
                memB.ewram = ngEwram;
                memB.gameState = gsB;
                memB.progress = progB;
                memB.flagsBaseAddr = 0x02000180u;

                assert(RomMapScriptRunAt(&vmB, &memB, 0x02019000u, 16u, &unOp) == 5u);
                assert(unOp == 0xFFu);
                assert(RomGbaEventFlagTest(ngEwram, 0x02000180u, 0x1205u) != 0u);
                assert(RomGbaEventFlagTest(ngEwram, 0x02000180u, 0x1405u) != 0u);
                assert(ngEwram[0x020017A0u - 0x02000000u] == 5u);
                assert(ngEwram[0x02001500u - 0x02000000u] == 1u);

                /* Op 0x2C with ext=NULL cleanly stops and flags unhandled op 0x2C */
                assert(RomMapScriptRunAt(&vmB, &memB, 0x02019100u, 16u, &unOp) == 1u);
                assert(unOp == 0x2Cu);

                /* Op 0x33 SwapOpponentProgress save/restore round-trip */
                gsB[0x06] = 0x11u;
                gsB[0x07] = 0x22u;
                pcB = 0x02019200u;
                {
                    const u8 op33Save[2] = { 0x33u, 0x00u };
                    const u8 op33Rest[2] = { 0x33u, 0x01u };
                    assert(RomMsOp33_SwapOpponentProgress(op33Save, &memB, &pcB) == 1u);
                    assert(pcB == 0x02019202u && progB[0x0E] == 0x11u && progB[0x0F] == 0x22u);
                    assert(RomMsOp33_SwapOpponentProgress(op33Rest, &memB, &pcB) == 1u);
                    assert(pcB == 0x02019204u && gsB[0x06] == 0x11u && gsB[0x07] == 0x22u);
                }

                /* Op 0x2F MusicFadeOut sets gameState[0x19] = 0xFF */
                pcB = 0x02019300u;
                {
                    const u8 op2F[3] = { 0x2Fu, 0x00u, 0x10u };
                    assert(RomMsOp2F_MusicFadeOut(op2F, gsB, NULL, &pcB) == 1u);
                    assert(pcB == 0x02019303u && gsB[0x19] == 0xFFu);
                }
            }

            /* cprep7: Parts A (A1-A8), B (NPC VM), C (Cutscene), D (D1-D8) */
            {
                struct RomCutsceneVmRam cs7;
                u32 pc7 = 0x08001000u;
                u16 tileDst7[0x30];
                u8 didCopy7 = 0u;
                u16 deck7[8] = { 1u, 2u, 3u, 4u, 5u, 6u, 0xFFFFu, 0u };
                u8 regL7 = 0u;

                /* A3/A7/A8: Cutscene Op02 reads counter AFTER SetWaitBit; Op11 tOff=0x0C clears bit 0 */
                memset(&cs7, 0, sizeof(cs7));
                {
                    const u8 op02[3] = { 0x02u, 0x2Cu, 0x00u }; /* regOff=0x2C (waitBits byte 0 -> becomes 1 after SetWaitBit!) */
                    const u8 op11[6] = { 0x11u, 0x0Cu, 0x44u, 0x33u, 0x22u, 0x11u };
                    assert(RomCsOp02_WaitFramesU8(&cs7, op02, &pc7) == 0u);
                    assert(cs7.raw[0x0C] == 0u); /* read 1 (after SetWaitBit), decremented to 0 -> waits */
                    assert(RomCsOp11_SpawnThread(&cs7, op11, &pc7) == 1u);
                    assert(RomCutsceneTestWaitBit(&cs7, 0u) == 0u); /* A7: ((0x0C - 0x1C)>>2)+4 = 0x40000000 -> low byte 0! */
                }

                /* D1/D7: skipCopy != 0 returns tile table pointer 0x080200C4 */
                assert(RomCustomStepUniteArrowAnim(0u, 1u, tileDst7, &didCopy7) == 0x080200C4u && didCopy7 == 0u);
                assert(RomCustomStepUniteArrowAnim(2u, 1u, tileDst7, &didCopy7) == 0x080200E8u && didCopy7 == 0u);

                /* D2: shift >= 32 gives 0 (no UB) */
                ngEwram[0x0203BF88u - 0x02000000u] = 0u;
                RomCustomMarkUsedSoulBit(ngEwram, 32u);
                assert(ngEwram[0x0203BF88u - 0x02000000u] == 0u);

                /* D3: hand size 0 still reads slot at 0x0203645E with custom maskR7 */
                memset(ngEwram + (0x02036440u - 0x02000000u), 0, 0x40u);
                ngEwram[0x0203645Eu - 0x02000000u] = 0x04u;
                ngEwram[0x0203645Fu - 0x02000000u] = 0x04u; /* bit 0x0400 */
                assert(RomCustomHandHasDeckOffEx(ngEwram, 4u, 0x0400u) == 1u);

                /* D5: DeckShiftLeft at end of maxBytes keeps copying until 0xFFFF */
                RomDeckShiftLeft(deck7, 8u, 8u);
                assert(deck7[4] == 6u && deck7[5] == 0xFFFFu);

                /* D6: ComputeRefillCount goes negative when picked > avail */
                assert((s32)RomCustomComputeRefillCount(5u, 3u, 5u, 0u, 0u, &regL7) == -2);

                /* D8: 0x080085F4 PickGateCheck (RS xorKey=0x64, BM xorKey=0x47) */
                {
                    struct RomChipRecord44 tbl7[2];
                    u32 sl7 = 0x0201A000u;
                    u32 st7 = 0x0201A100u;
                    u32 kb7 = 0x0201A200u;
                    u32 passed7 = 0u;
                    memset(tbl7, 0, sizeof(tbl7));
                    tbl7[1].codes[0] = 0u; /* code 'A' */
                    memset(ngEwram + (sl7 - 0x02000000u), 0, 0x300u);
                    ngEwram[(sl7 + 0x18u) - 0x02000000u] = (u8)(st7 & 0xFFu);
                    ngEwram[(sl7 + 0x19u) - 0x02000000u] = (u8)((st7 >> 8) & 0xFFu);
                    ngEwram[(sl7 + 0x1Au) - 0x02000000u] = (u8)((st7 >> 16) & 0xFFu);
                    ngEwram[(sl7 + 0x1Bu) - 0x02000000u] = (u8)((st7 >> 24) & 0xFFu);
                    ngEwram[(sl7 + 0x84u) - 0x02000000u] = (u8)(kb7 & 0xFFu);
                    ngEwram[(sl7 + 0x85u) - 0x02000000u] = (u8)((kb7 >> 8) & 0xFFu);
                    ngEwram[(sl7 + 0x86u) - 0x02000000u] = (u8)((kb7 >> 16) & 0xFFu);
                    ngEwram[(sl7 + 0x87u) - 0x02000000u] = (u8)((kb7 >> 24) & 0xFFu);
                    ngEwram[(st7 + 0x0Fu) - 0x02000000u] = 0x46u;
                    ngEwram[(0x02000670u + 1u) - 0x02000000u] = 0x10u;
                    ngEwram[(kb7 + 1u) - 0x02000000u] = (u8)(0x10u ^ 0x64u);
                    assert(RomGbaPickGateCheck(ngEwram, sl7, 1u, tbl7, 2u, 0u, &passed7) == 1u && passed7 == 1u);
                    assert(RomGbaPickGateCheck(ngEwram, sl7, 1u, tbl7, 2u, 1u, &passed7) == 1u && passed7 == 0u);
                }

                /* Part B: GBA NPC VM A1 unbounded flag + unaligned r5 + op 0x21 unhandled without ext */
                {
                    struct RomNpcVmMemView nmem7;
                    const u8 op06[3] = { 0x06u, 0x05u, 0x1Fu }; /* flag 0x1F05 >= 0x1F00 */
                    const u8 op21[1] = { 0x21u };
                    u32 npcPc = 0x08002000u;
                    memset(&nmem7, 0, sizeof(nmem7));
                    nmem7.ewram = ngEwram;
                    nmem7.flagsBaseAddr = 0x02000180u;
                    assert(RomGbaNpcStepOpcode(ngEwram, 0x0201A400u, &nmem7, op06, &npcPc) == 1u);
                    assert(RomGbaEventFlagTest(ngEwram, 0x02000180u, 0x1F05u) != 0u);
                    assert(RomGbaNpcStepOpcode(ngEwram, 0x0201A400u, &nmem7, op21, &npcPc) == 0u);
                }
            }

            /* cprep8: Parts A2/A3, B1/B2/B3/B5, Part C */
            {
                u32 sl8 = 0x0201B000u;
                u32 st8 = 0x0201B100u;
                u32 kb8 = 0x0201B200u;
                u32 act8 = 0x0201B300u;
                u32 col8 = 0x0201B400u;
                struct RomCutsceneVmRam cs8;
                u32 pc8 = 0x08003000u;

                memset(ngEwram + (sl8 - 0x02000000u), 0, 0x500u);
                ngEwram[(sl8 + 0x18u) - 0x02000000u] = (u8)(st8 & 0xFFu);
                ngEwram[(sl8 + 0x19u) - 0x02000000u] = (u8)((st8 >> 8) & 0xFFu);
                ngEwram[(sl8 + 0x1Au) - 0x02000000u] = (u8)((st8 >> 16) & 0xFFu);
                ngEwram[(sl8 + 0x1Bu) - 0x02000000u] = (u8)((st8 >> 24) & 0xFFu);
                ngEwram[(sl8 + 0x84u) - 0x02000000u] = (u8)(kb8 & 0xFFu);
                ngEwram[(sl8 + 0x85u) - 0x02000000u] = (u8)((kb8 >> 8) & 0xFFu);
                ngEwram[(sl8 + 0x86u) - 0x02000000u] = (u8)((kb8 >> 16) & 0xFFu);
                ngEwram[(sl8 + 0x87u) - 0x02000000u] = (u8)((kb8 >> 24) & 0xFFu);

                /* A2: BattleGetMode & BattleSideCounterGet/AddSat */
                ngEwram[(st8 + 0x0Fu) - 0x02000000u] = 0x46u;
                assert(RomBattleGetMode(ngEwram, sl8) == 0x46u);
                ngEwram[0x0203DC80u - 0x02000000u] = 0xFEu;
                assert(RomBattleSideCounterAddSat(ngEwram, 0u, 0u, 5u) == 0xFFu);
                assert(RomBattleSideCounterGet(ngEwram, 0u, 0u) == 0xFFu);

                /* A3: WriteChipKey RS (0x64) vs BM (0x47) */
                ngEwram[(0x02000670u + 2u) - 0x02000000u] = 0x10u;
                RomGbaWriteChipKey(ngEwram, sl8, 2u, 0u);
                assert(ngEwram[(kb8 + 2u) - 0x02000000u] == (u8)(0x10u ^ 0x64u));
                RomGbaWriteChipKey(ngEwram, sl8, 2u, 1u);
                assert(ngEwram[(kb8 + 2u) - 0x02000000u] == (u8)(0x10u ^ 0x47u));

                /* B3: BattleQueueMoveUp preserves exact ROM quirk at base+7 */
                ngEwram[(st8 + 0x58u) - 0x02000000u] = 0xFFu;
                ngEwram[(st8 + 0x59u) - 0x02000000u] = 0x03u;
                ngEwram[(st8 + 0x5Au) - 0x02000000u] = 0xFFu;
                ngEwram[(st8 + 0x5Bu) - 0x02000000u] = 0x05u;
                ngEwram[(st8 + 0x5Cu) - 0x02000000u] = 0xFFu;
                ngEwram[(st8 + 0x5Du) - 0x02000000u] = 0xFFu;
                ngEwram[(st8 + 0x5Eu) - 0x02000000u] = 0xFFu;
                ngEwram[(st8 + 0x5Fu) - 0x02000000u] = 0x00u;
                RomGbaBattleQueueMoveUp(ngEwram, sl8);
                assert(ngEwram[(st8 + 0x58u) - 0x02000000u] == 3u && ngEwram[(st8 + 0x59u) - 0x02000000u] == 5u);
                assert(ngEwram[(st8 + 0x5Fu) - 0x02000000u] == 0xFFu);

                /* B1/B2/B5: Stub, ApplyNaviPalette, Status early-outs */
                assert(RomSoulStubReturnZero() == 0u);
                ngEwram[(act8 + 2u) - 0x02000000u] = 0x20u;
                RomGbaEnemyApplyNaviPalette(ngEwram, act8, 7u);
                assert(ngEwram[(act8 + 0x24u) - 0x02000000u] == 7u);
                ngEwram[(act8 + 0x54u) - 0x02000000u] = (u8)(col8 & 0xFFu);
                ngEwram[(act8 + 0x55u) - 0x02000000u] = (u8)((col8 >> 8) & 0xFFu);
                ngEwram[(act8 + 0x56u) - 0x02000000u] = (u8)((col8 >> 16) & 0xFFu);
                ngEwram[(act8 + 0x57u) - 0x02000000u] = (u8)((col8 >> 24) & 0xFFu);
                assert(RomStatusSpawnAilmentVfx(ngEwram, act8, NULL, NULL) == 0u);
                assert(RomStatusCheckCounterHit(ngEwram, act8, NULL, NULL, NULL) == 0u);

                /* Part C: CamEaseDelta & Op3A_LoadTextArchive */
                assert(RomCutsceneCamEaseDelta(0x20000) == 0x2000);
                assert(RomCutsceneCamEaseDelta(-0x20000) == -0x2000);
                assert(RomCutsceneCamEaseDelta(0x100) == 0x100);
                memset(&cs8, 0, sizeof(cs8));
                {
                    const u8 op3A[5] = { 0x3Au, 0x00u, 0x10u, 0x70u, 0x08u };
                    assert(RomCsOp3A_LoadTextArchive(&cs8, op3A, &pc8, NULL, NULL) == 1u);
                    assert(pc8 == 0x08003005u && cs8.raw[0x33] == 0x08u && cs8.raw[0x32] == 0x70u);
                }
            }

            /* cprep9: Parts B (cam sub-VM), C (ChipAttack/ChipPower/MaxHP), A (cutscene ops) */
            {
                u32 sl9 = 0x0201C000u;
                u32 cam9 = 0x0201C100u;
                u32 prog9 = 0x0201C200u;
                u32 gs9 = 0x0201C300u;
                u32 bug9 = 0x0201C400u;
                u32 nc9 = 0x0201C500u;
                u8 unOp9 = 0xFFu;
                struct RomChipRecord44 rec9;
                const u8 camScript[] = {
                    0x00u, 0x02u, 0x00u, 0x03u, 0x00u, 0x04u, 0x00u, /* 0x00: SetPos (2,3,4)<<12 */
                    0x30u, 0x10u, 0x00u,                             /* 0x30: SetEventFlag 0x10 */
                    0x08u                                            /* 0x08: End -> returns 0 */
                };

                memset(ngEwram + (sl9 - 0x02000000u), 0, 0x700u);
                memcpy(ngEwram + (0x0201C600u - 0x02000000u), camScript, sizeof(camScript));
                ngEwram[(sl9 + 0x0Cu) - 0x02000000u] = (u8)(cam9 & 0xFFu);
                ngEwram[(sl9 + 0x0Du) - 0x02000000u] = (u8)((cam9 >> 8) & 0xFFu);
                ngEwram[(sl9 + 0x0Eu) - 0x02000000u] = (u8)((cam9 >> 16) & 0xFFu);
                ngEwram[(sl9 + 0x0Fu) - 0x02000000u] = (u8)((cam9 >> 24) & 0xFFu);
                ngEwram[(sl9 + 0x40u) - 0x02000000u] = (u8)(gs9 & 0xFFu);
                ngEwram[(sl9 + 0x41u) - 0x02000000u] = (u8)((gs9 >> 8) & 0xFFu);
                ngEwram[(sl9 + 0x42u) - 0x02000000u] = (u8)((gs9 >> 16) & 0xFFu);
                ngEwram[(sl9 + 0x43u) - 0x02000000u] = (u8)((gs9 >> 24) & 0xFFu);
                ngEwram[(sl9 + 0x44u) - 0x02000000u] = (u8)(prog9 & 0xFFu);
                ngEwram[(sl9 + 0x45u) - 0x02000000u] = (u8)((prog9 >> 8) & 0xFFu);
                ngEwram[(sl9 + 0x46u) - 0x02000000u] = (u8)((prog9 >> 16) & 0xFFu);
                ngEwram[(sl9 + 0x47u) - 0x02000000u] = (u8)((prog9 >> 24) & 0xFFu);
                ngEwram[(sl9 + 0x64u) - 0x02000000u] = (u8)(bug9 & 0xFFu);
                ngEwram[(sl9 + 0x65u) - 0x02000000u] = (u8)((bug9 >> 8) & 0xFFu);
                ngEwram[(sl9 + 0x66u) - 0x02000000u] = (u8)((bug9 >> 16) & 0xFFu);
                ngEwram[(sl9 + 0x67u) - 0x02000000u] = (u8)((bug9 >> 24) & 0xFFu);
                ngEwram[(sl9 + 0x6Cu) - 0x02000000u] = (u8)(nc9 & 0xFFu);
                ngEwram[(sl9 + 0x6Du) - 0x02000000u] = (u8)((nc9 >> 8) & 0xFFu);
                ngEwram[(sl9 + 0x6Eu) - 0x02000000u] = (u8)((nc9 >> 16) & 0xFFu);
                ngEwram[(sl9 + 0x6Fu) - 0x02000000u] = (u8)((nc9 >> 24) & 0xFFu);

                /* B2: Cutscene camera sub-VM steps 0x00 -> 0x30 -> 0x08 */
                RomGbaCutsceneCamStart(ngEwram, sl9, 0x0201C600u);
                assert(RomGbaCutsceneCamSubVmStep(ngEwram, NULL, 0u, sl9, 0x02000180u, NULL, &unOp9) == 1u && unOp9 == 0xFFu);
                assert(RomGbaCutsceneCamSubVmStep(ngEwram, NULL, 0u, sl9, 0x02000180u, NULL, &unOp9) == 1u && unOp9 == 0xFFu);
                assert(RomGbaEventFlagTest(ngEwram, 0x02000180u, 0x10u) != 0u);
                assert(RomGbaCutsceneCamSubVmStep(ngEwram, NULL, 0u, sl9, 0x02000180u, NULL, &unOp9) == 0u);

                /* C1: Soul chip bonus flags */
                memset(&rec9, 0, sizeof(rec9));
                rec9.subKind = 0x0Bu;
                assert(RomSoulChipBonus2xFlag(&rec9, 9u) == 0x8000u);
                rec9.subKind = 2u;
                rec9.flags09 = 2u;
                assert(RomSoulChipBonusChargeFlag(&rec9, 6u) == 0x4000u);

                /* C2: Entry 45 piecewise scaling */
                assert(RomGbaChipPower_Entry45(0u) == 0x0Au);
                assert(RomGbaChipPower_Entry45(0x80u << 7) == 0u);

                /* C3: NaviCustBugLevel & RecalcMaxHp (halves base 200 -> 100, +50 NC = 150) */
                ngEwram[(bug9 + 0x0Au) - 0x02000000u] = 5u;
                assert(RomGbaNaviCustBugLevel(ngEwram, sl9, 0x0Au) == 3u);
                ngEwram[(prog9 + 0x16u) - 0x02000000u] = 200u;
                ngEwram[(nc9 + 0u) - 0x02000000u] = 50u;
                ngEwram[(gs9 + 0x20u) - 0x02000000u] = 180u;
                RomGbaRecalcMaxHp(ngEwram, sl9);
                assert(ngEwram[(gs9 + 0x22u) - 0x02000000u] == 150u);
                assert(ngEwram[(gs9 + 0x20u) - 0x02000000u] == 150u);
            }

            /* cprep10: Parts D (Custom Screen), B (Mettaur 0x080B38B0), A (Cutscene), C (NPC) */
            {
                u32 c10 = 0x0201D000u;
                u32 a10 = 0x0201D100u;
                u32 col10 = 0x0201D200u;
                u32 npc10 = 0x0201D300u;
                u32 pc10 = 0x08004000u;

                memset(ngEwram + (c10 - 0x02000000u), 0, 0x500u);
                memset(ngEwram + (0x02037A10u - 0x02000000u), 0, 0x200u);

                /* Part D: TryActivateUnitePhase */
                ngEwram[(c10 + 0x0Du) - 0x02000000u] = 3u;
                ngEwram[(c10 + 0x0Cu) - 0x02000000u] = 1u;
                assert(RomCustomTryActivateUnitePhase(ngEwram, c10) == 0u);
                assert(ngEwram[(c10 + 0x0Cu) - 0x02000000u] == 2u);
                assert(RomCustomTryActivateUnitePhase(ngEwram, c10) == 1u);

                /* Part B: PanelReserve/Unreserve + MettaurMoveStep cases 0->1->2->3 */
                ngEwram[(a10 + 0x54u) - 0x02000000u] = (u8)(col10 & 0xFFu);
                ngEwram[(a10 + 0x55u) - 0x02000000u] = (u8)((col10 >> 8) & 0xFFu);
                ngEwram[(a10 + 0x56u) - 0x02000000u] = (u8)((col10 >> 16) & 0xFFu);
                ngEwram[(a10 + 0x57u) - 0x02000000u] = (u8)((col10 >> 24) & 0xFFu);
                ngEwram[(a10 + 0x84u) - 0x02000000u] = 4u;
                ngEwram[(a10 + 0x85u) - 0x02000000u] = 2u;
                RomEnemyMettaurMoveStep(ngEwram, a10, 1u, NULL, NULL);
                assert(ngEwram[(a10 + 0x0Au) - 0x02000000u] == 4u && ngEwram[(a10 + 0x20u) - 0x02000000u] == 3u);
                assert(RomGbaPanelReserve(ngEwram, 4u, 2u, a10) == 0u); /* already reserved */
                RomEnemyMettaurMoveStep(ngEwram, a10, 1u, NULL, NULL); /* 3->2 */
                RomEnemyMettaurMoveStep(ngEwram, a10, 1u, NULL, NULL); /* 2->1 */
                RomEnemyMettaurMoveStep(ngEwram, a10, 1u, NULL, NULL); /* 1->0 -> case 2 */
                assert(ngEwram[(a10 + 0x0Au) - 0x02000000u] == 8u && ngEwram[(a10 + 0x12u) - 0x02000000u] == 4u);

                /* Part A: DialogueSet/ClearFlags */
                ngEwram[0x0200A600u - 0x02000000u] = 0u;
                RomGbaDialogueSetFlags(ngEwram, 0x80u);
                assert(RomGbaDialogueIsBusy(ngEwram, 0x80u) == 0x80u);
                RomGbaDialogueClearFlags(ngEwram, 0x80u);
                assert(RomGbaDialogueIsBusy(ngEwram, 0x80u) == 0u);

                /* Part C: NPC pure leaves 0x2E (A8A96) and 0x44 (A8CB8) */
                {
                    const u8 op2E[2] = { 0x2Eu, 0x03u };
                    const u8 op44[6] = { 0x44u, 0x07u, 0x11u, 0x22u, 0x33u, 0x44u };
                    assert(RomGbaNpcStepOpcode(ngEwram, npc10, NULL, op2E, &pc10) == 1u);
                    assert(ngEwram[(npc10 + 0x14u) - 0x02000000u] == 3u && ngEwram[(npc10 + 0x15u) - 0x02000000u] == 0xFCu);
                    assert(RomGbaNpcStepOpcode(ngEwram, npc10, NULL, op44, &pc10) == 1u);
                    assert(ngEwram[(npc10 + 0x1Cu) - 0x02000000u] == 7u && ngEwram[(npc10 + 0x61u) - 0x02000000u] == 4u);
                }
            }

            /* cprep11: Parts A (IWRAM BG tilemap), B (Custom Screen), C (NPC/Tournament), D (Cutscene) */
            {
                u32 sl11 = 0x0201E000u;
                u32 bg11 = 0x0201E800u;
                u32 npc11 = 0x0201E200u;
                u32 pc11 = 0x08005000u;

                memset(ngEwram + (sl11 - 0x02000000u), 0, 0x2800u);
                ngEwram[(sl11 + 0x28u) - 0x02000000u] = (u8)(bg11 & 0xFFu);
                ngEwram[(sl11 + 0x29u) - 0x02000000u] = (u8)((bg11 >> 8) & 0xFFu);
                ngEwram[(sl11 + 0x2Au) - 0x02000000u] = (u8)((bg11 >> 16) & 0xFFu);
                ngEwram[(sl11 + 0x2Bu) - 0x02000000u] = (u8)((bg11 >> 24) & 0xFFu);

                /* Part A: IwramBgFillRect & IwramBgCopyTilemap1 write EWRAM BG shadow buffer */
                RomGbaIwramBgFillRect(ngEwram, sl11, 2, 1, 0u, 0x1234u, 2, 1);
                assert(ngEwram[(bg11 + 64u + 4u) - 0x02000000u] == 0x34u);
                assert(ngEwram[(bg11 + 64u + 5u) - 0x02000000u] == 0x12u);

                /* Part C2: TournamentGetRound */
                ngEwram[0x02006130u - 0x02000000u] = 0u;
                assert(RomGbaTournamentGetRound(ngEwram, 0u) == 4u);
                ngEwram[0x02006130u - 0x02000000u] = 1u;
                ngEwram[0x02001460u - 0x02000000u] = 0x1Eu;
                ngEwram[0x02001461u - 0x02000000u] = 0x02u; /* bit 1 -> round 2 */
                assert(RomGbaTournamentGetRound(ngEwram, 0u) == 2u);

                /* Part C1/C3: SpriteObj wrapper + RestoreAfterTalk */
                ngEwram[(npc11 + 2u) - 0x02000000u] = 0x30u;
                ngEwram[(npc11 + 0x14u) - 0x02000000u] = 5u;
                RomGbaNpcOp48_SetFlag3Bit5(ngEwram, npc11, &pc11);
                assert((ngEwram[(npc11 + 0x33u) - 0x02000000u] & 0x20u) != 0u);
                RomGbaNpcRestoreAfterTalk(ngEwram, npc11, NULL, NULL);
                assert(ngEwram[(npc11 + 0x30u) - 0x02000000u] == 5u);
            }
            /* cprep12: Parts A, B, C, D unit tests */
            {
                /* Part A3: DmaQueuePushList continues past 96 items */
                struct RomDmaQueue dq12;
                struct RomDmaListItem items12[4];
                u32 visited12 = 0u;
                u32 lastR3 = 0u;
                u8 dummySrc12 = 1u, dummyDst12 = 2u;
                RomDmaQueueClear(&dq12);
                dq12.count = 95u;
                items12[0].src = &dummySrc12; items12[0].dst = &dummyDst12; items12[0].sizeBytes = 4u;
                items12[1].src = &dummySrc12; items12[1].dst = &dummyDst12; items12[1].sizeBytes = 4u;
                items12[2].src = &dummySrc12; items12[2].dst = &dummyDst12; items12[2].sizeBytes = 4u;
                items12[3].src = NULL; items12[3].dst = NULL; items12[3].sizeBytes = 0u;
                assert(RomDmaQueuePushListEx(&dq12, items12, 0u, &visited12, &lastR3) == 1u);
                assert(dq12.count == 96u);
                assert(visited12 == 3u);
                assert(lastR3 == 0x0200B134u);

                /* Part B: code_06 table ops + movement op + 96/96 cutscene coverage */
                {
                    u32 sl12 = 0x0201E000u;
                    u32 gs12 = 0x0201E100u;
                    u32 pl12 = 0x0201E200u;
                    u32 pc12 = 0x08006000u;
                    u8 op3b[2] = { 0x3Bu, 16u }; /* idx 4 -> A6E40: [pl+0x17] = 1 */
                    u8 op3c[4] = { 0x3Cu, 4u, 0xFFu, 3u }; /* idx 1 -> A6ED2: [pl+0x10] = 3 */
                    u8 op42[4] = { 0x42u, 0u, 0x34u, 0x12u };
                    memset(ngEwram + (sl12 - 0x02000000u), 0, 0x400u);
                    ngEwram[(sl12 + 0x40u) - 0x02000000u] = (u8)(gs12 & 0xFFu);
                    ngEwram[(sl12 + 0x41u) - 0x02000000u] = (u8)((gs12 >> 8) & 0xFFu);
                    ngEwram[(sl12 + 0x42u) - 0x02000000u] = (u8)((gs12 >> 16) & 0xFFu);
                    ngEwram[(sl12 + 0x43u) - 0x02000000u] = (u8)((gs12 >> 24) & 0xFFu);
                    ngEwram[(gs12 + 0x28u) - 0x02000000u] = (u8)(pl12 & 0xFFu);
                    ngEwram[(gs12 + 0x29u) - 0x02000000u] = (u8)((pl12 >> 8) & 0xFFu);
                    ngEwram[(gs12 + 0x2Au) - 0x02000000u] = (u8)((pl12 >> 16) & 0xFFu);
                    ngEwram[(gs12 + 0x2Bu) - 0x02000000u] = (u8)((pl12 >> 24) & 0xFFu);
                    assert(RomGbaCsOp3B_NpcActionTable15Full(ngEwram, sl12, 0x02000180u, 0x080A58A4u, op3b, &pc12, NULL, NULL) == 1u);
                    assert(ngEwram[(pl12 + 0x17u) - 0x02000000u] == 1u);
                    assert(RomGbaCsOp3C_NpcParamTable4Full(ngEwram, sl12, NULL, op3c, &pc12, NULL, NULL) == 1u);
                    assert(RomGbaCsPlayerGetFacing(ngEwram, sl12) == 3u);
                    assert(RomGbaCsOp42_PlayerFlashTimer(ngEwram, op42, &pc12) == 1u);
                    assert(ngEwram[0x02000896u - 0x02000000u] == 0x34u);
                    assert(ngEwram[0x02000897u - 0x02000000u] == 0x12u);
                }

                /* Part C3 & D1 leaves: IwramHudRenderText + BattleHudSet/ClearFlags */
                {
                    u8 fakeRom12[0x200];
                    u32 sl12 = 0x0201E000u;
                    memset(fakeRom12, 0, sizeof(fakeRom12));
                    fakeRom12[0x10] = 0x01u; /* glyph 1 */
                    fakeRom12[0x11] = 0xE5u; /* end */
                    fakeRom12[0x80 + 64] = 0x11u; /* glyph 1 first byte */
                    assert(RomGbaIwramHudRenderText(ngEwram, fakeRom12, sizeof(fakeRom12), sl12,
                                                    0x08000010u, 0x0201F000u, 0x06009380u,
                                                    2u, 1u, 0x08000080u, 4u, NULL, NULL) == 1);
                    assert(ngEwram[0x0201F000u - 0x02000000u] == 0x55u); /* 0x11 + 0x44 */
                    RomBattleHudSetFlags(ngEwram, 0x2000u);
                    assert((ngEwram[0x02036439u - 0x02000000u] & 0x20u) != 0u);
                    RomBattleHudClearFlags(ngEwram, 0x2000u);
                    assert((ngEwram[0x02036439u - 0x02000000u] & 0x20u) == 0u);
                }
            }
            /* cprep13: Part B N11 edge-case unit tests */
            {
                /* B1: SideRecordSubHp28 & BattleSubHpClamped — large negative/positive amounts & side >= 2 */
                u32 rec2 = 0x020374B0u + 2u * 0x1B0u;
                u32 outRec = 0u;
                ngEwram[(rec2 + 0x28u) - 0x02000000u] = 10u;
                ngEwram[(rec2 + 0x29u) - 0x02000000u] = 0u;
                /* amount = 0x80000000 (-2147483648): (s32)10 >= -2^31 -> wrapping 10 - 0x80000000 = 0x8000000A (u16=10) */
                assert(RomGbaSideRecordSubHp28(ngEwram, 2u, (s32)0x80000000u) == 10u);
                assert(RomGbaSideRecordSubHp28Ex(ngEwram, 2u, 0x80000000u, &outRec) == 0x8000000Au);
                assert(outRec == rec2);
                /* amount = 0x7FFFFFFF (large positive): (s32)10 < 0x7FFFFFFF -> floors at 0 */
                assert(RomGbaSideRecordSubHp28(ngEwram, 2u, 0x7FFFFFFF) == 0u);
                assert(ngEwram[(rec2 + 0x28u) - 0x02000000u] == 0u);
                /* BattleMegaManSubHP helper with large negative amount (no UB) */
                assert(RomBattleSubHpClamped(10, (s32)0x80000000u) == 10);
                assert(RomBattleSubHpClamped(10, 0x7FFFFFFF) == 0);

                /* B2: BattlePanelDirection — 32-bit subtraction overflow cases */
                assert(RomBattlePanelDirection(0x70000000, 0, -0x20000000, 0) == 4u);
                assert(RomBattlePanelDirection(-0x70000000, 0, 0x20000000, 0) == 3u);
                assert(RomBattlePanelDirection(5, 0x70000000, 5, -0x20000000) == 2u);
                assert(RomBattlePanelDirection(5, -0x70000000, 5, 0x20000000) == 1u);
                assert(RomBattlePanelDirection(-0x80000000, 0x7FFFFFFF, -0x80000000, 0x7FFFFFFF) == 0u);

                /* B3: ElemWeaknessShiftEx — elements 5, 6, 7 reading past dat_08012CA4 into sub_08012CC0 */
                {
                    /* Exact ROM bytes at 0x08012CA4..0x08012CC8 (RS == BM): 25B table + 3B pad + sub_08012CC0 */
                    static const u8 s_romTail[40] = {
                        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
                        0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01,
                        0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC0, 0xB5,
                        0x06, 0x1C, 0x0F, 0x1C, 0xF2, 0x7A, 0x12, 0x42, 0x0A, 0xD0
                    };
                    /* Fake ROM slice placed at offset 0x12CA4 via ngEwram scratch or small shifted buffer */
                    u8 *fakeRom13 = ngEwram; /* 256 KB >= 0x12CD0 */
                    memcpy(fakeRom13 + 0x12CA4u, s_romTail, sizeof(s_romTail));
                    assert(RomGbaElemWeaknessShiftEx(fakeRom13, 0x40000u, 1u, 2u, NULL, NULL) == 1u);
                    assert(RomGbaElemWeaknessShiftEx(fakeRom13, 0x40000u, 5u, 0u, NULL, NULL) == 0x00u);
                    assert(RomGbaElemWeaknessShiftEx(fakeRom13, 0x40000u, 5u, 3u, NULL, NULL) == 0xC0u);
                    assert(RomGbaElemWeaknessShiftEx(fakeRom13, 0x40000u, 6u, 0u, NULL, NULL) == 0x06u);
                    assert(RomGbaElemWeaknessShiftEx(fakeRom13, 0x40000u, 7u, 0u, NULL, NULL) == 0x7Au);
                }

                /* B4: BattleInvisStep — 1 -> 0 transition returns 1 (SFX 0xB0 indicator) */
                {
                    u16 invT = 1u;
                    u32 invSt = 0u;
                    assert(RomBattleActorInvisStep(&invT, &invSt, 0u) == 1u);
                    assert(invT == 0u);
                }
            }
            /* cprep14: N8 B6, B7, B8 edge-case unit tests */
            {
                /* B6: offsetof(RomBattleHandQueueDmg, dmg) == 0x26 */
                struct RomBattleHandQueueDmg hq14;
                assert((u32)((const u8 *)&hq14.dmg[0] - (const u8 *)&hq14) == 0x26u);

                /* B7 (updated cprep20): hand queue bounded at the 6 hand slots of RomBattleHandQueueDmg */
                {
                    struct RomBattleHandQueueDmg hq14b;
                    struct RomChipRecord44 ctab14[4];
                    u32 k;
                    memset(&hq14b, 0, sizeof(hq14b));
                    memset(ctab14, 0, sizeof(ctab14));
                    ctab14[1].flags09 = 0x02u; ctab14[1].subKind = 0x0Cu; /* Null */
                    ctab14[2].flags09 = 0x02u; ctab14[2].subKind = 0x08u; /* Break */
                    ctab14[3].flags09 = 0x02u; ctab14[3].subKind = 0x0Au; /* Wind */
                    hq14b.cursor = 0u;
                    for (k = 0u; k < 6u; k++) {
                        hq14b.chips[k] = (k == 5u) ? 1u : ((k == 4u) ? 3u : 2u);
                        hq14b.dmg[k] = 100u;
                    }
                    assert(RomSoulBoostHandNull10(&hq14b, ctab14, 4u) == 1u);
                    assert(hq14b.dmg[5] == 110u);
                    assert(RomSoulBoostHandWind10(&hq14b, ctab14, 4u) == 1u);
                    assert(hq14b.dmg[4] == 110u);
                    assert(RomSoulBoostHandNullBreak30(&hq14b, ctab14, 4u) == 5u);
                    assert(hq14b.dmg[5] == 140u && hq14b.dmg[0] == 130u);
                }

                /* B8: full 32-bit side / soulId comparisons */
                {
                    int p14 = 1, e14 = 2;
                    void *opps14[3] = { NULL, &e14, NULL };
                    assert(RomBattleFindPlayerEx(0x100u, 0u, &p14, opps14) == &e14);
                    assert(RomBattleFindPlayerEx(0u, 0u, &p14, opps14) == &p14);
                    assert(RomSoulChipSpecialBonusEx(0x0Bu, 0x109u) == 0u);
                    assert(RomSoulChipSpecialBonusEx(0x0Bu, 9u) == 0x8000u);
                    assert(RomSoulProtoSwordBonusEx(2u, 0x02u, 0x106u) == 0u);
                    assert(RomSoulProtoSwordBonusEx(2u, 0x02u, 0x1FFu) == 0u);
                    assert(RomSoulProtoSwordBonusEx(2u, 0x02u, 6u) == 0x4000u);
                }
            }
            /* cprep15: Part B NaviCust apply step tests (all 4 required cases) */
            {
                static u8 fakeRom15[0x4000];
                u32 sl15 = 0x0201C000u;
                u32 gs15 = 0x0201C100u;
                u32 pd15 = 0x0201C200u;
                u32 pl15 = 0x0201C300u;
                u32 hp15 = 0x0201C500u;
                u32 vr15 = 0x0201C600u;
                u32 hTabAddr = 0x08000100u;
                u32 pTabAddr = 0x08000400u;
                struct RomChipRecord44 ctab15[2];
                struct TestNc15Ctx dctx;
                /* Stock RS handler addresses for groups 1, 2, 34, 37, 40, 41, 46 */
                static const struct { u32 g; u32 a; } kMap[] = {
                    { 1u, 0x08041B0Du }, { 2u, 0x08041B19u }, { 34u, 0x08041D5Du },
                    { 37u, 0x08041DA5u }, { 40u, 0x08041DC9u }, { 41u, 0x08041DE1u }, { 46u, 0x08041E39u }
                };
                u32 k;
                memset(fakeRom15, 0, sizeof(fakeRom15));
                memset(ctab15, 0, sizeof(ctab15));
                memset(ngEwram + (sl15 - 0x02000000u), 0, 0x800u);
                memset(ngEwram + (0x02007800u - 0x02000000u), 0, 0x90u);
                for (k = 0u; k < sizeof(kMap)/sizeof(kMap[0]); k++) {
                    u32 o = 0x100u + (kMap[k].g << 2);
                    fakeRom15[o] = (u8)(kMap[k].a & 0xFFu);
                    fakeRom15[o + 1u] = (u8)((kMap[k].a >> 8) & 0xFFu);
                    fakeRom15[o + 2u] = (u8)((kMap[k].a >> 16) & 0xFFu);
                    fakeRom15[o + 3u] = (u8)((kMap[k].a >> 24) & 0xFFu);
                }
                /* Wire toolkit pointers at sl15: +0x40 gs, +0x44 pData, +0x60 placed, +0x6C hpBonus, +0x78 vars */
                {
                    const struct { u32 off; u32 val; } tks[] = {
                        { 0x40u, gs15 }, { 0x44u, pd15 }, { 0x60u, pl15 }, { 0x6Cu, hp15 }, { 0x78u, vr15 }
                    };
                    for (k = 0u; k < 5u; k++) {
                        u32 o = (sl15 + tks[k].off) - 0x02000000u;
                        ngEwram[o] = (u8)(tks[k].val & 0xFFu);
                        ngEwram[o + 1u] = (u8)((tks[k].val >> 8) & 0xFFu);
                        ngEwram[o + 2u] = (u8)((tks[k].val >> 16) & 0xFFu);
                        ngEwram[o + 3u] = (u8)((tks[k].val >> 24) & 0xFFu);
                    }
                }
                ngEwram[(gs15 + 0x1Du) - 0x02000000u] = 0xFFu; /* no RegChip */
                ngEwram[(pd15 + 0x16u) - 0x02000000u] = 100u;  /* base HP = 100 */

                /* Test 1 & 2: Attack+1 x2 (group 34 -> progIdx 136), AttckMAX (group 37 -> 148),
                 *             HP+50 (group 41 -> 164), HP+500 (group 46 -> 184) in Pass 2 */
                ngEwram[(pl15 + 0u * 8u) - 0x02000000u] = 34u * 4u;
                ngEwram[(pl15 + 1u * 8u) - 0x02000000u] = 34u * 4u;
                ngEwram[(pl15 + 2u * 8u) - 0x02000000u] = 37u * 4u;
                ngEwram[(pl15 + 3u * 8u) - 0x02000000u] = 41u * 4u;
                ngEwram[(pl15 + 4u * 8u) - 0x02000000u] = 46u * 4u;
                ngEwram[(0x02007838u + 0u) - 0x02000000u] = 1u;
                ngEwram[(0x02007838u + 1u) - 0x02000000u] = 2u;
                ngEwram[(0x02007838u + 2u) - 0x02000000u] = 3u;
                ngEwram[(0x02007838u + 3u) - 0x02000000u] = 4u;
                ngEwram[(0x02007838u + 4u) - 0x02000000u] = 5u;

                /* Test 3: Same exclusivity-group program (group 2 Custom1, excl=7) twice on Command Line
                 * (deduped -> +1 only) + once in Pass 3 (+1 more -> total var[0x12] == 2) */
                fakeRom15[0x400u + (2u * 4u) * 16u] = 7u; /* excl group = 7 */
                ngEwram[(pl15 + 5u * 8u) - 0x02000000u] = 2u * 4u;
                ngEwram[(0x02007878u + 1u) - 0x02000000u] = 6u; /* cmd line idx 1 */
                ngEwram[(0x02007878u + 3u) - 0x02000000u] = 6u; /* cmd line idx 3 (dedupes idx 1!) */
                ngEwram[(0x02007858u + 0u) - 0x02000000u] = 6u; /* pass 3 (outside cmd line) */

                /* Test 4: Swap entry 40 in ROM table to custom handler 0x087F0001 and verify it's called */
                fakeRom15[0x100u + 40u * 4u + 0u] = 0x01u;
                fakeRom15[0x100u + 40u * 4u + 1u] = 0x00u;
                fakeRom15[0x100u + 40u * 4u + 2u] = 0x7Fu;
                fakeRom15[0x100u + 40u * 4u + 3u] = 0x08u;
                ngEwram[(pl15 + 6u * 8u) - 0x02000000u] = 40u * 4u;
                ngEwram[(0x02007858u + 1u) - 0x02000000u] = 7u;

                dctx.customHitAddr = 0u;
                dctx.callCount = 0u;
                RomGbaNaviCustApplyAll(ngEwram, fakeRom15, sizeof(fakeRom15),
                                       sl15, 0x02000180u, hTabAddr, pTabAddr,
                                       ctab15, 2u, 0u, test_nc15_dispatch, &dctx);
                assert(ngEwram[(vr15 + 5u) - 0x02000000u] == 4u);    /* Attack+1 x2 + AttckMAX -> 4 */
                assert((u16)((u16)ngEwram[hp15 - 0x02000000u] | ((u16)ngEwram[hp15 + 1u - 0x02000000u] << 8)) == 550u);
                assert((u16)((u16)ngEwram[(gs15 + 0x22u) - 0x02000000u] | ((u16)ngEwram[(gs15 + 0x23u) - 0x02000000u] << 8)) == 650u);
                assert(ngEwram[(vr15 + 0x12u) - 0x02000000u] == 2u); /* cmd line dedupe (1) + pass 3 (1) = 2 */
                assert(dctx.customHitAddr == 0x087F0001u);           /* ROM table entry 40 followed */
                assert(dctx.callCount == 8u);
            }
            /* cprep16: Part B (unaligned NPC op 0x23 double-rotate) & Part C (4 NPC callees) */
            {
                /* Part B: unaligned npcAddr + 0x60 (offset +1): two ldr/orr/str + ldr/bic/str rotate twice! */
                u32 npc16 = 0x0201D001u; /* unaligned (+1 mod 4) */
                u32 aligned60 = (npc16 + 0x60u) & ~3u; /* 0x0201D060 */
                u32 pc16 = 0x08007000u;
                u8 op23[2] = { 0x23u, 0u };
                struct RomNpcExtCallbacks ext16;
                struct RomNpcVmMemView mem16;
                memset(&ext16, 0, sizeof(ext16));
                memset(&mem16, 0, sizeof(mem16));
                ext16.spriteResumeAnim = test_cprep16_noop;
                mem16.ext = &ext16;
                /* Initial word at 0x0201D060 = 0x11223344:
                 * Load 1 (ror 8): 0x44112233 -> | 0x80 = 0x441122B3 -> stored at 0x0201D060
                 * Load 2 (ror 8): 0xB3441122 -> & ~0x100 = 0xB3441022 -> stored at 0x0201D060 */
                ngEwram[(aligned60 + 0u) - 0x02000000u] = 0x44u;
                ngEwram[(aligned60 + 1u) - 0x02000000u] = 0x33u;
                ngEwram[(aligned60 + 2u) - 0x02000000u] = 0x22u;
                ngEwram[(aligned60 + 3u) - 0x02000000u] = 0x11u;
                assert(RomGbaNpcStepOpcode(ngEwram, npc16, &mem16, op23, &pc16) == 1u);
                assert(ngEwram[(aligned60 + 0u) - 0x02000000u] == 0x22u);
                assert(ngEwram[(aligned60 + 1u) - 0x02000000u] == 0x10u);
                assert(ngEwram[(aligned60 + 2u) - 0x02000000u] == 0x44u);
                assert(ngEwram[(aligned60 + 3u) - 0x02000000u] == 0xB3u);

                /* Part C: SpriteObj_SetFlag3Bit2, IwramSpriteCall_632C_Obj, BN4_SPRITE_LOAD, ObjectKind2_Delete */
                {
                    static u8 fakeBus16[0x1000];
                    u32 obj16 = 0x0201D200u;
                    u32 sp16  = obj16 + 0x30u;
                    memset(fakeBus16, 0, sizeof(fakeBus16));
                    memset(ngEwram + (obj16 - 0x02000000u), 0, 0x100u);
                    ngEwram[(obj16 + 0u) - 0x02000000u] = 0x09u;
                    ngEwram[(obj16 + 2u) - 0x02000000u] = 0x30u; /* sprite sub-offset 0x30 */
                    ngEwram[(obj16 + 3u) - 0x02000000u] = 2u;    /* slot 2 */

                    /* 0x08002FE2 */
                    ngEwram[(sp16 + 3u) - 0x02000000u] = 0x01u;
                    RomGbaSpriteObjSetFlag3Bit2(ngEwram, obj16);
                    assert(ngEwram[(sp16 + 3u) - 0x02000000u] == 0x04u);

                    /* 0x0800287C (cache hit path -> 0x080028C4) */
                    memset(ngEwram + (0x0200F720u - 0x02000000u), 0, 0x40u);
                    ngEwram[(0x0200F720u + 4u) - 0x02000000u] = 0x05u; /* key = 0x0405 */
                    ngEwram[(0x0200F720u + 5u) - 0x02000000u] = 0x04u;
                    ngEwram[(0x0200F720u + 0x14u) - 0x02000000u] = 0x00u; /* ptr = 0x08000100 */
                    ngEwram[(0x0200F720u + 0x15u) - 0x02000000u] = 0x01u;
                    ngEwram[(0x0200F720u + 0x16u) - 0x02000000u] = 0x00u;
                    ngEwram[(0x0200F720u + 0x17u) - 0x02000000u] = 0x08u;
                    RomGbaSpriteLoad(ngEwram, obj16, 0x00u, 4u, 5u, 0x08000000u, 0x08000F00u, test_cprep16_r32, fakeBus16);
                    assert((ngEwram[obj16 - 0x02000000u] & 8u) == 0u);
                    assert(ngEwram[(sp16 + 0x18u) - 0x02000000u] == 0x04u); /* 0x08000104 */
                    assert(ngEwram[(sp16 + 0x15u) - 0x02000000u] == 8u);

                    /* 0x0800283C (IWRAM 0x0300632C): arch = 0x08000104, flags3 = 0 */
                    fakeBus16[0x104] = 0x20u; /* r3 = arch + 0x20 = 0x08000124 */
                    fakeBus16[0x124 + 8u] = 0x40u; /* r1 = arch + 0x40 = 0x08000144 */
                    fakeBus16[0x144] = 0x10u; /* r1 = 0x08000144 + 0x10 = 0x08000154 */
                    fakeBus16[0x154 + 1u] = 0x0Au; /* timer */
                    fakeBus16[0x154 + 2u] = 0x03u; /* frame flags */
                    RomGbaIwramSpriteInitFrameObj(ngEwram, obj16, test_cprep16_r8, test_cprep16_r32, fakeBus16);
                    assert(ngEwram[(sp16 + 1u) - 0x02000000u] == 0x0Au);
                    assert(ngEwram[(sp16 + 2u) - 0x02000000u] == 0x03u);

                    /* 0x0800427A ObjectKind2_Delete -> 0x08002DBE -> 0x08025CC6 */
                    ngEwram[(0x020015D0u + 3u) - 0x02000000u] = 0x20u; /* bit for slot 2 (0x20000000) */
                    ngEwram[(0x0200A42Cu + 3u) - 0x02000000u] = 0x40u; /* bit for affine slot 1 (0x40000000) */
                    ngEwram[(sp16 + 0x11u) - 0x02000000u] = 0x01u;
                    ngEwram[(sp16 + 0x13u) - 0x02000000u] = 0x02u; /* affine slot 1 */
                    RomGbaObjectKind2Delete(ngEwram, obj16);
                    assert(ngEwram[obj16 - 0x02000000u] == 0u);
                    assert(ngEwram[(0x020015D0u + 3u) - 0x02000000u] == 0u);
                    assert(ngEwram[(0x0200A42Cu + 3u) - 0x02000000u] == 0u);
                    assert((ngEwram[(sp16 + 0x11u) - 0x02000000u] & 3u) == 0u);
                }

                /* cprep17 Part D: ModCard var 0x12 writers (cap 8 / floor 2 + bug counters) */
                {
                    u32 sl17 = 0x02001000u;
                    u32 bug17 = 0x02001200u;
                    u32 var17 = 0x02001300u;
                    memset(ngEwram + (sl17 - 0x02000000u), 0, 0x400u);
                    /* [sl+0x64] = bug17, [sl+0x78] = var17 */
                    ngEwram[(sl17 + 0x64u) - 0x02000000u] = (u8)(bug17 & 0xFFu);
                    ngEwram[(sl17 + 0x65u) - 0x02000000u] = (u8)((bug17 >> 8) & 0xFFu);
                    ngEwram[(sl17 + 0x66u) - 0x02000000u] = (u8)((bug17 >> 16) & 0xFFu);
                    ngEwram[(sl17 + 0x67u) - 0x02000000u] = (u8)((bug17 >> 24) & 0xFFu);
                    ngEwram[(sl17 + 0x78u) - 0x02000000u] = (u8)(var17 & 0xFFu);
                    ngEwram[(sl17 + 0x79u) - 0x02000000u] = (u8)((var17 >> 8) & 0xFFu);
                    ngEwram[(sl17 + 0x7Au) - 0x02000000u] = (u8)((var17 >> 16) & 0xFFu);
                    ngEwram[(sl17 + 0x7Bu) - 0x02000000u] = (u8)((var17 >> 24) & 0xFFu);

                    /* Plus2: 5->7, 7->8 (cap), 10->8 (clamped); bug 3 increments each call */
                    ngEwram[(var17 + 0x12u) - 0x02000000u] = 5u;
                    RomGbaModCardCustomPlus2(ngEwram, sl17);
                    assert(ngEwram[(var17 + 0x12u) - 0x02000000u] == 7u);
                    assert(ngEwram[(bug17 + 3u) - 0x02000000u] == 1u);
                    RomGbaModCardCustomPlus2(ngEwram, sl17);
                    assert(ngEwram[(var17 + 0x12u) - 0x02000000u] == 8u);
                    assert(ngEwram[(bug17 + 3u) - 0x02000000u] == 2u);
                    ngEwram[(var17 + 0x12u) - 0x02000000u] = 10u;
                    RomGbaModCardCustomPlus2(ngEwram, sl17);
                    assert(ngEwram[(var17 + 0x12u) - 0x02000000u] == 8u);

                    /* Plus3: 4->7, 6->8 (cap), 8->8 */
                    ngEwram[(var17 + 0x12u) - 0x02000000u] = 4u;
                    RomGbaModCardCustomPlus3(ngEwram, sl17);
                    assert(ngEwram[(var17 + 0x12u) - 0x02000000u] == 7u);
                    assert(ngEwram[(bug17 + 3u) - 0x02000000u] == 4u);
                    ngEwram[(var17 + 0x12u) - 0x02000000u] = 6u;
                    RomGbaModCardCustomPlus3(ngEwram, sl17);
                    assert(ngEwram[(var17 + 0x12u) - 0x02000000u] == 8u);

                    /* Minus1: 5->4, 3->2, 2->2 (floor), 0->2 (floor); bug 0xB increments */
                    ngEwram[(var17 + 0x12u) - 0x02000000u] = 5u;
                    RomGbaModCardCustomMinus1(ngEwram, sl17);
                    assert(ngEwram[(var17 + 0x12u) - 0x02000000u] == 4u);
                    assert(ngEwram[(bug17 + 0x0Bu) - 0x02000000u] == 1u);
                    ngEwram[(var17 + 0x12u) - 0x02000000u] = 2u;
                    RomGbaModCardCustomMinus1(ngEwram, sl17);
                    assert(ngEwram[(var17 + 0x12u) - 0x02000000u] == 2u);
                    ngEwram[(var17 + 0x12u) - 0x02000000u] = 0u;
                    RomGbaModCardCustomMinus1(ngEwram, sl17);
                    assert(ngEwram[(var17 + 0x12u) - 0x02000000u] == 2u);
                    assert(ngEwram[(bug17 + 0x0Bu) - 0x02000000u] == 3u);

                    /* Minus2: 5->3, 4->2, 3->2 (floor), 1->2 (floor); bug 0xB increments */
                    ngEwram[(var17 + 0x12u) - 0x02000000u] = 5u;
                    RomGbaModCardCustomMinus2(ngEwram, sl17);
                    assert(ngEwram[(var17 + 0x12u) - 0x02000000u] == 3u);
                    RomGbaModCardCustomMinus2(ngEwram, sl17);
                    assert(ngEwram[(var17 + 0x12u) - 0x02000000u] == 2u);
                    ngEwram[(var17 + 0x12u) - 0x02000000u] = 1u;
                    RomGbaModCardCustomMinus2(ngEwram, sl17);
                    assert(ngEwram[(var17 + 0x12u) - 0x02000000u] == 2u);
                    assert(ngEwram[(bug17 + 0x0Bu) - 0x02000000u] == 6u);
                }

                /* cprep18 Part A: slot-8/9 owners (NumberSoul, JunkSoul, SearchSoul, DarkChips)
                 * vs RomCustomDealHandFromDeck for hand sizes 8, 9, and 10. */
                {
                    static u8 fakeRom18[0x20000];
                    struct RomChipRecord44 chips18[16];
                    u32 sl18 = 0x02001000u;
                    u32 bState18 = 0x02001400u;
                    u32 player18 = 0x02001500u;
                    u32 enemy18 = 0x02001580u;
                    u32 flags18 = 0x02001800u;
                    u32 cust18 = 0x02036440u;
                    u32 deck18 = 0x0203BE80u;
                    u32 rng18 = 0x12345678u;
                    u32 i;

                    memset(fakeRom18, 0, sizeof(fakeRom18));
                    memset(chips18, 0, sizeof(chips18));
                    chips18[1].chipClass = 0u;
                    chips18[2].chipClass = 1u;
                    chips18[3].chipClass = 2u;

                    /* Build minimal fake ROM DarkChip pick table pointer at 0x0801DF9C..0x0801DFB3 -> 0x0801EBB0 */
                    for (i = 0u; i < 6u; i++) {
                        u32 tAddr = 0x0801EBB0u;
                        u32 pOff = 0x1DF9Cu + (i << 2);
                        fakeRom18[pOff + 0u] = (u8)(tAddr & 0xFFu);
                        fakeRom18[pOff + 1u] = (u8)((tAddr >> 8) & 0xFFu);
                        fakeRom18[pOff + 2u] = (u8)((tAddr >> 16) & 0xFFu);
                        fakeRom18[pOff + 3u] = (u8)((tAddr >> 24) & 0xFFu);
                    }
                    for (i = 0u; i < 64u; i++) {
                        fakeRom18[0x1EBB0u + i] = (u8)((i & 1u) ? 0xBCu : 0xBDu);
                    }

                    /* Wire sl -> bState -> player & enemy, flags, and 12-chip deck */
                    memset(ngEwram + (sl18 - 0x02000000u), 0, 0x1000u);
                    ngEwram[(sl18 + 0x18u) - 0x02000000u] = (u8)(bState18 & 0xFFu);
                    ngEwram[(sl18 + 0x19u) - 0x02000000u] = (u8)((bState18 >> 8) & 0xFFu);
                    ngEwram[(sl18 + 0x1Au) - 0x02000000u] = (u8)((bState18 >> 16) & 0xFFu);
                    ngEwram[(sl18 + 0x1Bu) - 0x02000000u] = (u8)((bState18 >> 24) & 0xFFu);
                    ngEwram[(bState18 + 0x44u) - 0x02000000u] = (u8)(player18 & 0xFFu);
                    ngEwram[(bState18 + 0x45u) - 0x02000000u] = (u8)((player18 >> 8) & 0xFFu);
                    ngEwram[(bState18 + 0x46u) - 0x02000000u] = (u8)((player18 >> 16) & 0xFFu);
                    ngEwram[(bState18 + 0x47u) - 0x02000000u] = (u8)((player18 >> 24) & 0xFFu);
                    ngEwram[(bState18 + 0x48u) - 0x02000000u] = (u8)(enemy18 & 0xFFu);
                    ngEwram[(bState18 + 0x49u) - 0x02000000u] = (u8)((enemy18 >> 8) & 0xFFu);
                    ngEwram[(bState18 + 0x4Au) - 0x02000000u] = (u8)((enemy18 >> 16) & 0xFFu);
                    ngEwram[(bState18 + 0x4Bu) - 0x02000000u] = (u8)((enemy18 >> 24) & 0xFFu);
                    ngEwram[(player18 + 0x16u) - 0x02000000u] = 0u; /* side 0 */
                    ngEwram[(player18 + 0x24u) - 0x02000000u] = 100u; /* curHp */
                    ngEwram[(player18 + 0x26u) - 0x02000000u] = 100u; /* maxHp */
                    ngEwram[(enemy18 + 0x0Fu) - 0x02000000u] = 0xB5u; /* DarkChip-eligible enemy */
                    ngEwram[(bState18 + 8u) - 0x02000000u] = 3u; /* turn 3 */
                    /* Deck: 12 chips + 0xFFFF terminator */
                    for (i = 0u; i < 12u; i++) {
                        ngEwram[(deck18 + (i << 1)) - 0x02000000u] = (u8)(1u + i);
                        ngEwram[(deck18 + (i << 1) + 1u) - 0x02000000u] = 0u;
                    }
                    ngEwram[(deck18 + 24u) - 0x02000000u] = 0xFFu;
                    ngEwram[(deck18 + 25u) - 0x02000000u] = 0xFFu;

                    /* 1) NumberSoul (form 8), DarkChips OFF -> handSize 10, all 10 slots dealt */
                    memset(ngEwram + (cust18 - 0x02000000u), 0, 0x68u);
                    ngEwram[(cust18 + 0x0Fu) - 0x02000000u] = 8u;
                    ngEwram[(0x0203BEC0u + 0x12u) - 0x02000000u] = 5u;
                    assert(RomCustomInitHandSize(ngEwram, sl18, cust18) == 10u);
                    assert(RomCustomCheckDarkChips(ngEwram, fakeRom18, sizeof(fakeRom18),
                                                   sl18, flags18, cust18, test_cprep18_rng, &rng18) == 0u);
                    RomCustomDealHandFromDeck(ngEwram);
                    assert(ngEwram[(cust18 + 0x31u) - 0x02000000u] == 1u);
                    assert(ngEwram[(cust18 + 0x33u) - 0x02000000u] == 1u);

                    /* 2) NumberSoul (form 8), DarkChips ON -> clamps +0x11 to 8, slots 8 & 9 stay DarkChips (0x21) */
                    memset(ngEwram + (cust18 - 0x02000000u), 0, 0x68u);
                    ngEwram[(cust18 + 0x0Fu) - 0x02000000u] = 8u;
                    ngEwram[(cust18 + 0x1Du) - 0x02000000u] = 0x01u; /* modeFlags & 8 != 0 */
                    ngEwram[(flags18 + (0x0074u >> 3)) - 0x02000000u] = (u8)(0x80u >> (0x0074u & 7u));
                    ngEwram[(flags18 + (0x0416u >> 3)) - 0x02000000u] = (u8)(0x80u >> (0x0416u & 7u));
                    ngEwram[0x0203F6D0u - 0x02000000u] = 0u;
                    assert(RomCustomInitHandSize(ngEwram, sl18, cust18) == 10u);
                    assert(RomCustomCheckDarkChips(ngEwram, fakeRom18, sizeof(fakeRom18),
                                                   sl18, flags18, cust18, test_cprep18_rng, &rng18) == 1u);
                    assert(ngEwram[(cust18 + 0x11u) - 0x02000000u] == 8u);
                    RomCustomDealHandFromDeck(ngEwram);
                    assert(ngEwram[(cust18 + 0x31u) - 0x02000000u] == 0x21u);
                    assert(ngEwram[(cust18 + 0x33u) - 0x02000000u] == 0x21u);

                    /* 3) Normal form (0) + handSize 9 & 10 with DarkChips ON:
                     *    vanilla CheckDarkChips does NOT clamp +0x11 -> DealHandFromDeck overwrites slot 8 (and 9). */
                    {
                        u8 hs;
                        for (hs = 8u; hs <= 10u; hs++) {
                            memset(ngEwram + (cust18 - 0x02000000u), 0, 0x68u);
                            ngEwram[(cust18 + 0x0Fu) - 0x02000000u] = 0u;
                            ngEwram[(cust18 + 0x1Du) - 0x02000000u] = 0x01u;
                            ngEwram[(0x0203BEC0u + 0x12u) - 0x02000000u] = hs;
                            assert(RomCustomInitHandSize(ngEwram, sl18, cust18) == hs);
                            assert(RomCustomCheckDarkChips(ngEwram, fakeRom18, sizeof(fakeRom18),
                                                           sl18, flags18, cust18, test_cprep18_rng, &rng18) == 1u);
                            assert(ngEwram[(cust18 + 0x11u) - 0x02000000u] == hs);
                            RomCustomDealHandFromDeck(ngEwram);
                            assert(ngEwram[(cust18 + 0x31u) - 0x02000000u] == (hs >= 9u ? 0x01u : 0x21u));
                            assert(ngEwram[(cust18 + 0x33u) - 0x02000000u] == (hs >= 10u ? 0x01u : 0x21u));
                        }
                    }

                    /* 4) JunkSoul (0x0A) with handSize 8, 9, 10:
                     *    8 preserves recycled chips (0x11); 9/10 overwrite slot 8 (and 9). */
                    {
                        u8 hs;
                        ngEwram[0x020364A8u - 0x02000000u] = 2u;
                        ngEwram[(0x0203DB70u + 0u) - 0x02000000u] = 1u; ngEwram[(0x0203DB70u + 1u) - 0x02000000u] = 0u;
                        ngEwram[(0x0203DB70u + 2u) - 0x02000000u] = 2u; ngEwram[(0x0203DB70u + 3u) - 0x02000000u] = 0u;
                        for (hs = 8u; hs <= 10u; hs++) {
                            memset(ngEwram + (cust18 - 0x02000000u), 0, 0x68u);
                            ngEwram[(cust18 + 0x0Fu) - 0x02000000u] = 0x0Au;
                            ngEwram[(0x0203BEC0u + 0x12u) - 0x02000000u] = hs;
                            assert(RomCustomInitHandSize(ngEwram, sl18, cust18) == hs);
                            RomCustomSpawnJunkSoulChips(ngEwram, sl18, cust18, chips18, 16u,
                                                        NULL, test_cprep18_rng, &rng18);
                            assert(ngEwram[(cust18 + 0x31u) - 0x02000000u] == 0x11u);
                            assert(ngEwram[(cust18 + 0x33u) - 0x02000000u] == 0x11u);
                            RomCustomDealHandFromDeck(ngEwram);
                            assert(ngEwram[(cust18 + 0x31u) - 0x02000000u] == (hs >= 9u ? 0x01u : 0x11u));
                            assert(ngEwram[(cust18 + 0x33u) - 0x02000000u] == (hs >= 10u ? 0x01u : 0x11u));
                        }
                    }

                    /* 5) SearchSoul (0x04) with handSize 8, 9, 10:
                     *    8 preserves SHUFFLE (0x09); 9/10 overwrite slot 8 (and 9). */
                    {
                        u8 hs;
                        for (hs = 8u; hs <= 10u; hs++) {
                            memset(ngEwram + (cust18 - 0x02000000u), 0, 0x68u);
                            ngEwram[(cust18 + 0x0Fu) - 0x02000000u] = 4u;
                            ngEwram[(0x0203BEC0u + 0x12u) - 0x02000000u] = hs;
                            assert(RomCustomInitHandSize(ngEwram, sl18, cust18) == hs);
                            assert(RomCustomInitSearchSoulShuffle(ngEwram, cust18) == 1u);
                            assert(ngEwram[(cust18 + 0x31u) - 0x02000000u] == 0x09u);
                            assert(ngEwram[(cust18 + 0x33u) - 0x02000000u] == 0x09u);
                            assert(ngEwram[(cust18 + 0x1Au) - 0x02000000u] == 3u);
                            RomCustomDealHandFromDeck(ngEwram);
                            assert(ngEwram[(cust18 + 0x31u) - 0x02000000u] == (hs >= 9u ? 0x01u : 0x09u));
                            assert(ngEwram[(cust18 + 0x33u) - 0x02000000u] == (hs >= 10u ? 0x01u : 0x09u));
                        }
                    }
                }

                /* cprep20: real-struct canary tests for RomSoulBoostHand* (6-slot bound)
                 * and 31-entry all-folding test for RomCustomCommitPickedChips */
                {
                    struct {
                        struct RomBattleHandQueueDmg hq;
                        u8 canary[32];
                    } box;
                    struct RomChipRecord44 ctab20[4];
                    u32 i;

                    memset(ctab20, 0, sizeof(ctab20));
                    ctab20[1].flags09 = 2u; ctab20[1].subKind = 0x0Cu; /* Null */
                    ctab20[2].flags09 = 2u; ctab20[2].subKind = 0x08u; /* Break */
                    ctab20[3].flags09 = 2u; ctab20[3].subKind = 0x0Au; /* Wind */

                    /* (a) cursor 6 -> 0 boosted, struct & canary untouched */
                    memset(&box.hq, 0, sizeof(box.hq));
                    memset(box.canary, 0xA5, sizeof(box.canary));
                    box.hq.cursor = 6u;
                    assert(RomSoulBoostHandNull10(&box.hq, ctab20, 4u) == 0u);
                    assert(RomSoulBoostHandNullBreak30(&box.hq, ctab20, 4u) == 0u);
                    assert(RomSoulBoostHandWind10(&box.hq, ctab20, 4u) == 0u);
                    for (i = 0u; i < 6u; i++) { assert(box.hq.dmg[i] == 0u); }
                    for (i = 0u; i < 0x18u; i++) { assert(box.hq.pad0E[i] == 0u); }
                    for (i = 0u; i < 32u; i++) { assert(box.canary[i] == 0xA5u); }

                    /* (b) 6 matching chips, no terminator in chips[], pad0E == 0:
                     *     6 boosted, pad0E & canary untouched */
                    box.hq.cursor = 0u;
                    for (i = 0u; i < 6u; i++) { box.hq.chips[i] = 1u; box.hq.dmg[i] = 50u; }
                    assert(RomSoulBoostHandNull10(&box.hq, ctab20, 4u) == 6u);
                    for (i = 0u; i < 6u; i++) { assert(box.hq.dmg[i] == 60u); }
                    assert(RomSoulBoostHandNullBreak30(&box.hq, ctab20, 4u) == 6u);
                    for (i = 0u; i < 6u; i++) { assert(box.hq.dmg[i] == 90u); }
                    for (i = 0u; i < 6u; i++) { box.hq.chips[i] = 3u; }
                    assert(RomSoulBoostHandWind10(&box.hq, ctab20, 4u) == 6u);
                    for (i = 0u; i < 6u; i++) { assert(box.hq.dmg[i] == 100u); }
                    for (i = 0u; i < 0x18u; i++) { assert(box.hq.pad0E[i] == 0u); }
                    for (i = 0u; i < 32u; i++) { assert(box.canary[i] == 0xA5u); }

                    /* (c) terminator at slot 3, cursor 1 -> only slots 1..2 boosted */
                    for (i = 0u; i < 6u; i++) { box.hq.chips[i] = 1u; box.hq.dmg[i] = 10u; }
                    box.hq.chips[3] = 0xFFFFu;
                    box.hq.cursor = 1u;
                    assert(RomSoulBoostHandNull10(&box.hq, ctab20, 4u) == 2u);
                    assert(box.hq.dmg[0] == 10u && box.hq.dmg[1] == 20u &&
                           box.hq.dmg[2] == 20u && box.hq.dmg[3] == 10u && box.hq.dmg[4] == 10u);

                    /* (d) cursor 7 and cursor 255 -> 0 boosted, canary untouched */
                    box.hq.cursor = 7u;
                    assert(RomSoulBoostHandNull10(&box.hq, ctab20, 4u) == 0u);
                    assert(RomSoulBoostHandNullBreak30(&box.hq, ctab20, 4u) == 0u);
                    assert(RomSoulBoostHandWind10(&box.hq, ctab20, 4u) == 0u);
                    box.hq.cursor = 255u;
                    assert(RomSoulBoostHandNull10(&box.hq, ctab20, 4u) == 0u);
                    assert(RomSoulBoostHandNullBreak30(&box.hq, ctab20, 4u) == 0u);
                    assert(RomSoulBoostHandWind10(&box.hq, ctab20, 4u) == 0u);
                    for (i = 0u; i < 32u; i++) { assert(box.canary[i] == 0xA5u); }

                    /* 2) RomGbaSpriteCacheLoadListEx with full cache (count=8): returns 0 cleanly */
                    {
                        static u8 fakeBus19[0x1000];
                        memset(fakeBus19, 0, sizeof(fakeBus19));
                        ngEwram[0x0200F720u - 0x02000000u] = 8u;
                        assert(RomGbaSpriteCacheLoadListEx(ngEwram, 0x08000000u, 0x08000000u,
                                                           test_cprep16_r8, test_cprep16_r32,
                                                           NULL, fakeBus19) == 0u);
                    }

                    /* 3) RomCustomCommitPickedChips max valid folding hand (5 chips + 0xFFFF = 6 slots,
                     *    since 0x02033000 + 0x0C is dmg[0..5], +0x18 bonus[0..5], +0x24 subKind[0..5]):
                     *    slot 0 = chip 1 (flags09=2, dmg=40), slots 1..4 = 0x95 (Atk+10, dmg=10 each).
                     *    All 4 Atk+10 chips must fold into slot 0 -> bonus[0] == 40, queue == [1, 0xFFFF]. */
                    {
                        struct RomChipRecord44 ctabFold[2];
                        u32 sl20 = 0x02001000u;
                        u32 bState20 = 0x02001400u;
                        u32 cust20 = 0x02036440u;
                        u32 qBase20 = 0x02033000u - 0x02000000u;
                        memset(ctabFold, 0, sizeof(ctabFold));
                        ctabFold[1].flags09 = 2u;
                        memset(ngEwram + (sl20 - 0x02000000u), 0, 0x600u);
                        memset(ngEwram + (cust20 - 0x02000000u), 0, 0x68u);
                        ngEwram[(sl20 + 0x18u) - 0x02000000u] = (u8)(bState20 & 0xFFu);
                        ngEwram[(sl20 + 0x19u) - 0x02000000u] = (u8)((bState20 >> 8) & 0xFFu);
                        ngEwram[(sl20 + 0x1Au) - 0x02000000u] = (u8)((bState20 >> 16) & 0xFFu);
                        ngEwram[(sl20 + 0x1Bu) - 0x02000000u] = (u8)((bState20 >> 24) & 0xFFu);
                        ngEwram[(bState20 + 8u) - 0x02000000u] = 1u;
                        assert(RomCustomCommitPickedChips(ngEwram, sl20, cust20, ctabFold, 2u,
                                                          0u, NULL, test_cprep20_inject_5_folds, ngEwram, NULL) == 0u);
                        /* Queue must collapse to [chip 1, 0xFFFF] and bonus[0] (0x02033018) == 40 */
                        assert(ngEwram[qBase20 + 0u] == 1u && ngEwram[qBase20 + 1u] == 0u);
                        assert(ngEwram[qBase20 + 2u] == 0xFFu && ngEwram[qBase20 + 3u] == 0xFFu);
                        assert(ngEwram[qBase20 + 0x18u] == 40u && ngEwram[qBase20 + 0x19u] == 0u);
                    }
                }

                /* cprep21: Emotion/Mood callers, Full Synchro counter-hit trigger & aura */
                {
                    u32 sl21 = 0x02001000u;
                    u32 bState21 = 0x02001400u;
                    u32 flags21 = 0x02001800u;
                    u32 var21 = 0x02001C00u;
                    u32 actor21 = 0x02002000u;
                    u32 coll21 = 0x02002100u;
                    u32 ai21 = 0x020358B0u; /* side 0 AI record */
                    u32 aura21 = 0x02002200u;
                    u32 enemy21 = 0x02002300u;
                    u32 delAddr = 0u;
                    u8 barOut = 0u;
                    u32 s;

                    memset(ngEwram + (sl21 - 0x02000000u), 0, 0x1500u);
                    memset(ngEwram + (0x0203BEC0u - 0x02000000u), 0, 0x80u);
                    memset(ngEwram + (ai21 - 0x02000000u), 0, 0x180u);
                    memset(ngEwram + (0x0203DC80u - 0x02000000u), 0, 0x10u);

                    /* Wire sl -> bState, var21; actor -> coll, ai */
                    ngEwram[(sl21 + 0x18u) - 0x02000000u] = (u8)(bState21 & 0xFFu);
                    ngEwram[(sl21 + 0x19u) - 0x02000000u] = (u8)((bState21 >> 8) & 0xFFu);
                    ngEwram[(sl21 + 0x1Au) - 0x02000000u] = (u8)((bState21 >> 16) & 0xFFu);
                    ngEwram[(sl21 + 0x1Bu) - 0x02000000u] = (u8)((bState21 >> 24) & 0xFFu);
                    ngEwram[(sl21 + 0x78u) - 0x02000000u] = (u8)(var21 & 0xFFu);
                    ngEwram[(sl21 + 0x79u) - 0x02000000u] = (u8)((var21 >> 8) & 0xFFu);
                    ngEwram[(sl21 + 0x7Au) - 0x02000000u] = (u8)((var21 >> 16) & 0xFFu);
                    ngEwram[(sl21 + 0x7Bu) - 0x02000000u] = (u8)((var21 >> 24) & 0xFFu);
                    ngEwram[(actor21 + 0x54u) - 0x02000000u] = (u8)(coll21 & 0xFFu);
                    ngEwram[(actor21 + 0x55u) - 0x02000000u] = (u8)((coll21 >> 8) & 0xFFu);
                    ngEwram[(actor21 + 0x56u) - 0x02000000u] = (u8)((coll21 >> 16) & 0xFFu);
                    ngEwram[(actor21 + 0x57u) - 0x02000000u] = (u8)((coll21 >> 24) & 0xFFu);
                    ngEwram[(actor21 + 0x58u) - 0x02000000u] = (u8)(ai21 & 0xFFu);
                    ngEwram[(actor21 + 0x59u) - 0x02000000u] = (u8)((ai21 >> 8) & 0xFFu);
                    ngEwram[(actor21 + 0x5Au) - 0x02000000u] = (u8)((ai21 >> 16) & 0xFFu);
                    ngEwram[(actor21 + 0x5Bu) - 0x02000000u] = (u8)((ai21 >> 24) & 0xFFu);

                    /* 0x0800F59C: NaviCustClearMoodVar0 */
                    ngEwram[var21 - 0x02000000u] = 0x99u;
                    RomGbaNaviCustClearMoodVar0(ngEwram, sl21);
                    assert(ngEwram[var21 - 0x02000000u] == 0u);

                    /* 0x08007A12 & 0x08007A8C: BattleIsNotActive & BattleGetState32 */
                    assert(RomGbaBattleIsNotActive(ngEwram, sl21) == 1u);
                    ngEwram[(bState21 + 0x12u) - 0x02000000u] = 1u;
                    ngEwram[(bState21 + 0x13u) - 0x02000000u] = 1u;
                    ngEwram[(bState21 + 0x0Bu) - 0x02000000u] = 0u;
                    assert(RomGbaBattleIsNotActive(ngEwram, sl21) == 0u);
                    ngEwram[(bState21 + 0x32u) - 0x02000000u] = 0x05u;
                    assert(RomGbaBattleGetState32(ngEwram, sl21) == 5u);

                    /* 0x08007CE6: BattleCountEnemiesInIdRange */
                    ngEwram[(bState21 + 0x48u) - 0x02000000u] = (u8)(enemy21 & 0xFFu);
                    ngEwram[(bState21 + 0x49u) - 0x02000000u] = (u8)((enemy21 >> 8) & 0xFFu);
                    ngEwram[(bState21 + 0x4Au) - 0x02000000u] = (u8)((enemy21 >> 16) & 0xFFu);
                    ngEwram[(bState21 + 0x4Bu) - 0x02000000u] = (u8)((enemy21 >> 24) & 0xFFu);
                    ngEwram[(enemy21 + 0x0Fu) - 0x02000000u] = 0xE1u;
                    assert(RomGbaBattleCountEnemiesInIdRange(ngEwram, sl21, 0xE0, 0xE3) == 1u);
                    ngEwram[(enemy21 + 0x0Fu) - 0x02000000u] = 0x10u;
                    assert(RomGbaBattleCountEnemiesInIdRange(ngEwram, sl21, 0xE0, 0xE3) == 0u);

                    /* 0x080131E4 (THE Full Synchro counter-hit trigger): side 0 & side 1, dark stays 0 */
                    for (s = 0u; s < 2u; s++) {
                        u32 defNavi = 0x0203BEC0u + s * 0x40u;
                        u32 atkNavi = 0x0203BEC0u + (s ^ 1u) * 0x40u;
                        ngEwram[(actor21 + 0x16u) - 0x02000000u] = (u8)s;
                        ngEwram[defNavi - 0x02000000u] = 0x80u;
                        ngEwram[atkNavi - 0x02000000u] = 0x80u;
                        ngEwram[(coll21 + 0x38u) - 0x02000000u] = 0xFFu; /* counter-hit gain */
                        ngEwram[(coll21 + 0x36u) - 0x02000000u] = 0x90u; /* victim loss -> clamped to 1 */
                        RomGbaBattleApplyHitMoodDelta(ngEwram, sl21, flags21, actor21);
                        assert(ngEwram[atkNavi - 0x02000000u] == 0xFFu); /* Full Synchro! */
                        assert(ngEwram[defNavi - 0x02000000u] == 1u);
                        /* Dark mood (0) is never lifted by counter hit */
                        ngEwram[atkNavi - 0x02000000u] = 0u;
                        RomGbaBattleApplyHitMoodDelta(ngEwram, sl21, flags21, actor21);
                        assert(ngEwram[atkNavi - 0x02000000u] == 0u);
                    }

                    /* 0x0800C560 & 0x0800C5EA & 0x0800C67E: Anger trigger -> tick -> calm */
                    ngEwram[(actor21 + 0x16u) - 0x02000000u] = 0u;
                    ngEwram[0x0203BEC0u - 0x02000000u] = 0xFFu; /* Full Synchro before Anger */
                    ngEwram[(coll21 + 0x64u) - 0x02000000u] = 0u;
                    ngEwram[(coll21 + 0x68u + 1u) - 0x02000000u] = 0x02u; /* bit 0x200 trigger */
                    RomGbaBattleStepAngerMode(ngEwram, flags21, actor21);
                    assert(ngEwram[(ai21 + 0x2Eu) - 0x02000000u] == 0x58u &&
                           ngEwram[(ai21 + 0x2Fu) - 0x02000000u] == 0x02u); /* 600 frames */
                    assert(ngEwram[0x0203BEC0u - 0x02000000u] == 0x80u); /* reset to neutral */
                    /* Tick down from 1 -> 0 calls CalmAnger -> clears anger buf & sets 0xB3 */
                    ngEwram[(ai21 + 0x2Eu) - 0x02000000u] = 1u;
                    ngEwram[(ai21 + 0x2Fu) - 0x02000000u] = 0u;
                    RomGbaBattleStepAngerMode(ngEwram, flags21, actor21);
                    assert(ngEwram[(ai21 + 0x2Eu) - 0x02000000u] == 0u);
                    assert(ngEwram[0x02039600u - 0x02000000u] == 0xB3u &&
                           ngEwram[0x02039780u - 0x02000000u] == 0xB3u);
                    /* With Soul form set (+0x24 != 0), Anger is cleared immediately */
                    ngEwram[(0x0203BEC0u + 0x24u) - 0x02000000u] = 1u;
                    ngEwram[(coll21 + 0x68u + 1u) - 0x02000000u] = 0x02u;
                    RomGbaBattleStepAngerMode(ngEwram, flags21, actor21);
                    assert(ngEwram[(coll21 + 0x68u + 1u) - 0x02000000u] == 0u);
                    ngEwram[(0x0203BEC0u + 0x24u) - 0x02000000u] = 0u;

                    /* 0x0800EBC8: BattleCheckDarkSoulAutoFlag (Evil mood 0 -> sets side flag 1 & ai[+0x1B]=1) */
                    ngEwram[0x0203BEC0u - 0x02000000u] = 0u; /* Evil */
                    assert(RomGbaBattleCheckDarkSoulAutoFlag(ngEwram, sl21, actor21) == 1u);
                    assert(ngEwram[(0x0203DC80u + 1u) - 0x02000000u] == 1u);
                    assert(ngEwram[(ai21 + 0x1Bu) - 0x02000000u] == 1u);
                    assert(RomGbaBattleCheckDarkSoulAutoFlag(ngEwram, sl21, actor21) == 0u); /* already armed */

                    /* 0x08013318: BattleCheckDarkHoleCleanse (karma > 499 cleanses 0x0B -> 2) */
                    ngEwram[(actor21 + 0x12u) - 0x02000000u] = 2u;
                    ngEwram[(actor21 + 0x13u) - 0x02000000u] = 2u;
                    ngEwram[(0x0203AC70u + ((2u << 3) + 2u) * 0x20u) - 0x02000000u] = 0x0Bu;
                    ngEwram[(actor21 + 8u) - 0x02000000u] = 2u;
                    ngEwram[(actor21 + 9u) - 0x02000000u] = 2u;
                    RomBattleSetSideKarma(ngEwram, 0u, 499u);
                    assert(RomGbaBattleCheckDarkHoleCleanse(ngEwram, actor21, actor21, 0u) == 0u);
                    RomBattleSetSideKarma(ngEwram, 0u, 500u);
                    assert(RomGbaBattleCheckDarkHoleCleanse(ngEwram, actor21, actor21, 0u) == 1u);
                    assert(ngEwram[(0x0203AC70u + ((2u << 3) + 2u) * 0x20u) - 0x02000000u] == 2u);

                    /* 0x0800D836: BattleInitActorMoodAndFlags (karma 500 -> mood 0x99; FstBarr; coll+0x12=0x2D0) */
                    ngEwram[0x0203BEC0u - 0x02000000u] = 0x80u;
                    ngEwram[(0x0203BEC0u + 0x21u) - 0x02000000u] = 1u; /* FstBarr */
                    ngEwram[(0x0203BEC0u + 0x0Du) - 0x02000000u] = 0xFFu;
                    RomGbaBattleInitActorMoodAndFlags(ngEwram, actor21, 0u, 0u, NULL, test_cprep21_barrier_cb, &barOut);
                    assert(ngEwram[0x0203BEC0u - 0x02000000u] == 0x99u);
                    assert(barOut == 1u);
                    assert(ngEwram[(coll21 + 0x12u) - 0x02000000u] == 0xD0u &&
                           ngEwram[(coll21 + 0x13u) - 0x02000000u] == 0x02u);

                    /* 0x080CD276 & 0x080CD1E8: FullSynchroAura Spawn & Step (stays while 0xFF, deletes when != 2) */
                    ngEwram[0x0203BEC0u - 0x02000000u] = 0xFFu; /* Full Synchro */
                    assert(RomGbaSynchroAuraSpawn(ngEwram, actor21, ai21 + 0x60u, test_cprep21_spawn_aura, &aura21) == aura21);
                    assert(RomGbaSynchroAuraStep(ngEwram, sl21, aura21, 1u, 0u, test_cprep21_delete_obj, &delAddr) == 0u);
                    assert(delAddr == 0u);
                    ngEwram[0x0203BEC0u - 0x02000000u] = 0x80u; /* dropped out of Full Synchro */
                    assert(RomGbaSynchroAuraStep(ngEwram, sl21, aura21, 1u, 0u, test_cprep21_delete_obj, &delAddr) == 1u);
                    assert(delAddr == aura21);
                }
                /* === cprep22: Hit & damage application leaves and BattleActorSubHP callers === */
                {
                    u32 sl22 = 0x02003000u;
                    u32 bs22 = 0x02003100u;
                    u32 actor22 = 0x02003200u;
                    u32 coll22 = 0x02003400u;
                    u32 aux22 = 0x02003500u;
                    u32 opp22 = 0x02003600u;
                    u32 oppColl22 = 0x02003700u;
                    u32 obj22 = 0x02003800u;
                    u32 spawned22 = 0x02003900u;
                    struct TestCprep22Ctx c22;

                    memset(ngEwram, 0, sizeof(ngEwram));
                    memset(&c22, 0, sizeof(c22));
                    c22.spawnObjAddr = spawned22;

                    /* sl[+0x18] = bs22 */
                    ngEwram[(sl22 + 0x18u) - 0x02000000u] = (u8)(bs22 & 0xFFu);
                    ngEwram[(sl22 + 0x19u) - 0x02000000u] = (u8)((bs22 >> 8) & 0xFFu);
                    ngEwram[(sl22 + 0x1Au) - 0x02000000u] = (u8)((bs22 >> 16) & 0xFFu);
                    ngEwram[(sl22 + 0x1Bu) - 0x02000000u] = (u8)((bs22 >> 24) & 0xFFu);

                    /* bs[+0x44] = actor22 (side 0), bs[+0x48] = opp22 (side 1) */
                    ngEwram[(bs22 + 0x44u) - 0x02000000u] = (u8)(actor22 & 0xFFu);
                    ngEwram[(bs22 + 0x45u) - 0x02000000u] = (u8)((actor22 >> 8) & 0xFFu);
                    ngEwram[(bs22 + 0x46u) - 0x02000000u] = (u8)((actor22 >> 16) & 0xFFu);
                    ngEwram[(bs22 + 0x47u) - 0x02000000u] = (u8)((actor22 >> 24) & 0xFFu);
                    ngEwram[(bs22 + 0x48u) - 0x02000000u] = (u8)(opp22 & 0xFFu);
                    ngEwram[(bs22 + 0x49u) - 0x02000000u] = (u8)((opp22 >> 8) & 0xFFu);
                    ngEwram[(bs22 + 0x4Au) - 0x02000000u] = (u8)((opp22 >> 16) & 0xFFu);
                    ngEwram[(bs22 + 0x4Bu) - 0x02000000u] = (u8)((opp22 >> 24) & 0xFFu);

                    /* actor[+0x54] = coll22, actor[+0x58] = aux22, opp[+0x54] = oppColl22 */
                    ngEwram[(actor22 + 0x54u) - 0x02000000u] = (u8)(coll22 & 0xFFu);
                    ngEwram[(actor22 + 0x55u) - 0x02000000u] = (u8)((coll22 >> 8) & 0xFFu);
                    ngEwram[(actor22 + 0x56u) - 0x02000000u] = (u8)((coll22 >> 16) & 0xFFu);
                    ngEwram[(actor22 + 0x57u) - 0x02000000u] = (u8)((coll22 >> 24) & 0xFFu);
                    ngEwram[(actor22 + 0x58u) - 0x02000000u] = (u8)(aux22 & 0xFFu);
                    ngEwram[(actor22 + 0x59u) - 0x02000000u] = (u8)((aux22 >> 8) & 0xFFu);
                    ngEwram[(actor22 + 0x5Au) - 0x02000000u] = (u8)((aux22 >> 16) & 0xFFu);
                    ngEwram[(actor22 + 0x5Bu) - 0x02000000u] = (u8)((aux22 >> 24) & 0xFFu);
                    ngEwram[(opp22 + 0x54u) - 0x02000000u] = (u8)(oppColl22 & 0xFFu);
                    ngEwram[(opp22 + 0x55u) - 0x02000000u] = (u8)((oppColl22 >> 8) & 0xFFu);
                    ngEwram[(opp22 + 0x56u) - 0x02000000u] = (u8)((oppColl22 >> 16) & 0xFFu);
                    ngEwram[(opp22 + 0x57u) - 0x02000000u] = (u8)((oppColl22 >> 24) & 0xFFu);

                    /* 0x08007EE2: BattleGetSideFlagByte */
                    ngEwram[(bs22 + 0x14u) - 0x02000000u] = 0x05u;
                    ngEwram[(bs22 + 0x15u) - 0x02000000u] = 0x02u;
                    assert(RomGbaBattleGetSideFlagByte(ngEwram, sl22, 0u) == 0x05u);
                    assert(RomGbaBattleGetSideFlagByte(ngEwram, sl22, 1u) == 0x02u);

                    /* 0x0800C194: BattleSideBugDrainStep */
                    ngEwram[(0x0203BEC0u + 0x0Fu) - 0x02000000u] = 2u; /* drain every 2 frames */
                    ngEwram[(actor22 + 0x24u) - 0x02000000u] = 3u;     /* HP = 3 */
                    assert(RomGbaBattleSideBugDrainStep(ngEwram, sl22, 0u) == 0u);
                    assert(ngEwram[(aux22 + 4u) - 0x02000000u] == 1u);
                    assert(RomGbaBattleSideBugDrainStep(ngEwram, sl22, 0u) == 1u);
                    assert(ngEwram[(actor22 + 0x24u) - 0x02000000u] == 2u);
                    assert(ngEwram[(aux22 + 4u) - 0x02000000u] == 0u);
                    /* timer == 0xFF wraps to 0x100 in r3 -> drains 1 HP (2 -> 1), then stops at HP == 1 */
                    ngEwram[(aux22 + 4u) - 0x02000000u] = 0xFFu;
                    assert(RomGbaBattleSideBugDrainStep(ngEwram, sl22, 0u) == 1u);
                    assert(ngEwram[(actor22 + 0x24u) - 0x02000000u] == 1u);
                    assert(RomGbaBattleSideBugDrainStep(ngEwram, sl22, 0u) == 0u);
                    assert(ngEwram[(actor22 + 0x24u) - 0x02000000u] == 1u);

                    /* 0x08010278 / 0x080115A2 / 0x080116EA: dispatchers */
                    ngEwram[(actor22 + 0x1Fu) - 0x02000000u] = 4u;
                    assert(RomGbaBattleActorKnockbackDispatch(ngEwram, actor22, test_cprep22_dispatch_cb, &c22) == 0x080102FCu);
                    assert(c22.dispatchTarget == 0x080102FCu);
                    ngEwram[(actor22 + 0x1Fu) - 0x02000000u] = 8u; /* OOB */
                    assert(RomGbaBattleActorKnockbackDispatch(ngEwram, actor22, test_cprep22_dispatch_cb, &c22) == 0u);
                    ngEwram[(actor22 + 0x18u) - 0x02000000u] = 16u;
                    assert(RomGbaBattleActorFreezeCrushDispatch(ngEwram, actor22, test_cprep22_dispatch_cb, &c22) == 0x0801169Bu);
                    ngEwram[(actor22 + 0x18u) - 0x02000000u] = 4u;
                    assert(RomGbaBattleActorBubbleTrapDispatch(ngEwram, actor22, test_cprep22_dispatch_cb, &c22) == 0x08011746u);

                    /* 0x080117B6: BattleActorUpdateDrawVis (time stop off sets bit 1; opp status 0x2000 clears it) */
                    ngEwram[(actor22 + 0x16u) - 0x02000000u] = 1u; /* opp side relative to bs+0x0D==0 */
                    ngEwram[(bs22 + 0x44u) - 0x02000000u] = (u8)(opp22 & 0xFFu); /* side 0 player is opp22 */
                    ngEwram[(bs22 + 0x45u) - 0x02000000u] = (u8)((opp22 >> 8) & 0xFFu);
                    ngEwram[(actor22) - 0x02000000u] = 0u;
                    RomGbaBattleActorUpdateDrawVis(ngEwram, sl22, actor22);
                    assert((ngEwram[(actor22) - 0x02000000u] & 2u) == 2u);
                    ngEwram[(oppColl22 + 0x64u + 1u) - 0x02000000u] = 0x20u; /* status 0x2000 */
                    RomGbaBattleActorUpdateDrawVis(ngEwram, sl22, actor22);
                    assert((ngEwram[(actor22) - 0x02000000u] & 2u) == 0u);
                    ngEwram[(oppColl22 + 0x64u + 1u) - 0x02000000u] = 0u;

                    /* 0x080117FC: BattleActorTimeStopJitterStep */
                    ngEwram[(actor22 + 0x18u) - 0x02000000u] = 0u;
                    ngEwram[(actor22 + 0x36u) - 0x02000000u] = 0x50u;
                    ngEwram[(actor22 + 0x3Eu) - 0x02000000u] = 0x30u;
                    ngEwram[(coll22 + 0x28u) - 0x02000000u] = 10u; /* pending dmg -> arms 0x1E jitter */
                    ngEwram[0x02001790u - 0x02000000u] = 1u;
                    RomGbaBattleActorTimeStopJitterStep(ngEwram, sl22, actor22);
                    assert(ngEwram[(actor22 + 0x18u) - 0x02000000u] == 4u);
                    assert(ngEwram[(actor22 + 0x19u) - 0x02000000u] == 0x1Du); /* 0x1E -> 0x1D */
                    assert(ngEwram[(actor22 + 0x30u) - 0x02000000u] == 0x50u);

                    /* 0x080E387A / 0x080E4568 / 0x080E53D0: PanelDamageApplyStep (dmg >= HP clamps to 0) */
                    ngEwram[(actor22 + 0x24u) - 0x02000000u] = 40u; /* target HP = 40 */
                    ngEwram[(obj22 + 0x0Bu) - 0x02000000u] = 0u;
                    ngEwram[(obj22 + 0x12u) - 0x02000000u] = 2u;
                    ngEwram[(obj22 + 0x13u) - 0x02000000u] = 1u;
                    ngEwram[(obj22 + 0x16u) - 0x02000000u] = 1u;
                    ngEwram[(obj22 + 0x2Cu) - 0x02000000u] = 100u; /* dmg 100 >= 40 -> clamp 0 */
                    ngEwram[(obj22 + 0x4Cu) - 0x02000000u] = (u8)(actor22 & 0xFFu);
                    ngEwram[(obj22 + 0x4Du) - 0x02000000u] = (u8)((actor22 >> 8) & 0xFFu);
                    ngEwram[(obj22 + 0x4Eu) - 0x02000000u] = (u8)((actor22 >> 16) & 0xFFu);
                    ngEwram[(obj22 + 0x4Fu) - 0x02000000u] = (u8)((actor22 >> 24) & 0xFFu);
                    RomGbaBattlePanelDamageApplyStep(ngEwram, obj22, test_cprep22_spawn4_cb, &c22);
                    assert(ngEwram[(actor22 + 0x24u) - 0x02000000u] == 0u);
                    assert(ngEwram[(actor22 + 0x25u) - 0x02000000u] == 0u);
                    assert(c22.spawnCount == 3u);
                    assert(c22.spawnKinds[0] == 0x14u && c22.spawnKinds[1] == 0x14u && c22.spawnKinds[2] == 0x1Fu);
                    assert(ngEwram[(spawned22 + 0x12u) - 0x02000000u] == 2u &&
                           ngEwram[(spawned22 + 0x13u) - 0x02000000u] == 1u);
                    assert(ngEwram[(obj22 + 5u) - 0x02000000u] == 1u && ngEwram[(obj22 + 0x0Bu) - 0x02000000u] == 4u);
                    /* Once [obj+5] clears, state advances to 0x0C */
                    ngEwram[(obj22 + 5u) - 0x02000000u] = 0u;
                    RomGbaBattlePanelDamageApplyStep(ngEwram, obj22, test_cprep22_spawn4_cb, &c22);
                    assert(ngEwram[(obj22 + 9u) - 0x02000000u] == 0x0Cu);

                    /* 0x08014058 / 0x0801416C / 0x0801427A: three sibling hit-and-run wrappers */
                    memset(&c22, 0, sizeof(c22));
                    ngEwram[(actor22 + 2u) - 0x02000000u] = 0x60u; /* sprite offset 0x60 */
                    ngEwram[(actor22 + 9u) - 0x02000000u] = 0u;    /* state 0 */
                    ngEwram[(actor22 + 0x24u) - 0x02000000u] = 50u;
                    ngEwram[(coll22 + 0x28u) - 0x02000000u] = 0u;  /* zero damage */
                    ngEwram[(coll22 + 0x54u + 3u) - 0x02000000u] = 0x04u; /* bit 26 (0x04000000) */
                    ngEwram[(coll22 + 0x64u) - 0x02000000u] = 0u;
                    ngEwram[(coll22 + 0x68u) - 0x02000000u] = 0u;
                    ngEwram[(bs22 + 0x32u) - 0x02000000u] = 4u; /* time stop active */
                    /* Normal (0x08014058): killMask 0x00800002 ignores bit 26, AND allows state 0 in time stop */
                    assert(RomGbaBattleEnemyHitAndRunNormal(ngEwram, sl22, actor22, 0x08000000u,
                        test_cprep22_sfx_cb, test_cprep22_freeze_cb, test_cprep22_bubble_cb,
                        test_cprep22_state_cb, &c22) == 0u);
                    assert(c22.sfxCount == 0u && c22.stateCount == 1u && c22.lastState == 0u);
                    assert((ngEwram[(coll22 + 0x64u + 1u) - 0x02000000u] & 1u) == 0u); /* not marked dead */
                    /* StopAll (0x0801416C): killMask 0x0C800002 triggers death on bit 26 -> state 2! */
                    assert(RomGbaBattleEnemyHitAndRunStopAll(ngEwram, sl22, actor22, 0x08000000u,
                        test_cprep22_sfx_cb, test_cprep22_freeze_cb, test_cprep22_bubble_cb,
                        test_cprep22_state_cb, &c22) == 0u);
                    assert(ngEwram[(actor22 + 9u) - 0x02000000u] == 2u);
                    /* Reset death & bit 26; verify StopAll blocks state 0 in time stop (returns 3) while Boss allows it (returns 0) */
                    ngEwram[(actor22 + 9u) - 0x02000000u] = 0u;
                    ngEwram[(coll22 + 0x54u + 3u) - 0x02000000u] = 0u;
                    ngEwram[(coll22 + 0x64u + 1u) - 0x02000000u] = 0u;
                    ngEwram[(coll22 + 0x68u) - 0x02000000u] = 0u;
                    assert(RomGbaBattleEnemyHitAndRunStopAll(ngEwram, sl22, actor22, 0x08000000u,
                        test_cprep22_sfx_cb, test_cprep22_freeze_cb, test_cprep22_bubble_cb,
                        test_cprep22_state_cb, &c22) == 3u);
                    assert(RomGbaBattleEnemyHitAndRunBoss(ngEwram, sl22, actor22, 0x08000000u,
                        test_cprep22_sfx_cb, test_cprep22_freeze_cb, test_cprep22_bubble_cb,
                        test_cprep22_state_cb, &c22) == 0u);
                    /* Lethal damage (>= HP) clamps to 0, plays SFX 0xC8, sets palette bank 0xF0, enters state 2 */
                    ngEwram[(bs22 + 0x32u) - 0x02000000u] = 0u; /* time stop off */
                    ngEwram[(actor22 + 0x24u) - 0x02000000u] = 30u;
                    ngEwram[(coll22 + 0x28u) - 0x02000000u] = 80u;
                    assert(RomGbaBattleEnemyHitAndRunBoss(ngEwram, sl22, actor22, 0x08000000u,
                        test_cprep22_sfx_cb, test_cprep22_freeze_cb, test_cprep22_bubble_cb,
                        test_cprep22_state_cb, &c22) == 0u);
                    assert(ngEwram[(actor22 + 0x24u) - 0x02000000u] == 0u);
                    assert(c22.sfxCount == 1u && c22.lastSfx == 0xC8u);
                    assert((ngEwram[(actor22 + 0x60u + 0x15u) - 0x02000000u] & 0xF0u) == 0xF0u);
                    assert(ngEwram[(actor22 + 9u) - 0x02000000u] == 2u);
                }
                /* === cprep24: Battle runner callees + BN4_STATE_RUNNER / BN4_NAVI_RUNNER / BN4_ACTOR_RUN === */
                {
                    u32 sl24 = 0x02004000u;
                    u32 bs24 = 0x02004100u;
                    u32 actor24 = 0x02004200u;
                    u32 coll24 = 0x02004400u;
                    u32 fx24 = 0x02004600u;
                    u8 outX = 0u, outY = 0u;
                    u8 timedFx = 0u;
                    u32 blindMask = 0u;
                    struct TestCprep22Ctx c24;
                    struct RomGbaBattleRunnerCbs rCbs;

                    memset(ngEwram, 0, sizeof(ngEwram));
                    memset(&c24, 0, sizeof(c24));
                    memset(&rCbs, 0, sizeof(rCbs));
                    c24.spawnObjAddr = fx24;
                    rCbs.sfxFn = test_cprep22_sfx_cb;
                    rCbs.knockbackDispatchFn = test_cprep22_dispatch_cb;
                    rCbs.spawnObj4Fn = test_cprep22_spawn4_cb;
                    rCbs.runStateFn = test_cprep22_state_cb;

                    /* sl[+0x18] = bs24, actor[+0x54] = coll24, actor[+2] = 0x60 (sprite offset) */
                    ngEwram[(sl24 + 0x18u) - 0x02000000u] = (u8)(bs24 & 0xFFu);
                    ngEwram[(sl24 + 0x19u) - 0x02000000u] = (u8)((bs24 >> 8) & 0xFFu);
                    ngEwram[(sl24 + 0x1Au) - 0x02000000u] = (u8)((bs24 >> 16) & 0xFFu);
                    ngEwram[(sl24 + 0x1Bu) - 0x02000000u] = (u8)((bs24 >> 24) & 0xFFu);
                    ngEwram[(actor24 + 0x54u) - 0x02000000u] = (u8)(coll24 & 0xFFu);
                    ngEwram[(actor24 + 0x55u) - 0x02000000u] = (u8)((coll24 >> 8) & 0xFFu);
                    ngEwram[(actor24 + 0x56u) - 0x02000000u] = (u8)((coll24 >> 16) & 0xFFu);
                    ngEwram[(actor24 + 0x57u) - 0x02000000u] = (u8)((coll24 >> 24) & 0xFFu);
                    ngEwram[(actor24 + 2u) - 0x02000000u] = 0x60u;

                    /* 0x0800EEA2: BattlePickCloserPanelXY (dy priority, tie breaks to B) */
                    RomGbaBattlePickCloserPanelXY(3u, 2u, 1u, 2u, 4u, 3u, &outX, &outY);
                    assert(outX == 1u && outY == 2u); /* dyA=0 < dyB=1 -> A */
                    RomGbaBattlePickCloserPanelXY(3u, 2u, 1u, 2u, 5u, 2u, &outX, &outY);
                    assert(outX == 5u && outY == 2u); /* dyA==dyB, dxA==dxB -> B */

                    /* 0x0800EE4C: BattleRecordHitPanelPos (slot 0 clears to 0xFF; slot 1 writes closer) */
                    ngEwram[(actor24 + 0x16u) - 0x02000000u] = 1u; /* opp = 0 */
                    ngEwram[(actor24 + 0x12u) - 0x02000000u] = 4u;
                    ngEwram[(actor24 + 0x13u) - 0x02000000u] = 2u;
                    ngEwram[0x02037C60u - 0x02000000u] = 0u;
                    RomGbaBattleRecordHitPanelPos(ngEwram, actor24);
                    assert(ngEwram[0x02037A90u - 0x02000000u] == 0xFFu);
                    ngEwram[0x02037C60u - 0x02000000u] = 1u;
                    ngEwram[(0x02037C60u + 2u) - 0x02000000u] = 3u;
                    ngEwram[(0x02037C60u + 3u) - 0x02000000u] = 2u;
                    RomGbaBattleRecordHitPanelPos(ngEwram, actor24);
                    assert(ngEwram[0x02037A90u - 0x02000000u] == 4u &&
                           ngEwram[0x02037A91u - 0x02000000u] == 2u);

                    /* 0x08010F00: BattleNaviKnockbackDispatch */
                    ngEwram[(actor24 + 0x1Fu) - 0x02000000u] = 0u;
                    assert(RomGbaBattleNaviKnockbackDispatch(ngEwram, actor24, test_cprep22_dispatch_cb, &c24) == 0x08010294u);

                    /* 0x080103BC / 0x08010408 / 0x08010576: flash helpers */
                    ngEwram[(actor24 + 9u) - 0x02000000u] = 1u;
                    ngEwram[(bs24 + 0x40u) - 0x02000000u] = 2u; /* clock = 2 -> wave[2]=4<<5=0x80; toggle idx=1 */
                    ngEwram[(coll24 + 0x64u) - 0x02000000u] = 8u; /* poison bit 8 */
                    RomGbaBattleActorPoisonFlashStep(ngEwram, sl24, actor24);
                    assert(ngEwram[(actor24 + 0x66u) - 0x02000000u] == 0x80u);
                    ngEwram[(coll24 + 0x64u + 1u) - 0x02000000u] = 8u; /* stun bit 0x800 */
                    RomGbaBattleActorStunFlashStep(ngEwram, sl24, actor24);
                    assert(ngEwram[(actor24 + 0x66u) - 0x02000000u] == 0xFFu &&
                           ngEwram[(actor24 + 0x67u) - 0x02000000u] == 0x03u);
                    ngEwram[(bs24 + 0x12u) - 0x02000000u] = 1u;
                    ngEwram[(bs24 + 0x13u) - 0x02000000u] = 1u;
                    ngEwram[(0x0203BEC0u + 0x22u) - 0x02000000u] = 1u;
                    ngEwram[(coll24 + 0x0Bu) - 0x02000000u] = 5u;
                    RomGbaBattleActorCounterFlashStep(ngEwram, sl24, actor24);
                    assert(ngEwram[(actor24 + 0x66u) - 0x02000000u] == 0x1Fu &&
                           ngEwram[(actor24 + 0x67u) - 0x02000000u] == 0x00u);

                    /* 0x08010430: BattleActorUpdateVisAndBlind (local side blind callback + invuln blink) */
                    ngEwram[(actor24 + 0x16u) - 0x02000000u] = 0u; /* local side */
                    ngEwram[(coll24 + 0x64u + 1u) - 0x02000000u] = 0x22u; /* status 0x2200 (0x200 blink + 0x2000 blind) */
                    ngEwram[(coll24 + 0x18u) - 0x02000000u] = 0u; /* bit 1 clear -> hides */
                    RomGbaBattleActorUpdateVisAndBlind(ngEwram, sl24, actor24,
                        test_cprep24_bitmask_cb, test_cprep24_bitmask_cb, &blindMask);
                    assert((ngEwram[(actor24) - 0x02000000u] & 2u) == 0u);
                    assert(blindMask == 4u);

                    /* 0x0800C0A6 / 0x080E65C2 / 0x080E65DA: BN4_HIDE_STEP spawn -> delete */
                    ngEwram[(coll24 + 0x64u) - 0x02000000u] = 4u;
                    ngEwram[(coll24 + 0x64u + 1u) - 0x02000000u] = 0u;
                    RomGbaBattleHideStep(ngEwram, actor24, test_cprep22_spawn4_cb, &c24);
                    assert(c24.spawnCount == 1u && c24.spawnKinds[0] == 0x3Eu);
                    assert(ngEwram[(coll24 + 0x7Cu) - 0x02000000u] == (u8)(fx24 & 0xFFu));
                    ngEwram[(coll24 + 0x64u) - 0x02000000u] = 0u;
                    RomGbaBattleHideStep(ngEwram, actor24, test_cprep22_spawn4_cb, &c24);
                    assert(ngEwram[(fx24 + 8u) - 0x02000000u] == 8u);
                    assert(ngEwram[(coll24 + 0x7Cu) - 0x02000000u] == 0u);

                    /* 0x08013C48: BN4_STATE_RUNNER (time stop on -> 3; last state 7; HP=1 pending hit -> state 2) */
                    memset(&c24, 0, sizeof(c24));
                    c24.spawnObjAddr = fx24;
                    ngEwram[(actor24 + 9u) - 0x02000000u] = 7u; /* last entry of dat_080B362C */
                    ngEwram[(actor24 + 0x24u) - 0x02000000u] = 1u; /* HP = 1 */
                    ngEwram[(coll24 + 0x28u) - 0x02000000u] = 0u;
                    ngEwram[(coll24 + 0x64u) - 0x02000000u] = 0u;
                    ngEwram[(coll24 + 0x68u) - 0x02000000u] = 0u;
                    ngEwram[(bs24 + 0x32u) - 0x02000000u] = 4u; /* time stop active */
                    assert(RomGbaBattleStateRunner(ngEwram, sl24, actor24, 0x080B362Cu, &rCbs, &timedFx, &c24) == 3u);
                    /* Time stop off -> dispatches state 7 */
                    ngEwram[(bs24 + 0x32u) - 0x02000000u] = 0u;
                    assert(RomGbaBattleStateRunner(ngEwram, sl24, actor24, 0x080B362Cu, &rCbs, &timedFx, &c24) == 0u);
                    assert(c24.lastState == 7u);
                    /* Pending hit of 10 on HP=1 -> clamps to 0, SFX 0x6D, enters state 2 */
                    ngEwram[(coll24 + 0x28u) - 0x02000000u] = 10u;
                    assert(RomGbaBattleStateRunner(ngEwram, sl24, actor24, 0x080B362Cu, &rCbs, &timedFx, &c24) == 0u);
                    assert(ngEwram[(actor24 + 0x24u) - 0x02000000u] == 0u);
                    assert(c24.lastSfx == 0x6Du && c24.lastState == 2u);

                    /* 0x08013DB4: BN4_NAVI_RUNNER (invis timer 1 -> 0 SFX 0xB0; state 6; time stop -> 3; HP=1 hit -> state 2) */
                    memset(&c24, 0, sizeof(c24));
                    c24.spawnObjAddr = fx24;
                    ngEwram[(actor24 + 9u) - 0x02000000u] = 6u; /* last entry of dat_080B3574 */
                    ngEwram[(actor24 + 0x24u) - 0x02000000u] = 1u;
                    ngEwram[(coll24 + 0x28u) - 0x02000000u] = 0u;
                    ngEwram[(coll24 + 0x1Au) - 0x02000000u] = 1u; /* invis timer -> 0 triggers SFX 0xB0 */
                    ngEwram[(coll24 + 0x64u) - 0x02000000u] = 0u;
                    ngEwram[(coll24 + 0x64u + 1u) - 0x02000000u] = 0u;
                    ngEwram[(coll24 + 0x68u) - 0x02000000u] = 0u;
                    ngEwram[(bs24 + 0x32u) - 0x02000000u] = 0u;
                    assert(RomGbaBattleNaviRunner(ngEwram, sl24, actor24, 0x080B3574u, &rCbs, &timedFx, &c24) == 0u);
                    assert(c24.lastSfx == 0xB0u && c24.lastState == 6u);
                    ngEwram[(bs24 + 0x32u) - 0x02000000u] = 4u; /* time stop active */
                    assert(RomGbaBattleNaviRunner(ngEwram, sl24, actor24, 0x080B3574u, &rCbs, &timedFx, &c24) == 3u);
                    ngEwram[(coll24 + 0x28u) - 0x02000000u] = 5u; /* lethal hit on HP=1 even during time stop -> state 2 */
                    assert(RomGbaBattleNaviRunner(ngEwram, sl24, actor24, 0x080B3574u, &rCbs, &timedFx, &c24) == 0u);
                    assert(ngEwram[(actor24 + 0x24u) - 0x02000000u] == 0u && c24.lastState == 2u);

                    /* 0x08013F3E: BN4_ACTOR_RUN (time stop allows state 0, blocks state 1; lethal hit -> state 2) */
                    memset(&c24, 0, sizeof(c24));
                    ngEwram[(actor24 + 9u) - 0x02000000u] = 0u;
                    ngEwram[(actor24 + 0x24u) - 0x02000000u] = 1u;
                    ngEwram[(coll24 + 0x28u) - 0x02000000u] = 0u;
                    ngEwram[(coll24 + 0x64u) - 0x02000000u] = 0u;
                    ngEwram[(coll24 + 0x64u + 1u) - 0x02000000u] = 0u;
                    ngEwram[(coll24 + 0x68u) - 0x02000000u] = 0u;
                    ngEwram[(bs24 + 0x32u) - 0x02000000u] = 4u; /* time stop active */
                    assert(RomGbaBattleActorRun(ngEwram, sl24, actor24, 0x080B362Cu,
                        test_cprep22_sfx_cb, test_cprep22_freeze_cb, test_cprep22_bubble_cb,
                        test_cprep22_state_cb, &c24) == 0u);
                    ngEwram[(actor24 + 9u) - 0x02000000u] = 1u;
                    assert(RomGbaBattleActorRun(ngEwram, sl24, actor24, 0x080B362Cu,
                        test_cprep22_sfx_cb, test_cprep22_freeze_cb, test_cprep22_bubble_cb,
                        test_cprep22_state_cb, &c24) == 3u);
                    ngEwram[(coll24 + 0x28u) - 0x02000000u] = 1u; /* HP=1 -> 0 -> state 2 */
                    assert(RomGbaBattleActorRun(ngEwram, sl24, actor24, 0x080B362Cu,
                        test_cprep22_sfx_cb, test_cprep22_freeze_cb, test_cprep22_bubble_cb,
                        test_cprep22_state_cb, &c24) == 0u);
                    assert(ngEwram[(actor24 + 0x24u) - 0x02000000u] == 0u && c24.lastState == 2u);
                }
                /* === cprep26: AI framework leaves + Generic Navi States 0-5 & DuoDeletionState === */
                {
                    u32 sl26 = 0x02005000u;
                    u32 bs26 = 0x02005100u;
                    u32 rec26 = 0x02005200u;
                    u32 actor26 = 0x02005300u;
                    u32 coll26 = 0x02005500u;
                    u32 aux26 = 0x02005600u;
                    u32 fx26 = 0x02005700u;
                    u32 parent26 = 0x02005800u;
                    struct TestCprep26Ctx c26;

                    memset(ngEwram, 0, sizeof(ngEwram));
                    memset(&c26, 0, sizeof(c26));
                    c26.spawnFxAddr = fx26;
                    c26.bossIdx = 13u; /* kFlagTable[13] = 0x97 */

                    /* sl[+0x18]=bs26, bs[+0x3C]=rec26, actor[+0x54]=coll26, actor[+0x58]=aux26 */
                    ngEwram[(sl26 + 0x18u) - 0x02000000u] = (u8)(bs26 & 0xFFu);
                    ngEwram[(sl26 + 0x19u) - 0x02000000u] = (u8)((bs26 >> 8) & 0xFFu);
                    ngEwram[(sl26 + 0x1Au) - 0x02000000u] = (u8)((bs26 >> 16) & 0xFFu);
                    ngEwram[(sl26 + 0x1Bu) - 0x02000000u] = (u8)((bs26 >> 24) & 0xFFu);
                    ngEwram[(bs26 + 0x3Cu) - 0x02000000u] = (u8)(rec26 & 0xFFu);
                    ngEwram[(bs26 + 0x3Du) - 0x02000000u] = (u8)((rec26 >> 8) & 0xFFu);
                    ngEwram[(bs26 + 0x3Eu) - 0x02000000u] = (u8)((rec26 >> 16) & 0xFFu);
                    ngEwram[(bs26 + 0x3Fu) - 0x02000000u] = (u8)((rec26 >> 24) & 0xFFu);
                    ngEwram[(actor26 + 0x54u) - 0x02000000u] = (u8)(coll26 & 0xFFu);
                    ngEwram[(actor26 + 0x55u) - 0x02000000u] = (u8)((coll26 >> 8) & 0xFFu);
                    ngEwram[(actor26 + 0x56u) - 0x02000000u] = (u8)((coll26 >> 16) & 0xFFu);
                    ngEwram[(actor26 + 0x57u) - 0x02000000u] = (u8)((coll26 >> 24) & 0xFFu);
                    ngEwram[(actor26 + 0x58u) - 0x02000000u] = (u8)(aux26 & 0xFFu);
                    ngEwram[(actor26 + 0x59u) - 0x02000000u] = (u8)((aux26 >> 8) & 0xFFu);
                    ngEwram[(actor26 + 0x5Au) - 0x02000000u] = (u8)((aux26 >> 16) & 0xFFu);
                    ngEwram[(actor26 + 0x5Bu) - 0x02000000u] = (u8)((aux26 >> 24) & 0xFFu);
                    ngEwram[(actor26 + 2u) - 0x02000000u] = 0x60u;
                    ngEwram[(actor26 + 0x16u) - 0x02000000u] = 1u; /* side 1 */

                    /* 0x0800ACA6 & 0x080079C6 */
                    assert(RomGbaBattleActorGetSide(ngEwram, actor26) == 1u);
                    ngEwram[(bs26 + 0x13u) - 0x02000000u] = 2u;
                    RomGbaBattleSideAliveCountDec(ngEwram, sl26, actor26);
                    assert(ngEwram[(bs26 + 0x13u) - 0x02000000u] == 1u);

                    /* 0x08010D30: State 0 Appear */
                    assert(RomGbaBattleNaviState0Appear(ngEwram, sl26, actor26, NULL, NULL) == 0x0800FE00u);
                    ngEwram[(rec26 + 6u) - 0x02000000u] = 0x20u;
                    assert(RomGbaBattleNaviState0Appear(ngEwram, sl26, actor26, NULL, NULL) == 0x0800FCDEu);

                    /* 0x08010D4C / 0x08010DF8 / 0x08010FA6 / 0x08010FAE dispatchers */
                    ngEwram[(actor26 + 0x0Au) - 0x02000000u] = 4u;
                    assert(RomGbaBattleNaviState2DeletionDispatch(ngEwram, actor26, NULL, NULL) == 0x08010D96u);
                    ngEwram[(actor26 + 0x0Au) - 0x02000000u] = 8u;
                    assert(RomGbaBattleDuoDeletionDispatch(ngEwram, actor26, NULL, NULL) == 0x08010E62u);
                    assert(RomGbaBattleNaviState1IdleWrapper(actor26, NULL, NULL) == 0x0801013Au);
                    ngEwram[(actor26 + 0x0Du) - 0x02000000u] = 8u;
                    assert(RomGbaBattleNaviState5FreezeDispatch(ngEwram, actor26, NULL, NULL) == 0x0801111Au);

                    /* 0x08010D68: BattleNaviDeletionInit */
                    ngEwram[(coll26 + 1u) - 0x02000000u] = 1u;
                    ngEwram[(aux26 + 9u) - 0x02000000u] = 7u;
                    RomGbaBattleNaviDeletionInit(ngEwram, sl26, actor26);
                    assert(ngEwram[(bs26 + 0x13u) - 0x02000000u] == 0u);
                    assert(ngEwram[(coll26 + 1u) - 0x02000000u] == 0u);
                    assert(ngEwram[(aux26 + 9u) - 0x02000000u] == 0u);
                    assert(ngEwram[(actor26 + 0x0Au) - 0x02000000u] == 4u);

                    /* 0x08010D96: BattleNaviDeletionStep (init -> tick -> end sets [actor+8]=8 & clears shared dmg) */
                    ngEwram[(actor26 + 0x0Bu) - 0x02000000u] = 0u;
                    ngEwram[(0x0203C050u + 0x0Cu + 8u) - 0x02000000u] = (u8)(actor26 & 0xFFu);
                    ngEwram[(0x0203C050u + 0x0Cu + 9u) - 0x02000000u] = (u8)((actor26 >> 8) & 0xFFu);
                    ngEwram[(0x0203C050u + 0x0Cu + 10u) - 0x02000000u] = (u8)((actor26 >> 16) & 0xFFu);
                    ngEwram[(0x0203C050u + 0x0Cu + 11u) - 0x02000000u] = (u8)((actor26 >> 24) & 0xFFu);
                    RomGbaBattleNaviDeletionStep(ngEwram, sl26, actor26, test_cprep26_explosions_cb, test_cprep26_spawn_fx_cb, &c26);
                    assert(c26.explosionsCount == 1u && c26.spawnFxCount == 1u);
                    assert(ngEwram[(fx26 + 0x20u) - 0x02000000u] == 0x5Au);
                    assert(ngEwram[(actor26 + 0x20u) - 0x02000000u] == 0x59u);
                    ngEwram[(actor26 + 0x20u) - 0x02000000u] = 0u;
                    RomGbaBattleNaviDeletionStep(ngEwram, sl26, actor26, test_cprep26_explosions_cb, test_cprep26_spawn_fx_cb, &c26);
                    assert(ngEwram[(actor26 + 8u) - 0x02000000u] == 8u);
                    assert(ngEwram[(0x0203C050u + 0x0Cu + 8u) - 0x02000000u] == 0u);

                    /* 0x08010E18 & 0x08010E62: DuoDeletionFlashStep & FadeWait */
                    ngEwram[(actor26 + 0x0Bu) - 0x02000000u] = 0u;
                    RomGbaBattleDuoDeletionFlashStep(ngEwram, sl26, actor26, test_cprep26_explosions_cb, test_cprep26_fade_start_cb, &c26);
                    ngEwram[(actor26 + 0x20u) - 0x02000000u] = 0u;
                    RomGbaBattleDuoDeletionFlashStep(ngEwram, sl26, actor26, test_cprep26_explosions_cb, test_cprep26_fade_start_cb, &c26);
                    assert(c26.fadeStarted == 1u && ngEwram[(actor26 + 0x0Au) - 0x02000000u] == 8u);
                    c26.fadeBusy = 0u;
                    ngEwram[(actor26 + 8u) - 0x02000000u] = 0u;
                    RomGbaBattleDuoDeletionFadeWait(ngEwram, actor26, test_cprep26_fade_busy_cb, &c26);
                    assert(ngEwram[(actor26 + 8u) - 0x02000000u] == 8u);

                    /* 0x08010E88: State 3 Flinch (23f -> state 6) */
                    ngEwram[(actor26 + 0x0Bu) - 0x02000000u] = 0u;
                    ngEwram[(actor26 + 0x14u) - 0x02000000u] = 4u;
                    ngEwram[(actor26 + 0x15u) - 0x02000000u] = 2u;
                    RomGbaBattleNaviState3Flinch(ngEwram, actor26);
                    assert(ngEwram[(actor26 + 0x20u) - 0x02000000u] == 0x16u);
                    ngEwram[(actor26 + 0x20u) - 0x02000000u] = 0u;
                    RomGbaBattleNaviState3Flinch(ngEwram, actor26);
                    assert(ngEwram[(actor26 + 9u) - 0x02000000u] == 6u);

                    /* 0x08010F08: State 4 StunHold (stays while status&0x800, exits to state 6 when clear) */
                    ngEwram[(actor26 + 9u) - 0x02000000u] = 4u;
                    ngEwram[(actor26 + 0x0Bu) - 0x02000000u] = 0u;
                    ngEwram[(coll26 + 0x64u + 1u) - 0x02000000u] = 8u; /* status 0x800 */
                    RomGbaBattleNaviState4StunHold(ngEwram, actor26);
                    assert(ngEwram[(actor26 + 9u) - 0x02000000u] == 4u);
                    ngEwram[(coll26 + 0x64u + 1u) - 0x02000000u] = 0u;
                    RomGbaBattleNaviState4StunHold(ngEwram, actor26);
                    assert(ngEwram[(actor26 + 9u) - 0x02000000u] == 6u);

                    /* 0x08010F60 & 0x0801052C & 0x080124C8: DeleteWithFlag + CleanupAndDelete */
                    ngEwram[(coll26) - 0x02000000u] = 1u;
                    ngEwram[(coll26 + 0x78u) - 0x02000000u] = 0x04u;
                    ngEwram[0x020364ACu - 0x02000000u] = 0x0Fu;
                    ngEwram[(bs26 + 5u) - 0x02000000u] = 2u; /* side 1 count */
                    ngEwram[(actor26 + 0x0Bu) - 0x02000000u] = 0u;
                    RomGbaBattleNaviDeleteWithFlag(ngEwram, sl26, actor26,
                        test_cprep26_boss_idx_cb, test_cprep26_set_flag_cb, test_cprep26_delete_cb, &c26);
                    assert(c26.lastEventFlag == 0x97u);
                    assert(c26.deletedAddr == actor26);
                    assert(ngEwram[(coll26) - 0x02000000u] == 0u);
                    assert(ngEwram[0x020364ACu - 0x02000000u] == 0x0Bu);
                    assert(ngEwram[(bs26 + 5u) - 0x02000000u] == 1u);
                    /* Also test summoned-child unlink path ([actor+5] != 0) */
                    ngEwram[(actor26 + 5u) - 0x02000000u] = 1u;
                    ngEwram[(actor26 + 0x78u) - 0x02000000u] = (u8)(parent26 & 0xFFu);
                    ngEwram[(actor26 + 0x79u) - 0x02000000u] = (u8)((parent26 >> 8) & 0xFFu);
                    ngEwram[(actor26 + 0x7Au) - 0x02000000u] = (u8)((parent26 >> 16) & 0xFFu);
                    ngEwram[(actor26 + 0x7Bu) - 0x02000000u] = (u8)((parent26 >> 24) & 0xFFu);
                    ngEwram[(actor26 + 0x7Cu) - 0x02000000u] = 1u;
                    ngEwram[(parent26 + 0x68u) - 0x02000000u] = 2u;
                    ngEwram[(parent26 + 0x64u) - 0x02000000u] = 0xAAu;
                    RomGbaBattleActorCleanupAndDelete(ngEwram, sl26, actor26, test_cprep26_delete_cb, &c26);
                    assert(ngEwram[(parent26 + 0x68u) - 0x02000000u] == 1u);
                    assert(ngEwram[(parent26 + 0x64u) - 0x02000000u] == 0u);
                }
                /* === cprep27: Duo 1 — Frame, Decision, Wait & 5-Stage Move State Machine === */
                {
                    u32 actor27 = 0x02006000u;
                    u32 coll27 = 0x02006200u;
                    struct TestCprep27Ctx c27;

                    memset(ngEwram, 0, sizeof(ngEwram));
                    memset(&c27, 0, sizeof(c27));
                    ngEwram[(actor27 + 0x54u) - 0x02000000u] = (u8)(coll27 & 0xFFu);
                    ngEwram[(actor27 + 0x55u) - 0x02000000u] = (u8)((coll27 >> 8) & 0xFFu);
                    ngEwram[(actor27 + 0x56u) - 0x02000000u] = (u8)((coll27 >> 16) & 0xFFu);
                    ngEwram[(actor27 + 0x57u) - 0x02000000u] = (u8)((coll27 >> 24) & 0xFFu);
                    ngEwram[(actor27 + 2u) - 0x02000000u] = 0x60u;
                    ngEwram[(actor27 + 0x12u) - 0x02000000u] = 5u;
                    ngEwram[(actor27 + 0x13u) - 0x02000000u] = 2u;
                    ngEwram[(actor27 + 0x14u) - 0x02000000u] = 5u;
                    ngEwram[(actor27 + 0x15u) - 0x02000000u] = 2u;

                    /* 0x080C0538 / 0x080C0548 / 0x080C0568 / 0x080C0584 / 0x080C0986 */
                    assert(RomGbaDuoState1Idle(ngEwram, actor27, NULL, NULL) == 0x0801013Au);
                    assert(ngEwram[(actor27 + 0x11u) - 0x02000000u] == 0xFFu);
                    ngEwram[(actor27 + 9u) - 0x02000000u] = 4u;
                    ngEwram[(actor27 + 0x3Cu) - 0x02000000u] = 0x55u;
                    RomGbaDuoState4StunHold(ngEwram, actor27); /* status 0x800 clear -> redirects to 0x0F */
                    assert(ngEwram[(actor27 + 0x3Cu) - 0x02000000u] == 0u);
                    assert(ngEwram[(actor27 + 9u) - 0x02000000u] == 0x0Fu);
                    assert(RomGbaDuoState6DecisionDispatch(ngEwram, actor27, NULL, NULL) == 0x080C0585u);
                    ngEwram[(actor27 + 0x81u) - 0x02000000u] = 4u;
                    assert(RomGbaDuoDecisionPhaseDispatch(ngEwram, actor27, NULL, NULL) == 0x080C0640u);
                    ngEwram[(actor27 + 0x0Au) - 0x02000000u] = 16u;
                    assert(RomGbaDuoState8MoveDispatch(ngEwram, actor27, NULL, NULL) == 0x080C0ABDu);

                    /* 0x080C05A0: HP<=half triggers phaseInitFn; move counter < 2 triggers startMoveFn */
                    ngEwram[(actor27 + 0x24u) - 0x02000000u] = 0xE8u; /* 1000 */
                    ngEwram[(actor27 + 0x25u) - 0x02000000u] = 0x03u;
                    ngEwram[(actor27 + 0x26u) - 0x02000000u] = 0xD0u; /* 2000 -> half=1000 */
                    ngEwram[(actor27 + 0x27u) - 0x02000000u] = 0x07u;
                    RomGbaDuoDecisionChooseAction(ngEwram, actor27, test_cprep27_phase_init_cb, test_cprep27_start_move_cb, &c27);
                    assert(c27.phaseInitCount == 1u && c27.startMoveCount == 1u);

                    /* 0x080C0640 & 0x080C0658 & 0x080C092C */
                    ngEwram[(actor27 + 0x81u) - 0x02000000u] = 4u;
                    RomGbaDuoDecisionFollowUp(ngEwram, actor27);
                    assert(ngEwram[(actor27 + 0x81u) - 0x02000000u] == 0u);
                    RomGbaDuoStartMove(ngEwram, actor27, test_cprep27_pick_panel_cb, NULL, &c27);
                    assert(ngEwram[(actor27 + 0x85u) - 0x02000000u] == 3u && ngEwram[(actor27 + 9u) - 0x02000000u] == 8u);
                    ngEwram[(actor27 + 0x20u) - 0x02000000u] = 0u;
                    RomGbaDuoState7WaitTimer(ngEwram, actor27);
                    assert(ngEwram[(actor27 + 9u) - 0x02000000u] == 6u);

                    /* 0x080C09AC -> 0x080C09F0 -> 0x080C0A38 -> 0x080C0A70 -> 0x080C0ABC (5-stage move) */
                    RomGbaDuoMoveInit(ngEwram, actor27, 0u); /* blocked -> state 7 */
                    assert(ngEwram[(actor27 + 9u) - 0x02000000u] == 7u && ngEwram[(actor27 + 0x20u) - 0x02000000u] == 0x14u);
                    RomGbaDuoMoveInit(ngEwram, actor27, 1u); /* movable -> sub-state 4, timer 12 */
                    assert(ngEwram[(actor27 + 0x0Au) - 0x02000000u] == 4u && ngEwram[(actor27 + 0x20u) - 0x02000000u] == 0x0Cu);
                    ngEwram[(actor27 + 0x20u) - 0x02000000u] = 1u;
                    RomGbaDuoMoveRise(ngEwram, actor27, test_cprep27_sync_panel_cb, test_cprep27_release_cb, &c27);
                    assert(ngEwram[(actor27 + 0x0Au) - 0x02000000u] == 8u && ngEwram[(actor27 + 0x20u) - 0x02000000u] == 0x28u);
                    ngEwram[(actor27 + 0x20u) - 0x02000000u] = 1u;
                    RomGbaDuoMoveSlide(ngEwram, actor27, test_cprep27_sync_panel_cb, &c27);
                    assert(ngEwram[(actor27 + 0x0Au) - 0x02000000u] == 0x0Cu && ngEwram[(actor27 + 0x13u) - 0x02000000u] == 3u);
                    ngEwram[(actor27 + 0x20u) - 0x02000000u] = 1u;
                    RomGbaDuoMoveDrop(ngEwram, actor27, test_cprep27_sync_panel_cb, test_cprep27_aura_cb,
                        test_cprep27_shake_cb, test_cprep27_sfx_cb, &c27);
                    assert(ngEwram[(actor27 + 0x0Au) - 0x02000000u] == 0x10u && c27.lastSfx == 0x151u && c27.shakeCount == 1u);
                    ngEwram[(actor27 + 0x20u) - 0x02000000u] = 1u;
                    RomGbaDuoMoveLandWait(ngEwram, actor27);
                    assert(ngEwram[(actor27 + 9u) - 0x02000000u] == 6u);
                }
                /* === cprep34: Field Camera Follow, Map Bounds & BG Scroll Delta === */
                {
                    u32 sl34 = 0x02007000u;
                    u32 rnd34 = 0x02007100u;
                    u32 cam34 = 0x02007200u;
                    u32 tgt34 = 0x02007300u;

                    memset(ngEwram, 0, sizeof(ngEwram));
                    ngEwram[(sl34 + 8u) - 0x02000000u] = (u8)(rnd34 & 0xFFu);
                    ngEwram[(sl34 + 9u) - 0x02000000u] = (u8)((rnd34 >> 8) & 0xFFu);
                    ngEwram[(sl34 + 10u) - 0x02000000u] = (u8)((rnd34 >> 16) & 0xFFu);
                    ngEwram[(sl34 + 11u) - 0x02000000u] = (u8)((rnd34 >> 24) & 0xFFu);
                    ngEwram[(sl34 + 12u) - 0x02000000u] = (u8)(cam34 & 0xFFu);
                    ngEwram[(sl34 + 13u) - 0x02000000u] = (u8)((cam34 >> 8) & 0xFFu);
                    ngEwram[(sl34 + 14u) - 0x02000000u] = (u8)((cam34 >> 16) & 0xFFu);
                    ngEwram[(sl34 + 15u) - 0x02000000u] = (u8)((cam34 >> 24) & 0xFFu);

                    assert(RomFieldCamDiv256ByStep(0) == 0u);
                    assert(RomFieldCamDiv256ByStep(16) == 16u);
                    ngEwram[0x0200A42Cu - 0x02000000u] = 0x99u;
                    ngEwram[0x0200AB30u - 0x02000000u] = 0x77u;
                    RomFieldCamClearAuxBuffers(ngEwram);
                    assert(ngEwram[0x0200A42Cu - 0x02000000u] == 0u && ngEwram[0x0200AB30u - 0x02000000u] == 0u);

                    /* Map 64x40 tiles -> maxX = (64-30)<<18 = 136<<16 (136 px), maxY = (40-20)<<18 = 80<<16 */
                    ngEwram[0x0200D8E0u - 0x02000000u] = 64u;
                    ngEwram[0x0200D8E1u - 0x02000000u] = 40u;
                    ngEwram[(cam34 + 3u) - 0x02000000u] = 1u; /* follow enabled */
                    ngEwram[(cam34 + 0x10u) - 0x02000000u] = (u8)(tgt34 & 0xFFu);
                    ngEwram[(cam34 + 0x11u) - 0x02000000u] = (u8)((tgt34 >> 8) & 0xFFu);
                    ngEwram[(cam34 + 0x12u) - 0x02000000u] = (u8)((tgt34 >> 16) & 0xFFu);
                    ngEwram[(cam34 + 0x13u) - 0x02000000u] = (u8)((tgt34 >> 24) & 0xFFu);

                    /* Mode 12 (OrthoClamp): initX = 200<<16 clamps to maxX = 136<<16 -> screenX = 136 */
                    RomFieldCamInitBoundsAndPos(ngEwram, sl34, 200 << 16, 10 << 16, 0, 12u,
                        test_cprep34_shake_copy_cb, ngEwram);
                    assert(ngEwram[(cam34 + 4u) - 0x02000000u] == 136u);
                    assert(ngEwram[(cam34 + 6u) - 0x02000000u] == 10u);
                    assert(ngEwram[(rnd34 + 0x14u) - 0x02000000u] == 136u); /* BG1HOFS = 136 */

                    /* Follow target moves to (100<<16, 20<<16, 0) -> delta (-36, +10) applied to BG1 */
                    ngEwram[(tgt34 + 2u) - 0x02000000u] = 100u;
                    ngEwram[(tgt34 + 6u) - 0x02000000u] = 20u;
                    RomFieldCamUpdateTick(ngEwram, sl34, test_cprep34_shake_copy_cb, ngEwram);
                    assert(ngEwram[(cam34 + 4u) - 0x02000000u] == 100u);
                    assert(ngEwram[(cam34 + 6u) - 0x02000000u] == 20u);
                    assert(ngEwram[(rnd34 + 0x14u) - 0x02000000u] == 100u);
                    assert(ngEwram[(rnd34 + 0x16u) - 0x02000000u] == 20u);

                    /* Mode 0 (Iso projection): x=10<<16, y=6<<16, z=0 -> sx=16, sy=-2 */
                    ngEwram[(cam34 + 2u) - 0x02000000u] = 0u;
                    ngEwram[(cam34 + 3u) - 0x02000000u] = 0u;
                    RomFieldCamSetTargetPos(ngEwram, sl34, 10 << 16, 6 << 16, 0);
                    RomFieldCamUpdateTick(ngEwram, sl34, test_cprep34_shake_copy_cb, ngEwram);
                    assert(ngEwram[(cam34 + 4u) - 0x02000000u] == 16u);
                }
                /* === cprep35: Map Tile Streaming & Metatile Layer Writers === */
                {
                    u32 sl35 = 0x02008000u;
                    u32 cam35 = 0x02008100u;
                    u32 tm35 = 0x02018000u;  /* shadow tilemap base ([sl+0x28]) */
                    u32 map35 = 0x02014000u; /* decompressed map ([0x0200D8EC]) */
                    u16 t1 = 0u, t2 = 0u;

                    memset(ngEwram, 0, sizeof(ngEwram));
                    ngEwram[(sl35 + 0x0Cu) - 0x02000000u] = (u8)(cam35 & 0xFFu);
                    ngEwram[(sl35 + 0x0Du) - 0x02000000u] = (u8)((cam35 >> 8) & 0xFFu);
                    ngEwram[(sl35 + 0x0Eu) - 0x02000000u] = (u8)((cam35 >> 16) & 0xFFu);
                    ngEwram[(sl35 + 0x0Fu) - 0x02000000u] = (u8)((cam35 >> 24) & 0xFFu);
                    ngEwram[(sl35 + 0x28u) - 0x02000000u] = (u8)(tm35 & 0xFFu);
                    ngEwram[(sl35 + 0x29u) - 0x02000000u] = (u8)((tm35 >> 8) & 0xFFu);
                    ngEwram[(sl35 + 0x2Au) - 0x02000000u] = (u8)((tm35 >> 16) & 0xFFu);
                    ngEwram[(sl35 + 0x2Bu) - 0x02000000u] = (u8)((tm35 >> 24) & 0xFFu);
                    ngEwram[0x0200D8ECu - 0x02000000u] = (u8)(map35 & 0xFFu);
                    ngEwram[0x0200D8EDu - 0x02000000u] = (u8)((map35 >> 8) & 0xFFu);
                    ngEwram[0x0200D8EEu - 0x02000000u] = (u8)((map35 >> 16) & 0xFFu);
                    ngEwram[0x0200D8EFu - 0x02000000u] = (u8)((map35 >> 24) & 0xFFu);

                    RomMapTileSetDefaultDims(ngEwram);
                    assert(ngEwram[0x0200D8E0u - 0x02000000u] == 32u && ngEwram[0x0200D8E1u - 0x02000000u] == 32u);

                    /* Map header: layer1 at +0x10, layer2 at +0x900; put sentinel (0x1234, 0x5678) at (0,0) */
                    ngEwram[(map35 + 4u) - 0x02000000u] = 0x10u;
                    ngEwram[(map35 + 9u) - 0x02000000u] = 0x09u;
                    ngEwram[(map35 + 0x10u) - 0x02000000u] = 0x34u;
                    ngEwram[(map35 + 0x11u) - 0x02000000u] = 0x12u;
                    ngEwram[(map35 + 0x900u) - 0x02000000u] = 0x78u;
                    ngEwram[(map35 + 0x901u) - 0x02000000u] = 0x56u;

                    /* OOB (-1, 0) clamps to (0, 0) */
                    RomMapTileReadPair(ngEwram, -1, 0, &t1, &t2);
                    assert(t1 == 0x1234u && t2 == 0x5678u);

                    /* Full redraw + right scroll by 1 tile (screenX = 8 -> tileX = 1) */
                    RomMapTileStreamFullRedraw(ngEwram, sl35, NULL, NULL);
                    ngEwram[(cam35 + 4u) - 0x02000000u] = 8u;
                    RomMapTileStreamStep(ngEwram, sl35, NULL, NULL);
                    assert(ngEwram[0x0200D8E4u - 0x02000000u] == 1u);
                    /* Shadow tilemap layer 1 & 2 at (col=31, row=0) received sentinel from OOB read */
                    assert(ngEwram[(tm35 + 0x0800u + 31u * 2u) - 0x02000000u] == 0x34u);
                    assert(ngEwram[(tm35 + 0x1000u + 31u * 2u) - 0x02000000u] == 0x78u);

                    /* Single-layer writers */
                    RomMapTileWriteBg1(ngEwram, sl35, 0xABCDu, 2u, 3u);
                    RomMapTileWriteBg2(ngEwram, sl35, 0xEF01u, 2u, 3u);
                    assert(ngEwram[(tm35 + 0x0800u + 3u * 64u + 4u) - 0x02000000u] == 0xCDu);
                    assert(ngEwram[(tm35 + 0x1000u + 3u * 64u + 4u) - 0x02000000u] == 0x01u);
                }
                /* === cprep28: Duo 2 — Attack Dispatchers, Highlighters, Waiters & Recoil === */
                {
                    u32 a28 = 0x02009000u;
                    u32 hlCnt = 0u;
                    u32 barCode = 4u;

                    memset(ngEwram, 0, sizeof(ngEwram));
                    ngEwram[(a28 + 0x74u) - 0x02000000u] = 2u;
                    ngEwram[(a28 + 0x76u) - 0x02000000u] = 1u;
                    RomGbaDuoHighlightStored2x2(ngEwram, a28, test_cprep28_hl_cb, &hlCnt);
                    assert(hlCnt == 4u);
                    RomGbaDuoHighlight2x3(2u, test_cprep28_hl_cb, &hlCnt);
                    assert(hlCnt == 10u);

                    /* 6 attack dispatchers */
                    ngEwram[(a28 + 0x0Au) - 0x02000000u] = 8u;
                    assert(RomGbaDuoStateAMeteorDispatch(ngEwram, a28, NULL, NULL) == 0x080C0BA5u);
                    assert(RomGbaDuoStateEFistDispatch(ngEwram, a28, NULL, NULL) == 0x080C0D4Eu);
                    assert(RomGbaDuoStateBHandDispatch(ngEwram, a28, NULL, NULL) == 0x080C0E79u);
                    assert(RomGbaDuoStateDSweepDispatch(ngEwram, a28, NULL, NULL) == 0x080C0FD5u);
                    assert(RomGbaDuoStateCLaserDispatch(ngEwram, a28, NULL, NULL) == 0x080C10F5u);
                    ngEwram[(a28 + 0x0Au) - 0x02000000u] = 4u;
                    assert(RomGbaDuoState9BarrageDispatch(ngEwram, a28, NULL, NULL) == 0x080C1130u);

                    /* Waiters (incl. HP<=half phase-2 chain in HandWait1) */
                    ngEwram[(a28 + 0x20u) - 0x02000000u] = 1u;
                    RomGbaDuoMeteorWait(ngEwram, a28);
                    assert(ngEwram[(a28 + 0x0Au) - 0x02000000u] == 0x0Cu);
                    ngEwram[(a28 + 0x0Bu) - 0x02000000u] = 1u;
                    ngEwram[(a28 + 0x20u) - 0x02000000u] = 1u;
                    ngEwram[(a28 + 0x24u) - 0x02000000u] = 50u;
                    ngEwram[(a28 + 0x26u) - 0x02000000u] = 200u; /* HP <= half -> chains sub-state 8 */
                    RomGbaDuoHandWait1(ngEwram, a28);
                    assert(ngEwram[(a28 + 0x0Au) - 0x02000000u] == 8u);
                    ngEwram[(a28 + 0x0Bu) - 0x02000000u] = 1u;
                    ngEwram[(a28 + 0x20u) - 0x02000000u] = 1u;
                    RomGbaDuoHandWait2(ngEwram, a28);
                    assert(ngEwram[(a28 + 0x0Au) - 0x02000000u] == 0x10u);
                    ngEwram[(a28 + 0x0Bu) - 0x02000000u] = 1u;
                    ngEwram[(a28 + 0x20u) - 0x02000000u] = 1u;
                    RomGbaDuoSweepWait(ngEwram, a28);
                    assert(ngEwram[(a28 + 0x0Au) - 0x02000000u] == 0x0Cu);
                    ngEwram[(a28 + 0x20u) - 0x02000000u] = 1u;
                    RomGbaDuoLaserWait(ngEwram, a28);
                    assert(ngEwram[(a28 + 0x20u) - 0x02000000u] == 0x88u);

                    /* BarrageInit -> BarrageStep sentinel 4 wraps pattern +0x6C and enters state 7 */
                    ngEwram[(a28 + 0x6Cu) - 0x02000000u] = 8u; /* 8 + 4 = 12 -> wraps to 0 */
                    ngEwram[(a28 + 0x0Bu) - 0x02000000u] = 0u;
                    RomGbaDuoBarrageInit(ngEwram, a28, test_cprep28_barrage_cb, &barCode);
                    assert(ngEwram[(a28 + 0x6Cu) - 0x02000000u] == 0u && ngEwram[(a28 + 9u) - 0x02000000u] == 7u);

                    /* RecoilInit -> RecoilBack (8 frames -> mode 2) & RecoilReturn (12 frames -> mode 2) */
                    RomGbaDuoRecoilInit(ngEwram, a28, 0u);
                    ngEwram[(a28 + 0x7Du) - 0x02000000u] = 7u;
                    RomGbaDuoRecoilStep(ngEwram, a28);
                    assert(ngEwram[(a28 + 0x7Cu) - 0x02000000u] == 2u);
                    RomGbaDuoRecoilInit(ngEwram, a28, 1u);
                    ngEwram[(a28 + 0x7Du) - 0x02000000u] = 11u;
                    RomGbaDuoRecoilStep(ngEwram, a28);
                    assert(ngEwram[(a28 + 0x7Cu) - 0x02000000u] == 2u);
                }
                /* === cprep23: Part A (A1-A6 regression tests) & Part B (deferred callers + callees) === */
                {
                    /* A1: RomGbaWriteChipKey (RS = 0x64, BM = 0x47) */
                    u32 sl23 = 0x0200A000u;
                    u32 keyBuf23 = 0x0200A100u;
                    memset(ngEwram, 0, sizeof(ngEwram));
                    ngEwram[(sl23 + 0x84u) - 0x02000000u] = (u8)(keyBuf23 & 0xFFu);
                    ngEwram[(sl23 + 0x85u) - 0x02000000u] = (u8)((keyBuf23 >> 8) & 0xFFu);
                    ngEwram[(sl23 + 0x86u) - 0x02000000u] = (u8)((keyBuf23 >> 16) & 0xFFu);
                    ngEwram[(sl23 + 0x87u) - 0x02000000u] = (u8)((keyBuf23 >> 24) & 0xFFu);
                    ngEwram[(0x02000670u + 5u) - 0x02000000u] = 0x10u;
                    RomGbaWriteChipKey(ngEwram, sl23, 5u, 0u); /* RS: 0x10 ^ 0x64 = 0x74 */
                    assert(ngEwram[(keyBuf23 + 5u) - 0x02000000u] == 0x74u);
                    RomGbaWriteChipKey(ngEwram, sl23, 5u, 1u); /* BM: 0x10 ^ 0x47 = 0x57 */
                    assert(ngEwram[(keyBuf23 + 5u) - 0x02000000u] == 0x57u);

                    /* A2: RomGbaPickGateCheck & RomGbaPickGateCheckIcon (RS 0x64 / BM 0x47) */
                    {
                        struct RomChipRecord44 tbl23[6];
                        u32 passed = 0u;
                        memset(tbl23, 0, sizeof(tbl23));
                        tbl23[5].codes[0] = 1u;
                        ngEwram[(keyBuf23 + 5u) - 0x02000000u] = 0x74u; /* RS key */
                        RomGbaPickGateCheck(ngEwram, sl23, (u16)((1u << 9) | 5u), tbl23, 6u, 0u, &passed);
                        assert(passed == 1u);
                        RomGbaPickGateCheck(ngEwram, sl23, (u16)((1u << 9) | 5u), tbl23, 6u, 1u, &passed);
                        assert(passed == 0u);
                        ngEwram[(keyBuf23 + 5u) - 0x02000000u] = 0x57u; /* BM key */
                        RomGbaPickGateCheckIcon(ngEwram, sl23, (u16)((1u << 9) | 5u), tbl23, 6u, 1u, &passed);
                        assert(passed == 1u);
                    }

                    /* A3: RomStatusNormalizeHitPower (bit 15 doubles, bit 14 sets +0x0E=0x12, bit 13 does neither) */
                    {
                        u32 col23 = 0x0200A200u;
                        ngEwram[(col23 + 0x1Eu) - 0x02000000u] = 50u;
                        ngEwram[(col23 + 0x1Fu) - 0x02000000u] = 0x80u; /* bit 15 */
                        RomStatusNormalizeHitPower(ngEwram, col23);
                        assert(ngEwram[(col23 + 0x1Eu) - 0x02000000u] == 100u &&
                               ngEwram[(col23 + 0x0Eu) - 0x02000000u] == 0u);
                        ngEwram[(col23 + 0x1Eu) - 0x02000000u] = 50u;
                        ngEwram[(col23 + 0x1Fu) - 0x02000000u] = 0x40u; /* bit 14 */
                        ngEwram[(col23 + 0x0Cu) - 0x02000000u] = 9u;
                        RomStatusNormalizeHitPower(ngEwram, col23);
                        assert(ngEwram[(col23 + 0x1Eu) - 0x02000000u] == 50u &&
                               ngEwram[(col23 + 0x0Eu) - 0x02000000u] == 0x12u &&
                               ngEwram[(col23 + 0x0Cu) - 0x02000000u] == 0u);
                        ngEwram[(col23 + 0x0Eu) - 0x02000000u] = 0u;
                        ngEwram[(col23 + 0x1Eu) - 0x02000000u] = 50u;
                        ngEwram[(col23 + 0x1Fu) - 0x02000000u] = 0x20u; /* bit 13 */
                        RomStatusNormalizeHitPower(ngEwram, col23);
                        assert(ngEwram[(col23 + 0x0Eu) - 0x02000000u] == 0u);
                    }

                    /* A4: RomGbaChipAttackResolveEx (hand at 0x02035CB0 + side*0x50 + ROM enc flags) */
                    {
                        static u8 fakeRom23[32];
                        struct RomChipRecord44 tbl23[4];
                        struct RomChipAttackExtCallbacks ext23;
                        u32 bs23 = 0x0200A300u;
                        u32 act23 = 0x0200A400u;
                        u32 out23 = 0x0200A500u;
                        u32 emoCalls = 0u;
                        memset(fakeRom23, 0, sizeof(fakeRom23));
                        memset(tbl23, 0, sizeof(tbl23));
                        memset(&ext23, 0, sizeof(ext23));
                        tbl23[2].flags09 = 0x20u; /* DarkChip -> reads ROM enc+6 */
                        ext23.setEmotionF4DE = test_cprep23_set_emo_cb;
                        ext23.clearAngerC5EA = test_cprep23_clear_anger_cb;
                        ext23.ctx = &emoCalls;
                        ngEwram[(sl23 + 0x18u) - 0x02000000u] = (u8)(bs23 & 0xFFu);
                        ngEwram[(sl23 + 0x19u) - 0x02000000u] = (u8)((bs23 >> 8) & 0xFFu);
                        ngEwram[(sl23 + 0x1Au) - 0x02000000u] = (u8)((bs23 >> 16) & 0xFFu);
                        ngEwram[(sl23 + 0x1Bu) - 0x02000000u] = (u8)((bs23 >> 24) & 0xFFu);
                        /* bs+0x3C = 0x08000000 (ROM ptr), enc[6] = 0 -> triggers DarkChip mood/anger clear */
                        ngEwram[(bs23 + 0x3Fu) - 0x02000000u] = 0x08u;
                        ngEwram[(act23 + 0x16u) - 0x02000000u] = 1u; /* side 1 -> hand at 0x02035CB0 + 0x50 = 0x02035D00 */
                        ngEwram[(0x02035D00u + 2u) - 0x02000000u] = 2u; /* chipId = 2 */
                        ngEwram[(0x02035D00u + 2u + 0x0Cu) - 0x02000000u] = 80u; /* dmg = 80 */
                        RomGbaChipAttackResolveEx(ngEwram, fakeRom23, sizeof(fakeRom23),
                            sl23, act23, out23, 1u, tbl23, 4u, &ext23);
                        assert(ngEwram[(out23 + 0x14u) - 0x02000000u] == 2u);
                        assert(ngEwram[(out23 + 8u) - 0x02000000u] == 80u);
                        assert(emoCalls == 11u); /* setEmotion(1) + clearAnger(10) from ROM encFlags==0 */
                    }

                    /* A5: RomGbaRecalcMaxHp (32-bit compare: 0xFFE0 + 400 = 0x10170 >= curHp 500) */
                    {
                        u32 prog23 = 0x0200A600u;
                        u32 gs23 = 0x0200A700u;
                        u32 nc23 = 0x0200A800u;
                        ngEwram[(sl23 + 0x40u) - 0x02000000u] = (u8)(gs23 & 0xFFu);
                        ngEwram[(sl23 + 0x41u) - 0x02000000u] = (u8)((gs23 >> 8) & 0xFFu);
                        ngEwram[(sl23 + 0x42u) - 0x02000000u] = (u8)((gs23 >> 16) & 0xFFu);
                        ngEwram[(sl23 + 0x43u) - 0x02000000u] = (u8)((gs23 >> 24) & 0xFFu);
                        ngEwram[(sl23 + 0x44u) - 0x02000000u] = (u8)(prog23 & 0xFFu);
                        ngEwram[(sl23 + 0x45u) - 0x02000000u] = (u8)((prog23 >> 8) & 0xFFu);
                        ngEwram[(sl23 + 0x46u) - 0x02000000u] = (u8)((prog23 >> 16) & 0xFFu);
                        ngEwram[(sl23 + 0x47u) - 0x02000000u] = (u8)((prog23 >> 24) & 0xFFu);
                        ngEwram[(sl23 + 0x6Cu) - 0x02000000u] = (u8)(nc23 & 0xFFu);
                        ngEwram[(sl23 + 0x6Du) - 0x02000000u] = (u8)((nc23 >> 8) & 0xFFu);
                        ngEwram[(sl23 + 0x6Eu) - 0x02000000u] = (u8)((nc23 >> 16) & 0xFFu);
                        ngEwram[(sl23 + 0x6Fu) - 0x02000000u] = (u8)((nc23 >> 24) & 0xFFu);
                        ngEwram[(prog23 + 0x16u) - 0x02000000u] = 0xE0u;
                        ngEwram[(prog23 + 0x17u) - 0x02000000u] = 0xFFu; /* 0xFFE0 */
                        ngEwram[(nc23) - 0x02000000u] = 0x90u;
                        ngEwram[(nc23 + 1u) - 0x02000000u] = 0x01u;       /* +400 */
                        ngEwram[(gs23 + 0x20u) - 0x02000000u] = 0xF4u;
                        ngEwram[(gs23 + 0x21u) - 0x02000000u] = 0x01u;   /* curHp = 500 */
                        RomGbaRecalcMaxHp(ngEwram, sl23);
                        assert(ngEwram[(gs23 + 0x20u) - 0x02000000u] == 0xF4u &&
                               ngEwram[(gs23 + 0x21u) - 0x02000000u] == 0x01u); /* NOT clobbered */
                    }

                    /* A6: RomBattleHpBugDrainStep (timer == 0xFF -> 0x100 >= interval -> drains 1 HP) */
                    {
                        u16 hp23 = 100u;
                        u8 t23 = 0xFFu;
                        assert(RomBattleHpBugDrainStep(&hp23, &t23, 10u, 0u) == 1u);
                        assert(hp23 == 99u && t23 == 0u);
                    }

                    /* Part B: 0x08010C38, 0x08013A48 (BattleMegaManApplyHit), 0x080135A8 (BN4_NAVI_PRESTEP) + callees */
                    {
                        u32 bs23 = 0x0200B000u;
                        u32 act23 = 0x0200B100u;
                        u32 col23 = 0x0200B300u;
                        u32 aux23 = 0x0200B400u;
                        u32 dimObj23 = 0x0200B500u;
                        struct RomGbaMegaManApplyHitCbs mmCbs;
                        struct RomGbaNaviPrestepCbs preCbs;
                        u8 tfx = 0u;
                        memset(&mmCbs, 0, sizeof(mmCbs));
                        memset(&preCbs, 0, sizeof(preCbs));
                        ngEwram[(sl23 + 0x18u) - 0x02000000u] = (u8)(bs23 & 0xFFu);
                        ngEwram[(sl23 + 0x19u) - 0x02000000u] = (u8)((bs23 >> 8) & 0xFFu);
                        ngEwram[(sl23 + 0x1Au) - 0x02000000u] = (u8)((bs23 >> 16) & 0xFFu);
                        ngEwram[(sl23 + 0x1Bu) - 0x02000000u] = (u8)((bs23 >> 24) & 0xFFu);
                        ngEwram[(act23 + 0x54u) - 0x02000000u] = (u8)(col23 & 0xFFu);
                        ngEwram[(act23 + 0x55u) - 0x02000000u] = (u8)((col23 >> 8) & 0xFFu);
                        ngEwram[(act23 + 0x56u) - 0x02000000u] = (u8)((col23 >> 16) & 0xFFu);
                        ngEwram[(act23 + 0x57u) - 0x02000000u] = (u8)((col23 >> 24) & 0xFFu);
                        ngEwram[(act23 + 0x58u) - 0x02000000u] = (u8)(aux23 & 0xFFu);
                        ngEwram[(act23 + 0x59u) - 0x02000000u] = (u8)((aux23 >> 8) & 0xFFu);
                        ngEwram[(act23 + 0x5Au) - 0x02000000u] = (u8)((aux23 >> 16) & 0xFFu);
                        ngEwram[(act23 + 0x5Bu) - 0x02000000u] = (u8)((aux23 >> 24) & 0xFFu);
                        ngEwram[(act23 + 2u) - 0x02000000u] = 0x60u;

                        /* 0x08010C38: dim-chip counter interrupt */
                        ngEwram[(bs23 + 0x0Fu) - 0x02000000u] = 0x46u;
                        ngEwram[(aux23 + 0x45u) - 0x02000000u] = 0x08u; /* [[actor+0x58]+0x44] req 0x800 */
                        ngEwram[(0x0203BF90u + 0x50u + 1u) - 0x02000000u] = 2u; /* opp dim state 2 */
                        ngEwram[(0x02035CB0u + 2u) - 0x02000000u] = 7u; /* chipId 7 */
                        mmCbs.timeStop.canFireDimChipFn = test_cprep23_dim_check_cb;
                        mmCbs.timeStop.runDimChipRoutineFn = test_cprep23_dim_run_cb;
                        RomGbaBattleMegaManTimeStopStep(ngEwram, sl23, act23, &mmCbs.timeStop, &dimObj23);
                        assert(ngEwram[(0x0203BF90u + 1u) - 0x02000000u] == 1u); /* registered */
                        assert(ngEwram[(aux23 + 0x45u) - 0x02000000u] == 0u); /* req cleared */

                        /* 0x08013A48: BattleMegaManApplyHit UnderShirt (status 0x40000) keeps HP at 1 */
                        ngEwram[(act23 + 0x24u) - 0x02000000u] = 20u;
                        ngEwram[(col23 + 0x28u) - 0x02000000u] = 50u;
                        ngEwram[(col23 + 0x64u + 2u) - 0x02000000u] = 0x04u; /* status 0x40000 UnderShirt */
                        assert(RomGbaBattleMegaManApplyHit(ngEwram, sl23, act23, 0x08000000u, &mmCbs, &tfx, &dimObj23) == 0u);
                        assert(ngEwram[(act23 + 0x24u) - 0x02000000u] == 1u);
                        /* DarkSoul auto-save when lethal hit lands at HP=1 */
                        mmCbs.checkDarkSoulAutoFn = test_cprep23_ret_one_cb;
                        assert(RomGbaBattleMegaManApplyHit(ngEwram, sl23, act23, 0x08000000u, &mmCbs, &tfx, &dimObj23) == 0u);
                        assert(ngEwram[(act23 + 0x24u) - 0x02000000u] == 1u);
                        assert((ngEwram[(aux23 + 0x45u) - 0x02000000u] & 0x10u) == 0x10u);

                        /* 0x080135A8: BN4_NAVI_PRESTEP (Holy panel break + counter stun + guard hit FX) */
                        ngEwram[(bs23 + 0x32u) - 0x02000000u] = 1u; /* active bit 0 */
                        ngEwram[(bs23 + 0x12u) - 0x02000000u] = 1u;
                        ngEwram[(bs23 + 0x13u) - 0x02000000u] = 1u;
                        ngEwram[(act23 + 0x12u) - 0x02000000u] = 2u;
                        ngEwram[(act23 + 0x13u) - 0x02000000u] = 2u;
                        ngEwram[(0x0203AC70u + ((2u << 3) + 2u) * 0x20u) - 0x02000000u] = 9u; /* Holy panel */
                        ngEwram[(col23 + 0x54u) - 0x02000000u] = 0x40u; /* counter-hit stun bit */
                        ngEwram[(col23 + 0x54u + 2u) - 0x02000000u] = 0x02u; /* guard hit bit 0x20000 */
                        RomGbaBattleNaviPrestep(ngEwram, sl23, act23, &preCbs, NULL);
                        assert(ngEwram[(0x0203AC70u + ((2u << 3) + 2u) * 0x20u) - 0x02000000u] == 2u); /* Holy -> Normal */
                        assert((ngEwram[(col23 + 0x68u + 1u) - 0x02000000u] & 0x80u) == 0x80u); /* ailment 0x8000 */
                    }
                }
                /* === cprep30: Virus Appear Engine, Summoned Appear, Enemy Record & Battle Spawn === */
                {
                    static u8 fakeEnemyRom30[48];
                    u32 sl30 = 0x0200C000u;
                    u32 bs30 = 0x0200C100u;
                    u32 spec30 = 0x0200C200u;
                    u32 act30 = 0x0200C300u;
                    u32 col30 = 0x0200C500u;
                    u32 sum30 = 0x0200C600u;

                    memset(ngEwram, 0, sizeof(ngEwram));
                    memset(fakeEnemyRom30, 0, sizeof(fakeEnemyRom30));
                    ngEwram[(sl30 + 0x18u) - 0x02000000u] = (u8)(bs30 & 0xFFu);
                    ngEwram[(sl30 + 0x19u) - 0x02000000u] = (u8)((bs30 >> 8) & 0xFFu);
                    ngEwram[(sl30 + 0x1Au) - 0x02000000u] = (u8)((bs30 >> 16) & 0xFFu);
                    ngEwram[(sl30 + 0x1Bu) - 0x02000000u] = (u8)((bs30 >> 24) & 0xFFu);
                    ngEwram[(act30 + 0x54u) - 0x02000000u] = (u8)(col30 & 0xFFu);
                    ngEwram[(act30 + 0x55u) - 0x02000000u] = (u8)((col30 >> 8) & 0xFFu);
                    ngEwram[(act30 + 0x56u) - 0x02000000u] = (u8)((col30 >> 16) & 0xFFu);
                    ngEwram[(act30 + 0x57u) - 0x02000000u] = (u8)((col30 >> 24) & 0xFFu);
                    ngEwram[(act30 + 2u) - 0x02000000u] = 0x60u;

                    /* Enemy record id=1: HP=0x012C (300), elem=2 (Aqua -> 0x212C), objType=5, sub=1, atk=40 */
                    fakeEnemyRom30[12] = 0x2Cu;
                    fakeEnemyRom30[13] = 0x21u;
                    fakeEnemyRom30[14] = 5u;
                    fakeEnemyRom30[17] = 1u;
                    fakeEnemyRom30[22] = 40u;
                    assert(RomGbaBattleEnemyRecordAddr(0x08011888u, 2u) == 0x080118A0u);

                    /* 0x080067B4: BattleSpawnEnemy (enemyId=1, col=4, row=2, side=1) */
                    ngEwram[(spec30) - 0x02000000u] = 1u;
                    ngEwram[(spec30 + 1u) - 0x02000000u] = 4u;
                    ngEwram[(spec30 + 2u) - 0x02000000u] = 2u;
                    ngEwram[(spec30 + 3u) - 0x02000000u] = 0u; /* opponent side */
                    assert(RomGbaBattleSpawnEnemy(ngEwram, fakeEnemyRom30, sizeof(fakeEnemyRom30),
                        bs30, spec30, 0x08000000u, NULL, test_cprep30_spawn1_cb, &act30) == act30);
                    assert(ngEwram[(act30 + 0x24u) - 0x02000000u] == 0x2Cu &&
                           ngEwram[(act30 + 0x25u) - 0x02000000u] == 0x01u); /* HP = 300 */
                    assert(ngEwram[(act30 + 0x17u) - 0x02000000u] == 2u);     /* Aqua */
                    assert(ngEwram[(bs30 + 5u) - 0x02000000u] == 1u);         /* side 1 count */

                    /* 0x080F00F4: BN4_SPAWN_ENEMY */
                    ngEwram[(sum30 + 0x16u) - 0x02000000u] = 1u;
                    assert(RomGbaBattleSummonEnemy(ngEwram, fakeEnemyRom30, sizeof(fakeEnemyRom30),
                        sl30, sum30, 1u, 0x08000000u,
                        test_cprep30_free_panels_cb, test_cprep30_spawn1_cb, NULL, &act30) == act30);
                    assert(ngEwram[(act30 + 0x12u) - 0x02000000u] == 5u &&
                           ngEwram[(act30 + 0x13u) - 0x02000000u] == 2u);

                    /* Appear dispatchers + PlainWait/FadeIn/Done + WarpInit + Summoned + State1Idle */
                    ngEwram[(act30 + 0x0Au) - 0x02000000u] = 4u;
                    assert(RomGbaBattleAppearAltDispatch(ngEwram, act30, NULL, NULL) == 0x0800FD80u);
                    assert(RomGbaBattleAppearDispatch(ngEwram, act30, NULL, NULL) == 0x0800FE92u);
                    assert(RomGbaBattleAppearWarpDispatch(ngEwram, act30, NULL, NULL) == 0x0800FF9Cu);
                    assert(RomGbaBattleSummonedAppearDispatch(ngEwram, act30, NULL, NULL) == 0x080100C0u);

                    ngEwram[(act30 + 0x0Bu) - 0x02000000u] = 4u;
                    RomGbaBattleAppearPlainWait(ngEwram, sl30, act30, 1u, 1u, NULL, NULL, NULL, NULL);
                    assert(ngEwram[(act30 + 0x0Au) - 0x02000000u] == 4u && ngEwram[(act30 + 0x22u) - 0x02000000u] == 0x10u);
                    ngEwram[(act30 + 0x20u) - 0x02000000u] = 1u;
                    ngEwram[(act30 + 0x22u) - 0x02000000u] = 1u;
                    RomGbaBattleAppearPlainFadeIn(ngEwram, act30, NULL, NULL, NULL, NULL);
                    assert(ngEwram[(act30 + 0x0Au) - 0x02000000u] == 8u);
                    RomGbaBattleAppearPlainDone(ngEwram, sl30, act30, 2u, NULL, NULL);
                    assert(ngEwram[(act30 + 9u) - 0x02000000u] == 1u);

                    RomGbaBattleAppearWarpInit(ngEwram, act30, NULL, NULL, NULL);
                    assert(ngEwram[(act30 + 0x0Au) - 0x02000000u] == 4u);
                    ngEwram[(act30 + 0x22u) - 0x02000000u] = 1u;
                    RomGbaBattleSummonedAppearFlashOut(ngEwram, act30, NULL, NULL);
                    assert(ngEwram[(act30 + 0x0Au) - 0x02000000u] == 8u);
                    RomGbaBattleSummonedAppearDone(ngEwram, sl30, act30, NULL, NULL);
                    assert(ngEwram[(act30 + 9u) - 0x02000000u] == 1u);

                    ngEwram[(act30) - 0x02000000u] = 4u;
                    RomGbaBattleActorState1Idle(ngEwram, act30);
                    assert((ngEwram[(act30) - 0x02000000u] & 4u) == 0u && ngEwram[(act30 + 9u) - 0x02000000u] == 6u);
                }
                /* === cprep36: 16:9 Object, NPC & Menu-Sprite Culling === */
                {
                    u32 sl36   = 0x02005000u;
                    u32 main36 = 0x02005100u;
                    u32 cam36  = 0x02005200u;
                    u32 ovw36  = 0x02005300u;
                    u32 obj36  = 0x02005400u;
                    u32 pos36  = obj36 + 0x24u;
                    u32 spr36  = obj36 + 0x70u;
                    u32 frm36  = 0x02005600u;
                    u32 hdr36  = 0x02005620u;
                    u32 base36 = 0x02005640u;
                    u32 oam36  = 0x02005660u;
                    s32 sx36 = 0, sy36 = 0, sh36 = 0, gz36 = 4;
                    u32 mask36, npcNext36 = 0x02007000u, npcList36 = 0x02005700u;
                    u32 txtCtx36 = 0x02005800u, txtPc36 = 0x02005840u;

                    memset(ngEwram, 0, sizeof(ngEwram));
                    /* Wire sl[0]=main, sl[0xC]=cam, sl[0x40]=ovw */
                    ngEwram[(sl36 + 0u) - 0x02000000u] = (u8)(main36 & 0xFFu);
                    ngEwram[(sl36 + 1u) - 0x02000000u] = (u8)((main36 >> 8) & 0xFFu);
                    ngEwram[(sl36 + 2u) - 0x02000000u] = (u8)((main36 >> 16) & 0xFFu);
                    ngEwram[(sl36 + 3u) - 0x02000000u] = (u8)((main36 >> 24) & 0xFFu);
                    ngEwram[(sl36 + 0x0Cu) - 0x02000000u] = (u8)(cam36 & 0xFFu);
                    ngEwram[(sl36 + 0x0Du) - 0x02000000u] = (u8)((cam36 >> 8) & 0xFFu);
                    ngEwram[(sl36 + 0x0Eu) - 0x02000000u] = (u8)((cam36 >> 16) & 0xFFu);
                    ngEwram[(sl36 + 0x0Fu) - 0x02000000u] = (u8)((cam36 >> 24) & 0xFFu);
                    ngEwram[(sl36 + 0x40u) - 0x02000000u] = (u8)(ovw36 & 0xFFu);
                    ngEwram[(sl36 + 0x41u) - 0x02000000u] = (u8)((ovw36 >> 8) & 0xFFu);
                    ngEwram[(sl36 + 0x42u) - 0x02000000u] = (u8)((ovw36 >> 16) & 0xFFu);
                    ngEwram[(sl36 + 0x43u) - 0x02000000u] = (u8)((ovw36 >> 24) & 0xFFu);

                    /* IWRAM 0x03005EEC: Iso projection at origin -> (120, 82), shadowZ=4 -> shY=78 */
                    RomIwramProjectWorldIso(ngEwram, sl36, pos36, spr36, test_cprep36_ground_z_cb, &gz36, &sx36, &sy36, &sh36);
                    assert(sx36 == 120 && sy36 == 82 && sh36 == 78);

                    /* IWRAM 0x03005F5C: Ortho projection with flipFlag=1 -> X mirrored around 120 */
                    ngEwram[(pos36 + 2u) - 0x02000000u] = 20u;
                    RomIwramProjectWorldOrtho(ngEwram, sl36, pos36, spr36, 1u, &sx36, &sy36, &sh36);
                    assert(sx36 == 100 && sy36 == 80 && sh36 == 80);

                    /* Build 2-entry sub-OAM table in EWRAM: entry 0 at (+0,+0), entry 1 at (+120,+0) */
                    ngEwram[(obj36 + 2u) - 0x02000000u] = 0x70u;
                    ngEwram[(spr36 + 0x18u) - 0x02000000u] = (u8)(base36 & 0xFFu);
                    ngEwram[(spr36 + 0x19u) - 0x02000000u] = (u8)((base36 >> 8) & 0xFFu);
                    ngEwram[(spr36 + 0x1Au) - 0x02000000u] = (u8)((base36 >> 16) & 0xFFu);
                    ngEwram[(spr36 + 0x1Bu) - 0x02000000u] = (u8)((base36 >> 24) & 0xFFu);
                    ngEwram[(spr36 + 0x1Cu) - 0x02000000u] = (u8)(hdr36 & 0xFFu);
                    ngEwram[(spr36 + 0x1Du) - 0x02000000u] = (u8)((hdr36 >> 8) & 0xFFu);
                    ngEwram[(spr36 + 0x1Eu) - 0x02000000u] = (u8)((hdr36 >> 16) & 0xFFu);
                    ngEwram[(spr36 + 0x1Fu) - 0x02000000u] = (u8)((hdr36 >> 24) & 0xFFu);
                    ngEwram[(spr36 + 0x20u) - 0x02000000u] = (u8)(frm36 & 0xFFu);
                    ngEwram[(spr36 + 0x21u) - 0x02000000u] = (u8)((frm36 >> 8) & 0xFFu);
                    ngEwram[(spr36 + 0x22u) - 0x02000000u] = (u8)((frm36 >> 16) & 0xFFu);
                    ngEwram[(spr36 + 0x23u) - 0x02000000u] = (u8)((frm36 >> 24) & 0xFFu);
                    ngEwram[(base36) - 0x02000000u] = (u8)((oam36 - base36) & 0xFFu);
                    ngEwram[(oam36 + 0u) - 0x02000000u] = 0u; /* sub-OAM 0: dx=0, dy=0 */
                    ngEwram[(oam36 + 5u) - 0x02000000u] = 0u; /* sub-OAM 1: dx=+120, dy=0 */
                    ngEwram[(oam36 + 6u) - 0x02000000u] = 120u;
                    ngEwram[(oam36 + 10u) - 0x02000000u] = 0xFFu;

                    /* At Iso origin (sx=120): both sub-OAMs visible -> 0xC0000000, flags3 has bits 1 & 3 */
                    ngEwram[(spr36 + 0x13u) - 0x02000000u] = 0u; /* clear hFlip left by Ortho flipFlag=1 test */
                    ngEwram[(pos36 + 2u) - 0x02000000u] = 0u;
                    mask36 = RomIwramSpriteProjectAndCull(ngEwram, sl36, pos36, obj36, NULL, NULL, NULL);
                    assert(mask36 == 0xC0000000u);
                    assert((ngEwram[(spr36 + 3u) - 0x02000000u] & 0x0Au) == 0x0Au);

                    /* Push X to 305 (240 + 65, exact right cull edge): both culled -> mask 0 */
                    ngEwram[(pos36 + 2u) - 0x02000000u] = 185u; /* 120 + 185 = 305 */
                    mask36 = RomIwramSpriteProjectAndCull(ngEwram, sl36, pos36, obj36, NULL, NULL, NULL);
                    assert(mask36 == 0u && (ngEwram[(spr36 + 3u) - 0x02000000u] & 0x0Au) == 0u);

                    /* 0x08053F68..0x080540BC: MenuSprite pool + exact cull boundary at X=304 vs 305 */
                    RomMenuSpriteInitAll(ngEwram);
                    assert(ngEwram[(0x02008BB0u + 2u) - 0x02000000u] == 0x20u);
                    assert(RomMenuSpriteSpawn(ngEwram, 5u, 2u, 0x1234u) == 0x02008BB0u + 2u * 0x58u);
                    assert(RomMenuSpriteIsActive(ngEwram, 2u) == 9u);
                    /* Reuse spr36 at X=304 (visible: 304 < 305) vs X=305 (culled) */
                    ngEwram[(spr36 + 0x0Cu) - 0x02000000u] = (u8)(304u & 0xFFu);
                    ngEwram[(spr36 + 0x0Du) - 0x02000000u] = (u8)(304u >> 8);
                    ngEwram[(spr36 + 0x0Eu) - 0x02000000u] = 80u;
                    ngEwram[(spr36 + 0x0Fu) - 0x02000000u] = 0u;
                    assert(RomMenuSpriteCullSubOams(ngEwram, spr36, NULL, NULL) == 0x80000000u);
                    ngEwram[(spr36 + 0x0Cu) - 0x02000000u] = (u8)(305u & 0xFFu);
                    assert(RomMenuSpriteCullSubOams(ngEwram, spr36, NULL, NULL) == 0u);
                    RomMenuSpriteResetAll(ngEwram, NULL, NULL);
                    assert(RomMenuSpriteIsActive(ngEwram, 2u) == 0u);

                    /* 0x0805064C: ScriptCmd_positionTextCenter (20 cols -> x0=40,x1=200; 4 rows -> y0=52,y1=108) */
                    ngEwram[(txtPc36 + 2u) - 0x02000000u] = 20u;
                    ngEwram[(txtPc36 + 3u) - 0x02000000u] = 4u;
                    assert(RomScriptCmdPositionTextCenter(ngEwram, txtCtx36, &txtPc36, NULL, NULL) == 1u);
                    assert(ngEwram[(txtCtx36 + 0x18u) - 0x02000000u] == 40u &&
                           ngEwram[(txtCtx36 + 0x1Au) - 0x02000000u] == 200u);
                    assert(ngEwram[(txtCtx36 + 0x19u) - 0x02000000u] == 52u &&
                           ngEwram[(txtCtx36 + 0x1Bu) - 0x02000000u] == 108u);

                    /* 0x08026748 & 0x08026774: NpcSpawnList spawns 2 NPCs then stops at 0xFF */
                    ngEwram[(npcList36 + 0u) - 0x02000000u] = 0x11u;
                    ngEwram[(npcList36 + 4u) - 0x02000000u] = 0x22u;
                    ngEwram[(npcList36 + 8u) - 0x02000000u] = 0xFFu;
                    RomNpcSpawnList(ngEwram, sl36, npcList36, NULL, NULL, test_cprep36_spawn_k2_cb, &npcNext36);
                    assert(npcNext36 == 0x02007100u);
                    assert(ngEwram[(0x02007000u + 0x60u) - 0x02000000u] == 0x11u &&
                           ngEwram[(0x02007080u + 0x10u) - 0x02000000u] == 1u);
                }
                /* === cprep29: Duo 3 — Attack Spawners, Sub-States, 4 Forms & Helpers === */
                {
                    u32 duo29  = 0x02006000u;
                    u32 hand29 = 0x02006200u;
                    u32 arm29  = 0x02006400u;
                    struct TestCprep29Ctx c29;
                    u32 tier;

                    memset(ngEwram, 0, sizeof(ngEwram));
                    memset(&c29, 0, sizeof(c29));
                    c29.armAddr = arm29;
                    ngEwram[(duo29 + 0x70u) - 0x02000000u] = (u8)(hand29 & 0xFFu);
                    ngEwram[(duo29 + 0x71u) - 0x02000000u] = (u8)((hand29 >> 8) & 0xFFu);
                    ngEwram[(duo29 + 0x72u) - 0x02000000u] = (u8)((hand29 >> 16) & 0xFFu);
                    ngEwram[(duo29 + 0x73u) - 0x02000000u] = (u8)((hand29 >> 24) & 0xFFu);
                    ngEwram[(duo29 + 0x12u) - 0x02000000u] = 5u;
                    ngEwram[(duo29 + 0x13u) - 0x02000000u] = 2u;

                    /* Per-form tests across all 4 tiers (0=V1, 1=Alpha, 2=Beta, 3=Omega) */
                    for (tier = 0u; tier < 4u; ++tier) {
                        u32 expectedDmg = (tier + 1u) * 100u;
                        u32 expectedBarrage = (tier + 1u) * 50u;
                        ngEwram[(duo29 + 4u) - 0x02000000u] = (u8)tier;
                        assert((RomGbaDuoBarrageParamInit(ngEwram, duo29, NULL, NULL) & 0xFFFFu) == expectedBarrage);
                        (void)RomGbaDuoSweepSpawn(ngEwram, duo29, 0u, test_cprep29_spawn_atk_cb, &c29);
                        assert(c29.lastDmg == expectedDmg);
                        /* Pattern shuffle (phase 0) — check V1 (0x04040003) vs Omega unaligned LDR (0x04020100) */
                        RomGbaDuoPatternShuffle(ngEwram, duo29, 0u, NULL, NULL);
                        if (tier == 0u) {
                            assert(ngEwram[(duo29 + 0x60u) - 0x02000000u] == 0x03u);
                        } else if (tier == 3u) {
                            assert(ngEwram[(duo29 + 0x60u) - 0x02000000u] == 0x00u &&
                                   ngEwram[(duo29 + 0x61u) - 0x02000000u] == 0x01u);
                        }
                    }

                    /* Omega (tier=3) Meteor Init & Finish use +0x0A FX variant and 0x1A33 arm */
                    ngEwram[(duo29 + 4u) - 0x02000000u] = 3u;
                    ngEwram[(duo29 + 0x4Cu) - 0x02000000u] = (u8)(arm29 & 0xFFu);
                    ngEwram[(duo29 + 0x4Du) - 0x02000000u] = (u8)((arm29 >> 8) & 0xFFu);
                    ngEwram[(duo29 + 0x4Eu) - 0x02000000u] = (u8)((arm29 >> 16) & 0xFFu);
                    ngEwram[(duo29 + 0x4Fu) - 0x02000000u] = (u8)((arm29 >> 24) & 0xFFu);
                    RomGbaDuoMeteorInit(ngEwram, duo29, NULL, test_cprep29_spawn_fx_cb, NULL, NULL, &c29);
                    assert(c29.lastFx == 0x000A014Cu && ngEwram[(arm29 + 8u) - 0x02000000u] == 8u);
                    ngEwram[(duo29 + 0x20u) - 0x02000000u] = 1u;
                    RomGbaDuoMeteorSpawn(ngEwram, duo29, NULL, test_cprep29_spawn_atk_cb, &c29);
                    assert(c29.lastDmg == 400u && c29.lastR4 == 3u);
                    ngEwram[(duo29 + 0x20u) - 0x02000000u] = 0x11u;
                    RomGbaDuoMeteorFinish(ngEwram, duo29, NULL, test_cprep29_spawn_fx_cb, NULL, test_cprep29_spawn_obj3_cb, &c29);
                    assert(c29.lastFx == 0x000A014Du && c29.lastR4 == 0x1A33u);

                    /* Giant Fist Init + Impact Step (step 4 -> fxId 0x50 cracks 6 panels + camera shake) + Recover */
                    RomGbaDuoFistInit(ngEwram, duo29, NULL, NULL);
                    assert(ngEwram[(hand29 + 0x10u) - 0x02000000u] == 3u);
                    ngEwram[(duo29 + 0x20u) - 0x02000000u] = 1u;
                    ngEwram[(duo29 + 0x22u) - 0x02000000u] = 24u; /* step 4 = 0x50 */
                    RomGbaDuoFistStep(ngEwram, duo29, NULL, test_cprep29_spawn_fx_cb, NULL,
                        test_cprep29_spawn_atk_cb, test_cprep29_panel_flags_cb, test_cprep29_crack_cb,
                        test_cprep29_shake_cb, &c29);
                    assert(c29.crackCount == 6u && c29.shakeCount == 1u && ngEwram[(duo29 + 0x0Au) - 0x02000000u] == 8u);
                    ngEwram[(duo29 + 0x20u) - 0x02000000u] = 1u;
                    RomGbaDuoFistRecover(ngEwram, duo29, NULL, NULL, test_cprep29_spawn_fx_cb, &c29);
                    assert(ngEwram[(duo29 + 9u) - 0x02000000u] == 6u);

                    /* Hand Strike Aim1 (col 5 clamps to 3), Aim2, Return */
                    ngEwram[(duo29 + 0x0Bu) - 0x02000000u] = 0u;
                    RomGbaDuoHandAim1(ngEwram, duo29, test_cprep29_pick_target_cb, test_cprep29_hl_cb, test_cprep29_spawn_atk_cb, &c29);
                    assert(ngEwram[(duo29 + 0x74u) - 0x02000000u] == 3u && ngEwram[(hand29 + 9u) - 0x02000000u] == 4u);
                    ngEwram[(duo29 + 0x0Bu) - 0x02000000u] = 0u;
                    RomGbaDuoHandAim2(ngEwram, duo29, test_cprep29_pick_target_cb, test_cprep29_hl_cb, test_cprep29_spawn_atk_cb, &c29);
                    assert(ngEwram[(duo29 + 0x20u) - 0x02000000u] == 0x1Du);
                    ngEwram[(duo29 + 0x0Bu) - 0x02000000u] = 0u;
                    ngEwram[(duo29 + 0x20u) - 0x02000000u] = 1u;
                    RomGbaDuoHandReturn(ngEwram, duo29);
                    assert(ngEwram[(hand29 + 9u) - 0x02000000u] == 8u && ngEwram[(duo29 + 9u) - 0x02000000u] == 6u);

                    /* Column Sweep Aim1/Aim2 + Laser Init/FireStep + BarrageFireStep */
                    ngEwram[(duo29 + 0x0Bu) - 0x02000000u] = 0u;
                    RomGbaDuoSweepAim1(ngEwram, duo29, test_cprep29_hl_cb, test_cprep29_spawn_atk_cb, &c29);
                    ngEwram[(duo29 + 0x0Bu) - 0x02000000u] = 0u;
                    RomGbaDuoSweepAim2(ngEwram, duo29, test_cprep29_hl_cb, test_cprep29_spawn_atk_cb, &c29);
                    ngEwram[(duo29 + 0x0Bu) - 0x02000000u] = 1u;
                    ngEwram[(duo29 + 0x20u) - 0x02000000u] = 1u;
                    RomGbaDuoLaserInit(ngEwram, duo29, NULL, NULL);
                    assert(ngEwram[(duo29 + 0x74u) - 0x02000000u] == 0x11u && ngEwram[(duo29 + 0x0Au) - 0x02000000u] == 4u);
                    ngEwram[(duo29 + 0x0Bu) - 0x02000000u] = 1u;
                    ngEwram[(duo29 + 0x20u) - 0x02000000u] = 1u;
                    ngEwram[(duo29 + 0x22u) - 0x02000000u] = 8u;
                    RomGbaDuoLaserFireStep(ngEwram, duo29, test_cprep29_hl_cb, test_cprep29_spawn_atk_cb, &c29);
                    assert(ngEwram[(duo29 + 0x0Au) - 0x02000000u] == 8u);
                    ngEwram[(duo29 + 0x6Cu) - 0x02000000u] = 0u;
                    ngEwram[(duo29 + 0x22u) - 0x02000000u] = 0u;
                    ngEwram[(duo29 + 0x60u) - 0x02000000u] = 0u;
                    ngEwram[(duo29 + 0x61u) - 0x02000000u] = 4u;
                    assert(RomGbaDuoBarrageFireStep(ngEwram, duo29, NULL, NULL,
                        test_cprep29_spawn_atk_cb, test_cprep29_spawn_atk_cb, test_cprep29_spawn_fx_cb, &c29) == 4u);
                }
                /* === cprep25: N12/N13 C-vs-asm regression fixes (A1-A8) + Part B leaf === */
                {
                    u32 act25 = 0x02006000u;
                    u32 col25 = 0x02006200u;
                    u32 sl25  = 0x02006400u;
                    u32 st25  = 0x02006500u;
                    u32 pAddr = 0x0203AC70u + (((2u << 3) + 4u) << 5); /* (col=4,row=2) */
                    u8 fakeRom25[32];
                    u32 req25 = 0u, forb25 = 0u, wasSet25 = 0u, ioR8 = 0xCAFEBABEu;
                    u8 extRow25 = 3u;
                    struct TestCprep25MarkCtx m25;
                    struct RomChipRecord44 tbl25[2];
                    u32 passed25 = 0u, r0_25;

                    memset(ngEwram, 0, sizeof(ngEwram));
                    memset(fakeRom25, 0, sizeof(fakeRom25));
                    memset(&m25, 0, sizeof(m25));
                    memset(tbl25, 0, sizeof(tbl25));

                    /* A1: RomGbaPanelReserve/Unreserve write to 0x0203AC70 + ((row*8+col)*0x20) + 0x14 */
                    assert(RomGbaPanelReserve(ngEwram, 4u, 2u, act25) == 1u);
                    assert(ngEwram[(pAddr + 0x14u) - 0x02000000u] == (u8)(act25 & 0xFFu));
                    assert((ngEwram[(pAddr + 4u) - 0x02000000u] & 0x80u) == 0x80u);
                    assert(RomGbaPanelUnreserve(ngEwram, 4u, 2u, act25) == 1u);
                    assert(ngEwram[(pAddr + 0x14u) - 0x02000000u] == 0u);

                    /* A2: RomGbaActorSnapPosToPanel uses (col*40 - 140)<<16, (row*24 - 20)<<16 */
                    ngEwram[(act25 + 0x12u) - 0x02000000u] = 4u; /* 4*40-140 = +20 */
                    ngEwram[(act25 + 0x13u) - 0x02000000u] = 2u; /* 2*24-20 = +28 */
                    RomGbaActorSnapPosToPanel(ngEwram, act25);
                    assert(ngEwram[(act25 + 0x36u) - 0x02000000u] == 20u &&
                           ngEwram[(act25 + 0x3Au) - 0x02000000u] == 28u);

                    /* A3: RomEnemyMettaurPanelFlagsEx reads unmasked side=2 from ROM table */
                    fakeRom25[16] = 0x55u; fakeRom25[20] = 0xAAu;
                    ngEwram[(act25 + 0x16u) - 0x02000000u] = 2u;
                    RomEnemyMettaurPanelFlagsEx(ngEwram, fakeRom25, sizeof(fakeRom25), 0x08000000u, act25, &req25, &forb25);
                    assert(req25 == 0x55u && forb25 == 0xAAu);

                    /* A4: RomGbaBattleCurrentQueuedChipEx reads past 0x50 when idx >= 0x28 */
                    ngEwram[0x02035CB0u - 0x02000000u] = 0x30u; /* off = 2 + 0x60 = 0x62 > 0x50 */
                    ngEwram[(0x02035CB0u + 0x62u) - 0x02000000u] = 0x34u;
                    ngEwram[(0x02035CB0u + 0x63u) - 0x02000000u] = 0x12u;
                    assert(RomGbaBattleCurrentQueuedChipEx(ngEwram, 0u) == 0x1234u);

                    /* A5: RomAiTargetRowOrSelfEx uses bus callback for non-EWRAM target */
                    ngEwram[(act25 + 0x13u) - 0x02000000u] = 1u;
                    assert(RomAiTargetRowOrSelfEx(ngEwram, act25, 0x03001000u, test_cprep25_bus_read8_cb, &extRow25) == 3u);

                    /* A6: RomGbaPickGateCheckIcon over Mega limit returns r6 with outGatePassed=1 (Z=1) */
                    ngEwram[(sl25 + 0x18u) - 0x02000000u] = (u8)(st25 & 0xFFu);
                    ngEwram[(sl25 + 0x19u) - 0x02000000u] = (u8)((st25 >> 8) & 0xFFu);
                    ngEwram[(sl25 + 0x1Au) - 0x02000000u] = (u8)((st25 >> 16) & 0xFFu);
                    ngEwram[(sl25 + 0x1Bu) - 0x02000000u] = (u8)((st25 >> 24) & 0xFFu);
                    ngEwram[(st25 + 0x0Fu) - 0x02000000u] = 0x46u; /* r6 = 1 */
                    tbl25[1].chipClass = 1u; /* Mega */
                    ngEwram[(0x0203BEC0u + 0x13u) - 0x02000000u] = 2u; /* limit = 2 */
                    ngEwram[(0x02037BD8u + 1u) - 0x02000000u] = 3u;    /* used = 3 > 2 */
                    r0_25 = RomGbaPickGateCheckIcon(ngEwram, sl25, 1u, tbl25, 2u, 0u, &passed25);
                    assert(r0_25 == 1u && passed25 == 1u);

                    /* A7: RomStatusPanelBitClear & Ex return old word (not 1/0) */
                    ngEwram[(col25 + 0x78u) - 0x02000000u] = 0x20u;
                    ngEwram[(0x020360C0u + (((1u << 3) + 3u) << 2)) - 0x02000000u] = 0x60u;
                    assert(RomStatusPanelBitClearEx(ngEwram, 3u, 1u, col25, &wasSet25) == 0x60u && wasSet25 == 1u);

                    /* A8: RomStatusApplyPanelShapeEx mask path passes (row, callerR8) and sets ioR8=collAddr */
                    ngEwram[(col25 + 1u) - 0x02000000u] = 0x80u;
                    RomStatusApplyPanelShapeEx(ngEwram, fakeRom25, sizeof(fakeRom25), 0x08000000u, 0x08000000u,
                        col25, &ioR8, test_cprep25_panel_check_cb, test_cprep25_panel_mark_cb, &m25);
                    assert(m25.count == 1u && m25.lastR0 == 3u && m25.lastR1 == 0xCAFEBABEu && ioR8 == col25);

                    /* Part B leaf: 0x080205B8 RomCustomHidePreview */
                    ngEwram[(act25 + 2u) - 0x02000000u] = 7u;
                    RomCustomHidePreview(ngEwram, act25);
                    assert(ngEwram[(act25 + 0x18u) - 0x02000000u] == 7u &&
                           ngEwram[(act25 + 1u) - 0x02000000u] == 0x0Cu &&
                           ngEwram[(act25 + 2u) - 0x02000000u] == 0u);
                }
                /* === cprep31: Virus AI (BN4_VIRUS_PRESENT + Billy & Shrimpy families) === */
                {
                    u32 v31 = 0x02006000u;
                    u32 c31 = 0x02006200u;
                    struct TestCprep29Ctx atk31;
                    u32 tier;

                    memset(ngEwram, 0, sizeof(ngEwram));
                    memset(&atk31, 0, sizeof(atk31));
                    ngEwram[(v31 + 0x54u) - 0x02000000u] = (u8)(c31 & 0xFFu);
                    ngEwram[(v31 + 0x55u) - 0x02000000u] = (u8)((c31 >> 8) & 0xFFu);
                    ngEwram[(v31 + 0x56u) - 0x02000000u] = (u8)((c31 >> 16) & 0xFFu);
                    ngEwram[(v31 + 0x57u) - 0x02000000u] = (u8)((c31 >> 24) & 0xFFu);
                    ngEwram[(v31 + 0x24u) - 0x02000000u] = 50u; /* HP > 0 */

                    /* 0x08010736: BN4_VIRUS_PRESENT skips when timeStopped or status&0x00100C00 */
                    assert(RomGbaVirusPresent(ngEwram, v31, 1u, NULL, NULL, NULL) == 0u);
                    ngEwram[(v31 + 0x10u) - 0x02000000u] = 2u;
                    assert(RomGbaVirusPresent(ngEwram, v31, 0u, NULL, NULL, NULL) == 1u);
                    assert(ngEwram[(v31 + 0x11u) - 0x02000000u] == 2u);

                    /* Billy: type/update/state dispatchers + warp + per-tier Thunder dmg & cooldown */
                    ngEwram[(v31 + 8u) - 0x02000000u] = 4u;
                    assert(RomGbaBillyTypeRoutine(ngEwram, v31, 0u, NULL, NULL, NULL, NULL) == 0x080B9568u);
                    ngEwram[(v31 + 9u) - 0x02000000u] = 9u;
                    assert(RomGbaBillyUpdateDispatch(ngEwram, v31, NULL, NULL) == 0x080B98A6u);
                    RomGbaBillyAiInitWait(ngEwram, v31);
                    assert(ngEwram[(v31 + 9u) - 0x02000000u] == 7u && ngEwram[(v31 + 0x20u) - 0x02000000u] == 0x28u);
                    assert(RomGbaBillyAdvanceMoveCount(ngEwram, v31, 1u) == 2u);
                    ngEwram[(v31 + 0x84u) - 0x02000000u] = 5u;
                    ngEwram[(v31 + 0x85u) - 0x02000000u] = 2u;
                    RomGbaBillyWarpStart(ngEwram, v31, 1u, NULL, NULL);
                    assert(ngEwram[(v31 + 0x0Au) - 0x02000000u] == 4u && ngEwram[(v31 + 0x20u) - 0x02000000u] == 5u);
                    ngEwram[(v31 + 0x20u) - 0x02000000u] = 1u;
                    RomGbaBillyWarpArrive(ngEwram, v31, NULL, NULL, NULL);
                    assert(ngEwram[(v31 + 0x12u) - 0x02000000u] == 5u && ngEwram[(v31 + 0x0Au) - 0x02000000u] == 8u);
                    for (tier = 0u; tier < 6u; ++tier) {
                        static const u8 kBillyCd[6]  = { 50u, 30u, 30u, 26u, 26u, 22u };
                        static const u8 kBillyDmg[6] = { 15u, 30u, 60u, 100u, 150u, 200u };
                        ngEwram[(v31 + 4u) - 0x02000000u] = (u8)tier;
                        ngEwram[(v31 + 0x20u) - 0x02000000u] = 1u;
                        RomGbaBillyWarpCooldown(ngEwram, v31);
                        assert(ngEwram[(v31 + 0x20u) - 0x02000000u] == kBillyCd[tier]);
                        ngEwram[(v31 + 0x20u) - 0x02000000u] = 0x0Fu;
                        RomGbaBillyAttackFire(ngEwram, v31, NULL, NULL, test_cprep29_spawn_atk_cb, &atk31);
                        assert(atk31.lastDmg == kBillyDmg[tier]);
                    }
                    ngEwram[(v31 + 0x20u) - 0x02000000u] = 1u;
                    RomGbaBillyFinishToState6(ngEwram, v31);
                    assert(ngEwram[(v31 + 9u) - 0x02000000u] == 6u);

                    /* Shrimpy: V1 vs V2+ attack odds (moves=1: V1 never attacks, V2+ attacks on rng&7==0) */
                    ngEwram[(v31 + 8u) - 0x02000000u] = 4u;
                    assert(RomGbaShrimpyTypeRoutine(ngEwram, v31, 0u, NULL, NULL, NULL, NULL) == 0x080BA12Eu);
                    ngEwram[(v31 + 4u) - 0x02000000u] = 0u; /* V1 */
                    ngEwram[(v31 + 0x89u) - 0x02000000u] = 1u;
                    assert(RomGbaShrimpyDecideAction(ngEwram, v31, 0u) == 0u);
                    ngEwram[(v31 + 4u) - 0x02000000u] = 1u; /* V2 */
                    assert(RomGbaShrimpyDecideAction(ngEwram, v31, 0u) == 1u && ngEwram[(v31 + 9u) - 0x02000000u] == 9u);
                    /* Shrimpy SlideStart/Step + per-tier Bubble dmg */
                    ngEwram[(v31 + 0x12u) - 0x02000000u] = 5u;
                    ngEwram[(v31 + 0x13u) - 0x02000000u] = 1u;
                    ngEwram[(v31 + 0x84u) - 0x02000000u] = 5u;
                    ngEwram[(v31 + 0x85u) - 0x02000000u] = 2u;
                    RomGbaShrimpySlideStart(ngEwram, v31, 1u, NULL, NULL, NULL);
                    assert(ngEwram[(v31 + 0x20u) - 0x02000000u] == 23u); /* 24 - 1 after 1st step */
                    RomGbaShrimpyAttackSpawn(ngEwram, v31, NULL, test_cprep29_spawn_atk_cb, NULL, &atk31);
                    assert(atk31.lastDmg == 60u); /* V2 Bubble = 60 */
                    ngEwram[(v31 + 0x20u) - 0x02000000u] = 1u;
                    RomGbaShrimpyAttackRecover(ngEwram, v31);
                    assert(ngEwram[(v31 + 9u) - 0x02000000u] == 6u);

                    /* cprep31b: Billy 080B960A, Spikey (#4), Boomer (#5) & ROM table byte checks */
                    {
                        FILE *rf31b;
                        memset(ngEwram, 0, sizeof(ngEwram));
                        /* Billy 080B960A: <7 moves -> state 8; >=7 -> state 9 */
                        ngEwram[(v31 + 0x89u) - 0x02000000u] = 3u;
                        assert(RomGbaBillySelectMoveOrAttack(ngEwram, v31, 0u, 5u, 2u, NULL, NULL, NULL) == 8u);
                        assert(ngEwram[(v31 + 0x84u) - 0x02000000u] == 5u);
                        ngEwram[(v31 + 0x89u) - 0x02000000u] = 7u;
                        assert(RomGbaBillySelectMoveOrAttack(ngEwram, v31, 0u, 5u, 2u, NULL, NULL, NULL) == 9u);

                        /* Spikey (#4): Type, Update, ResetMoves, ShouldAttack, Warp, AttackFire */
                        ngEwram[(v31 + 8u) - 0x02000000u] = 4u;
                        assert(RomGbaSpikeyTypeRoutine(ngEwram, v31, NULL, NULL) == 0x080BA47Au);
                        ngEwram[(v31 + 9u) - 0x02000000u] = 9u;
                        assert(RomGbaSpikeyUpdateDispatch(ngEwram, v31, NULL, NULL) == 0x080BA74Eu);
                        RomGbaSpikeyResetMoves(ngEwram, v31, 2u);
                        assert(ngEwram[(v31 + 0x88u) - 0x02000000u] == 6u && RomGbaSpikeyShouldAttack(ngEwram, v31) == 0u);
                        ngEwram[(v31 + 0x89u) - 0x02000000u] = 6u;
                        assert(RomGbaSpikeyShouldAttack(ngEwram, v31) == 1u);
                        ngEwram[(v31 + 4u) - 0x02000000u] = 5u; /* Omega tier */
                        ngEwram[(v31 + 0x20u) - 0x02000000u] = 0x3Cu;
                        RomGbaSpikeyAttackFire(ngEwram, v31, NULL, test_cprep29_spawn_atk_cb, NULL, &atk31);
                        assert(atk31.lastDmg == 200u);

                        /* Boomer (#5): Type, Update, SlideStart (fast mode), AttackFire (ROM quirk cd) */
                        assert(RomGbaBoomerTypeRoutine(ngEwram, v31, NULL, NULL) == 0x080BA88Eu);
                        ngEwram[(v31 + 9u) - 0x02000000u] = 8u;
                        assert(RomGbaBoomerUpdateDispatch(ngEwram, v31, NULL, NULL) == 0x080BAB1Cu);
                        ngEwram[(v31 + 4u) - 0x02000000u] = 0u; /* V1 */
                        ngEwram[(v31 + 0x81u) - 0x02000000u] = 4u; /* fast mode */
                        ngEwram[(v31 + 0x13u) - 0x02000000u] = 1u;
                        ngEwram[(v31 + 0x85u) - 0x02000000u] = 2u;
                        RomGbaBoomerSlideStart(ngEwram, v31, 1u, NULL, NULL, NULL);
                        assert(ngEwram[(v31 + 0x20u) - 0x02000000u] == 0x17u); /* 0x18 - 1 */
                        ngEwram[(v31 + 0x20u) - 0x02000000u] = 1u;
                        RomGbaBoomerAttackFire(ngEwram, v31, NULL, test_cprep29_spawn_atk_cb, NULL, &atk31);
                        assert(atk31.lastDmg == 15u && ngEwram[(v31 + 0x20u) - 0x02000000u] == 0x46u);

                        /* ROM-byte verification against ../roms/bn4_rs_us.gba */
                        rf31b = fopen("../roms/bn4_rs_us.gba", "rb");
                        if (rf31b != NULL) {
                            static const u8 kExpSpikeyDmg[6] = { 0x1E, 0x3C, 0x5A, 0x78, 0x96, 0xC8 };
                            static const u8 kExpBoomerDmg[6]   = { 0x0F, 0x1E, 0x3C, 0x64, 0x96, 0xC8 };
                            static const u8 kExpBoomerDur[12]  = { 0x3C,0x30,0x28,0x22,0x1E,0x18, 0x18,0x18,0x11,0x0D,0x0B,0x09 };
                            u8 rbuf[12];
                            assert(fseek(rf31b, 0x0BA7ECL, SEEK_SET) == 0 && fread(rbuf, 1, 6, rf31b) == 6 && memcmp(rbuf, kExpSpikeyDmg, 6) == 0);
                            assert(fseek(rf31b, 0x0BACD0L, SEEK_SET) == 0 && fread(rbuf, 1, 6, rf31b) == 6 && memcmp(rbuf, kExpBoomerDmg, 6) == 0);
                            assert(fseek(rf31b, 0x0BABCCL, SEEK_SET) == 0 && fread(rbuf, 1, 12, rf31b) == 12 && memcmp(rbuf, kExpBoomerDur, 12) == 0);
                            fclose(rf31b);
                        }
                    }

                    {
                        /* cprep31c: shared 0x080B3C1A & 0x080B6568, Melody (#6), VolGear (#7) */
                        struct RomGbaVirusC31cCbs cbs;
                        u32 bSt = 0x02006800u;
                        u32 allies[4];
                        u8 mc = 0u, mr = 0u;
                        FILE *rf31c;

                        memset(&cbs, 0, sizeof(cbs));
                        memset(ngEwram + 0x6000u, 0, 0xA00u);

                        /* Shared 0x080B3C1A (BN4_METTAUR_HELD_OTHER): clears [actor+0x2A] to 0xFFFF */
                        ngEwram[(v31 + 0x2Au) - 0x02000000u] = 0x85u;
                        RomGbaVirusHeldChipThrow(ngEwram, v31, &cbs);
                        assert(ngEwram[(v31 + 0x2Au) - 0x02000000u] == 0xFFu &&
                               ngEwram[(v31 + 0x2Bu) - 0x02000000u] == 0xFFu);

                        /* Shared 0x080B6568 (BN4_BY_NAME_RANGE): finds Melody/VolGear in [bSt+0x48..57] */
                        ngEwram[(bSt + 0x48u) - 0x02000000u] = (u8)(v31 & 0xFFu);
                        ngEwram[(bSt + 0x49u) - 0x02000000u] = (u8)((v31 >> 8) & 0xFFu);
                        ngEwram[(bSt + 0x4Au) - 0x02000000u] = (u8)((v31 >> 16) & 0xFFu);
                        ngEwram[(bSt + 0x4Bu) - 0x02000000u] = (u8)((v31 >> 24) & 0xFFu);
                        ngEwram[(v31 + 0x0Fu) - 0x02000000u] = 0x38u;
                        assert(RomGbaVirusFindByNameRange(ngEwram, bSt, 0x37u, 0x3Cu, allies) == 1u && allies[0] == v31);

                        /* Melody (#6): Type, Update, CalcJumpArc, JumpStart/Step, State6/7/8/9, Flash */
                        ngEwram[(v31 + 8u) - 0x02000000u] = 4u;
                        assert(RomGbaMelodyTypeRoutine(ngEwram, v31, &cbs) == 0x080B8C3Eu);
                        RomGbaMelodyUpdate(ngEwram, v31, &cbs);
                        ngEwram[(v31 + 0x12u) - 0x02000000u] = 5u; ngEwram[(v31 + 0x13u) - 0x02000000u] = 2u;
                        ngEwram[(v31 + 0x84u) - 0x02000000u] = 4u; ngEwram[(v31 + 0x85u) - 0x02000000u] = 1u;
                        RomGbaMelodyCalcJumpArc(ngEwram, v31);
                        assert(ngEwram[(v31 + 0x4Au) - 0x02000000u] == 7u); /* 0x00070000 */
                        ngEwram[(v31 + 0x6Cu) - 0x02000000u] = 1u;
                        assert(RomGbaMelodyJumpStart(ngEwram, v31, &cbs) == 1u);
                        ngEwram[(v31 + 0x3Cu) - 0x02000000u] = 0u;
                        ngEwram[(v31 + 0x4Bu) - 0x02000000u] = 0xFFu; /* negative z-vel -> land */
                        assert(RomGbaMelodyJumpStep(ngEwram, v31, &cbs) == 1u && ngEwram[(v31 + 9u) - 0x02000000u] == 7u);
                        ngEwram[(v31 + 0x20u) - 0x02000000u] = 0u;
                        RomGbaMelodyState7Wait(ngEwram, v31, &cbs);
                        assert(ngEwram[(v31 + 9u) - 0x02000000u] == 6u);
                        RomGbaMelodyState6Decision(ngEwram, v31, bSt, &cbs);
                        assert(ngEwram[(v31 + 9u) - 0x02000000u] == 7u && ngEwram[(v31 + 0x81u) - 0x02000000u] == 4u);
                        ngEwram[(v31 + 0x22u) - 0x02000000u] = 0u;
                        RomGbaMelodyFlashTargetPanel(ngEwram, v31, &cbs);
                        assert(ngEwram[(v31 + 0x22u) - 0x02000000u] == 0x0Au);
                        RomGbaMelodyState8Move(ngEwram, v31, &cbs);
                        RomGbaMelodyState9Attack(ngEwram, v31, &cbs);
                        RomGbaMelodyUpdateAirCollision(ngEwram, v31, &cbs);
                        assert(RomGbaMelodyPickRandomEnemyPanel(ngEwram, v31, &cbs, &mc, &mr) == 0u);

                        /* VolGear (#7): Type, Update, CheckHeldChip, PickMove, State6/7/8/9/10 */
                        ngEwram[(v31 + 8u) - 0x02000000u] = 4u;
                        assert(RomGbaVolGearTypeRoutine(ngEwram, v31, &cbs) == 0x080B6284u);
                        RomGbaVolGearUpdate(ngEwram, v31, &cbs);
                        ngEwram[(v31 + 0x2Au) - 0x02000000u] = 0x85u; ngEwram[(v31 + 0x2Bu) - 0x02000000u] = 0u;
                        assert(RomGbaVolGearCheckHeldChip(ngEwram, v31, 0x12Cu, &cbs) == 1u &&
                               ngEwram[(v31 + 0x2Au) - 0x02000000u] == 0xFFu);
                        RomGbaVolGearPickMoveAway(ngEwram, v31, &cbs, &mc, &mr);
                        RomGbaVolGearPickMoveAny(ngEwram, v31, &cbs, &mc, &mr);
                        assert(RomGbaVolGearPick3VolcanoPanels(ngEwram, v31, &cbs) == 0x11u);
                        ngEwram[(v31 + 0x80u) - 0x02000000u] = 0u;
                        ngEwram[(v31 + 0x89u) - 0x02000000u] = 8u;
                        ngEwram[(v31 + 4u) - 0x02000000u] = 1u; /* odd/EX tier -> state 10 Volcano */
                        RomGbaVolGearState6Decision(ngEwram, v31, bSt, 0u, &cbs);
                        assert(ngEwram[(v31 + 9u) - 0x02000000u] == 0x0Au);
                        ngEwram[(v31 + 0x20u) - 0x02000000u] = 0u;
                        RomGbaVolGearState7Wait(ngEwram, v31);
                        assert(ngEwram[(v31 + 9u) - 0x02000000u] == 6u);
                        ngEwram[(v31 + 0x0Au) - 0x02000000u] = 0u;
                        RomGbaVolGearState8Warp(ngEwram, v31, &cbs);
                        assert(ngEwram[(v31 + 0x0Au) - 0x02000000u] == 4u && ngEwram[(v31 + 0x20u) - 0x02000000u] == 0x0Fu);
                        ngEwram[(v31 + 0x0Au) - 0x02000000u] = 0u;
                        RomGbaVolGearState9MagmaShot(ngEwram, v31, bSt, &cbs);
                        assert(ngEwram[(v31 + 0x0Au) - 0x02000000u] == 4u && ngEwram[(v31 + 0x10u) - 0x02000000u] == 3u);
                        ngEwram[(v31 + 0x0Au) - 0x02000000u] = 0u;
                        RomGbaVolGearState10Volcano(ngEwram, v31, &cbs);
                        assert(ngEwram[(v31 + 0x0Au) - 0x02000000u] == 4u);

                        /* ROM-byte verification of copied tables against ../roms/bn4_rs_us.gba */
                        rf31c = fopen("../roms/bn4_rs_us.gba", "rb");
                        if (rf31c != NULL) {
                            static const u8 kMel2E[6]       = { 0x1E,0x1E,0x1E,0x1E,0x1E,0x1E };
                            static const u8 kMelInitWait[6] = { 0x0A,0x14,0x1E,0x28,0x32,0x3C };
                            static const u8 kMelDecMove[6]  = { 3,2,1,2,1,1 };
                            static const u8 kMelHopCnt[6]   = { 1,2,2,3,3,4 };
                            static const u8 kMelMoveW[6]    = { 0x14,0x10,0x10,0x0C,0x0C,0x08 };
                            static const u8 kMelLandW[6]    = { 8,8,4,4,4,4 };
                            static const u8 kVolPreW[6]     = { 0x0F,0x0F,0x0C,0x0C,8,8 };
                            static const u8 kVolPostW[6]    = { 0x14,0x14,0x10,0x10,0x0C,0x0C };
                            static const u8 kVolDmg[6]      = { 0x14,0x32,0x64,0x96,0xC8,0xFA };
                            u8 rbuf[6];
                            assert(fseek(rf31c, 0x0B8C38L, SEEK_SET) == 0 && fread(rbuf, 1, 6, rf31c) == 6 && memcmp(rbuf, kMel2E, 6) == 0);
                            assert(fseek(rf31c, 0x0B8D10L, SEEK_SET) == 0 && fread(rbuf, 1, 6, rf31c) == 6 && memcmp(rbuf, kMelInitWait, 6) == 0);
                            assert(fseek(rf31c, 0x0B8EACL, SEEK_SET) == 0 && fread(rbuf, 1, 6, rf31c) == 6 && memcmp(rbuf, kMelDecMove, 6) == 0);
                            assert(fseek(rf31c, 0x0B8EB8L, SEEK_SET) == 0 && fread(rbuf, 1, 6, rf31c) == 6 && memcmp(rbuf, kMelHopCnt, 6) == 0);
                            assert(fseek(rf31c, 0x0B8F5CL, SEEK_SET) == 0 && fread(rbuf, 1, 6, rf31c) == 6 && memcmp(rbuf, kMelMoveW, 6) == 0);
                            assert(fseek(rf31c, 0x0B915CL, SEEK_SET) == 0 && fread(rbuf, 1, 6, rf31c) == 6 && memcmp(rbuf, kMelLandW, 6) == 0);
                            assert(fseek(rf31c, 0x0B65E4L, SEEK_SET) == 0 && fread(rbuf, 1, 6, rf31c) == 6 && memcmp(rbuf, kVolPreW, 6) == 0);
                            assert(fseek(rf31c, 0x0B66C8L, SEEK_SET) == 0 && fread(rbuf, 1, 6, rf31c) == 6 && memcmp(rbuf, kVolPostW, 6) == 0);
                            assert(fseek(rf31c, 0x0B68A4L, SEEK_SET) == 0 && fread(rbuf, 1, 6, rf31c) == 6 && memcmp(rbuf, kVolDmg, 6) == 0);
                            fclose(rf31c);
                        }
                    } /* cprep31c */

                }
                /* cprep32: Soul Navi bosses group 1 (GutsMan, FireMan, AquaMan) */
                {
                    u32 b32 = 0x02006000u;
                    u32 ai32 = 0x02006200u;
                    u8 lastAct = 0u;
                    u32 tier;

                    memset(ngEwram, 0, sizeof(ngEwram));
                    ngEwram[(b32 + 0x58u) - 0x02000000u] = (u8)(ai32 & 0xFFu);
                    ngEwram[(b32 + 0x59u) - 0x02000000u] = (u8)((ai32 >> 8) & 0xFFu);
                    ngEwram[(b32 + 0x5Au) - 0x02000000u] = (u8)((ai32 >> 16) & 0xFFu);
                    ngEwram[(b32 + 0x5Bu) - 0x02000000u] = (u8)((ai32 >> 24) & 0xFFu);

                    /* GutsMan: type/update/decision + per-tier MoveDelay, Shockwave, Hammer, Punch, Rocket */
                    ngEwram[(b32 + 8u) - 0x02000000u] = 4u;
                    assert(RomGbaGutsManTypeRoutine(ngEwram, b32, NULL, NULL) == 0x080B7442u);
                    ngEwram[(b32 + 9u) - 0x02000000u] = 6u;
                    assert(RomGbaGutsManUpdateDispatch(ngEwram, b32, NULL, NULL) == 0x080B7484u);
                    for (tier = 0u; tier < 4u; ++tier) {
                        static const u8 kGutsDelay[4]  = { 50u, 42u, 36u, 30u };
                        static const u16 kGutsHam[4]   = { 30u, 120u, 240u, 300u };
                        static const u8 kGutsRocket[4] = { 5u, 15u, 30u, 50u };
                        ngEwram[(b32 + 4u) - 0x02000000u] = (u8)tier;
                        assert(RomGbaGutsManMoveDelay(ngEwram, NULL, 0u, 0u, b32) == kGutsDelay[tier]);
                        RomGbaGutsManHammerSetup(ngEwram, NULL, 0u, 0u, 0u, b32, test_cprep32_set_act_cb, &lastAct);
                        assert(lastAct == 4u &&
                               (u16)((u16)ngEwram[(ai32 + 0x78u) - 0x02000000u] |
                                     ((u16)ngEwram[(ai32 + 0x79u) - 0x02000000u] << 8)) == kGutsHam[tier]);
                        ngEwram[(ai32 + 0x70u + 0x1Au) - 0x02000000u] = 1u;
                        assert(RomGbaGutsManRocketFire(ngEwram, NULL, 0u, 0u, b32, test_cprep32_set_act_cb, &lastAct) == 1u);
                        assert(lastAct == 0x0Au && ngEwram[(ai32 + 0x78u) - 0x02000000u] == kGutsRocket[tier]);
                    }
                    assert(RomGbaGutsManPostMoveShockwave(ngEwram, NULL, 0u, 0u, b32, 1u, test_cprep32_set_act_cb, &lastAct) == 1u);
                    assert(lastAct == 8u);

                    /* FireMan: V1 (tier 0) vs Alpha+ (tier 1) phase-2 super unlock & companion guard */
                    assert(RomGbaFireManTypeRoutine(ngEwram, b32, NULL, NULL) == 0x080B7E3Eu);
                    assert(RomGbaFireManMoveDelay(ngEwram, NULL, 0u, 0u, b32) == 20u); /* tier 3 */
                    ngEwram[(b32 + 0x24u) - 0x02000000u] = 100u; /* curHP=100 */
                    ngEwram[(b32 + 0x26u) - 0x02000000u] = 0xE8u;
                    ngEwram[(b32 + 0x27u) - 0x02000000u] = 0x03u; /* maxHP=1000 -> <=50% */
                    ngEwram[(ai32 + 0x64u + 9u) - 0x02000000u] = 2u;
                    assert(RomGbaFireManDecideAttack(ngEwram, b32, 0u) == 0x0Cu);
                    assert(RomGbaFireManDismissCompanionGuard(ngEwram, b32, 0x0Bu, NULL, NULL) == 1u);

                    /* AquaMan: type/update/delay + WaterBomb & PipeSetup */
                    assert(RomGbaAquaManTypeRoutine(ngEwram, b32, NULL, NULL) == 0x080B8292u);
                    assert(RomGbaAquaManMoveDelay(ngEwram, NULL, 0u, 0u, b32) == 30u); /* tier 3 */
                    RomGbaAquaManWaterBombSetup(ngEwram, NULL, 0u, 0u, 0u, b32, 0u, test_cprep32_set_act_cb, &lastAct);
                    assert(lastAct == 9u && ngEwram[(ai32 + 0x78u) - 0x02000000u] == 200u);
                    RomGbaAquaManPipeSetup(ngEwram, NULL, 0u, 0u, 0u, b32, 15u, test_cprep32_set_act_cb, &lastAct);
                    assert(lastAct == 0x0Au && ngEwram[(ai32 + 0x73u) - 0x02000000u] == 1u);
                }

                /* cprep32b: Soul Navi boss attack executors, spawners & ROM table verification */
                {
                    u32 b32b = 0x02006000u;
                    u32 ai32b = 0x02006200u;
                    u32 r7b = ai32b + 0x70u;
                    u32 tk32b = 0x02006400u;
                    u32 bs32b = 0x02006500u;
                    u32 objSlot = 0x02006900u;
                    struct TestCprep32bCtx tc;
                    struct RomGbaNaviAtkCbs cbs;
                    u8 pc = 0u, pr = 0u;
                    FILE *rf;

                    memset(ngEwram, 0, sizeof(ngEwram));
                    memset(&tc, 0, sizeof(tc));
                    memset(&cbs, 0, sizeof(cbs));
                    cbs.ctx = &tc;
                    cbs.can_move = test_cprep32b_can_move;
                    cbs.pick_move_panel = test_cprep32b_pick_panel;
                    cbs.set_status_bits = test_cprep32b_set_st;
                    cbs.clear_status_bits = test_cprep32b_clr_st;
                    cbs.attack_end = test_cprep32b_end;
                    cbs.chip_attack_end = test_cprep32b_chip_end;
                    cbs.play_sfx = test_cprep32b_sfx;
                    cbs.panel_check = test_cprep32b_pcheck;
                    cbs.pick_row_panel = test_cprep32b_pick_row;
                    cbs.find_player = test_cprep32b_find_player;
                    cbs.spawn_custom = test_cprep32b_spawn_custom;

                    ngEwram[(b32b + 0x12u) - 0x02000000u] = 5u;
                    ngEwram[(b32b + 0x13u) - 0x02000000u] = 2u;
                    ngEwram[(b32b + 0x16u) - 0x02000000u] = 1u;
                    ngEwram[(b32b + 0x58u) - 0x02000000u] = (u8)(ai32b & 0xFFu);
                    ngEwram[(b32b + 0x59u) - 0x02000000u] = (u8)((ai32b >> 8) & 0xFFu);
                    ngEwram[(b32b + 0x5Au) - 0x02000000u] = (u8)((ai32b >> 16) & 0xFFu);
                    ngEwram[(b32b + 0x5Bu) - 0x02000000u] = (u8)((ai32b >> 24) & 0xFFu);

                    /* 1) Shared NaviMoveChipEnd (0x080EDD2E): sub 0->4->8 sets 1<<0x13 and calls chip_attack_end */
                    ngEwram[(r7b + 0x18u) - 0x02000000u] = 1u;
                    RomGbaNaviMoveChipEnd(ngEwram, b32b, &cbs); /* sub 0 init */
                    assert(ngEwram[(b32b + 0x14u) - 0x02000000u] == 5u && ngEwram[(r7b + 1u) - 0x02000000u] == 4u);
                    RomGbaNaviMoveChipEnd(ngEwram, b32b, &cbs); /* 3->2 */
                    RomGbaNaviMoveChipEnd(ngEwram, b32b, &cbs); /* 2->1 */
                    RomGbaNaviMoveChipEnd(ngEwram, b32b, &cbs); /* 1->0 -> sub 4 */
                    assert(ngEwram[r7b - 0x02000000u] == 4u);
                    RomGbaNaviMoveChipEnd(ngEwram, b32b, &cbs); /* sub 4 init */
                    RomGbaNaviMoveChipEnd(ngEwram, b32b, &cbs);
                    RomGbaNaviMoveChipEnd(ngEwram, b32b, &cbs);
                    RomGbaNaviMoveChipEnd(ngEwram, b32b, &cbs); /* -> sub 8, sets 1<<0x13 */
                    assert(ngEwram[r7b - 0x02000000u] == 8u && (tc.statusMask & (1u << 0x13)) != 0u);
                    RomGbaNaviMoveChipEnd(ngEwram, b32b, &cbs); /* sub 8 init (delay=1) */
                    RomGbaNaviMoveChipEnd(ngEwram, b32b, &cbs); /* -> chip_attack_end */
                    assert(tc.chipEndCount == 1u);

                    /* 2) GutsMan ExecMove/Hammer/Punch/MachineGun */
                    ngEwram[r7b - 0x02000000u] = 0u; ngEwram[(r7b + 1u) - 0x02000000u] = 0u;
                    RomGbaGutsManExecMove(ngEwram, b32b, &cbs);
                    assert(ngEwram[(r7b + 0x1Au) - 0x02000000u] == 1u);
                    ngEwram[r7b - 0x02000000u] = 0u; ngEwram[(r7b + 1u) - 0x02000000u] = 4u;
                    ngEwram[(r7b + 0x10u) - 0x02000000u] = 0x14u;
                    RomGbaGutsManExecHammer(ngEwram, b32b, &cbs);
                    assert(tc.spawnCount == 2u && tc.lastSpawner == 0x080CD7E2u);
                    ngEwram[r7b - 0x02000000u] = 4u; ngEwram[(r7b + 1u) - 0x02000000u] = 4u;
                    ngEwram[(r7b + 0x0Cu) - 0x02000000u] = 0xFFu;
                    ngEwram[(r7b + 0x10u) - 0x02000000u] = 0x0Cu;
                    RomGbaGutsManExecPunch(ngEwram, b32b, &cbs);
                    assert(tc.sfxCount == 1u);
                    ngEwram[r7b - 0x02000000u] = 4u; ngEwram[(r7b + 1u) - 0x02000000u] = 4u;
                    ngEwram[(r7b + 0x10u) - 0x02000000u] = 7u;
                    RomGbaGutsManExecMachineGun(ngEwram, b32b, &cbs);
                    assert(tc.lastSpawner == 0x080CE80Eu);

                    /* 3) FireMan ExecFireArm/FlameTower/FireStorm/SuperFlame + PickPanelMask */
                    ngEwram[r7b - 0x02000000u] = 0u; ngEwram[(r7b + 1u) - 0x02000000u] = 0u;
                    RomGbaFireManExecFireArm(ngEwram, b32b, &cbs);
                    assert(ngEwram[r7b - 0x02000000u] == 4u && ngEwram[(r7b + 0x12u) - 0x02000000u] == 2u);
                    ngEwram[r7b - 0x02000000u] = 4u; ngEwram[(r7b + 1u) - 0x02000000u] = 0u;
                    RomGbaFireManExecFlameTower(ngEwram, b32b, &cbs);
                    assert(tc.lastSpawner == 0x080CE49Cu && ngEwram[(b32b + 0x4Cu) - 0x02000000u] == 1u);
                    ngEwram[(tk32b + 0x18u) - 0x02000000u] = (u8)(bs32b & 0xFFu);
                    ngEwram[(tk32b + 0x19u) - 0x02000000u] = (u8)((bs32b >> 8) & 0xFFu);
                    ngEwram[(tk32b + 0x1Au) - 0x02000000u] = (u8)((bs32b >> 16) & 0xFFu);
                    ngEwram[(tk32b + 0x1Bu) - 0x02000000u] = (u8)((bs32b >> 24) & 0xFFu);
                    ngEwram[r7b - 0x02000000u] = 4u; ngEwram[(r7b + 1u) - 0x02000000u] = 0u;
                    RomGbaFireManExecFireStorm(ngEwram, b32b, tk32b, &cbs);
                    assert(tc.lastSpawner == 0x080D02DAu);
                    ngEwram[r7b - 0x02000000u] = 4u; ngEwram[(r7b + 1u) - 0x02000000u] = 4u;
                    ngEwram[(r7b + 0x10u) - 0x02000000u] = 0x14u;
                    RomGbaFireManExecSuperFlame(ngEwram, b32b, &cbs);
                    assert(tc.lastSpawner == 0x080D10B0u);
                    RomGbaFireManPickPanelMask(ngEwram, b32b, 2u, 2u, &cbs, &pc, &pr);
                    assert(pc >= 1u && pc <= 6u && pr >= 1u && pr <= 3u && !(pc == 2u && pr == 2u));

                    /* 4) AquaMan ExecMove/AquaShot/WaterBomb/Pipe + CountPipes */
                    ngEwram[r7b - 0x02000000u] = 0u; ngEwram[(r7b + 1u) - 0x02000000u] = 0u;
                    RomGbaAquaManExecMove(ngEwram, b32b, &cbs);
                    assert(ngEwram[(r7b + 0x1Au) - 0x02000000u] == 1u);
                    ngEwram[r7b - 0x02000000u] = 4u; ngEwram[(r7b + 1u) - 0x02000000u] = 0u;
                    RomGbaAquaManExecAquaShot(ngEwram, b32b, &cbs);
                    assert(tc.lastSpawner == 0x080E18EEu);
                    ngEwram[r7b - 0x02000000u] = 0u; ngEwram[(r7b + 1u) - 0x02000000u] = 4u;
                    ngEwram[(r7b + 0x10u) - 0x02000000u] = 0x0Cu;
                    RomGbaAquaManExecWaterBomb(ngEwram, b32b, &cbs);
                    assert(tc.lastSpawner == 0x080D1658u);
                    assert(RomGbaAquaManCountPipes(ngEwram, 0x02006600u) == 0u);
                    ngEwram[(r7b + 0x1Cu) - 0x02000000u] = 0x00u;
                    ngEwram[(r7b + 0x1Du) - 0x02000000u] = 0x66u;
                    ngEwram[(r7b + 0x1Eu) - 0x02000000u] = 0x00u;
                    ngEwram[(r7b + 0x1Fu) - 0x02000000u] = 0x02u;
                    ngEwram[r7b - 0x02000000u] = 0u; ngEwram[(r7b + 1u) - 0x02000000u] = 4u;
                    ngEwram[(r7b + 0x10u) - 0x02000000u] = 0x0Cu;
                    RomGbaAquaManExecPipe(ngEwram, b32b, &cbs);
                    assert(tc.lastSpawner == 0x080D1BF4u);

                    /* 5) All 11 spawners + FireCompanionTell */
                    assert(RomGbaSpawnShockwave(ngEwram, b32b, 3u, 2u, 0u, 0u, 0u, 50u, 0x04030201u, test_cprep32b_spawn_obj, &objSlot) == objSlot);
                    assert(ngEwram[(objSlot + 0x60u) - 0x02000000u] == 1u && ngEwram[(objSlot + 0x6Cu) - 0x02000000u] == 4u);
                    assert(RomGbaSpawnGutsHammer(ngEwram, b32b, 3u, 2u, 0u, 0u, 0u, 120u, test_cprep32b_spawn_obj, &objSlot) == objSlot);
                    assert(RomGbaSpawnGutsPunch(ngEwram, b32b, 3u, 2u, 0u, 0u, 0u, 120u, test_cprep32b_spawn_obj, &objSlot) == objSlot);
                    assert(RomGbaSpawnGutsMachineGun(ngEwram, b32b, 0u, 0u, 0u, 5u, 30u, test_cprep32b_spawn_obj, &objSlot) == objSlot);
                    assert(RomGbaFireCompanionSpawn(ngEwram, b32b, 0u, 0u, 0u, 0u, test_cprep32b_spawn_obj, &objSlot) == objSlot);
                    RomGbaFireCompanionTell(ngEwram, objSlot);
                    assert(ngEwram[(objSlot + 0x11u) - 0x02000000u] == 0xFFu);
                    assert(RomGbaSpawnFireArm(ngEwram, b32b, 0u, 0u, 0u, 0u, 80u, test_cprep32b_spawn_obj, &objSlot) == objSlot);
                    assert(RomGbaSpawnFireFlame(ngEwram, b32b, 3u, 2u, 1u, 0u, 0u, 80u, 0u, test_cprep32b_spawn_obj, &objSlot) == objSlot);
                    assert(RomGbaSpawnFireStorm(ngEwram, b32b, 3u, 2u, 0u, 0u, 80u, 0x02006300u, test_cprep32b_spawn_obj, &objSlot) == objSlot);
                    assert(RomGbaSpawnSuperFlame(ngEwram, b32b, 3u, 2u, 1u, 0u, 0u, 200u, test_cprep32b_spawn_obj, &objSlot) == objSlot);
                    assert(RomGbaSpawnAquaShot(ngEwram, b32b, 0u, 0u, 0u, 80u, test_cprep32b_spawn_obj, &objSlot) == objSlot);
                    assert(RomGbaSpawnWaterBomb(ngEwram, b32b, 0u, 0u, 0u, 0u, 80u, test_cprep32b_spawn_obj, &objSlot) == objSlot);
                    assert(RomGbaSpawnAquaPipe(ngEwram, b32b, 4u, 2u, 2u, 0u, 0u, 80u, 0x02006600u, test_cprep32b_spawn_obj, &objSlot) == objSlot);
                    assert(RomGbaAquaManCountPipes(ngEwram, 0x02006600u) == 1u);

                    /* 6) ROM-byte verification of copied tables against ../roms/bn4_rs_us.gba */
                    rf = fopen("../roms/bn4_rs_us.gba", "rb");
                    if (rf != NULL) {
                        static const u8 kExpF1C24[32] = {
                            0x30,0,0,0, 0,0,0,0, 0x10,0,0,0, 0x20,0,0,0,
                            0x20,0,0,0, 0,0,0,0, 0,0,0,0,    0x20,0,0,0
                        };
                        static const u8 kExpF4950[16] = {
                            0,0,0,0, 0x20,0,0,0, 0x20,0,0,0, 0,0,0,0
                        };
                        static const u8 kExpGutsDelay[4] = { 50, 42, 36, 30 };
                        static const u8 kExpFireDelay[4] = { 30, 25, 20, 20 };
                        static const u8 kExpAquaDelay[4] = { 60, 50, 40, 30 };
                        u8 rbuf[32];
                        assert(fseek(rf, 0x0F1C24L, SEEK_SET) == 0 && fread(rbuf, 1, 32, rf) == 32 && memcmp(rbuf, kExpF1C24, 32) == 0);
                        assert(fseek(rf, 0x0F4950L, SEEK_SET) == 0 && fread(rbuf, 1, 16, rf) == 16 && memcmp(rbuf, kExpF4950, 16) == 0);
                        assert(fseek(rf, 0x0B73ACL, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf) == 4 && memcmp(rbuf, kExpGutsDelay, 4) == 0);
                        assert(fseek(rf, 0x0B81ACL, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf) == 4 && memcmp(rbuf, kExpFireDelay, 4) == 0);
                        assert(fseek(rf, 0x0B84ECL, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf) == 4 && memcmp(rbuf, kExpAquaDelay, 4) == 0);
                        fclose(rf);
                    }
                }
                /* cprep37: scripted cameras, follow/project dispatch, TileAnim & ScreenFade */
                {
                    u32 sl37 = 0x02005000u, cam37 = 0x02005200u, tgt37 = 0x02005300u;
                    u32 desc37 = 0x02005400u;
                    u8 camScr37[16];
                    u8 unhand37 = 0xFFu;

                    memset(ngEwram, 0, sizeof(ngEwram));
                    memset(camScr37, 0, sizeof(camScr37));
                    ngEwram[(sl37 + 0x0Cu) - 0x02000000u] = (u8)(cam37 & 0xFFu);
                    ngEwram[(sl37 + 0x0Du) - 0x02000000u] = (u8)((cam37 >> 8) & 0xFFu);
                    ngEwram[(sl37 + 0x0Eu) - 0x02000000u] = (u8)((cam37 >> 16) & 0xFFu);
                    ngEwram[(sl37 + 0x0Fu) - 0x02000000u] = (u8)((cam37 >> 24) & 0xFFu);

                    /* 0x08025FD4: RomGbaCameraSetPos */
                    RomGbaCameraSetPos(ngEwram, sl37, 0x00100000, 0x00200000, 0x00040000);
                    assert(ngEwram[(cam37 + 0x2Eu) - 0x02000000u] == 0x10u &&
                           ngEwram[(cam37 + 0x32u) - 0x02000000u] == 0x20u);

                    /* 0x08025E40 follow dispatch (mode 0 noop vs mode 1 follow target) */
                    ngEwram[(tgt37 + 2u) - 0x02000000u] = 0x55u;
                    RomGbaCameraSetFollow(ngEwram, sl37, 1u, tgt37);
                    assert(RomGbaCameraFollowDispatch(ngEwram, sl37) == 1u);
                    assert(ngEwram[(cam37 + 0x2Eu) - 0x02000000u] == 0x55u);
                    ngEwram[(cam37 + 2u) - 0x02000000u] = 0x0Cu; /* Ortho+Clamp */
                    assert(RomGbaCameraProjectAndClampDispatch(ngEwram, sl37) == 1u);

                    /* 0x08002028..0x080020B0: TileAnim Start/IsActive/Stop/ClearAll */
                    RomGbaTileAnimClearAll(ngEwram);
                    ngEwram[(desc37 + 9u) - 0x02000000u] = 3u; /* slot 3 */
                    ngEwram[(desc37 + 0x10u) - 0x02000000u] = 7u; /* delay = 7 */
                    RomGbaTileAnimStart(ngEwram, NULL, 0u, desc37, NULL, NULL);
                    assert(RomGbaTileAnimIsActive(ngEwram, 3u) == 1u);
                    RomGbaTileAnimStop(ngEwram, 3u);
                    assert(RomGbaTileAnimIsActive(ngEwram, 3u) == 0u);

                    /* 0x08005B7C + cam sub-VM op 0x2C (wait fade) with NULL ext */
                    ngEwram[0x0200A7A3u - 0x02000000u] = 1u; /* busy */
                    assert(RomGbaScreenFadeIsBusyCh0(ngEwram) == 1u);
                    camScr37[0] = 0x2Cu;
                    ngEwram[0x0200A4E0u - 0x02000000u] = 0u;
                    ngEwram[0x0200A4E3u - 0x02000000u] = 0x08u; /* pc = 0x08000000 */
                    (void)RomGbaCutsceneCamSubVmStep(ngEwram, camScr37, sizeof(camScr37), sl37, 0u, NULL, &unhand37);
                    assert(unhand37 == 0xFFu && ngEwram[0x0200A4E0u - 0x02000000u] == 0u); /* stalled */
                    ngEwram[0x0200A7A3u - 0x02000000u] = 0u; /* finished */
                    (void)RomGbaCutsceneCamSubVmStep(ngEwram, camScr37, sizeof(camScr37), sl37, 0u, NULL, &unhand37);
                    assert(ngEwram[0x0200A4E0u - 0x02000000u] == 1u); /* advanced */

                    /* cprep37b: cam sub-VM opcodes 0x28, 0x38, 0x3C direct EWRAM fallbacks & 0x18 callback-only */
                    {
                        u32 gs37b = 0x02005300u;
                        u8 unhand37b = 0xFFu;
                        ngEwram[(sl37 + 0x40u) - 0x02000000u] = (u8)(gs37b & 0xFFu);
                        ngEwram[(sl37 + 0x41u) - 0x02000000u] = (u8)((gs37b >> 8) & 0xFFu);
                        ngEwram[(sl37 + 0x42u) - 0x02000000u] = (u8)((gs37b >> 16) & 0xFFu);
                        ngEwram[(sl37 + 0x43u) - 0x02000000u] = (u8)((gs37b >> 24) & 0xFFu);
                        ngEwram[(gs37b + 0x19u) - 0x02000000u] = 0xFFu;

                        /* 0x28 ScreenFade_Start (mode=4, speed=0xFF -> 0x100) */
                        camScr37[0] = 0x28u; camScr37[1] = 4u; camScr37[2] = 0xFFu;
                        /* 0x38 SoundQueue_MPlayFadeOut (player=0, speed=8) */
                        camScr37[3] = 0x38u; camScr37[4] = 0u; camScr37[5] = 8u;
                        /* 0x3C BN4_PLAY_MUSIC (song=0x12) */
                        camScr37[6] = 0x3Cu; camScr37[7] = 0x12u; camScr37[8] = 0u;
                        /* 0x18 OpenCustomDialogue -> stays unhandled when ext==NULL */
                        camScr37[9] = 0x18u;
                        ngEwram[0x0200A4E0u - 0x02000000u] = 0u;
                        ngEwram[0x0200A4E3u - 0x02000000u] = 0x08u;

                        (void)RomGbaCutsceneCamSubVmStep(ngEwram, camScr37, sizeof(camScr37), sl37, 0u, NULL, &unhand37b);
                        assert(unhand37b == 0xFFu && ngEwram[0x0200A7A0u - 0x02000000u] == 1u &&
                               ngEwram[0x0200A7A5u - 0x02000000u] == 1u); /* speed 0x100 */
                        (void)RomGbaCutsceneCamSubVmStep(ngEwram, camScr37, sizeof(camScr37), sl37, 0u, NULL, &unhand37b);
                        assert(unhand37b == 0xFFu && ngEwram[0x0200A800u - 0x02000000u] == 1u);
                        (void)RomGbaCutsceneCamSubVmStep(ngEwram, camScr37, sizeof(camScr37), sl37, 0u, NULL, &unhand37b);
                        assert(unhand37b == 0xFFu && ngEwram[0x0200A800u - 0x02000000u] == 2u &&
                               ngEwram[(gs37b + 0x19u) - 0x02000000u] == 0x12u);
                        (void)RomGbaCutsceneCamSubVmStep(ngEwram, camScr37, sizeof(camScr37), sl37, 0u, NULL, &unhand37b);
                        assert(unhand37b == 0x18u);
                    }
                }
                /* cprep39: Nintendo AGB MultiSio driver tests */
                {
                    struct TestCprep39Io mio;
                    struct RomGbaSioIoCbs cbs;
                    u32 cmd39 = 0x02005000u;
                    u32 stWord;

                    memset(ngEwram, 0, sizeof(ngEwram));
                    memset(&mio, 0, sizeof(mio));
                    mio.ime = 1u;
                    cbs.read16 = test_cprep39_r16;
                    cbs.write16 = test_cprep39_w16;
                    cbs.write32 = NULL;
                    cbs.ctx = &mio;

                    /* Init configures 16-bit Multi-Play 115200 bps (0x6003) & Serial IRQ (IE|=0x80) */
                    RomGbaMultiSioInit(ngEwram, &cbs);
                    assert(mio.rcnt == 0u && mio.siocnt == 0x6003u && (mio.ie & 0x0080u) == 0x0080u);

                    /* CheckParent: SIOCNT bits 2..3 == 8 & id == 0 -> parent (8) */
                    mio.siocnt = 0x600Bu; /* bits 2..3 = 8 */
                    RomGbaMultiSioCheckParent(ngEwram, &cbs);
                    assert(ngEwram[0x02010D00u - 0x02000000u] == 8u);

                    /* TimerInit arms TM3CNT_L=0xFF7C, TM3CNT_H=0x41, IE|=0x40 */
                    RomGbaMultiSioTimerInit(ngEwram, &cbs);
                    assert(mio.tm3l == 0xFF7Cu && mio.tm3h == 0x0041u && (mio.ie & 0x0040u) == 0x0040u);

                    /* TimerIntr stops timer & triggers SIOCNT bit 7 */
                    mio.tm3h = 0x00C1u;
                    RomGbaMultiSioTimerIntr(ngEwram, &cbs);
                    assert((mio.tm3h & 0x0080u) == 0u && (mio.siocnt & 0x0080u) == 0x0080u);

                    /* ClearSendBuf & ClearRecvBuf fill with 0xEFFF */
                    RomGbaMultiSioClearSendBuf(ngEwram);
                    RomGbaMultiSioClearRecvBuf(ngEwram);
                    assert(ngEwram[0x02010D30u - 0x02000000u] == 0xFFu &&
                           ngEwram[0x02010D31u - 0x02000000u] == 0xEFu);
                    assert(ngEwram[0x02010F14u - 0x02000000u] == 0xFFu &&
                           ngEwram[0x02010F15u - 0x02000000u] == 0xEFu);

                    /* MultiSioMain state 0 -> 1 -> 2, plus error threshold (>5) */
                    RomGbaMultiSioReset(ngEwram, &cbs);
                    stWord = RomGbaMultiSioMain(ngEwram, cmd39, 0u, 0u, &cbs, NULL, NULL, NULL);
                    assert(RomGbaMultiSioGetState(ngEwram) == 1u && (stWord & 0x40u) == 0u);
                    ngEwram[cmd39 - 0x02000000u] = 1u;
                    (void)RomGbaMultiSioMain(ngEwram, cmd39, 0u, 0u, &cbs, NULL, NULL, NULL);
                    assert(RomGbaMultiSioGetState(ngEwram) == 2u);
                    ngEwram[0x02010CF0u - 0x02000000u] = 5u;
                    assert(RomGbaMultiSioHasLinkError(ngEwram) == 0u);
                    ngEwram[0x02010CF0u - 0x02000000u] = 6u;
                    assert(RomGbaMultiSioHasLinkError(ngEwram) == 1u);
                    RomGbaMultiSioSetRetryCounter(ngEwram, 9u);
                    assert(ngEwram[0x02010CFCu - 0x02000000u] == 9u);
                    assert(RomGbaMultiSioGetSendErrCount(ngEwram) == 6u);
                    assert(RomGbaMultiSioGetRecvErrCount(ngEwram) == 0u);
                }

                /* cprep40: 7 deferred MultiSio routines + 18 game comm layer routines */
                {
                    struct TestCprep39Io mio40;
                    struct RomGbaSioIoCbs cbs40;
                    u32 send40 = 0x0200F760u;
                    u32 recv40 = 0x02009F10u;
                    u32 comm40 = 0x0200A3D0u;
                    u32 peerErr = 0u;
                    u32 f;

                    memset(ngEwram, 0, sizeof(ngEwram));
                    memset(&mio40, 0, sizeof(mio40));
                    mio40.ime = 1u;
                    cbs40.read16 = test_cprep39_r16;
                    cbs40.write16 = test_cprep39_w16;
                    cbs40.write32 = NULL;
                    cbs40.ctx = &mio40;

                    /* Part A1/A2: MultiSioSendCopy pushes 8 words & zeroes sendBuf; RecvCopy pops */
                    RomGbaMultiSioInit(ngEwram, &cbs40);
                    ngEwram[send40 - 0x02000000u] = 0x60u;
                    ngEwram[send40 + 1u - 0x02000000u] = 0x00u;
                    RomGbaMultiSioSendCopy(ngEwram, send40, &cbs40);
                    assert(ngEwram[send40 - 0x02000000u] == 0u && ngEwram[0x02010D30u - 0x02000000u] == 0x60u);
                    assert(ngEwram[0x02010CF0u - 0x02000000u] == 1u);
                    ngEwram[0x02010D03u - 0x02000000u] = 2u; /* 2 players */
                    RomGbaMultiSioRecvCopy(ngEwram, recv40, &cbs40);
                    assert(ngEwram[0x02010D0Cu - 0x02000000u] == 1u); /* empty recv ring */

                    /* Part A3: VBlankSyncKick child 7-frame timeout */
                    ngEwram[0x02010D00u - 0x02000000u] = 0u; /* child */
                    ngEwram[0x02010D01u - 0x02000000u] = 4u; /* active */
                    for (f = 0u; f < 7u; ++f) RomGbaMultiSioVBlankSyncKick(ngEwram, &cbs40);
                    assert(ngEwram[0x02010D15u - 0x02000000u] == 2u);

                    /* Part A4/A5/A6/A7: SioIntr in state 2 (handshake) & state 4 (packet recv/send) */
                    RomGbaMultiSioInit(ngEwram, &cbs40);
                    ngEwram[0x02010D00u - 0x02000000u] = 8u; /* parent */
                    ngEwram[0x02010D01u - 0x02000000u] = 2u; /* sync */
                    ngEwram[0x02010D10u - 0x02000000u] = 1u; /* send 0x8FFF */
                    RomGbaMultiSioSioIntr(ngEwram, &cbs40, NULL, NULL);
                    assert(mio40.mlt_send == 0x8FFFu);
                    ngEwram[0x02010D01u - 0x02000000u] = 4u; /* active */
                    ngEwram[0x02010D03u - 0x02000000u] = 2u;
                    ngEwram[0x02010D2Au - 0x02000000u] = 1u;
                    ngEwram[0x02010D2Bu - 0x02000000u] = 1u;
                    ngEwram[0x02010D28u - 0x02000000u] = 1u;
                    RomGbaMultiSioSioIntr(ngEwram, &cbs40, NULL, NULL);
                    assert(ngEwram[0x02010D29u - 0x02000000u] == 1u);

                    /* Part B: Game comm layer (VBlankKick, PackSend, DecodeErrors, PeerWord, Debounce, WaitReady62) */
                    RomGbaCommClearBuffers(ngEwram);
                    RomGbaCommEnableVBlankKick(ngEwram);
                    assert(ngEwram[0x0200A714u - 0x02000000u] == 1u);
                    RomGbaCommVBlankKick(ngEwram, &cbs40);
                    RomGbaCommDisableVBlankKick(ngEwram);
                    assert(ngEwram[0x0200A714u - 0x02000000u] == 0u);

                    assert(RomGbaCommDecodeStatusErrors(0x00000100u) == 0x80u);
                    assert(RomGbaCommDecodeStatusErrors(0x00400000u) == 0x40u);

                    /* PackSend mode 0 (0x0060) & mode 8 (0x0062) */
                    ngEwram[comm40 - 0x02000000u] = 0u;
                    RomGbaCommPackSend(ngEwram);
                    assert(ngEwram[send40 - 0x02000000u] == 0x60u);
                    ngEwram[comm40 - 0x02000000u] = 8u;
                    RomGbaCommPackSend(ngEwram);
                    assert(ngEwram[send40 - 0x02000000u] == 0x62u);

                    /* MirrorRecvWord + ReadPeerWord + 8-frame Debounce */
                    ngEwram[(comm40 + 0x48u) - 0x02000000u] = 0u; /* myId = 0 -> peer off 2 (P1) */
                    assert(RomGbaCommGetMyId(ngEwram) == 0u && RomGbaCommIsChild(ngEwram) == 0u);
                    RomGbaCommMirrorRecvWord(ngEwram, 0x1234u, 1u, 4u);
                    assert(RomGbaCommReadPeerWord(ngEwram, 4u, &peerErr) == 0x1234u && peerErr == 0u);
                    for (f = 0u; f < 9u; ++f) RomGbaCommDebouncePeerWord(ngEwram, comm40, 0x1234u);
                    assert(ngEwram[(comm40 + 0x10u) - 0x02000000u] == 0x34u &&
                           ngEwram[(comm40 + 0x11u) - 0x02000000u] == 0x12u);

                    /* WaitReady62 & StepActive */
                    ngEwram[0x02010D2Au - 0x02000000u] = 1u;
                    ngEwram[0x02010D2Bu - 0x02000000u] = 1u;
                    ngEwram[recv40 - 0x02000000u] = 0x62u;
                    ngEwram[recv40 + 2u - 0x02000000u] = 0x62u;
                    RomGbaCommWaitReady62(ngEwram, 2);
                    assert(ngEwram[(comm40 + 8u) - 0x02000000u] == 1u);
                    assert(RomGbaCommStepActive(ngEwram, 0x00000068u) == 2u);
                    assert(RomGbaCommStepActive(ngEwram, 0x00010068u) == 4u);
                    assert(RomGbaCommMainStep(ngEwram, &cbs40, NULL) == 0u);
                }

                /* cprep41: NetBattle symmetric lockstep 2-side round-trip & bulk-transfer tests */
                {
                    u32 sl41 = 0x02009E70u;
                    u32 bs41 = 0x02006100u;
                    u32 joy41 = 0x02006180u;
                    u32 i;

                    memset(ngEwram, 0, sizeof(ngEwram));
                    ngEwram[(sl41 + 4u) - 0x02000000u] = (u8)(joy41 & 0xFFu);
                    ngEwram[(sl41 + 5u) - 0x02000000u] = (u8)((joy41 >> 8) & 0xFFu);
                    ngEwram[(sl41 + 6u) - 0x02000000u] = (u8)((joy41 >> 16) & 0xFFu);
                    ngEwram[(sl41 + 7u) - 0x02000000u] = (u8)((joy41 >> 24) & 0xFFu);
                    ngEwram[(sl41 + 0x18u) - 0x02000000u] = (u8)(bs41 & 0xFFu);
                    ngEwram[(sl41 + 0x19u) - 0x02000000u] = (u8)((bs41 >> 8) & 0xFFu);
                    ngEwram[(sl41 + 0x1Au) - 0x02000000u] = (u8)((bs41 >> 16) & 0xFFu);
                    ngEwram[(sl41 + 0x1Bu) - 0x02000000u] = (u8)((bs41 >> 24) & 0xFFu);

                    /* Local side assignment & mirror flag (0x0200A3C8) */
                    ngEwram[(0x0200A3D0u + 0x48u) - 0x02000000u] = 1u; /* child */
                    RomGbaNetBattleAssignLocalSide(ngEwram, bs41, 0x46u);
                    assert(ngEwram[(bs41 + 0x0Du) - 0x02000000u] == 1u && ngEwram[0x0200A3C8u - 0x02000000u] == 1u);

                    /* 2-word bulk sync (magic 0x12345678 + RNG 0xAABBCCDD) streamed over 2 frames */
                    ngEwram[joy41 - 0x02000000u] = 0x01u;
                    ngEwram[joy41 + 1u - 0x02000000u] = 0x04u; /* keys & 0xFC00 != 0 */
                    RomGbaNetBattleQueueCtrlSync(ngEwram, 0x12345678u, 0xAABBCCDDu);
                    for (i = 0u; i < 3u; ++i) {
                        RomGbaNetBattleExchangeFrame(ngEwram, sl41, 2u, NULL);
                        /* Offline StepComm mirrors 0x02037BC0 -> P0 (0x0203AC10) & P1 (0x0203AC20) */
                        assert(RomGbaNetBattleStepComm(ngEwram, sl41, 0u, NULL, NULL) == 2u);
                    }
                    assert(RomGbaNetBattleCheckSyncMagic(ngEwram, 0x12345678u) == 1u);
                    assert(ngEwram[0x0203E394u - 0x02000000u] == 0xDDu &&
                           ngEwram[0x0203E494u - 0x02000000u] == 0xDDu);

                    /* Stall rule: commStatus == 8 skips unpack */
                    RomGbaNetBattleClearSyncMagic(ngEwram);
                    assert(RomGbaNetBattleCheckSyncMagic(ngEwram, 0x12345678u) == 0u);
                    RomGbaNetBattleExchangeFrame(ngEwram, sl41, 8u, NULL);
                    assert(RomGbaNetBattleCheckSyncMagic(ngEwram, 0x12345678u) == 0u);

                    /* Init/Active/Deactivate & UnpackFolderSync */
                    ngEwram[(bs41 + 0x0Fu) - 0x02000000u] = 0x46u;
                    RomGbaNetBattleInitLink(ngEwram, sl41, 0u, NULL, NULL);
                    assert(RomGbaNetBattleIsActive(ngEwram) == 1u);
                    RomGbaNetBattleUnpackFolderSync(ngEwram, 0x46u);
                    assert(ngEwram[0x020358B0u - 0x02000000u] == 0xDDu &&
                           ngEwram[0x02035990u - 0x02000000u] == 0xDDu);
                    RomGbaNetBattleDeactivate(ngEwram);
                    assert(RomGbaNetBattleIsActive(ngEwram) == 0u);
                }
                /* cprep42: Waiting Room validate/receive/delete/sync, FreeTournament & ROM table check */
                {
                    u32 sl42 = 0x02009E70u;
                    u32 prog42 = 0x02006100u;
                    u32 nc42 = 0x02006400u;
                    u32 fld42 = 0x02006800u;
                    u32 st42 = 0x02005800u;
                    u32 pkt42 = 0x02005900u;
                    u32 slotOut = 99u, tot = 0u;
                    u8 entSlot = 0u, entId = 0u;
                    u32 i;
                    FILE *rf42;

                    memset(ngEwram, 0, sizeof(ngEwram));
                    for (i = 0u; i < 14u; ++i) {
                        ngEwram[0x020014F0u + i - 0x02000000u] = 0xFFu;
                        ngEwram[0x02006F40u + i - 0x02000000u] = 0xFFu;
                        ngEwram[0x0201A000u + i - 0x02000000u] = 0xFFu;
                    }
                    ngEwram[(sl42 + 0x44u) - 0x02000000u] = (u8)(prog42 & 0xFFu);
                    ngEwram[(sl42 + 0x45u) - 0x02000000u] = (u8)((prog42 >> 8) & 0xFFu);
                    ngEwram[(sl42 + 0x46u) - 0x02000000u] = (u8)((prog42 >> 16) & 0xFFu);
                    ngEwram[(sl42 + 0x47u) - 0x02000000u] = (u8)((prog42 >> 24) & 0xFFu);
                    ngEwram[(sl42 + 0x78u) - 0x02000000u] = (u8)(nc42 & 0xFFu);
                    ngEwram[(sl42 + 0x79u) - 0x02000000u] = (u8)((nc42 >> 8) & 0xFFu);
                    ngEwram[(sl42 + 0x7Au) - 0x02000000u] = (u8)((nc42 >> 16) & 0xFFu);
                    ngEwram[(sl42 + 0x7Bu) - 0x02000000u] = (u8)((nc42 >> 24) & 0xFFu);
                    ngEwram[(sl42 + 0x7Cu) - 0x02000000u] = (u8)(fld42 & 0xFFu);
                    ngEwram[(sl42 + 0x7Du) - 0x02000000u] = (u8)((fld42 >> 8) & 0xFFu);
                    ngEwram[(sl42 + 0x7Eu) - 0x02000000u] = (u8)((fld42 >> 16) & 0xFFu);
                    ngEwram[(sl42 + 0x7Fu) - 0x02000000u] = (u8)((fld42 >> 24) & 0xFFu);
                    ngEwram[(st42 + 0x38u) - 0x02000000u] = (u8)(pkt42 & 0xFFu);
                    ngEwram[(st42 + 0x39u) - 0x02000000u] = (u8)((pkt42 >> 8) & 0xFFu);
                    ngEwram[(st42 + 0x3Au) - 0x02000000u] = (u8)((pkt42 >> 16) & 0xFFu);
                    ngEwram[(st42 + 0x3Bu) - 0x02000000u] = (u8)((pkt42 >> 24) & 0xFFu);

                    /* Build traded Navi packet (AquaMan = 0xA8 -> idx 3) */
                    ngEwram[(pkt42 + 0x02u) - 0x02000000u] = 0x20u; /* NC */
                    ngEwram[(pkt42 + 0x04u) - 0x02000000u] = 0x60u; /* Folder */
                    ngEwram[(pkt42 + 0x06u) - 0x02000000u] = 0x10u; /* Stats */
                    ngEwram[(pkt42 + 0x08u) - 0x02000000u] = 0x18u; /* TrainerID */
                    ngEwram[(pkt42 + 0x0Au) - 0x02000000u] = 0x1Cu; /* EnemyID */
                    ngEwram[(pkt42 + 0x0Cu) - 0x02000000u] = 0x10u; /* Extra */
                    ngEwram[(pkt42 + 0x1Cu) - 0x02000000u] = 0xA8u; /* AquaMan */
                    ngEwram[(pkt42 + 0x18u) - 0x02000000u] = 0x77u; /* TrainerID */

                    /* Validate -> Receive into slot 1 -> IsNaviTraded -> Delete */
                    assert(RomGbaWaitingRoomValidateIncoming(ngEwram, sl42, st42, &slotOut) == 0u && slotOut == 0u);
                    ngEwram[(st42 + 0x34u) - 0x02000000u] = 1u; /* slot1 = 1 */
                    assert(RomGbaWaitingRoomReceiveTradedNavi(ngEwram, sl42, st42, NULL, NULL) == 0u);
                    assert(RomGbaIsNaviTraded(ngEwram, 3u, &tot) == 1u && tot == 1u);
                    RomGbaWaitingRoomDeleteSlotRam(ngEwram, sl42, 0u);
                    assert(RomGbaIsNaviTraded(ngEwram, 3u, &tot) == 0u && tot == 0u);

                    /* FillDebugPreset + FreeTournamentClassifyEntrant + ChipKey */
                    RomGbaWaitingRoomFillDebugPreset(ngEwram);
                    RomGbaWaitingRoomSyncToPool(ngEwram);
                    assert(RomGbaIsNaviTraded(ngEwram, 2u, &tot) == 1u && tot == 5u);
                    ngEwram[0x020014C0u - 0x02000000u] = 0x1Eu;
                    assert(RomGbaFreeTournamentClassifyEntrant(ngEwram, 0u, &entSlot, &entId) == 3u && entId == 0x1Eu);
                    assert(RomGbaFreeTournamentNaviOrder(0u) == 2u);
                    assert(RomGbaTradeComputeChipKey(0x0001u, 0u) == 0x65u);
                    assert(RomGbaTradeComputeChipKey(0x0001u, 1u) == 0x46u);

                    /* ROM-byte verification of dat_0803FA84 and dat_08044B4C */
                    rf42 = fopen("../roms/bn4_rs_us.gba", "rb");
                    if (rf42 != NULL) {
                        static const u8 kExpFA84[12] = { 0x84,0x90,0x9C,0xA8,0x80,0x88,0xA0,0xAC,0x94,0x8C,0x98,0xA4 };
                        static const u8 kExp4B4C[12] = { 2,5,8,11,1,3,9,12,6,4,7,10 };
                        u8 rbuf[12];
                        assert(fseek(rf42, 0x03FA84L, SEEK_SET) == 0 && fread(rbuf, 1, 12, rf42) == 12 && memcmp(rbuf, kExpFA84, 12) == 0);
                        assert(fseek(rf42, 0x044B4CL, SEEK_SET) == 0 && fread(rbuf, 1, 12, rf42) == 12 && memcmp(rbuf, kExp4B4C, 12) == 0);
                        fclose(rf42);
                    }
                }

                /* cprep44: display register shadows, commit order, HBlank/VBlank & DMA0 arm */
                {
                    static u8 iw44[0x8000];
                    struct TestCprep44Io dio;
                    struct RomGbaDispIoCbs dcbs;
                    u32 vecs[14];
                    u32 k;

                    memset(ngEwram, 0, sizeof(ngEwram));
                    memset(iw44, 0, sizeof(iw44));
                    memset(&dio, 0, sizeof(dio));
                    memset(&dcbs, 0, sizeof(dcbs));
                    dcbs.ctx = &dio;
                    dcbs.write16 = test_cprep44_w16;
                    dcbs.write32 = test_cprep44_w32;
                    dcbs.read32 = test_cprep44_r32;
                    dcbs.zero_fill = test_cprep44_zero;
                    dcbs.dma_copy = test_cprep44_copy;

                    /* InitToolkit + Render_CommitRegisters order (MOSAIC first, DISPCNT last) */
                    RomGbaInitToolkit(ngEwram);
                    ngEwram[0x0200B150u - 0x02000000u] = 0x40u; /* DISPCNT = 0x1F40 */
                    ngEwram[0x0200B151u - 0x02000000u] = 0x1Fu;
                    ngEwram[0x0200B152u - 0x02000000u] = 0x22u; /* MOSAIC = 0x0022 */
                    ngEwram[0x0200A220u - 0x02000000u] = 0xFFu; /* BLDCNT */
                    ngEwram[0x0200A224u - 0x02000000u] = 0x08u; /* BLDY */
                    RomGbaRenderCommitRegisters(ngEwram, 0x02009E70u, &dcbs);
                    assert(dio.firstReg == 0x0400004Cu && dio.lastReg == 0x04000000u);
                    assert(dio.dispcnt == 0x1F40u && dio.mosaic == 0x0022u && dio.bldy == 0x0008u);

                    /* ClearBlendRegs, ClearBgCharBlocks, ClearPaletteStagingAndHw, FlushFadePaletteToHw, ClearBgTileIdBlocks */
                    RomGbaClearBlendRegs(ngEwram, 0x02009E70u);
                    assert(ngEwram[0x0200A220u - 0x02000000u] == 0u && ngEwram[0x0200A224u - 0x02000000u] == 0u);
                    RomGbaClearBgCharBlocks(&dcbs);
                    assert(dio.zeroFills == 4u);
                    RomGbaClearPaletteStaging(&dcbs);
                    RomGbaClearPaletteStagingAndHw(&dcbs);
                    assert(dio.zeroFills == 7u);
                    RomGbaFlushFadePaletteToHw(&dcbs);
                    assert(dio.dmaCopies == 1u);
                    iw44[0] = 0xAAu;
                    RomGbaClearBgTileIdBlocks(ngEwram, iw44, 0x02009E70u, &dcbs);
                    assert(iw44[0] == 0u);

                    /* Interrupt vector table & HBlank/VBlank callback install/reset/run */
                    for (k = 0u; k < 14u; ++k) vecs[k] = 0x0300593Du;
                    vecs[0] = 0x0300593Fu;
                    RomGbaInitInterruptVectorTable(iw44, vecs, &dcbs);
                    assert(dio.ime == 1u && iw44[0x2000] == 0x3Fu);
                    RomGbaSetHBlankAndVBlankCbs(ngEwram, iw44, 0x08001FB5u, 0x08001EEFu, 0x0300593Du, &dcbs);
                    assert(RomGbaRunHBlankPrepCb(ngEwram, test_cprep44_invoke, &dio) == 0x08001FB5u);
                    assert(RomGbaRunScreenFadeCb(ngEwram, test_cprep44_invoke, &dio) == 0x08001EEFu);
                    RomGbaResetHBlankAndVBlankCbs(ngEwram, iw44, &dcbs);
                    assert(RomGbaRunScreenFadeCb(ngEwram, NULL, NULL) == 0x08001FB5u);

                    /* HBlank DMA set/arm/stop + IWRAM VBlank handler (comm kick callback + frame count++) */
                    RomGbaHBlankDmaSet(ngEwram, 0x02009440u, 0x04000014u, 1u, 0xA2400000u);
                    RomGbaIwramVBlankHandler(ngEwram, &dcbs, test_cprep44_invoke, &dio);
                    assert(dio.lastInvoked == 0x080482B6u);
                    assert(dio.dma0sad == 0x02009940u && dio.dma0dad == 0x04000014u && dio.dma0cnt == 0xA2400001u);
                    assert(ngEwram[0x0200ACB0u - 0x02000000u] == 1u);
                    RomGbaHBlankDmaStop(ngEwram);
                    RomGbaIwramVBlankHBlankDmaArm(ngEwram, &dcbs);
                    assert(ngEwram[0x02008920u - 0x02000000u] == 0u);
                }
                /* cprep33 — Soul Navi Bosses Group 2 / Round 33a (Roll, WindMan, ThunderMan) */
                {
                    struct TestCprep33Ctx tc;
                    struct RomGbaNaviBoss2Cbs cbs;
                    u32 act = 0x02006000u;
                    u32 ai  = 0x02006100u;
                    u32 r6  = ai + 0x64u;
                    u32 r7  = ai + 0x70u;
                    u32 opp = 0x02006300u;
                    u32 sum0 = 0x02006400u;
                    u8 col = 0u, row = 0u;
                    FILE *rf;

                    memset(&tc, 0, sizeof(tc));
                    memset(&cbs, 0, sizeof(cbs));
                    memset(ngEwram + 0x6000u, 0, 0xC00u);
                    tc.oppAddr = opp;
                    tc.pickCol = 5u; tc.pickRow = 2u;
                    cbs.ctx = &tc;
                    cbs.dispatch = tc33_dispatch;
                    cbs.navi_runner = tc33_runner;
                    cbs.set_action = tc33_set_act;
                    cbs.attack_end = tc33_end;
                    cbs.rng = tc33_rng;
                    cbs.get_status = tc33_get_st;
                    cbs.set_status_bits = tc33_set_st;
                    cbs.clear_status_bits = tc33_clr_st;
                    cbs.can_move = tc33_yes;
                    cbs.can_move_kin = tc33_yes;
                    cbs.facing_dir = tc33_dir;
                    cbs.find_player = tc33_find_player;
                    cbs.enemy_player_row = tc33_opp_row;
                    cbs.enemy_player_panel = tc33_opp_panel;
                    cbs.check_panel = tc33_check_panel;
                    cbs.free_panels_row = tc33_free_row;
                    cbs.free_panels_other_rows = tc33_free_other;
                    cbs.free_panels_all = tc33_free_all;
                    cbs.pick_panel = tc33_pick_panel;
                    cbs.reserve_panel = tc33_reserve;
                    cbs.play_sfx = tc33_sfx;
                    cbs.spawn_obj = tc33_spawn_obj;
                    cbs.spawn_enemy = tc33_spawn_enemy;
                    cbs.wind_spawn = tc33_wind_spawn;
                    cbs.wind_end = tc33_wind_end;

                    /* Wire actor -> ai */
                    ngEwram[(act + 0x58u) - 0x02000000u] = (u8)(ai & 0xFFu);
                    ngEwram[(act + 0x59u) - 0x02000000u] = (u8)((ai >> 8) & 0xFFu);
                    ngEwram[(act + 0x5Au) - 0x02000000u] = (u8)((ai >> 16) & 0xFFu);
                    ngEwram[(act + 0x5Bu) - 0x02000000u] = (u8)((ai >> 24) & 0xFFu);
                    ngEwram[(act + 0x12u) - 0x02000000u] = 5u;
                    ngEwram[(act + 0x13u) - 0x02000000u] = 2u;
                    ngEwram[(act + 0x16u) - 0x02000000u] = 1u;
                    ngEwram[(opp + 0x12u) - 0x02000000u] = 2u;
                    ngEwram[(opp + 0x13u) - 0x02000000u] = 2u;

                    /* 1) Roll: type routine, pre, update, state1, state2, summon slots & cycle */
                    ngEwram[(act + 8u) - 0x02000000u] = 4u;
                    assert(RomGbaRollTypeRoutine(ngEwram, act, &cbs) == 0x080BC168u);
                    RomGbaRollUpdate(ngEwram, act, &cbs);
                    assert(tc.runnerTable == 0x080BC184u);
                    ngEwram[(act + 6u) - 0x02000000u] = 3u;
                    RomGbaRollState1(ngEwram, act, &cbs);
                    assert(ngEwram[(act + 6u) - 0x02000000u] == 0u && tc.dispatchTarget == 0x08010FA6u);
                    /* Summon slot & Pre / State2 */
                    ngEwram[(act + 0x60u) - 0x02000000u] = (u8)(sum0 & 0xFFu);
                    ngEwram[(act + 0x61u) - 0x02000000u] = (u8)((sum0 >> 8) & 0xFFu);
                    ngEwram[(act + 0x62u) - 0x02000000u] = (u8)((sum0 >> 16) & 0xFFu);
                    ngEwram[(act + 0x63u) - 0x02000000u] = (u8)((sum0 >> 24) & 0xFFu);
                    ngEwram[(sum0 + 0x24u) - 0x02000000u] = 50u;
                    assert(RomGbaRollFindFreeSummonSlot(ngEwram, act) == act + 0x64u);
                    RomGbaRollState2(ngEwram, act, &cbs);
                    assert(ngEwram[(sum0 + 0x24u) - 0x02000000u] == 0u);
                    RomGbaRollPre(ngEwram, act);
                    assert(RomGbaRollFindFreeSummonSlot(ngEwram, act) == act + 0x60u);
                    /* Summon enemy ID cycle for V1/a/b/O */
                    ngEwram[(act + 4u) - 0x02000000u] = 2u; ngEwram[(act + 6u) - 0x02000000u] = 0u;
                    assert(RomGbaRollNextSummonEnemyId(ngEwram, act) == 0x03u);
                    assert(RomGbaRollNextSummonEnemyId(ngEwram, act) == 0x0Fu);
                    assert(RomGbaRollNextSummonEnemyId(ngEwram, act) == 0x39u);
                    assert(RomGbaRollNextSummonEnemyId(ngEwram, act) == 0x03u);
                    /* Roll panel pickers & Decision (phase 0 -> action 9, phase 4 -> Whip, phase 8 -> Arrow) */
                    assert(RomGbaRollPickMovePanel(ngEwram, act, &cbs, &col, &row) == 5u && row == 2u);
                    assert(RomGbaRollPickWhipPanel(ngEwram, act, &cbs, &col, &row) == 3u && row == 2u);
                    RomGbaRollPickDodgePanel(ngEwram, act, &cbs, &col, &row);
                    assert(col == 4u && row == 1u);
                    assert(RomGbaRollCheckPlayerSameRow(ngEwram, act, &cbs) == 1u);
                    ngEwram[(act + 4u) - 0x02000000u] = 3u;
                    ngEwram[(r6 + 0u) - 0x02000000u] = 4u;
                    RomGbaRollDecision(ngEwram, act, NULL, 0u, &cbs);
                    assert(tc.lastAction == 7u && ngEwram[(r7 + 8u) - 0x02000000u] == 0x46u);
                    ngEwram[(r6 + 0u) - 0x02000000u] = 8u;
                    RomGbaRollDecision(ngEwram, act, NULL, 0u, &cbs);
                    assert(tc.lastAction == 8u && ngEwram[(r7 + 8u) - 0x02000000u] == 0xC8u);
                    /* Roll executors: Whip, Arrow, WaitDodge, Summon, Move (including col==0 quirk) */
                    memset(ngEwram + (r7 - 0x02000000u), 0, 0x30u);
                    RomGbaRollExecWhip(ngEwram, act, &cbs);
                    assert(ngEwram[(r7 + 0x16u) - 0x02000000u] == 3u);
                    memset(ngEwram + (r7 - 0x02000000u), 0, 0x30u);
                    ngEwram[(r7 + 0u) - 0x02000000u] = 4u;
                    RomGbaRollExecArrow(ngEwram, act, &cbs);
                    assert(tc.lastSpawner == 0x080CE80Eu);
                    memset(ngEwram + (r7 - 0x02000000u), 0, 0x30u);
                    ngEwram[(r7 + 0u) - 0x02000000u] = 8u;
                    RomGbaRollExecWaitDodge(ngEwram, act, &cbs);
                    assert(ngEwram[(r7 + 0u) - 0x02000000u] == 0x0Cu);
                    memset(ngEwram + (r7 - 0x02000000u), 0, 0x30u);
                    ngEwram[(r7 + 0u) - 0x02000000u] = 0x0Cu; ngEwram[(r7 + 1u) - 0x02000000u] = 4u;
                    ngEwram[(r7 + 0x10u) - 0x02000000u] = 1u;
                    ngEwram[(r7 + 0x1Cu) - 0x02000000u] = (u8)((act + 0x60u) & 0xFFu);
                    ngEwram[(r7 + 0x1Du) - 0x02000000u] = (u8)(((act + 0x60u) >> 8) & 0xFFu);
                    ngEwram[(r7 + 0x1Eu) - 0x02000000u] = (u8)(((act + 0x60u) >> 16) & 0xFFu);
                    ngEwram[(r7 + 0x1Fu) - 0x02000000u] = (u8)(((act + 0x60u) >> 24) & 0xFFu);
                    RomGbaRollExecSummon(ngEwram, act, &cbs);
                    assert(ngEwram[(r7 + 0u) - 0x02000000u] == 0x10u);
                    memset(ngEwram + (r7 - 0x02000000u), 0, 0x30u);
                    tc.pickCol = 0u; ngEwram[(r7 + 0x10u) - 0x02000000u] = 1u;
                    RomGbaRollExecMove(ngEwram, act, &cbs);
                    assert(ngEwram[(r7 + 0u) - 0x02000000u] == 8u); /* ROM beq _080EFF60 quirk */
                    tc.pickCol = 5u;

                    /* 2) WindMan: type routine, update, state3/4, decision, 4 executors */
                    ngEwram[(act + 8u) - 0x02000000u] = 8u;
                    assert(RomGbaWindManTypeRoutine(ngEwram, act, &cbs) == 0x0801052Cu);
                    RomGbaWindManUpdate(ngEwram, act, &cbs);
                    assert(tc.runnerTable == 0x080C32F4u);
                    ngEwram[(act + 0x60u) - 0x02000000u] = 0x10u; ngEwram[(act + 0x63u) - 0x02000000u] = 0x02u;
                    RomGbaWindManState3(ngEwram, act, &cbs);
                    assert(tc.windEndCount == 1u && ngEwram[(act + 0x60u) - 0x02000000u] == 0u);
                    ngEwram[(act + 0x60u) - 0x02000000u] = 0x10u; ngEwram[(act + 0x63u) - 0x02000000u] = 0x02u;
                    RomGbaWindManState4(ngEwram, act, &cbs);
                    assert(tc.windEndCount == 2u);
                    memset(ngEwram + (r6 - 0x02000000u), 0, 0x40u);
                    ngEwram[(act + 4u) - 0x02000000u] = 3u;
                    ngEwram[(r6 + 0u) - 0x02000000u] = 4u; ngEwram[(r6 + 2u) - 0x02000000u] = 4u;
                    RomGbaWindManDecision(ngEwram, act, NULL, 0u, &cbs);
                    assert(tc.lastAction == 8u && ngEwram[(r7 + 8u) - 0x02000000u] == 0xC8u && tc.windCount >= 1u);
                    memset(ngEwram + (r7 - 0x02000000u), 0, 0x30u);
                    RomGbaWindManExecMove(ngEwram, act, &cbs);
                    assert(ngEwram[(r7 + 0x1Au) - 0x02000000u] == 1u);
                    memset(ngEwram + (r7 - 0x02000000u), 0, 0x30u);
                    RomGbaWindManExecTornado(ngEwram, act, &cbs);
                    assert(ngEwram[(r7 + 0u) - 0x02000000u] == 4u);
                    memset(ngEwram + (r7 - 0x02000000u), 0, 0x30u);
                    ngEwram[(r7 + 0u) - 0x02000000u] = 4u; ngEwram[(r7 + 1u) - 0x02000000u] = 4u;
                    RomGbaWindManExecPropeller(ngEwram, act, &cbs);
                    assert(tc.lastSpawner == 0x080DA1F6u);
                    memset(ngEwram + (r7 - 0x02000000u), 0, 0x30u);
                    ngEwram[(r7 + 0u) - 0x02000000u] = 8u; ngEwram[(r7 + 1u) - 0x02000000u] = 4u;
                    ngEwram[(r7 + 0x10u) - 0x02000000u] = 0x0Au;
                    RomGbaWindManExecWindRacket(ngEwram, act, &cbs);
                    assert(tc.lastSpawner == 0x080DA690u);

                    /* 3) ThunderMan: type routine, update, helpers, decision, 3 executors */
                    ngEwram[(act + 8u) - 0x02000000u] = 4u;
                    assert(RomGbaThunderManTypeRoutine(ngEwram, act, &cbs) == 0x080C388Cu);
                    RomGbaThunderManUpdate(ngEwram, act, &cbs);
                    assert(tc.runnerTable == 0x080C38A4u);
                    ngEwram[(act + 0x15u) - 0x02000000u] = 2u; tc.statusMask = 0x00002000u;
                    RomGbaThunderManSetMoveDelay(ngEwram, act, &cbs);
                    assert(ngEwram[(r7 + 0x18u) - 0x02000000u] == (0x32u + 0x28u));
                    tc.statusMask = 0u;
                    assert(RomGbaThunderManPickMovePanel(ngEwram, act, &cbs) == 1u);
                    assert(RomGbaThunderManPickLightningTarget(ngEwram, act, &cbs) == 1u);
                    ngEwram[(act + 4u) - 0x02000000u] = 3u;
                    RomGbaThunderManSetupAttackDmg(ngEwram, act, 4u, NULL, 0u);
                    assert(ngEwram[(r7 + 8u) - 0x02000000u] == 0xC8u && ngEwram[(r7 + 0x0Au) - 0x02000000u] == 0x1Eu);
                    memset(ngEwram + (r7 - 0x02000000u), 0, 0x30u);
                    RomGbaThunderManExecMove(ngEwram, act, &cbs);
                    assert(ngEwram[(r7 + 1u) - 0x02000000u] == 4u);
                    memset(ngEwram + (r7 - 0x02000000u), 0, 0x30u);
                    ngEwram[(r7 + 0u) - 0x02000000u] = 0x0Cu;
                    RomGbaThunderManExecBolt(ngEwram, act, &cbs);
                    assert(tc.lastSpawner == 0x080DB6CEu);
                    memset(ngEwram + (r7 - 0x02000000u), 0, 0x30u);
                    ngEwram[(r7 + 0u) - 0x02000000u] = 0x0Cu;
                    RomGbaThunderManExecShockwave(ngEwram, act, &cbs);
                    assert(tc.lastSpawner == 0x080DB524u);
                    memset(ngEwram + (r7 - 0x02000000u), 0, 0x30u);
                    ngEwram[(act + 0x74u) - 0x02000000u] = 0u;
                    ngEwram[(act + 0x7Cu) - 0x02000000u] = 2u;
                    RomGbaThunderManDecision(ngEwram, act, NULL, 0u, &cbs);
                    assert(tc.lastAction == 8u);

                    /* 4) ROM-byte verification of copied tables against ../roms/bn4_rs_us.gba */
                    rf = fopen("../roms/bn4_rs_us.gba", "rb");
                    if (rf != NULL) {
                        static const u8 kRollWhipWait[4]  = { 0x1Eu, 0x19u, 0x14u, 0x0Fu };
                        static const u8 kRollWhipDmg[4]   = { 0x0Au, 0x14u, 0x28u, 0x46u };
                        static const u8 kRollArrowKind[4] = { 6u, 7u, 8u, 9u };
                        static const u8 kRollArrowDmg[4]  = { 0x1Eu, 0x3Cu, 0x78u, 0xC8u };
                        static const u8 kWindThresh[4]    = { 5u, 6u, 7u, 8u };
                        static const u8 kWindMoveWait[4]  = { 0x3Cu, 0x32u, 0x28u, 0x1Eu };
                        static const u8 kWindAtkDmg[4]    = { 0x28u, 0x50u, 0x78u, 0xC8u };
                        static const u8 kWindPropSpd[4]   = { 0x10u, 0x18u, 0x20u, 0x30u };
                        static const u8 kThunDmg[8]       = { 0x32u, 0x64u, 0x96u, 0xC8u, 0x32u, 0x64u, 0x96u, 0xC8u };
                        u8 rbuf[8];
                        assert(fseek(rf, 0x0BC2C8L, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf) == 4 && memcmp(rbuf, kRollWhipWait, 4) == 0);
                        assert(fseek(rf, 0x0BC2CCL, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf) == 4 && memcmp(rbuf, kRollWhipDmg, 4) == 0);
                        assert(fseek(rf, 0x0BC300L, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf) == 4 && memcmp(rbuf, kRollArrowKind, 4) == 0);
                        assert(fseek(rf, 0x0BC304L, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf) == 4 && memcmp(rbuf, kRollArrowDmg, 4) == 0);
                        assert(fseek(rf, 0x0C3414L, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf) == 4 && memcmp(rbuf, kWindThresh, 4) == 0);
                        assert(fseek(rf, 0x0C3418L, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf) == 4 && memcmp(rbuf, kWindMoveWait, 4) == 0);
                        assert(fseek(rf, 0x0C3488L, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf) == 4 && memcmp(rbuf, kWindAtkDmg, 4) == 0);
                        assert(fseek(rf, 0x0C34ECL, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf) == 4 && memcmp(rbuf, kWindPropSpd, 4) == 0);
                        assert(fseek(rf, 0x0C3ACCL, SEEK_SET) == 0 && fread(rbuf, 1, 8, rf) == 8 && memcmp(rbuf, kThunDmg, 8) == 0);
                        fclose(rf);
                    }

                    {
                        /* cprep33b: shared 0x080EE752 + SearchMan, ProtoMan, NumberMan */
                        struct RomGbaNaviAtkCbs atkCbs;
                        u32 coll = 0x02006700u;
                        FILE *rf33b;

                        memset(&atkCbs, 0, sizeof(atkCbs));
                        memset(ngEwram + 0x6700u, 0, 0x80u);
                        ngEwram[(act + 0x54u) - 0x02000000u] = (u8)(coll & 0xFFu);
                        ngEwram[(act + 0x55u) - 0x02000000u] = (u8)((coll >> 8) & 0xFFu);
                        ngEwram[(act + 0x56u) - 0x02000000u] = (u8)((coll >> 16) & 0xFFu);
                        ngEwram[(act + 0x57u) - 0x02000000u] = (u8)((coll >> 24) & 0xFFu);

                        /* 0) Shared 0x080EE752 (Navi_WaitChipEnd) */
                        memset(ngEwram + (r7 - 0x02000000u), 0, 0x30u);
                        ngEwram[(r7 + 0x10u) - 0x02000000u] = 2u;
                        RomGbaNaviWaitChipEnd(ngEwram, act, &atkCbs);
                        assert(ngEwram[(r7 + 1u) - 0x02000000u] == 4u && ngEwram[(r7 + 0x10u) - 0x02000000u] == 1u);

                        /* 1) SearchMan */
                        ngEwram[(act + 8u) - 0x02000000u] = 4u;
                        assert(RomGbaSearchManTypeRoutine(ngEwram, act, &cbs) == 0x080C1276u);
                        RomGbaSearchManUpdate(ngEwram, act, &cbs);
                        assert(tc.runnerTable == 0x080C128Cu);
                        ngEwram[(act + 4u) - 0x02000000u] = 3u;
                        RomGbaSearchManSetupAttackDmg(ngEwram, act, 8u, NULL, 0u);
                        assert(ngEwram[(r7 + 8u) - 0x02000000u] == 0xC8u && ngEwram[(r7 + 0x0Au) - 0x02000000u] == 0x28u);
                        assert(RomGbaSearchManPickBackPanel(ngEwram, act, &cbs) == 1u);
                        assert(RomGbaSearchManPickFrontPanel(ngEwram, act, &cbs, &col, &row) == 4u);
                        memset(ngEwram + (r7 - 0x02000000u), 0, 0x30u);
                        RomGbaSearchManExecMove(ngEwram, act, &cbs);
                        RomGbaSearchManExecGrenade(ngEwram, act, &cbs);
                        RomGbaSearchManExecScopeGun(ngEwram, act, &cbs);
                        RomGbaSearchManExecSearchEye(ngEwram, act, &cbs);
                        ngEwram[(act + 0x74u) - 0x02000000u] = 0u;
                        ngEwram[(act + 0x7Cu) - 0x02000000u] = 4u;
                        RomGbaSearchManDecision(ngEwram, act, NULL, 0u, &cbs);
                        assert(tc.lastAction == 0x0Au);

                        /* 2) ProtoMan (incl. bit-0 x2 dmg encoding 0x97->300 & CounterPoll) */
                        ngEwram[(act + 8u) - 0x02000000u] = 4u;
                        assert(RomGbaProtoManTypeRoutine(ngEwram, act, &cbs) == 0x080C5C02u);
                        RomGbaProtoManState1(ngEwram, act, NULL, 0u, &cbs);
                        assert(ngEwram[(act + 0x64u) - 0x02000000u] == 3u);
                        RomGbaProtoManSetupAttackDmg(ngEwram, act, 0x0Cu, NULL, 0u);
                        assert((u16)(ngEwram[(r7 + 8u) - 0x02000000u] | ((u16)ngEwram[(r7 + 9u) - 0x02000000u] << 8)) == 300u);
                        ngEwram[(act + 0x68u) - 0x02000000u] = 2u;
                        ngEwram[(coll + 0x0Du) - 0x02000000u] = 1u;
                        RomGbaProtoManCounterPoll(ngEwram, act, 0u, &cbs);
                        assert(ngEwram[(act + 0x6Cu) - 0x02000000u] == 2u && tc.dispatchTarget == 0x08013568u);
                        RomGbaProtoManUpdate(ngEwram, act, 0u, &cbs);
                        assert(tc.runnerTable == 0x080C5C24u);
                        RomGbaProtoManSetupGuardTimers(ngEwram, act, NULL, 0u, &cbs);
                        assert(RomGbaProtoManPickMovePanel(ngEwram, act, &cbs) == 1u);
                        memset(ngEwram + (r7 - 0x02000000u), 0, 0x30u);
                        RomGbaProtoManExecMoveGuard(ngEwram, act, &cbs);
                        RomGbaProtoManExecWideSword(ngEwram, act, &cbs);
                        RomGbaProtoManExecStepSword(ngEwram, act, &cbs);
                        RomGbaProtoManExecStepCross(ngEwram, act, &cbs);
                        RomGbaProtoManExecDeltaRay(ngEwram, act, &cbs);
                        ngEwram[(act + 0x7Cu) - 0x02000000u] = 3u;
                        ngEwram[(act + 0x24u) - 0x02000000u] = 100u; ngEwram[(act + 0x26u) - 0x02000000u] = 200u;
                        RomGbaProtoManDecision(ngEwram, act, 500u, NULL, 0u, &cbs);
                        assert(tc.lastAction == 0x0Bu); /* DeltaRay when HP<=50% & karma>=500 */

                        /* 3) NumberMan (primary GetRNG dice face table) */
                        ngEwram[(act + 8u) - 0x02000000u] = 4u;
                        assert(RomGbaNumberManTypeRoutine(ngEwram, act, &cbs) == 0x080B3CCEu);
                        RomGbaNumberManUpdate(ngEwram, act, &cbs);
                        assert(tc.runnerTable == 0x080B3CE4u);
                        assert(RomGbaNumberManMoveDelay(ngEwram, act, NULL, 0u) == 0x10u);
                        memset(ngEwram + (r6 - 0x02000000u), 0, 0x40u);
                        ngEwram[(r6 + 0u) - 0x02000000u] = 0x10u;
                        RomGbaNumberManDecision(ngEwram, act, NULL, 0u, &cbs);
                        assert(tc.lastAction == 7u);
                        memset(ngEwram + (r7 - 0x02000000u), 0, 0x30u);
                        RomGbaNumberManExecTimeBomb(ngEwram, act, &cbs);
                        RomGbaNumberManExecNumberBall(ngEwram, act, &cbs);
                        memset(ngEwram + (r7 - 0x02000000u), 0, 0x30u);
                        ngEwram[(r7 + 1u) - 0x02000000u] = 4u;
                        ngEwram[(r7 + 0x10u) - 0x02000000u] = 0x0Bu;
                        tc.rngVal = 0x0Fu; /* face 6 */
                        RomGbaNumberManExecDice(ngEwram, act, NULL, 0u, &cbs);
                        assert(tc.lastSpawner == 0x080CDCB8u);

                        /* 4) ROM-byte verification of copied tables against ../roms/bn4_rs_us.gba */
                        rf33b = fopen("../roms/bn4_rs_us.gba", "rb");
                        if (rf33b != NULL) {
                            static const u8 kSrchDelay[4] = { 0x1A, 0x18, 0x16, 0x14 };
                            static const u8 kSrchDmg[12]  = { 0x1E,0x3C,0x78,0xC8, 0x0A,0x14,0x28,0x3C, 0x1E,0x3C,0x78,0xC8 };
                            static const u8 kProtoDmg[20] = { 0x28,0x50,0x78,0xC8, 0x28,0x50,0x78,0xC8, 0x28,0x50,0x78,0xC8, 0x50,0xA0,0xC8,0x97, 0x50,0xA0,0xC8,0x97 };
                            static const u8 kNumDelay[4]  = { 0x1E, 0x1A, 0x16, 0x10 };
                            static const u8 kDieFace[16]  = { 1,1,2,2,2,3,3,3,3,4,4,4,4,5,5,6 };
                            u8 rbuf[20];
                            assert(fseek(rf33b, 0x0C13F0L, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf33b) == 4 && memcmp(rbuf, kSrchDelay, 4) == 0);
                            assert(fseek(rf33b, 0x0C141CL, SEEK_SET) == 0 && fread(rbuf, 1, 12, rf33b) == 12 && memcmp(rbuf, kSrchDmg, 12) == 0);
                            assert(fseek(rf33b, 0x0C5FDCL, SEEK_SET) == 0 && fread(rbuf, 1, 20, rf33b) == 20 && memcmp(rbuf, kProtoDmg, 20) == 0);
                            assert(fseek(rf33b, 0x0B40ACL, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf33b) == 4 && memcmp(rbuf, kNumDelay, 4) == 0);
                            assert(fseek(rf33b, 0x0F3350L, SEEK_SET) == 0 && fread(rbuf, 1, 16, rf33b) == 16 && memcmp(rbuf, kDieFace, 16) == 0);
                            fclose(rf33b);
                        }
                    } /* cprep33b */

                    {
                        /* cprep33c: MetalMan, JunkMan, WoodMan (finishes all 12 Soul Navis) */
                        FILE *rf33c;

                        /* 1) MetalMan */
                        ngEwram[(act + 8u) - 0x02000000u] = 4u;
                        assert(RomGbaMetalManTypeRoutine(ngEwram, act, &cbs) == 0x080C7908u);
                        ngEwram[(act + 0x70u) - 0x02000000u] = 1u;
                        RomGbaMetalManUpdate(ngEwram, act, &cbs);
                        assert(tc.runnerTable == 0x080C7924u && ngEwram[(act + 0x70u) - 0x02000000u] == 0u);
                        memset(ngEwram + (act + 0x60u) - 0x02000000u, 0, 0x20u);
                        ngEwram[(act + 0x60u) - 0x02000000u] = 3u;
                        RomGbaMetalManSetupAttackDmg(ngEwram, act, 8u, NULL, 0u);
                        assert((u16)(ngEwram[(r7 + 8u) - 0x02000000u] | ((u16)ngEwram[(r7 + 9u) - 0x02000000u] << 8)) == 300u);
                        ngEwram[(act + 0x6Du) - 0x02000000u] = 1u;
                        assert(RomGbaMetalManCheckResetFlag6D(ngEwram, act) == 1u && ngEwram[(act + 0x6Du) - 0x02000000u] == 0u);
                        RomGbaMetalManToggleGearLane(ngEwram, act);
                        RomGbaMetalManToggleGearSide(ngEwram, act);
                        assert(RomGbaMetalManPickMovePanel(ngEwram, act, NULL, 0u, &cbs) == 1u);
                        memset(ngEwram + (r7 - 0x02000000u), 0, 0x30u);
                        RomGbaMetalManExecMove(ngEwram, act, &cbs);
                        RomGbaMetalManExecBlade(ngEwram, act, &cbs);
                        RomGbaMetalManExecMissile(ngEwram, act, NULL, 0u, &cbs);
                        RomGbaMetalManExecMetalFist(ngEwram, act, &cbs);
                        RomGbaMetalManExecGearSpawn(ngEwram, act, &cbs);
                        ngEwram[(act + 0x7Cu) - 0x02000000u] = 3u;
                        ngEwram[(act + 0x24u) - 0x02000000u] = 200u; ngEwram[(act + 0x25u) - 0x02000000u] = 0u;
                        ngEwram[(act + 0x26u) - 0x02000000u] = 250u; ngEwram[(act + 0x27u) - 0x02000000u] = 0u;
                        RomGbaMetalManDecision(ngEwram, act, 0u, 0u, NULL, 0u, &cbs);
                        assert(tc.lastAction == 0x0Bu);

                        /* 2) JunkMan (incl. BN4_JUNKMAN_CLEAR & BN4_JUNKMAN_JUNK) */
                        ngEwram[(act + 8u) - 0x02000000u] = 4u;
                        assert(RomGbaJunkManTypeRoutine(ngEwram, act, &cbs) == 0x080C9226u);
                        ngEwram[(act + 0x73u) - 0x02000000u] = 1u;
                        ngEwram[(act + 9u) - 0x02000000u] = 6u;
                        ngEwram[(act + 0x64u) - 0x02000000u] = 1u;
                        ngEwram[(act + 0x6Cu) - 0x02000000u] = 0u;
                        ngEwram[(act + 0x6Du) - 0x02000000u] = 0u;
                        ngEwram[(act + 0x6Eu) - 0x02000000u] = 0u;
                        RomGbaJunkManUpdate(ngEwram, act, 1u, 0u, 0u, NULL, 0u, &cbs);
                        assert(ngEwram[(act + 0x73u) - 0x02000000u] == 0u && tc.lastSpawner == 0x080DFF60u);
                        RomGbaJunkManSetupAttackDmg(ngEwram, act, 4u, NULL, 0u);
                        assert((u16)(ngEwram[(r7 + 8u) - 0x02000000u] | ((u16)ngEwram[(r7 + 9u) - 0x02000000u] << 8)) == 300u);
                        RomGbaJunkManSetMoveDelay(ngEwram, act, NULL, 0u, &cbs);
                        memset(ngEwram + (r7 - 0x02000000u), 0, 0x30u);
                        RomGbaJunkManExecMove(ngEwram, act, &cbs);
                        RomGbaJunkManExecCubeThrow(ngEwram, act, &cbs);
                        RomGbaJunkManExecPoltergeist(ngEwram, act, 0x80u, &cbs);
                        ngEwram[(act + 0x7Cu) - 0x02000000u] = 4u;
                        RomGbaJunkManDecision(ngEwram, act, NULL, 0u, &cbs);

                        /* 3) WoodMan (state 7 = shared 0x080EE752) */
                        ngEwram[(act + 8u) - 0x02000000u] = 4u;
                        assert(RomGbaWoodManTypeRoutine(ngEwram, act, &cbs) == 0x080C8F3Eu);
                        RomGbaWoodManUpdate(ngEwram, act, &cbs);
                        assert(tc.runnerTable == 0x080C8F54u);
                        memset(ngEwram + (r6 - 0x02000000u), 0, 0x40u);
                        ngEwram[(r6 + 8u) - 0x02000000u] = 2u;
                        RomGbaWoodManDecision(ngEwram, act, NULL, 0u, &cbs);
                        assert(tc.lastAction == 9u);
                        memset(ngEwram + (r7 - 0x02000000u), 0, 0x30u);
                        RomGbaWoodManExecJumpSlam(ngEwram, act, &cbs);
                        RomGbaWoodManExecWoodTower(ngEwram, act, 0x80u, &cbs);
                        RomGbaWoodManExecWoodShot(ngEwram, act, NULL, 0u, &cbs);

                        /* 4) ROM-byte verification of copied tables against ../roms/bn4_rs_us.gba */
                        rf33c = fopen("../roms/bn4_rs_us.gba", "rb");
                        if (rf33c != NULL) {
                            static const u8 kMetDmg[16]   = { 0x1E,0x3C,0x78,0xC8, 0x1E,0x3C,0x78,0xC8, 0x32,0x64,0xC8,0x97, 0x1E,0x3C,0x78,0xC8 };
                            static const u8 kMetDelay[4]  = { 0x32, 0x2A, 0x22, 0x1E };
                            static const u8 kJunkDmg[12]  = { 0x28,0x50,0x78,0xC8, 0x3C,0x78,0xB4,0x97, 0x28,0x50,0x78,0xC8 };
                            static const u8 kJunkBias[16] = { 1,0,1,1, 1,1,0,1, 0,1,1,1, 1,0,1,1 };
                            static const u8 kWoodShot[4]  = { 0x10, 0x11, 0x12, 0x12 };
                            static const u8 kWoodDmg[4]   = { 0x1E, 0x3C, 0x78, 0xC8 };
                            u8 rbuf[16];
                            assert(fseek(rf33c, 0x0C7D08L, SEEK_SET) == 0 && fread(rbuf, 1, 16, rf33c) == 16 && memcmp(rbuf, kMetDmg, 16) == 0);
                            assert(fseek(rf33c, 0x0C7AECL, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf33c) == 4 && memcmp(rbuf, kMetDelay, 4) == 0);
                            assert(fseek(rf33c, 0x0C95B8L, SEEK_SET) == 0 && fread(rbuf, 1, 12, rf33c) == 12 && memcmp(rbuf, kJunkDmg, 12) == 0);
                            assert(fseek(rf33c, 0x0C9578L, SEEK_SET) == 0 && fread(rbuf, 1, 16, rf33c) == 16 && memcmp(rbuf, kJunkBias, 16) == 0);
                            assert(fseek(rf33c, 0x0F50E4L, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf33c) == 4 && memcmp(rbuf, kWoodShot, 4) == 0);
                            assert(fseek(rf33c, 0x0C90D8L, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf33c) == 4 && memcmp(rbuf, kWoodDmg, 4) == 0);
                            fclose(rf33c);
                        }
                    } /* cprep33c */

                    {
                        /* cprep33d: TopMan (0x080B68B0) & SparkMan (0x080B7734) in core_navi_boss3_rom.c */
                        struct RomGbaNaviBoss3Cbs b3;
                        u32 topAct = 0x02006C00u;
                        u32 spkAct = 0x02006D00u;
                        FILE *rf33d;

                        memset(&b3, 0, sizeof(b3));
                        memset(ngEwram + 0x6C00u, 0, 0x200u);

                        /* 1) TopMan */
                        ngEwram[(topAct + 8u) - 0x02000000u] = 4u;
                        assert(RomGbaTopManTypeRoutine(ngEwram, topAct, &b3) == 0x080B6934u);
                        RomGbaTopManUpdate(ngEwram, topAct, &b3);
                        RomGbaTopManState3Flinch(ngEwram, topAct, &b3);
                        ngEwram[(topAct + 0x78u + 9u) - 0x02000000u] = 5u;
                        RomGbaTopManDecision(ngEwram, topAct, &b3);
                        assert(ngEwram[(topAct + 9u) - 0x02000000u] == 0x0Au);
                        RomGbaTopManSetSpinVelocity(ngEwram, topAct, 0u, 0u, &b3);
                        RomGbaTopManBounceBounds(ngEwram, topAct, &b3);
                        assert(RomGbaTopManCheckPastRightEdge(ngEwram, topAct) == 0u);
                        ngEwram[(topAct + 0x20u) - 0x02000000u] = 0u;
                        RomGbaTopManState7Wait(ngEwram, topAct);
                        assert(ngEwram[(topAct + 9u) - 0x02000000u] == 6u);
                        RomGbaTopManState8Teleport(ngEwram, topAct, NULL, 0u, &b3);
                        RomGbaTopManState9SpinDash(ngEwram, topAct, NULL, 0u, &b3);
                        RomGbaTopManState10MiniTops(ngEwram, topAct, &b3);
                        RomGbaTopManState11AirDropCrush(ngEwram, topAct, NULL, 0u, &b3);

                        /* 2) SparkMan */
                        ngEwram[(spkAct + 8u) - 0x02000000u] = 4u;
                        assert(RomGbaSparkManTypeRoutine(ngEwram, spkAct, &b3) == 0x080B77AEu);
                        RomGbaSparkManUpdate(ngEwram, spkAct, &b3);
                        RomGbaSparkManState6To7(ngEwram, spkAct);
                        assert(ngEwram[(spkAct + 9u) - 0x02000000u] == 7u);
                        ngEwram[(spkAct + 0x78u + 9u) - 0x02000000u] = 6u;
                        RomGbaSparkManState7HideAndPick(ngEwram, spkAct, NULL, 0u, &b3);
                        assert(ngEwram[(spkAct + 0x60u) - 0x02000000u] == 0x0Au);
                        RomGbaSparkManState8Teleport(ngEwram, spkAct, NULL, 0u, &b3);
                        RomGbaSparkManState9SparkWave(ngEwram, spkAct, NULL, 0u, &b3);
                        RomGbaSparkManState10SparkArm(ngEwram, spkAct, NULL, 0u, &b3);
                        RomGbaSparkManState11FlashBolt(ngEwram, spkAct, 0u, NULL, 0u, &b3);

                        /* 3) ROM-byte verification of TopMan & SparkMan copied tables */
                        rf33d = fopen("../roms/bn4_rs_us.gba", "rb");
                        if (rf33d != NULL) {
                            static const u8 kTopWait[12]  = { 0x50,0x41,0x32,0x28, 0x3C,0x28,0x1E,0x1E, 0x28,0x19,0x14,0x14 };
                            static const u8 kTopProb[4]   = { 0x10, 0x08, 0x04, 0x04 };
                            static const u8 kTopCrush[8]  = { 0x1E,0x00, 0x5A,0x00, 0x96,0x00, 0x2C,0x01 };
                            static const u8 kSpkProb[4]   = { 0x06, 0x0A, 0x0D, 0x0F };
                            static const u8 kSpkWait[4]   = { 0x3C, 0x23, 0x1B, 0x14 };
                            static const u8 kSpkDmg[4]    = { 0x14, 0x3C, 0x64, 0xC8 };
                            u8 rbuf[12];
                            assert(fseek(rf33d, 0x0B6E30L, SEEK_SET) == 0 && fread(rbuf, 1, 12, rf33d) == 12 && memcmp(rbuf, kTopWait, 12) == 0);
                            assert(fseek(rf33d, 0x0B6F88L, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf33d) == 4 && memcmp(rbuf, kTopProb, 4) == 0);
                            assert(fseek(rf33d, 0x0B72C4L, SEEK_SET) == 0 && fread(rbuf, 1, 8, rf33d) == 8 && memcmp(rbuf, kTopCrush, 8) == 0);
                            assert(fseek(rf33d, 0x0B7A18L, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf33d) == 4 && memcmp(rbuf, kSpkProb, 4) == 0);
                            assert(fseek(rf33d, 0x0B7AF4L, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf33d) == 4 && memcmp(rbuf, kSpkWait, 4) == 0);
                            assert(fseek(rf33d, 0x0B7BC8L, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf33d) == 4 && memcmp(rbuf, kSpkDmg, 4) == 0);
                            assert(fseek(rf33d, 0x0B7CA8L, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf33d) == 4 && memcmp(rbuf, kSpkDmg, 4) == 0);
                            assert(fseek(rf33d, 0x0B7D90L, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf33d) == 4 && memcmp(rbuf, kSpkDmg, 4) == 0);
                            fclose(rf33d);
                        }
                    } /* cprep33d */

                    {
                        /* cprep45: per-scene BG layer & DISPCNT setup */
                        u32 sl45 = 0x02009E70u;
                        u32 disp = 0x0200B150u;
                        u32 bld  = 0x0200A220u;
                        FILE *rf45;
                        memset(ngEwram, 0, sizeof(ngEwram));
                        ngEwram[(sl45 + 8u) - 0x02000000u] = (u8)(disp & 0xFFu);
                        ngEwram[(sl45 + 9u) - 0x02000000u] = (u8)((disp >> 8) & 0xFFu);
                        ngEwram[(sl45 + 10u) - 0x02000000u] = (u8)((disp >> 16) & 0xFFu);
                        ngEwram[(sl45 + 11u) - 0x02000000u] = (u8)((disp >> 24) & 0xFFu);
                        ngEwram[(sl45 + 0x20u) - 0x02000000u] = (u8)(bld & 0xFFu);
                        ngEwram[(sl45 + 0x21u) - 0x02000000u] = (u8)((bld >> 8) & 0xFFu);
                        ngEwram[(sl45 + 0x22u) - 0x02000000u] = (u8)((bld >> 16) & 0xFFu);
                        ngEwram[(sl45 + 0x23u) - 0x02000000u] = (u8)((bld >> 24) & 0xFFu);

                        RomGbaSceneSetupMapLeaveBg(ngEwram, sl45);
                        assert((ngEwram[disp - 0x02000000u] | ((u16)ngEwram[disp + 1u - 0x02000000u] << 8)) == 0x0040u);
                        assert((ngEwram[disp + 6u - 0x02000000u] | ((u16)ngEwram[disp + 7u - 0x02000000u] << 8)) == 0x3D0Bu);
                        RomGbaSceneSetupBattleReturnBg(ngEwram, sl45);
                        assert((ngEwram[disp + 10u - 0x02000000u] | ((u16)ngEwram[disp + 11u - 0x02000000u] << 8)) == 0x3F8Du);
                        RomGbaSceneSetupContinueBg(ngEwram, sl45);
                        assert((ngEwram[disp - 0x02000000u] | ((u16)ngEwram[disp + 1u - 0x02000000u] << 8)) == 0x1140u);
                        assert((ngEwram[disp + 8u - 0x02000000u] | ((u16)ngEwram[disp + 9u - 0x02000000u] << 8)) == 0x5E02u);
                        RomGbaSceneSetupPetMainBg(ngEwram, sl45);
                        assert((ngEwram[disp + 10u - 0x02000000u] | ((u16)ngEwram[disp + 11u - 0x02000000u] << 8)) == 0x0000u);
                        RomGbaSceneSetupPetSubmenuBg(ngEwram, sl45);
                        assert((ngEwram[disp + 10u - 0x02000000u] | ((u16)ngEwram[disp + 11u - 0x02000000u] << 8)) == 0x3F09u);
                        RomGbaSceneSetupBootBg(ngEwram, sl45, 1u);
                        assert((ngEwram[disp - 0x02000000u] | ((u16)ngEwram[disp + 1u - 0x02000000u] << 8)) == 0x00C0u);
                        assert((ngEwram[disp + 0x0Cu - 0x02000000u] | ((u16)ngEwram[disp + 0x0Du - 0x02000000u] << 8)) == (u16)(0u - 0x40u));
                        RomGbaSceneSetupBracketBg(ngEwram, sl45);
                        assert((ngEwram[disp - 0x02000000u] | ((u16)ngEwram[disp + 1u - 0x02000000u] << 8)) == 0x1F40u);
                        assert(ngEwram[bld - 0x02000000u] == 0x44u && ngEwram[bld + 2u - 0x02000000u] == 0x10u);
                        RomGbaSceneSetupTitleBg(ngEwram, sl45);
                        assert((ngEwram[disp + 10u - 0x02000000u] | ((u16)ngEwram[disp + 11u - 0x02000000u] << 8)) == 0x3F05u);

                        /* Verify gBgPresets (0x08001C04, 22 x 8 bytes) against ../roms/bn4_rs_us.gba */
                        rf45 = fopen("../roms/bn4_rs_us.gba", "rb");
                        if (rf45 != NULL) {
                            u8 p19[8];
                            static const u8 kExp19[8] = { 0x08,0x3C, 0x0B,0x3D, 0x0A,0x3E, 0x09,0x3F };
                            assert(fseek(rf45, 0x001C04L + 19L * 8L, SEEK_SET) == 0 && fread(p19, 1, 8, rf45) == 8 && memcmp(p19, kExp19, 8) == 0);
                            fclose(rf45);
                        }
                    } /* cprep45 */

                    {
                        /* cprep46: OBJ depth cues, OAM queue, and IWRAM sprite cull */
                        static u8 iw46[0x4000u];
                        static const u8 kSubOam[11] = {
                            0u, 0u, 0u, 0u, 0u,           /* (0, 0) -> visible */
                            0u, (u8)-100, 0u, 0u, 0u,     /* (-100, 0) -> culled (x < -64) */
                            0xFFu
                        };
                        u32 sl46 = 0x02009E70u, bld46 = 0x0200A220u, act46 = 0x02006000u;
                        memset(ngEwram, 0, sizeof(ngEwram));
                        memset(iw46, 0, sizeof(iw46));
                        ngEwram[(sl46 + 0x20u) - 0x02000000u] = (u8)(bld46 & 0xFFu);
                        ngEwram[(sl46 + 0x21u) - 0x02000000u] = (u8)((bld46 >> 8) & 0xFFu);
                        ngEwram[(sl46 + 0x22u) - 0x02000000u] = (u8)((bld46 >> 16) & 0xFFu);
                        ngEwram[(sl46 + 0x23u) - 0x02000000u] = (u8)((bld46 >> 24) & 0xFFu);
                        ngEwram[(act46 + 2u) - 0x02000000u] = 0x20u;

                        RomGbaSpriteObjSetBlendMode(ngEwram, act46, sl46, 10u, 4u);
                        assert((ngEwram[(act46 + 0x31u) - 0x02000000u] & 0x0Cu) == 4u);
                        assert(ngEwram[(bld46 + 1u) - 0x02000000u] == 0x3Fu &&
                               ngEwram[(bld46 + 2u) - 0x02000000u] == 10u &&
                               ngEwram[(bld46 + 3u) - 0x02000000u] == 6u);
                        RomGbaSpriteObjSetSemiTransparent(ngEwram, act46);
                        assert((ngEwram[(act46 + 0x31u) - 0x02000000u] & 0x0Cu) == 4u);

                        RomGbaOamQueueReset(iw46);
                        assert(RomGbaOamQueuePush(iw46, 0x11u, 0x22u, 0x33u, 0x44u) == 1u);
                        assert(iw46[0x3260u] == 0x11u && iw46[0x3264u] == 0x22u && iw46[0x2038u] == 1u);

                        /* Cull boundary checks: X in [-64, 305), Y in [-32, 193) */
                        assert(RomGbaIwramSpriteCullPoint(-64, -32, 0) == 1u);
                        assert(RomGbaIwramSpriteCullPoint(-65, 0, 0) == 0u);
                        assert(RomGbaIwramSpriteCullPoint(304, 192, 0) == 1u);
                        assert(RomGbaIwramSpriteCullPoint(305, 0, 0) == 0u);
                        assert(RomGbaIwramSpriteCullPoint(0, -33, 0) == 0u);
                        assert(RomGbaIwramSpriteCullPoint(0, 193, 0) == 0u);
                        assert(RomGbaIwramSpriteCullSubOamMask(kSubOam, 4u, 0, 0, 0, 0u, 0u) == 0x80000000u);
                    } /* cprep46 */

                    {
                        /* cprep31d: real Lark (0x080BE34C..0x080BE884) & Walla (0x080BE888..0x080BEB66) */
                        struct RomGbaVirusC31dCbs v31d;
                        u32 larkAct = 0x02006900u;
                        u32 wallaAct = 0x02006A00u;
                        u32 objList = 0x02006B00u;
                        FILE *rf31d;

                        memset(&v31d, 0, sizeof(v31d));
                        memset(ngEwram + 0x6900u, 0, 0x300u);

                        /* 1) Lark: type routine increments [actor+0x89] toward [actor+0x88] */
                        ngEwram[(larkAct + 8u) - 0x02000000u] = 4u;
                        ngEwram[(larkAct + 0x88u) - 0x02000000u] = 240u;
                        ngEwram[(larkAct + 0x89u) - 0x02000000u] = 239u;
                        assert(RomGbaLarkTypeRoutine(ngEwram, larkAct, &v31d) == 0x080BE3FEu);
                        assert(ngEwram[(larkAct + 0x89u) - 0x02000000u] == 240u);
                        RomGbaLarkUpdate(ngEwram, larkAct, &v31d);

                        /* Lark decision enters state 8 when cooldown met, row!=2, no sibling attacking */
                        ngEwram[(larkAct + 0x12u) - 0x02000000u] = 5u;
                        ngEwram[(larkAct + 0x13u) - 0x02000000u] = 1u;
                        ngEwram[(larkAct + 0x2Au) - 0x02000000u] = 0xFFu;
                        ngEwram[(larkAct + 0x2Bu) - 0x02000000u] = 0xFFu;
                        RomGbaLarkDecision(ngEwram, larkAct, objList, &v31d);
                        assert(ngEwram[(larkAct + 9u) - 0x02000000u] == 8u &&
                               ngEwram[(larkAct + 0x0Au) - 0x02000000u] == 4u &&
                               ngEwram[(larkAct + 0x60u) - 0x02000000u] == 1u);

                        /* Lark State 7 slide step */
                        ngEwram[(larkAct + 0x0Au) - 0x02000000u] = 4u;
                        ngEwram[(larkAct + 0x20u) - 0x02000000u] = 1u;
                        ngEwram[(larkAct + 0x14u) - 0x02000000u] = 4u;
                        ngEwram[(larkAct + 0x15u) - 0x02000000u] = 1u;
                        RomGbaLarkState7Slide(ngEwram, larkAct, &v31d);
                        assert(ngEwram[(larkAct + 0x12u) - 0x02000000u] == 4u &&
                               ngEwram[(larkAct + 9u) - 0x02000000u] == 6u);

                        RomGbaLarkResetHeldChip(ngEwram, larkAct);
                        assert(ngEwram[(larkAct + 0x2Au) - 0x02000000u] == 0xFFu);

                        /* 2) Walla: type routine + Recovery held chip (0x6E) + State 7 signed timer wrap */
                        ngEwram[(wallaAct + 8u) - 0x02000000u] = 4u;
                        assert(RomGbaWallaTypeRoutine(ngEwram, wallaAct, &v31d) == 0x080BE8FEu);
                        RomGbaWallaUpdate(ngEwram, wallaAct, &v31d);
                        ngEwram[(wallaAct + 0x2Au) - 0x02000000u] = 0x6Eu;
                        ngEwram[(wallaAct + 0x24u) - 0x02000000u] = 50u;
                        ngEwram[(wallaAct + 0x26u) - 0x02000000u] = 100u;
                        ngEwram[(wallaAct + 0x22u) - 0x02000000u] = 59u;
                        assert(RomGbaWallaCheckHeldChip(ngEwram, wallaAct, &v31d) == 1u);
                        assert(ngEwram[(wallaAct + 0x2Au) - 0x02000000u] == 0xFFu);
                        RomGbaWallaResetHeldChip(ngEwram, wallaAct);

                        /* Walla State 7 sub 4: timer 0 -> -1 exits to state 6 */
                        ngEwram[(wallaAct + 9u) - 0x02000000u] = 7u;
                        ngEwram[(wallaAct + 0x0Au) - 0x02000000u] = 4u;
                        ngEwram[(wallaAct + 0x20u) - 0x02000000u] = 0u;
                        RomGbaWallaState7Attack(ngEwram, wallaAct, &v31d);
                        assert(ngEwram[(wallaAct + 9u) - 0x02000000u] == 6u &&
                               ngEwram[(wallaAct + 0x20u) - 0x02000000u] == 0xFFu);

                        /* 3) ROM-byte verification of Lark & Walla copied tables */
                        rf31d = fopen("../roms/bn4_rs_us.gba", "rb");
                        if (rf31d != NULL) {
                            static const u8 kLarkCd[6]    = { 0xF0, 0xDC, 0xC8, 0xB4, 0xA0, 0xA0 };
                            static const u8 kLarkDur[12]  = { 0x50, 0x43, 0x39, 0x32, 0x2C, 0x28, 0x30, 0x28, 0x22, 0x1E, 0x1A, 0x18 };
                            static const u8 kLarkDmg[6]   = { 0x14, 0x32, 0x50, 0x78, 0xA0, 0xC8 };
                            static const u8 kLarkParam[6] = { 0x00, 0x00, 0x01, 0x01, 0x02, 0x02 };
                            static const u8 kWallaDmg[6]  = { 0x14, 0x32, 0x50, 0x78, 0xA0, 0xC8 };
                            u8 rbuf[12];
                            assert(fseek(rf31d, 0x0BE3F8L, SEEK_SET) == 0 && fread(rbuf, 1, 6, rf31d) == 6 && memcmp(rbuf, kLarkCd, 6) == 0);
                            assert(fseek(rf31d, 0x0BE77CL, SEEK_SET) == 0 && fread(rbuf, 1, 12, rf31d) == 12 && memcmp(rbuf, kLarkDur, 12) == 0);
                            assert(fseek(rf31d, 0x0BE86CL, SEEK_SET) == 0 && fread(rbuf, 1, 6, rf31d) == 6 && memcmp(rbuf, kLarkDmg, 6) == 0);
                            assert(fseek(rf31d, 0x0BE860L, SEEK_SET) == 0 && fread(rbuf, 1, 6, rf31d) == 6 && memcmp(rbuf, kLarkParam, 6) == 0);
                            assert(fseek(rf31d, 0x0BEB40L, SEEK_SET) == 0 && fread(rbuf, 1, 6, rf31d) == 6 && memcmp(rbuf, kWallaDmg, 6) == 0);
                            fclose(rf31d);
                        }
                    } /* cprep31d */

                }
            }
        }
    }

    {
        /* cprep47: per-scene 3DS stereo depth classification (isolated EWRAM image) */
        static u8 ew47[0x40000];
        struct RomGbaSceneDepth d;
        u32 sl47 = 0x02009E70u;
        u32 disp47 = 0x0200B150u;
        memset(ew47 + (0x0200A7E0u - 0x02000000u), 0, 4u);
        memset(ew47 + (disp47 - 0x02000000u), 0, 0x20u);
        ew47[(sl47 + 8u) - 0x02000000u] = (u8)(disp47 & 0xFFu);
        ew47[(sl47 + 9u) - 0x02000000u] = (u8)((disp47 >> 8) & 0xFFu);
        ew47[(sl47 + 10u) - 0x02000000u] = (u8)((disp47 >> 16) & 0xFFu);
        ew47[(sl47 + 11u) - 0x02000000u] = (u8)((disp47 >> 24) & 0xFFu);

        /* 1) Unknown / zeroed BGnCNT -> safe flat screen-plane default */
        assert(RomGbaSceneDepthClassify(ew47, &d) == ROM_SCENE_UNKNOWN);
        assert(d.bgDepth[0] == 0u && d.bgDepth[1] == 0u && d.bgDepth[2] == 0u && d.bgDepth[3] == 0u);
        assert(d.objDepth[0] == 0u && d.objDepth[3] == 0u);

        /* 2) Overworld (MainSub 0x04, preset 4, DISPCNT 0x1F40) */
        ew47[0x0200A7E0u - 0x02000000u] = 0x04u;
        ew47[disp47 - 0x02000000u] = 0x40u; ew47[disp47 + 1u - 0x02000000u] = 0x1Fu;
        RomGbaSetBgPreset(ew47, sl47, 4u);
        assert(RomGbaSceneDepthClassify(ew47, &d) == ROM_SCENE_OVERWORLD);
        assert(d.bgRole[0] == ROM_DEPTH_ROLE_HUD && d.bgDepth[0] == 0u);
        assert(d.bgRole[1] == ROM_DEPTH_ROLE_MID_FLOOR && d.bgDepth[1] == 3u);
        assert(d.bgRole[2] == ROM_DEPTH_ROLE_FG_OVERLAY && d.bgDepth[2] == 1u);
        assert(d.bgRole[3] == ROM_DEPTH_ROLE_FG_OVERLAY && d.bgDepth[3] == 1u);
        assert(d.objDepth[2] == 2u && d.objDepth[3] == 2u);

        /* 3) Battle (MainSub 0x08, preset 0x13) */
        ew47[0x0200A7E0u - 0x02000000u] = 0x08u;
        RomGbaSceneSetupMapLeaveBg(ew47, sl47);
        assert(RomGbaSceneDepthClassify(ew47, &d) == ROM_SCENE_BATTLE);
        assert(d.bgRole[0] == ROM_DEPTH_ROLE_HUD && d.bgRole[1] == ROM_DEPTH_ROLE_BACKDROP &&
               d.bgRole[2] == ROM_DEPTH_ROLE_MID_FLOOR && d.bgDepth[2] == 3u &&
               d.bgRole[3] == ROM_DEPTH_ROLE_FG_OVERLAY && d.bgDepth[3] == 1u);

        /* 4) PET Main (MainSub 0x0C, preset 0x0B) */
        ew47[0x0200A7E0u - 0x02000000u] = 0x0Cu;
        RomGbaSceneSetupPetMainBg(ew47, sl47);
        assert(RomGbaSceneDepthClassify(ew47, &d) == ROM_SCENE_PET_MAIN && d.bgRole[3] == ROM_DEPTH_ROLE_OFF);

        /* 5) Jack-In (MainSub 0x10, preset 0x0F) */
        ew47[0x0200A7E0u - 0x02000000u] = 0x10u;
        RomGbaSetBgPreset(ew47, sl47, 0x0Fu);
        assert(RomGbaSceneDepthClassify(ew47, &d) == ROM_SCENE_JACK_IN && d.bgDepth[3] == 4u);

        /* 6) Continue (MainSub 0x00, preset 0x0D) */
        ew47[0x0200A7E0u - 0x02000000u] = 0x00u;
        RomGbaSceneSetupContinueBg(ew47, sl47);
        assert(RomGbaSceneDepthClassify(ew47, &d) == ROM_SCENE_CONTINUE && d.bgDepth[3] == 1u);

        /* 7) Boot (MainSub 0x14, preset 0x10) -> flat */
        ew47[0x0200A7E0u - 0x02000000u] = 0x14u;
        RomGbaSceneSetupBootBg(ew47, sl47, 0u);
        assert(RomGbaSceneDepthClassify(ew47, &d) == ROM_SCENE_BOOT && d.bgDepth[1] == 0u);

        /* 8) Title (MainSub 0x18, preset 0x11) */
        ew47[0x0200A7E0u - 0x02000000u] = 0x18u;
        RomGbaSceneSetupTitleBg(ew47, sl47);
        assert(RomGbaSceneDepthClassify(ew47, &d) == ROM_SCENE_TITLE && d.bgRole[1] == ROM_DEPTH_ROLE_BACKDROP);

        /* 9) PET Submenu (MainSub 0x1C, preset 0x12) */
        ew47[0x0200A7E0u - 0x02000000u] = 0x1Cu;
        RomGbaSceneSetupPetSubmenuBg(ew47, sl47);
        assert(RomGbaSceneDepthClassify(ew47, &d) == ROM_SCENE_PET_SUBMENU && d.bgDepth[1] == 3u);

        /* 10) Bracket (MainSub 0x24) */
        ew47[0x0200A7E0u - 0x02000000u] = 0x24u;
        assert(RomGbaSceneDepthClassify(ew47, &d) == ROM_SCENE_BRACKET && d.bgDepth[1] == 3u);

        /* 11) Unknown MainSub (0x38) -> safe flat default */
        ew47[0x0200A7E0u - 0x02000000u] = 0x38u;
        assert(RomGbaSceneDepthClassify(ew47, &d) == ROM_SCENE_UNKNOWN && d.bgDepth[1] == 0u && d.objDepth[2] == 0u);
    } /* cprep47 */


    {
        /* cprep31e: Gaia (0x080BB158), Kilby (0x080BC3FC), Weather (0x080BCA20) */
        static u8 ew31e[0x40000];
        struct RomGbaVirusC31eCbs v31e;
        u32 bs = 0x02007000u, gAct = 0x02007100u, kAct = 0x02007200u, wAct = 0x02007300u;
        FILE *rf31e;

        memset(&v31e, 0, sizeof(v31e));
        memset(ew31e + 0x7000u, 0, 0x400u);

        /* 1) Gaia */
        ew31e[(gAct + 8u) - 0x02000000u] = 4u;
        assert(RomGbaGaiaTypeRoutine(ew31e, gAct, &v31e) == 0x080BB1D6u);
        RomGbaGaiaUpdate(ew31e, gAct, &v31e);
        ew31e[(gAct + 0x89u) - 0x02000000u] = 4u;
        ew31e[(gAct + 0x2Au) - 0x02000000u] = 0xFFu; ew31e[(gAct + 0x2Bu) - 0x02000000u] = 0xFFu;
        RomGbaGaiaDecision(ew31e, gAct, bs, &v31e);
        assert(ew31e[(gAct + 9u) - 0x02000000u] == 8u && ew31e[(gAct + 0x89u) - 0x02000000u] == 0u);
        RomGbaGaiaState8Attack(ew31e, gAct, NULL, 0u, &v31e);
        RomGbaGaiaResetHeldChip(ew31e, gAct);
        assert(ew31e[(gAct + 9u) - 0x02000000u] == 7u);
        RomGbaGaiaState7Wait(ew31e, gAct, NULL, 0u, &v31e);
        RomGbaGaiaState2Death(ew31e, gAct, &v31e);

        /* 2) Kilby */
        ew31e[(kAct + 8u) - 0x02000000u] = 4u;
        assert(RomGbaKilbyTypeRoutine(ew31e, kAct, &v31e) == 0x080BC478u);
        RomGbaKilbyUpdate(ew31e, kAct, &v31e);
        RomGbaKilbyRollMoveCount(ew31e, kAct, NULL, 0u, &v31e);
        assert(ew31e[(kAct + 0x88u) - 0x02000000u] == 3u);
        ew31e[(kAct + 0x89u) - 0x02000000u] = 3u;
        RomGbaKilbyDecision(ew31e, kAct, bs, &v31e);
        assert(ew31e[(kAct + 9u) - 0x02000000u] == 9u);
        RomGbaKilbyDecelStep(ew31e, kAct);
        RomGbaKilbyState7Wait(ew31e, kAct);
        RomGbaKilbyState8Slide(ew31e, kAct, NULL, 0u, &v31e);
        RomGbaKilbyState9Attack(ew31e, kAct, NULL, 0u, &v31e);

        /* 3) Weather */
        ew31e[(wAct + 8u) - 0x02000000u] = 4u;
        assert(RomGbaWeatherTypeRoutine(ew31e, wAct, &v31e) == 0x080BCAA4u);
        RomGbaWeatherUpdate(ew31e, wAct, &v31e);
        ew31e[(wAct + 0x89u) - 0x02000000u] = 2u;
        RomGbaWeatherDecision(ew31e, wAct, bs, &v31e);
        assert(ew31e[(wAct + 0x81u) - 0x02000000u] == 8u);
        RomGbaWeatherState7Ascend(ew31e, wAct, &v31e);
        RomGbaWeatherState9Attack(ew31e, wAct, NULL, 0u, &v31e);

        /* 4) ROM-byte verification of Gaia, Kilby, Weather tables */
        rf31e = fopen("../roms/bn4_rs_us.gba", "rb");
        if (rf31e != NULL) {
            static const u8 kGaiaWait[6]  = { 0x32, 0x32, 0x28, 0x28, 0x1E, 0x1E };
            static const u8 kGaiaDmg[6]   = { 0x14, 0x28, 0x46, 0x64, 0x96, 0xC8 };
            static const u8 kKilbyBase[6] = { 3, 3, 3, 3, 2, 2 };
            static const u8 kKilbyDur[6]  = { 0x14, 0x14, 0x10, 0x10, 0x0D, 0x0A };
            static const u8 kKilbyDmg[6]  = { 0x1E, 0x32, 0x46, 0x64, 0x96, 0xC8 };
            static const u8 kWeathHov[6]  = { 0x3C, 0x36, 0x30, 0x2A, 0x26, 0x20 };
            static const u8 kWeathDmg[6]  = { 0x14, 0x28, 0x50, 0x78, 0xA0, 0xC8 };
            u8 rbuf[6];
            assert(fseek(rf31e, 0x0BB424L, SEEK_SET) == 0 && fread(rbuf, 1, 6, rf31e) == 6 && memcmp(rbuf, kGaiaWait, 6) == 0);
            assert(fseek(rf31e, 0x0BB594L, SEEK_SET) == 0 && fread(rbuf, 1, 6, rf31e) == 6 && memcmp(rbuf, kGaiaDmg, 6) == 0);
            assert(fseek(rf31e, 0x0BC5B8L, SEEK_SET) == 0 && fread(rbuf, 1, 6, rf31e) == 6 && memcmp(rbuf, kKilbyBase, 6) == 0);
            assert(fseek(rf31e, 0x0BC778L, SEEK_SET) == 0 && fread(rbuf, 1, 6, rf31e) == 6 && memcmp(rbuf, kKilbyDur, 6) == 0);
            assert(fseek(rf31e, 0x0BC97CL, SEEK_SET) == 0 && fread(rbuf, 1, 6, rf31e) == 6 && memcmp(rbuf, kKilbyDmg, 6) == 0);
            assert(fseek(rf31e, 0x0BCEE8L, SEEK_SET) == 0 && fread(rbuf, 1, 6, rf31e) == 6 && memcmp(rbuf, kWeathHov, 6) == 0);
            assert(fseek(rf31e, 0x0BD034L, SEEK_SET) == 0 && fread(rbuf, 1, 6, rf31e) == 6 && memcmp(rbuf, kWeathDmg, 6) == 0);
            fclose(rf31e);
        }
    } /* cprep31e */


    {
        /* cprep33e: BurnerMan (0x080BD9C0) & ColdMan (0x080C9AEC) in core_navi_boss4_rom.c */
        static u8 ew33e[0x40000];
        struct RomGbaNaviBoss4Cbs b4;
        u32 bmAct = 0x02007400u, cmAct = 0x02007500u;
        FILE *rf33e;

        memset(&b4, 0, sizeof(b4));
        memset(ew33e + 0x7400u, 0, 0x200u);

        /* 1) BurnerMan */
        ew33e[(bmAct + 8u) - 0x02000000u] = 4u;
        assert(RomGbaBurnerManTypeRoutine(ew33e, bmAct, &b4) == 0x080BDA98u);
        RomGbaBurnerManUpdate(ew33e, bmAct, 0u, NULL, 0u, &b4);
        RomGbaBurnerManState0Appear(ew33e, bmAct, &b4);
        RomGbaBurnerManState3Flinch(ew33e, bmAct, &b4);
        ew33e[(bmAct + 0x78u + 8u) - 0x02000000u] = 3u;
        RomGbaBurnerManDecision(ew33e, bmAct, &b4);
        assert(ew33e[(bmAct + 0x78u) - 0x02000000u] == 8u);
        RomGbaBurnerManState7Wait(ew33e, bmAct);
        RomGbaBurnerManState8Teleport(ew33e, bmAct, NULL, 0u, &b4);
        RomGbaBurnerManState9Flamethrower(ew33e, bmAct, NULL, 0u, &b4);
        RomGbaBurnerManState10Dash(ew33e, bmAct, NULL, 0u, &b4);

        /* 2) ColdMan */
        ew33e[(cmAct + 8u) - 0x02000000u] = 4u;
        assert(RomGbaColdManTypeRoutine(ew33e, cmAct, &b4) == 0x080C9B78u);
        RomGbaColdManUpdate(ew33e, cmAct, &b4);
        RomGbaColdManResetCollision(ew33e, cmAct, &b4);
        assert(RomGbaColdManPackCubePanels(0u, &b4) == 0x00152535u);
        ew33e[(cmAct + 0x78u + 8u) - 0x02000000u] = 3u;
        RomGbaColdManDecision(ew33e, cmAct, &b4);
        assert(ew33e[(cmAct + 0x78u + 1u) - 0x02000000u] == 4u);
        RomGbaColdManState7Wait(ew33e, cmAct);
        RomGbaColdManState8Teleport(ew33e, cmAct, NULL, 0u, &b4);
        RomGbaColdManState9JumpSlam(ew33e, cmAct, &b4);
        RomGbaColdManState10IceBreath(ew33e, cmAct, NULL, 0u, &b4);
        RomGbaColdManState11SpawnIceCubes(ew33e, cmAct, NULL, 0u, &b4);
        RomGbaColdManState12KickIceCube(ew33e, cmAct, &b4);

        /* 3) ROM-byte verification of BurnerMan & ColdMan tables */
        rf33e = fopen("../roms/bn4_rs_us.gba", "rb");
        if (rf33e != NULL) {
            static const u8 kBmWait[4]  = { 0x2D, 0x23, 0x19, 0x0F };
            static const u8 kBmFlame[4] = { 0x28, 0x50, 0x78, 0xC8 };
            static const u8 kBmDash[8]  = { 0x3C,0x00, 0x78,0x00, 0xB4,0x00, 0x2C,0x01 };
            static const u8 kCmWait[4]  = { 0x23, 0x1E, 0x19, 0x14 };
            static const u8 kCmBrth[4]  = { 0x1E, 0x50, 0x64, 0x96 };
            static const u8 kCmCube[4]  = { 0x32, 0x64, 0x96, 0xC8 };
            u8 rbuf[8];
            assert(fseek(rf33e, 0x0BDEACL, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf33e) == 4 && memcmp(rbuf, kBmWait, 4) == 0);
            assert(fseek(rf33e, 0x0BDF60L, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf33e) == 4 && memcmp(rbuf, kBmFlame, 4) == 0);
            assert(fseek(rf33e, 0x0BE048L, SEEK_SET) == 0 && fread(rbuf, 1, 8, rf33e) == 8 && memcmp(rbuf, kBmDash, 8) == 0);
            assert(fseek(rf33e, 0x0C9FC4L, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf33e) == 4 && memcmp(rbuf, kCmWait, 4) == 0);
            assert(fseek(rf33e, 0x0CA2D8L, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf33e) == 4 && memcmp(rbuf, kCmBrth, 4) == 0);
            assert(fseek(rf33e, 0x0CA350L, SEEK_SET) == 0 && fread(rbuf, 1, 4, rf33e) == 4 && memcmp(rbuf, kCmCube, 4) == 0);
            fclose(rf33e);
        }
    } /* cprep33e */

    { /* cprep33f: KendoMan & VideoMan (core_navi_boss5_rom.c) */
        static u8 ew33f[0x40000];
        struct RomGbaNaviBoss5Cbs cbs;
        u32 ka = 0x02006000u, va = 0x02006200u;
        u8 tc = 0u, tr = 0u;
        FILE *rf;

        memset(ew33f, 0, sizeof(ew33f));
        memset(&cbs, 0, sizeof(cbs));

        /* 1) KendoMan type routine (RS vs BM) + Init sets state=4 */
        assert(RomGbaKendoManTypeRoutine(ew33f, ka, 0u, &cbs) == 0x080C1B78u);
        assert(RomGbaKendoManTypeRoutine(ew33f, ka, 1u, &cbs) == 0x080C1B84u);
        RomGbaKendoManInit(ew33f, ka, 0u, &cbs);
        assert(ew33f[(ka + 8u) - 0x02000000u] == 4u);
        assert(RomGbaKendoManTypeRoutine(ew33f, ka, 0u, &cbs) == 0x080C1BCEu);

        /* KendoMan Decision -> State 9 (Counter stance) + queues slide (ai+1=4) */
        RomGbaKendoManDecision(ew33f, ka, &cbs);
        assert(ew33f[(ka + 9u) - 0x02000000u] == 9u &&
               ew33f[(ka + 0x79u) - 0x02000000u] == 4u &&
               ew33f[(ka + 0x80u) - 0x02000000u] == 1u);

        /* KendoMan State 11 Men-Strike step: sub 0 init sets timer 8 -> 7 */
        ew33f[(ka + 9u) - 0x02000000u] = 0x0Bu;
        ew33f[(ka + 0x0Au) - 0x02000000u] = 0u;
        ew33f[(ka + 0x0Bu) - 0x02000000u] = 0u;
        RomGbaKendoManState11MenStrike(ew33f, ka, &cbs);
        assert(ew33f[(ka + 0x0Bu) - 0x02000000u] == 1u &&
               ew33f[(ka + 0x20u) - 0x02000000u] == 7u);

        /* KendoMan State 7 wait: 0 -> -1 transitions to state 6 */
        ew33f[(ka + 9u) - 0x02000000u] = 7u;
        ew33f[(ka + 0x20u) - 0x02000000u] = 0u;
        RomGbaKendoManState7Wait(ew33f, ka);
        assert(ew33f[(ka + 9u) - 0x02000000u] == 6u);

        /* 2) VideoMan type routine (RS vs BM) + Init sets state=4 */
        assert(RomGbaVideoManTypeRoutine(ew33f, va, 0u, &cbs) == 0x080C2AC0u);
        assert(RomGbaVideoManTypeRoutine(ew33f, va, 1u, &cbs) == 0x080C2ACCu);
        RomGbaVideoManInit(ew33f, va, 0u, &cbs);
        assert(ew33f[(va + 8u) - 0x02000000u] == 4u);

        /* VideoMan State 10 (FastForward) sub 0x10 sets [actor+0x60]=1 & [actor+0x70]=1 */
        ew33f[(va + 9u) - 0x02000000u] = 0x0Au;
        ew33f[(va + 0x0Au) - 0x02000000u] = 0x10u;
        RomGbaVideoManState10_11TapeMode(ew33f, va, &cbs);
        assert(ew33f[(va + 0x60u) - 0x02000000u] == 1u &&
               ew33f[(va + 0x70u) - 0x02000000u] == 1u &&
               ew33f[(va + 9u) - 0x02000000u] == 6u);

        /* VideoMan PickLaserTarget clamping */
        RomGbaVideoManPickLaserTarget(1u, 1u, 1u, 1u, &tc, &tr);
        assert(tc == 1u && tr == 1u);
        RomGbaVideoManPickLaserTarget(0u, 0u, 6u, 3u, &tc, &tr);
        assert(tc == 5u && tr == 2u);

        /* VideoMan State 3 flinch clears FF/RW flags */
        ew33f[(va + 0x64u) - 0x02000000u] = 1u;
        ew33f[(va + 0x0Au) - 0x02000000u] = 0u;
        RomGbaVideoManState3Flinch(ew33f, va, &cbs);
        assert(ew33f[(va + 0x60u) - 0x02000000u] == 0u &&
               ew33f[(va + 0x64u) - 0x02000000u] == 0u);

        /* 3) ROM-byte verification of copied tier tables */
        rf = fopen("../roms/bn4_rs_us.gba", "rb");
        if (rf != NULL) {
            static const u8 kExpKendoCounter[4] = { 20u, 40u, 60u, 100u };
            static const u8 kExpKendoMen[4] = { 40u, 80u, 120u, 200u };
            static const u8 kExpKendoCount[4] = { 9u, 11u, 13u, 15u };
            static const u8 kExpKendoClone[4] = { 20u, 30u, 40u, 50u };
            static const u8 kExpVideoRewind[4] = { 12u, 10u, 8u, 6u };
            static const u8 kExpVideoTele[4] = { 36u, 32u, 28u, 24u };
            static const u8 kExpVideoLaser[4] = { 20u, 30u, 40u, 50u };
            u8 rb[4];
            assert(fseek(rf, 0x0C2294L, SEEK_SET) == 0 && fread(rb, 1, 4, rf) == 4 && memcmp(rb, kExpKendoCounter, 4) == 0);
            assert(fseek(rf, 0x0C2384L, SEEK_SET) == 0 && fread(rb, 1, 4, rf) == 4 && memcmp(rb, kExpKendoMen, 4) == 0);
            assert(fseek(rf, 0x0C2594L, SEEK_SET) == 0 && fread(rb, 1, 4, rf) == 4 && memcmp(rb, kExpKendoCount, 4) == 0);
            assert(fseek(rf, 0x0C2618L, SEEK_SET) == 0 && fread(rb, 1, 4, rf) == 4 && memcmp(rb, kExpKendoClone, 4) == 0);
            assert(fseek(rf, 0x0C2E28L, SEEK_SET) == 0 && fread(rb, 1, 4, rf) == 4 && memcmp(rb, kExpVideoRewind, 4) == 0);
            assert(fseek(rf, 0x0C2F04L, SEEK_SET) == 0 && fread(rb, 1, 4, rf) == 4 && memcmp(rb, kExpVideoTele, 4) == 0);
            assert(fseek(rf, 0x0C2FE4L, SEEK_SET) == 0 && fread(rb, 1, 4, rf) == 4 && memcmp(rb, kExpVideoLaser, 4) == 0);
            fclose(rf);
        }
    } /* cprep33f */

    { /* cprep33g: ShadeMan & LaserMan (core_navi_boss6_rom.c) */
        static u8 ew33g[0x40000];
        struct RomGbaNaviBoss6Cbs cbs;
        u32 sa = 0x02006000u, la = 0x02006200u, coll = 0x02006400u;
        FILE *rf;

        memset(ew33g, 0, sizeof(ew33g));
        memset(&cbs, 0, sizeof(cbs));

        /* 1) ShadeMan type routine (RS vs BM) + Init sets state=4 */
        assert(RomGbaShadeManTypeRoutine(ew33g, sa, 0u, &cbs) == 0x080B40ECu);
        assert(RomGbaShadeManTypeRoutine(ew33g, sa, 1u, &cbs) == 0x080B40F8u);
        RomGbaShadeManInit(ew33g, sa, &cbs);
        assert(ew33g[(sa + 8u) - 0x02000000u] == 4u);
        assert(RomGbaShadeManTypeRoutine(ew33g, sa, 0u, &cbs) == 0x080B414Au);

        /* ShadeMan HitReactCheck: tier 0 hit -> State 11 Vanish; tier 3 hit >=10 -> State 12 BatSwarm */
        ew33g[(sa + 0x54u) - 0x02000000u] = (u8)(coll & 0xFFu);
        ew33g[(sa + 0x55u) - 0x02000000u] = (u8)((coll >> 8) & 0xFFu);
        ew33g[(sa + 0x56u) - 0x02000000u] = (u8)((coll >> 16) & 0xFFu);
        ew33g[(sa + 0x57u) - 0x02000000u] = (u8)((coll >> 24) & 0xFFu);
        ew33g[(coll + 0x28u) - 0x02000000u] = 20u;
        RomGbaShadeManHitReactCheck(ew33g, sa, &cbs);
        assert(ew33g[(sa + 9u) - 0x02000000u] == 0x0Bu);
        ew33g[(sa + 4u) - 0x02000000u] = 3u;
        RomGbaShadeManHitReactCheck(ew33g, sa, &cbs);
        assert(ew33g[(sa + 9u) - 0x02000000u] == 0x0Cu);

        /* ShadeMan State 10 BatAttack sub 0 sets timer 0x23 & anim 3 */
        ew33g[(sa + 0x0Au) - 0x02000000u] = 0u;
        RomGbaShadeManState10BatAttack(ew33g, sa, &cbs);
        assert(ew33g[(sa + 0x0Au) - 0x02000000u] == 4u &&
               ew33g[(sa + 0x20u) - 0x02000000u] == 0x23u &&
               ew33g[(sa + 0x10u) - 0x02000000u] == 3u);

        /* 2) LaserMan type routine (RS vs BM) + Init sets state=4 */
        assert(RomGbaLaserManTypeRoutine(ew33g, la, 0u, &cbs) == 0x080BFB10u);
        assert(RomGbaLaserManTypeRoutine(ew33g, la, 1u, &cbs) == 0x080BFB1Cu);
        RomGbaLaserManInit(ew33g, la, 0u, &cbs);
        assert(ew33g[(la + 8u) - 0x02000000u] == 4u);

        /* LaserMan State 12 SkyLaserCharge sub 0x0C at timer=5 sets [actor+0x64]=0x0168 (tier 0) */
        ew33g[(la + 4u) - 0x02000000u] = 0u;
        ew33g[(la + 0x0Au) - 0x02000000u] = 0x0Cu;
        ew33g[(la + 0x20u) - 0x02000000u] = 5u;
        RomGbaLaserManState12SkyLaserCharge(ew33g, la, &cbs);
        assert(ew33g[(la + 0x64u) - 0x02000000u] == 0x68u &&
               ew33g[(la + 0x65u) - 0x02000000u] == 0x01u);

        /* 3) ROM-byte verification of ShadeMan & LaserMan copied tier tables */
        rf = fopen("../roms/bn4_rs_us.gba", "rb");
        if (rf != NULL) {
            static const u8 kExpShadeFollow[4] = { 6u, 10u, 12u, 14u };
            static const u8 kExpShadeClaw[4] = { 20u, 60u, 100u, 200u };
            static const u8 kExpShadeBatCnt[4] = { 2u, 3u, 3u, 3u };
            static const u8 kExpLaserHeal[4] = { 10u, 8u, 6u, 4u };
            static const u8 kExpLaserDmg[4] = { 50u, 100u, 150u, 200u };
            static const u8 kExpLaserSky[8] = { 0x68u, 0x01u, 0xE0u, 0x01u, 0x58u, 0x02u, 0xD0u, 0x02u };
            u8 rb[8];
            assert(fseek(rf, 0x0B42B8L, SEEK_SET) == 0 && fread(rb, 1, 4, rf) == 4 && memcmp(rb, kExpShadeFollow, 4) == 0);
            assert(fseek(rf, 0x0B4A68L, SEEK_SET) == 0 && fread(rb, 1, 4, rf) == 4 && memcmp(rb, kExpShadeClaw, 4) == 0);
            assert(fseek(rf, 0x0B4BF0L, SEEK_SET) == 0 && fread(rb, 1, 4, rf) == 4 && memcmp(rb, kExpShadeBatCnt, 4) == 0);
            assert(fseek(rf, 0x0BFC6CL, SEEK_SET) == 0 && fread(rb, 1, 4, rf) == 4 && memcmp(rb, kExpLaserHeal, 4) == 0);
            assert(fseek(rf, 0x0BFCDCL, SEEK_SET) == 0 && fread(rb, 1, 4, rf) == 4 && memcmp(rb, kExpLaserDmg, 4) == 0);
            assert(fseek(rf, 0x0C03D8L, SEEK_SET) == 0 && fread(rb, 1, 8, rf) == 8 && memcmp(rb, kExpLaserSky, 8) == 0);
            fclose(rf);
        }
    } /* cprep33g */

    { /* cprep33h: Bass V1 / Omega / XX (core_navi_bass_rom.c) */
        static u8 ew33h[0x40000];
        struct RomGbaNaviBassCbs cbs;
        u32 ba = 0x02006000u;
        FILE *rf;

        memset(ew33h, 0, sizeof(ew33h));
        memset(&cbs, 0, sizeof(cbs));

        /* 1) Type routine (RS vs BM) + Init sets state=4 & aura timer=10 */
        assert(RomGbaBassTypeRoutine(ew33h, ba, 0u, &cbs) == 0x080C46B8u);
        assert(RomGbaBassTypeRoutine(ew33h, ba, 1u, &cbs) == 0x080C46C4u);
        RomGbaBassInit(ew33h, ba, 0u, &cbs);
        assert(ew33h[(ba + 8u) - 0x02000000u] == 4u &&
               ew33h[(ba + 0x74u) - 0x02000000u] == 0x0Au);
        assert(RomGbaBassTypeRoutine(ew33h, ba, 0u, &cbs) == 0x080C4730u);

        /* 2) Bass XX (tier 1) AuraTick decrements [actor+0x74] when state != 0 */
        ew33h[(ba + 4u) - 0x02000000u] = 1u;
        ew33h[(ba + 9u) - 0x02000000u] = 6u;
        RomGbaBassAuraTick(ew33h, ba, &cbs);
        assert(ew33h[(ba + 0x74u) - 0x02000000u] == 9u);

        /* 3) EaseStep & BusterRake State 9 sub 4 loads shot count (tier 1 = 30) */
        assert(RomGbaBassEaseStep(6u, 6u) == 0u);
        assert(RomGbaBassEaseStep(6u, 1u) == (0x00010000u - ((3u << 16) / 36u)));
        ew33h[(ba + 0x0Au) - 0x02000000u] = 4u;
        ew33h[(ba + 0x20u) - 0x02000000u] = 1u;
        RomGbaBassState9BusterRake(ew33h, ba, &cbs);
        assert(ew33h[(ba + 0x22u) - 0x02000000u] == 30u &&
               ew33h[(ba + 0x0Au) - 0x02000000u] == 8u);

        /* 4) ROM-byte verification of Bass V1 / Omega / XX tables against ../roms/bn4_rs_us.gba */
        rf = fopen("../roms/bn4_rs_us.gba", "rb");
        if (rf != NULL) {
            static const u8 kExpRakeDmg[8]     = { 0x64,0x00, 0x2C,0x01, 0x2C,0x01, 0xC8,0x00 };
            static const u8 kExpOverloadDmg[8] = { 0xC8,0x00, 0x58,0x02, 0x58,0x02, 0x90,0x01 };
            static const u8 kExpBladeDmg[8]    = { 0x64,0x00, 0x2C,0x01, 0x2C,0x01, 0xC8,0x00 };
            static const u8 kExpEarthDmg[8]    = { 0x2C,0x01, 0x84,0x03, 0x84,0x03, 0x58,0x02 };
            static const u8 kExpTeleFrames[4]  = { 16u, 12u, 12u, 12u };
            static const u8 kExpTeleWait[4]    = { 20u, 10u, 10u, 15u };
            static const u8 kExpRakeShots[4]   = { 18u, 30u, 30u, 22u };
            static const u8 kExpRakeDelay[4]   = { 10u, 6u, 6u, 8u };
            u8 rb[8];
            assert(fseek(rf, 0x0C4B38L, SEEK_SET) == 0 && fread(rb, 1, 8, rf) == 8 && memcmp(rb, kExpRakeDmg, 8) == 0);
            assert(fseek(rf, 0x0C4CECL, SEEK_SET) == 0 && fread(rb, 1, 8, rf) == 8 && memcmp(rb, kExpOverloadDmg, 8) == 0);
            assert(fseek(rf, 0x0C4D6CL, SEEK_SET) == 0 && fread(rb, 1, 8, rf) == 8 && memcmp(rb, kExpBladeDmg, 8) == 0);
            assert(fseek(rf, 0x0C53D0L, SEEK_SET) == 0 && fread(rb, 1, 8, rf) == 8 && memcmp(rb, kExpEarthDmg, 8) == 0);
            assert(fseek(rf, 0x0C4FC0L, SEEK_SET) == 0 && fread(rb, 1, 4, rf) == 4 && memcmp(rb, kExpTeleFrames, 4) == 0);
            assert(fseek(rf, 0x0C5014L, SEEK_SET) == 0 && fread(rb, 1, 4, rf) == 4 && memcmp(rb, kExpTeleWait, 4) == 0);
            assert(fseek(rf, 0x0C50C0L, SEEK_SET) == 0 && fread(rb, 1, 4, rf) == 4 && memcmp(rb, kExpRakeShots, 4) == 0);
            assert(fseek(rf, 0x0C5108L, SEEK_SET) == 0 && fread(rb, 1, 4, rf) == 4 && memcmp(rb, kExpRakeDelay, 4) == 0);
            fclose(rf);
        }
    } /* cprep33h */

    { /* cprep48: EWRAM forms of map-script ops 04/06/1E/1F/20/21 */
        static u8 ew48[0x40000];
        struct RomEventFlags oldFlags;
        struct RomMapScriptMemView mv;
        u32 base = 0x02008100u; /* non-0x02000000 base */
        u32 listAddr = 0x02009000u;
        u8 op1E[4] = { 0x1Eu, 3u, 0x10u, 0x00u };
        u8 op1F[4] = { 0x1Fu, 3u, 0x10u, 0x00u };
        u8 op04[8] = { 0x04u, 3u, 0x10u, 0x00u, 0x44u, 0x33u, 0x22u, 0x08u };
        u8 op06[8] = { 0x06u, 3u, 0x10u, 0x00u, 0x88u, 0x77u, 0x66u, 0x08u };
        u8 op20[5], op21[5];
        u32 pcOld, pcNew, rOld, rNew;

        memset(ew48, 0, sizeof(ew48));
        memset(&oldFlags, 0, sizeof(oldFlags));
        memset(&mv, 0, sizeof(mv));
        mv.ewram = ew48;
        mv.eventFlags = &oldFlags;

        /* 1) Parity with old forms on in-bounds range (count=3, first=0x10) */
        pcOld = 0x08001000u; pcNew = 0x08001000u;
        rOld = RomMsOp1E_SetFlagRange(op1E, &oldFlags, &pcOld);
        rNew = RomGbaMsOp1E_SetFlagRange(op1E, ew48, base, &pcNew);
        assert(rOld == rNew && pcOld == pcNew && pcNew == 0x08001004u);
        assert(RomEventFlagTest(&oldFlags, 0x10u) == RomGbaEventFlagTest(ew48, base, 0x10u));
        assert(RomEventFlagTest(&oldFlags, 0x12u) == RomGbaEventFlagTest(ew48, base, 0x12u));

        pcOld = 0x08001000u; pcNew = 0x08001000u;
        rOld = RomMsOp04_JumpIfFlagRangeAllSet(op04, &oldFlags, &pcOld);
        rNew = RomGbaMsOp04_JumpIfFlagRangeAllSet(op04, ew48, base, &pcNew);
        assert(rOld == rNew && pcOld == pcNew && pcNew == 0x08223344u);

        pcOld = 0x08001000u; pcNew = 0x08001000u;
        rOld = RomMsOp06_JumpIfFlagRangeNotAllSet(op06, &oldFlags, &pcOld);
        rNew = RomGbaMsOp06_JumpIfFlagRangeNotAllSet(op06, ew48, base, &pcNew);
        assert(rOld == rNew && pcOld == pcNew && pcNew == 0x08001008u);

        pcOld = 0x08001000u; pcNew = 0x08001000u;
        rOld = RomMsOp1F_ClearFlagRange(op1F, &oldFlags, &pcOld);
        rNew = RomGbaMsOp1F_ClearFlagRange(op1F, ew48, base, &pcNew);
        assert(rOld == rNew && pcOld == pcNew);
        assert(RomGbaEventFlagTest(ew48, base, 0x11u) == 0u);

        pcOld = 0x08001000u; pcNew = 0x08001000u;
        rOld = RomMsOp06_JumpIfFlagRangeNotAllSet(op06, &oldFlags, &pcOld);
        rNew = RomGbaMsOp06_JumpIfFlagRangeNotAllSet(op06, ew48, base, &pcNew);
        assert(rOld == rNew && pcOld == pcNew && pcNew == 0x08667788u);

        /* 2) List ops 20/21 parity + negative terminator + id >= 0x1F00 */
        op20[0] = 0x20u; op21[0] = 0x21u;
        op20[1] = op21[1] = (u8)(listAddr & 0xFFu);
        op20[2] = op21[2] = (u8)((listAddr >> 8) & 0xFFu);
        op20[3] = op21[3] = (u8)((listAddr >> 16) & 0xFFu);
        op20[4] = op21[4] = (u8)((listAddr >> 24) & 0xFFu);
        /* List: { 0x0025, 0x1F05, -1 } */
        ew48[(listAddr + 0u) - 0x02000000u] = 0x25u; ew48[(listAddr + 1u) - 0x02000000u] = 0x00u;
        ew48[(listAddr + 2u) - 0x02000000u] = 0x05u; ew48[(listAddr + 3u) - 0x02000000u] = 0x1Fu;
        ew48[(listAddr + 4u) - 0x02000000u] = 0xFFu; ew48[(listAddr + 5u) - 0x02000000u] = 0xFFu;
        pcNew = 0x08002000u;
        assert(RomGbaMsOp20_SetFlagList(op20, ew48, base, &mv, &pcNew) == 1u && pcNew == 0x08002005u);
        assert(RomGbaEventFlagTest(ew48, base, 0x0025u) == 1u);
        assert(RomGbaEventFlagTest(ew48, base, 0x1F05u) == 1u);
        pcNew = 0x08002000u;
        assert(RomGbaMsOp21_ClearFlagList(op21, ew48, base, &mv, &pcNew) == 1u && pcNew == 0x08002005u);
        assert(RomGbaEventFlagTest(ew48, base, 0x0025u) == 0u);
        assert(RomGbaEventFlagTest(ew48, base, 0x1F05u) == 0u);

        /* 3) EWRAM-only edge cases: count == 0 (1 pass) & flag >= 0x1F00 */
        op1E[1] = 0u; op1E[2] = 0x20u; op1E[3] = 0x1Fu; /* count=0, first=0x1F20 */
        op04[1] = 0u; op04[2] = 0x20u; op04[3] = 0x1Fu;
        op1F[1] = 0u; op1F[2] = 0x20u; op1F[3] = 0x1Fu;
        pcNew = 0x08003000u;
        assert(RomGbaMsOp1E_SetFlagRange(op1E, ew48, base, &pcNew) == 1u);
        assert(RomGbaEventFlagTest(ew48, base, 0x1F20u) == 1u);
        assert(RomGbaEventFlagTest(ew48, base, 0x1F21u) == 0u);
        /* With count==0 and flag SET: do-while gets setCount=1 != orig(0) -> returns 0 (no jump) */
        pcNew = 0x08003000u;
        assert(RomGbaMsOp04_JumpIfFlagRangeAllSet(op04, ew48, base, &pcNew) == 1u && pcNew == 0x08003008u);
        pcNew = 0x08003000u;
        assert(RomGbaMsOp1F_ClearFlagRange(op1F, ew48, base, &pcNew) == 1u);
        assert(RomGbaEventFlagTest(ew48, base, 0x1F20u) == 0u);
        /* With count==0 and flag CLEAR: do-while gets setCount=0 == orig(0) -> returns 1 (jumps) */
        pcNew = 0x08003000u;
        assert(RomGbaMsOp04_JumpIfFlagRangeAllSet(op04, ew48, base, &pcNew) == 1u && pcNew == 0x08223344u);

        /* Negative count direct check on underlying range helper (1 pass) */
        RomGbaEventFlagSetRange(ew48, base, 0x1F30u, -5);
        assert(RomGbaEventFlagTest(ew48, base, 0x1F30u) == 1u);
        assert(RomGbaEventFlagTest(ew48, base, 0x1F31u) == 0u);
        RomGbaEventFlagClearRange(ew48, base, 0x1F30u, -5);
        assert(RomGbaEventFlagTest(ew48, base, 0x1F30u) == 0u);
    } /* cprep48 */

    { /* cprep31f: MagTect, Elemperor, CirKill (core_virus_ai_rom.c) */
        static u8 ew31f[0x40000];
        struct RomGbaVirusC31fCbs cbs;
        u32 ma = 0x02006000u, ea = 0x02006200u, ca = 0x02006400u, ol = 0x02006600u;
        FILE *rf;

        memset(ew31f, 0, sizeof(ew31f));
        memset(&cbs, 0, sizeof(cbs));

        /* 1) MagTect: type routine (RS vs BM), Init, Shake */
        assert(RomGbaMagTectTypeRoutine(ew31f, ma, 0u, &cbs) == 0x080BEB8Cu);
        assert(RomGbaMagTectTypeRoutine(ew31f, ma, 1u, &cbs) == 0x080BEB98u);
        RomGbaMagTectInit(ew31f, ma, 0u, &cbs);
        assert(ew31f[(ma + 8u) - 0x02000000u] == 4u);
        RomGbaMagTectShake(ew31f, ma, &cbs);
        assert(ew31f[(ma + 0x64u) - 0x02000000u] == 1u);

        /* 2) Elemperor: type routine, Init, DetectPanelElem, State7Wait -> State 9 */
        assert(RomGbaElemperorTypeRoutine(ew31f, ea, 0u, &cbs) == 0x080C27B4u);
        assert(RomGbaElemperorTypeRoutine(ew31f, ea, 1u, &cbs) == 0x080C27C0u);
        RomGbaElemperorInit(ew31f, ea, 0u, &cbs);
        assert(ew31f[(ea + 8u) - 0x02000000u] == 4u);
        assert(RomGbaElemperorDetectPanelElem(0x0400u) == 1u);
        assert(RomGbaElemperorDetectPanelElem(0x0200u) == 5u);
        RomGbaElemperorState7Wait(ew31f, ea, 0x0800u);
        assert(ew31f[(ea + 9u) - 0x02000000u] == 9u && ew31f[(ea + 0x60u) - 0x02000000u] == 2u);

        /* 3) CirKill: type routine, Init, Decision -> State 7 Slide */
        assert(RomGbaCirKillTypeRoutine(ew31f, ca, 0u, &cbs) == 0x080BD0B8u);
        assert(RomGbaCirKillTypeRoutine(ew31f, ca, 1u, &cbs) == 0x080BD0C4u);
        RomGbaCirKillInit(ew31f, ca, 0u, &cbs);
        assert(ew31f[(ca + 8u) - 0x02000000u] == 4u);
        ew31f[(ca + 0x12u) - 0x02000000u] = 5u;
        ew31f[(ca + 0x13u) - 0x02000000u] = 1u;
        RomGbaCirKillDecision(ew31f, ca, ol, &cbs);
        assert(ew31f[(ca + 9u) - 0x02000000u] == 7u && ew31f[(ca + 0x15u) - 0x02000000u] == 2u);

        /* 4) ROM-byte verification of copied tier tables */
        rf = fopen("../roms/bn4_rs_us.gba", "rb");
        if (rf != NULL) {
            static const u8 kExpMagWait[6] = { 30u, 26u, 22u, 18u, 14u, 10u };
            static const u8 kExpMagDmg[6]  = { 30u, 50u, 80u, 120u, 160u, 200u };
            static const u8 kExpElmHeal[6] = { 12u, 9u, 7u, 5u, 4u, 3u };
            static const u8 kExpElmWait[6] = { 80u, 70u, 60u, 50u, 40u, 30u };
            static const u8 kExpElmDmg[6]  = { 30u, 60u, 90u, 120u, 160u, 200u };
            static const u8 kExpCirStep[6] = { 40u, 40u, 32u, 32u, 26u, 26u };
            static const u8 kExpCirDmg[6]  = { 30u, 60u, 90u, 130u, 180u, 250u };
            u8 rb[6];
            assert(fseek(rf, 0x0BEE64L, SEEK_SET) == 0 && fread(rb, 1, 6, rf) == 6 && memcmp(rb, kExpMagWait, 6) == 0);
            assert(fseek(rf, 0x0BEFE4L, SEEK_SET) == 0 && fread(rb, 1, 6, rf) == 6 && memcmp(rb, kExpMagDmg, 6) == 0);
            assert(fseek(rf, 0x0C2898L, SEEK_SET) == 0 && fread(rb, 1, 6, rf) == 6 && memcmp(rb, kExpElmHeal, 6) == 0);
            assert(fseek(rf, 0x0C2A2CL, SEEK_SET) == 0 && fread(rb, 1, 6, rf) == 6 && memcmp(rb, kExpElmWait, 6) == 0);
            assert(fseek(rf, 0x0C2A32L, SEEK_SET) == 0 && fread(rb, 1, 6, rf) == 6 && memcmp(rb, kExpElmDmg, 6) == 0);
            assert(fseek(rf, 0x0BD2ECL, SEEK_SET) == 0 && fread(rb, 1, 6, rf) == 6 && memcmp(rb, kExpCirStep, 6) == 0);
            assert(fseek(rf, 0x0BD448L, SEEK_SET) == 0 && fread(rb, 1, 6, rf) == 6 && memcmp(rb, kExpCirDmg, 6) == 0);
            fclose(rf);
        }
    } /* cprep31f */

    { /* cprep33i: HealNavi 1, NormalNavi, HealNavi 2 (core_navi_generic_rom.c) */
        static u8 ew33i[0x40000];
        struct RomGbaNaviGenericCbs cbs;
        u32 h1 = 0x02006000u, nn = 0x02006200u, h2 = 0x02006400u;
        FILE *rf;

        memset(ew33i, 0, sizeof(ew33i));
        memset(&cbs, 0, sizeof(cbs));

        /* 1) HealNavi 1: RS vs BM, Init, Decision */
        assert(RomGbaHealNavi1TypeRoutine(ew33i, h1, 0u, &cbs) == 0x080C3FD8u);
        assert(RomGbaHealNavi1TypeRoutine(ew33i, h1, 1u, &cbs) == 0x080C3FE4u);
        RomGbaHealNavi1Init(ew33i, h1, 0u, &cbs);
        assert(ew33i[(h1 + 8u) - 0x02000000u] == 4u);
        RomGbaHealNavi1Decision(ew33i, h1, &cbs);
        assert(ew33i[(h1 + 0x78u) - 0x02000000u] == 4u && ew33i[(h1 + 0x81u) - 0x02000000u] == 1u);

        /* 2) NormalNavi: RS vs BM, Init, State 9 Buster */
        assert(RomGbaNormalNaviTypeRoutine(ew33i, nn, 0u, &cbs) == 0x080B5000u);
        assert(RomGbaNormalNaviTypeRoutine(ew33i, nn, 1u, &cbs) == 0x080B500Cu);
        RomGbaNormalNaviInit(ew33i, nn, &cbs);
        assert(ew33i[(nn + 8u) - 0x02000000u] == 4u);
        RomGbaNormalNaviState9Buster(ew33i, nn, &cbs);
        assert(ew33i[(nn + 0x10u) - 0x02000000u] == 8u && ew33i[(nn + 0x20u) - 0x02000000u] == 0x0Fu);

        /* 3) HealNavi 2: RS vs BM, Init, State 11 Summon */
        assert(RomGbaHealNavi2TypeRoutine(ew33i, h2, 0u, &cbs) == 0x080BB650u);
        assert(RomGbaHealNavi2TypeRoutine(ew33i, h2, 1u, &cbs) == 0x080BB65Cu);
        RomGbaHealNavi2Init(ew33i, h2, 0u, &cbs);
        assert(ew33i[(h2 + 8u) - 0x02000000u] == 4u);
        ew33i[(h2 + 0x0Au) - 0x02000000u] = 4u;
        ew33i[(h2 + 0x20u) - 0x02000000u] = 0u;
        RomGbaHealNavi2State11Summon(ew33i, h2, &cbs);
        assert(ew33i[(h2 + 0x68u) - 0x02000000u] == 1u && ew33i[(h2 + 0x0Au) - 0x02000000u] == 8u);

        /* 4) ROM-byte verification of copied tier tables */
        rf = fopen("../roms/bn4_rs_us.gba", "rb");
        if (rf != NULL) {
            static const u8 kExpH1Tele[4]  = { 40u, 30u, 25u, 20u };
            static const u8 kExpH1Sword[8] = { 0x14,0x00, 0x32,0x00, 0x64,0x00, 0x96,0x00 };
            static const u8 kExpNnWait[4]  = { 45u, 20u, 15u, 60u };
            static const u8 kExpNnDmg[4]   = { 20u, 60u, 100u, 10u };
            static const u8 kExpH2Wait7[4] = { 35u, 50u, 50u, 45u };
            static const u8 kExpH2Sum[12]  = { 7,0x13,0x25, 7,0x13,0x25, 8,0x14,0x26, 9,0x15,0x27 };
            u8 rb[12];
            assert(fseek(rf, 0x0C42F8L, SEEK_SET) == 0 && fread(rb, 1, 4, rf) == 4 && memcmp(rb, kExpH1Tele, 4) == 0);
            assert(fseek(rf, 0x0C44A4L, SEEK_SET) == 0 && fread(rb, 1, 8, rf) == 8 && memcmp(rb, kExpH1Sword, 8) == 0);
            assert(fseek(rf, 0x0B585CL, SEEK_SET) == 0 && fread(rb, 1, 4, rf) == 4 && memcmp(rb, kExpNnWait, 4) == 0);
            assert(fseek(rf, 0x0B5924L, SEEK_SET) == 0 && fread(rb, 1, 4, rf) == 4 && memcmp(rb, kExpNnDmg, 4) == 0);
            assert(fseek(rf, 0x0BBAD0L, SEEK_SET) == 0 && fread(rb, 1, 4, rf) == 4 && memcmp(rb, kExpH2Wait7, 4) == 0);
            assert(fseek(rf, 0x0BC064L, SEEK_SET) == 0 && fread(rb, 1, 12, rf) == 12 && memcmp(rb, kExpH2Sum, 12) == 0);
            fclose(rf);
        }
    } /* cprep33i */

    { /* cprep33j: NavShado (0xDC..0xDD) and NavBlack (0xDE..0xDF) */
        static u8 ew33j[0x40000];
        struct DarkTestCtx {
            u32 last_dispatch;
            u32 last_table;
            u32 status_bits;
            u32 rng_val;
            u32 last_buster_dmg;
            u32 last_buster_speed;
            u32 last_sword_r4;
            u32 last_sword_dmg;
            u32 last_bomb_dmg;
            u32 last_bomb_x;
            u32 last_sfx;
            u8  last_spr_id;
            u8  last_pal;
        } ctx;
        struct RomGbaNaviDarkCbs cbs;
        u32 ns = 0x02035000u;
        u32 nb = 0x02035200u;
        FILE *rf;

        memset(ew33j, 0, sizeof(ew33j));
        memset(&ctx, 0, sizeof(ctx));
        memset(&cbs, 0, sizeof(cbs));

        /* Minimal inline callback helpers via static trampolines aren't allowed inside block;
         * use pure state/dispatch/table tests + ROM-byte checks with NULL-safe cbs. */
        cbs.ctx = &ctx;

        /* 1) NavShado type routine dispatch (RS vs BM +0x0C) and Init */
        assert(RomGbaNavShadoTypeRoutine(ew33j, ns, 0u, &cbs) == 0x080C629Cu);
        assert(RomGbaNavShadoTypeRoutine(ew33j, ns, 1u, &cbs) == 0x080C62A8u);
        RomGbaNavShadoInit(ew33j, ns, &cbs);
        assert(ew33j[(ns + 8u) - 0x02000000u] == 4u);
        assert(RomGbaNavShadoTypeRoutine(ew33j, ns, 0u, &cbs) == 0x080C62EEu);
        assert(RomGbaNavShadoTypeRoutine(ew33j, ns, 1u, &cbs) == 0x080C62FAu);

        /* 2) NavShado Decision (fixed RNG=0): moves=0 -> sub=4, moves=1; moves=3 & atk=0 -> State 9 Buster */
        ew33j[(ns + 0x78u + 9u) - 0x02000000u] = 0u;
        RomGbaNavShadoDecision(ew33j, ns, &cbs);
        assert(ew33j[(ns + 0x78u + 0u) - 0x02000000u] == 4u &&
               ew33j[(ns + 0x78u + 9u) - 0x02000000u] == 1u);
        ew33j[(ns + 0x78u + 0u) - 0x02000000u] = 0u;
        ew33j[(ns + 0x78u + 9u) - 0x02000000u] = 3u;
        ew33j[(ns + 0x78u + 8u) - 0x02000000u] = 0u;
        RomGbaNavShadoDecision(ew33j, ns, &cbs);
        assert(ew33j[(ns + 9u) - 0x02000000u] == 9u &&
               ew33j[(ns + 0x78u + 8u) - 0x02000000u] == 1u &&
               ew33j[(ns + 0x78u + 9u) - 0x02000000u] == 0u);

        /* 3) NavShado State 9 Buster step: first tick sets anim=8, timer=15, sub1=4;
         * timer=0 fires buster & sets tier-1 (V2/Omega, [actor+4]=3) recovery=10, sub=4 */
        ew33j[(ns + 4u) - 0x02000000u] = 3u;
        ew33j[(ns + 0x0Au) - 0x02000000u] = 0u;
        ew33j[(ns + 0x0Bu) - 0x02000000u] = 0u;
        RomGbaNavShadoState9Buster(ew33j, ns, &cbs);
        assert(ew33j[(ns + 0x10u) - 0x02000000u] == 8u &&
               ew33j[(ns + 0x20u) - 0x02000000u] == 15u &&
               ew33j[(ns + 0x0Bu) - 0x02000000u] == 4u);
        ew33j[(ns + 0x20u) - 0x02000000u] = 0u;
        RomGbaNavShadoState9Buster(ew33j, ns, &cbs);
        assert(ew33j[(ns + 0x20u) - 0x02000000u] == 10u &&
               ew33j[(ns + 0x0Au) - 0x02000000u] == 4u);

        /* 4) NavBlack type routine dispatch (RS vs BM +0x0C) and Init */
        assert(RomGbaNavBlackTypeRoutine(ew33j, nb, 0u, &cbs) == 0x080C6874u);
        assert(RomGbaNavBlackTypeRoutine(ew33j, nb, 1u, &cbs) == 0x080C6880u);
        RomGbaNavBlackInit(ew33j, nb, 0u, &cbs);
        assert(ew33j[(nb + 8u) - 0x02000000u] == 4u);
        assert(RomGbaNavBlackTypeRoutine(ew33j, nb, 0u, &cbs) == 0x080C68CAu);
        assert(RomGbaNavBlackTypeRoutine(ew33j, nb, 1u, &cbs) == 0x080C68D6u);

        /* 5) NavBlack Decision: moves=5 & atk=0 -> State 10 Bomb, atk increments by 1 (ROM quirk) */
        ew33j[(nb + 0x78u + 0u) - 0x02000000u] = 0u;
        ew33j[(nb + 0x78u + 1u) - 0x02000000u] = 0u;
        ew33j[(nb + 0x78u + 9u) - 0x02000000u] = 5u;
        ew33j[(nb + 0x78u + 8u) - 0x02000000u] = 0u;
        RomGbaNavBlackDecision(ew33j, nb, &cbs);
        assert(ew33j[(nb + 9u) - 0x02000000u] == 0x0Au &&
               ew33j[(nb + 0x78u + 8u) - 0x02000000u] == 1u &&
               ew33j[(nb + 0x78u + 9u) - 0x02000000u] == 0u);

        /* 6) NavBlack State 10 Bomb sub=0x0C: first tick sets anim=4, sub1=4, timer=1 */
        ew33j[(nb + 0x0Au) - 0x02000000u] = 0x0Cu;
        ew33j[(nb + 0x0Bu) - 0x02000000u] = 0u;
        RomGbaNavBlackState10Bomb(ew33j, nb, &cbs);
        assert(ew33j[(nb + 0x10u) - 0x02000000u] == 4u &&
               ew33j[(nb + 0x0Bu) - 0x02000000u] == 4u &&
               ew33j[(nb + 0x20u) - 0x02000000u] == 1u);

        /* 7) ROM-byte verification of NavShado & NavBlack per-tier tables against ../roms/bn4_rs_us.gba */
        rf = fopen("../roms/bn4_rs_us.gba", "rb");
        if (rf != NULL) {
            static const u8 kExpShadoTele[2]   = { 50u, 40u };
            static const u8 kExpShadoHold[2]   = { 2u, 2u };
            static const u8 kExpShadoSpd[2]    = { 3u, 4u };
            static const u8 kExpShadoDmg[2]    = { 100u, 200u };
            static const u8 kExpShadoRecov[2]  = { 30u, 10u };
            static const u8 kExpBlackTele[2]   = { 40u, 30u };
            u8 rb[2];
            assert(fseek(rf, 0x0C6578L, SEEK_SET) == 0 && fread(rb, 1, 2, rf) == 2 && memcmp(rb, kExpShadoTele, 2) == 0);
            assert(fseek(rf, 0x0C6628L, SEEK_SET) == 0 && fread(rb, 1, 2, rf) == 2 && memcmp(rb, kExpShadoHold, 2) == 0);
            assert(fseek(rf, 0x0C6630L, SEEK_SET) == 0 && fread(rb, 1, 2, rf) == 2 && memcmp(rb, kExpShadoSpd, 2) == 0);
            assert(fseek(rf, 0x0C6638L, SEEK_SET) == 0 && fread(rb, 1, 2, rf) == 2 && memcmp(rb, kExpShadoDmg, 2) == 0);
            assert(fseek(rf, 0x0C6640L, SEEK_SET) == 0 && fread(rb, 1, 2, rf) == 2 && memcmp(rb, kExpShadoRecov, 2) == 0);
            assert(fseek(rf, 0x0C67D4L, SEEK_SET) == 0 && fread(rb, 1, 2, rf) == 2 && memcmp(rb, kExpShadoDmg, 2) == 0);
            assert(fseek(rf, 0x0C6B3CL, SEEK_SET) == 0 && fread(rb, 1, 2, rf) == 2 && memcmp(rb, kExpBlackTele, 2) == 0);
            assert(fseek(rf, 0x0C6CE8L, SEEK_SET) == 0 && fread(rb, 1, 2, rf) == 2 && memcmp(rb, kExpShadoDmg, 2) == 0);
            assert(fseek(rf, 0x0C6E9CL, SEEK_SET) == 0 && fread(rb, 1, 2, rf) == 2 && memcmp(rb, kExpShadoDmg, 2) == 0);
            fclose(rf);
        }
    } /* cprep33j */

    { /* cprep49: [[actor+0x58]+0x44] vs AI record 0x02035B20 disagreement tests */
        static u8 ew49[0x40000];
        u32 sl49  = 0x02030000u;
        u32 bs49  = 0x02030100u;
        u32 act49 = 0x02030200u;
        u32 col49 = 0x02030300u;
        u32 aux49 = 0x02030400u;
        struct RomGbaMegaManApplyHitCbs cbs49;
        u32 dimObj49 = 0x02031234u;
        u8 tfx49 = 0u;

        memset(ew49, 0, sizeof(ew49));
        memset(&cbs49, 0, sizeof(cbs49));
        /* Wire sl->battleState ([sl+0x18]), actor->coll, actor->aux */
        ew49[(sl49 + 0x18u) - 0x02000000u] = (u8)(bs49 & 0xFFu);
        ew49[(sl49 + 0x19u) - 0x02000000u] = (u8)((bs49 >> 8) & 0xFFu);
        ew49[(sl49 + 0x1Au) - 0x02000000u] = (u8)((bs49 >> 16) & 0xFFu);
        ew49[(sl49 + 0x1Bu) - 0x02000000u] = (u8)((bs49 >> 24) & 0xFFu);
        ew49[(act49 + 0x54u) - 0x02000000u] = (u8)(col49 & 0xFFu);
        ew49[(act49 + 0x55u) - 0x02000000u] = (u8)((col49 >> 8) & 0xFFu);
        ew49[(act49 + 0x56u) - 0x02000000u] = (u8)((col49 >> 16) & 0xFFu);
        ew49[(act49 + 0x57u) - 0x02000000u] = (u8)((col49 >> 24) & 0xFFu);
        ew49[(act49 + 0x58u) - 0x02000000u] = (u8)(aux49 & 0xFFu);
        ew49[(act49 + 0x59u) - 0x02000000u] = (u8)((aux49 >> 8) & 0xFFu);
        ew49[(act49 + 0x5Au) - 0x02000000u] = (u8)((aux49 >> 16) & 0xFFu);
        ew49[(act49 + 0x5Bu) - 0x02000000u] = (u8)((aux49 >> 24) & 0xFFu);

        /* 1) RomGbaBattleCheckSoulUniteReq: AI record has 0x1000 set, [aux+0x44] has 0 -> must return 0 & not write 0x0F */
        ew49[(0x02035B20u + 1u) - 0x02000000u] = 0x10u;
        ew49[(aux49 + 0x45u) - 0x02000000u] = 0x00u;
        ew49[(aux49 + 0x10u) - 0x02000000u] = 0x00u;
        assert(RomGbaBattleCheckSoulUniteReq(ew49, act49) == 0u);
        assert(ew49[(aux49 + 0x10u) - 0x02000000u] == 0x00u);

        /* Flip: AI record has 0, [aux+0x44] has 0x1000 -> must return 1 & write 0x0F to [aux+0x10] */
        ew49[(0x02035B20u + 1u) - 0x02000000u] = 0x00u;
        ew49[(aux49 + 0x45u) - 0x02000000u] = 0x10u;
        assert(RomGbaBattleCheckSoulUniteReq(ew49, act49) == 1u);
        assert(ew49[(aux49 + 0x10u) - 0x02000000u] == 0x0Fu);

        /* 2) RomGbaBattleMegaManTimeStopStep: AI record has 0x800, [aux+0x44] has 0 -> must NOT clear AI record */
        ew49[(bs49 + 0x0Fu) - 0x02000000u] = 0x46u;
        ew49[(0x02035B20u + 1u) - 0x02000000u] = 0x08u;
        ew49[(aux49 + 0x45u) - 0x02000000u] = 0x00u;
        RomGbaBattleMegaManTimeStopStep(ew49, sl49, act49, &cbs49.timeStop, &dimObj49);
        assert(ew49[(0x02035B20u + 1u) - 0x02000000u] == 0x08u);

        /* Flip: [aux+0x44] has 0x800 -> must clear [aux+0x44] bit 0x800, leave AI record untouched */
        ew49[(aux49 + 0x45u) - 0x02000000u] = 0x08u;
        RomGbaBattleMegaManTimeStopStep(ew49, sl49, act49, &cbs49.timeStop, &dimObj49);
        assert(ew49[(aux49 + 0x45u) - 0x02000000u] == 0x00u);
        assert(ew49[(0x02035B20u + 1u) - 0x02000000u] == 0x08u);

        /* 3) RomGbaBattleMegaManApplyHit: DarkSoul auto-save sets [aux+0x44] |= 0x1000, NOT AI record */
        ew49[(0x02035B20u + 1u) - 0x02000000u] = 0x00u;
        ew49[(aux49 + 0x45u) - 0x02000000u] = 0x00u;
        ew49[(act49 + 0x24u) - 0x02000000u] = 1u;
        ew49[(col49 + 0x28u) - 0x02000000u] = 10u;
        cbs49.checkDarkSoulAutoFn = test_cprep23_ret_one_cb;
        assert(RomGbaBattleMegaManApplyHit(ew49, sl49, act49, 0x08000000u, &cbs49, &tfx49, &dimObj49) == 0u);
        assert((ew49[(aux49 + 0x45u) - 0x02000000u] & 0x10u) == 0x10u);
        assert((ew49[(0x02035B20u + 1u) - 0x02000000u] & 0x10u) == 0x00u);
    } /* cprep49 */

    { /* cprep47b: live-frame shadow verification for Battle (RS frame 1600) and Lan's room (RS frame 1400) */
        static u8 ew47b[0x40000];
        struct RomGbaSceneDepth d;
        u32 disp = 0x0200B150u;
        memset(ew47b, 0, sizeof(ew47b));

        /* 1) Battle forced RS frame 1600: DISPCNT=7F60; BG0..3CNT = 1C08 1D03 1E02 1F08 */
        ew47b[0x0200A7E0u - 0x02000000u] = 0x08u;
        ew47b[(disp + 0u) - 0x02000000u] = 0x60u; ew47b[(disp + 1u) - 0x02000000u] = 0x7Fu;
        ew47b[(disp + 4u) - 0x02000000u] = 0x08u; ew47b[(disp + 5u) - 0x02000000u] = 0x1Cu;
        ew47b[(disp + 6u) - 0x02000000u] = 0x03u; ew47b[(disp + 7u) - 0x02000000u] = 0x1Du;
        ew47b[(disp + 8u) - 0x02000000u] = 0x02u; ew47b[(disp + 9u) - 0x02000000u] = 0x1Eu;
        ew47b[(disp + 10u) - 0x02000000u] = 0x08u; ew47b[(disp + 11u) - 0x02000000u] = 0x1Fu;
        assert(RomGbaSceneDepthClassify(ew47b, &d) == ROM_SCENE_BATTLE);
        assert(d.bgRole[0] == ROM_DEPTH_ROLE_HUD       && d.bgDepth[0] == 0u);
        assert(d.bgRole[1] == ROM_DEPTH_ROLE_BACKDROP  && d.bgDepth[1] == 4u);
        assert(d.bgRole[2] == ROM_DEPTH_ROLE_MID_FLOOR && d.bgDepth[2] == 3u);
        assert(d.bgRole[3] == ROM_DEPTH_ROLE_HUD       && d.bgDepth[3] == 0u);
        assert(d.objDepth[2] < d.bgDepth[2] && d.objDepth[3] <= d.bgDepth[2]);

        /* 2) Lan's room RS frame 1400: DISPCNT=1740; BG0..3CNT = 3C08 3D83 3E82 3F8D */
        ew47b[0x0200A7E0u - 0x02000000u] = 0x04u;
        ew47b[(disp + 0u) - 0x02000000u] = 0x40u; ew47b[(disp + 1u) - 0x02000000u] = 0x17u;
        ew47b[(disp + 4u) - 0x02000000u] = 0x08u; ew47b[(disp + 5u) - 0x02000000u] = 0x3Cu;
        ew47b[(disp + 6u) - 0x02000000u] = 0x83u; ew47b[(disp + 7u) - 0x02000000u] = 0x3Du;
        ew47b[(disp + 8u) - 0x02000000u] = 0x82u; ew47b[(disp + 9u) - 0x02000000u] = 0x3Eu;
        ew47b[(disp + 10u) - 0x02000000u] = 0x8Du; ew47b[(disp + 11u) - 0x02000000u] = 0x3Fu;
        assert(RomGbaSceneDepthClassify(ew47b, &d) == ROM_SCENE_OVERWORLD);
        assert(d.bgRole[0] == ROM_DEPTH_ROLE_HUD        && d.bgDepth[0] == 0u);
        assert(d.bgRole[1] == ROM_DEPTH_ROLE_MID_FLOOR  && d.bgDepth[1] == 3u);
        assert(d.bgRole[2] == ROM_DEPTH_ROLE_FG_OVERLAY && d.bgDepth[2] == 1u);
        assert(d.bgRole[3] == ROM_DEPTH_ROLE_OFF        && d.bgDepth[3] == 0u);
        /* Lan (OAM prio 2/3) sits strictly between foreground BG2 (1) and floor BG1 (3) */
        assert(d.bgDepth[2] < d.objDepth[2] && d.objDepth[2] < d.bgDepth[1]);
        assert(d.bgDepth[2] < d.objDepth[3] && d.objDepth[3] < d.bgDepth[1]);
    } /* cprep47b */

    { /* cprep31g: Moloko (T1=0x07), Dharma (T1=0x15), Trumpy (T1=0x21) */
        static u8 ew31g[0x40000];
        struct RomGbaVirus31gCbs cbs;
        u32 mol = 0x02035000u;
        u32 dha = 0x02035200u;
        u32 tru = 0x02035400u;
        FILE *rf;

        memset(ew31g, 0, sizeof(ew31g));
        memset(&cbs, 0, sizeof(cbs));

        /* 1) Moloko: RS/BM dispatch, Init shield HP (tier 2 -> 8), Decision -> State 7 Charge */
        ew31g[(mol + 4u) - 0x02000000u] = 2u;
        assert(RomGbaMolokoTypeRoutine(ew31g, mol, 0u, &cbs) == 0x080B5CB8u);
        assert(RomGbaMolokoTypeRoutine(ew31g, mol, 1u, &cbs) == 0x080B5CC4u);
        RomGbaMolokoInit(ew31g, mol, 0u, &cbs);
        assert(ew31g[(mol + 8u) - 0x02000000u] == 4u && ew31g[(mol + 0x60u) - 0x02000000u] == 8u);
        RomGbaMolokoState6Decision(ew31g, mol);
        assert(ew31g[(mol + 9u) - 0x02000000u] == 7u);
        RomGbaMolokoState7Charge(ew31g, mol, &cbs);
        assert(ew31g[(mol + 0x20u) - 0x02000000u] == 0x3Cu && ew31g[(mol + 0x0Au) - 0x02000000u] == 4u);

        /* 2) Dharma: RS/BM dispatch, Init, Decision (moves=5 -> State 9 Attack, +0x64=1) */
        ew31g[(dha + 4u) - 0x02000000u] = 3u;
        assert(RomGbaDharmaTypeRoutine(ew31g, dha, 0u, &cbs) == 0x080B9B68u);
        assert(RomGbaDharmaTypeRoutine(ew31g, dha, 1u, &cbs) == 0x080B9B74u);
        RomGbaDharmaInit(ew31g, dha, 0u, &cbs);
        assert(ew31g[(dha + 8u) - 0x02000000u] == 4u);
        ew31g[(dha + 0x78u + 9u) - 0x02000000u] = 5u;
        RomGbaDharmaState6Decision(ew31g, dha, 0x0203B180u, &cbs);
        assert(ew31g[(dha + 9u) - 0x02000000u] == 9u && ew31g[(dha + 0x64u) - 0x02000000u] == 1u);

        /* 3) Trumpy: RS/BM dispatch, Init, Decision (cnt=4 -> State 9 Song) */
        ew31g[(tru + 4u) - 0x02000000u] = 4u;
        assert(RomGbaTrumpyTypeRoutine(ew31g, tru, 0u, &cbs) == 0x080BD4D4u);
        assert(RomGbaTrumpyTypeRoutine(ew31g, tru, 1u, &cbs) == 0x080BD4E0u);
        RomGbaTrumpyInit(ew31g, tru, 0u, &cbs);
        assert(ew31g[(tru + 8u) - 0x02000000u] == 4u);
        ew31g[(tru + 0x80u + 9u) - 0x02000000u] = 4u;
        RomGbaTrumpyState6Decision(ew31g, tru, &cbs);
        assert(ew31g[(tru + 9u) - 0x02000000u] == 7u || ew31g[(tru + 9u) - 0x02000000u] == 9u);

        /* 4) ROM-byte verification of Moloko, Dharma & Trumpy tables against ../roms/bn4_rs_us.gba */
        rf = fopen("../roms/bn4_rs_us.gba", "rb");
        if (rf != NULL) {
            static const u8 kExpMolShield[6]  = { 1u, 4u, 8u, 12u, 16u, 20u };
            static const u8 kExpDhaFrames[6]  = { 40u, 28u, 22u, 18u, 15u, 12u };
            static const u8 kExpDhaDmg[6]     = { 15u, 30u, 60u, 100u, 150u, 200u };
            static const u8 kExpTruWait[6]    = { 30u, 25u, 20u, 15u, 10u, 10u };
            static const u8 kExpTruSong[6]    = { 120u, 180u, 120u, 180u, 48u, 180u };
            static const u8 kExpTruPer[6]     = { 64u, 64u, 64u, 64u, 255u, 64u };
            u8 rb[6];
            assert(fseek(rf, 0x0B5DC8L, SEEK_SET) == 0 && fread(rb, 1, 6, rf) == 6 && memcmp(rb, kExpMolShield, 6) == 0);
            assert(fseek(rf, 0x0B9F70L, SEEK_SET) == 0 && fread(rb, 1, 6, rf) == 6 && memcmp(rb, kExpDhaFrames, 6) == 0);
            assert(fseek(rf, 0x0BA090L, SEEK_SET) == 0 && fread(rb, 1, 6, rf) == 6 && memcmp(rb, kExpDhaDmg, 6) == 0);
            assert(fseek(rf, 0x0BD758L, SEEK_SET) == 0 && fread(rb, 1, 6, rf) == 6 && memcmp(rb, kExpTruWait, 6) == 0);
            assert(fseek(rf, 0x0BD7F0L, SEEK_SET) == 0 && fread(rb, 1, 6, rf) == 6 && memcmp(rb, kExpTruSong, 6) == 0);
            assert(fseek(rf, 0x0BD858L, SEEK_SET) == 0 && fread(rb, 1, 6, rf) == 6 && memcmp(rb, kExpTruPer, 6) == 0);
            fclose(rf);
        }
    } /* cprep31g */

    { /* cprep31h: Spidy (T1=0x27), BomBoy (T1=0x28), WindBox (T1=0x39) */
        static u8 ew31h[0x40000];
        struct RomGbaVirus31hCbs cbs;
        u32 spi = 0x02035000u;
        u32 bom = 0x02035200u;
        u32 wnd = 0x02035400u;
        FILE *rf;

        memset(ew31h, 0, sizeof(ew31h));
        memset(&cbs, 0, sizeof(cbs));

        /* 1) Spidy: RS/BM dispatch, Init, Decision (sub1=0 -> wait 60, State 7) */
        ew31h[(spi + 4u) - 0x02000000u] = 2u;
        assert(RomGbaSpidyTypeRoutine(ew31h, spi, 0u, &cbs) == 0x080BF104u);
        assert(RomGbaSpidyTypeRoutine(ew31h, spi, 1u, &cbs) == 0x080BF110u);
        RomGbaSpidyInit(ew31h, spi, 0u, &cbs);
        assert(ew31h[(spi + 8u) - 0x02000000u] == 4u);
        RomGbaSpidyState6Decision(ew31h, spi, 0x0203B180u, &cbs);
        assert(ew31h[(spi + 9u) - 0x02000000u] == 7u && ew31h[(spi + 0x20u) - 0x02000000u] == 0x3Cu);

        /* 2) BomBoy: RS/BM dispatch, Init, Decision (sub1=0 -> State 7, timer=20, sub1=4) */
        ew31h[(bom + 4u) - 0x02000000u] = 1u;
        assert(RomGbaBomBoyTypeRoutine(ew31h, bom, 0u, &cbs) == 0x080BF67Cu);
        assert(RomGbaBomBoyTypeRoutine(ew31h, bom, 1u, &cbs) == 0x080BF688u);
        RomGbaBomBoyInit(ew31h, bom, 0u, &cbs);
        assert(ew31h[(bom + 8u) - 0x02000000u] == 4u);
        RomGbaBomBoyState6Decision(ew31h, bom, &cbs);
        assert(ew31h[(bom + 9u) - 0x02000000u] == 7u && ew31h[(bom + 0x20u) - 0x02000000u] == 0x14u &&
               ew31h[(bom + 0x81u) - 0x02000000u] == 4u);

        /* 3) WindBox: RS/BM dispatch, Init cfg ptr, State6Start (delay=1 -> State 7, row=3) */
        ew31h[(wnd + 4u) - 0x02000000u] = 1u;
        assert(RomGbaWindBoxTypeRoutine(ew31h, wnd, 0u, &cbs) == 0x080C6088u);
        assert(RomGbaWindBoxTypeRoutine(ew31h, wnd, 1u, &cbs) == 0x080C6094u);
        RomGbaWindBoxInit(ew31h, wnd, 0u, &cbs);
        assert(ew31h[(wnd + 8u) - 0x02000000u] == 4u);
        RomGbaWindBoxState6Start(ew31h, wnd, &cbs);
        assert(ew31h[(wnd + 0x22u) - 0x02000000u] == 1u && ew31h[(wnd + 0x0Au) - 0x02000000u] == 4u);
        RomGbaWindBoxState6Start(ew31h, wnd, &cbs);
        assert(ew31h[(wnd + 9u) - 0x02000000u] == 7u && ew31h[(wnd + 0x6Cu) - 0x02000000u] == 3u);

        /* 4) ROM-byte verification of Spidy, BomBoy & WindBox tables against ../roms/bn4_rs_us.gba */
        rf = fopen("../roms/bn4_rs_us.gba", "rb");
        if (rf != NULL) {
            static const u8 kExpSpiX[6]   = { 54u, 46u, 42u, 36u, 34u, 30u };
            static const u8 kExpSpiY[6]   = { 32u, 28u, 24u, 22u, 20u, 18u };
            static const u8 kExpSpiW[6]   = { 20u, 20u, 16u, 16u, 12u, 12u };
            static const u8 kExpSpiDmg[6] = { 40u, 70u, 100u, 130u, 160u, 200u };
            static const u8 kExpBomDmg[6] = { 30u, 60u, 90u, 120u, 160u, 200u };
            static const u8 kExpBomFr[6]  = { 100u, 80u, 67u, 57u, 50u, 44u };
            static const u8 kExpWndCfg[4] = { 1u, 0u, 1u, 1u };
            u8 rb[6];
            assert(fseek(rf, 0x0BF4D0L, SEEK_SET) == 0 && fread(rb, 1, 6, rf) == 6 && memcmp(rb, kExpSpiX, 6) == 0);
            assert(fseek(rf, 0x0BF4D6L, SEEK_SET) == 0 && fread(rb, 1, 6, rf) == 6 && memcmp(rb, kExpSpiY, 6) == 0);
            assert(fseek(rf, 0x0BF5CCL, SEEK_SET) == 0 && fread(rb, 1, 6, rf) == 6 && memcmp(rb, kExpSpiW, 6) == 0);
            assert(fseek(rf, 0x0BF650L, SEEK_SET) == 0 && fread(rb, 1, 6, rf) == 6 && memcmp(rb, kExpSpiDmg, 6) == 0);
            assert(fseek(rf, 0x0BF7C0L, SEEK_SET) == 0 && fread(rb, 1, 6, rf) == 6 && memcmp(rb, kExpBomDmg, 6) == 0);
            assert(fseek(rf, 0x0BFA50L, SEEK_SET) == 0 && fread(rb, 1, 6, rf) == 6 && memcmp(rb, kExpBomFr, 6) == 0);
            assert(fseek(rf, 0x0C6060L, SEEK_SET) == 0 && fread(rb, 1, 4, rf) == 4 && memcmp(rb, kExpWndCfg, 4) == 0);
            fclose(rf);
        }
    } /* cprep31h */

    { /* cprep52: Time-freeze 0x50-byte slot stride & 0x0203AC70 panel grid base tests */
        static u8 ew52[0x40000];
        u32 act = 0x02035000u;
        u32 col = 0x02035100u;
        u32 s0  = 0x0203BF90u;
        u32 s1  = 0x0203BF90u + 0x50u;
        u32 goodP = 0x0203AC70u + ((2u << 3) + 3u) * 0x20u;
        u32 badP  = 0x0203AD90u + ((2u << 3) + 3u) * 0x20u;

        memset(ew52, 0, sizeof(ew52));

        /* 1) Time-freeze 0x50-byte stride: side 1 touches 0x0203BFE0, leaves side 0 untouched */
        assert(RomTimeFreezeSlotGet(0u) == s0);
        assert(RomTimeFreezeSlotGet(1u) == s1);
        ew52[(s0 + 1u) - 0x02000000u] = 0xAAu;
        ew52[(s0 + 8u) - 0x02000000u] = 0x55u;
        RomTimeFreezeSetState(ew52, 1u, 3u);
        assert(ew52[(s1 + 1u) - 0x02000000u] == 3u && RomTimeFreezeGetState(ew52, 1u) == 3u);
        assert(ew52[(s0 + 1u) - 0x02000000u] == 0xAAu);
        ew52[(s1 + 8u) - 0x02000000u] = 0x77u;
        RomTimeFreezeRelease(ew52, 1u);
        assert(ew52[(s1 + 1u) - 0x02000000u] == 0u && ew52[(s1 + 8u) - 0x02000000u] == 0u);
        assert(ew52[(s0 + 1u) - 0x02000000u] == 0xAAu && ew52[(s0 + 8u) - 0x02000000u] == 0x55u);
        ew52[(s1 + 3u) - 0x02000000u] = 1u;
        assert(RomTimeFreezeIsInitiator(ew52, 1u) == 1u && RomTimeFreezeIsInitiator(ew52, 0u) == 1u);
        RomTimeFreezeClearAll(ew52);
        assert(ew52[(s0 + 1u) - 0x02000000u] == 0u && ew52[(s1 + 3u) - 0x02000000u] == 0u);

        /* 2) Ice panel slide: type-7 at 0x0203AD90 does NOT trigger; type-7 at 0x0203AC70 DOES */
        ew52[(act + 0x54u) - 0x02000000u] = (u8)(col & 0xFFu);
        ew52[(act + 0x55u) - 0x02000000u] = (u8)((col >> 8) & 0xFFu);
        ew52[(act + 0x56u) - 0x02000000u] = (u8)((col >> 16) & 0xFFu);
        ew52[(act + 0x57u) - 0x02000000u] = (u8)((col >> 24) & 0xFFu);
        ew52[(col + 8u) - 0x02000000u] = 3u;  /* col 3 */
        ew52[(col + 9u) - 0x02000000u] = 2u;  /* row 2 */
        ew52[(col + 0x0Au) - 0x02000000u] = 1u; /* dir 1 -> slide bit 0x40 */
        /* status: bit 19 (0x00080000 landed) + bit 25 (0x02000000 grounded) */
        ew52[(col + 0x64u + 2u) - 0x02000000u] = 0x08u;
        ew52[(col + 0x64u + 3u) - 0x02000000u] = 0x02u;
        ew52[badP - 0x02000000u] = 7u;
        ew52[goodP - 0x02000000u] = 2u;
        assert(RomGbaBattleCheckIcePanelSlide(ew52, act) == 0u);
        assert(ew52[(col + 0x0Du) - 0x02000000u] == 0u);

        /* Re-arm bit 19 and put type-7 at 0x0203AC70 */
        ew52[(col + 0x64u + 2u) - 0x02000000u] = 0x08u;
        ew52[badP - 0x02000000u] = 2u;
        ew52[goodP - 0x02000000u] = 7u;
        assert(RomGbaBattleCheckIcePanelSlide(ew52, act) == 1u);
        assert((ew52[(col + 0x0Du) - 0x02000000u] & 0x40u) == 0x40u);
    } /* cprep52 */

    { /* cprep53: DarkHoleCleanse 0x0203AC70 vs 0x0203AD90 & BattleStepAngerModeCb */
        static u8 ew53a[0x40000];
        static u8 ew53b[0x40000];
        u32 act = 0x02035000u;
        u32 col = 0x02035100u;
        u32 aux = 0x02035200u;
        u32 flg = 0x02035300u;
        u32 goodP = 0x0203AC70u + ((2u << 3) + 2u) * 0x20u;
        u32 badP  = 0x0203AD90u + ((2u << 3) + 2u) * 0x20u;
        struct TestCprep53Ctx c53;
        struct RomGbaBattleStepAngerModeCalls calls53;

        memset(ew53a, 0, sizeof(ew53a));
        /* Part A: DarkHole only at 0x0203AD90 must NOT cleanse; at 0x0203AC70 MUST cleanse */
        ew53a[(act + 0x12u) - 0x02000000u] = 2u;
        ew53a[(act + 0x13u) - 0x02000000u] = 2u;
        ew53a[(act + 8u) - 0x02000000u] = 2u;
        ew53a[(act + 9u) - 0x02000000u] = 2u;
        RomBattleSetSideKarma(ew53a, 0u, 500u);
        ew53a[badP - 0x02000000u] = 0x0Bu;
        ew53a[goodP - 0x02000000u] = 2u;
        assert(RomGbaBattleCheckDarkHoleCleanse(ew53a, act, act, 0u) == 0u);
        ew53a[goodP - 0x02000000u] = 0x0Bu;
        assert(RomGbaBattleCheckDarkHoleCleanse(ew53a, act, act, 0u) == 1u);
        assert(ew53a[goodP - 0x02000000u] == 2u);

        /* Part B: BattleStepAngerModeCb matches plain RomGbaBattleStepAngerMode + call order */
        memset(ew53a, 0, sizeof(ew53a));
        ew53a[(act + 0x54u) - 0x02000000u] = (u8)(col & 0xFFu);
        ew53a[(act + 0x55u) - 0x02000000u] = (u8)((col >> 8) & 0xFFu);
        ew53a[(act + 0x56u) - 0x02000000u] = (u8)((col >> 16) & 0xFFu);
        ew53a[(act + 0x57u) - 0x02000000u] = (u8)((col >> 24) & 0xFFu);
        ew53a[(act + 0x58u) - 0x02000000u] = (u8)(aux & 0xFFu);
        ew53a[(act + 0x59u) - 0x02000000u] = (u8)((aux >> 8) & 0xFFu);
        ew53a[(act + 0x5Au) - 0x02000000u] = (u8)((aux >> 16) & 0xFFu);
        ew53a[(act + 0x5Bu) - 0x02000000u] = (u8)((aux >> 24) & 0xFFu);
        ew53a[0x0203BEC0u - 0x02000000u] = 0x80u; /* Normal mood (not Evil 0) */
        ew53a[(col + 0x68u + 1u) - 0x02000000u] = 0x02u; /* ailment bit 9 */
        memcpy(ew53b, ew53a, sizeof(ew53a));

        calls53.naviByte = tc53_navi_byte;
        calls53.battleGetEmotion = tc53_emotion;
        calls53.statusGetBits = tc53_get_st;
        calls53.statusGetAilmentBits = tc53_get_ail;
        calls53.statusClearAilmentBits = tc53_clr_ail;
        calls53.statusSetBits = tc53_set_st;
        calls53.moodSet = tc53_mood_set;
        calls53.clearAngerState = tc53_clear_anger;
        calls53.statusClearBits = tc53_clr_st;

        /* 1) Trigger path: calls 0x123, 0x124, 2, 3, 4, 5, 6, 7 and sets [aux+0x2E] = 600 */
        memset(&c53, 0, sizeof(c53)); c53.ewram = ew53b; c53.flagsBase = flg;
        RomGbaBattleStepAngerMode(ew53a, flg, act);
        RomGbaBattleStepAngerModeCb(ew53b, act, &calls53, &c53);
        assert(memcmp(ew53a, ew53b, sizeof(ew53a)) == 0);
        assert(c53.nLog == 8u && c53.log[0] == 0x123u && c53.log[1] == 0x124u &&
               c53.log[2] == 2u && c53.log[3] == 3u && c53.log[4] == 4u &&
               c53.log[5] == 5u && c53.log[6] == 6u && c53.log[7] == 7u);

        /* 2) Tick path (600 -> 599): calls 0x123, 0x124, 2, 3, 5 */
        memset(&c53, 0, sizeof(c53)); c53.ewram = ew53b; c53.flagsBase = flg;
        RomGbaBattleStepAngerMode(ew53a, flg, act);
        RomGbaBattleStepAngerModeCb(ew53b, act, &calls53, &c53);
        assert(memcmp(ew53a, ew53b, sizeof(ew53a)) == 0);
        assert(c53.nLog == 5u && c53.log[3] == 3u && c53.log[4] == 5u);

        /* 3) End path (1 -> 0 -> clearAngerState): calls 0x123, 0x124, 2, 3, 5, 8 */
        ew53a[(aux + 0x2Eu) - 0x02000000u] = 1u; ew53a[(aux + 0x2Fu) - 0x02000000u] = 0u;
        ew53b[(aux + 0x2Eu) - 0x02000000u] = 1u; ew53b[(aux + 0x2Fu) - 0x02000000u] = 0u;
        memset(&c53, 0, sizeof(c53)); c53.ewram = ew53b; c53.flagsBase = flg;
        RomGbaBattleStepAngerMode(ew53a, flg, act);
        RomGbaBattleStepAngerModeCb(ew53b, act, &calls53, &c53);
        assert(ew53b[(aux + 0x2Eu) - 0x02000000u] == 0u && c53.nLog == 6u && c53.log[5] == 8u);
    } /* cprep53 */

    { /* cprep54: BattleSideBugDrainStepCb & BattleActorTimeStopJitterStepCb */
        static u8 ew54a[0x40000];
        static u8 ew54b[0x40000];
        u32 sl  = 0x02030000u;
        u32 bs  = 0x02030100u;
        u32 act = 0x02030200u;
        u32 col = 0x02030300u;
        u32 aux = 0x02030400u;
        struct TestCprep54Ctx c54;
        struct RomGbaBattleSideBugDrainStepCalls bugCalls;
        struct RomGbaBattleActorTimeStopJitterStepCalls jitCalls;

        memset(ew54a, 0, sizeof(ew54a));
        ew54a[(sl + 0x18u) - 0x02000000u] = (u8)(bs & 0xFFu);
        ew54a[(sl + 0x19u) - 0x02000000u] = (u8)((bs >> 8) & 0xFFu);
        ew54a[(sl + 0x1Au) - 0x02000000u] = (u8)((bs >> 16) & 0xFFu);
        ew54a[(sl + 0x1Bu) - 0x02000000u] = (u8)((bs >> 24) & 0xFFu);
        ew54a[(bs + 0x14u) - 0x02000000u] = 1u; /* side 0 active flag bit 0 ([bs+0x14+side]) */
        ew54a[(bs + 0x44u) - 0x02000000u] = (u8)(act & 0xFFu);
        ew54a[(bs + 0x45u) - 0x02000000u] = (u8)((act >> 8) & 0xFFu);
        ew54a[(bs + 0x46u) - 0x02000000u] = (u8)((act >> 16) & 0xFFu);
        ew54a[(bs + 0x47u) - 0x02000000u] = (u8)((act >> 24) & 0xFFu);
        ew54a[(act + 0x54u) - 0x02000000u] = (u8)(col & 0xFFu);
        ew54a[(act + 0x55u) - 0x02000000u] = (u8)((col >> 8) & 0xFFu);
        ew54a[(act + 0x56u) - 0x02000000u] = (u8)((col >> 16) & 0xFFu);
        ew54a[(act + 0x57u) - 0x02000000u] = (u8)((col >> 24) & 0xFFu);
        ew54a[(act + 0x58u) - 0x02000000u] = (u8)(aux & 0xFFu);
        ew54a[(act + 0x59u) - 0x02000000u] = (u8)((aux >> 8) & 0xFFu);
        ew54a[(act + 0x5Au) - 0x02000000u] = (u8)((aux >> 16) & 0xFFu);
        ew54a[(act + 0x5Bu) - 0x02000000u] = (u8)((aux >> 24) & 0xFFu);
        ew54a[(act + 0x24u) - 0x02000000u] = 50u;
        ew54a[(0x0203BEC0u + 0x0Fu) - 0x02000000u] = 2u; /* drain interval 2 */
        memcpy(ew54b, ew54a, sizeof(ew54a));

        bugCalls.battleGetSideFlagByte = tc54_side_flag;
        bugCalls.naviByteSide = tc54_navi_byte_side;
        bugCalls.battleFindPlayer = tc54_find_player;
        bugCalls.battleActorSubHP = tc54_sub_hp;

        /* 1) BugDrain tick 1 (0 -> 1, no drain): calls 1, 0x20F, 3 */
        memset(&c54, 0, sizeof(c54)); c54.ewram = ew54b; c54.slAddr = sl;
        assert(RomGbaBattleSideBugDrainStep(ew54a, sl, 0u) == 0u);
        assert(RomGbaBattleSideBugDrainStepCb(ew54b, 0u, &bugCalls, &c54) == 0u);
        assert(memcmp(ew54a, ew54b, sizeof(ew54a)) == 0);
        assert(c54.nLog == 3u && c54.log[0] == 1u && c54.log[1] == 0x20Fu && c54.log[2] == 3u);

        /* 2) BugDrain tick 2 (1 -> 2 >= 2, drains 1 HP & resets timer): calls 1, 0x20F, 3, 4 */
        memset(&c54, 0, sizeof(c54)); c54.ewram = ew54b; c54.slAddr = sl;
        assert(RomGbaBattleSideBugDrainStep(ew54a, sl, 0u) == 1u);
        assert(RomGbaBattleSideBugDrainStepCb(ew54b, 0u, &bugCalls, &c54) == 1u);
        assert(memcmp(ew54a, ew54b, sizeof(ew54a)) == 0);
        assert(c54.nLog == 4u && c54.log[3] == 4u && ew54b[(act + 0x24u) - 0x02000000u] == 49u);

        /* 3) TimeStopJitterStepCb: pending hit arms 30-frame jitter, calls 10 then 11 */
        ew54a[(act + 0x36u) - 0x02000000u] = 0x50u;
        ew54a[(act + 0x3Eu) - 0x02000000u] = 0x20u;
        ew54a[(col + 0x28u) - 0x02000000u] = 10u;
        ew54a[0x02009800u - 0x02000000u] = 0x37u;
        memcpy(ew54b, ew54a, sizeof(ew54a));

        jitCalls.updateDrawVis = tc54_draw_vis;
        jitCalls.battleJitterXZ = tc54_jitter_xz;
        memset(&c54, 0, sizeof(c54)); c54.ewram = ew54b; c54.slAddr = sl;
        RomGbaBattleActorTimeStopJitterStep(ew54a, sl, act);
        RomGbaBattleActorTimeStopJitterStepCb(ew54b, act, &jitCalls, &c54);
        assert(memcmp(ew54a, ew54b, sizeof(ew54a)) == 0);
        assert(c54.nLog == 2u && c54.log[0] == 10u && c54.log[1] == 11u);
        assert(ew54b[(act + 0x18u) - 0x02000000u] == 4u && ew54b[(act + 0x19u) - 0x02000000u] == 0x1Du);
    } /* cprep54 */

    { /* cprep55: RomCutsceneStepFrameEx full 103-opcode wiring + UBSan shifts */
        static u8 ew55[0x40000];
        static u8 rom55[0x400];
        struct RomCutsceneVmRam vm;
        struct RomEventFlags ef;
        struct RomMapScriptMemView mem;
        struct RomCutsceneStepCalls calls;
        u8 gs[0x40], prog[0x40];
        u8 unhand = 0xFFu;
        u32 steps;
        u32 op;

        memset(ew55, 0, sizeof(ew55));
        memset(rom55, 0, sizeof(rom55));
        memset(&vm, 0, sizeof(vm));
        memset(&ef, 0, sizeof(ef));
        memset(&mem, 0, sizeof(mem));
        memset(&calls, 0, sizeof(calls));
        memset(gs, 0, sizeof(gs));
        memset(prog, 0, sizeof(prog));

        mem.rom = rom55;
        mem.romSize = sizeof(rom55);
        mem.ewram = ew55;
        mem.gameState = gs;
        mem.progress = prog;
        mem.eventFlags = &ef;

        /* 1. Direct mem/vm newly-wired ops: 0x1E (JumpIfGs10Eq) -> 0x22 (JumpIfGs0AEq) -> 0x00 (End) */
        gs[0x10] = 0x42u;
        gs[0x0A] = 0x07u;
        /* pc 0x08000000: op 0x1E, imm 0x42, target 0x08000010 */
        rom55[0] = 0x1Eu; rom55[1] = 0x42u;
        rom55[2] = 0x10u; rom55[3] = 0x00u; rom55[4] = 0x00u; rom55[5] = 0x08u;
        /* pc 0x08000010: op 0x22, imm 0x07, target 0x08000020 */
        rom55[0x10] = 0x22u; rom55[0x11] = 0x07u;
        rom55[0x12] = 0x20u; rom55[0x13] = 0x00u; rom55[0x14] = 0x00u; rom55[0x15] = 0x08u;
        /* pc 0x08000020: op 0x00 (End -> sets threads 1..3 to idle 0x10 Yield) */
        rom55[0x20] = 0x00u;
        RomCutsceneStart(&vm, 0x08000000u, 0u, 0u);
        /* RomCutsceneStepFrame wrapper (NULL calls) executes direct ops cleanly: 3 thread-0 ops + 3 idle yields = 6 */
        steps = RomCutsceneStepFrame(&vm, &mem, 0u, 0u, 16u, NULL, NULL, &unhand);
        assert(steps == 6u);
        assert(unhand == 0xFFu);
        assert(RomCutsceneIsActive(&vm) == 1u);

        /* 2. EWRAM-backed ops: 0x32 (WriteVmByte), 0x38 (DialogueFlag), 0x3D (MoveOrSetPos with negative s16 for UBSan), 0x5A (GsSetState2), 0x5B (SetFlag1165), 0x00 */
        calls.ewram = ew55;
        calls.rom = rom55;
        calls.romSize = sizeof(rom55);
        calls.slAddr = 0x02001000u;
        calls.vmAddr = 0x02002000u;
        calls.flagsBaseAddr = 0x02000180u;
        /* Set [sl+0x40] = 0x02003000 (gameState in EWRAM) */
        ew55[0x1040] = 0x00u; ew55[0x1041] = 0x30u; ew55[0x1042] = 0x00u; ew55[0x1043] = 0x02u;
        RomCutsceneStart(&vm, 0x08000040u, 0u, 0u);
        /* pc 0x08000040:
         *  +0x00: 0x32, off=0x05, val=0xAB (3 bytes)
         *  +0x03: 0x38, mode=0 (set), mask=0x14 (3 bytes)
         *  +0x06: 0x3D, sub=0 (SetTargetPos), regOff=0xFF, frames=1, x=-2 (0xFFFE), y=-3 (0xFFFD), z=-1 (0xFFFF) (10 bytes)
         *  +0x10: 0x5A (GsSetState2, 1 byte)
         *  +0x11: 0x5B (SetFlag1165, 1 byte)
         *  +0x12: 0x00 (End) */
        rom55[0x40] = 0x32u; rom55[0x41] = 0x05u; rom55[0x42] = 0xABu;
        rom55[0x43] = 0x38u; rom55[0x44] = 0x00u; rom55[0x45] = 0x14u;
        rom55[0x46] = 0x3Du; rom55[0x47] = 0x00u; rom55[0x48] = 0xFFu; rom55[0x49] = 0x01u;
        rom55[0x4A] = 0xFEu; rom55[0x4B] = 0xFFu;
        rom55[0x4C] = 0xFDu; rom55[0x4D] = 0xFFu;
        rom55[0x4E] = 0xFFu; rom55[0x4F] = 0xFFu;
        rom55[0x50] = 0x5Au;
        rom55[0x51] = 0x5Bu;
        rom55[0x52] = 0x00u;
        steps = RomCutsceneStepFrameEx(&vm, &mem, 0u, 0u, 16u, NULL, NULL, &calls, &unhand);
        assert(steps == 9u);
        assert(unhand == 0xFFu);
        assert(ew55[0x2005] == 0xABu);
        assert(ew55[0xA600] == 0x14u);
        /* Target pos at 0x0200B1F0 + 8/C/10: (-2<<12)=0xFFFFE000, (-3<<12)=0xFFFFD000, (-1<<12)=0xFFFFF000 */
        assert(ew55[0xB1F8] == 0x00u && ew55[0xB1F9] == 0xE0u && ew55[0xB1FA] == 0xFFu && ew55[0xB1FB] == 0xFFu);
        assert(ew55[0xB1FC] == 0x00u && ew55[0xB1FD] == 0xD0u && ew55[0xB1FE] == 0xFFu && ew55[0xB1FF] == 0xFFu);
        assert(ew55[0xB200] == 0x00u && ew55[0xB201] == 0xF0u && ew55[0xB202] == 0xFFu && ew55[0xB203] == 0xFFu);
        assert(ew55[0x3002] == 2u);
        assert(RomGbaEventFlagTest(ew55, 0x02000180u, 0x1165u) == 1u);

        /* 3. UBSan camera sub-VM negative s16 shifts (op 0x00 and op 0x04) + auxFn return byte stored in vm->raw[0x13] */
        {
            struct RomCsCamAuxCtx aux;
            memset(&aux, 0, sizeof(aux));
            aux.ewram = ew55;
            aux.rom = rom55;
            aux.romSize = sizeof(rom55);
            aux.slAddr = 0x02001000u;
            /* [sl+0x0C] = 0x02004000 (camera struct) */
            ew55[0x100C] = 0x00u; ew55[0x100D] = 0x40u; ew55[0x100E] = 0x00u; ew55[0x100F] = 0x02u;
            /* Cam script at 0x08000080: op 0x00 (x=-1, y=-2, z=-3), op 0x04 (frames=1, vx=-4, vy=-5, vz=-6) */
            rom55[0x80] = 0x00u;
            rom55[0x81] = 0xFFu; rom55[0x82] = 0xFFu;
            rom55[0x83] = 0xFEu; rom55[0x84] = 0xFFu;
            rom55[0x85] = 0xFDu; rom55[0x86] = 0xFFu;
            rom55[0x87] = 0x04u; rom55[0x88] = 0x01u; rom55[0x89] = 0x00u;
            rom55[0x8A] = 0xFCu; rom55[0x8B] = 0xFFu;
            rom55[0x8C] = 0xFBu; rom55[0x8D] = 0xFFu;
            rom55[0x8E] = 0xFAu; rom55[0x8F] = 0xFFu;
            RomGbaCutsceneCamStart(ew55, 0x02001000u, 0x08000080u);
            memset(&vm, 0, sizeof(vm));
            vm.raw[0x3C] = 0x80u; vm.raw[0x3D] = 0x00u; vm.raw[0x3E] = 0x00u; vm.raw[0x3F] = 0x08u;
            (void)RomCutsceneStepFrameEx(&vm, &mem, 0u, 0u, 4u, RomGbaCutsceneCamSubVmAuxAdapter, &aux, &calls, &unhand);
            assert(vm.raw[0x13] == 1u);
            (void)RomCutsceneStepFrameEx(&vm, &mem, 0u, 0u, 4u, RomGbaCutsceneCamSubVmAuxAdapter, &aux, &calls, &unhand);
            assert(vm.raw[0x13] == 1u);
            /* cam+0x2C = (-1<<12) + (-4<<8) = -4096 - 1024 = -5120 = 0xFFFFEC00 */
            assert(ew55[0x402C] == 0x00u && ew55[0x402D] == 0xECu && ew55[0x402E] == 0xFFu && ew55[0x402F] == 0xFFu);
        }

        /* 4. NULL-callback fallback + full 103-opcode table walk (0x00..0x66) */
        for (op = 0u; op <= 0x66u; op++) {
            memset(&vm, 0, sizeof(vm));
            memset(rom55 + 0x100, 0, 0x20);
            rom55[0x100] = (u8)op;
            /* For 0x3A set bit 31 on addr so NULL lz77Fn triggers unhandled cleanly */
            if (op == 0x3Au) { rom55[0x104] = 0x80u; }
            vm.raw[0x1C] = 0x00u; vm.raw[0x1D] = 0x01u; vm.raw[0x1E] = 0x00u; vm.raw[0x1F] = 0x08u;
            unhand = 0xFFu;
            /* With NULL calls, every non-direct opcode must cleanly report outUnhandledOp == op; direct ops leave unhand == 0xFF */
            (void)RomCutsceneStepFrameEx(&vm, &mem, 0u, 0u, 1u, NULL, NULL, NULL, &unhand);
            assert(unhand == 0xFFu || unhand == (u8)op);
        }
        /* Out-of-table opcode 0x67 always reports unhandled even with EWRAM calls */
        memset(&vm, 0, sizeof(vm));
        rom55[0x100] = 0x67u;
        vm.raw[0x1C] = 0x00u; vm.raw[0x1D] = 0x01u; vm.raw[0x1E] = 0x00u; vm.raw[0x1F] = 0x08u;
        unhand = 0xFFu;
        (void)RomCutsceneStepFrameEx(&vm, &mem, 0u, 0u, 1u, NULL, NULL, &calls, &unhand);
        assert(unhand == 0x67u);
    } /* cprep55 */

    { /* cprep56: UBSan-safe negative left shifts in core_physics_rom.c */
        s32 pos[3] = { 100 * 65536, 100 * 65536, 0 };
        s32 vx = 0, vy = 0, vz = 0, g = 0;
        u32 dir8 = 0u;
        /* All 4 negative/mixed quadrants of RomAtan2_8Bit (triggers bios_arctan2 negative x/y << 14) */
        assert(RomAtan2_8Bit(-10 * 65536, -20 * 65536) != 0u);
        assert(RomAtan2_8Bit(-20 * 65536, -10 * 65536) != 0u);
        assert(RomAtan2_8Bit( 20 * 65536, -10 * 65536) != 0u);
        assert(RomAtan2_8Bit(-10 * 65536,  20 * 65536) != 0u);
        /* Negative apexHeightPx and negative dx/dy in RomCalcArcVelocityByApex */
        RomCalcArcVelocityByApex(pos, 20 * 65536, 40 * 65536, -16, 8, &vx, &vy, &vz, &g, &dir8);
        assert(g > 0 && vz < 0);
    } /* cprep56 */

    { /* cprep57: 7 spawn wrappers, ObjectKind5, SpawnList, DeleteKindsByMask, TileAnim_StartList, BN4_SPAWN_EFFECT, 0x080E9988 */
        static u8 ew57[0x40000];
        struct RomGbaObjPool pool;
        struct RomGbaSpawnWrapperCalls wcalls;
        struct TestCprep57Ctx c57;
        u32 params[5] = { 0x12u, 0x100u, 0x200u, 0x300u, 0x44u };
        u32 o1, o2, o3;

        memset(ew57, 0, sizeof(ew57));
        RomGbaObjListInit(ew57);
        pool.maskAddr = 0x0200B100u;
        pool.first = 0x02010000u;
        pool.end = 0x020101A0u; /* 2 slots of stride 0xD0 */
        pool.stride = 0xD0u;
        pool.clearSize = 0x80u;
        pool.flags = 9u;

        /* 1. Spawn wrappers: empty -> fill -> full pool returns 0; all insert positions */
        o1 = RomGbaSpawn3First(ew57, &pool, params);
        assert(o1 == 0x02010010u);
        o2 = RomGbaSpawn1Last(ew57, &pool, params);
        assert(o2 == 0x020100E0u);
        o3 = RomGbaSpawn1(ew57, &pool, params);
        assert(o3 == 0u); /* full */
        /* Verify list order: HEAD -> o1-0x10 -> o2-0x10 -> TAIL */
        assert(*(u32 *)(ew57 + (ROM_OBJLIST_HEAD_ADDR + 4u - 0x02000000u)) == o1 - 0x10u);
        assert(*(u32 *)(ew57 + (ROM_OBJLIST_TAIL_ADDR - 0x02000000u)) == o2 - 0x10u);

        /* Callback form for wrappers */
        memset(&c57, 0, sizeof(c57));
        wcalls.spawnCommon = tc57_spawn_common; wcalls.insertNode = tc57_insert;
        assert(RomGbaSpawn3Cb(params, &wcalls, &c57) == 0x02010010u);
        assert(c57.n == 2u && c57.logTarget[0] == 3u && c57.logTarget[1] == 0x99u && c57.logArg[1] == 0x02010000u);

        /* 2. ObjectKind5_Spawn (empty & full) + ObjectKind5_Delete */
        o1 = RomGbaObjKind5Spawn(ew57, params);
        assert(o1 == 0x0200B820u && ew57[0xB820] == 9u && ew57[0xB821] == 0x12u);
        ew57[0xB823] = 0u; /* slot 0 */
        RomGbaObjKind5Delete(ew57, o1);
        assert(ew57[0xB820] == 0u && *(u32 *)(ew57 + 0xB140u) == 0u);
        /* Full kind-5 pool */
        ew57[0xB140] = 0xFFu; ew57[0xB141] = 0xFFu; ew57[0xB142] = 0xFFu; ew57[0xB143] = 0xFFu;
        assert(RomGbaObjKind5Spawn(ew57, params) == 0u);

        /* 3. Object_SpawnList (0 and 3 entries) */
        {
            static const u32 spawnTbl[5] = { 0u, 0x080032B9u, 0u, 0x080032F1u, 0x08003345u };
            static const struct RomObjSpawnListEntry emptyList[] = { { 0xFFu, 0u, 0u, 0u, 0u, 0u, 0u } };
            static const struct RomObjSpawnListEntry list3[] = {
                { 1u, 0x0Au, 0u, 1u, 2u, 3u, 4u },
                { 3u, 0x0Bu, 0u, 1u, 2u, 3u, 4u },
                { 4u, 0x0Cu, 0u, 1u, 2u, 3u, 4u },
                { 0xFFu, 0u, 0u, 0u, 0u, 0u, 0u }
            };
            memset(&c57, 0, sizeof(c57));
            assert(RomGbaObjSpawnListCb(emptyList, 1u, spawnTbl, 5u, tc57_ind_spawn, &c57) == 0u);
            assert(RomGbaObjSpawnListCb(list3, 4u, spawnTbl, 5u, tc57_ind_spawn, &c57) == 3u);
            assert(c57.n == 3u && c57.logTarget[0] == 0x080032B9u && c57.logTarget[2] == 0x08003345u);
        }

        /* 4. Object_DeleteKindsByMask (mixed kinds 0 and 2) */
        {
            static const u32 delTbl[4] = { 0x080033D5u, 0x080033D5u, 0x0800449Bu, 0u };
            static const u32 baseTbl[4] = { 0x02010010u, 0u, 0x0200B820u, 0u };
            static const u32 maskPtrTbl[4] = { 0x0200B110u, 0x0200B114u, 0x0200B118u, 0x0200B11Cu };
            static const u32 strideTbl[4] = { 0x100u, 0x100u, 0xB8u, 0u };
            struct RomObjDeleteKindTables dt = { 4u, delTbl, baseTbl, maskPtrTbl, strideTbl };
            /* kind 0: slot 0 & 2 active (0xA0000000); kind 2: slot 1 active (0x40000000) */
            ew57[0xB113] = 0xA0u;
            ew57[0xB11B] = 0x40u;
            memset(&c57, 0, sizeof(c57));
            RomGbaObjDeleteKindsByMaskCb(ew57, 0x05u, &dt, tc57_ind_del, &c57);
            assert(c57.n == 3u);
            assert(c57.logArg[0] == 0x02010010u && c57.logArg[1] == 0x02010210u && c57.logArg[2] == 0x0200B8D8u);
        }

        /* 5. TileAnim_StartList (0 and 3 entries) */
        {
            static const u32 taEmpty[] = { 0xFFFFFFFFu };
            static const u32 ta3[] = { 0x08010000u, 0x08010010u, 0x08010020u, 0x80000000u };
            memset(&c57, 0, sizeof(c57));
            assert(RomGbaTileAnimStartListCb(taEmpty, 1u, tc57_tile_start, &c57) == 0u);
            assert(RomGbaTileAnimStartListCb(ta3, 4u, tc57_tile_start, &c57) == 3u);
            assert(c57.n == 3u && c57.logArg[2] == 0x08010020u);
        }

        /* 6. BN4_SPAWN_EFFECT (last effect id 0x95) + 0x080E9988 (stores parent at +0x4C) */
        ew57[0xB100] = 0u; ew57[0xB101] = 0u; ew57[0xB102] = 0u; ew57[0xB103] = 0u;
        RomGbaObjListInit(ew57);
        o1 = RomGbaSpawnEffect(ew57, &pool, 0x10u, 0x20u, 0x30u, 0x95u);
        assert(o1 == 0x02010010u && ew57[0x10011] == 0u && ew57[0x10014] == 0x95u);
        o2 = RomGbaSpawnKind4WithParent6B(ew57, &pool, 1u, 2u, 3u, 4u, 0x02005555u);
        assert(o2 == 0x020100E0u && ew57[0x100E1] == 0x6Bu && *(u32 *)(ew57 + 0x1012Cu) == 0x02005555u);
        memset(&c57, 0, sizeof(c57));
        assert(RomGbaSpawnEffectCb(1u, 2u, 3u, 0x95u, tc57_spawn4_cb, &c57) == 0x02011010u);
        assert(c57.n == 1u && c57.logTarget[0] == 0u && c57.logArg[0] == 0x95u);
        memset(&c57, 0, sizeof(c57));
        assert(RomGbaSpawnKind4WithParent6BCb(ew57, 1u, 2u, 3u, 7u, 0x02006666u, tc57_spawn4_cb, &c57) == 0x02011010u);
        assert(c57.n == 1u && c57.logTarget[0] == 0x6Bu && *(u32 *)(ew57 + 0x1105Cu) == 0x02006666u);
    } /* cprep57 */

    { /* cprep58: scene-change requests, warp, story-battle lookup, MapSpawnNPCs, key flags */
        static u8 ew58[0x40000];
        static u8 rom58[0x100];
        struct TestCprep58Ctx c58;
        struct RomGbaSceneReqCalls rcalls;
        struct RomGbaWarpCalls wcalls;
        struct RomGbaMapSpawnNpcsCalls mcalls;
        const u32 sl = 0x02001000u;
        const u32 gs = 0x02002000u;
        const u32 prog = 0x02002200u;
        const u32 pl = 0x02002400u;
        const u32 wb = 0x02002600u;
        const u32 sl8 = 0x02002800u;
        const u32 wlist = 0x02002A00u;

        memset(ew58, 0, sizeof(ew58));
        memset(rom58, 0, sizeof(rom58));
        /* Wire sl pointers */
        ew58[0x1008] = 0x00u; ew58[0x1009] = 0x28u; ew58[0x100B] = 0x02u; /* sl+8 = sl8 */
        ew58[0x1014] = 0x00u; ew58[0x1015] = 0x26u; ew58[0x1017] = 0x02u; /* sl+14 = wb */
        ew58[0x1040] = 0x00u; ew58[0x1041] = 0x20u; ew58[0x1043] = 0x02u; /* sl+40 = gs */
        ew58[0x1044] = 0x00u; ew58[0x1045] = 0x22u; ew58[0x1047] = 0x02u; /* sl+44 = prog */
        ew58[0x2028] = 0x00u; ew58[0x2029] = 0x24u; ew58[0x202B] = 0x02u; /* gs+28 = pl */

        /* 1. Thin wrappers 54EE / 554E / 5564 / 5760 / 5774 & story-battle lookups */
        rcalls.screenFadeStart = tc58_fade; rcalls.stopAllSound = tc58_stop; rcalls.playSfx = tc58_sfx;
        memset(&c58, 0, sizeof(c58));
        RomGbaSceneReq554ECb(ew58, sl, 0u, 0x0Au, &rcalls, &c58);
        assert(ew58[0x200F] == 0xFFu && ew58[0x200B] == 0x0Au && ew58[0x202C] == 0x80u && ew58[0x202D] == 0xB4u);
        assert(c58.n == 3u && c58.log[0] == 1u && c58.log[1] == 2u && c58.log[2] == 3u);
        memset(&c58, 0, sizeof(c58));
        RomGbaSceneReq5564Cb(ew58, sl, 0u, 0x0Bu, &rcalls, &c58);
        assert(ew58[0x200B] == 0x0Bu && c58.n == 2u && c58.log[0] == 2u && c58.log[1] == 3u);
        RomGbaSceneReq5760(ew58, sl, 0x08012345u, 0x07u);
        assert(ew58[0xA148] == 0x45u && ew58[0xA143] == 0x07u && ew58[0x2000] == 0x10u);
        ew58[0x2424] = 0x55u; ew58[0x2410] = 0x03u;
        RomGbaSceneReq5774(ew58, sl);
        assert(ew58[0x2038] == 0x55u && ew58[0x2044] == 0x03u && ew58[0x2000] == 0x18u);
        assert(RomStoryBattleEntryAddr(0x08007E00u, 5u) == 0x08007E3Cu);
        assert(RomStoryBattleEntryAddrAlt(0x08007E04u, 2u) == 0x08007E1Cu);

        /* 2. warp (0x08005572) + warp_2 (0x08005664) + warpIsPending (0x08005674) on both flag 7B paths */
        RomGbaWarpRequest(ew58, sl, wlist, 0u);
        assert(RomGbaWarpIsPending(ew58, sl) == 1u);
        /* Dest map in wlist[0]: group=0x82 (CW), map=0x03, facing=2, x=0x11 */
        ew58[0x2A00] = 0x82u; ew58[0x2A01] = 0x03u; ew58[0x2A03] = 0x02u; ew58[0x2A04] = 0x11u;
        ew58[0x2004] = 0x01u; ew58[0x2005] = 0x05u; /* current RW (0x01, 0x05) */
        wcalls.objectDeleteKindsByMask = tc58_del;
        wcalls.clearEventFlagHL = tc58_clr_hl;
        wcalls.copyWarpEntry16 = tc58_copy16;
        wcalls.onLeaveMap = tc58_leave;
        wcalls.testEventFlagHL = tc58_tst_hl;
        memset(&c58, 0, sizeof(c58)); c58.ewram = ew58; c58.flag7B = 0u;
        RomGbaWarpCb(ew58, sl, 0u, &wcalls, &c58);
        assert(ew58[0x2004] == 0x82u && ew58[0x2005] == 0x03u);
        assert(ew58[0x200C] == 0x01u && ew58[0x200D] == 0x05u);
        assert(ew58[0x2048] == 0x55u && ew58[0x2058] == 0x01u && ew58[0x2059] == 0x05u); /* saved RW pos at gs+0x48 */
        assert(ew58[0x2800] == 0x40u && ew58[0x2610] == 2u);
        /* Second warp with flag 7B == 1 skips saving domain pos, mode=1 restores gs+0x48 */
        memset(&c58, 0, sizeof(c58)); c58.ewram = ew58; c58.flag7B = 1u;
        RomGbaWarpCb(ew58, sl, 1u, &wcalls, &c58);
        assert(ew58[0x2004] == 0x01u && ew58[0x2005] == 0x05u && c58.flag7B == 0u);

        /* 3. MapSpawnNPCs: RW match, CW switch, and flag-81-set skip */
        /* rom58: RW table at 0x08000010 -> groupPtr 0x08000020 -> listPtr 0x08090001
         *        CW table at 0x08000030 -> groupPtr 0x08000040 -> listPtr 0x08090002 */
        rom58[0x14] = 0x20u; rom58[0x17] = 0x08u; /* RW[1] = 0x08000020 */
        rom58[0x28] = 0x01u; rom58[0x2A] = 0x09u; rom58[0x2B] = 0x08u; /* map 2 -> 0x08090001 */
        rom58[0x38] = 0x40u; rom58[0x3B] = 0x08u; /* CW[2] = 0x08000040 */
        rom58[0x4C] = 0x02u; rom58[0x4E] = 0x09u; rom58[0x4F] = 0x08u; /* map 3 -> 0x08090002 */
        mcalls.testEventFlagHL = tc58_tst_hl; mcalls.spawnNpcList = tc58_spawn_npc; mcalls.clearEventFlagHL = tc58_clr_hl;
        ew58[0x2004] = 1u; ew58[0x2005] = 2u;
        memset(&c58, 0, sizeof(c58)); c58.flag81 = 0u;
        RomGbaMapSpawnNpcsCb(ew58, rom58, sizeof(rom58), sl, 0x08000010u, 0x08000030u, &mcalls, &c58);
        assert(c58.lastList == 0x08090001u);
        ew58[0x2004] = 0x82u; ew58[0x2005] = 3u;
        memset(&c58, 0, sizeof(c58)); c58.flag81 = 0u;
        RomGbaMapSpawnNpcsCb(ew58, rom58, sizeof(rom58), sl, 0x08000010u, 0x08000030u, &mcalls, &c58);
        assert(c58.lastList == 0x08090002u);
        memset(&c58, 0, sizeof(c58)); c58.flag81 = 1u;
        RomGbaMapSpawnNpcsCb(ew58, rom58, sizeof(rom58), sl, 0x08000010u, 0x08000030u, &mcalls, &c58);
        assert(c58.lastList == 0u && c58.flag81 == 0u);

        /* 4. Key-flag walk (0x0802A4C8) with 0 and 3 keys */
        {
            static const struct RomKeyFlagEntry kfEmpty[] = { { 0x00FFu, 0u } };
            static const struct RomKeyFlagEntry kf3[] = {
                { 0x000Du, 0x0030u }, { 0x0078u, 0x0032u }, { 0x000Du, 0x0039u }, { 0x00FFu, 0u }
            };
            memset(&c58, 0, sizeof(c58));
            assert(RomGbaApplyKeyFlagsCb(0x000Du, kfEmpty, 1u, tc58_set_flag, &c58) == 0u);
            assert(RomGbaApplyKeyFlagsCb(0x000Du, kf3, 4u, tc58_set_flag, &c58) == 2u);
            assert(c58.flagCnt == 2u && c58.lastFlags[0] == 0x0030u && c58.lastFlags[1] == 0x0039u);
        }
        (void)gs; (void)prog; (void)pl; (void)wb; (void)sl8;
    } /* cprep58 */

    { /* cprep59: OpenCustomDialogue + 0x0804E660 + 0x0805393C */
        static u8 ew59_a[0x40000];
        static u8 ew59_b[0x40000];
        static u8 rom59[0x200];
        struct RomGbaOpenCustomDialogueAddrs addrs;
        const u32 sl = 0x02001000u;
        const u32 dlg = 0x02002000u;
        const u32 arc = 0x08000040u;

        memset(ew59_a, 0, sizeof(ew59_a));
        memset(ew59_b, 0, sizeof(ew59_b));
        memset(rom59, 0, sizeof(rom59));

        /* dat_0804E4A8 at rom59+0x10: 0x0065, 0x0068, 0x0066, 0x0067 */
        rom59[0x10] = 0x65u; rom59[0x11] = 0x00u;
        rom59[0x12] = 0x68u; rom59[0x13] = 0x00u;
        rom59[0x14] = 0x66u; rom59[0x15] = 0x00u;
        rom59[0x16] = 0x67u; rom59[0x17] = 0x00u;
        /* Text archive at 0x08000040: index 0 -> +0x0010, index 3 -> +0x0034 */
        rom59[0x40] = 0x10u; rom59[0x41] = 0x00u;
        rom59[0x46] = 0x34u; rom59[0x47] = 0x00u;

        addrs.dat0804E4A8Addr = 0x08000010u;
        addrs.dat08756028Addr = 0x08756028u;
        addrs.dat087562A8Addr = 0x087562A8u;
        addrs.dat0869F4BCAddr = 0x0869F4BCu;

        /* Wire [sl+0x2C]=dlg, [sl+0x40]=gs, preserved [dlg+0x4C..0x58] */
        ew59_a[0x102C] = 0x00u; ew59_a[0x102D] = 0x20u; ew59_a[0x102E] = 0x00u; ew59_a[0x102F] = 0x02u;
        ew59_a[0x1040] = 0x00u; ew59_a[0x1041] = 0x30u; ew59_a[0x1042] = 0x00u; ew59_a[0x1043] = 0x02u;
        ew59_a[0x204C] = 0x11u; ew59_a[0x2050] = 0x22u; ew59_a[0x2054] = 0x33u; ew59_a[0x2058] = 0x44u;
        ew59_a[0xD920] = 0x99u; ew59_a[0xE820] = 0x88u;
        ew59_a[0x3000] = 0x04u; /* gs[0] != 0x18 */
        memcpy(ew59_b, ew59_a, sizeof(ew59_a));

        /* Index 0 via plain form */
        RomGbaOpenCustomDialogue(ew59_a, rom59, sizeof(rom59), sl, arc, 0u, &addrs, NULL, NULL);
        assert(ew59_a[0x2000] == 1u);
        assert(ew59_a[0x2001] == 0u);
        assert(ew59_a[0x2008] == 2u);
        assert(ew59_a[0x200C] == 1u);
        assert(ew59_a[0x2011] == 1u);
        assert(ew59_a[0x2018] == 0x3Fu && ew59_a[0x2019] == 0x6Du);
        assert(ew59_a[0x201A] == 0xE2u && ew59_a[0x201B] == 0x8Du);
        assert(ew59_a[0x201D] == 0x0Cu && ew59_a[0x201E] == 0x1Eu && ew59_a[0x201F] == 0x08u);
        assert(ew59_a[0x202C] == 0x50u && ew59_a[0x202D] == 0x00u && ew59_a[0x202F] == 0x08u);
        assert(ew59_a[0x2034] == 0x50u);
        assert(ew59_a[0x2038] == 0x20u && ew59_a[0x2039] == 0xCFu && ew59_a[0x203B] == 0x02u);
        assert(ew59_a[0x203E] == 0x00u && ew59_a[0x203F] == 0x01u); /* subFlags |= 0x100 */
        assert(ew59_a[0x204C] == 0x11u && ew59_a[0x2050] == 0x22u && ew59_a[0x2054] == 0x33u && ew59_a[0x2058] == 0x44u);
        assert(ew59_a[0x2068] == 0x65u && ew59_a[0x206A] == 0x68u && ew59_a[0x206C] == 0x66u && ew59_a[0x206E] == 0x67u);
        assert(ew59_a[0x2074] == 1u && ew59_a[0x2078] == 4u);
        assert(ew59_a[0x2084] == 0x19u && ew59_a[0x2088] == 0x80u);
        assert(ew59_a[0x2090] == 0x0Du && ew59_a[0x2094] == 0x3Fu);
        assert(ew59_a[0xA600] == 0x80u);
        assert(ew59_a[0xD920] == 0u && ew59_a[0xE820] == 0u);

        /* Last index (3) with gs[0] == 0x18 */
        ew59_b[0x3000] = 0x18u;
        RomGbaOpenCustomDialogue(ew59_b, rom59, sizeof(rom59), sl, arc, 3u, &addrs, NULL, NULL);
        assert(ew59_b[0x2001] == 3u);
        assert(ew59_b[0x202C] == 0x74u && ew59_b[0x202D] == 0x00u && ew59_b[0x202F] == 0x08u);
        assert(ew59_b[0x2034] == 0x74u);
        assert(ew59_b[0x203F] == 0x01u);

        /* Direct leaf checks + Cb call order & byte-identical match */
        RomGbaDialogueSetSubFlags(ew59_b, dlg, 0x0024u);
        assert(ew59_b[0x203E] == 0x24u && ew59_b[0x203F] == 0x01u);

        {
            static u8 ew59_cb[0x40000];
            struct TestCprep59Ctx c59;
            struct RomGbaOpenCustomDialogueCalls cbs;
            struct RomGbaDialogueClearTextBuffersCalls clrcbs;

            memset(ew59_cb, 0, sizeof(ew59_cb));
            ew59_cb[0x102C] = 0x00u; ew59_cb[0x102D] = 0x20u; ew59_cb[0x102E] = 0x00u; ew59_cb[0x102F] = 0x02u;
            ew59_cb[0x1040] = 0x00u; ew59_cb[0x1041] = 0x30u; ew59_cb[0x1042] = 0x00u; ew59_cb[0x1043] = 0x02u;
            ew59_cb[0x204C] = 0x11u; ew59_cb[0x2050] = 0x22u; ew59_cb[0x2054] = 0x33u; ew59_cb[0x2058] = 0x44u;
            ew59_cb[0xD920] = 0x99u; ew59_cb[0xE820] = 0x88u;
            ew59_cb[0x3000] = 0x04u;
            memset(&c59, 0, sizeof(c59));
            c59.ewram = ew59_cb; c59.rom = rom59; c59.romSize = sizeof(rom59);
            cbs.zeroFillByWord = tc59_zero_w;
            cbs.copyHalfwords = tc59_copy_hw;
            cbs.dialogueSetFlags = tc59_set_flags;
            cbs.dialogueClearTextBuffers = tc59_clear_bufs;
            cbs.dialogueSetSubFlags = tc59_set_sub;
            cbs.dmaQueuePushMode2 = tc59_dma;
            cbs.copyByEightWords = tc59_copy8w;
            RomGbaOpenCustomDialogueCb(ew59_cb, rom59, sizeof(rom59), sl, arc, 0u, &addrs, &cbs, &c59);
            assert(memcmp(ew59_cb, ew59_a, sizeof(ew59_a)) == 0);
            assert(c59.n == 8u);
            assert(c59.log[0] == 1u && c59.log[1] == 2u && c59.log[2] == 3u && c59.log[3] == 4u);
            assert(c59.log[4] == 5u && c59.log[5] == 6u && c59.log[6] == 7u && c59.log[7] == 8u);

            /* gs[0] == 0x18 skips 0x03002C30 copy (7 calls) */
            c59.n = 0u;
            ew59_cb[0x3000] = 0x18u;
            RomGbaOpenCustomDialogueCb(ew59_cb, rom59, sizeof(rom59), sl, arc, 3u, &addrs, &cbs, &c59);
            assert(c59.n == 7u && c59.log[5] == 6u && c59.log[6] == 8u);

            /* ClearTextBuffersCb: 3 ZeroFillByEightWords calls in exact order */
            c59.n = 0u;
            clrcbs.zeroFillByEightWords = tc59_zero8w;
            RomGbaDialogueClearTextBuffersCb(ew59_cb, dlg, &clrcbs, &c59);
            assert(c59.n == 3u && c59.log[0] == 0x0200D920u && c59.log[1] == 0x0200E820u && c59.log[2] == 0x06015700u);
        }
    } /* cprep59 */

    { /* cprep60: BN4_START_TOURNAMENT + 5 callees (RS, BM, traded Navis, Free Tournament, Cb order) */
        static u8 ew60[0x40000];
        static const u8 entRS0[] = { 0x0Cu, 0x0Du, 0x02u, 0x03u, 0xFFu };
        static const u8 entBM0[] = { 0x0Cu, 0x0Du, 0x00u, 0x01u, 0xFFu };
        static const u8 prio0[2] = { 0x0Cu, 0x0Du };
        static const u8 poolA0[] = { 0x14u, 0x16u, 0xFFu };
        static const u8 poolB0[] = { 0x15u, 0x17u, 0xFFu };
        static const u8 ranks11[11] = { 0u, 1u, 0u, 1u, 2u, 3u, 4u, 0u, 1u, 0u, 1u };
        struct RomGbaStartTournamentTables tbl;
        struct RomGbaTourneyCallbacks cbs;
        struct RomGbaStartTournamentCalls scalls;
        struct TestCprep60Ctx tctx;
        u32 i, mmCount;

        memset(&tbl, 0, sizeof(tbl));
        tbl.entrantLists[0] = entRS0;
        tbl.priorityPairs[0] = prio0;
        tbl.poolALists[0] = poolA0;
        tbl.poolBLists[0] = poolB0;
        tbl.rankTable = ranks11;

        cbs.getTertiaryRng = tc60_rng_tert;
        cbs.getPosSignedRng = tc60_rng_pos;
        cbs.testEventFlag = tc60_test_flag;
        cbs.testEventFlagHL = tc60_test_flag_hl;
        cbs.setEventFlag = tc60_set_flag;
        cbs.setEventFlagPair = tc60_set_flag_hl;

        /* 1. RS tournament 0 without traded Navis */
        memset(ew60, 0xFF, sizeof(ew60));
        memset(&tctx, 0, sizeof(tctx));
        tctx.rngState = 0x12345678u;
        RomGbaStartTournament(ew60, 0x02001000u, 0u, 0u, &tbl, &cbs, &tctx);
        /* RS soul pair 0 = {0x00, 0x01} */
        assert(ew60[0x73A0] == 0x00u && ew60[0x73A1] == 0x01u);
        assert(ew60[0x73A7] == 0x14u && ew60[0x73A8] == 0x16u);
        assert(ew60[0x73A9] == 0x15u && ew60[0x73AA] == 0x17u);
        /* Every bracket slot has flag 0x40 and pad 0, and MegaMan (0x1E) appears exactly once */
        mmCount = 0u;
        for (i = 0u; i < 8u; i++) {
            assert(ew60[0x1460 + i * 4u + 1u] == 0x40u);
            assert(ew60[0x1460 + i * 4u + 3u] == 0u);
            if (ew60[0x1460 + i * 4u] == 0x1Eu) { mmCount++; }
        }
        assert(mmCount == 1u);

        /* 2. BM tournament 0 with traded Navi 0x00 in 0x02006F40 */
        memset(ew60, 0xFF, sizeof(ew60));
        ew60[0x6F40] = 0x00u; ew60[0x6F41] = 0x00u;
        tbl.entrantLists[0] = entBM0;
        memset(&tctx, 0, sizeof(tctx));
        tctx.rngState = 0xCAFEBABEu;
        assert(RomGbaTourneyIsNaviTraded(ew60, 0x00u, &i) == 1u && i == 1u);
        RomGbaStartTournament(ew60, 0x02001000u, 0u, 1u, &tbl, &cbs, &tctx);
        /* BM soul pair 0 = {0x03, 0x02} */
        assert(ew60[0x73A0] == 0x03u && ew60[0x73A1] == 0x02u);

        /* 3. Free Tournament (tourneyId == 3) with 2 traded Navis at 0x020014F0 */
        memset(ew60, 0xFF, sizeof(ew60));
        ew60[0x14F0] = 0x01u; ew60[0x14F1] = 0x05u;
        ew60[0x14F2] = 0x02u; ew60[0x14F3] = 0x06u;
        memset(&tctx, 0, sizeof(tctx));
        tctx.rngState = 0x99887766u;
        RomGbaStartTournament(ew60, 0x02001000u, 3u, 0u, &tbl, &cbs, &tctx);
        assert(ew60[0x15E2] == 0xFFu && ew60[0x15E3] == 0xFFu);
        mmCount = 0u;
        for (i = 0u; i < 8u; i++) {
            assert(ew60[0x14C0 + i * 4u + 1u] == 0x40u);
            if (ew60[0x14C0 + i * 4u] == 0x1Eu) { mmCount++; }
        }
        assert(mmCount == 1u);

        /* 4. Callback form call-order verification (normal vs Free Tournament) */
        scalls.freeTournamentSetup = tc60_cb_free;
        scalls.pickSoulPair = tc60_cb_soul;
        scalls.fillEntrants = tc60_cb_entr;
        scalls.fillGenericPoolA = tc60_cb_pa;
        scalls.fillGenericPoolB = tc60_cb_pb;
        scalls.drawBracket = tc60_cb_draw;
        scalls.entrantIn = tc60_cb_in;
        scalls.nextOpponent = tc60_cb_next;
        memset(&tctx, 0, sizeof(tctx));
        RomGbaStartTournamentCb(ew60, 1u, &scalls, &tctx);
        assert(tctx.n == 7u && tctx.log[0] == 1u && tctx.log[1] == 2u && tctx.log[2] == 3u &&
               tctx.log[3] == 4u && tctx.log[4] == 5u && tctx.log[5] == 6u && tctx.log[6] == 7u);
        memset(&tctx, 0, sizeof(tctx));
        RomGbaStartTournamentCb(ew60, 3u, &scalls, &tctx);
        assert(tctx.n == 2u && tctx.log[0] == 10u && tctx.log[1] == 6u);
    } /* cprep60 */

    { /* cprep62: fill/copy leaves, ObjectKind2_Spawn, OverlayTask_ResetIfTransient, NpcSpawnList/Entry */
        static u8 ew62[0x40000];
        static u8 rom62[0x100];
        struct TestCprep62Ctx c62;
        struct RomGbaNpcSpawnListCalls nlcalls;
        u32 p[5] = { 3u, 0x10u, 0x20u, 0x30u, 0x40u };
        u32 o, i;

        memset(ew62, 0xAA, sizeof(ew62));
        memset(rom62, 0, sizeof(rom62));

        /* 1. Fill & copy leaves + boundary/decline checks */
        assert(RomGbaZeroFillByByte(ew62, 0x02001000u, 0u) == 0u);
        assert(RomGbaByteFill(ew62, 0x02001000u, 0u, 0x55u) == 0u);
        assert(RomGbaByteFill(ew62, 0x02001000u, 5u, 0x55u) == 1u);
        assert(ew62[0x1000] == 0x55u && ew62[0x1004] == 0x55u && ew62[0x1005] == 0xAAu);
        assert(RomGbaZeroFillByByte(ew62, 0x02001000u, 3u) == 1u);
        assert(ew62[0x1000] == 0u && ew62[0x1002] == 0u && ew62[0x1003] == 0x55u);
        /* CpuFastSet rounds 4 bytes (1 word) up to 32 bytes (8 words) */
        assert(RomGbaZeroFillByEightWords(ew62, 0x02001100u, 4u) == 1u);
        assert(ew62[0x1100] == 0u && ew62[0x111F] == 0u && ew62[0x1120] == 0xAAu);
        assert(RomGbaHalfwordFill(ew62, 0x02001200u, 6u, 0x1234u) == 1u);
        assert(ew62[0x1200] == 0x34u && ew62[0x1201] == 0x12u && ew62[0x1205] == 0x12u && ew62[0x1206] == 0xAAu);
        assert(RomGbaCopyByEightWords(ew62, rom62, sizeof(rom62), 0x02001200u, 0x02001300u, 4u) == 1u);
        assert(ew62[0x1300] == 0x34u && ew62[0x1301] == 0x12u);
        memset(&c62, 0, sizeof(c62));
        RomGbaZeroFillByEightWordsCb(0x02001100u, 0x20u, tc62_swi, &c62);
        RomGbaCopyByEightWordsCb(0x02001200u, 0x02001300u, 0x20u, tc62_swi, &c62);
        RomGbaHalfwordFillCb(0x02001200u, 0x14u, 0xFFFFu, tc62_swi, &c62);
        assert(c62.n == 3u && c62.logA[0] == 0x01000008u && c62.logA[1] == 0x00000008u && c62.logA[2] == 0x0100000Au);

        /* 2. ObjectKind2_Spawn: empty, partly full, full (16 slots) */
        memset(ew62, 0, sizeof(ew62));
        for (i = 0u; i < 16u; i++) {
            o = RomGbaObjKind2Spawn(ew62, p);
            assert(o == 0x02006140u + i * 0xD8u);
            if (i == 0u) {
                assert(ew62[0x6140] == 9u && ew62[0x6141] == 3u && ew62[0x6150] == 0x7Eu && ew62[0x6140 + 0x1Fu] == 0u);
            }
        }
        assert(RomGbaObjKind2Spawn(ew62, p) == 0u); /* full */

        /* 3. OverlayTask_ResetIfTransient: keep=0 clears 0x48 B; keep=1 preserves */
        ew62[0x04D0] = 0x77u; ew62[0x04D2] = 0u; ew62[0x04D3] = 0u;
        assert(RomGbaOverlayTaskResetIfTransient(ew62) == 1u);
        assert(ew62[0x04D0] == 0u && ew62[0x04D3] == 1u);
        ew62[0x04D0] = 0x88u; ew62[0x04D2] = 1u; ew62[0x04D3] = 0u;
        assert(RomGbaOverlayTaskResetIfTransient(ew62) == 1u);
        assert(ew62[0x04D0] == 0x88u && ew62[0x04D3] == 1u);

        /* 4. NpcSpawnList: 0, 1, 3 entries + same-list early return + MapGroupDispatch + NpcClearList */
        ew62[0x1040] = 0x00u; ew62[0x1041] = 0x20u; ew62[0x1043] = 0x02u; /* sl=0x02001000, gs=0x02002000 */
        /* List0 (empty) at 0x08000010; List1 (1 entry) at 0x08000020; List3 (3 entries) at 0x08000040 */
        rom62[0x10] = 0xFFu;
        rom62[0x20] = 0x11u; rom62[0x23] = 0x08u; rom62[0x24] = 0xFFu;
        rom62[0x40] = 0x21u; rom62[0x43] = 0x08u;
        rom62[0x44] = 0x22u; rom62[0x47] = 0x08u;
        rom62[0x48] = 0x23u; rom62[0x4B] = 0x08u;
        rom62[0x4C] = 0xFFu;
        nlcalls.objectDeleteKindsByMask = tc62_del_mask;
        nlcalls.npcSpawnEntry = tc62_spawn_entry;
        memset(&c62, 0, sizeof(c62)); c62.ewram = ew62;
        ew62[0x15D0] = 0u; ew62[0x15D1] = 0u; ew62[0x15D2] = 0u; ew62[0x15D3] = 0u;
        assert(RomGbaNpcSpawnListCb(ew62, rom62, sizeof(rom62), 0x02001000u, 0x08000010u, 16u, &nlcalls, &c62) == 0u);
        assert(c62.n == 1u && c62.logA[0] == 1u && c62.logB[0] == 4u);
        /* Same-list early return */
        c62.n = 0u;
        assert(RomGbaNpcSpawnListCb(ew62, rom62, sizeof(rom62), 0x02001000u, 0x08000010u, 16u, &nlcalls, &c62) == 0u);
        assert(c62.n == 0u);
        /* 1 entry */
        assert(RomGbaNpcSpawnListCb(ew62, rom62, sizeof(rom62), 0x02001000u, 0x08000020u, 16u, &nlcalls, &c62) == 1u);
        assert(c62.n == 2u && ew62[0x6140 + 0x10u] == 0u && ew62[0x6140 + 0x60u] == 0x11u);
        /* 3 entries */
        c62.n = 0u;
        assert(RomGbaNpcSpawnListCb(ew62, rom62, sizeof(rom62), 0x02001000u, 0x08000040u, 16u, &nlcalls, &c62) == 3u);
        assert(c62.n == 4u && c62.logB[3] == 0x08000023u);

        {
            static const u32 rwT[2] = { 0x08030001u, 0x08030005u };
            static const u32 cwT[2] = { 0x08040001u, 0x08040005u };
            ew62[0x2004] = 0x81u;
            c62.n = 0u;
            assert(RomGbaMapGroupDispatchCb(ew62, 0x02001000u, rwT, 2u, cwT, 2u, tc62_ind, &c62) == 0x08040005u);
            assert(c62.n == 1u && c62.logA[0] == 0x08040005u && c62.logB[0] == 4u);
            c62.n = 0u;
            RomGbaNpcClearListCb(0x0802A448u, tc62_clear_list, &c62);
            assert(c62.n == 1u && c62.logA[0] == 0x0802A448u);
        }
    } /* cprep62 */

    { /* cprep63: cutscene/map-script leaves + MapColQuery + preset-folder chain */
        static u8 ew63[0x40000];
        static u8 rom63[0x200];
        struct TestCprep63Ctx c63;
        struct RomGbaMapColQueryCalls qcalls;
        struct RomGbaLoadPresetFolderCalls pfcalls;
        const u32 sl = 0x02001000u;
        const u32 gs = 0x02002000u;
        const u32 prog = 0x02002200u;
        const u32 pl = 0x02002400u;
        u32 r1 = 0u, r2 = 0u;

        memset(ew63, 0, sizeof(ew63));
        memset(rom63, 0, sizeof(rom63));
        ew63[0x1040] = 0x00u; ew63[0x1041] = 0x20u; ew63[0x1043] = 0x02u;
        ew63[0x1044] = 0x00u; ew63[0x1045] = 0x22u; ew63[0x1047] = 0x02u;
        ew63[0x104C] = 0x00u; ew63[0x104D] = 0x30u; ew63[0x104F] = 0x02u;
        ew63[0x1050] = 0x00u; ew63[0x1051] = 0x32u; ew63[0x1053] = 0x02u;
        ew63[0x2028] = 0x00u; ew63[0x2029] = 0x24u; ew63[0x202B] = 0x02u;

        /* 1. code_06.s leaves */
        ew63[0xB1F0 + 0x15u] = 1u;
        RomGbaMoveStepsSetSpeed(ew63, 0x0123u);
        assert(ew63[0xB1F0 + 0x1Au] == 0x23u && ew63[0xB1F0 + 0x1Bu] == 0x01u);
        assert(RomGbaSub080A6E38() == 0u);
        RomGbaPlayerSetFacingByte(ew63, sl, 5u);
        assert(ew63[0x2410] == 5u);
        RomGbaPlayerAffineReset(ew63);
        assert(ew63[0x0890] == 0x40u && ew63[0x0891] == 0x40u && ew63[0x0892] == 0u);
        RomGbaPlayerAffineAdd(ew63, -2, 3, 1);
        assert(ew63[0x0890] == 0x3Eu && ew63[0x0891] == 0x43u && ew63[0x0892] == 1u);
        RomGbaPlayerFlashSet(ew63, 0x0040u);
        assert(ew63[0x0896] == 0x40u);
        RomGbaPlayerFlashClear(ew63);
        assert(ew63[0x0896] == 0u);
        memset(&c63, 0, sizeof(c63));
        assert(RomGbaPlayerGetAnimFrameStatusCb(ew63, sl, tc63_anim_st, &c63) == 7u && c63.lastArg == pl);
        RomGbaMoveStepsSetPtr(ew63, 0x080A58A4u);
        assert(ew63[0xB210] == 0xA4u && ew63[0xB213] == 0x08u);

        /* 2. code_02.s leaves & MapColQuery (hit, miss, flag-gated) */
        ew63[0xF778] = 0x05u;
        assert(RomGbaCam2DA1CTestMask(ew63, 0x01u) == 1u && RomGbaCam2DA1CTestMask(ew63, 0x02u) == 0u);
        /* MapMusicLookup */
        rom63[0x10] = 0x20u; rom63[0x13] = 0x08u; /* table[0] = 0x08000020 */
        rom63[0x20] = 0x02u; rom63[0x24] = 0x30u; rom63[0x27] = 0x08u; /* group 2 -> 0x08000030 */
        rom63[0x28] = 0xFFu;
        rom63[0x31] = 0x19u; /* map 1 -> song 0x19 */
        ew63[0x2004] = 2u; ew63[0x2005] = 1u; ew63[0x2007] = 0u;
        assert(RomGbaMapMusicLookup(ew63, rom63, sizeof(rom63), sl, 0x08000010u) == 0x19u && ew63[0x2205] == 0x19u);
        RomGbaMapMusicPlayCb(ew63, sl, tc63_music, &c63);
        assert(c63.lastArg == 0x19u);

        /* MapColQuery: cell table at 0x08000080 (count 1: key=0, relOff=0x10 -> shape at 0x08000090) */
        ew63[0xD8A0] = 0x80u; ew63[0xD8A3] = 0x08u; /* colState.base = 0x08000080 */
        ew63[0xD8A4] = 1u; /* count = 1 */
        ew63[0xD8A6] = 2u; ew63[0xD8A7] = 2u; /* width/height */
        rom63[0x80] = 3u; rom63[0x82] = 0x10u; /* cellIdx = 3 (cx=1, cy=1, 1*2+1=3), relOff = 0x10 */
        rom63[0x90] = 0u; rom63[0x92] = 0x20u; rom63[0x93] = 1u; /* zMin=0, zRange=0x20, shapeType=1 */
        {
            static const u32 shTbl[2] = { 0u, 0x08027813u };
            qcalls.cellIndex = tc63_cell; qcalls.binSearch = tc63_bsearch;
            qcalls.indirectShapeFn = tc63_shape; qcalls.testEventFlag = tc63_flag;
            memset(&c63, 0, sizeof(c63)); c63.ewram = ew63; c63.rom = rom63; c63.romSize = sizeof(rom63);
            /* Hit with result 0x20 (> 0x0E, not flag-gated) */
            c63.shapeRet = 0x20u;
            assert(RomGbaMapColQueryCb(ew63, rom63, sizeof(rom63), 0x02002500u, shTbl, 2u, &qcalls, &c63, &r1, &r2) == 0x20u);
            assert(r1 == 0x20u && r2 == 1u);
            /* Flag-gated result 0x05 (<= 0x0E): flag=0 -> returns 0; flag=1 -> returns 5 */
            c63.shapeRet = 0x05u; c63.flagRet = 0u;
            assert(RomGbaMapColQueryCb(ew63, rom63, sizeof(rom63), 0x02002500u, shTbl, 2u, &qcalls, &c63, &r1, &r2) == 0u);
            c63.flagRet = 1u;
            assert(RomGbaMapColQueryCb(ew63, rom63, sizeof(rom63), 0x02002500u, shTbl, 2u, &qcalls, &c63, &r1, &r2) == 5u);
            /* Miss (posZ out of zRange) */
            ew63[0x250A] = 0x50u;
            assert(RomGbaMapColQueryCb(ew63, rom63, sizeof(rom63), 0x02002500u, shTbl, 2u, &qcalls, &c63, &r1, &r2) == 0u);
        }

        /* 297AC, HealFullHp, ApplyHpMemItem */
        c63.lastArg = 0u;
        RomGbaMapHelper297ACCb(ew63, 3u, tc63_sfx, &c63);
        assert(ew63[0xB124] == 3u && c63.lastArg == 0x9Cu);
        ew63[0x2022] = 0x64u; ew63[0x2020] = 0x10u;
        RomGbaHealFullHp(ew63, sl);
        assert(ew63[0x2020] == 0x64u && ew63[0x2214] == 0x64u);
        c63.flagRet = 0u;
        RomGbaApplyHpMemItemCb(ew63, sl, 0u, 1u, 0xA0u, tc63_flag_hl, &c63);
        assert(ew63[0x2216] == 0x14u && ew63[0x2020] == 0x78u && ew63[0x2022] == 0x78u);

        /* 3. Part B: preset folder chain + chip pack + 0x080431CC */
        assert(RomGbaChipPackSlotAddrCb(ew63, sl, 2u, 3u, tc63_codes, NULL) == 0x02003200u + 2u * 0x0Cu + 2u);
        ew63[0x3200] = 98u;
        assert(RomGbaChipPackSlotAddClamped(ew63, 0x02003200u, 5u) == 2u && ew63[0x3200] == 99u);
        assert(RomGbaChipPackSlotAddClamped(ew63, 0x02003200u, 1u) == 1u);
        ew63[0x1E9C] = 0xFFu; ew63[0x1E9D] = 0xFFu; ew63[0x1E9E] = 0xFFu;
        pfcalls.decPack = tc63_pf_dec; pfcalls.loadSlot = tc63_pf_load; pfcalls.copySlot = tc63_pf_copy;
        /* Free slot (group 0 -> slot 0) */
        c63.n = 0u;
        RomGbaLoadPresetFolderCb(ew63, sl, 0x02u, &pfcalls, &c63);
        assert(ew63[0x1E9C] == 0x02u && ew63[0x2206] == 1u && c63.n == 1u && c63.log[0] == 2u);
        /* Slot-1 swap (group 1 -> slot 1) */
        c63.n = 0u;
        RomGbaLoadPresetFolderCb(ew63, sl, 0x13u, &pfcalls, &c63);
        assert(ew63[0x1E9D] == 0x13u && ew63[0x2206] == 2u && c63.n == 1u && c63.log[0] == 2u);
        /* Already loaded (group 0 -> decPack + loadSlot) */
        c63.n = 0u;
        RomGbaLoadPresetFolderCb(ew63, sl, 0x05u, &pfcalls, &c63);
        assert(ew63[0x1E9C] == 0x05u && c63.n == 2u && c63.log[0] == 1u && c63.log[1] == 2u);
        /* 0x080431CC */
        ew63[0x73D0] = 0x0Au;
        RomGbaSub080431CC(ew63, 0x02004000u, 2u);
        assert(ew63[0x4006] == 0x0Au && ew63[0x73D0] == 0x09u);
        (void)gs; (void)prog;
    } /* cprep63 */

    { /* cprep64: save-stats rebuild 0x08035130 + 0x08036CC0 + defaults + ModCard/NaviCust helpers */
        static u8 ew64[0x40000];
        struct TestCprep64Ctx c64;
        struct RomGbaSaveStatsReset4Calls r4;
        struct RomGbaSaveStatsRebuildCalls rb;
        const u32 sl = 0x02001000u;

        memset(ew64, 0, sizeof(ew64));
        ew64[0x1060] = 0x00u; ew64[0x1061] = 0x21u; ew64[0x1063] = 0x02u; /* sl+60 = placed */
        ew64[0x1064] = 0x00u; ew64[0x1065] = 0x22u; ew64[0x1067] = 0x02u; /* sl+64 = bugs */
        ew64[0x1068] = 0x00u; ew64[0x1069] = 0x23u; ew64[0x106B] = 0x02u; /* sl+68 = activeCard */
        ew64[0x106C] = 0x00u; ew64[0x106D] = 0x24u; ew64[0x106F] = 0x02u; /* sl+6C = hpBonus */
        ew64[0x1070] = 0x00u; ew64[0x1071] = 0x26u; ew64[0x1073] = 0x02u; /* sl+70 = 7 ModCard slots */
        ew64[0x1078] = 0x00u; ew64[0x1079] = 0x25u; ew64[0x107B] = 0x02u; /* sl+78 = naviStats */

        /* 1. 0x08036CC0 preserves the 4 vars (0, 0x36, 0x20, 0x29) while resetting defaults */
        ew64[0x2500] = 0x77u;
        ew64[0x2536] = 0x34u; ew64[0x2537] = 0x12u;
        ew64[0x2520] = 0x05u;
        ew64[0x2529] = 0x09u;
        ew64[0x250A] = 0xFEu;
        memset(&c64, 0, sizeof(c64)); c64.ewram = ew64; c64.sl = sl;
        r4.getVar8 = tc64_get8; r4.getVar16 = tc64_get16; r4.saveNaviStatsInit = tc64_init_slot;
        r4.setVar8 = tc64_set8; r4.setVar16 = tc64_set16;
        RomGbaSaveStatsResetPreserve4Cb(&r4, &c64);
        assert(ew64[0x2500] == 0x77u && ew64[0x2536] == 0x34u && ew64[0x2537] == 0x12u);
        assert(ew64[0x2520] == 0x05u && ew64[0x2529] == 0x09u);
        assert(ew64[0x250A] == 1u && ew64[0x2510] == 0x20u && ew64[0x2530] == 100u);

        /* 2. Leaf helpers */
        ew64[0x2400] = 0x55u; ew64[0x2300] = 0x12u;
        RomGbaHpBonusClear(ew64, sl);
        RomGbaModCardClearActive(ew64, sl);
        assert(ew64[0x2400] == 0u && ew64[0x2300] == 0u);
        assert(RomGbaNaviCustGetProgramAddr(0x0804563Cu, 3u) == 0x0804566Cu);
        assert(RomGbaNaviCustGetPlacedProgramAddr(ew64, sl, 4u) == 0x02002120u);

        /* 3. 0x08035130 call order with 0 slots, then 2 slots + 1 refused card */
        rb.compileBugs = tc64_log1; rb.resetPreserve4 = tc64_log2; rb.hpBonusClear = tc64_log3;
        rb.clearEventFlagHL = tc64_log4; rb.applyInstalled = tc64_log5; rb.applyPreBugs = tc64_log6;
        rb.modCardClearActive = tc64_log7; rb.checkCardRefused = tc64_refuse;
        rb.modCardSetAndApply = tc64_apply_card; rb.applyPostBugs = tc64_log10; rb.setEventFlagPair = tc64_log11;
        memset(ew64 + 0x2600, 0xFF, 7u);
        c64.n = 0u;
        RomGbaSaveStatsRebuildCb(ew64, sl, &rb, &c64);
        assert(c64.n == 9u && c64.log[0] == 1u && c64.log[6] == 7u && c64.log[7] == 10u && c64.log[8] == 11u);

        /* 2 occupied slots (slot 5 = 0x10 refused, slot 1 = 0x22 accepted) */
        ew64[0x2605] = 0x10u; ew64[0x2601] = 0x22u;
        c64.refusedCard = 0x10u; c64.n = 0u;
        RomGbaSaveStatsRebuildCb(ew64, sl, &rb, &c64);
        assert(ew64[0x2605] == 0xFFu && ew64[0x2601] == 0x22u);
        assert(c64.n == 12u && c64.log[7] == 816u && c64.log[8] == 834u && c64.log[9] == 934u && c64.log[10] == 10u);
    } /* cprep64 */

    { /* cprep65: all 125 dat_08041E8C + 44 dat_08042B18 Mod Card handlers */
        static u8 ew65[0x40000];
        static const u32 t1Addrs[125] = {
            0x08041D38u, 0x08041DE0u, 0x08041DF0u, 0x08041E00u, 0x08041E10u, 0x08041E24u, 0x08041E38u, 0x080420A4u,
            0x080420B4u, 0x080420C4u, 0x080420D8u, 0x080420ECu, 0x080420F8u, 0x0804210Cu, 0x08042120u, 0x08042134u,
            0x08042154u, 0x08042170u, 0x08042184u, 0x08042198u, 0x080421ACu, 0x080421C0u, 0x080421D4u, 0x080421E8u,
            0x080421FCu, 0x08042210u, 0x08042224u, 0x08042228u, 0x0804222Cu, 0x08042230u, 0x08042244u, 0x08042260u,
            0x0804227Cu, 0x08042298u, 0x080422A4u, 0x080422B0u, 0x080422BCu, 0x080422C8u, 0x080422D4u, 0x080422E0u,
            0x080422ECu, 0x08042300u, 0x0804230Cu, 0x08042318u, 0x08042334u, 0x08042354u, 0x08042368u, 0x0804237Cu,
            0x08042390u, 0x080423A4u, 0x080423B8u, 0x080423CCu, 0x080423E0u, 0x080423F4u, 0x08042400u, 0x0804240Cu,
            0x08042420u, 0x08042434u, 0x08042450u, 0x0804246Cu, 0x08042478u, 0x08042484u, 0x08042490u, 0x0804249Cu,
            0x080424C8u, 0x080424F4u, 0x0804251Cu, 0x08042544u, 0x08042550u, 0x0804255Cu, 0x08042570u, 0x08042584u,
            0x080425ACu, 0x080425C0u, 0x080425D4u, 0x080425E8u, 0x080425FCu, 0x08042610u, 0x08042624u, 0x08042628u,
            0x08042634u, 0x08042640u, 0x0804265Cu, 0x08042670u, 0x0804268Cu, 0x080426A0u, 0x080426BCu, 0x080426D0u,
            0x080426ECu, 0x08042700u, 0x0804271Cu, 0x08042738u, 0x0804274Cu, 0x08042758u, 0x08042780u, 0x080427A8u,
            0x080427CCu, 0x080427E0u, 0x080427ECu, 0x080427F8u, 0x08042814u, 0x0804282Cu, 0x08042840u, 0x0804284Cu,
            0x08042860u, 0x08042874u, 0x08042888u, 0x0804289Cu, 0x080428B8u, 0x080428D4u, 0x080428E8u, 0x080428FCu,
            0x08042910u, 0x08042924u, 0x08042938u, 0x0804294Cu, 0x08042960u, 0x08042974u, 0x08042988u, 0x0804299Cu,
            0x080429B0u, 0x080429C4u, 0x080429D8u, 0x080429F8u, 0x08042A04u
        };
        static const u32 t2Addrs[44] = {
            0x08042BD8u, 0x08042BDCu, 0x08042BF8u, 0x08042C14u, 0x08042C30u, 0x08042C34u, 0x08042C50u, 0x08042C6Cu,
            0x08042C88u, 0x08042C8Cu, 0x08042CA8u, 0x08042CC4u, 0x08042CE0u, 0x08042CE4u, 0x08042D00u, 0x08042D1Cu,
            0x08042D38u, 0x08042D3Cu, 0x08042D58u, 0x08042D74u, 0x08042D90u, 0x08042D94u, 0x08042DB0u, 0x08042DCCu,
            0x08042DE8u, 0x08042DECu, 0x08042E08u, 0x08042E24u, 0x08042E40u, 0x08042E44u, 0x08042E60u, 0x08042E7Cu,
            0x08042E98u, 0x08042E9Cu, 0x08042EB8u, 0x08042ED4u, 0x08042EF0u, 0x08042EF4u, 0x08042F12u, 0x08042F30u,
            0x08042F4Eu, 0x08042F52u, 0x08042F56u, 0x08042F5Au
        };
        struct RomGbaModCardCalls mc;
        struct TestCprep65Ctx c65;
        const u32 sl = 0x02001000u;
        u32 i;

        memset(ew65, 0, sizeof(ew65));
        ew65[0x1040] = 0x00u; ew65[0x1041] = 0x20u; ew65[0x1043] = 0x02u; /* gs */
        ew65[0x1044] = 0x00u; ew65[0x1045] = 0x22u; ew65[0x1047] = 0x02u; /* prog */
        ew65[0x106C] = 0x00u; ew65[0x106D] = 0x24u; ew65[0x106F] = 0x02u; /* hpBonus */
        ew65[0x1070] = 0x00u; ew65[0x1071] = 0x26u; ew65[0x1073] = 0x02u; /* 7 ModCard slots */

        memset(&mc, 0, sizeof(mc));
        mc.varSet8 = tc65_set8; mc.varGet8 = tc65_get8;
        mc.addBug = tc65_add_bug; mc.clearBug = tc65_clr_bug; mc.naviByteSet = tc65_navi_set;

        /* 1. Every single table address resolves in RS and BM (+8); unknown returns 0 */
        for (i = 0u; i < 125u; i++) {
            memset(&c65, 0, sizeof(c65));
            assert(RomGbaModCardApply(ew65, sl, t1Addrs[i], 0u, &mc, &c65) == 1u);
            assert(RomGbaModCardApply(ew65, sl, t1Addrs[i] + 8u, 1u, &mc, &c65) == 1u);
        }
        assert(RomGbaModCardApply(ew65, sl, 0x08040000u, 0u, &mc, &c65) == 0u);
        for (i = 0u; i < 44u; i++) {
            memset(&c65, 0, sizeof(c65));
            assert(RomGbaModCardBugApply(ew65, sl, t2Addrs[i], 0u, 1u, 0u, &mc, &c65) == 1u);
            assert(RomGbaModCardBugApply(ew65, sl, t2Addrs[i] + 8u, 1u, 1u, 1u, &mc, &c65) == 1u);
        }
        assert(RomGbaModCardBugApply(ew65, sl, 0x08040000u, 0u, 0u, 0u, &mc, &c65) == 0u);

        /* 2. Spot checks: HP bonus (+150), varSet8 + clearBug, clamp, combo card, and t2 r2!=0 */
        ew65[0x2400] = 0u; ew65[0x2401] = 0u;
        assert(RomGbaModCardApply(ew65, sl, 0x080420A4u, 0u, &mc, &c65) == 1u);
        assert((u16)(ew65[0x2400] | ((u16)ew65[0x2401] << 8)) == 150u);

        /* 0x08042814: var[0x14] += 1 clamped max 10 */
        memset(&c65, 0, sizeof(c65)); c65.vars[0x14] = 10u;
        assert(RomGbaModCardApply(ew65, sl, 0x08042814u, 0u, &mc, &c65) == 1u);
        assert(c65.vars[0x14] == 10u && c65.n == 2u && c65.logOp[0] == 2u && c65.logOp[1] == 1u);

        /* 0x0804249C combo card: slot 3 == 0x4D -> varGet8(0x28), varSet8(0x28, 1), addBug(2, 3) */
        ew65[0x2603] = 0x4Du;
        memset(&c65, 0, sizeof(c65));
        assert(RomGbaModCardApply(ew65, sl, 0x0804249Cu, 0u, &mc, &c65) == 1u);
        assert(c65.n == 3u && c65.logOp[0] == 2u && c65.logOp[1] == 1u && c65.logOp[2] == 3u && c65.logB[2] == 3u);

        /* 0x08042BDC (t2): r2==0 -> varSet8(0x0D, 0xFF); r2!=0 -> naviByteSet(slot=2, 0x0D, 0xFF) */
        memset(&c65, 0, sizeof(c65));
        assert(RomGbaModCardBugApply(ew65, sl, 0x08042BDCu, 0u, 2u, 0u, &mc, &c65) == 1u);
        assert(c65.n == 1u && c65.logOp[0] == 1u && c65.logA[0] == 0x0Du && c65.logB[0] == 0xFFu);
        memset(&c65, 0, sizeof(c65));
        assert(RomGbaModCardBugApply(ew65, sl, 0x08042BDCu, 0u, 2u, 1u, &mc, &c65) == 1u);
        assert(c65.n == 1u && c65.logOp[0] == 5u && c65.logA[0] == 0x020Du && c65.logB[0] == 0xFFu);
    } /* cprep65 */

    { /* cprep101: NaviCust map tests, shop and pack lists, text drawing */
        static u8 ew101[0x40000];
        static u8 rom101[0x54000];
        struct TestCprep101Ctx ctx;
        const u32 sl = 0x02001000u;
        const u32 r5 = 0x02002000u;

        memset(ew101, 0, sizeof(ew101));
        memset(rom101, 0, sizeof(rom101));

        /* 1 & 2. RomGbaNaviCustMapSelect & RomGbaNaviCustMemMapByte */
        {
            /* Put a 5x5 shape at ROM 0x08001000 (single cell at (0,0) = 1) */
            rom101[0x1000] = 1u;
            /* RS prog table at 0x0804563C: entry 1 +8 -> 0x08001000 */
            rom101[0x4563C + 0x10 + 8] = 0x00u; rom101[0x4563C + 0x10 + 9] = 0x10u;
            rom101[0x4563C + 0x10 + 10] = 0x00u; rom101[0x4563C + 0x10 + 11] = 0x08u;
            RomGbaNaviCustMapSelect(ew101, 1u); /* 90 deg CW: (0,0) -> (0,4) */
            assert(ew101[0x0200A198u - 0x02000000u] == 1u);
            assert(RomGbaNaviCustMemMapByte(ew101, rom101, sizeof(rom101), 1u, 0u) == 0x0200A5E0u);
            assert(ew101[0x0200A5E0u - 0x02000000u + 4u] == 1u);
        }

        /* 3. RomGbaNaviCustPieceMarginsCb (0x080470B8) */
        {
            struct RomGbaNaviCustPieceMarginsCalls calls = { tc101_memmap };
            struct RomGbaNaviCustMargins m;
            /* Single occupied cell at (row=1, col=2) in 0x0200A5E0 */
            memset(&ew101[0xA5E0], 0, 25u);
            ew101[0xA5E0 + 1u * 5u + 2u] = 1u;
            memset(&ctx, 0, sizeof(ctx)); ctx.mapAddr = 0x0200A5E0u;
            RomGbaNaviCustPieceMarginsCb(ew101, 3u, &m, &calls, &ctx);
            assert(ctx.n == 1u && ctx.logA[0] == 3u);
            assert(m.left == 2u && m.right == 2u && m.top == 1u && m.bottom == 3u);
        }

        /* 4. RomGbaNaviCustCollisionTestCb (0x080471AC) */
        {
            struct RomGbaNaviCustCollisionTestCalls calls = { tc101_bounds, tc101_overlap };
            u32 part = 0u;
            memset(&ctx, 0, sizeof(ctx)); ctx.boundsRet = 0u; ctx.overlapRet = 1u; ctx.overlapPart = 7u;
            assert(RomGbaNaviCustCollisionTestCb(1u, 2u, 3u, 4u, &part, &calls, &ctx) == 1u);
            assert(part == 7u && ctx.n == 2u && ctx.logOp[0] == 2u && ctx.logOp[1] == 3u);
            memset(&ctx, 0, sizeof(ctx)); ctx.boundsRet = 1u;
            assert(RomGbaNaviCustCollisionTestCb(1u, 2u, 3u, 4u, &part, &calls, &ctx) == 1u);
            assert(ctx.n == 1u && ctx.logOp[0] == 2u);
        }

        /* 5 & 6. RomGbaNaviCustOverlapTestCb & RomGbaNaviCustOnCommandLineCb */
        {
            struct RomGbaNaviCustOverlapTestCalls ocalls = { tc101_memmap };
            struct RomGbaNaviCustOnCommandLineCalls ccalls = { tc101_memmap };
            u32 occ = 0u;
            /* Board at [sl+0x5C] = 0x02003000; cell (2,2) = 5 */
            ew101[0x105C] = 0x00u; ew101[0x105D] = 0x30u; ew101[0x105F] = 0x02u;
            ew101[0x3000 + 2u * 5u + 2u] = 5u;
            /* Map at 0x0200A5E0: center (2,2) = 1 */
            memset(&ew101[0xA5E0], 0, 25u);
            ew101[0xA5E0 + 2u * 5u + 2u] = 1u;
            memset(&ctx, 0, sizeof(ctx)); ctx.mapAddr = 0x0200A5E0u;
            assert(RomGbaNaviCustOverlapTestCb(ew101, sl, 4u, 0u, 2u, 2u, &occ, &ocalls, &ctx) == 1u);
            assert(occ == 5u && ctx.n == 1u);
            memset(&ctx, 0, sizeof(ctx)); ctx.mapAddr = 0x0200A5E0u;
            assert(RomGbaNaviCustOnCommandLineCb(ew101, 4u, 2u, 2u, &ccalls, &ctx) == 1u);
            assert(RomGbaNaviCustOnCommandLineCb(ew101, 4u, 2u, 1u, &ccalls, &ctx) == 0u);
        }

        /* 7. RomGbaDotCursorDrawCb (0x08048044) */
        {
            struct RomGbaDotCursorDrawCalls calls = { tc101_oam };
            rom101[0x480D8 + 2] = 0x34u; rom101[0x480D8 + 3] = 0x00u;
            ew101[0x2002] = 1u;
            memset(&ctx, 0, sizeof(ctx));
            RomGbaDotCursorDrawCb(ew101, rom101, sizeof(rom101), 0x20u, 0x10u, 2u, r5, 0u, &calls, &ctx);
            assert(ctx.n == 1u && ctx.logA[0] == 0x60200010u && ctx.logB[0] == 0x34u && ew101[0x2002] == 2u);
        }

        /* 8 & 9. RomGbaTextRevealStepCb & RomGbaTextRevealResetCb */
        {
            struct RomGbaTextRevealStepCalls scalls = { tc101_sfx, tc101_keytest, tc101_setflag };
            struct RomGbaTextRevealResetCalls rcalls = { tc101_clrflag };
            ew101[0x2003] = 0u;
            memset(&ctx, 0, sizeof(ctx)); ctx.keyHit = 0u;
            assert(RomGbaTextRevealStepCb(ew101, r5, &scalls, &ctx) == 0u);
            assert(ctx.n == 2u && ctx.logOp[0] == 5u && ctx.logA[0] == 0x79u && ctx.logOp[1] == 6u && ew101[0x2003] == 1u);
            ew101[0x2003] = 0x4Fu;
            memset(&ctx, 0, sizeof(ctx));
            assert(RomGbaTextRevealStepCb(ew101, r5, &scalls, &ctx) == 1u);
            assert(ctx.n == 2u && ctx.logOp[0] == 6u && ctx.logOp[1] == 7u && ctx.logA[1] == 0x27u && ew101[0x2003] == 0x4Fu);
            memset(&ctx, 0, sizeof(ctx));
            RomGbaTextRevealResetCb(ew101, r5, &rcalls, &ctx);
            assert(ctx.n == 2u && ctx.logA[0] == 0x26u && ctx.logA[1] == 0x27u && ew101[0x2002] == 0u && ew101[0x2003] == 0u);
        }

        /* 10. RomGbaKeyTestByTable (0x08048130) */
        {
            rom101[0x48144 + 2] = 0x02u; rom101[0x48144 + 3] = 0x00u;
            ew101[0x2008] = 0x02u; ew101[0x2009] = 0x00u;
            assert(RomGbaKeyTestByTable(ew101, rom101, sizeof(rom101), 2u, 8u, r5, 0u) == 2u);
            ew101[0x2008] = 0x01u;
            assert(RomGbaKeyTestByTable(ew101, rom101, sizeof(rom101), 2u, 8u, r5, 0u) == 0u);
        }

        /* 11, 12, 13. RomGbaLinkWorkStartWait & SaveCopyCheckCountA/B */
        {
            RomGbaLinkWorkStartWait(ew101);
            assert(ew101[0xA3D0] == 8u && ew101[0xA3DC] == 0x10u);
            ew101[0x200C] = 6u; ew101[0x200E] = 9u;
            RomGbaSaveCopyCheckCountA(ew101, r5);
            assert(ew101[0xA3D0] == 0x0Cu && ew101[0xA3D0 + 0x54] == 17u);
            ew101[0x200C] = 6u; ew101[0x200E] = 4u;
            RomGbaSaveCopyCheckCountB(ew101, r5);
            assert(ew101[0xA3D0 + 0x54] == 17u); /* kept larger */
        }

        /* 14. RomGbaLinkListTickCb (0x080494FC) */
        {
            struct RomGbaLinkListTickCalls calls = { tc101_v0, tc101_v1, tc101_redraw, tc101_cursor, tc101_r5a, tc101_v2, tc101_scroll };
            ew101[0x101C] = 0x00u; ew101[0x101D] = 0x31u; ew101[0x101F] = 0x02u;
            ew101[0x3107] = 0x50u;
            ew101[0x2000] = 0u; ew101[0x2009] = 2u; ew101[0x200B] = 1u;
            ew101[0x2012] = 5u; ew101[0x2014] = 1u; ew101[0x2018] = 2u;
            memset(&ctx, 0, sizeof(ctx));
            RomGbaLinkListTickCb(ew101, sl, r5, &calls, &ctx);
            assert(ctx.n == 7u && ctx.logOp[0] == 10u && ctx.logOp[1] == 11u && ctx.logOp[2] == 12u);
            assert(ctx.logOp[3] == 13u && ctx.logOp[4] == 14u && ctx.logOp[5] == 15u && ctx.logOp[6] == 16u);
            assert(ew101[0x200B] == 0u && ew101[0x2009] == 3u);
        }

        /* 15 & 16. RomGbaMenuTilesCopyStaticCb & RomGbaMenuPaletteCopyCb */
        {
            struct RomGbaMenuTilesCopyStaticCalls tcalls = { tc101_dma };
            struct RomGbaMenuPaletteCopyCalls pcalls = { tc101_copyw };
            ew101[0x1028] = 0x00u; ew101[0x1029] = 0x40u; ew101[0x102B] = 0x02u;
            memset(&ctx, 0, sizeof(ctx));
            RomGbaMenuTilesCopyStaticCb(ew101, sl, 0u, &tcalls, &ctx);
            assert(ctx.n == 1u && ctx.logA[0] == 0x08048F8Cu && ctx.logB[0] == 0x02004180u && ctx.logC[0] == 0x80u);
            memset(&ctx, 0, sizeof(ctx));
            RomGbaMenuPaletteCopyCb(1u, &pcalls, &ctx);
            assert(ctx.n == 1u && ctx.logA[0] == 0x086FA280u && ctx.logB[0] == 0x0Cu && ctx.logC[0] == 0x20u);
        }

        /* 17 & 18. RomGbaScrambledValueStoreCb & Compare */
        {
            struct RomGbaScrambledValueStoreCalls calls = { tc101_rng };
            memset(&ctx, 0, sizeof(ctx)); ctx.rngSeq[0] = 0u; ctx.rngSeq[1] = 0x3Au;
            RomGbaScrambledValueStoreCb(ew101, 0x12345u, r5, &calls, &ctx);
            assert(ctx.n == 2u);
            assert(RomGbaScrambledValueCompare(ew101, 0x12345u, r5) == 1u);
            assert(RomGbaScrambledValueCompare(ew101, 0x12346u, r5) == 0u);
        }

        /* 19. RomGbaShopTryPurchaseCb (0x0804A438) */
        {
            struct RomGbaShopTryPurchaseCalls calls = { tc101_cost1, tc101_cost2, tc101_zf, tc101_type2 };
            /* desc at 0x02003200: type=0, off=0, count=3 */
            ew101[0x201C] = 0x00u; ew101[0x201D] = 0x32u; ew101[0x201F] = 0x02u;
            ew101[0x3200] = 0u; ew101[0x3208] = 0u; ew101[0x320C] = 3u;
            memset(&ctx, 0, sizeof(ctx)); ctx.cost1Ret = 0u; ctx.cost2Ret = 1u;
            assert(RomGbaShopTryPurchaseCb(ew101, rom101, sizeof(rom101), 10u, 20u, r5, 0u, &calls, &ctx) == 1u);
            assert(ctx.n == 3u && ctx.logOp[0] == 20u && ctx.logOp[1] == 21u && ctx.logOp[2] == 22u && ew101[0x200E] == 1u);
            ew101[0x3200] = 2u;
            memset(&ctx, 0, sizeof(ctx)); ctx.type2Ret = 0u;
            assert(RomGbaShopTryPurchaseCb(ew101, rom101, sizeof(rom101), 10u, 20u, r5, 0u, &calls, &ctx) == 0u);
            assert(ctx.n == 1u && ctx.logOp[0] == 23u);
        }

        /* 20. RomGbaShopEntryDrawCb (0x0804A870) */
        {
            struct RomGbaShopEntryDrawCalls calls = { tc101_acf4, tc101_testflag, tc101_drawtext };
            ew101[0x1038] = 0x00u; ew101[0x1039] = 0x33u; ew101[0x103B] = 0x02u;
            ew101[0x201C] = 0x00u; ew101[0x201D] = 0x32u; ew101[0x201F] = 0x02u;
            ew101[0x3200] = 2u; /* shopType = 2 */
            memset(&ctx, 0, sizeof(ctx)); ctx.acf4R0 = 1u; ctx.acf4R1 = 0x55u; ctx.acf4R3 = 4u; ctx.flagRet = 0u;
            RomGbaShopEntryDrawCb(ew101, rom101, sizeof(rom101), sl, 0u, 1u, 1u, r5, 0u, &calls, &ctx);
            assert(ctx.n == 3u && ctx.logOp[0] == 24u && ctx.logOp[1] == 25u && ctx.logA[1] == 0x1CC4u);
            assert(ctx.logOp[2] == 26u && (ctx.logA[2] >> 16) == 0x10u && ctx.logB[2] == 0x02014640u);
            assert(ew101[0x3304] == 0x55u);
        }

        /* 21 & 22. RomGbaPackViewTickCb & RomGbaPackViewCursorsCb */
        {
            struct RomGbaPackViewTickCalls tcalls = { tc101_v0, tc101_v1, tc101_r5a, tc101_r5b, tc101_r5c, tc101_r5d };
            struct RomGbaPackViewCursorsCalls ccalls = { tc101_menuobj, tc101_cursor, tc101_scroll, tc101_arrow };
            ew101[0x2011] = 1u;
            memset(&ctx, 0, sizeof(ctx));
            RomGbaPackViewTickCb(ew101, r5, &tcalls, &ctx);
            assert(ctx.n == 6u && ctx.logOp[0] == 10u && ctx.logOp[5] == 29u && ew101[0x2011] == 0u);
            ew101[0x2000] = 4u; ew101[0x200D] = 1u; ew101[0x2012] = 8u; ew101[0x2018] = 1u;
            memset(&ctx, 0, sizeof(ctx)); ctx.menuObjRet = 0u;
            RomGbaPackViewCursorsCb(ew101, r5, &ccalls, &ctx);
            assert(ctx.n == 4u && ctx.logOp[0] == 30u && ctx.logOp[1] == 13u && ctx.logOp[2] == 16u && ctx.logOp[3] == 31u);
            assert(ew101[0x200D] == 2u);
        }

        /* 23. RomGbaScriptCommandPairCb (0x0804C6F8) */
        {
            struct RomGbaScriptCommandPairCalls calls = { tc101_ind, tc101_c6c0 };
            rom101[0x4C738 + 4] = 0xC1u; rom101[0x4C738 + 5] = 0xC8u; rom101[0x4C738 + 6] = 0x04u; rom101[0x4C738 + 7] = 0x08u;
            rom101[0x4C758 + 4] = 0x39u; rom101[0x4C758 + 5] = 0xC9u; rom101[0x4C758 + 6] = 0x04u; rom101[0x4C758 + 7] = 0x08u;
            memset(&ctx, 0, sizeof(ctx));
            RomGbaScriptCommandPairCb(rom101, sizeof(rom101), 0x99u, 1u, 0u, &calls, &ctx);
            assert(ctx.n == 3u && ctx.logOp[0] == 32u && ctx.logA[0] == 0x0804C8C1u);
            assert(ctx.logOp[1] == 33u && ctx.logA[1] == 1u);
            assert(ctx.logOp[2] == 32u && ctx.logA[2] == 0x0804C939u);
        }

        /* 24. RomGbaWeightedPickCb (0x0804DB6C) */
        {
            struct RomGbaWeightedPickCalls calls = { tc101_rng, tc101_divmod };
            rom101[0x1200] = 10u; rom101[0x1201] = 20u; rom101[0x1202] = 30u;
            memset(&ctx, 0, sizeof(ctx)); ctx.rngSeq[0] = 25u;
            assert(RomGbaWeightedPickCb(rom101, sizeof(rom101), 0x08001200u, 3u, &calls, &ctx) == 1u);
            assert(ctx.n == 2u && ctx.logOp[0] == 19u && ctx.logOp[1] == 34u && ctx.logB[1] == 60u);
        }

        /* 25. RomGbaOamTextGridDrawCb (0x080539E4) */
        {
            struct RomGbaOamTextGridDrawCalls calls = { tc101_oam };
            rom101[0x53A68] = 0xB8u; rom101[0x53A69] = 0xE2u; rom101[0x53A68 + 5] = 2u;
            memset(&ctx, 0, sizeof(ctx));
            RomGbaOamTextGridDrawCb(rom101, sizeof(rom101), 0u, 2u, 2u, 8u, 16u, 0u, &calls, &ctx);
            assert(ctx.n == 4u && ctx.logA[0] == 0x40080010u && ctx.logB[0] == (0xE2B8u | (2u << 10)));
            assert(ctx.logA[3] == 0x40180020u && ctx.logB[3] == (0xE2C4u | (2u << 10)));
        }

        /* 26. RomGbaTextDrawGlyphShifted (0x08053B74) */
        {
            /* Text state at 0x0200A6C0: stride=16, glyphBase=0x08002000, pen=4, dst=0x02005000, font=0 */
            ew101[0xA6C0] = 16u;
            ew101[0xA6C0 + 0x14] = 0x00u; ew101[0xA6C0 + 0x15] = 0x20u; ew101[0xA6C0 + 0x17] = 0x08u;
            ew101[0xA6C0 + 0x18] = 4u;
            ew101[0xA6C0 + 0x1C] = 0x00u; ew101[0xA6C0 + 0x1D] = 0x50u; ew101[0xA6C0 + 0x1F] = 0x02u;
            ew101[0xA6C0 + 0x34] = 0u;
            /* Width table ptr at RS 0x08053C18 -> 0x08003000; width[1] = 8 pixels (32 bits) */
            rom101[0x53C18] = 0x00u; rom101[0x53C19] = 0x30u; rom101[0x53C1B] = 0x08u;
            rom101[0x3004] = 8u;
            /* Glyph 1 at 0x08002060: row 0 = 0x12345678, 0x00000000 */
            rom101[0x2060] = 0x78u; rom101[0x2061] = 0x56u; rom101[0x2062] = 0x34u; rom101[0x2063] = 0x12u;
            ew101[0x5000] = 0x0Au; /* existing low nibble preserved at bitOff=4 */
            RomGbaTextDrawGlyphShifted(ew101, rom101, sizeof(rom101), 1u, 0u);
            assert(ew101[0xA6C0 + 0x18] == 36u); /* 4 + 32 */
            assert(ew101[0x5000] == 0x8Au && ew101[0x5001] == 0x67u && ew101[0x5002] == 0x45u && ew101[0x5003] == 0x23u);
            assert(ew101[0x5004] == 0x01u); /* top nibble shifted into next word */
        }
    } /* cprep101 */

    printf("modern-test: ALL PASSED\n");
    return 0;
}
