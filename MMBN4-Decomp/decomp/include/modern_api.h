/*
 * MMBN4 Portable C Engine Public API (Phase E2 — libmmbn4_modern.a).
 *
 * Single self-contained header declaring the public structs, enums, and
 * 152 portable C functions compiled into build/modern/libmmbn4_modern.a
 * (35 modules under src/modern/).
 *
 * Designed for native host / PC / Wii U / New 3DS / future port consumers.
 */
#ifndef MMBN4_MODERN_API_H
#define MMBN4_MODERN_API_H

#include "battle.h"
#include "gba_io.h"
#include "toolkit.h"

#ifdef __cplusplus
extern "C" {
#endif

/* --- core_progress.c --- */
void CapIncrementGameTimeFrames(struct Toolkit *tk);
u8 GetPlaythrough(const struct Toolkit *tk);
u8 GetPlaythroughTier(const struct Toolkit *tk);
void IncPlaythrough(struct Toolkit *tk);
void SeedRNG(u32 *rng);
u32 StepRNG(u32 *rng);
s32 StepPositiveSignedRNG(u32 *rng);
void EventFlagSet(struct Toolkit *tk, u16 flag);
void EventFlagClear(struct Toolkit *tk, u16 flag);
void EventFlagToggle(struct Toolkit *tk, u16 flag);
int EventFlagTest(const struct Toolkit *tk, u16 flag);

/* --- core_input.c --- */
void Joypad_Poll(struct JoypadState *jp, u16 keyInputReg);
int CheckSoftReset(struct Toolkit *tk, int canReset);
void ZeroFillByWord(void *dst, u32 byteLen);
void CopyBytes(const void *src, void *dst, u32 byteLen);
void CopyWords(const void *src, void *dst, u32 byteLen);

/* --- core_lz77.c --- */
u32 Lz77GetUncompressedSize(const u8 *src, u32 srcLen);
u32 Lz77Decompress(const u8 *src, u32 srcLen, u8 *dst, u32 dstCap);

/* --- core_oam_dma.c --- */
struct OamAttr {
    u16 attr0;
    u16 attr1;
    u16 attr2;
    s16 affine;
};

struct DmaQueueEntry {
    const void *src;
    void *dst;
    u32 control;
};

struct DmaQueue {
    struct DmaQueueEntry entries[32];
    u32 count;
};

void OamClearBuffer(struct OamAttr *oam, u32 count);
void OamSetSprite(struct OamAttr *entry, s16 x, s16 y, u8 shape, u8 size,
                  u16 tile, u8 pal, u8 prio, u8 hFlip, u8 vFlip);
void DmaQueueReset(struct DmaQueue *q);
u32 DmaQueuePush(struct DmaQueue *q, const void *src, void *dst, u32 control);

/* --- core_sound_mgr.c --- */
struct SoundMgrState {
    u8 activeBgm;
    u8 savedBgm;
    u8 muted;
    u8 fadeFrames;
    u8 fanfareActive;
};

void SoundMgrInit(struct SoundMgrState *sm);
u32 SoundMgrPlayBgm(struct SoundMgrState *sm, struct GameState *gs, u8 trackId);
void SoundMgrPlayFanfare(struct SoundMgrState *sm, u8 fanfareId);
u8 SoundMgrResumeBgm(struct SoundMgrState *sm, struct GameState *gs);
u32 SoundMgrTickFade(struct SoundMgrState *sm);

/* --- core_camera.c --- */
struct CameraState {
    s32 x;
    s32 y;
    s32 mapWidth;
    s32 mapHeight;
    u16 shakeFrames;
    s8 shakeAmp;
};

void CameraCenterOn(struct CameraState *cam, s32 targetX, s32 targetY);
void CameraStartShake(struct CameraState *cam, s8 amp, u16 frames);
s32 CameraTickShakeOffset(struct CameraState *cam);

/* --- core_fade.c --- */
u16 Rgb555Pack(u8 r, u8 g, u8 b);
u16 Rgb555FadeColor(u16 color, u8 coeff, u8 toWhite);
void Rgb555FadePalette(const u16 *src, u16 *dst, u32 count, u8 coeff, u8 toWhite);

/* --- core_fixed_math.c --- */
s32 Fx16Mul(s32 a, s32 b);
s32 Fx16Lerp(s32 a, s32 b, s32 t);
s32 MathAbsS32(s32 v);
s32 MathManhattan(s32 x0, s32 y0, s32 x1, s32 y1);
void MathFacingToDelta(u8 dir, s8 *outDx, s8 *outDy);

/* --- core_save.c --- */
void RebuildSavePointers(struct Toolkit *tk, u8 *saveBlockBase, u32 shift);
void XorSaveImage(u8 *ewramImage, u32 byteLen, u32 *keyWordSlot);
u32 ComputeSaveChecksum(const u8 *ewramImage, struct ProgressState *progress, u32 versionKey);
void WriteSaveMagic(struct ProgressState *progress);
int VerifySaveMagic(const struct ProgressState *progress);

/* --- core_inventory.c --- */
const struct BattleChipData *GetChipRecord(const struct BattleChipData *table, u16 chipId);
u16 FolderEntryChipId(u16 entry);
u8 FolderEntryChipCode(u16 entry);
u16 FolderMakeEntry(u16 chipId, u8 code);
u32 ChipPackCountById(const struct Toolkit *tk, u16 chipId);
u32 AddZenny(struct Toolkit *tk, s32 delta);
u32 AddBugFrags(struct Toolkit *tk, s32 delta);
u8 GetItemCount(const struct Toolkit *tk, u8 itemId);
u8 AddItemClamped(struct Toolkit *tk, u8 itemId, u8 amount, u8 cap);

/* --- core_folder.c --- */
struct FolderChipMeta {
    u16 chipId;
    u8 code;
    u8 chipClass;
};

u32 FolderValidate(const struct FolderChipMeta *chips, u32 count,
                   u8 megaLimit, u8 gigaLimit);
u32 FolderCanSetRegular(u8 chipMb, u8 regMemory);
void FolderShuffleDeck(u8 deck[30], u8 regIndex, u32 *rngSeed);

/* --- core_map.c --- */
struct MapWarpTarget {
    u8 mapGroup;
    u8 mapId;
    s16 x;
    s16 y;
    s16 z;
    u8 facing;
};

u16 MapPackKey(u8 mapGroup, u8 mapId);
u32 MapIsCyberworld(u8 mapGroup);
void MapApplyWarp(struct GameState *gs, const struct MapWarpTarget *warp);
u32 MapStepEncounter(u16 *stepCounter, u16 stepDelta, u16 threshold,
                     u8 sneakRunActive, u16 playerMaxHp, u16 enemyMaxHp);

/* --- core_world.c --- */
struct TournamentBracketSlot {
    u8 entrantId;
    u8 roundBits;
    u8 unk02;
    u8 unk03;
};

struct MysteryDataEntry {
    u8 type;
    u8 pad01;
    u16 flag;
    u32 arg1;
    u32 arg2;
};

u8 TournamentGetRound(const u8 *tournamentEntered,
                      const struct TournamentBracketSlot (*brackets)[8],
                      u8 tournamentId);
int MysteryDataSetSlot(struct Toolkit *tk, u16 flag, u8 lo, u8 hi);
u16 MysteryDataGetSlot(const struct Toolkit *tk, u16 flag);
u32 MysteryDataResetList(struct Toolkit *tk, const struct MysteryDataEntry *entries);

/* --- core_shop.c --- */
struct ShopStockEntry {
    u8 type;
    u8 qty;
    u16 id;
    u8 code;
    u8 isNew;
    u16 price;
};

u32 ShopPriceToMoney(u32 shopKind, u16 rawPrice);
struct ShopStockEntry *ShopGetStock(struct Toolkit *tk, u8 shopIndex);
int ShopHasStock(const struct ShopStockEntry *slots, u32 slotCount);
int ShopTakeStock(struct ShopStockEntry *slots, u32 slotCount,
                  u8 type, u16 id, u8 code, int shiftUp);
int ShopRestockItem(struct ShopStockEntry *slots, u32 slotCount, u16 id);

/* --- core_subchips.c --- */
struct SubChipState {
    u8 qty[6];
    u8 maxPerSlot;
    u8 sneakRunActive;
    u8 untrapActive;
    u8 locEnemyActive;
};

u32 SubChipAdd(struct SubChipState *sc, u8 id, u8 amount);
u32 SubChipUseRecovery(struct SubChipState *sc, u8 id, u16 *curHp, u16 maxHp);
u32 SubChipActivateField(struct SubChipState *sc, u8 id);

/* --- core_chip_trader.c --- */
struct TraderPoolEntry {
    u16 chipId;
    u8 code;
    u8 weight;
};

u32 TraderRequiredCost(u8 kind);
u32 TraderCanSpin(u8 kind, u32 available);
const struct TraderPoolEntry *TraderRoll(const struct TraderPoolEntry *pool,
                                         u32 poolLen, u32 *rngSeed);

/* --- core_navicust.c --- */
void NaviCustClearGrid(struct Toolkit *tk);
int NaviCustSetCell(struct Toolkit *tk, u8 x, u8 y, u8 slotIndex);
u8 NaviCustGetCell(const struct Toolkit *tk, u8 x, u8 y);
u32 NaviCustCountPlaced(const struct Toolkit *tk);
int NaviCustOnCommandLine(const struct Toolkit *tk, u8 slotIndex);

/* --- core_navi_stats.c --- */
struct NaviBuildBonuses {
    u16 hpMemoryCount;
    s16 naviCustHpBonus;
    u16 darkChipPenalty;
    u8 customPlus;
    u8 megaFolderPlus;
    u8 gigaFolderPlus;
};

u16 NaviCalcMaxHp(const struct NaviBuildBonuses *b);
u8 NaviCalcCustomHandSize(const struct NaviBuildBonuses *b);
u8 NaviCalcMegaLimit(const struct NaviBuildBonuses *b);
u8 NaviCalcGigaLimit(const struct NaviBuildBonuses *b);

/* --- core_mail.c --- */
struct MailState {
    u8 received[8];
    u8 read[8];
    u8 claimed[8];
};

u32 MailDeliver(struct MailState *ms, u32 id);
u32 MailMarkRead(struct MailState *ms, u32 id);
u32 MailClaimAttachment(struct MailState *ms, u32 id);
u32 MailCountUnread(const struct MailState *ms);

/* --- core_text_script.c --- */
struct TextScriptState {
    const u8 *buf;
    u32 len;
    u32 pos;
    u8 mugshotId;
    u8 textSpeed;
    u8 delayFrames;
    u8 lastOp;
    u16 lastSoundId;
    u16 lastExtArg;
    u32 lineCount;
};

void TextScriptInit(struct TextScriptState *st, const u8 *buf, u32 len);
u32 TextScriptInstrLen(const u8 *buf, u32 len, u32 pos);
u32 TextScriptStep(struct TextScriptState *st, struct Toolkit *tk, u8 *outGlyph);

/* --- core_library.c --- */
u32 LibraryBitTest(const u8 *bits, u32 idx, u32 maxEntries);
u32 LibraryBitSet(u8 *bits, u32 idx, u32 maxEntries);
u32 LibraryCountRecorded(const u8 *bits, u32 maxEntries);
u32 LibraryHasSoulStar(u32 soulMask, u32 requiredCount);

/* --- core_battle_soul.c --- */
enum DoubleSoulId FindDoubleSoulForChip(const struct Toolkit *tk,
                                        const struct BattleChipData *chip,
                                        const u8 soulFlags[12],
                                        u16 usedSoulBits);
const u8 *GetAllDoubleSoulFlags(void);

/* --- core_battle_score.c --- */
u8 RaiseEnemyIdForPlaythrough(u8 enemyId, u8 enemyRankField, u8 playthrough, u8 battleFlags);
s32 ScoreBustingFlinch(s32 flinchCount);
s32 ScoreBustingMovement(s32 moveCount);
s32 ScoreBustingMultiDelete(u8 maxSimultaneousDeletes);
s32 ScoreBustingHpRatio(u16 currentHp, u16 maxHp);
u8 ClampBustingLevel(s32 rawScore);

/* --- core_battle_rewards.c --- */
struct SpPlusReward {
    u32 zenny;
    u32 bugFrags;
};

u8 BattleRewardTierFromBusting(u8 bustingLevel);
u32 BattleScaleZenny(u32 baseZenny, u8 violetEclipse);
struct SpPlusReward BattleRollSpPlusReward(u32 *rngSeed);

/* --- core_battle_grid.c --- */
struct BattlePanel {
    u8 owner;
    u8 state;
    u16 crackTimer;
};

int BattleGridInBounds(u8 col, u8 row);
int BattleGridIndex(u8 col, u8 row);
void BattleGridInitDefault(struct BattlePanel grid[18]);
int BattleIsElementWeakness(u8 attackerElem, u8 defenderElem);
u16 BattleCalcHitDamage(u16 baseDamage, u8 attackerElem, u8 defenderElem, u8 panelState);
void BattlePanelCrack(struct BattlePanel *panel, int forceBreak);
int BattlePanelIsWalkable(const struct BattlePanel *panel, u8 hasAirShoes, u8 hasFloatShoes);

/* --- core_battle_loop.c --- */
struct BattleActorState {
    s16 hp;
    s16 maxHp;
    u16 invFrames;
    u16 hitstunFrames;
    u16 invisFrames;
    u8 guardActive;
    u8 shadowActive;
    u8 barrierKind;
    s16 barrierHp;
    u8 deleted;
};

void BattleActorTickTimers(struct BattleActorState *actor);
s32 BattleActorApplyHit(struct BattleActorState *actor, s32 rawDamage, u32 flags);
s32 BattleActorHeal(struct BattleActorState *actor, s32 amount);

/* --- core_battle_turn.c --- */
struct BattleTurnState {
    u8 phase;
    u8 turnNumber;
    u8 activeSoul;
    u8 soulTurnsLeft;
    u16 customGauge;
    u16 gaugeSpeed;
    u32 totalCombatFrames;
    u8 enemiesAlive;
    u8 playerDeleted;
};

void BattleTurnInit(struct BattleTurnState *bt, u8 enemiesAlive, u16 gaugeSpeed);
void BattleTurnEnterCustom(struct BattleTurnState *bt);
void BattleTurnStartCombat(struct BattleTurnState *bt, u8 newSoulId);
u32 BattleTurnStepCombat(struct BattleTurnState *bt);

/* --- core_chips.c --- */
u8 BusterClampStat(s32 rawStat);
u16 BusterChargeDamage(u8 attackStat);
u16 BusterChargeFrames(u8 chargeStat);
u32 DarkChipApplyHpPenalty(u16 *maxHp, u16 *curHp);
u32 ChipCanSacrificeForSoul(u8 chipElement, u8 chipClass, u8 targetElem);

/* --- core_projectiles.c --- */
struct BattleProjectile {
    u8 active;
    u8 owner;
    u8 piercing;
    s8 dx;
    s8 x;
    s8 y;
    u16 damage;
    u16 moveDelay;
    u16 timer;
};

void ProjectileSpawn(struct BattleProjectile *p, u8 owner, s8 x, s8 y,
                     s8 dx, u16 damage, u16 moveDelay, u8 piercing);
u32 ProjectileStep(struct BattleProjectile *p);
u16 ProjectileCheckHit(struct BattleProjectile *p, u8 targetOwner, s8 tx, s8 ty);

/* --- core_custom_screen.c --- */
struct CustomChipSlot {
    u16 chipId;
    u8 code;
    u8 selected;
};

struct ProgramAdvanceRecipe {
    u16 paChipId;
    u16 chips[3];
    u8 codes[3];
};

int CustomGaugeStep(u16 *gauge, u16 step);
int CustomCanSelectChip(const struct CustomChipSlot *selected, u32 selectedCount, u16 chipId, u8 code);
int CustomMatchesPA(const struct CustomChipSlot *seq, const struct ProgramAdvanceRecipe *recipe);
u16 CustomFindPA(const struct CustomChipSlot *selected, u32 selectedCount,
                 const struct ProgramAdvanceRecipe *recipes, u32 recipeCount, u32 *outStart);

/* --- core_emotion.c --- */
enum EmotionState {
    EMOTION_NORMAL       = 0,
    EMOTION_FULL_SYNCHRO = 1,
    EMOTION_ANGER        = 2,
    EMOTION_ANXIOUS      = 3,
    EMOTION_EVIL         = 4,
    EMOTION_DARK_SOUL    = 5
};

s16 EmotionAdjustKarma(s16 karma, s16 delta);
int EmotionIsEvilKarma(s16 karma);
enum EmotionState EmotionOnCounterHit(enum EmotionState cur, s16 karma);
enum EmotionState EmotionOnTakeHit(enum EmotionState cur, u16 damage, u16 maxHp);
u8 EmotionChipDamageMultiplier(enum EmotionState cur);

/* --- core_enemy_ai.c --- */
u16 BossCalcSpRecordBonus(u32 bestFrames);
u16 BossScaleSpPlusHp(u16 baseHp);
u16 BossScaleSpPlusAtk(u16 baseAtk);
u16 BossScaleSpPlusSpeed(u16 baseSpeed);
u8 BossAdvanceRematchRank(u8 currentRank, u8 bustingLevel, int requireSRank);

/* --- core_virus_ai.c --- */
struct VirusAiState {
    s8 x;
    s8 y;
    u16 attackCooldown;
    u16 moveCooldown;
    u8 guarding;
};

u32 VirusIsAlignedRow(const struct VirusAiState *v, s8 playerY);
u32 VirusTrackRow(struct VirusAiState *v, s8 playerY);
u32 VirusTickMettaurCycle(struct VirusAiState *v, u16 resetFrames);
void VirusPickRandomEnemyPanel(u32 *rngSeed, s8 *outX, s8 *outY);

/* --- core_boss_patterns.c --- */
struct BossPatternState {
    s16 hp;
    s16 maxHp;
    u8 phase;
    u16 auraRegenTimer;
    u16 auraRegenPeriod;
    u16 counterWindow;
};

u8 BossUpdatePhase(struct BossPatternState *b);
u32 BossTickAuraRegen(struct BossPatternState *b, u8 auraActive);
u32 BossCheckCounterHit(struct BossPatternState *b);

/* --- core_status_effects.c --- */
struct BattleStatusState {
    u8 activeStatus;
    u16 durationFrames;
    u8 statusGuard;
};

u32 StatusInflict(struct BattleStatusState *st, u8 statusKind, u16 frames);
void StatusTick(struct BattleStatusState *st);
u32 StatusIsImmobilized(const struct BattleStatusState *st);
s32 StatusApplyHitBonus(struct BattleStatusState *st, s32 damage, u8 isBreak, u8 element);

/* --- core_chip_effects.c --- */
u32 ChipApplyAreaGrab(struct BattlePanel grid[18], u8 attackerOwner);
void ChipApplyGeddon1(struct BattlePanel grid[18]);
u32 ChipApplySanctuary(struct BattlePanel grid[18], u8 owner);

/* --- core_soul_passives.c --- */
u32 SoulGetPassiveFlags(u8 soulId);
u16 SoulGetNullChipBonus(u8 soulId);

/* --- core_overworld_npc.c --- */
u32 OverworldAabbOverlap(s32 ax, s32 ay, s32 ahw, s32 ahh,
                         s32 bx, s32 by, s32 bhw, s32 bhh);
u32 OverworldCanTalkToNpc(s32 px, s32 py, u8 facing,
                          s32 nx, s32 ny, s32 reach, s32 npcRadius);

/* --- core_chip_combo.c --- */
u16 ChipApplyFlatModifiers(u16 baseDamage, u16 flatBonus, u8 panelsStolen);
u16 ChipCalcFinalDamage(u16 baseDamage, u16 flatBonus,
                        enum EmotionState emotion,
                        u8 attackerElem, u8 defenderElem, u8 panelState);

/* --- core_net_security.c --- */
u32 NetCanOpenBlackEarthGate(const struct Toolkit *tk, u32 soulMask,
                             u32 requiredSouls, u16 gateFlag);
u32 NetCanUnlockSecurityCube(const struct Toolkit *tk, u16 openedFlag, u8 keyItemId);
u8 NetResolveTunerTier(const struct Toolkit *tk, u8 tunerSetting);

/* --- core_link_battle.c --- */
u32 NetBattleResolveTiebreak(u16 p1Hp, u16 p1MaxHp, u16 p2Hp, u16 p2MaxHp);
u32 NetBattleIsTurnLimitReached(u8 turnNumber);
u32 NetBattleRecordRoundWin(u8 *p1Wins, u8 *p2Wins, u8 winner, u8 targetWins);

/* --- core_key_items.c --- */
u8 PetApplyRegUp(u8 *regMemory, u8 deltaMb);
u32 PetApplySubMem(u8 *subMemCap);
u32 PetCanRotateColor(u8 spinPartsMask, u8 colorIndex);

/* --- core_friendly_matches.c --- */
u32 FriendlyMatchIsAvailable(const struct Toolkit *tk, u8 currentRound,
                             u8 requiredRound, u16 clearedFlag);
u32 FriendlyMatchResolve(struct Toolkit *tk, u8 playerWon,
                         u16 clearedFlag, u16 soulFlag);
u8 RematchLadderOnWin(u8 currentTier, u8 bustingLevel, u8 isDuo);

/* --- core_navicust_bugs.c --- */
struct NaviCustPartDesc {
    u8 partId;
    u8 color;
    u8 isSolid;
};

u32 NaviCustHasColorClash(const u8 gridPartIds[25], const u8 gridColors[25]);
u32 NaviCustCountDistinctColors(const u8 gridColors[25]);
u32 NaviCustEvalPartBugs(const struct NaviCustPartDesc *desc,
                         u8 touchesCmdLine,
                         const u8 gridPartIds[25],
                         const u8 gridColors[25]);

/* --- core_sprite_anim.c --- */
struct SpriteAnimState {
    u16 frameIndex;
    u16 frameCount;
    u16 timer;
    u8 looping;
    u8 finished;
};

void SpriteAnimInit(struct SpriteAnimState *anim, u16 frameCount,
                    u16 firstDelay, u8 looping);
u32 SpriteAnimStep(struct SpriteAnimState *anim, const u16 *durations);

/* --- core_tournament_bracket.c --- */
u8 BracketQfOpponentSlot(u8 slot);
u32 BracketHasWonRound(const struct TournamentBracketSlot bracket[8],
                       u8 slot, u8 roundIdx);
void BracketMarkRoundWin(struct TournamentBracketSlot bracket[8],
                         u8 slot, u8 roundIdx);
u8 BracketGetChampion(const struct TournamentBracketSlot bracket[8]);

/* --- core_counter_hit.c --- */
u32 DarkChipShouldOffer(u16 curHp, u16 maxHp, enum EmotionState emotion,
                        u8 darkChipsBanned);
u32 BattleResolveCounterHit(struct BossPatternState *boss,
                            struct BattleStatusState *bossStatus,
                            enum EmotionState *playerEmotion,
                            s16 playerKarma);
u32 BattleIsDoubleDamageEmotion(enum EmotionState emotion);
u32 BattleShouldTriggerDarkSoul(s16 karma, u8 usedDarkChipThisTurn);
u8 BattleCalcHpPercent(u16 curHp, u16 maxHp);
u32 BattleIsLowHp(u16 curHp, u16 maxHp);

/* --- core_obstacle.c --- */
struct BattleObstacle {
    u8 active;
    s8 x;
    s8 y;
    s16 hp;
    u16 slideDamage;
};

void ObstacleSpawn(struct BattleObstacle *ob, s8 x, s8 y, s16 hp, u16 slideDamage);
u32 ObstacleTakeDamage(struct BattleObstacle *ob, s32 damage);
u16 ObstaclePushSlide(struct BattleObstacle *ob, s8 dx, s8 targetX, s8 targetY);

/* --- core_save_slots.c --- */
void SaveFormatPlaytime(u32 gameTimeFrames, u8 *outHours, u8 *outMinutes, u8 *outSeconds);
u32 SaveValidateIntegrity(const u8 *ewramImage, struct ProgressState *progress, u32 versionKey);
u32 SaveCountTitleStars(u8 starMask);

/* --- core_cutscene_vm.c --- */
struct CutsceneVmState {
    const u8 *code;
    u32 len;
    u32 pc;
    u16 waitFrames;
    u8 halted;
    u8 lastOp;
};

void CutsceneVmInit(struct CutsceneVmState *vm, const u8 *code, u32 len);
u32 CutsceneVmStep(struct CutsceneVmState *vm);
u32 CutsceneVmIsHalted(const struct CutsceneVmState *vm);
void CutsceneVmHalt(struct CutsceneVmState *vm);
u16 CutsceneVmGetWaitFrames(const struct CutsceneVmState *vm);
void CutsceneVmReset(struct CutsceneVmState *vm);

/* --- core_chip_attacks.c --- */
s32 ChipCannonFindTarget(s8 px, s8 py, const s8 *targetX, const s8 *targetY,
                         const u8 *targetAlive, u32 count);
u32 ChipWideSwordHits(s8 px, s8 py, s8 tx, s8 ty);
u32 ChipLongSwordHits(s8 px, s8 py, s8 tx, s8 ty);
u32 ChipLobBombHits(s8 px, s8 py, s8 throwDist, s8 tx, s8 ty);

/* --- core_boss_duo_bass.c --- */
u32 BossDuoMeteorImpact(struct BattlePanel grid[18],
                        s8 targetX, s8 targetY, s8 playerX, s8 playerY);
u32 BossDuoGigaLaserHits(s8 laserRow, s8 playerX, s8 playerY);
u32 BossBassDarkArmBladeHits(s8 bassX, s8 playerX, s8 playerY);
u32 BossBassAuraBreaks(s32 damage, s32 auraThreshold, u8 isWind);

/* --- core_map_collision.c --- */
struct MapCollisionGrid {
    const u8 *tiles;
    u32 width;
    u32 height;
};

u8 MapGridGetTile(const struct MapCollisionGrid *grid, s32 tx, s32 ty);
u32 MapGridIsWalkable(const struct MapCollisionGrid *grid, s32 tx, s32 ty);
u32 MapGridIsWarpTile(const struct MapCollisionGrid *grid, s32 tx, s32 ty);
u32 MapGridTryStep(const struct MapCollisionGrid *grid, s32 *tx, s32 *ty, u8 dir);

/* --- core_pet_menu.c --- */
struct MenuCursorState {
    u16 cursor;
    u16 scrollTop;
    u16 itemCount;
    u16 visibleRows;
};

void MenuCursorInit(struct MenuCursorState *mc, u16 itemCount, u16 visibleRows);
void MenuCursorMove(struct MenuCursorState *mc, s32 delta);
void MenuCursorPage(struct MenuCursorState *mc, s32 pageDir);
u16 MenuCursorVisibleRow(const struct MenuCursorState *mc);

/* --- core_soul_navi_ai.c --- */
u32 BossGutsPunchCrack(struct BattlePanel grid[18], s8 gutsX, s8 gutsY);
u32 BossProtoStepTarget(s8 playerX, s8 playerY, s8 *outX, s8 *outY);
u32 BossCrossExplosionHits(s8 cx, s8 cy, s8 playerX, s8 playerY);
u32 BossSearchScopeLocks(s8 scopeX, s8 scopeY, s8 playerX, s8 playerY);

/* --- core_npc_vm.c --- */
struct NpcVmState {
    const u8 *code;
    u32 len;
    u32 pc;
    s16 x;
    s16 y;
    s16 z;
    u8 facing;
    u8 spriteId;
    u8 talkIdx;
    u8 hidden;
    u8 halted;
};

void NpcVmInit(struct NpcVmState *vm, const u8 *code, u32 len);
u32 NpcVmStep(struct NpcVmState *vm, struct Toolkit *tk);
u32 NpcVmRun(struct NpcVmState *vm, struct Toolkit *tk, u32 maxSteps);

/* --- core_map_script_vm.c --- */
struct MapScriptVmState {
    const u8 *code;
    u32 len;
    u32 pc;
    u8 halted;
    u32 flagsTouched;
};

void MapScriptVmInit(struct MapScriptVmState *vm, const u8 *code, u32 len);
u32 MapScriptVmStep(struct MapScriptVmState *vm, struct Toolkit *tk);
u32 MapScriptVmRun(struct MapScriptVmState *vm, struct Toolkit *tk, u32 maxSteps);

/* --- core_pa_catalog.c --- */
const struct ProgramAdvanceRecipe *PaCatalogGetRecipes(u32 *outCount);
u16 PaCatalogMatch(const struct CustomChipSlot *selected, u32 selectedCount,
                   u32 *outStart);

/* --- core_soul_navi_ai2.c --- */
s8 BossWindApplyGust(s8 playerX, s8 dir);
void BossThunderOrbStep(s8 *orbX, s8 *orbY, s8 playerX, s8 playerY);
u32 BossRollDestroyChip(u8 *queuedChips);
u16 BossNumberRollDiceDamage(u32 *rngSeed, u16 basePerPip);
u32 BossAquaHoseHits(s8 hitX, s8 hitY, s8 playerX, s8 playerY);

/* --- core_battle_sim.c --- */
struct BattleSimState {
    struct BattlePanel grid[18];
    struct BattleTurnState turn;
    struct BattleActorState player;
    struct BattleActorState enemy;
    struct BattleStatusState playerStatus;
    struct BattleStatusState enemyStatus;
};

void BattleSimInit(struct BattleSimState *sim, s16 playerHp, s16 enemyHp, u16 gaugeSpeed);
s32 BattleSimPlayerAttack(struct BattleSimState *sim, s32 damage, u32 hitFlags);
s32 BattleSimEnemyAttack(struct BattleSimState *sim, s32 damage, u32 hitFlags);
u32 BattleSimTick(struct BattleSimState *sim);

/* --- core_chip_attacks2.c --- */
u32 ChipAreaGrabStealColumn(struct BattlePanel grid[18], u8 allowLastColumn);
u32 ChipShockWaveStep(const struct BattlePanel grid[18], s8 *x, s8 y, s8 dir);
u32 ChipBoomerangPerimeterStep(s8 *x, s8 *y);
s32 ChipBarrierAbsorbHit(s16 *barrierHp, s32 damage, u8 isWind);
u32 ChipInvisTick(u16 *invisFrames);

/* --- core_panel_hazards.c --- */
u32 PanelStepOffCrack(struct BattlePanel grid[18], u8 x, u8 y);
u32 PanelIceSlideStep(const struct BattlePanel grid[18], s8 *x, s8 *y,
                      s8 dx, s8 dy, u8 owner, u8 hasFloatShoes);
s32 PanelApplyLavaDamage(const struct BattlePanel grid[18], u8 x, u8 y,
                         s16 *hp, u8 element, u8 hasFloatShoes);
u32 PanelTickPoisonDamage(const struct BattlePanel grid[18], u8 x, u8 y,
                          s16 *hp, u16 *poisonTimer, u8 hasFloatShoes);
u32 PanelTickGrassHeal(const struct BattlePanel grid[18], u8 x, u8 y,
                       s16 *hp, s16 maxHp, u16 *healTimer, u8 element);

/* --- core_projection_col.c (ROM-traced: 0x08003578..0x08003728) --- */
struct RomCylinderEntry {
    s16 x;
    s16 y;
    s16 z;
    u8 radius;
    u8 height;
    u32 selfMask;
    u32 hitMask;
    u32 *outFlags;
};

struct RomCylinderQueue {
    u32 count;
    struct RomCylinderEntry entries[32];
};

u32 RomWorldToScreenOrtho(s32 worldX, s32 worldY, s32 worldZ,
                          s32 camX, s32 camY, s32 camZ,
                          u8 flipX, s32 *outScreenX, s32 *outScreenY);
u32 RomWorldToScreenIso(s32 worldX, s32 worldY, s32 worldZ,
                        s32 camX, s32 camY, s32 camZ,
                        s32 *outScreenX, s32 *outScreenY);
void RomCylinderColClear(struct RomCylinderQueue *q);
u32 RomCylinderColPush(struct RomCylinderQueue *q,
                       s32 qx, s32 qy, s32 qz,
                       u8 radius, u8 height,
                       u32 selfMask, u32 hitMask, u32 *outFlags);
u32 RomCylinderColTestOverlap(const struct RomCylinderEntry *a,
                              const struct RomCylinderEntry *b);
void RomCylinderColResolveAll(struct RomCylinderQueue *q);

/* --- core_object_list.c (ROM-traced: 0x0800312C..0x080033D4) --- */
struct RomObjectNode;
typedef void (*RomObjectUpdateFn)(struct RomObjectNode *node);

struct RomObjectNode {
    struct RomObjectNode *prev;
    struct RomObjectNode *next;
    u8 flags;
    u8 kind;
    u8 typeId;
    u8 slotIndex;
    RomObjectUpdateFn updateFn;
    void *userData;
};

struct RomObjectList {
    struct RomObjectNode head;
    struct RomObjectNode tail;
    struct RomObjectNode *current;
};

void RomObjectListInit(struct RomObjectList *list);
void RomObjectListInsertTail(struct RomObjectList *list, struct RomObjectNode *node);
void RomObjectListInsertHead(struct RomObjectList *list, struct RomObjectNode *node);
void RomObjectListInsertAfterCurrent(struct RomObjectList *list, struct RomObjectNode *node);
void RomObjectListUnlink(struct RomObjectNode *node);
u32 RomObjectListRunAll(struct RomObjectList *list, u8 gamePaused, u8 hitstopActive);

/* --- core_panel_rom.c (ROM-traced: 0x080091BC, 0x08009740, 0x0800A3A8) --- */
enum RomPanelType {
    ROM_PANEL_NONE      = 0,
    ROM_PANEL_BROKEN    = 1,
    ROM_PANEL_NORMAL    = 2,
    ROM_PANEL_CRACKED   = 3,
    ROM_PANEL_POISON    = 4,
    ROM_PANEL_METAL     = 5,
    ROM_PANEL_GRASS     = 6,
    ROM_PANEL_ICE       = 7,
    ROM_PANEL_LAVA      = 8,
    ROM_PANEL_HOLY      = 9,
    ROM_PANEL_SAND      = 10,
    ROM_PANEL_DARK_HOLE = 11
};

u32 RomPanelBaseFlags(u8 panelType);
void RomBattleLoadFieldLayout(struct BattlePanel grid[18], const u32 rowWords[3]);
u32 RomPanelStep(struct BattlePanel *panel, u16 *timer, u8 actorJustLeft);

/* --- core_math_rom.c (ROM-traced: 0x08000A94..0x080017F8) --- */
u32 RomCountBcdDigits(u32 bcd);
void RomCompactByteArrayFF(u8 *arr, u32 len);
void RomCompactHalfwordArrayFFFF(u16 *arr, u32 len);
u32 RomIsPointInSquareRadius(s32 x1, s32 y1, s32 x2, s32 y2, u32 halfSize);
u32 RomIsPointInCircleRadius(s32 x1, s32 y1, s32 x2, s32 y2, s32 radius);

/* --- core_anim_rom.c (ROM-traced: 0x08002514..0x0800266C, 0x080037FC..0x080038C0) --- */
struct RomPalFxSlot {
    u8 active;
    u8 mode;
    u8 count;
    u8 pad;
    u32 data;
    u32 arg;
};

struct RomPalFxTable {
    struct RomPalFxSlot slots[22];
};

void RomPalFxClearAll(struct RomPalFxTable *tbl);
void RomPalFxSet(struct RomPalFxTable *tbl, u8 slot, u8 mode,
                 u32 data, u8 count, u32 arg);
void RomPalFxStop(struct RomPalFxTable *tbl, u8 slot);
void RomPalFxClearFirst18(struct RomPalFxTable *tbl);
u32 RomPalFxIsActive(const struct RomPalFxTable *tbl, u8 slot);
u32 RomPalFxAnyActive(const struct RomPalFxTable *tbl);

typedef void (*RomScreenFxCallback)(void *arg);

struct RomScreenFxState {
    u8 active;
    RomScreenFxCallback updateFn;
    RomScreenFxCallback endFn;
    void *arg;
};

void RomScreenFxClear(struct RomScreenFxState *fx);
void RomScreenFxStart(struct RomScreenFxState *fx,
                      RomScreenFxCallback updateFn,
                      RomScreenFxCallback endFn,
                      void *arg);
void RomScreenFxStop(struct RomScreenFxState *fx);
void RomScreenFxUpdate(struct RomScreenFxState *fx);
u32 RomScreenFxIsActive(const struct RomScreenFxState *fx);

struct RomOverlayTaskState;
typedef void (*RomOverlayTaskFn)(struct RomOverlayTaskState *ov);

struct RomOverlayTaskDesc {
    RomOverlayTaskFn updateFn;
    RomOverlayTaskFn endFn;
    u32 param;
    u8 keepFlag;
};

struct RomOverlayTaskState {
    u8 active;
    u8 taskId;
    u8 keepFlag;
    u8 dirty;
    u32 param;
};

void RomOverlayTaskClear(struct RomOverlayTaskState *ov);
void RomOverlayTaskStart(struct RomOverlayTaskState *ov, u8 taskId,
                         const struct RomOverlayTaskDesc *table);
void RomOverlayTaskStop(struct RomOverlayTaskState *ov,
                        const struct RomOverlayTaskDesc *table);
void RomOverlayTaskPause(struct RomOverlayTaskState *ov);
void RomOverlayTaskResume(struct RomOverlayTaskState *ov);
void RomOverlayTaskUpdate(struct RomOverlayTaskState *ov,
                          const struct RomOverlayTaskDesc *table);
u32 RomOverlayTaskIsActive(const struct RomOverlayTaskState *ov);

/* --- core_util_rom.c (ROM-traced: 0x080003B0, 0x08000A38..0x08000CA0) --- */
struct RomJoypadState {
    u16 held;
    u16 pressed;
    u16 repeat;
    u16 prevHeld;
    u8 holdCount[10];
    u8 pad;
    u8 repeatTimer;
};

void RomJoypadPoll(struct RomJoypadState *joy, u16 rawKeyInput);
u32 RomBcdConvert(s32 value);
void RomShuffleByteList(u8 *arr, s32 len, u32 swaps, u32 *rngState);
void RomShuffleHalfwordList(u16 *arr, s32 len, u32 swaps, u32 *rngState);
u8 RomPickRandomByte(const u8 *arr, s32 len, u32 *rngState);
void RomSortByteArrayAscending(u8 *arr, s32 len);
u32 RomBcdTime(s32 frames);
u32 RomCapIncrementGameTimeFrames(u32 frames);
void RomFramesToHms(s32 frames, s32 *outHours, s32 *outMins,
                    s32 *outSecs, s32 *outRemFrames);
u32 RomWeightedRandomIndex(const u8 *weights, s32 count, u32 *rngState);

/* --- core_queues_rom.c (ROM-traced: 0x08000702..0x080008F4) --- */
typedef void (*RomSoundCmdFn)(u32 arg0, u32 arg1, u32 arg2);

struct RomSoundEntry {
    u32 arg0;
    u32 arg1;
    u32 arg2;
    RomSoundCmdFn fn;
};

struct RomSoundQueue {
    u32 count;
    struct RomSoundEntry entries[32];
};

void RomSoundQueueClear(struct RomSoundQueue *q);
u32 RomSoundQueueEnqueue(struct RomSoundQueue *q, u32 arg0, u32 arg1, u32 arg2,
                         RomSoundCmdFn fn);
u32 RomSoundQueueProcess(struct RomSoundQueue *q);

typedef void (*RomDmaTransferFn)(const void *src, void *dst,
                                 u32 sizeBytes, u32 mode, u32 ctrl);

struct RomDmaEntry {
    const void *src;
    void *dst;
    u32 sizeBytes;
    u32 ctrl;
    u32 mode;
};

struct RomDmaListItem {
    const void *src;
    void *dst;
    u32 sizeBytes;
};

struct RomDmaQueue {
    u32 count;
    struct RomDmaEntry entries[96];
};

void RomDmaQueueClear(struct RomDmaQueue *q);
u32 RomDmaQueuePush(struct RomDmaQueue *q, const void *src, void *dst,
                    u32 sizeBytes, u32 mode);
u32 RomDmaQueuePushList(struct RomDmaQueue *q,
                        const struct RomDmaListItem *list, u32 mode);
u32 RomDmaQueueProcess(struct RomDmaQueue *q, RomDmaTransferFn transferFn);

/* --- core_tilemap_rom.c (ROM-traced: 0x08001DE8..0x0800238C) --- */
void RomBgTilemapSetEntry(u16 tilemaps[4][1024], u32 bg, u32 x, u32 y, u16 entry);
void RomBgTilemapWriteRowWrap(u16 tilemaps[4][1024], u32 bg, u32 x, u32 y,
                              const u16 *src, s32 count);
void RomBgTilemapWriteColWrap(u16 tilemaps[4][1024], u32 bg, u32 x, u32 y,
                              const u16 *src, s32 count);
void RomCopyTile4bpp(const u32 src[8], u32 dst[8], u32 flipMode);

struct RomTileAnimFrame {
    u32 cmdOrData;  /* 0=stop, 1=loop, 2=jump, else payload/pointer token */
    u32 duration;
    const struct RomTileAnimFrame *jumpTarget;
};

struct RomTileAnimSlot {
    u8 active;
    u8 slotIndex;
    u8 handlerType;
    u8 pad;
    u16 timer;
    const struct RomTileAnimFrame *loopStart;
    const struct RomTileAnimFrame *current;
};

struct RomTileAnimTable {
    struct RomTileAnimSlot slots[18];
};

typedef void (*RomTileAnimHandlerFn)(struct RomTileAnimSlot *slot,
                                     const struct RomTileAnimFrame *frame,
                                     void *userCtx);

void RomTileAnimClearAll(struct RomTileAnimTable *tbl);
void RomTileAnimStart(struct RomTileAnimTable *tbl, u8 slot, u8 handlerType,
                      const struct RomTileAnimFrame *frames,
                      RomTileAnimHandlerFn handler, void *userCtx);
void RomTileAnimStop(struct RomTileAnimTable *tbl, u8 slot);
u32 RomTileAnimIsActive(const struct RomTileAnimTable *tbl, u8 slot);
u32 RomTileAnimUpdateAll(struct RomTileAnimTable *tbl,
                         RomTileAnimHandlerFn handler, void *userCtx);

/* --- core_physics_rom.c (ROM-traced: 0x08001760..0x08001956) --- */
u32 RomIsqrtU32(u32 v);
u8 RomAtan2_8Bit(s32 dyQ16, s32 dxQ16);
u32 RomVecToCardinalDir4(s32 dyQ16, s32 dxQ16);
void RomPolarToCartesian(u8 angle8, s32 radius, s32 *outX, s32 *outY);
void RomCardinalDirToVec(u32 dir4, s32 speed, s32 *outX, s32 *outY);
void RomCalcParabolaVzAndFrames(const s32 *startPos, /* x, y, z; word 4 on one path */
                                s32 targetX, s32 targetY, s32 targetZ,
                                s32 horizSpeed, s32 gravity,
                                s32 *outVz, s32 *outFrames);
void RomCalcParabolaVelFromVz(const s32 startPos[2],
                              s32 targetX, s32 targetY,
                              s32 vz, s32 gravity,
                              s32 *outFrames, s32 *outVx, s32 *outVy);
void RomCalcArcVelocityByApex(const s32 startPos[3],
                              s32 targetX, s32 targetY,
                              s32 apexHeightPx, s32 halfFrames,
                              s32 *outVx, s32 *outVy, s32 *outVz,
                              s32 *outGravity, u32 *outDir8);
void RomCalcArcVelocityByFrames(const s32 startPos[3],
                                s32 targetX, s32 targetY, s32 targetZ,
                                s32 frames, s32 gravity,
                                s32 *outVx, s32 *outVy, s32 *outVz);

/* --- core_bgscroll_rom.c (ROM-traced: 0x08001CD8, 0x08001D80, 0x08001ED0..0x08001F88) --- */
struct RomBlendRegs {
    u16 bldcnt;
    u16 bldalpha;
    u16 bldy;
    u16 pad;
};

struct RomRenderRegs {
    u16 dispcnt;
    u16 mosaic;
    u16 bgcnt[4];
    u16 bgOfs[4][2]; /* [bg][0]=HOFS, [bg][1]=VOFS */
    u16 affine[16];  /* BG2PA..BG3Y */
};

struct RomBgScrollState {
    s32 acc0;
    s32 acc1;
};

enum RomBgScrollMode {
    ROM_BGSCROLL_NONE            = 0,
    ROM_BGSCROLL_BG1_DIAG_LEFT_UP = 1,
    ROM_BGSCROLL_BG3_DIAG_LEFT_UP = 2,
    ROM_BGSCROLL_BG3_UP          = 3,
    ROM_BGSCROLL_BG1_UP          = 4,
    ROM_BGSCROLL_BG1_DOWN        = 5,
    ROM_BGSCROLL_BG3_DOWN        = 6,
    ROM_BGSCROLL_BG1_RIGHT       = 7,
    ROM_BGSCROLL_BG1_LEFT        = 8,
    ROM_BGSCROLL_BG3_LEFT        = 9,
    ROM_BGSCROLL_BG1_ACCEL_LEFT  = 10
};

void RomBlendRegsClear(struct RomBlendRegs *bld);
void RomRenderRegsClear(struct RomRenderRegs *regs);
void RomBgScrollReset(struct RomBgScrollState *st);
void RomBgScrollStep(struct RomBgScrollState *st, struct RomRenderRegs *regs,
                     enum RomBgScrollMode mode);

/* --- core_oam_rom.c (ROM-traced: 0x080028C4..0x0800309C) --- */
struct RomSpriteObj {
    u8 animIndex;
    u8 animDelay;
    u8 animStatus;
    u8 flags;
    u8 paletteIndex;
    u8 pad05;
    u16 flashColor;
    u16 vramTile;
    u16 pad0A;
    u16 screenX;
    u16 screenY;
    u8 attr0Lo;
    u8 attr0Hi;
    u8 attr1Lo;
    u8 attr1Hi;
    u8 attr2Lo;
    u8 attr2Hi;
    u16 flags16;
    const u8 *spriteData;
    const u8 *curFrameTiles;
    u32 frameMeta[2];
    s32 lastTileOffset;
    u32 subOamMask;
    u32 field30;
    const u16 *customPalettePtr;
};

struct RomSpriteCache {
    u8 count;
    u16 keys[8];
    const void *ptrs[8];
};

void RomSpriteObjInit(struct RomSpriteObj *sp, const u8 *archiveBase);
void RomSpriteObjSetPaletteIndex(struct RomSpriteObj *sp, u8 palIdx);
u8 RomSpriteObjGetPaletteIndex(const struct RomSpriteObj *sp);
void RomSpriteObjSetAnimIndex(struct RomSpriteObj *sp, u8 animIdx);
void RomSpriteObjSetPaletteBank(struct RomSpriteObj *sp, u8 bank0to15);
u8 RomSpriteObjGetPaletteBank(const struct RomSpriteObj *sp);
void RomSpriteObjClearPaletteBank(struct RomSpriteObj *sp);
u8 RomSpriteObjGetAnimFrameStatus(const struct RomSpriteObj *sp);
void RomSpriteObjSetPriority(struct RomSpriteObj *sp, u8 prio0to3);
void RomSpriteObjPauseAnim(struct RomSpriteObj *sp);
void RomSpriteObjResumeAnim(struct RomSpriteObj *sp);
void RomSpriteObjSetFlashColor(struct RomSpriteObj *sp, u16 rgb555);
u16 RomSpriteObjGetFlashColor(const struct RomSpriteObj *sp);
void RomSpriteObjSetMosaic(struct RomSpriteObj *sp, u8 enable);
void RomSpriteObjEnableMosaic(struct RomSpriteObj *sp, u16 *mosaicReg, u32 size, u32 attrBits);
u8 RomSpriteObjGetMosaic(const struct RomSpriteObj *sp, const u16 *mosaicReg, u8 *enabledOut);
void RomSpriteObjSetFlip(struct RomSpriteObj *sp, u8 flip2bit);
u8 RomSpriteObjGetFlip(const struct RomSpriteObj *sp);
void RomSpriteObjSetSubOamBit(struct RomSpriteObj *sp, u32 bitIndex);
void RomSpriteObjClearSubOamBit(struct RomSpriteObj *sp, u32 bitIndex);

void RomSpriteCacheInit(struct RomSpriteCache *cache);
u32 RomSpriteCacheInsert(struct RomSpriteCache *cache, u16 key, const void *dataPtr);
const void *RomSpriteCacheLookup(const struct RomSpriteCache *cache, u16 key);

/*
 * C-2 batch 6 (2026-12-26): the object list, object allocation and sprite cache
 * on the game's own RAM (core_object_list_rom.c, core_sprite_cache_rom.c).
 * `ewram` is a host image of EWRAM; u32 addresses are GBA addresses. The
 * functions return 0 (lookup: -1) and write nothing for a pointer outside
 * EWRAM.
 */
#define ROM_OBJLIST_HEAD_ADDR    0x02009E40u
#define ROM_OBJLIST_TAIL_ADDR    0x0200A4C0u
#define ROM_OBJLIST_CURRENT_ADDR 0x0200B48Cu
#define ROM_AFFINE_ALLOC_ADDR    0x0200A42Cu
#define ROM_SPRITE_CACHE_ADDR    0x0200F720u
#define ROM_OBJLIST_AFTER        1
#define ROM_OBJLIST_TAIL         2

struct RomGbaObjDelete {
    u32 prev, next;                             /* the unlinked node's neighbours */
    u32 spriteOff, spriteMode;                  /* obj[2] & 0xF0; sprite[0x11] */
    u32 affineSlot, affineBit, affineMask;      /* set only if freedAffine */
    u32 freedAffine;
};
struct RomGbaObjPool {                          /* 16-byte ROM record at 0x08003268 + 16 * kind */
    u32 maskAddr, first, end;
    u8 stride, clearSize, flags;
};
struct RomGbaObjSpawn {
    u32 obj;                                    /* 0 = pool full */
    u32 bit, scanEnd;
};

void RomGbaObjListInit(u8 *ewram);
int RomGbaObjListInsertTail(u8 *ewram, u32 node, u32 *lastOut);
int RomGbaObjListInsertHead(u8 *ewram, u32 node, u32 *firstOut);
int RomGbaObjListInsertAfterCurrent(u8 *ewram, u32 node, u32 *curOut, u32 *otherOut);
int RomGbaObjListValid(const u8 *ewram, u32 node);
int RomGbaObjDelete(u8 *ewram, u32 obj, u32 maskAddr, struct RomGbaObjDelete *res);
int RomGbaObjSpawnCommon(u8 *ewram, const struct RomGbaObjPool *pool, const u32 params[5],
                         struct RomGbaObjSpawn *res);
int RomObjectRunnerGate(u8 flags, u8 paused, int hitstop);
int RomGbaSpriteCacheInit(u8 *ewram, u32 cache, u32 dataAddr);
int RomGbaSpriteCacheLookup(const u8 *ewram, u32 cache, u32 key, u32 *dataOut, u32 *lastKeyOut);
int RomGbaSpriteCacheClearNextSlot(u8 *ewram, u32 cache);

/* --- core_battle_field_rom.c (ROM-traced: 0x08009AEC..0x08009BF0, 0x0800B230..0x0800B272, 0x080185E0) --- */
struct RomObstacleRegistry {
    void *slots[6]; /* [0..2]=player (2 FIFO + 1 special), [3..5]=enemy */
};

struct RomBarrierSpec {
    u16 hp;
    u16 auraThreshold;
    u16 durationFrames;
};

u32 RomPanelCrack(u8 *panelType, u32 *panelFlags, u8 ignoreMetal);
u32 RomPanelBreakFree(u8 *panelType, u32 *panelFlags);
u32 RomPanelBreak(u8 *panelType, u32 *panelFlags);
void RomObstacleRegistryClear(struct RomObstacleRegistry *reg);
void *RomObstacleRegistryAdd(struct RomObstacleRegistry *reg, void *obj,
                             u32 side, u32 specialSlot);
u32 RomObstacleRegistryRemove(struct RomObstacleRegistry *reg, const void *obj);
struct RomBarrierSpec RomBarrierGetSpec(u8 kind);

/* --- core_form_rom.c (ROM-traced: 0x0800B924..0x0800BFC0) --- */
struct RomBattleAiFormState {
    u8 activeForm;
    u8 turnCount;
    u8 maxTurns;
    u8 attackState;
    u8 attackSubA;
    u8 attackSubB;
    u16 durationFrames;
    u16 attackTimerA;
    u16 attackTimerB;
    u8 loadout[4];
    u32 aiRequests;
};

u32 RomChipIdToSoulId(u32 chipId, u8 chipUniteClass);
u8 RomFormGetMaxTurns(u8 form);
u16 RomFormGetDurationFrames(u8 form);
void RomBattleIncrementTurnCounts(struct RomBattleAiFormState sides[2]);
void RomBattleApplyFormTimers(struct RomBattleAiFormState *st, u8 form);
u8 RomBattleCounterWindowFrames(u8 battleKind);
void RomBattleLoadFormLoadout(struct RomBattleAiFormState *st, u8 form,
                              const u8 formLoadout4[4],
                              u8 busterPlain, u8 busterCharge);
void RomBattleAttackEndClear(struct RomBattleAiFormState *st);
void RomBattleAiRequestsClear(struct RomBattleAiFormState *st, u32 clearMask);

/* --- core_actor_status_rom.c (ROM-traced: 0x0800AB92..0x0800C964) --- */
s16 RomBattleSubHpClamped(s16 hp, s32 damage);
u32 RomBattleCanMove(u32 statusFlags, u32 blockMask, u8 onHoldingPanel, u8 isFloating);
u32 RomBattleConfuseStep(u16 *confuseTimer, u32 *statusFlags, u32 confuseBit);
u32 RomBattlePanelDirection(s32 dstCol, s32 dstRow, s32 srcCol, s32 srcRow);
void RomBattleActorHide(u16 *invisTimer, u32 *statusFlags, u8 *objFlags, u16 frames);
void RomBattleActorShow(u16 *invisTimer, u32 *statusFlags);
void RomBattleActorInvisOnHit(u16 *invisTimer, u32 hitsMask);
u32 RomBattleActorInvisStep(u16 *invisTimer, u32 *statusFlags, u32 cancelMask);
u8 RomFormGetElement(u8 form);

/* --- core_battle_col_rom.c (ROM-traced: 0x08012DCE..0x08013054) --- */
struct RomBattleColState {
    u8 barrierKind;
    u8 poisonTick;
    u16 barrierHp;
    u16 barrierAura;
    u16 barrierFrames;
    u16 pendingPoisonDmg;
    u32 statusBits;  /* +0x64 */
    u32 statusBits2; /* +0x68 */
};

void RomBattleColClear(struct RomBattleColState *col);
void RomBattleBarrierSet(struct RomBattleColState *col, u8 kind);
void RomBattleBarrierClear(struct RomBattleColState *col);
u32 RomBattleBarrierCheckWindStrip(struct RomBattleColState *col, u32 hitFlags);
void RomBattleSetStatusBits(struct RomBattleColState *col, u32 mask);
void RomBattleClearStatusBits(struct RomBattleColState *col, u32 mask);
u32 RomBattleGetStatusBits(const struct RomBattleColState *col);
void RomBattleSetStatusBits2(struct RomBattleColState *col, u32 mask);
void RomBattleClearStatusBits2(struct RomBattleColState *col, u32 mask);
u32 RomBattleGetStatusBits2(const struct RomBattleColState *col);
u32 RomBattleWoodSoulGrassHeal(u8 timeStopped, u8 panelType, u8 activeForm, u8 healTickTimer);
u32 RomBattlePoisonAndGrassStep(struct RomBattleColState *col,
                                u8 timeStopped, u8 actorActive,
                                u8 panelType, u8 actorElement,
                                u8 grassHealTimer);

/* --- core_chip_pack_rom.c (ROM-traced: 0x0801913E..0x08019538) --- */
struct RomChipPackEntry {
    u8 counts[4];
    u8 reserved[8];
};

struct RomChipPack {
    struct RomChipPackEntry entries[320]; /* 0xF00 bytes */
};

void RomChipPackInit(struct RomChipPack *pack);
u32 RomChipPackGive(struct RomChipPack *pack, u32 chipId, u32 codeSlot, u8 qty);
u32 RomChipPackTake(struct RomChipPack *pack, u32 chipId, u32 codeSlot, u8 qty);
u8 RomChipPackCount(const struct RomChipPack *pack, u32 chipId, u32 codeSlot);
u32 RomChipPackCountById(const struct RomChipPack *pack, u32 chipId);
u32 RomSpChipPowerTier(u16 bestDeletionFrames, u8 forceMidTier);
u32 RomDsChipPowerColumn(u32 totalDarkHoles);

/* --- core_battle_queue_rom.c (ROM-traced: 0x08007948..0x08007F8C) --- */
struct RomBattleInputState {
    u16 reserved;
    u16 held;
    u16 pressed;
    u16 released;
};

struct RomBattleTurnQueue {
    u8 slots[8]; /* 0xFF = empty */
};

u32 RomBattleIsTimeStop(u32 battleFlags);
void RomBattleInputClear(struct RomBattleInputState sides[2]);
void RomBattleInputUpdate(struct RomBattleInputState sides[2], u32 side, u16 newHeld);
void RomBattleSideCountDown(u8 sideAliveCount[2], u32 side);
u32 RomBattleScaleByPlaythrough(u8 baseVal, u8 recordFlags, u8 playthrough);
void RomBattleQueueClear(struct RomBattleTurnQueue *q);
u32 RomBattleQueueIsHead(const struct RomBattleTurnQueue *q, u8 actorId);
u32 RomBattleQueueEnter(struct RomBattleTurnQueue *q, u8 actorId);
void RomBattleQueueLeave(struct RomBattleTurnQueue *q, u8 actorId);

/* --- core_busting_rom.c (ROM-traced: 0x08007EEC..0x08008558) --- */
struct RomBattleStats {
    u8 stats[2][8]; /* 0x0203DC80: 2 sides x 8 bytes */
};

struct RomMultiDeleteState {
    u8 maxMultiDelete; /* battle_ctx[0x1B] */
    u8 curMultiDelete; /* battle_ctx[0x1C] */
    u8 windowFrames;   /* battle_ctx[0x1D] */
    u8 pad;
};

struct RomBustingInput {
    u32 category;      /* 0=virus, 1=boss/navi, 2=PvP/link */
    u32 side;          /* 0 or 1 */
    s32 elapsedFrames;
    u8 maxMultiDelete;
    u8 hasSelfActor;
    u8 hasOppActor;
    u8 pad;
    u16 selfHp;
    u16 selfMaxHp;
    u16 oppMaxHp;
    u16 pad2;
};

u16 RomBattleGetModeFlags(u8 modeId);
void RomBattleStatsClear(struct RomBattleStats *st);
void RomBattleStatSet(struct RomBattleStats *st, u32 side, u32 statIdx, u8 value);
u8 RomBattleStatGet(const struct RomBattleStats *st, u32 side, u32 statIdx);
void RomBattleStatAdd(struct RomBattleStats *st, u32 side, u32 statIdx, u8 delta);
void RomBattleStatSub(struct RomBattleStats *st, u32 side, u32 statIdx, u8 delta);
void RomMultiDeleteRecordKill(struct RomMultiDeleteState *md);
s32 RomMultiDeleteStep(struct RomMultiDeleteState *md);
u8 RomBattleFindBossIndex(u8 encounterId);
s32 RomBattleEval3RoundMatch(u8 p0Wins, u8 p1Wins, u8 roundsPlayed);
u32 RomBattleScoreBustingLevel(const struct RomBattleStats *stats,
                               const struct RomBustingInput *in);
u32 RomBattleCalcBustingLevel(const struct RomBattleStats *stats,
                              const struct RomBustingInput *baseIn,
                              u32 bgOrMode, u8 modeId,
                              u8 localSide, u8 matchWinnerFlag);

/* --- core_save_gate_rom.c (ROM-traced: 0x08006338..0x08006642) --- */
struct RomSaveXorKeys {
    u8 key0; /* items:   RS 0x2C / BM 0x71 */
    u8 key1; /* chips:   RS 0x64 / BM 0x47 */
    u8 key2; /* library: RS 0x38 / BM 0x8E */
    u8 key3; /* NCP:     RS 0x43 / BM 0x31 */
};

typedef u32 (*RomTestEventFlagFn)(void *ctx, u32 flagId);

struct RomSaveXorKeys RomSaveGetXorKeys(u32 isBlueMoon);
void RomSaveScrambleImage(u8 *buf, u32 len, u32 keyOffset, u32 keyWord);
void RomSaveWriteXorKey(const u8 *keyTable, u8 *shadowTable, u32 id, u8 xorKey);
void RomSaveRevokeXorKey(const u8 *keyTable, u8 *shadowTable, u32 id, u8 xorKey);
u32 RomSaveCheckXorKey(const u8 *keyTable, const u8 *shadowTable, u32 id, u8 xorKey);
u32 RomSaveCheckChipGateCode(const u8 *chipKeys, const u8 *chipShadow,
                             u32 chipId, const u8 chipCodes[4], u8 code,
                             u8 xorKey1);
u32 RomSaveCheckChipGateCodeOwned(const u8 *chipKeys, const u8 *chipShadow,
                                  u32 chipId, const u8 chipCodes[4], u8 code,
                                  u8 ownedCount, u8 xorKey1);
u32 RomSaveCheckChipOrLibGate(const u8 *chipKeys, const u8 *chipShadow,
                              const u8 *libKeys, const u8 *libShadow,
                              u32 chipId, u8 xorKey1, u8 xorKey2);
u32 RomSaveCheckLibChipGateCode(const u8 *chipKeys, const u8 *chipShadow,
                                const u8 *libKeys, const u8 *libShadow,
                                u32 chipId, const u8 chipCodes[4], u8 code,
                                u8 xorKey1, u8 xorKey2);
u32 RomSaveComputeU32Shadow(u32 value, u32 salt);
u32 RomSaveCheckU32Shadow(u32 value, u32 salt, u32 shadow);
u32 RomSaveCheckAllChipKeys(const u8 *chipKeys, const u8 *chipShadow,
                            const u8 *libKeys, const u8 *libShadow,
                            u8 xorKey1, u8 xorKey2,
                            RomTestEventFlagFn testFlag, void *flagCtx);

/* --- core_karma_rom.c (ROM-traced: 0x0800F49C..0x0800F730) --- */
enum RomEmotionKind {
    ROM_EMOTION_NORMAL       = 0,
    ROM_EMOTION_ANXIOUS      = 1,
    ROM_EMOTION_FULL_SYNCHRO = 2,
    ROM_EMOTION_ANGER        = 3,
    ROM_EMOTION_FORM         = 4,
    ROM_EMOTION_EVIL         = 5
};

struct RomKarmaUpdateInput {
    u16 curKarma;
    u16 baseMaxHp;
    u32 bgOrMode;
    u32 scaledBgOrMode;
    u8 recordFlags;
    u8 darkAttackUsed;
    u8 darkSupportUsed;
    u8 soulUsed;
    u8 lightBonusFlag;
    u8 pad[3];
};

u32 RomBattleGetEmotion(u8 moodByte, u8 formId, u16 angerTimer);
u8 RomMoodSet(u8 curMood, u8 newMood, u8 locked);
u8 RomMoodAddClampedFF(u8 curMood, u32 delta, u8 locked);
u8 RomMoodAddClampedFE(u8 curMood, u32 delta, u8 locked);
u8 RomMoodSubClamped1(u8 curMood, u32 delta, u8 locked);
u8 RomKarmaToInitialMood(s32 karma, u32 forceFullSynchro);
u16 RomKarmaPostBattleUpdate(const struct RomKarmaUpdateInput *in);
u32 RomDarkChipDrainMaxHp(u16 *baseMaxHp, u16 *darkHpDrained,
                          u8 recordFlags, u32 bgOrMode,
                          u8 darkAttackUsed, u8 darkSupportUsed);

/* --- core_panel_query_rom.c (ROM-traced: 0x08009E98..0x0800A2AA) --- */
struct RomPanelCell {
    u8 type;
    u8 owner;
    u16 pad;
    u32 flags;
};

struct RomPanelGrid {
    struct RomPanelCell cells[3][6]; /* [y-1][x-1] for 1<=x<=6, 1<=y<=3 */
};

u32 RomPanelInBounds(s32 x, s32 y);
u32 RomPanelMatchesMasks(u32 flags, u32 reqMask, u32 forbidMask);
u32 RomPanelIsFloor(u32 flags);
u32 RomPanelCountByTypeOwner(const struct RomPanelGrid *g, u8 type, u8 owner);
u32 RomPanelCountNotTypeByOwner(const struct RomPanelGrid *g, u8 excludedType, u8 owner);
u32 RomPanelCollectMatchingExcept(const struct RomPanelGrid *g,
                                  u32 reqMask, u32 forbidMask,
                                  s32 exclX, s32 exclY,
                                  u8 outPacked[18]);
u32 RomPanelCollectMatching(const struct RomPanelGrid *g,
                            u32 reqMask, u32 forbidMask,
                            u8 outPacked[18]);
u32 RomPanelCollectColExceptRow(const struct RomPanelGrid *g, s32 x, s32 exclY,
                                u32 reqMask, u32 forbidMask, u8 outPacked[3]);
u32 RomPanelCollectExceptRow(const struct RomPanelGrid *g, s32 exclY,
                             u32 reqMask, u32 forbidMask, u8 outPacked[18]);
u32 RomPanelCollectCol(const struct RomPanelGrid *g, s32 x,
                       u32 reqMask, u32 forbidMask, u8 outPacked[3]);
u32 RomPanelCollectRow(const struct RomPanelGrid *g, s32 y,
                       u32 reqMask, u32 forbidMask, u8 outPacked[6]);
u32 RomPanelCollectExceptCol(const struct RomPanelGrid *g, s32 exclX,
                             u32 reqMask, u32 forbidMask, u8 outPacked[18]);
u32 RomPanelFindFrontmostInRow(const struct RomPanelGrid *g, u32 side, s32 y,
                               u32 reqMask, u32 forbidMask);
u32 RomPanelFindFrontmostCol(const struct RomPanelGrid *g, u32 side,
                             u32 reqMask, u32 forbidMask);
u32 RomPanelCollectFrontlineOwned(const struct RomPanelGrid *g, u32 side,
                                  u32 reqMask, u32 forbidMask,
                                  u8 outPacked[3]);

/* --- core_battle_target_rom.c (ROM-traced: 0x0800F734..0x0800FC94) --- */
u32 RomBattlePickRandomPanel(const struct RomPanelGrid *g, u32 side,
                             s32 curX, s32 curY, u32 rngVal,
                             s32 *outX, s32 *outY);
u32 RomBattlePickRandomRelPattern(const struct RomPanelGrid *g, u32 side,
                                  s32 originX, s32 originY,
                                  const s8 *relPairs,
                                  u32 reqMask, u32 forbidMask,
                                  u32 rngVal, s32 *outX, s32 *outY);
u32 RomBattlePickRandomAbsList(const struct RomPanelGrid *g,
                               const u8 *absPairs,
                               u32 reqMask, u32 forbidMask,
                               u32 rngVal, s32 *outX, s32 *outY);
u32 RomBattlePickPanelNearestEnemyRow(const struct RomPanelGrid *g, u32 side,
                                      s32 curX, s32 curY, u32 rngVal,
                                      s32 *outX, s32 *outY);
u32 RomBattlePickRandomAdjVertical(const struct RomPanelGrid *g, u32 side,
                                   s32 curX, s32 curY, u32 rngVal,
                                   s32 *outX, s32 *outY);
u32 RomBattlePickRandomFreePanel(const struct RomPanelGrid *g, u32 side,
                                 u32 reqMask, u32 forbidMask,
                                 u32 rngVal, s32 *outX, s32 *outY);
u32 RomBattlePickRandomEnemyPanel(const struct RomPanelGrid *g, u32 side,
                                  u32 rngVal, s32 *outX, s32 *outY);
u32 RomBattleRowPanelAcross(const struct RomPanelGrid *g, u32 side, s32 y);

/* --- core_navi_stats_rom.c (ROM-traced: 0x0800D742..0x0800DB1C) --- */
struct RomNaviBattleStatsTable {
    u8 side[2][0x40]; /* 0x0203BEC0: 2 sides x 64 bytes */
};

struct RomNaviPassiveOut {
    u32 statusBits;
    u8 busterAtk;
    u8 busterSpd;
    u8 busterChg;
    u8 collRegion; /* 0x10 with AirShoes, 0x01 without */
};

void RomNaviBattleStatsClear(struct RomNaviBattleStatsTable *tbl);
void RomNaviStatSetU8(struct RomNaviBattleStatsTable *tbl, u32 side, u32 offset, u8 val);
u8 RomNaviStatGetU8(const struct RomNaviBattleStatsTable *tbl, u32 side, u32 offset);
void RomNaviStatSetU16(struct RomNaviBattleStatsTable *tbl, u32 side, u32 offset, u16 val);
u32 RomNaviStatGetU16(const struct RomNaviBattleStatsTable *tbl, u32 side, u32 offset);
u32 RomGbaNaviStatAddr(u32 tableBaseAddr, u32 side, u32 offset);
u8  RomGbaNaviStatGetU8(const u8 *ewram, u32 tableBaseAddr, u32 side, u32 offset);
void RomGbaNaviStatSetU8(u8 *ewram, u32 tableBaseAddr, u32 side, u32 offset, u8 val);
u32 RomGbaNaviStatGetU16(const u8 *ewram, u32 tableBaseAddr, u32 side, u32 offset);
void RomGbaNaviStatSetU16(u8 *ewram, u32 tableBaseAddr, u32 side, u32 offset, u16 val);
void RomBattleApplyNaviPassives(const struct RomNaviBattleStatsTable *tbl, u32 side,
                                struct RomNaviPassiveOut *out);
void RomBattleResetFormPassives(const struct RomNaviBattleStatsTable *tbl, u32 side,
                                struct RomNaviPassiveOut *out);
u32 RomBattleStepFullSynchroAndUndershirt(struct RomNaviBattleStatsTable *tbl, u32 side,
                                          u8 subState, u16 hp, u16 angerTimer,
                                          u32 *statusBits);
void RomBattleApplySoulPassives(struct RomNaviBattleStatsTable *tbl, u32 side,
                                struct RomNaviPassiveOut *out);

/* --- core_navicust_rom.c (ROM-traced: 0x08046F68..0x0804767A) --- */
struct RomNaviCustProgramDesc {
    u8 isPlusPart; /* 0 = solid program (must touch row 2), 1 = plus part (must avoid row 2) */
    u8 color;
    u8 bugId;      /* 0..15 */
    u8 pad;
    u8 shape[25];  /* 5x5 occupancy mask centered at (2,2) */
};

struct RomNaviCustPlaced {
    u8 progId;     /* 0 = empty slot */
    u8 pad;
    u8 x;          /* center X (0..4) */
    u8 y;          /* center Y (0..4) */
    u8 rot;        /* 0..3 */
    u8 pad2[3];
};

u8 RomNaviCustGetCell(const u8 grid[25], s32 x, s32 y);
void RomNaviCustRotateShape5x5(const u8 src[25], u32 rot0to3, u8 dst[25]);
void RomNaviCustPlaceOnGrid(u8 grid[25], u8 slotIdx,
                            const u8 shape5x5[25], u32 rot0to3,
                            s32 centerX, s32 centerY);
void RomNaviCustRemoveFromGrid(u8 grid[25], u8 slotIdx);
void RomNaviCustCompileBugs(const u8 grid[25],
                            const struct RomNaviCustPlaced placed[25],
                            const struct RomNaviCustProgramDesc *progTable,
                            u32 progCount, u8 colorCount,
                            u8 outBugCounts[16]);

/* --- core_pa_rom.c (ROM-traced: 0x0801F390..0x0801F547) --- */
struct RomPaRecipe {
    u8 count;          /* 3..5 chips */
    u8 kind;           /* 0 = sequential code (ROW), !=0 = ordered chip IDs (LISTED) */
    u16 resultChipId;  /* resulting PA chip ID (0x140..0x15F) */
    u16 chipIds[5];    /* kind 0 uses chipIds[0]; kind != 0 uses chipIds[0..count-1] */
};

struct RomPaMatch {
    u8 matchStart;
    u8 matchLen;
    u8 collapsedCount;
    u8 pad;
    u16 resultChipId;
    u16 libraryFlag;     /* 0x1800..0x181F or 0xFFFF */
    u16 collapsedIds[5]; /* unused slots filled with 0xFFFF */
};

u32 RomPaCheckRow(const u16 *chipIds, const u16 *chipCodes,
                  const struct RomPaRecipe *recipe);
u32 RomPaCheckListed(const u16 *chipIds, const struct RomPaRecipe *recipe);
u16 RomPaLibraryEventFlag(u16 paChipId);
u32 RomPaCheckHand(const u16 *packedHand, u32 handCount,
                   const struct RomPaRecipe *recipes, u32 recipeCount,
                   struct RomPaMatch *outMatch);

/* --- core_damage_rom.c (ROM-traced: 0x08012C94..0x080131E2) --- */
struct RomBarrierState {
    u8 kind;          /* 0=none, 1..3=barrier/aura, 4=regenerating aura (180f -> 150 HP) */
    u8 pad;
    u16 hp;           /* coll[+0x20] */
    u16 minThreshold; /* coll[+0x22] (minimum hit required to damage aura) */
    u16 timer;        /* coll[+0x24] (0xFFFF = permanent) */
};

u32 RomElemWeaknessShift(u8 defenderElem, u8 attackerElem);
u32 RomEmotionDamageScaleQ4(u8 defenderCounterFlag, u8 attackerChipFlags, u32 attackerEmotion);
u16 RomPanelElemBonusDamage(u8 panelType, u8 attackElem, u16 basePower);
u32 RomSumElemDamages(const u16 elemDmg[5], u8 panelType);
u32 RomBarrierStepAndAbsorb(struct RomBarrierState *b, u32 hitBits,
                            const u16 elemDmg[5], u8 panelType, u8 timeStop);
s32 RomLavaPanelStep(u8 panelType, u8 actorActive, u8 actorElem, u8 formId,
                     u32 statusBits, u8 timeStop, u8 *outResetPanelToNormal);

/* --- core_encounter_rom.c (ROM-traced: 0x080F5370, 0x08018960, 0x080189E8) --- */
struct RomEncounterStepState {
    u16 stepCounter;   /* walk state +0x26 */
    u16 lastCheckStep; /* walk state +0x28 */
};

u8 RomEncounterGetRateClass(u8 mapGroup, u8 mapId);
u8 RomEncounterGetThreshold(u16 stepCounter, u8 rateClass);
u32 RomEncounterIsEnemyWeak(u16 baseMaxHp, u32 scaledBgOrMode);
u32 RomEncounterCheckStep(struct RomEncounterStepState *st,
                          u8 mapGroup, u8 mapId,
                          u8 forceClass0Flag, u32 rngVal);

/* --- core_custom_pick_rom.c (ROM-traced: 0x0801F9E0..0x0802033C) --- */
void RomCustomRecomputeSelectable(const u16 *pickedChips, const u8 *pickedIsSoul,
                                  u32 pickCount,
                                  const u16 handChips[10], u8 handFlags[10]);
u32 RomCustomComputeRefillCount(u8 customHandSize, u8 deckRemaining, u8 pickedCount,
                                u8 hasRegChip, u8 slot0Picked, u8 *outRegChipLocked);
u16 RomCustomPickGate(u16 packedChip, u32 gatePassed, u32 fallbackValid);

/* --- core_mystery_data_rom.c (ROM-traced: 0x080ADD8C..0x080AE048) --- */
struct RomMysteryDataSaveState {
    u8 slots[1024][2]; /* 0x800 bytes for flags 0x0D00..0x10FF: [placementIdx, contentIdx] */
};

struct RomMysteryDataPlacement {
    u8 active;
    u8 weight;
    s16 x;
    s16 y;
    s16 z;
};

struct RomMysteryDataContent {
    u8 kind;
    u8 weight;
    u8 param;
    u8 pad;
    u32 rewardVal;
};

void RomMysteryDataInitState(struct RomMysteryDataSaveState *st);
void RomMysteryDataSetSlot(struct RomMysteryDataSaveState *st, u16 flag,
                           u8 placementIdx, u8 contentIdx);
void RomMysteryDataGetSlot(const struct RomMysteryDataSaveState *st, u16 flag,
                           u8 *outPlacementIdx, u8 *outContentIdx);
u32 RomMysteryDataContentByteOffset(u8 mdType, u32 playthrough);
void RomMysteryDataRollGreen(const struct RomMysteryDataPlacement *placements,
                             const struct RomMysteryDataContent *contents,
                             u32 *rngState,
                             u8 *outPlacementIdx, u8 *outContentIdx);
void RomMysteryDataNextIndices(const struct RomMysteryDataSaveState *st,
                               u8 mdType, u16 flag, u8 flagSet,
                               u32 playthrough,
                               u32 placementCount, u32 contentCount,
                               u8 *outPlacementIdx, u8 *outContentIdx);

/* --- core_tournament_rom.c (ROM-traced: 0x080438C4..0x080447D0) --- */
struct RomTourneyEntrant {
    u8 id;    /* 0x1E = MegaMan, 0xFF = empty */
    u8 flags; /* 0x40 = IN, 0x80 = OUT, low nibble 0x0F = round win bits (1/3/7) */
    u8 rank;  /* lower rank wins non-MegaMan matches */
    u8 pad;
};

struct RomTourneyBracket {
    struct RomTourneyEntrant entrants[8];
    u8 entered;
    u8 pad[3];
};

void RomTourneyClearAll(struct RomTourneyBracket *b);
u32 RomTourneyGetMegaManRound(const struct RomTourneyBracket *b);
void RomTourneyPickSoulPair(u8 poolPair[2], u32 tourneyId, u32 isBlueMoon,
                            u8 firstSoulAlreadyDone, u8 flag0x15Set, u32 rngVal);
void RomTourneyAdvanceRound(struct RomTourneyBracket *b, u32 rngBits);
u8 RomTourneyNextOpponent(const struct RomTourneyBracket *b);

/* --- core_economy_rom.c (ROM-traced: 0x0802D59A..0x0802D6AA, 0x0804BB34..0x0804BBF6) --- */
struct RomWallet {
    u32 zenny;
    u32 zennySalt;
    u32 zennyShadow;
    u32 bugFrags;
    u32 bugFragSalt;
    u32 bugFragShadow;
};

struct RomShopSlot {
    u8 type;       /* 0 = empty */
    u8 qty;        /* 0xFF = infinite */
    u16 id;
    u8 code;
    u8 flag;
    u16 priceX100;
};

void RomWalletInit(struct RomWallet *w, u32 zenny, u32 zennySalt,
                   u32 bugFrags, u32 bugFragSalt);
u32 RomWalletAddZenny(struct RomWallet *w, u32 amount);
void RomWalletSetZenny(struct RomWallet *w, u32 amount);
u32 RomWalletSubZenny(struct RomWallet *w, u32 amount);
u32 RomWalletGetZenny(const struct RomWallet *w);
u32 RomWalletAddBugFrags(struct RomWallet *w, u32 amount);
void RomWalletSetBugFrags(struct RomWallet *w, u32 amount);
u32 RomWalletSubBugFrags(struct RomWallet *w, u32 amount);
u32 RomWalletGetBugFrags(const struct RomWallet *w);
u32 RomShopHasStock(const struct RomShopSlot *slots, u32 slotCount);
u32 RomShopAddStockEntry(struct RomShopSlot *slots, u32 slotCount,
                         const struct RomShopSlot *entry);

/* --- core_drop_rom.c (ROM-traced: 0x0801881D, 0x080F5924..0x080F5F50) --- */
enum RomRewardKind {
    ROM_REWARD_CHIP  = 0,
    ROM_REWARD_ZENNY = 1,
    ROM_REWARD_HP    = 2
};

struct RomRewardDrop {
    u8 kind;   /* enum RomRewardKind */
    u8 code;   /* chip code (0..26) if kind == ROM_REWARD_CHIP */
    u16 value; /* chipId (0..511) or zenny/HP amount */
};

u8 RomRewardBustingTableByte(u32 bustingLevel, u32 subSlot0to15);
u32 RomRewardRowKindMask(const u16 row[20]);
u32 RomRewardPickBustingOffset(u32 bustingLevel, u16 curHp, u16 maxHp,
                               u32 mode, u32 rngVal);
struct RomRewardDrop RomRewardDecodeEntry(u16 entry);
u32 RomRewardRowForEncounter(u32 baseRow, u8 encounterId, u16 karma,
                             u8 darkAttackUsed, u8 darkSupportUsed);

/* --- core_inventory_rom.c (ROM-traced: 0x0802D410..0x0802D730) --- */
struct RomInventoryState {
    u8 items[0x190]; /* 400 bytes; 0xA2..0xA4 RegUP1..3, 0xA5 SubMemory, 0xB0..0xB5 SubChips, >=0xC0 NCP */
    u8 regMem;
    u8 pad[3];
};

void RomInventoryInit(struct RomInventoryState *inv);
u8 RomInventoryRecomputeRegMem(struct RomInventoryState *inv);
u32 RomInventoryAddItem(struct RomInventoryState *inv, u32 itemId, u8 qty);
u32 RomInventorySetItem(struct RomInventoryState *inv, u32 itemId, u8 qty);
u32 RomInventorySubItem(struct RomInventoryState *inv, u32 itemId, u8 qty);
u8 RomInventoryGetItem(const struct RomInventoryState *inv, u32 itemId, u8 shadowValid);
u16 RomInventoryRecomputeMaxHp(u16 baseMaxHp, u8 hasHubBatch, u16 navicustHpBonus,
                               u16 *ioCurHp);
u32 RomInventoryAddCap99(u8 *ioVal, u8 delta);

/* --- core_hblank_rom.c (ROM-traced: 0x08001E7C..0x08001EC0, 0x08002678, 0x080060A4) --- */
struct RomHBlankDma {
    u8 flags;      /* 1 = active, 0x80 = stop */
    u8 count;
    u16 controlHi; /* dmaControl >> 16 */
    u32 srcAddr;
    u32 dstReg;
};

typedef void (*RomDisplayCbFn)(void *userCtx);

struct RomDisplayCallbacks {
    RomDisplayCbFn hblankPrep;
    RomDisplayCbFn vblankIrq;
    RomDisplayCbFn fadeUpdate;
    void *userCtx;
};

struct RomWindowBoxOut {
    u16 bgHofs;
    u16 bgVofs;
    u8 winLeft;
    u8 winRight;
    u8 winTop;
    u8 winBottom;
};

void RomHBlankDmaSet(struct RomHBlankDma *dma, u32 srcAddr, u32 dstReg,
                     u8 count, u32 dmaControl);
void RomHBlankDmaStop(struct RomHBlankDma *dma);
void RomDisplayCallbacksSet(struct RomDisplayCallbacks *cb,
                            RomDisplayCbFn hblankPrep,
                            RomDisplayCbFn fadeUpdate,
                            RomDisplayCbFn vblankIrq,
                            void *userCtx);
void RomDisplayCallbacksReset(struct RomDisplayCallbacks *cb);
void RomDisplayRunHBlankPrep(const struct RomDisplayCallbacks *cb);
void RomDisplayRunFadeUpdate(const struct RomDisplayCallbacks *cb);
void RomComputeCenteredWindowBox(s32 centerX, s32 centerY, u32 width, u32 height,
                                 struct RomWindowBoxOut *out);

/* --- core_number_trader_rom.c (ROM-traced: 0x08024FFC..0x080251D6, 0x0804DFC8..0x0804E040) --- */
struct RomEventFlags {
    u8 bytes[0x3E0]; /* 7,936 event flags, MSB-first per byte */
};

struct RomNumberTraderEntry {
    u8 kind;           /* 0xFF = terminator */
    u8 param;
    u16 rewardId;
    u8 encodedCode[8]; /* encoded with BN4_NUMBER_TRADER_LUT */
};

struct RomNumberTraderResult {
    u8 kind;
    u8 param;
    u16 rewardId;
    u16 flagId;        /* 0x1EC0 + entryIndex, or 0xFFFF */
    u16 pad;
};

void RomEventFlagsClearAll(struct RomEventFlags *ef);
void RomEventFlagSet(struct RomEventFlags *ef, u32 flag);
void RomEventFlagClear(struct RomEventFlags *ef, u32 flag);
void RomEventFlagToggle(struct RomEventFlags *ef, u32 flag);
u32 RomEventFlagTest(const struct RomEventFlags *ef, u32 flag);
void RomEventFlagSetRange(struct RomEventFlags *ef, u32 firstFlag, s32 count);
void RomEventFlagClearRange(struct RomEventFlags *ef, u32 firstFlag, s32 count);
void RomEventFlagToggleRange(struct RomEventFlags *ef, u32 firstFlag, s32 count);
u32 RomEventFlagTestRangeAll(const struct RomEventFlags *ef, u32 firstFlag, s32 count);
void RomGbaEventFlagSet(u8 *ewram, u32 flagsBaseAddr, u32 flag);
void RomGbaEventFlagClear(u8 *ewram, u32 flagsBaseAddr, u32 flag);
void RomGbaEventFlagToggle(u8 *ewram, u32 flagsBaseAddr, u32 flag);
u32 RomGbaEventFlagTest(const u8 *ewram, u32 flagsBaseAddr, u32 flag);
void RomGbaEventFlagSetRange(u8 *ewram, u32 flagsBaseAddr, u32 firstFlag, s32 count);
void RomGbaEventFlagClearRange(u8 *ewram, u32 flagsBaseAddr, u32 firstFlag, s32 count);
void RomGbaEventFlagToggleRange(u8 *ewram, u32 flagsBaseAddr, u32 firstFlag, s32 count);
u32 RomGbaEventFlagTestRangeAll(const u8 *ewram, u32 flagsBaseAddr, u32 firstFlag, s32 count);
void RomEventFlagSetLogged15C0(struct RomEventFlags *ef, u32 flag,
                               u8 logBuf[0x80], u32 *ioLogCount);
u8 RomNumberTraderEncodeDigit(u8 digit0to9);
u32 RomNumberTraderCheckCode(struct RomEventFlags *ef,
                             const u8 digits8[8],
                             const struct RomNumberTraderEntry *table,
                             struct RomNumberTraderResult *outRes);

/* --- core_library_rom.c (ROM-traced: 0x080373A8..0x080374F0, 0x08000D28) --- */
struct RomLibraryChipMeta {
    u8 chipClass; /* chip[+0x08]: 0=Standard, 1=Mega, 2=Giga */
    u8 flags09;   /* chip[+0x09]: bit 0x40 = listed in Library */
    u8 flags16;   /* chip[+0x16]: 0x01=Secret, 0x04=RS-only, 0x08=BM-only */
    u8 pad;
};

struct RomCompletionStars {
    u32 count; /* 0..7 (returned in r0) */
    u32 mask;  /* 0x80 Story | 0x40 Souls | 0x20 Std | 0x10 Mega | 0x08 Giga | 0x04 PA | 0x02 BassXX (r1) */
};

void RomLibraryMarkChip(struct RomEventFlags *ef, u16 chipId);
u32 RomLibraryHasChip(const struct RomEventFlags *ef, u16 chipId);
u32 RomLibraryCountStandard(const struct RomEventFlags *ef,
                            const struct RomLibraryChipMeta *chips,
                            u32 chipCount);
u32 RomLibraryCountMega(const struct RomEventFlags *ef,
                        const struct RomLibraryChipMeta *chips,
                        u32 chipCount,
                        u8 versionIndex);
u32 RomLibraryCountGiga(const struct RomEventFlags *ef,
                        const struct RomLibraryChipMeta *chips,
                        u32 chipCount,
                        u8 versionIndex);
u32 RomLibraryCountSecret(const struct RomEventFlags *ef,
                          const struct RomLibraryChipMeta *chips,
                          u32 chipCount);
u32 RomLibraryCountPA(const struct RomEventFlags *ef);
void RomGetCompletionStars(const struct RomEventFlags *ef,
                           const struct RomLibraryChipMeta *chips,
                           u32 chipCount,
                           u8 versionIndex,
                           const u16 *soulFlags,
                           u32 requiredSouls,
                           struct RomCompletionStars *outStars);

/* --- core_folder_rom.c (ROM-traced: 0x0802EF88..0x0802F00C, 0x08030698..0x080307D4) --- */
void RomFolderPromoteRegularToTop(u16 folder[30], u8 regIdx);
void RomFolderRestoreRegularFromTop(u16 folder[30], u8 regIdx);
void RomFoldersPromoteAllRegularChips(u16 folders[3][30], const u8 regularSlot[3]);
void RomFoldersRestoreAllRegularChips(u16 folders[3][30], const u8 regularSlot[3]);
void RomFolderBackupAndDeductPack(u8 pack[320][12],
                                  u8 backupOut[320][12],
                                  const u16 *foldersFlat,
                                  u8 folderCount,
                                  const u8 chipCodes[][4],
                                  u32 chipCount);
u32 RomDebugGiveAllChips(const struct RomLibraryChipMeta *meta,
                         const u8 chipCodes[][4],
                         u32 chipCount,
                         u8 versionIndex,
                         void (*giveFn)(u16 chipId, u8 code, u8 count, void *ctx),
                         void *ctx);
void RomFolderCommitFromUiEntries(u16 folder[30], const u8 uiEntries[30][0x20]);

/* --- core_sram_save_rom.c (ROM-traced: 0x08048858..0x08048AC0) --- */
u8 RomSaveChecksumKey(u8 versionIndex);
u32 RomSramComputeSaveChecksum(u8 saveImage[0x73D2],
                               u32 checksumFieldOffset,
                               u8 versionIndex);
u32 RomSramVerifySaveChecksum(u8 saveImage[0x73D2],
                              u32 checksumFieldOffset,
                              u8 versionIndex);
void RomSramWriteSaveMagic(u8 saveImage[0x73D2],
                           u32 magicFieldOffset,
                           const u8 magic20[20]);
u32 RomSramVerifySaveMagic(const u8 saveImage[0x73D2],
                           u32 magicFieldOffset,
                           const u8 magic20[20]);
u32 RomSramSaveSystemBlock(u8 sysBlock[0x1C],
                           u8 sramSysBlock[0x1C],
                           struct RomEventFlags *ef,
                           const u8 magic20[20]);
u32 RomSramLoadSystemBlock(u8 sysBlock[0x1C],
                           const u8 sramSysBlock[0x1C],
                           struct RomEventFlags *ef,
                           const u8 magic20[20]);

/* --- core_toolkit_rom.c (ROM-traced: 0x080060CC..0x080061AC) --- */
void RomToolkitInitFixedAddrs(u32 fixedAddrsOut[16]);
u32 RomToolkitSaveSlotOffset(u32 slotIndex);
void RomToolkitRebuildSavePointers(u8 *saveRegionBase,
                                   u32 saveShift,
                                   void *savePtrsOut[23]);
u32 RomToolkitRelocateSaveBlock(u8 *saveRegionBase,
                                u32 *ioSaveShift,
                                u32 rngValue,
                                void *savePtrsOut[23]);

/* --- core_battle_deck_rom.c (ROM-traced: 0x08007AE8..0x08007DC0) --- */
u32 RomBattleDeckHasGigaInTop15(const u16 deck[30],
                                const u8 *chipClasses,
                                u32 chipCount);
u32 RomBattleDeckInitAndShuffle(u16 deckOut[30],
                                const u16 srcFolder[30],
                                u8 shouldShuffle,
                                u8 activeRegularChip,
                                const u8 *chipClasses,
                                u32 chipCount,
                                u32 *rngState,
                                u8 *outHasRegular);
u32 RomBattleCountActorsInColRange(const u8 *actorCols,
                                   const u8 *actorActive,
                                   u32 actorCount,
                                   u8 minCol,
                                   u8 maxCol);
u32 RomBattleCheckFleeOrPauseInput(u8 side, u16 sideInputWord);
u8 RomBattleGetBackgroundOrMode(u8 specBg, u8 specFlags, u8 playthrough);

/* --- core_fade_rom.c (ROM-traced: 0x08005AFC..0x08005C70; 368 ROM callers) --- */
struct RomScreenFadeDesc {
    u32 palMask0;
    u32 palMask1;
    u8 param18;
    u8 param1C;
    u8 blendOp;
    u8 targetAlpha5; /* 0..31; shifted << 4 into Q4 targetAlpha */
};

struct RomScreenFadeChannel {
    u8 active;       /* +0x00 */
    u8 mode;         /* +0x01 */
    u8 started;      /* +0x02 */
    u8 busy;         /* +0x03 (IsScreenFadeBusy checks == 1) */
    u16 step;        /* +0x04 (0xFF speed -> 0x100) */
    u16 alpha;       /* +0x06 (Q4 fixed-point 0..0x1F0) */
    u16 blendOp;     /* +0x08 */
    u16 targetAlpha; /* +0x0A */
    u8 slotBase;     /* +0x0C (0 for ch0 -> slots 0x12/0x13; 2 for ch1 -> 0x14/0x15) */
    u8 unk0D;        /* +0x0D */
    u16 pad0E;
    u32 palMask0;    /* +0x10 */
    u32 palMask1;    /* +0x14 */
    u16 param18;     /* +0x18 */
    u16 param1C;     /* +0x1C */
};

struct RomScreenFadeState {
    struct RomScreenFadeChannel ch[2]; /* 0x0200A7A0, 0x0200A7C0 */
};

void RomScreenFadeStopChannel(struct RomScreenFadeState *st, u8 ch);
void RomScreenFadeClearChannel(struct RomScreenFadeState *st, u8 ch);
void RomScreenFadeClearAll(struct RomScreenFadeState *st);
void RomScreenFadeStart(struct RomScreenFadeState *st,
                        u8 ch,
                        u8 mode,
                        u8 speed,
                        const struct RomScreenFadeDesc *desc);
u32 RomScreenFadeIsBusy(const struct RomScreenFadeState *st, u8 ch);
u32 RomScreenFadeStepIn(struct RomScreenFadeState *st, u8 ch, u16 *outGrayBgr555);
u32 RomScreenFadeStepOut(struct RomScreenFadeState *st, u8 ch, u16 *outGrayBgr555);

/* --- core_camera_rom.c (ROM-traced: 0x08025FE0..0x08026094, 0x080019A8..0x080019CE) --- */
struct RomCameraShakeState {
    u16 shakeFrames;   /* +0x0C */
    u16 shakeStrength; /* +0x0E (0..3) */
    s32 baseX;         /* +0x2C (Q16.16) */
    s32 baseY;         /* +0x30 (Q16.16) */
    s32 baseZ;         /* +0x34 (Q16.16) */
    s32 outX;          /* +0x38 (Q16.16) */
    s32 outY;          /* +0x3C (Q16.16) */
    s32 outZ;          /* +0x40 (Q16.16) */
    s32 mirrorDeltaX;  /* +0x44 (Q16.16, -2*dx when flipX != 0) */
};

void RomCameraShakeSet(struct RomCameraShakeState *cam, u16 strength, u16 frames);
void RomCameraShakeStep(struct RomCameraShakeState *cam,
                        u8 inBattle,
                        u8 timeStopped,
                        u8 battlePaused,
                        u8 flipX,
                        u32 *rngState);
void RomAppearBitsSet(u32 *appearBits, u32 mask);
void RomAppearBitsClear(u32 *appearBits, u32 mask);
u32 RomAppearBitsGet(const u32 *appearBits);
void RomAppearBitsWrite(u32 *appearBits, u32 value);

/* --- core_battle_coll_rom.c (ROM-traced: 0x0800AFBC..0x0800B0F4; 110 ROM callers) --- */
struct RomBattleCollData {
    u8 counterByte;   /* +0x0B */
    u8 stunTimer0F;   /* +0x0F */
    u16 guardTimer1C; /* +0x1C */
    u16 timer28;      /* +0x28 */
    u16 timer2C;      /* +0x2C */
    u16 timer2E;      /* +0x2E */
    u16 timer30;      /* +0x30 */
    u16 timer32;      /* +0x32 */
    u16 timer34;      /* +0x34 */
    u16 timer36;      /* +0x36 */
    u32 statusBits;   /* status word 1 */
    u32 statusBits2;  /* status word 2 */
    u32 hitsWord54;   /* +0x54 */
};

void RomBattleCollSetCounter(struct RomBattleCollData *cd,
                             u8 actorKind,
                             u8 isThunderDerived,
                             u8 battleKind,
                             u8 counterVal);
void RomBattleCollClearTimers(struct RomBattleCollData *cd, u8 includeTimer34);
void RomBattleCollSetGuardTimer(struct RomBattleCollData *cd, u16 frames);
void RomBattleCollClearGuardTimer(struct RomBattleCollData *cd);
u32 RomBattleIdRaise(u32 enemyId, u8 enemyTier, u8 battleSpecFlags, u8 playthrough);
u32 RomBattleCollCheckStunHit(struct RomBattleCollData *cd);
u32 RomBattleCollCheckOppositeFlag(u8 side,
                                   u8 battleSide,
                                   u8 hasPlayer,
                                   u32 playerStatusBits2);

/* --- core_battle_fx_rom.c (ROM-traced: 0x08014620..0x0801469E, 0x0800C164) --- */
void RomBattleJitterXZ(u32 mask, s32 *ioX, s32 *ioZ, u32 *rngState);
u32 RomBattleRelDirMask(s32 x0, s32 y0, s32 x1, s32 y1);
void RomBattlePausedBlink(u8 *ioActorFlags0,
                          u8 battleSpecFlags,
                          u32 battleClock,
                          u32 appearBits);
u32 RomBattleHpBugDrainStep(u16 *ioHp,
                            u8 *ioTimer,
                            u8 drainInterval,
                            u8 timeStopped);

/* --- core_battle_coord_rom.c (ROM-traced: 0x0800AB14..0x0800AB90; 762 ROM callers) --- */
void RomBattleWorldToPanel(s32 worldX, s32 worldY, s32 *outCol, s32 *outRow);
void RomBattlePanelToWorld(s8 col, s8 row, s32 *outWorldX, s32 *outWorldY);
void RomBattleActorSyncWorldFromPanel(s8 panelX, s8 panelY, s32 *outWorldX, s32 *outWorldY);
void RomBattleActorSyncPanelFromWorld(s32 worldX, s32 worldY, u8 *outPanelX, u8 *outPanelY);
s32 RomBattleSideFacingDir(u8 side);

/* --- core_knockback_rom.c (ROM-traced: 0x0800B148..0x0800B22F) --- */
struct RomKnockbackVec {
    s8 dx;
    s8 dy;
    u8 maxDist;
    u8 pad;
};

u32 RomPanelCanPushTarget(const u32 panelFlags[3][6], s32 col, s32 row);
u32 RomPanelCanPushTargetStrict(const u32 panelFlags[3][6], s32 col, s32 row);
u32 RomPanelCanPushTargetAir(const u32 panelFlags[3][6], s32 col, s32 row);
void RomBattleResolveKnockback(u32 hitsWord54,
                               u32 hitsWord80,
                               u8 dirBits0D,
                               struct RomKnockbackVec *outVec);

/* --- core_soul_bonus_rom.c (ROM-traced: 0x0800C43C..0x0800C50E) --- */
u32 RomBattleApplyAutoBarrier3(u8 stat24, u16 *ioTimer18, u32 *ioStatusBits);
void *RomBattleFindPlayer(u8 side,
                          u8 battleSide,
                          void *playerActor,
                          void *const opponents[3]);
u32 RomSoulChipSpecialBonus(u8 chipSubKind07, u8 soulId);
u32 RomSoulProtoSwordBonus(u8 chipSubKind07, u8 chipFlags09, u8 soulId);
void RomBattleIncSoulCounter(u32 *ioCounter);
void RomBattleResetSoulCounter(u32 *ioCounter);

/* --- core_battle_hp_rom.c (ROM-traced: 0x0800ABBA..0x0800AC98, 0x080CDCE4) --- */
u16 RomBattleActorAddHP(u16 *ioHp, u16 maxHp, s32 amount);
u32 RomBattleSumHitSlots(const u16 hitSlots[5], u16 *outTotal);
u16 RomBattleSumHitSlotsHolyPanel(u16 hitSlots[5], u8 panelType, u16 *outTotal);
s32 RomBattleHitTaken(s16 *ioHp,
                      const u16 hitSlots[5],
                      u8 dryRun,
                      u8 *outFlashWhite,
                      u16 *outTotalDmg);

/* --- core_panel_grid_rom.c (ROM-traced: 0x08009A38..0x08009AC8, 0x0800A3D8; 200+ callers) --- */
struct RomPanelGridCell {
    u8 type;       /* +0x00 */
    u8 owner;      /* +0x01 */
    u8 pad02[2];   /* +0x02 */
    u32 flags;     /* +0x04 */
    u8 rest[0x18]; /* +0x08..+0x1F (total 0x20 bytes per cell) */
};

struct RomPanelGridCell *RomPanelGridGetPtr(struct RomPanelGridCell grid[40], s32 col, s32 row);
const struct RomPanelGridCell *RomPanelGridGetConstPtr(const struct RomPanelGridCell grid[40],
                                                       s32 col,
                                                       s32 row);
void RomPanelGridWriteFlags(struct RomPanelGridCell grid[40], s32 col, s32 row, u32 flags);
u32 RomPanelGridGetFlags(const struct RomPanelGridCell grid[40], s32 col, s32 row);
void RomPanelGridSetFlags(struct RomPanelGridCell grid[40], s32 col, s32 row, u32 mask);
void RomPanelGridClearFlags(struct RomPanelGridCell grid[40], s32 col, s32 row, u32 mask);
void RomPanelGridSnapshotTypesAndOwners(const struct RomPanelGridCell grid[40],
                                        u8 typesOut[40],
                                        u8 ownersOut[40]);

/* --- core_area_revert_rom.c (ROM-traced: 0x08009870..0x08009A37) --- */
struct RomAreaColTimer {
    u16 stealTimer;       /* +0x00 */
    u8 revertReadyCount;  /* +0x02 (0..3) */
    u8 pad;               /* +0x03 */
};

u8 RomAreaDefaultOwnerForCol(s32 col);
u32 RomBattleAreaRevertStep(struct RomPanelGridCell grid[40],
                            struct RomAreaColTimer colTimers[6],
                            u8 displayOwners[40]);

/* --- core_panel_mut_rom.c (ROM-traced: 0x08009C4C..0x08009E36) --- */
u32 RomPanelBreakOrCrack(struct RomPanelGridCell grid[40],
                         s32 col,
                         s32 row,
                         u8 respectMetal);
u32 RomPanelMakePoison(struct RomPanelGridCell grid[40], s32 col, s32 row);
void RomPanelHighlight(u8 highlightMap[40], s32 col, s32 row);
u32 RomPanelSetType(struct RomPanelGridCell grid[40], s32 col, s32 row, u8 newType);
u32 RomPanelSetTypeIfNormal(struct RomPanelGridCell grid[40], s32 col, s32 row, u8 newType);
u32 RomPanelSetOwner(struct RomPanelGridCell grid[40], s32 col, s32 row, u8 newOwner);
void RomAreaArmColStealTimer(struct RomAreaColTimer colTimers[6], s32 col);

/* --- core_battle_pause_rom.c (ROM-traced: 0x080078AC..0x08007944) --- */
#define ROM_DRAW_CMD_QUEUE_CAP 64u

struct RomDrawCmdEntry {
    u32 w[4];
};

struct RomDrawCmdQueue {
    u32 count;
    struct RomDrawCmdEntry entries[ROM_DRAW_CMD_QUEUE_CAP];
};

void RomDrawCmdQueueClear(struct RomDrawCmdQueue *q);
u32 RomDrawCmdQueuePush(struct RomDrawCmdQueue *q, u32 w0, u32 w1, u32 w2, u32 w3);
void RomBattlePauseSet(u8 *pauseByte);
void RomBattlePauseClear(u8 *pauseByte);
u8 RomBattlePauseGet(const u8 *pauseByte);
u32 RomBattleSidePressedStart(u8 side, const u16 sideInputEdge[2]);
u32 RomBattlePollPauseTrigger(u8 isLocked, u8 timeStopped, const u16 sideInputEdge[2]);

/* --- core_chip_limit_rom.c (ROM-traced: 0x08008592..0x080086FC) --- */
u32 RomBattleCheckChipLimit(u16 packedEntry,
                            u8 chipClass,
                            u8 usedMega,
                            u8 usedGiga,
                            u8 limitMega,
                            u8 limitGiga,
                            u8 keyValid);
u32 RomBattleSanitizeQueuedChip(u16 *ioChipId,
                                u8 queueFlags,
                                u8 chipClass,
                                u8 usedMega,
                                u8 usedGiga,
                                u8 limitMega,
                                u8 limitGiga,
                                u8 keyValid);

/* --- core_navi_pal_rom.c (ROM-traced: 0x0800BFD6..0x0800C078; 72 ROM callers) --- */
u32 RomBattleChipQueueAddr(u32 side);
u32 RomBattleAiAddrOfSide(u32 side);
u16 RomBattleCurrentQueuedChip(const u8 queueBuf[0x50]);
u32 RomKarmaToPaletteIndex(s32 karma);
u32 RomNaviGetBasePaletteIndex(u8 altFlag,
                               u8 stat24,
                               u8 stat00,
                               s32 karma,
                               u8 naviColorStat27);

/* --- core_records_rom.c (ROM-traced: 0x080190D0..0x0801913E, 0x08011878; 157 callers) --- */
struct RomChipRecord44 {
    u8 codes[4];       /* +0x00..+0x03 */
    u8 element;        /* +0x04 */
    u8 family;         /* +0x05 */
    u8 attackType;     /* +0x06 */
    u8 subKind;        /* +0x07 */
    u8 chipClass;      /* +0x08 (0=Std, 1=Mega, 2=Giga) */
    u8 flags09;        /* +0x09 (0x40=Library listed) */
    u8 mb;             /* +0x0A */
    u8 unk0B;          /* +0x0B */
    u16 power;         /* +0x0C */
    u16 libraryNum;    /* +0x0E */
    u8 rest[0x1C];     /* +0x10..+0x2B (total 0x2C = 44 bytes) */
};

struct RomEnemyRecord12 {
    u16 hpElem;        /* +0x00: bits 0..11 HP (max 4095), bits 12..15 element */
    u8 family;         /* +0x02 */
    u8 baseAtk;        /* +0x03 */
    u8 unk04;          /* +0x04 */
    u8 tier;           /* +0x05 */
    u8 rest[6];        /* +0x06..+0x0B (total 0x0C = 12 bytes) */
};

const struct RomChipRecord44 *RomGetChipRecord(const struct RomChipRecord44 *chipTable,
                                               u32 chipCount,
                                               u16 chipId);
u32 RomGbaChipRecordAddr(u32 tableBaseAddr, u32 chipId);
const struct RomEnemyRecord12 *RomGetEnemyRecord(const struct RomEnemyRecord12 *enemyTable,
                                                 u32 enemyCount,
                                                 u16 enemyId);
u16 RomEnemyRecordGetHP(const struct RomEnemyRecord12 *rec);
u8 RomEnemyRecordGetElement(const struct RomEnemyRecord12 *rec);
void RomUnpackFolderEntry(u16 packedEntry, u16 *outChipId, u8 *outCode);
u16 RomPackFolderEntry(u16 chipId, u8 code);
void RomResetChipSelectHistory(u8 historyBuf[0x100], u8 *ioCount);
void RomLoadPresetFolderToSlot(u16 folderOut[30],
                               const u16 presetFolder[30],
                               void (*grantFn)(u16 chipId, u8 code, u8 count, void *ctx),
                               void *ctx);

/* --- core_custom_unite_rom.c (ROM-traced: 0x0801EF4C..0x0801F030, 0x0801FEE4..0x0802006C; 35 callers) --- */
u16 RomCustomSlotReadChip(const u8 *customRam,
                          u8 slotOff,
                          const u16 *deck,
                          const u16 *darkPool,
                          const u16 *extraPool,
                          u8 *outFromDarkPool);
void RomDeckShiftLeft(u16 *deck, u32 byteOff, u32 maxBytes);
void RomCustomSlotConsume(u8 *customRam,
                          u8 slotOff,
                          u16 *deck,
                          u16 *darkPool,
                          u8 *ioExtraCounter);
u32 RomDarkPoolCompact(u16 *darkPool, u32 maxEntries, u8 *ioPoolCount);
u32 RomCustomScanActiveSlot(const u8 *customRam, const u8 *slotOrder);
u32 RomCustomSelectButtonState(u8 customPhase,
                               u8 uniteSoulId,
                               u16 *tilemapDst,
                               const u16 (*buttonTiles)[6]);
u8 RomCustomCheckSoulUnite(u8 *customRam,
                           u8 aiFormLock18,
                           u8 battleStateFlag17,
                           u32 usedSoulMask,
                           u8 versionMode,
                           const u16 *deck,
                           const u16 *darkPool,
                           const u16 *extraPool,
                           const struct RomChipRecord44 *chipTable,
                           u32 chipCount,
                           u32 (*testEventFlagFn)(const void *ctx, u16 flag),
                           const void *eventFlagsCtx);
u32 RomCustomStepUniteArrowAnim(u32 step,
                                u8 skipCopy,
                                u16 *tilemapDst,
                                u8 *outDidCopy);

/* --- core_side_tick_rom.c (ROM-traced: 0x08022D8A..0x08022F76, 0x08014CC0; 42 callers) --- */
struct RomSideRecord {
    u8 active00;        /* +0x00 */
    u8 timer02;         /* +0x02 (reset -> 0xB4 = 180) */
    u8 field03;         /* +0x03 */
    u8 mode0B;          /* +0x0B (0xFF = none) */
    u8 flag0F;          /* +0x0F */
    u16 markingTimer16; /* +0x16 (BN4_MARKING -> 600) */
    u32 word18;         /* +0x18 */
    u32 word1C;         /* +0x1C */
    u32 word20;         /* +0x20 */
    u16 field28;        /* +0x28 */
    u16 field2A;        /* +0x2A */
    u16 timer2E;        /* +0x2E (0x1E0 = 480) */
    u16 timer3A;        /* +0x3A */
    u16 timer3C;        /* +0x3C */
};

struct RomPlayerAiTimers {
    u8 timer1A;        /* AI +0x1A */
    u16 timer3A;       /* AI +0x3A */
    u16 plusTimers[4]; /* AI +0x3C..+0x42 (4 element Plus-chip timers) */
};

struct RomSideRecord *RomSideRecordGet(struct RomSideRecord sides[2], u8 side);
void RomSideRecordReset(struct RomSideRecord *rec);
u8 RomSideRecordsInitAll(struct RomSideRecord sides[2], u8 naviStat26);
u8 RomPlayerTickStep(u8 timeStopped,
                     struct RomPlayerAiTimers *ai,
                     struct RomSideRecord *sideRec,
                     struct RomBattleCollData *collData);
u16 RomSideLookupThreshold0170(const u16 *table, u32 tableLen, u32 idx);
void RomSideSetModeTimer480(struct RomSideRecord *rec, u8 modeVal);
void RomSideClearMode(struct RomSideRecord *rec);
void RomSideClearModeIf3(struct RomSideRecord *rec);
void RomSideActivateMarking(struct RomSideRecord *rec);
void RomSideSetFlag0F(struct RomSideRecord *rec);
u8 RomHudSelectPlusIcon(const u16 plusTimers[4], u8 *outHudSlotByte);

/* --- core_battle_action_rom.c (ROM-traced: 0x0800B950..0x0800B9B0, 0x0800BFB6..0x0800BFD4, 0x0800C9AC..0x0800CA60; 452 callers) --- */
struct RomBattleActionState {
    u8 curAction09;  /* actor +0x09 */
    u16 subState0A;  /* actor +0x0A */
    u8 actorFlag10;  /* actor +0x10 */
    u8 aiField09;    /* AI +0x09 */
    u8 aiField0A;    /* AI +0x0A */
    u8 aiField0B;    /* AI +0x0B */
    u16 aiField30;   /* AI +0x30 */
    u16 aiField32;   /* AI +0x32 */
    u16 atkState00;  /* AI +0x70 */
    u8 atkLockout05; /* AI +0x75 */
    u8 atkParam16;   /* AI +0x86 */
    u8 atkParam17;   /* AI +0x87 */
    u16 atkParam18;  /* AI +0x88 */
};

void RomAiRequestsSet(u32 *ioAiRequests, u32 mask);
void RomAiRequestsClear(u32 *ioAiRequests, u32 mask);
u32 RomAiRequestsGet(const u32 *aiRequests);
void RomBattleSetAction(struct RomBattleActionState *act, u8 action);
void RomBattleQueueAction7(struct RomBattleActionState *act, u8 p0, u8 p1, u16 p2);
void RomBattleChipAttackEnd(struct RomBattleActionState *act,
                            u32 *ioAiRequests,
                            u16 *ioAiTimer3A,
                            u32 *ioStatusBits);
void RomBattleAttackEnd(struct RomBattleActionState *act,
                        u32 *ioAiRequests,
                        u32 *ioStatusBits);
void RomBattleAttackEndBare(struct RomBattleActionState *act);
u32 RomNaviPaletteIndex(u8 naviNum,
                        u8 version,
                        const u8 *naviPaletteNumbers,
                        u32 tableLen);
u32 RomNaviPaletteIndexForPlayer(u8 inSpecialMode,
                                 u8 naviStat23,
                                 u8 naviStat26,
                                 const u8 *naviPaletteNumbers,
                                 u32 tableLen);
u32 RomNaviPaletteBaseStep(u8 naviStat23,
                           const u8 *naviPaletteNumbers,
                           u32 tableLen);

/* --- core_panel_fx_rom.c (ROM-traced: 0x08009E38..0x08009F74; 85 callers, 28 CPSR Z-flag) --- */
void RomPanelBlinkSet(u8 blinkTypes[40],
                      u8 blinkSides[40],
                      u8 col,
                      u8 row,
                      u8 panelType,
                      u8 side);
void RomPanelBlinkSetBit40(u8 blinkTypes[40], u8 col, u8 row);
void RomPanelBlinkClearBit40(u8 blinkTypes[40], u8 col, u8 row);
u32 RomPanelGridIsFloor(const struct RomPanelGridCell grid[40], s32 col, s32 row);
u32 RomActorOnFloor(const struct RomPanelGridCell grid[40], u8 actorCol, u8 actorRow);
u32 RomPanelHighlightPattern(u8 highlightMap[40],
                             s32 col,
                             s32 row,
                             const s8 *patternPairs,
                             u8 side);
u32 RomPanelCountByTypeAndSide(const struct RomPanelGridCell grid[40],
                               u8 panelType,
                               u8 side);

/* --- core_sound_rom.c (ROM-traced: 0x08000560..0x08000701; 917 callers) --- */
struct RomM4aBackend {
    RomSoundCmdFn songNumStart;       /* m4aSongNumStart (0x08112848) */
    RomSoundCmdFn mplayAllStop;       /* m4aMPlayAllStop (0x0811297C) */
    RomSoundCmdFn mplayVolumeControl; /* m4aMPlayVolumeControl (0x081137F0) */
    RomSoundCmdFn mplayFadeOut;       /* MPlayFadeOut (0x081127A4) */
    RomSoundCmdFn mplayImmInit;       /* m4aMPlayImmInit (0x08112A38) */
    RomSoundCmdFn songNumStop;        /* m4aSongNumStop_Real (0x08112914) */
    RomSoundCmdFn mplayFadeIn;        /* m4aMPlayFadeIn (0x08112A10) */
};

u32 RomSoundSongNumStart(struct RomSoundQueue *q,
                         const struct RomM4aBackend *m4a,
                         u32 songId);
u32 RomSoundMPlayAllStop(struct RomSoundQueue *q,
                         const struct RomM4aBackend *m4a);
u32 RomPlaySoundEffect(struct RomSoundQueue *q,
                       const struct RomM4aBackend *m4a,
                       u32 songId);
u32 RomPlayMusic(struct RomSoundQueue *q,
                 const struct RomM4aBackend *m4a,
                 u8 *ioCurrentBgm,
                 u8 songId);
u32 RomPlayMusicAgain(struct RomSoundQueue *q,
                      const struct RomM4aBackend *m4a,
                      u8 *ioCurrentBgm,
                      u8 songId);
u32 RomSoundMPlayVolumeControl(struct RomSoundQueue *q,
                               const struct RomM4aBackend *m4a,
                               u32 playerIdx,
                               u32 trackBits,
                               u32 volume);
u32 RomSoundMPlayFadeOut(struct RomSoundQueue *q,
                         const struct RomM4aBackend *m4a,
                         u32 playerIdx,
                         u32 speed);
u32 RomSoundPlayMusicFadedIn(struct RomSoundQueue *q,
                             const struct RomM4aBackend *m4a,
                             u8 *ioCurrentBgm,
                             u32 songId,
                             u32 speed,
                             u32 playerIdx);
u32 RomSoundStopAllAndClearBgm(struct RomSoundQueue *q,
                               const struct RomM4aBackend *m4a,
                               u8 *ioCurrentBgm);
u32 RomSoundSongNumStop(struct RomSoundQueue *q,
                        const struct RomM4aBackend *m4a,
                        u32 songId);

/* --- core_timefreeze_rom.c (ROM-traced: 0x08008B4C..0x0800911C; 52 direct callers) --- */
/* --- core_timefreeze_rom.c (cprep52 EWRAM rewrite: 0x0203BF90, 2 x 0x50 B) --- */
u32 RomTimeFreezeSlotGet(u32 side);
void RomTimeFreezeClearAll(u8 *ewram);
void RomTimeFreezeSetState(u8 *ewram, u32 side, u8 state);
u8 RomTimeFreezeGetState(const u8 *ewram, u32 side);
void RomTimeFreezeRelease(u8 *ewram, u32 side);
void RomTimeFreezeSetActiveSide(u8 *ewram, u8 side);
u32 RomTimeFreezeIsActiveSide(const u8 *ewram, u32 side);
u32 RomTimeFreezeIsInitiator(const u8 *ewram, u32 side);
u8 RomSupportObjBegin(u8 *ewram, u32 objAddr);
u8 RomSupportObjWait(u8 *ewram, u32 objAddr, u8 fadeBusy);
u8 RomSupportObjDone(u8 *ewram, u32 objAddr, u8 fadeBusy);
u8 RomSupportObjEnd(u8 *ewram, u32 objAddr, u8 *outClearTimeStopFlag);

/* --- core_turn_transition_rom.c (ROM-traced: 0x08005490, 0x08005792..0x08005828, 0x0800B658..0x0800B7CC; 15 callers) --- */
struct RomBattleHandQueue {
    u8 cursor;    /* +0x00 */
    u16 chips[6]; /* +0x02..+0x0D (0xFFFF terminated) */
};

struct RomPlayerOverworldPos {
    s32 x;      /* +0x24 -> gs+0x38 */
    s32 y;      /* +0x28 -> gs+0x3C */
    s32 z;      /* +0x2C -> gs+0x40 */
    u32 facing; /* +0x10 -> gs+0x44 */
};

struct RomGameTransitionState {
    u8 mode00;                           /* gs +0x00 */
    u8 field0B;                          /* gs +0x0B */
    u8 field0F;                          /* gs +0x0F */
    u32 battleRecord2C;                  /* gs +0x2C */
    u32 field34;                         /* gs +0x34 */
    u32 lastBattleRecord38;              /* progress +0x38 */
    struct RomPlayerOverworldPos savedPos; /* gs +0x38..+0x44 */
};

struct RomBracketLaunchParams {
    u8 tournamentId05; /* 0x0200ACC0 +5 */
    u8 scriptWaits06;  /* 0x0200ACC0 +6 */
    u8 scriptArg07;    /* 0x0200ACC0 +7 */
};

u8 RomFormTurnStart(u8 timeStopped,
                    u32 statusBits,
                    const struct RomBattleHandQueue *handQueue,
                    const struct RomChipRecord44 *chipTable,
                    u32 chipCount,
                    u8 curNaviForm24,
                    u8 turnsUsed18,
                    u8 maxTurns19,
                    s16 *ioDarkSoulFrames2C,
                    u8 *ioPendingForm10,
                    u32 *ioAiRequests);
u8 RomHandQueueAdvance(struct RomBattleHandQueue *handQueue);
u8 RomBattleCountClearPanelsAhead(const struct RomPanelGridCell grid[40],
                                  s32 col,
                                  s32 row,
                                  u8 side,
                                  u32 rowIdx,
                                  const u8 *lookupTable);
u8 RomStartBattleTransition(struct RomGameTransitionState *gs,
                            u32 battleRecordId,
                            u8 flags,
                            u8 param0B,
                            u8 saveLastRecord,
                            u8 param0F,
                            const struct RomPlayerOverworldPos *playerPos);
void RomOpenBracketTransition(struct RomGameTransitionState *gs,
                              u8 enteredFlags[16],
                              struct RomBracketLaunchParams *bracket,
                              u8 tournamentId,
                              u8 scriptWaits,
                              u8 scriptArg,
                              const struct RomPlayerOverworldPos *playerPos);
u32 RomOpenFreeBracketTransition(struct RomGameTransitionState *gs,
                                 u8 enteredFlags[16],
                                 struct RomBracketLaunchParams *bracket,
                                 const u8 freeEntrants[14],
                                 const struct RomPlayerOverworldPos *playerPos);

/* --- core_field_hud_rom.c (ROM-traced: 0x08000DC2, 0x08009240, 0x08009556, 0x08014B78) --- */
struct RomPanelPaletteAnimState {
    u8 frame[6]; /* ch 0..5: palettes 1, 5, 3, 7, 4, 8 */
    u8 delay[6]; /* reload = 0x0E (14 frames) */
};

struct RomFaceWindowState {
    u8 prevTurns01;    /* +0x01 */
    u8 curTurns02;     /* +0x02 */
    u8 overrideFace03; /* +0x03 (0xFF = use live face) */
    u8 curFace14;      /* +0x14 */
    u8 prevFace15;     /* +0x15 */
    u8 blinkTimer17;   /* +0x17 (0xFF = init, 0x0C = blink on change) */
};

u32 RomPanelGridGetFlagsLast(const struct RomPanelGridCell grid[40], s32 col, s32 row);
u8 RomPanelFieldStep(struct RomPanelGridCell grid[40],
                     u8 battlePaused,
                     u8 timeStopped,
                     void (*panelStepFn)(s32 col, s32 row, void *ctx),
                     void *ctx);
u8 RomPanelPaletteAnimateStep(struct RomPanelPaletteAnimState *anim);
u8 RomFaceWindowStep(struct RomFaceWindowState *fw,
                     u8 liveFace,
                     u8 liveTurns,
                     const u8 *formTurnsTable,
                     u32 formTurnsLen,
                     u8 isBlueMoon);
u8 RomSaveGameClear(u32 clearTimeFrames,
                    u32 (*loadFn)(void *ctx),
                    void (*setFlagFn)(u16 flag, void *ctx),
                    void (*saveFn)(void *ctx),
                    u32 *outClearTime2C,
                    void *ctx);

/* --- core_battle_state_rom.c (ROM-traced: 0x08007A74..0x08007AE6, 0x08007BE4..0x08007C68; 99 callers) --- */
struct RomBattleRecord12 {
    u8 field00;    /* +0x00 */
    u8 bg01;       /* +0x01 */
    u8 field02;    /* +0x02 */
    u8 field03;    /* +0x03 */
    u8 bgm04;      /* +0x04 */
    u8 rest[7];    /* +0x05..+0x0B (total 12 bytes) */
};

struct RomBattleInitMeta {
    u16 metaField30;
    u16 metaField32;
    u16 metaField34;
    u8 metaTier25;
    u8 bgm0F;
    u8 bg06;
    const struct RomBattleRecord12 *recordPtr3C;
};

void RomBattleFlagsSet(u16 *ioBattleFlags32, u16 mask);
void RomBattleFlagsClear(u16 *ioBattleFlags32, u16 mask);
u16 RomBattleFlagsGet(const u16 *battleFlags32);
const struct RomBattleRecord12 *RomBattleRecord12Get(const struct RomBattleRecord12 *table,
                                                     u32 count,
                                                     u32 index);
void RomBattleInitMetaFromGameState(struct RomBattleInitMeta *outMeta,
                                    u16 gsField20,
                                    u16 gsField22,
                                    u16 progressVal16,
                                    u8 gsBgmOverride0B,
                                    const struct RomBattleRecord12 *record);
u32 RomBattleGetClock(const u32 *battleClock40);
u32 RomBattleIsNotFightingMode8(u8 mainMode00, u8 linkState01);
u32 RomBattleSideCanAppear(u32 appearBits, u8 side);
u32 RomBattleSideCanAct(u32 appearBits, u16 aiLockoutTimer3A, u8 side);

/* --- core_obj_hud_rom.c (ROM-traced: 0x080143A8..0x08014478, 0x0801472C, 0x08016A20; 543 callers) --- */
struct RomHudHpGaugeState {
    u8 colorState04; /* +0x04 (0=normal, 1=green/heal, 2=red/damage/low) */
    u8 colorHold06;  /* +0x06 (0x0F frames after roll finishes) */
    u8 lowHpTimer19; /* +0x19 (beeps SFX 0x82 every 0x2D = 45 frames) */
    u16 displayHp22; /* +0x22 (smoothed displayed HP) */
};

u32 RomPanelReserve(struct RomPanelGridCell grid[40],
                    void *panelReservers[40],
                    s32 col,
                    s32 row,
                    void *actorToken);
u32 RomPanelUnreserve(struct RomPanelGridCell grid[40],
                      void *panelReservers[40],
                      s32 col,
                      s32 row,
                      const void *actorToken);
void *RomPanelGetReserver(const struct RomPanelGridCell grid[40],
                          void *const panelReservers[40],
                          s32 col,
                          s32 row);
u8 RomObjSpriteStepT1(u8 battlePaused,
                      u8 timeStopped,
                      u8 objFlags00,
                      u8 hasCollData,
                      u8 frozen18,
                      u8 animReq10,
                      u8 *ioAnimCur11);
u8 RomObjSpriteStepT3(u8 battlePaused,
                      u8 objFlags00,
                      u8 animReq10,
                      u8 *ioAnimCur11);
u8 RomHudHpGaugeStep(struct RomHudHpGaugeState *hud,
                     u16 curHp,
                     u16 maxHp,
                     u8 battlePaused,
                     u8 suppressBeep);
u8 RomHudFaceGet(u8 emotion,
                 u8 form,
                 u8 turnsUsed18,
                 s8 maxTurns19,
                 u8 isBlueMoon,
                 u8 *outTurnsLeft);

/* --- core_map_script_vm_rom.c (ROM-traced: dat_0802A7D0, 0x0802A8D0..0x0802AFCE; C4-B2 prep) --- */
struct RomMapScriptVmRam {
    u8 raw[0x34]; /* exact 0x34-byte GBA RAM layout at 0x0200B490 (+8=init, +0xC=cont, +0x10=sec) */
};

typedef u8  (*RomGbaBusRead8Fn)(u32 addr, void *ctx);
typedef u16 (*RomGbaBusRead16Fn)(u32 alignedAddr, void *ctx);
typedef u32 (*RomGbaBusRead32Fn)(u32 alignedAddr, void *ctx);
typedef void (*RomGbaBusWrite8Fn)(u32 addr, u8 val, void *ctx);
typedef void (*RomGbaBusWrite16Fn)(u32 alignedAddr, u16 val, void *ctx);
typedef void (*RomGbaBusWrite32Fn)(u32 alignedAddr, u32 val, void *ctx);

struct RomMapScriptExtCallbacks;

struct RomMapScriptMemView {
    const u8 *rom;
    u32 romSize;
    u8 *ewram;
    u8 *iwram;
    struct RomEventFlags *eventFlags;
    u8 *gameState;
    u8 *progress;
    s32 playerZ;
    /* Optional full-bus callbacks for A5/A6 (non-ROM/RAM addresses); zero-init leaves unused */
    RomGbaBusRead8Fn   busRead8;
    RomGbaBusRead16Fn  busRead16;
    RomGbaBusRead32Fn  busRead32;
    RomGbaBusWrite8Fn  busWrite8;
    RomGbaBusWrite16Fn busWrite16;
    RomGbaBusWrite32Fn busWrite32;
    void *busCtx;
    /* Optional cprep6 Part B extensions; zero-init keeps pure-only behavior */
    const struct RomMapScriptExtCallbacks *ext;
    u32 flagsBaseAddr;
    u8  isBlueMoon;
};

u32 RomGbaVmReadRegU16(const u8 *ewram, u32 vmAddr, u8 off);
u32 RomGbaMsOp03_JumpIfFlagSet(const u8 *code, const u8 *ewram, u32 vmAddr, u32 flagsBaseAddr, u32 *ioPc);
u32 RomGbaMsOp05_JumpIfFlagClear(const u8 *code, const u8 *ewram, u32 vmAddr, u32 flagsBaseAddr, u32 *ioPc);
u32 RomGbaMsOp1C_SetFlag(const u8 *code, u8 *ewram, u32 vmAddr, u32 flagsBaseAddr, u32 *ioPc);
u32 RomGbaMsOp1D_ClearFlag(const u8 *code, u8 *ewram, u32 vmAddr, u32 flagsBaseAddr, u32 *ioPc);

u8 RomMapScriptReadU8(const u8 *code, u32 off);
s8 RomMapScriptReadS8(const u8 *code, u32 off);
u16 RomMapScriptReadU16(const u8 *code, u32 off);
s16 RomMapScriptReadS16(const u8 *code, u32 off);
u32 RomMapScriptReadU32(const u8 *code, u32 off);
u32 RomMsOp00_End(u32 *ioPc);
u32 RomMsOp01_Jump(const u8 *code, u32 *ioPc);
u32 RomMsOp02_JumpIfProgressInRange(const u8 *code, u8 gsProgress06, u32 *ioPc);
u32 RomMsOp03_JumpIfFlagSet(const u8 *code,
                            const struct RomMapScriptVmRam *vm,
                            const struct RomEventFlags *eventFlags,
                            u32 *ioPc);
u32 RomMsOp04_JumpIfFlagRangeAllSet(const u8 *code,
                                    const struct RomEventFlags *eventFlags,
                                    u32 *ioPc);
u32 RomMsOp05_JumpIfFlagClear(const u8 *code,
                              const struct RomMapScriptVmRam *vm,
                              const struct RomEventFlags *eventFlags,
                              u32 *ioPc);
u32 RomMsOp06_JumpIfFlagRangeNotAllSet(const u8 *code,
                                       const struct RomEventFlags *eventFlags,
                                       u32 *ioPc);
u32 RomMsOp07_JumpIfMemEq(const u8 *code,
                          const struct RomMapScriptMemView *mem,
                          u32 *ioPc);
u32 RomMsOp0E_JumpIfBattleResultEq(const u8 *code, u8 gsBattleResult0E, u32 *ioPc);
u32 RomMsOp0F_JumpIfBattleResultNe(const u8 *code, u8 gsBattleResult0E, u32 *ioPc);
u32 RomMsOp12_JumpIfPlayerZEq(const u8 *code, s32 playerZ, u32 *ioPc);
u32 RomMsOp13_JumpIfPlayerZNe(const u8 *code, s32 playerZ, u32 *ioPc);
u32 RomMsOp14_JumpIfGs58Eq(const u8 *code, u32 gsWord58, u32 *ioPc);
u32 RomMsOp15_JumpIfGs58Ne(const u8 *code, u32 gsWord58, u32 *ioPc);
u32 RomMsOp16_JumpIfPlaythroughInRange(const u8 *code, u8 playthrough0D, u32 *ioPc);
u32 RomMsOp1B_SetGs12_13(const u8 *code, u8 *gameState, u32 *ioPc);
u32 RomMsOp1C_SetFlag(const u8 *code,
                      const struct RomMapScriptVmRam *vm,
                      struct RomEventFlags *eventFlags,
                      u32 *ioPc);
u32 RomMsOp1D_ClearFlag(const u8 *code,
                        const struct RomMapScriptVmRam *vm,
                        struct RomEventFlags *eventFlags,
                        u32 *ioPc);
u32 RomMsOp1E_SetFlagRange(const u8 *code, struct RomEventFlags *eventFlags, u32 *ioPc);
u32 RomMsOp1F_ClearFlagRange(const u8 *code, struct RomEventFlags *eventFlags, u32 *ioPc);
u32 RomMsOp20_SetFlagList(const u8 *code,
                          const struct RomMapScriptMemView *mem,
                          u32 *ioPc);
u32 RomMsOp21_ClearFlagList(const u8 *code,
                            const struct RomMapScriptMemView *mem,
                            u32 *ioPc);
u32 RomMsOp24_WriteMemU8(const u8 *code,
                         const struct RomMapScriptMemView *mem,
                         u32 *ioPc);
u32 RomMsOp25_WriteMemU16(const u8 *code,
                          const struct RomMapScriptMemView *mem,
                          u32 *ioPc);
u32 RomMsOp26_WriteMemU32(const u8 *code,
                          const struct RomMapScriptMemView *mem,
                          u32 *ioPc);
u32 RomMsOp27_WriteGsU8(const u8 *code, u8 *gameState, u32 *ioPc);
u32 RomMsOp28_WriteProgressU8(const u8 *code, u8 *progress, u32 *ioPc);
u32 RomMsOp36_SetSecondaryScript(const u8 *code,
                                 struct RomMapScriptVmRam *vm,
                                 u32 *ioPc);
u32 RomMapScriptRunAt(struct RomMapScriptVmRam *vm,
                      const struct RomMapScriptMemView *mem,
                      u32 startAddr,
                      u32 maxSteps,
                      u8 *outUnhandledOp);
u32 RomMapScriptInitAndRun(struct RomMapScriptVmRam *vm,
                           const struct RomMapScriptMemView *mem,
                           u32 initAddr,
                           u32 contAddr,
                           u32 maxSteps,
                           u8 *outUnhandledOp);
u32 RomMapScriptRunContinuous(struct RomMapScriptVmRam *vm,
                              const struct RomMapScriptMemView *mem,
                              u32 maxSteps,
                              u8 *outUnhandledOp);
u32 RomMapScriptRunSecondary(struct RomMapScriptVmRam *vm,
                             const struct RomMapScriptMemView *mem,
                             u32 maxSteps,
                             u8 *outUnhandledOp);

/* --- core_npc_vm_rom.c (ROM-traced: sub_080A857C/598, dat_080A85D0; C4-B2 prep) --- */
struct RomNpcObjRam {
    u8 raw[0x98]; /* exact 0x98-byte GBA NPC object layout (+0x19=yield, +0x1F=wait, +0x50=pc, +0x5C=auxPc) */
};

struct RomNpcExtCallbacks;

struct RomNpcVmMemView {
    const u8 *rom;
    u32 romSize;
    struct RomEventFlags *eventFlags;
    u8 *gameState;
    u8 *progress;
    u8 *cutsceneRam;
    /* Optional cprep7 A1/Part B extensions; zero-init preserves old behavior */
    u8 *ewram;
    u32 flagsBaseAddr;
    const struct RomNpcExtCallbacks *ext;
    u8 isBlueMoon;
};

u16 RomNpcReadU16(const u8 *p);
u32 RomNpcReadU32(const u8 *p);
void RomNpcWaitTimerStep(struct RomNpcObjRam *npc);
void RomNpcInitScript(struct RomNpcObjRam *npc, u32 scriptAddr);
void RomNpcResumeScript(struct RomNpcObjRam *npc);
void RomNpcYieldScript(struct RomNpcObjRam *npc);
void RomNpcSaveActionForTalk(struct RomNpcObjRam *npc);
u32 RomNpcCheckInteractHit(const struct RomNpcObjRam *npc);
u32 RomNpcStepOpcode(struct RomNpcObjRam *npc,
                     const struct RomNpcVmMemView *mem,
                     const u8 *code,
                     u32 *ioPc);
u32 RomNpcRunPrimary(struct RomNpcObjRam *npc,
                     const struct RomNpcVmMemView *mem,
                     u32 maxSteps,
                     u8 *outUnhandledOp);
u32 RomNpcRunSecondary(struct RomNpcObjRam *npc,
                       const struct RomNpcVmMemView *mem,
                       u32 maxSteps,
                       u8 *outUnhandledOp);

/* --- core_cutscene_vm_rom.c (ROM-traced: 0x0802BD10..0x0802D093, dat_0802C140; C4-B2 prep) --- */
struct RomCutsceneVmRam {
    u8 raw[0x84]; /* exact 0x84-byte GBA Cutscene VM layout ([sl+0x10]: +0x1C..+0x28=4 threads, +0x2C=waitBits) */
};

typedef u32 (*RomCutsceneAuxFn)(void *ctx);

void RomCutsceneStart(struct RomCutsceneVmRam *vm, u32 scriptAddr, u32 arg, u8 isBlueMoon);
void RomCutsceneEnd(struct RomCutsceneVmRam *vm, u8 isBlueMoon);
void RomCutsceneEndAndClearProgress(struct RomCutsceneVmRam *vm, u8 *progress, u8 isBlueMoon);
void RomCutsceneFinishIfEnded(struct RomCutsceneVmRam *vm);
u32 RomCutsceneIsActive(const struct RomCutsceneVmRam *vm);
void RomCutsceneSetWaitBit(struct RomCutsceneVmRam *vm, u32 bit);
void RomCutsceneClearWaitBit(struct RomCutsceneVmRam *vm, u32 bit);
u32 RomCutsceneTestWaitBit(const struct RomCutsceneVmRam *vm, u32 bit);
u32 RomCsOp00_End(struct RomCutsceneVmRam *vm, u8 isBlueMoon);
u32 RomCsOp01_EndClearProgress(struct RomCutsceneVmRam *vm, u8 *progress, u8 isBlueMoon);
u32 RomCsOp02_WaitFramesU8(struct RomCutsceneVmRam *vm, const u8 *code, u32 *ioPc);
u32 RomCsOp03_WaitFramesU16(struct RomCutsceneVmRam *vm, const u8 *code, u32 *ioPc);
u32 RomCsOp08_WaitCamBusy13(const struct RomCutsceneVmRam *vm, u32 *ioPc);
u32 RomCsOp09_WaitRegEq(const struct RomCutsceneVmRam *vm, const u8 *code, u32 *ioPc);
u32 RomCsOp0A_WaitThreadIdle(const struct RomCutsceneVmRam *vm,
                             const struct RomMapScriptMemView *mem,
                             const u8 *code, u32 *ioPc, u8 isBlueMoon);
u32 RomCsOp0D_WaitFlagSet(const struct RomEventFlags *eventFlags, const u8 *code, u32 *ioPc);
u32 RomCsOp0E_WaitFlagClear(const struct RomEventFlags *eventFlags, const u8 *code, u32 *ioPc);
u32 RomCsOp10_Yield(void);
u32 RomCsOp11_SpawnThread(struct RomCutsceneVmRam *vm, const u8 *code, u32 *ioPc);
u32 RomCsOp12_KillThread(struct RomCutsceneVmRam *vm, const u8 *code, u32 *ioPc, u8 isBlueMoon);
u32 RomCsOp13_SetSkipTarget38(struct RomCutsceneVmRam *vm, const u8 *code, u32 *ioPc);
u32 RomCsOp1B_JumpIfRegEq(const struct RomCutsceneVmRam *vm, const u8 *code, u32 *ioPc);
u32 RomCutsceneStepFrame(struct RomCutsceneVmRam *vm,
                         const struct RomMapScriptMemView *mem,
                         u8 skipPressed,
                         u8 isBlueMoon,
                         u32 maxStepsPerThread,
                         RomCutsceneAuxFn auxFn,
                         void *auxCtx,
                         u8 *outUnhandledOp);

/* --- core_soul_rules_rom.c (ROM-traced: 0x0801FFC6, 0x0800E194..E28A, 0x0800D554..D634, 0x0800D98A; C3-B4 prep) --- */
struct RomBattleHandQueueDmg {
    u8 cursor;      /* +0x00 */
    u8 pad01;       /* +0x01 */
    u16 chips[6];   /* +0x02..+0x0D (0xFFFF terminated) */
    u8 pad0E[0x18]; /* +0x0E..+0x25 (ROM intermediate fields so dmg[0] sits at +0x26) */
    u16 dmg[6];     /* +0x26..+0x31 (+0x24 relative to chips[k] in ROM) */
};

u8 RomSoulUniteFindForKind(u8 chipSubKind07,
                           const struct RomEventFlags *eventFlags,
                           const u8 soulFlags[12],
                           u32 usedSoulMask);
u32 RomSoulBoostHandNull10(struct RomBattleHandQueueDmg *hq,
                           const struct RomChipRecord44 *chipTable,
                           u32 chipCount);
u32 RomSoulBoostHandNullBreak30(struct RomBattleHandQueueDmg *hq,
                                const struct RomChipRecord44 *chipTable,
                                u32 chipCount);
u32 RomSoulBoostHandWind10(struct RomBattleHandQueueDmg *hq,
                           const struct RomChipRecord44 *chipTable,
                           u32 chipCount);
u32 RomSoulIsChargeCountReady(u8 aiField05);
void RomSoulArmTimer1(u8 curForm24, s16 *ioAiTimer2C);
void RomSoulIncChargeCount(u8 curForm24, u8 *ioAiField05);
u8 RomEmotionApplyChip2xRule(u8 chipFlags09,
                             u8 emotion,
                             u16 *ioDamage08,
                             u8 *ioMood,
                             u8 *outClearAnger);
u8 RomChipCheckKarmaUse470(s32 karma,
                           u8 chipAlign15,
                           u8 chipFamily0B,
                           u8 *outFailed);
u32 RomChipCheckKarmaHeld480(s32 karma, u8 chipAlign15);
u8 RomEmotionCheckSynchroAura(u8 naviId23,
                              u8 form24,
                              u8 version04,
                              u16 hp24,
                              u8 emotion,
                              u8 undershirtStat28,
                              u32 auraObj60,
                              u8 *outSynchroStat22,
                              u32 *ioStatusBits);

/* --- cprep2 A3/A6 additions (core_panel_rom.c & core_oam_rom.c) --- */
struct RomPanelStepCellState {
    u8 type00;         /* +0x00 */
    u32 flags04;       /* +0x04 */
    u32 flagsLast08;   /* +0x08 */
    u16 brokenTimer0C; /* +0x0C */
    u16 lavaTimer0E;   /* +0x0E */
    u16 sandTimer12;   /* +0x12 (bit 15 = armed) */
};

u8 RomPanelStepCell(struct RomPanelStepCellState *cell,
                    u8 *outDisplayType,
                    u8 *outNeedsFlagRefresh,
                    u8 *outPlayBreakSfx);
void RomSpriteObjSetPaletteBankRaw(struct RomSpriteObj *sp, u8 rawBits);

/* --- core_ngplus_rom.c (ROM-traced: 0x08000EC0..0x0800175F; 15 NG+ Backup/Restore pairs, C2-B5 rest) --- */
u32 RomNgPlusBackupEventFlags(u8 *ewram, u32 slAddr, u32 r7);
u32 RomNgPlusRestoreEventFlags(u8 *ewram, u32 slAddr, u32 r7);
u32 RomNgPlusBackupTournamentFlags(u8 *ewram, u32 slAddr, u32 r7);
u32 RomNgPlusRestoreTournamentFlags(u8 *ewram, u32 slAddr, u32 r7);
u32 RomNgPlusBackupLibraryBits(u8 *ewram, u32 slAddr, u32 r7);
u32 RomNgPlusRestoreLibraryBits(u8 *ewram, u32 slAddr, u32 r7);
u32 RomNgPlusBackupPaLibraryBits(u8 *ewram, u32 slAddr, u32 r7);
u32 RomNgPlusRestorePaLibraryBits(u8 *ewram, u32 slAddr, u32 r7);
u32 RomNgPlusBackupNaviCustAndRecords(u8 *ewram, u32 slAddr, u32 r7);
u32 RomNgPlusRestoreNaviCustAndRecords(u8 *ewram, u32 slAddr, u32 r7);
u32 RomNgPlusBackupLinkAndVsData(u8 *ewram, u32 r7);
u32 RomNgPlusRestoreLinkAndVsData(u8 *ewram, u32 r7);
u32 RomNgPlusBackupShopAndMailData(u8 *ewram, u32 slAddr, u32 r7);
u32 RomNgPlusRestoreShopAndMailData(u8 *ewram, u32 slAddr, u32 r7);
u32 RomNgPlusBackupSoulIcons(u8 *ewram, u32 r7);
u32 RomNgPlusRestoreSoulIcons(u8 *ewram, u32 r7);
u32 RomNgPlusBackupSoulPool(u8 *ewram, u32 slAddr, u32 r7, u8 isBlueMoon);
u32 RomNgPlusRestoreSoulPool(u8 *ewram, u32 slAddr, u32 r7, u8 isBlueMoon);
u32 RomNgPlusBackupMysteryData(u8 *ewram, u32 slAddr, u32 r7);
u32 RomNgPlusRestoreMysteryData(u8 *ewram, u32 slAddr, u32 r7);
u32 RomNgPlusBackupFoldersAndPack(u8 *ewram, u32 slAddr, u32 r7);
u32 RomNgPlusRestoreFoldersAndPack(u8 *ewram, u32 slAddr, u32 r7);
u32 RomNgPlusBackupItemsAndSubChips(u8 *ewram, u32 slAddr, u32 r7);
u32 RomNgPlusRestoreItemsAndSubChips(u8 *ewram, u32 slAddr, u32 r7);
u32 RomNgPlusBackupKeyItems(u8 *ewram, u32 slAddr, u32 r7);
u32 RomNgPlusRestoreKeyItems(u8 *ewram, u32 slAddr, u32 r7);
u32 RomNgPlusBackupExtraSaveSlots(u8 *ewram, u32 slAddr, u32 r7);
u32 RomNgPlusRestoreExtraSaveSlots(u8 *ewram, u32 slAddr, u32 r7);
u32 RomNgPlusBackupCoreStats(u8 *ewram, u32 slAddr, u32 r7);
u32 RomNgPlusRestoreCoreStats(u8 *ewram, u32 slAddr, u32 r7);

/* --- core_sprite_loader_rom.c (ROM-traced: 0x08002A4A, 0x08002AEC, 0x08002BA6; cprep2 B2) --- */
typedef void (*RomLz77DecompFn)(u32 romSrcAddr, u32 ewramDstAddr, void *ctx);
typedef void (*RomEnemySpriteKeyFn)(u8 enemyId, u8 *outListOff, u8 *outSpriteIdx, void *ctx);

u32 RomGbaSpriteCacheLoadList(u8 *ewram,
                              const u8 *rom,
                              u32 romSize,
                              u32 spriteListsTableAddr,
                              u32 listAddr,
                              RomLz77DecompFn lz77WramFn,
                              void *ctx);
u32 RomGbaSpriteCachePreload(u8 *ewram,
                             const u8 *rom,
                             u32 romSize,
                             u32 spriteListsTableAddr,
                             u32 formationAddr,
                             RomEnemySpriteKeyFn enemyKeyFn,
                             RomLz77DecompFn lz77WramFn,
                             void *ctx);
u32 RomGbaSpriteCacheLoadEnemyTemp(u8 *ewram,
                                   const u8 *rom,
                                   u32 romSize,
                                   u32 spriteListsTableAddr,
                                   u8 enemyId,
                                   RomEnemySpriteKeyFn enemyKeyFn,
                                   RomLz77DecompFn lz77WramFn,
                                   void *ctx);

/* --- core_camera_scroll_rom.c (ROM-traced: 0x080260BC..0x08026142; cprep2 B3) --- */
void RomCameraApplyScrollAll3(u8 *ewram, u32 slAddr);
void RomCameraApplyScrollBg01(u8 *ewram, u32 slAddr);
void RomCameraApplyScrollBg1Only(u8 *ewram, u32 slAddr);
void RomCameraApplyScrollBg0Only(u8 *ewram, u32 slAddr);

/* --- core_status_effects_rom.c (ROM-traced: 0x0800AE58, 0x08012DB2..0x08013588; cprep2 B4) --- */
void RomStatusCollSyncPanel(u8 *ewram, u32 actorAddr);
void RomStatusCollDeactivate(u8 *ewram, u32 actorAddr);
void RomStatusCollSetActive(u8 *ewram, u32 actorAddr, u8 val);
void RomStatusBarrierSet(u8 *ewram, u32 actorAddr, u8 kind);
void RomStatusBarrierClear(u8 *ewram, u32 actorAddr);
void RomStatusSetBits(u8 *ewram, u32 actorAddr, u32 mask);
void RomStatusClearBits(u8 *ewram, u32 actorAddr, u32 mask);
u32  RomStatusGetBits(const u8 *ewram, u32 actorAddr);
void RomStatusSetAilmentBits(u8 *ewram, u32 actorAddr, u32 mask);
void RomStatusClearAilmentBits(u8 *ewram, u32 actorAddr, u32 mask);
u32  RomStatusGetAilmentBits(const u8 *ewram, u32 actorAddr);
void RomStatusSetGiven(u8 *ewram, u32 actorAddr, u8 val);
void RomStatusClearAllAilments(u8 *ewram, u32 actorAddr);
void RomStatusClearStunAilment(u8 *ewram, u32 actorAddr);
void RomStatusCheckHitStop(u8 *ewram, u32 actorAddr);
void RomStatusDecFlinchTimer(u8 *ewram, u32 actorAddr);
void RomStatusSetParam(u8 *ewram, u32 actorAddr, u32 lo, u32 hi);
void RomStatusApplyPendingAilment(u8 *ewram, u32 actorAddr);
void RomStatusApplyPendingAilmentGroup1(u8 *ewram, u32 actorAddr);
void RomStatusApplyAilmentCode(u8 *ewram, u32 timerActorAddr, u32 ailmentActorAddr, u8 code);
void RomStatusClearScratch(u8 *ewram, u32 actorAddr);
u32  RomStatusStepShadowTimer(u8 *ewram, u32 actorAddr);
void RomStatusCancelShadowOnHit(u8 *ewram, u32 actorAddr);
void RomStatusClearShadowTimer(u8 *ewram, u32 actorAddr);
void RomStatusResetHitFrameState(u8 *ewram, u32 actorAddr);
void RomStatusZeroHitDamageSlots(u8 *ewram, u32 actorAddr);
void RomStatusStepAllTimed(u8 *ewram, u32 actorAddr, u8 *outSpawnFxMask);

/* --- core_custom_screen_rom.c (ROM-traced: 0x0801ED30..0x08020232; cprep2 B5) --- */
typedef void (*RomShuffleU16Fn)(u32 ewramAddr, u32 count, u32 swaps, void *ctx);

void RomCustomTilemapFillRect(u8 *ewram, u32 col, u32 row,
                              u16 baseTile, u32 width, u32 height, u32 colMajor);
void RomCustomMarkUsedSoulBit(u8 *ewram, u32 soulId);
void RomCustomConsumeRegChipFlag(u8 *ewram, u32 slAddr, u32 queueAddr);
u32  RomCustomCodeTileAddr(s32 code, u32 codeTableAddr, u32 darkTileAddr);
u32  RomCustomHandHasDeckOff(const u8 *ewram, u32 deckByteOff);
void RomCustomDealHandFromDeck(u8 *ewram);
void RomCustomUpdateHandTilePalettes(u8 *ewram, u32 customAddr);
u32  RomCustomChipNameBank(u32 packedChip, u32 bank0Addr, u32 bank1Addr, u32 *outIndex);
void RomCustomShuffleUnpickedDeck(u8 *ewram, u32 customAddr, u32 slAddr,
                                  RomShuffleU16Fn shuffleFn, void *ctx);
void RomCustomPrepareShuffleScratch(u8 *ewram, u32 customAddr, u32 slAddr,
                                    RomShuffleU16Fn shuffleFn, void *ctx);
void RomCustomWriteBackShuffledDeck(u8 *ewram, u32 customAddr, u32 slAddr);

/* --- core_enemy_ai_rom.c (ROM-traced: 0x0800A17A..0x0800C09A, Mettaur 0x080B36E8..0x080B37F8; cprep2 B6) --- */
u8   RomAiTargetRowOrSelf(const u8 *ewram, u32 actorAddr, u32 targetActorAddr);
void RomAiTargetColRowOrSelf(const u8 *ewram, u32 actorAddr, u32 targetActorAddr,
                             u8 *outCol, u8 *outRow);
u32  RomAiInRangeExclusiveLow(s32 a, s32 b, s32 v);
u32  RomAiInRangeInclusive(s32 a, s32 b, s32 v);
void RomAiSetRequestBits(u8 *ewram, u32 actorAddr, u32 mask);
void RomAiClearRequestBits(u8 *ewram, u32 actorAddr, u32 mask);
u32  RomAiGetRequestBits(const u8 *ewram, u32 actorAddr);
u32  RomAiQueueSlotAddr(u32 side);
u16  RomAiGetCurrentQueuedChip(const u8 *ewram, u32 actorAddr);
u32  RomAiOfSideAddr(u32 side);
u32  RomAiKarmaPaletteTier(s32 karma);
void RomAiTakeSideData(u8 *ewram, u32 actorAddr);
void RomMettaurDecideState(u8 *ewram, u32 actorAddr, u32 isQueueHead,
                           u32 statusBits, u8 targetRow);
void RomMettaurConfusedWaitStep(u8 *ewram, u32 actorAddr, u32 rngVal);
u8   RomMettaurNextChaseRow(u8 selfRow, u8 targetRow);
u8   RomNaviGetPaletteNumber(u8 naviId);
u8   RomNaviGetSpecialPalette(u8 naviId);

/* --- cprep3 B1/B2 additions (core_custom_screen_rom.c: 0x0801FACC, 0x0801FAB8) --- */
u32  RomCustomChipIsSoulKind(const struct RomChipRecord44 *rec);
u16  RomCustomReadHandOrSpecialChip(const u8 *customRam,
                                    u8 fieldOff,
                                    const u16 *deck,
                                    const u16 *darkPool,
                                    const u16 *extraPool,
                                    u8 *outFromDarkPool);

/* --- core_karma_record_rom.c (ROM-traced: 0x0800F480; adopted from N3 in cprep4) --- */
void RomEmotionRecordArm(u8 *rec, u16 value, u32 word);

/* --- cprep5 A1-A3 & B1-B3 additions --- */
typedef void (*RomDmaPushFn)(u32 srcAddr, u32 dstAddr, u32 size, void *ctx);

/* core_custom_screen_rom.c (0x080078A8, 0x0801ED74, 0x0801EDA4, 0x0801EE38, 0x0801EECC, 0x0801EF00, 0x0801F58C, 0x0801F59C, 0x0801FDEC) */
void RomGbaDrawCmdQueuePush(u8 *iwram, u32 w0, u32 w1, u32 w2, u32 w3);
void RomCustomPushCursorOam(const u8 *ewram, u8 *iwram, const u8 *rom, u32 romSize,
                            u32 customAddr, u32 x, u32 y, u32 tableRomAddr);
void RomCustomDrawCursorMain(const u8 *ewram, u8 *iwram, const u8 *rom, u32 romSize,
                             u32 customAddr, u32 x, u32 y);
void RomCustomDrawCursorSub(const u8 *ewram, u8 *iwram, const u8 *rom, u32 romSize,
                            u32 customAddr, u32 x, u32 y);
void RomCustomDrawGaugeScroll(const u8 *ewram, u8 *iwram, u32 slAddr);
void RomCustomDrawOkButton(const u8 *ewram, u8 *iwram, u32 customAddr,
                           u32 gfxSrcAddr, RomDmaPushFn dmaPushFn, void *ctx);
void RomCustomPushDmaRepeat64(u32 srcAddr, u32 dstAddr, u32 count,
                              RomDmaPushFn dmaPushFn, void *ctx);
u32  RomCustomGetChipIconAddr(u32 chipIdRaw, const u8 *rom, u32 romSize,
                              u32 chipTableAddr, u32 blankIconAddr);
u32  RomCustomPushChipIconDma(u32 chipIdRaw, u32 dstVramAddr, const u8 *rom, u32 romSize,
                              u32 chipTableAddr, u32 blankIconAddr,
                              RomDmaPushFn dmaPushFn, void *ctx);

/* core_status_effects_rom.c (0x08012860, 0x08012ED0, 0x08012EF6) */
void RomStatusNormalizeHitPower(u8 *ewram, u32 collAddr);
u32  RomStatusGetCollMask(const u8 *rom, u32 romSize, u32 masksTableAddr, u32 side, u32 region);
void RomStatusCollRegionSet(u8 *ewram, const u8 *rom, u32 romSize, u32 masksTableAddr,
                            u32 actorAddr, u32 region1, u32 region2, u8 field0C);

/* core_navi_stats_rom.c (0x0800DA9A) */
void RomBattleApplySoulPassives02(struct RomNaviBattleStatsTable *tbl, u32 side,
                                  struct RomNaviPassiveOut *out);
void RomGbaApplySoulPassives02(u8 *ewram, u32 actorAddr);

/* core_karma_rom.c (0x0800F5A6, 0x0800F5B0) */
u16  RomBattleGetSideKarma(const u8 *ewram, u32 side);
void RomBattleSetSideKarma(u8 *ewram, u32 side, u16 karma);

/* core_side_tick_rom.c (0x08022D68, BM 0x08022D6C) */
u16  RomGbaSideRecordSubHp28(u8 *ewram, u32 side, s32 amount);

/* --- cprep6 Part A additions (A1-A7) --- */
void RomGbaZeroFillByHalfword(u8 *ewram, u32 dstAddr, u32 byteLen);

typedef u32  (*RomPanelCheckFn)(u32 col, u32 row, u32 m0, u32 m1, void *ctx);
typedef void (*RomPanelMarkFn)(u32 col, u32 row, void *ctx);

void RomStatusPanelBitOr(u8 *ewram, u32 col, u32 row, u32 collAddr);
u32  RomStatusPanelBitClear(u8 *ewram, u32 col, u32 row, u32 collAddr);
void RomStatusApplyPanelShape(u8 *ewram, const u8 *rom, u32 romSize,
                              u32 patternsTableAddr, u32 masksTableAddr,
                              u32 collAddr,
                              RomPanelCheckFn panelCheckFn,
                              RomPanelMarkFn panelMarkFn,
                              void *ctx);

u32  RomBattleIsBlockedByState(const u8 *ewram, u32 slAddr);
u32  RomBattleCanShowAddButton(const u8 *ewram, u32 slAddr, u32 flagsBaseAddr);
u32  RomBattleIsDemoOrLockedFlag(const u8 *ewram, u32 flagsBaseAddr);

u32  RomCustomGetCursorDescBank(const u8 *customRam,
                                const u16 *deck,
                                const u16 *darkPool,
                                const u16 *extraPool,
                                u32 gatePassed,
                                u32 fallbackValid,
                                u32 bank0Addr,
                                u32 bank1Addr,
                                u32 *outIndex);
void RomCustomPushPreviewOkDma(u32 blankTileAddr, u32 previewGfxAddr, u32 previewPalAddr,
                               u32 padTileAddr, RomDmaPushFn dmaPushFn, void *ctx);
void RomCustomPushPreviewAddDma(const u8 *ewram, u32 customAddr,
                                u32 blankTileAddr, u32 previewGfxAddr, u32 previewPalAddr,
                                u32 padTileAddr, u32 digitTableAddr,
                                RomDmaPushFn dmaPushFn, void *ctx);

/* --- cprep6 Part B: 36 remaining map script opcodes (core_map_script_vm_rom.c) --- */
struct RomMapScriptExtCallbacks {
    void *ctx;
    s32  (*getItemCount)(u32 itemId, void *ctx);                            /* 0x08: sub_0802D4A8 */
    s32  (*chipPackCountById)(u32 chipId, void *ctx);                       /* 0x09: sub_0801922C */
    s32  (*chipPackCount)(u32 chipId, u32 code, void *ctx);                 /* 0x09: sub_08019214 */
    u32  (*queryMapCol)(u32 *outR1, void *ctx);                             /* 0x0C/0x0D: sub_080276F2 */
    u32  (*screenFadeIsBusy)(void *ctx);                                    /* 0x17: sub_08005B7C */
    u32  (*screenEffectIsActive)(void *ctx);                                /* 0x18: sub_0800266C */
    u32  (*camWaitCheck)(u32 arg0, void *ctx);                              /* 0x19: sub_0802DA1C */
    void (*screenFadeStart)(u32 mode, u32 speed, void *ctx);                /* 0x1A: sub_08005AFC */
    void (*callNative)(u32 fnAddr, u32 arg0, void *ctx);                    /* 0x22: bx r4 */
    void (*startCutscene)(u32 scriptAddr, u32 arg1, void *ctx);             /* 0x23: sub_0802BD10 */
    void (*tileAnimStart)(u32 arg0, void *ctx);                             /* 0x29: sub_08002048 */
    void (*tileAnimStartList)(u32 arg0, void *ctx);                         /* 0x2A: sub_08002500 */
    void (*tileAnimStop)(u32 slot, void *ctx);                              /* 0x2B: sub_08002098 */
    void (*playSfx)(u32 sfxId, void *ctx);                                  /* 0x2C: sub_08000560 */
    void (*playMusic)(u32 songId, void *ctx);                               /* 0x2D: sub_08000568 */
    void (*restoreAreaMusic)(void *ctx);                                    /* 0x2D: sub_0802BCCC+0802BD00 */
    void (*playMusicFaded)(u32 songId, u32 a1, u32 a2, void *ctx);          /* 0x2E: sub_080005F2 */
    void (*musicFadeOut)(u32 speed, u32 player, void *ctx);                 /* 0x2F: sub_080005DA */
    void (*stopAllSound)(void *ctx);                                        /* 0x30: sub_080006D4 */
    void (*itemAdd)(u32 itemId, u32 qty, void *ctx);                        /* 0x31: sub_0802D42C */
    void (*itemRemove)(u32 itemId, u32 qty, void *ctx);                     /* 0x31: sub_0802D488 */
    void (*mapHelper297AC)(u32 arg0, void *ctx);                            /* 0x32: sub_080297AC */
    void (*screenEffectStart)(u32 r0, u32 r1, u32 r2, void *ctx);           /* 0x34: sub_08002614 */
    void (*screenEffectStop)(void *ctx);                                    /* 0x35: sub_08002630 */
    void (*overlayTaskStart)(u32 taskId, void *ctx);                        /* 0x37: sub_08003808 */
    void (*overlayTaskStop)(void *ctx);                                     /* 0x38: sub_08003834 */
    void (*call0800F59C)(void *ctx);                                        /* 0x39: sub_0800F59C */
    void (*call08035130And2D4C4)(void *ctx);                                /* 0x3A: sub_08035130+0802D4C4 */
    void (*call0800D67E)(u32 arg0, void *ctx);                              /* 0x3B: sub_0800D67E */
    void (*call08036CC0And0F59C)(void *ctx);                                /* 0x3C: sub_08036CC0+0800F59C */
    void (*objectSpawnList)(u32 listAddr, void *ctx);                       /* 0x3D: sub_080034E4 */
    void (*objectDeleteKindsByMask)(u32 mask, void *ctx);                   /* 0x3D: sub_08003516 */
    void (*setFlagLogged1200)(u32 flag, void *ctx);                         /* 0x3E optional override */
    void (*writeChipKey)(u32 key, void *ctx);                               /* 0x3F: sub_080063B4 */
};

void RomGbaSetEventFlagLogged1200(u8 *ewram, u32 flagsBaseAddr, u32 flag);

u32 RomMsOp08_JumpIfItemCountInRange(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp09_JumpIfChipPackCountInRange(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp0A_JumpIfGs10Eq(const u8 *code, u8 gsVal10, u32 *ioPc);
u32 RomMsOp0B_JumpIfGs10Ne(const u8 *code, u8 gsVal10, u32 *ioPc);
u32 RomMsOp0C_JumpIfMapColEq(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp0D_JumpIfMapColNe(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp10_JumpIfGs0AEq(const u8 *code, u8 gsVal0A, u32 *ioPc);
u32 RomMsOp11_JumpIfProgress0ANe(const u8 *code, u8 progVal0A, u32 *ioPc);
u32 RomMsOp17_JumpIfFadeNotBusy(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp18_JumpIfScreenEffectActive(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp19_JumpIfCamWaitActive(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp1A_StartScreenFade(const u8 *code, const struct RomMapScriptVmRam *vm, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp22_CallNative(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp23_StartCutscene(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp29_TileAnimStart(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp2A_TileAnimStartList(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp2B_TileAnimStop(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp2C_PlaySfx(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp2D_PlayMusic(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp2E_PlayMusicFaded(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp2F_MusicFadeOut(const u8 *code, u8 *gameState, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp30_StopAllSound(const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp31_ItemAddOrRemove(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp32_MapHelper297AC(const u8 *code, const struct RomMapScriptVmRam *vm, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp33_SwapOpponentProgress(const u8 *code, const struct RomMapScriptMemView *mem, u32 *ioPc);
u32 RomMsOp34_ScreenEffectStart(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp35_ScreenEffectStop(const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp37_OverlayTaskStart(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp38_OverlayTaskStop(const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp39_Call0800F59C(const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp3A_Call08035130And2D4C4(const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp3B_Call0800D67E(const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp3C_Call08036CC0And0F59C(const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp3D_ObjectSpawnOrDelete(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);
u32 RomMsOp3E_SetFlagLoggedRange(const u8 *code, const struct RomMapScriptMemView *mem, u32 *ioPc);
u32 RomMsOp3F_WriteChipKey(const u8 *code, const struct RomMapScriptExtCallbacks *ext, u32 *ioPc);

/* --- cprep7: Parts A, B, C, D prototypes --- */
struct RomNpcExtCallbacks {
    void *ctx;
    void (*spriteLoad)(u32 r0, u32 r1, u32 r2, void *ctx);      /* 0x03: BN4_SPRITE_LOAD 0x0800287C */
    void (*spriteCall632C)(void *ctx);                          /* 0x03: IwramSpriteCall_632C_Obj 0x0800283C */
    void (*objKind2Delete)(void *ctx);                          /* 0x03: ObjectKind2_Delete 0x0800427A */
    void (*spriteSetFlag3Bit2)(void *ctx);                      /* 0x21: SpriteObj_SetFlag3Bit2 0x08002FE2 */
    void (*spritePauseAnim)(void *ctx);                         /* 0x22: SpriteObj_PauseAnim 0x08002E96 */
    void (*spriteResumeAnim)(void *ctx);                        /* 0x23: SpriteObj_ResumeAnim 0x08002EAC */
};

typedef void (*RomNpcCylinderPushFn)(u32 x, u32 y, u32 z, u32 r3, u32 r4, u32 r5, u32 hitOutAddr, void *ctx);

void RomGbaNpcWaitTimerStep(u8 *ewram, u32 npcAddr);
u32  RomGbaNpcCheckInteractHit(const u8 *ewram, u32 npcAddr);
void RomGbaNpcPushCollision(u8 *ewram, u32 npcAddr, RomNpcCylinderPushFn pushFn, void *ctx);
u32  RomGbaNpcStepOpcode(u8 *ewram, u32 npcAddr, const struct RomNpcVmMemView *mem, const u8 *code, u32 *ioPc);
u32  RomGbaNpcRunPrimary(u8 *ewram, u32 npcAddr, const struct RomNpcVmMemView *mem, u32 maxSteps, u8 *outUnhandledOp);
u32  RomGbaNpcRunSecondary(u8 *ewram, u32 npcAddr, const struct RomNpcVmMemView *mem, u32 maxSteps, u8 *outUnhandledOp);

u32 RomGbaCsOp02_WaitFramesU8(u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc);
u32 RomGbaCsOp03_WaitFramesU16(u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc);
u32 RomGbaCsOp09_WaitRegEq(const u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc);
u32 RomGbaCsOp0D_WaitFlagSet(const u8 *ewram, u32 flagsBaseAddr, const u8 *code, u32 *ioPc);
u32 RomGbaCsOp0E_WaitFlagClear(const u8 *ewram, u32 flagsBaseAddr, const u8 *code, u32 *ioPc);
u32 RomGbaCsOp1B_JumpIfRegEq(const u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc);

u32  RomCustomHandHasDeckOffEx(const u8 *ewram, u32 deckByteOff, u32 maskR7);
void RomCustomRecomputeSelectableEx(const u16 *pickedChips, const u8 *pickedIsSoul,
                                    u32 pickCount,
                                    const u16 handChips[10], u8 handFlags[10],
                                    u32 initSp04, u32 initSp0C);
u32  RomGbaPickGateCheck(const u8 *ewram,
                         u32 slAddr,
                         u16 packedChip,
                         const struct RomChipRecord44 *chipTable,
                         u32 chipCount,
                         u8 isBlueMoon,
                         u32 *outGatePassed);

/* --- cprep8: Parts A2/A3, B1/B2/B3/B5, Part C prototypes --- */
typedef void (*RomEnemyStepFn)(void *ctx);
typedef void (*RomStatusMoodFn)(u32 side, u32 val, void *ctx);
typedef void (*RomStatusVfxSpawnFn)(u32 actorAddr, void *ctx);
typedef void (*RomStatusCounterBannerFn)(void *ctx);
typedef void (*RomStatusPlaySfxFn)(u32 sfxId, void *ctx);
typedef void (*RomCsLz77Fn)(u32 srcAddr, u32 dstAddr, void *ctx);

struct RomChipAttackExtCallbacks {
    void *ctx;
    u32  (*chipPower)(u16 chipId, u32 side, void *ctx);                     /* 0x08019348 */
    void (*onChipSelectEC68)(u16 chipId, u8 f44, u8 f3e, void *ctx);        /* 0x0800EC68 */
    u32  (*soulBonusC47A)(u16 chipId, u8 form24, void *ctx);                /* 0x0800C47A */
    u32  (*soulBonusC4C4)(u16 chipId, u8 form24, void *ctx);                /* 0x0800C4C4 */
    u32  (*getEmotionF49C)(u32 side, void *ctx);                            /* 0x0800F49C */
    void (*setEmotionF4DE)(u32 side, u32 mood, void *ctx);                  /* 0x0800F4DE */
    void (*clearAngerC5EA)(void *ctx);                                      /* 0x0800C5EA */
    void (*incCounter8020)(u32 side, u32 idx, u32 delta, void *ctx);        /* 0x08008020 */
    void (*onChipFinishECFE)(u16 chipId, void *ctx);                        /* 0x0800ECFE */
    void (*playSfx)(u32 sfxId, void *ctx);                                  /* 0x08000560 */
};

u32  RomBattleGetMode(const u8 *ewram, u32 slAddr);
u32  RomBattleSideCounterGet(const u8 *ewram, u32 side, u32 idx);
u32  RomBattleSideCounterAddSat(u8 *ewram, u32 side, u32 idx, u32 delta);
void RomGbaBattleQueueMoveUp(u8 *ewram, u32 slAddr);
void RomGbaWriteChipKey(u8 *ewram, u32 slAddr, u32 chipId, u8 isBlueMoon);

void RomGbaEnemyApplyNaviPalette(u8 *ewram, u32 actorAddr, u8 palIdx);
void RomEnemyMettaurPanelFlags(const u8 *ewram, u32 actorAddr, u32 *outReq, u32 *outForbid);
u32  RomEnemyMettaurPickRandRow(const u8 *ewram, u32 actorAddr, u32 rngVal,
                                RomPanelCheckFn walkFn, void *ctx,
                                u32 *outCol, u32 *outRow);
void RomEnemyMettaurChaseStep(u8 *ewram, u32 actorAddr, u32 aiAddr,
                              u32 targetCol, u32 targetRow,
                              RomEnemyStepFn moveStepFn, void *ctx);
void RomEnemyMettaurWanderStep(u8 *ewram, u32 actorAddr, u32 aiAddr,
                               u32 rngVal, RomPanelCheckFn walkFn,
                               RomEnemyStepFn moveStepFn, void *ctx);
void RomEnemyMettaurIdleDispatch(u8 *ewram, u32 actorAddr, u32 aiAddr,
                                 u32 rngVal, RomPanelCheckFn walkFn,
                                 RomEnemyStepFn moveStepFn, void *ctx);

u32  RomSoulStubReturnZero(void);
u8   RomGbaChipAttackResolve(u8 *ewram, u32 slAddr, u32 actorAddr, u32 atkOutAddr,
                             u8 useFlagR0,
                             const struct RomChipRecord44 *chipTable, u32 chipCount,
                             const struct RomChipAttackExtCallbacks *ext);

void RomStatusBeginStep(u8 *ewram, const u8 *rom, u32 romSize,
                        u32 actorAddr, u32 timeStopActive,
                        u32 patternsTableAddr, u32 masksTableAddr,
                        RomPanelCheckFn panelCheckFn, RomPanelMarkFn panelMarkFn, void *ctx);
void RomStatusApplyMoodDamage(u8 *ewram, u32 slAddr, u32 flagsBaseAddr, u32 actorAddr,
                              RomStatusMoodFn moodHitFn, RomStatusMoodFn moodDmgFn, void *ctx);
u32  RomStatusSpawnAilmentVfx(const u8 *ewram, u32 actorAddr, RomStatusVfxSpawnFn spawnFn, void *ctx);
u32  RomStatusCheckCounterHit(u8 *ewram, u32 actorAddr,
                              RomStatusCounterBannerFn bannerFn, RomStatusPlaySfxFn sfxFn, void *ctx);

u32  RomCutsceneIsScript9D694(const struct RomCutsceneVmRam *vm, u32 targetScriptAddr);
u32  RomCutsceneIsScript9D2C0(const struct RomCutsceneVmRam *vm, u32 targetScriptAddr);
u32  RomCutsceneIsSkipPressed(const u8 *ewram, u32 slAddr);
s32  RomCutsceneCamEaseDelta(s32 delta);
u8   RomCsCamReadU8(const u8 *code, u32 off);
s8   RomCsCamReadS8(const u8 *code, u32 off);
u16  RomCsCamReadU16(const u8 *code, u32 off);
s16  RomCsCamReadS16(const u8 *code, u32 off);
u32  RomCsCamReadU32(const u8 *code, u32 off);
u32  RomCsOp34_WriteNpcPtrByte(u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc);
u32  RomCsOp35_WriteVmByte(u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc);
u32  RomCsOp3A_LoadTextArchive(struct RomCutsceneVmRam *vm, const u8 *code, u32 *ioPc,
                               RomCsLz77Fn lz77Fn, void *ctx);

/* --- cprep9: Parts B, C, A, D prototypes --- */
struct RomCsCamExtCallbacks {
    void *ctx;
    void (*openDialogue)(u32 textArc, u32 idx, void *ctx);          /* 0x18: OpenCustomDialogue 0x0804E3B4 */
    void (*tileAnimStart)(u32 arg0, void *ctx);                     /* 0x20: TileAnim_Start 0x08002048 */
    void (*tileAnimStop)(u32 slot, void *ctx);                      /* 0x24: TileAnim_Stop 0x08002098 */
    void (*screenFadeStart)(u32 mode, u32 speed, void *ctx);        /* 0x28: ScreenFadeStart 0x08005AFC */
    u32  (*screenFadeIsBusy)(void *ctx);                            /* 0x2C: ScreenFadeIsBusy 0x08005B7C */
    void (*musicFadeOut)(u32 a0, u32 a1, void *ctx);                /* 0x38: SoundQueue_MPlayFadeOut 0x080005DA */
    void (*playMusic)(u32 songId, void *ctx);                       /* 0x3C: BN4_PLAY_MUSIC 0x08000568 */
};

struct RomCsCamAuxCtx {
    u8 *ewram;
    const u8 *rom;
    u32 romSize;
    u32 slAddr;
    u32 flagsBaseAddr;
    const struct RomCsCamExtCallbacks *ext;
    u8 lastUnhandledOp;
};

struct RomChipPowerExtCallbacks {
    void *ctx;
    u32 (*findPlayer)(u32 side, void *ctx);                         /* 0x0800C456 BN4_FIND_PLAYER */
    u32 (*countHolePanels)(void *ctx);                              /* 0x08009F40 side 0 + side 1 */
    u32 (*getEntry45Val)(u32 side, void *ctx);                      /* 0x08022D8A / 0x080168BE */
};

u32  RomGbaDialogueIsBusy(const u8 *ewram, u32 mask);
u32  RomGbaDialogueGetChoice(const u8 *ewram);
void RomGbaCameraSetFollow(u8 *ewram, u32 slAddr, u8 mode, u32 targetAddr);
void RomGbaCutsceneCamStart(u8 *ewram, u32 slAddr, u32 scriptAddr);
void RomGbaCutsceneCamStop(u8 *ewram, u32 slAddr);
u32  RomGbaCutsceneCamSubVmStep(u8 *ewram, const u8 *rom, u32 romSize,
                                u32 slAddr, u32 flagsBaseAddr,
                                const struct RomCsCamExtCallbacks *ext,
                                u8 *outUnhandledOp);
u32  RomGbaCutsceneCamSubVmAuxAdapter(void *ctx);

u32  RomGbaCsOp04_WaitDialogueMask(const u8 *ewram, const u8 *code, u32 *ioPc);
u32  RomCsOp05_WaitSubA6F4CEq(const u8 *code, u32 curVal, u32 *ioPc);
u32  RomCsOp06_WaitSubA6E38Zero(u32 curVal, u32 *ioPc);
u32  RomCsOp07_WaitFadeDone(u32 fadeNotBusy, u32 *ioPc);
u32  RomCsOp0B_WaitScreenEffectDone(u32 isActive, u32 *ioPc);
u32  RomCsOp0C_WaitCam2DA1C(u32 isActive, u32 *ioPc);
u32  RomCsOp0F_WaitOverlayTaskDone(u32 isActive, u32 *ioPc);
u32  RomCsOp36_OpenDialogue(const struct RomCutsceneVmRam *vm, const u8 *code, u32 *ioPc,
                            void (*openDialogueFn)(u32 textArc, u32 idx, void *ctx), void *ctx);
u32  RomGbaCsOp39_JumpChoice(const u8 *ewram, const u8 *code, u32 *ioPc);
u32  RomGbaCsOp50_StartOrStopCamSubVm(struct RomCutsceneVmRam *vm, u8 *ewram, u32 slAddr,
                                      const u8 *code, u32 *ioPc);
u32  RomGbaCsOp56_CameraShake(u8 *ewram, u32 slAddr, const u8 *code, u32 *ioPc);

u32  RomSoulChipBonus2xFlag(const struct RomChipRecord44 *rec, u8 form24);
u32  RomSoulChipBonusChargeFlag(const struct RomChipRecord44 *rec, u8 form24);
void RomGbaResetEmotionHistBuf(u8 *ewram);
void RomGbaClearAngerState(u8 *ewram, u32 actorAddr,
                           void (*setEmotionFn)(u32 side, u32 mood, void *ctx), void *ctx);
void RomGbaChipUsageRecord(u8 *ewram, u32 slAddr, u32 actorAddr,
                           u16 chipId, u8 handFlag44, u8 handFlag3E,
                           const struct RomChipRecord44 *chipTable, u32 chipCount);
void RomGbaChipComboHistPush(u8 *ewram, u32 actorAddr, u16 chipId,
                             const struct RomChipRecord44 *chipTable, u32 chipCount,
                             void (*flushFn)(void *ctx), void *ctx);

u32  RomGbaChipPower_MaxHp500(const u8 *ewram, u32 slAddr, u32 side, u32 oppActorAddr);
u32  RomGbaChipPower_SpPower(const u8 *ewram, const u8 *rom, u32 romSize,
                             u32 flagsBaseAddr, u32 side, u16 rawPower, u32 dsTableAddr);
u32  RomGbaChipPower_DsPower(const u8 *rom, u32 romSize, u32 totalHolePanels, u16 rawPower, u32 dsTableAddr);
u32  RomGbaChipPower_Entry45(u32 rawVal);
u32  RomGbaChipPower_MissingHp(const u8 *ewram, u32 selfActorAddr);
u32  RomGbaChipPower_CounterTier(const u8 *ewram, u32 flagsBaseAddr, u32 side, u32 baseVal);
u32  RomGbaChipPower_HpMod100(const u8 *ewram, u32 selfActorAddr);
u32  RomGbaChipPower_HalfMaxHp(const u8 *ewram, u32 slAddr, u32 oppActorAddr);
u32  RomGbaChipPowerResolve(const u8 *ewram, const u8 *rom, u32 romSize,
                            u32 slAddr, u32 flagsBaseAddr, u32 dsTableAddr,
                            u16 chipId, u32 side,
                            const struct RomChipRecord44 *chipTable, u32 chipCount,
                            const struct RomChipPowerExtCallbacks *ext);

u32  RomGbaNaviCustBugLevel(const u8 *ewram, u32 slAddr, u32 bugId);
void RomGbaRecalcMaxHp(u8 *ewram, u32 slAddr);

/* --- cprep10: Parts D, B, A, C prototypes --- */
typedef void (*RomEnemySpawnFxFn)(u32 x, u32 y, u32 z, u32 fxKind, void *ctx);

u32  RomGbaPickGateCheckIcon(const u8 *ewram, u32 slAddr, u16 packedChip,
                             const struct RomChipRecord44 *chipTable, u32 chipCount,
                             u8 isBlueMoon, u32 *outGatePassed);
u16  RomGbaCustomIconGate(const u8 *ewram, u32 slAddr, u32 customAddr, u16 packedChip,
                          const struct RomChipRecord44 *chipTable, u32 chipCount, u8 isBlueMoon);
void RomCustomDrawCursorMainAt38_80(const u8 *ewram, u8 *iwram, const u8 *rom, u32 romSize, u32 customAddr);
void RomCustomDrawCursorSubAt(const u8 *ewram, u8 *iwram, const u8 *rom, u32 romSize,
                              u32 customAddr, u32 x, u32 y);
u32  RomCustomGateAndPushChipIconDma(const u8 *ewram, u32 slAddr, u32 customAddr,
                                     u16 packedChip, u32 dstVramAddr,
                                     const u8 *rom, u32 romSize,
                                     u32 chipTableAddr, u32 blankIconAddr,
                                     const struct RomChipRecord44 *chipTable, u32 chipCount,
                                     u8 isBlueMoon, RomDmaPushFn dmaPushFn, void *ctx);
u32  RomCustomPushChipCodeDma(s32 code, u32 dstVramAddr, u32 codeTableAddr, u32 darkTileAddr,
                              RomDmaPushFn dmaPushFn, void *ctx);
void RomCustomPushPickedSlotIconDma(const u8 *ewram, u32 slAddr, u32 customAddr,
                                    u16 packedChip, u32 slotIdx,
                                    const u8 *rom, u32 romSize,
                                    u32 chipTableAddr, u32 blankIconAddr,
                                    const struct RomChipRecord44 *chipTable, u32 chipCount,
                                    u8 isBlueMoon, RomDmaPushFn dmaPushFn, void *ctx);
u32  RomCustomTryActivateUnitePhase(u8 *ewram, u32 customAddr);
void RomCustomPushPreviewFrameDma(const u8 *ewram, u32 customAddr,
                                  u32 blankTileAddr, u32 frameGfxEmptyAddr, u32 frameGfxPickedAddr,
                                  u32 framePalAddr, u32 padTileAddr,
                                  RomDmaPushFn dmaPushFn, void *ctx);
void RomBattleStateSetFlags11(u8 *ewram, u32 slAddr, u8 mask);
void RomCustomExitRestoreState(u8 *ewram, u32 slAddr, u32 customAddr);

u32  RomGbaPanelReserve(u8 *ewram, u32 col, u32 row, u32 actorAddr);
u32  RomGbaPanelUnreserve(u8 *ewram, u32 col, u32 row, u32 actorAddr);
void RomGbaActorSnapPosToPanel(u8 *ewram, u32 actorAddr);
void RomGbaActorUpdateFacingFromMove(u8 *ewram, u32 actorAddr);
void RomEnemyMettaurMoveCase0(u8 *ewram, u32 actorAddr, u32 canMove,
                              RomEnemySpawnFxFn spawnFxFn, void *ctx);
void RomEnemyMettaurMoveCase1(u8 *ewram, u32 actorAddr);
void RomEnemyMettaurMoveCase2(u8 *ewram, u32 actorAddr);
void RomEnemyMettaurMoveCase3(u8 *ewram, u32 actorAddr);
void RomEnemyMettaurMoveStep(u8 *ewram, u32 actorAddr, u32 canMove,
                             RomEnemySpawnFxFn spawnFxFn, void *ctx);

void RomGbaDialogueSetFlags(u8 *ewram, u32 mask);
void RomGbaDialogueClearFlags(u8 *ewram, u32 mask);
void RomGbaDialogueClose(u8 *ewram, u32 slAddr);
u32  RomGbaCsOp37_CloseDialogue(u8 *ewram, u32 slAddr, u32 *ioPc);
u32  RomGbaCsOp38_DialogueFlag(u8 *ewram, const u8 *code, u32 *ioPc);
u32  RomCsOp48_CallNative(const u8 *code, u32 *ioPc, void (*callFn)(u32 fnAddr, void *ctx), void *ctx);
u32  RomCsOp51_StoryBattle(const u8 *code, u32 *ioPc,
                           void (*storyBattleFn)(u32 battleId, u32 arg2, void *ctx), void *ctx);
u32  RomCsOp52_StartTournament(const u8 *code, u32 *ioPc, void (*fn)(u32 tourId, void *ctx), void *ctx);
u32  RomCsOp53_AdvanceRound(const u8 *code, u32 *ioPc, void (*fn)(u32 arg, void *ctx), void *ctx);
u32  RomCsOp54_OpenBracket(const u8 *code, u32 *ioPc,
                           void (*fn)(u32 a0, u32 a1, u32 a2, void *ctx), void *ctx);
void RomGbaGsSetState2(u8 *ewram, u32 slAddr);
void RomGbaCutsceneSetFlag1165AndState2(u8 *ewram, u32 slAddr, u32 flagsBaseAddr);
void RomGbaCutsceneClearFlag1165(u8 *ewram, u32 flagsBaseAddr);
u32  RomGbaCsOp58_GsSetState2(u8 *ewram, u32 slAddr, u32 *ioPc);
u32  RomGbaCsOp59_SetFlag1165(u8 *ewram, u32 slAddr, u32 flagsBaseAddr, u32 *ioPc);
u32  RomGbaCsOp5A_ClearFlag1165(u8 *ewram, u32 flagsBaseAddr, u32 *ioPc);
u32  RomCsOp5B_ResetHBlankVBlank(u32 *ioPc, void (*resetFn)(void *ctx), void *ctx);
u32  RomCsOp64_SetTradedNavi(const u8 *code, u32 *ioPc,
                             void (*setTradedFn)(u32 side, u32 slot, u32 naviId, u32 ver, void *ctx), void *ctx);

void RomGbaNpcPushInteractCol(u8 *ewram, u32 npcAddr, RomNpcCylinderPushFn pushFn, void *ctx);
u32  RomGbaNpcOp4A_CameraShake(u8 *ewram, u32 slAddr, const u8 *code, u32 *ioPc);

/* --- cprep11: Parts A, B, C, D prototypes --- */
void RomGbaIwramBgCopyTilemap1(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr,
                               s32 x, s32 y, u32 layer, u32 srcAddr, s32 width, s32 height);
void RomGbaIwramBgFillRect(u8 *ewram, u32 slAddr,
                           s32 x, s32 y, u32 layer, u16 fillTile, s32 width, s32 height);
void RomCustomClearAddButtonTilemap(u8 *ewram, u32 slAddr);
void RomCustomUpdateAddButtonBlink(u8 *ewram, const u8 *rom, u32 romSize,
                                   u32 slAddr, u32 flagsBaseAddr, u32 customAddr);
void RomCustomRefreshHandTilemap(u8 *ewram, u32 slAddr, u32 customAddr);
void RomCustomDrawPickedSlotFrame(u8 *ewram, u32 slAddr, u32 slotIdx, u32 isHighlighted, u32 skipCopy);
void RomCustomRefreshAllSelectionUi(u8 *ewram, u32 slAddr, u32 customAddr,
                                    void (*recomputeFn)(void *ctx),
                                    void (*uniteCheckFn)(void *ctx),
                                    void (*buttonStateFn)(void *ctx),
                                    void *ctx);
void RomCustomWaitFadeStep(u8 *ewram, u32 customAddr, u32 fadeBusy);
u32  RomCustomClampNaviStatOverride(const u8 *ewram, u32 side, u32 statIdx, u32 defaultVal);
void RomCustomCountFolderChipClasses(u8 *ewram, const struct RomChipRecord44 *chipTable, u32 chipCount);
u32  RomCustomCheckPaFromList(u8 *ewram, u32 listAddr, u32 (*paCheckFn)(void *ctx), void *ctx,
                              u16 *outPaChipId, u8 *outStart, u8 *outLen);

void RomGbaSpriteObjSetAnimIndexAlt(u8 *ewram, u32 objAddr, u8 animIdx);
u32  RomGbaTournamentGetRound(const u8 *ewram, u32 tourId);
u32  RomGbaNpcOp2B_SetFlashColor(u8 *ewram, u32 npcAddr, const u8 *code, u32 *ioPc);
u32  RomGbaNpcOp2D_SetMosaic(u8 *ewram, u32 npcAddr, const u8 *code, u32 *ioPc);
u32  RomGbaNpcOp2F_SetAffine(const u8 *code, u32 *ioPc,
                             void (*setAffineFn)(u32 a0, u32 a1, u32 a2, void *ctx), void *ctx);
u32  RomGbaNpcOp30_FreeAffine(u32 *ioPc, void (*freeAffineFn)(void *ctx), void *ctx);
u32  RomGbaNpcOp31_SetAlphaBlend(u8 *ewram, u32 npcAddr, const u8 *code, u32 *ioPc);
u32  RomGbaNpcOp46_SetMode2Bits(u8 *ewram, u32 npcAddr, const u8 *code, u32 *ioPc);
u32  RomGbaNpcOp48_SetFlag3Bit5(u8 *ewram, u32 npcAddr, u32 *ioPc);
u32  RomGbaNpcOp49_ResumeAnim(u8 *ewram, u32 npcAddr, u32 *ioPc);
void RomGbaNpcRestoreAfterTalk(u8 *ewram, u32 npcAddr, void (*spriteCall632CFn)(void *ctx), void *ctx);

u32  RomCsOp3B_NpcActionTable15(const u8 *code, u32 *ioPc,
                                void (*dispatchFn)(u32 tableByteOff, void *ctx), void *ctx);
u32  RomCsOp3C_NpcParamTable4(const struct RomCutsceneVmRam *vm, const u8 *code, u32 *ioPc,
                              void (*dispatchFn)(u32 tableByteOff, u32 arg, void *ctx), void *ctx);
u32  RomCsOp43_SpawnObjKind5(const u8 *code, u32 *ioPc,
                             void (*spawnFn)(u32 kind, u32 x, u32 y, u32 z, u32 param, void *ctx), void *ctx);
u32  RomCsOp44_SpawnObjKind5Rel(const u8 *code, u32 *ioPc,
                                void (*spawnFn)(u32 x, u32 y, u32 z, u32 kind, u32 param, void *ctx), void *ctx);
u32  RomCsOp45_SpawnObjKind5AtSlot(const u8 *code, u32 *ioPc,
                                   void (*spawnFn)(u32 slot, u32 x, u32 y, u32 z, u32 kind, u32 param, void *ctx), void *ctx);
u32  RomCsOp46_DeleteObjKind5(const u8 *code, u32 *ioPc, void (*delFn)(u32 slot, void *ctx), void *ctx);
u32  RomCsOp47_DeleteObjKind5All(u32 *ioPc, void (*delAllFn)(void *ctx), void *ctx);
u32  RomCsOp49_SceneOrMapReload(const u8 *code, u32 *ioPc,
                                void (*reloadFn)(u32 mode, u32 arg, void *ctx), void *ctx);
u32  RomCsOp4A_Warp(const u8 *code, u32 *ioPc,
                    void (*warpFn)(u32 mode, u32 target, void *ctx), void *ctx);
u32  RomCsOp57_Call080430AC(const u8 *code, u32 *ioPc, void (*fn)(u32 arg, void *ctx), void *ctx);

/* --- cprep12: Parts A, B, C, D prototypes --- */
typedef void (*RomEnemySpriteKeyExFn)(u32 enemyId, u8 *outListOff, u8 *outSpriteIdx, void *ctx);

u32  RomGbaSpriteCacheLoadListEx(u8 *ewram,
                                 u32 spriteListsTableAddr,
                                 u32 listAddr,
                                 RomGbaBusRead8Fn busRead8,
                                 RomGbaBusRead32Fn busRead32,
                                 RomLz77DecompFn lz77WramFn,
                                 void *ctx);
u32  RomGbaSpriteCachePreloadEx(u8 *ewram,
                                u32 spriteListsTableAddr,
                                u32 formationAddr,
                                RomGbaBusRead8Fn busRead8,
                                RomGbaBusRead32Fn busRead32,
                                RomEnemySpriteKeyExFn enemyKeyFn,
                                RomLz77DecompFn lz77WramFn,
                                void *ctx);
u32  RomGbaSpriteCacheLoadEnemyTempEx(u8 *ewram,
                                      u32 spriteListsTableAddr,
                                      u32 enemyId,
                                      RomGbaBusRead32Fn busRead32,
                                      RomEnemySpriteKeyExFn enemyKeyFn,
                                      RomLz77DecompFn lz77WramFn,
                                      void *ctx);
u32  RomDmaQueuePushListEx(struct RomDmaQueue *q,
                           const struct RomDmaListItem *list, u32 mode,
                           u32 *outTotalVisited, u32 *outLastR3);

void RomGbaCsNpcFlag1174Set(u8 *ewram, u32 flagsBaseAddr);
void RomGbaCsNpcFlag1174Clear(u8 *ewram, u32 flagsBaseAddr);
void RomGbaCsNpcEnterCutsceneMode(u8 *ewram, u32 flagsBaseAddr);
void RomGbaCsNpcExitCutsceneMode(u8 *ewram, u32 flagsBaseAddr);
void RomGbaCsNpcEnableMoveSteps(u8 *ewram, u32 moveStepsTableAddr);
void RomGbaCsNpcDisableMoveSteps(u8 *ewram);
void RomGbaCsPlayerSetFieldU8(u8 *ewram, u32 slAddr, u32 off, u8 val);
u8   RomGbaCsPlayerGetFacing(const u8 *ewram, u32 slAddr);
void RomGbaCsPlayerSpriteAction(u8 *ewram, u32 slAddr, u32 actionKind, u8 arg);
u32  RomGbaCsOp3B_NpcActionTable15Full(u8 *ewram, u32 slAddr, u32 flagsBaseAddr,
                                       u32 moveStepsTableAddr, const u8 *code, u32 *ioPc,
                                       void (*overrideDispatchFn)(u32 tableByteOff, void *ctx), void *ctx);
u32  RomGbaCsOp3C_NpcParamTable4Full(u8 *ewram, u32 slAddr, const struct RomCutsceneVmRam *vm,
                                     const u8 *code, u32 *ioPc,
                                     void (*overrideDispatchFn)(u32 tableByteOff, u32 arg, void *ctx), void *ctx);
void RomGbaCsNpcSetFacingFlag(u8 *ewram, u32 flagsBaseAddr, u8 dir);
void RomGbaCsNpcSetTargetPos(u8 *ewram, u32 x, u32 y, u32 z);
void RomGbaCsNpcSetPlayerAndTargetPos(u8 *ewram, u32 slAddr, u32 x, u32 y, u32 z);
void RomGbaCsNpcAddTargetPos(u8 *ewram, u32 dx, u32 dy, u32 dz);
void RomGbaCsNpcAddPlayerAndTargetPos(u8 *ewram, u32 slAddr, u32 dx, u32 dy, u32 dz);
u32  RomGbaCsOp3D_MoveOrSetPos(struct RomCutsceneVmRam *vm, u8 *ewram, u32 slAddr,
                               const u8 *code, u32 *ioPc);
u32  RomGbaCsOp3E_MoveAlongFacing(struct RomCutsceneVmRam *vm, u8 *ewram, u32 slAddr,
                                  const u8 *code, u32 *ioPc);
u32  RomGbaCsOp3F_SetMoveStepsSpeed(const struct RomCutsceneVmRam *vm, u8 *ewram,
                                    const u8 *code, u32 *ioPc);
u32  RomGbaCsOp40_SetMoveStepsPtr(u8 *ewram, const u8 *code, u32 *ioPc);
u32  RomGbaCsOp41_PlayerScaleAffine(struct RomCutsceneVmRam *vm, u8 *ewram,
                                    const u8 *code, u32 *ioPc);
u32  RomGbaCsOp42_PlayerFlashTimer(u8 *ewram, const u8 *code, u32 *ioPc);
u32  RomGbaCsOp_SetPlayerFacing(const struct RomCutsceneVmRam *vm, u8 *ewram, u32 slAddr,
                                u32 flagsBaseAddr, const u8 *code, u32 *ioPc);
u32  RomGbaCsOp_CopyNpcPosToPlayer(u8 *ewram, u32 slAddr, u32 flagsBaseAddr,
                                   const u8 *code, u32 *ioPc);
u32  RomCsOp_ObjKind5Dispatch(const u8 *code, u32 *ioPc,
                              void (*spawnFn)(u32 kind, u32 x, u32 y, u32 z, u32 param, void *ctx),
                              void (*spawnRelFn)(u32 x, u32 y, u32 z, u32 kind, u32 param, void *ctx),
                              void (*spawnSlotFn)(u32 slot, u32 x, u32 y, u32 z, u32 kind, u32 param, void *ctx),
                              void (*delFn)(u32 slot, void *ctx),
                              void (*delAllFn)(void *ctx), void *ctx);
void RomGbaLoadPresetFolder(u8 *ewram, const u8 *rom, u32 romSize,
                            u32 slAddr, u32 presetFoldersAddr, u8 presetArg,
                            const struct RomChipRecord44 *chipTable, u32 chipCount);
u32  RomGbaCsOp57_LoadPresetFolder(u8 *ewram, const u8 *rom, u32 romSize,
                                   u32 slAddr, u32 presetFoldersAddr,
                                   const struct RomChipRecord44 *chipTable, u32 chipCount,
                                   const u8 *code, u32 *ioPc);

struct RomCustomPreviewAssets {
    u32 chipTableAddr;
    u32 blankIconAddr;
    u32 codeTableAddr;
    u32 darkTileAddr;
    u32 emptyHandTileAddr;
    u32 darkSoulIconBaseAddr;
    u32 nameBank0Addr;
    u32 nameBank1Addr;
    u32 fontAddr;
    u32 elemTableAddr;
    u32 digitTableAddr;
    u32 blankDigitAddr;
    u32 blankTileAddr;
    u32 addGfxEmptyAddr;
    u32 addGfxFullAddr;
    u32 addPalAddr;
    u32 frameGfxEmptyAddr;
    u32 frameGfxPickedAddr;
    u32 framePalAddr;
    u32 padTileAddr;
    u32 okGfxAddr;
    u32 okPalAddr;
};

struct RomCustomInputCallbacks {
    void (*playSfxFn)(u32 sfxId, void *ctx);
    void (*openDialogueFn)(u32 textArc, u32 idx, void *ctx);
    void (*addShuffleFn)(void *ctx);
    void (*drawPreviewFn)(void *ctx);
    void (*recomputeFn)(void *ctx);
    void (*uniteCheckFn)(void *ctx);
    void (*buttonStateFn)(void *ctx);
    RomDmaPushFn dmaPushFn;
    void *ctx;
};

void RomCustomApplyNaviCustomBuffs(u8 *ewram, u32 slAddr, u32 side, u32 r5ActorAddr);
void RomCustomMergeSinglePlusChip(u8 *ewram, u32 slotAddr,
                                  const struct RomChipRecord44 *chipTable, u32 chipCount);
void RomCustomMergeAllPlusChips(u8 *ewram, const struct RomChipRecord44 *chipTable, u32 chipCount);
u32  RomCustomSoulElementBonus(const u8 *ewram, u32 customAddr, u32 slotAddr,
                               const struct RomChipRecord44 *chipTable, u32 chipCount);
void RomCustomUploadHandSlotIconsDma(const u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr,
                                     u32 chipTableAddr, u32 blankIconAddr,
                                     u32 codeTableAddr, u32 darkTileAddr,
                                     u32 emptyHandTileAddr, u32 darkSoulIconBaseAddr,
                                     const struct RomChipRecord44 *chipTable, u32 chipCount,
                                     u8 isBlueMoon, RomDmaPushFn dmaPushFn, void *ctx);
void RomCustomMarkDarkChipBit(u8 *ewram, u32 darkSlotIdx);
void RomCustomConsumeRegFlagToSlot(u8 *ewram, u32 slAddr, u32 slotAddr);
u32  RomCustomCommitPickedChips(u8 *ewram, u32 slAddr, u32 customAddr,
                                const struct RomChipRecord44 *chipTable, u32 chipCount,
                                u8 isBlueMoon,
                                u32 (*chipPowerFn)(u16 chipId, u32 side, void *ctx),
                                u32 (*paCheckFn)(void *ctx),
                                void *ctx, u8 *outNextState);
s32  RomGbaIwramHudRenderText(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr,
                              u32 textAddr, u32 dstEwramAddr, u32 vramDstAddr,
                              u8 width, u8 height, u32 fontAddr, u8 colorIdx,
                              RomDmaPushFn dmaPushFn, void *ctx);
void RomCustomDrawChipPreviewDma(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr,
                                 u32 customAddr, u16 packedChip,
                                 const struct RomCustomPreviewAssets *a,
                                 const struct RomChipRecord44 *chipTable, u32 chipCount,
                                 u8 isBlueMoon,
                                 u32 (*chipPowerFn)(u16 chipId, u32 side, void *ctx),
                                 RomDmaPushFn dmaPushFn, void *ctx);
void RomCustomDrawSelectedPreview(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr,
                                  u32 customAddr, const struct RomCustomPreviewAssets *a,
                                  const struct RomChipRecord44 *chipTable, u32 chipCount,
                                  u8 isBlueMoon,
                                  u32 (*chipPowerFn)(u16 chipId, u32 side, void *ctx),
                                  RomDmaPushFn dmaPushFn, void *ctx);
u32  RomCustomPickCurrentChip(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr, u32 customAddr,
                              u32 chipTableAddr, u32 blankIconAddr,
                              const struct RomChipRecord44 *chipTable, u32 chipCount, u8 isBlueMoon,
                              void (*recomputeFn)(void *ctx),
                              void (*uniteCheckFn)(void *ctx),
                              void (*buttonStateFn)(void *ctx),
                              RomDmaPushFn dmaPushFn, void *ctx);
u32  RomCustomUnpickLastChip(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr, u32 customAddr,
                             u32 chipTableAddr, u32 blankIconAddr,
                             const struct RomChipRecord44 *chipTable, u32 chipCount, u8 isBlueMoon,
                             void (*recomputeFn)(void *ctx),
                             void (*uniteCheckFn)(void *ctx),
                             void (*buttonStateFn)(void *ctx),
                             RomDmaPushFn dmaPushFn, void *ctx);
void RomCustomOpenSubmenuState(u8 *ewram, u32 customAddr);
void RomCustomHandleInput(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr, u32 customAddr,
                          u16 keysNew, u16 keysRepeat,
                          u32 chipTableAddr, u32 blankIconAddr,
                          u32 descBank0Addr, u32 descBank1Addr, u32 fleeDialogueAddr,
                          const struct RomChipRecord44 *chipTable, u32 chipCount, u8 isBlueMoon,
                          const struct RomCustomInputCallbacks *cb);
void RomBattleHudSetFlags(u8 *ewram, u32 mask);
void RomBattleHudClearFlags(u8 *ewram, u32 mask);

/* --- cprep13: Part B prototypes (N11 fixes) --- */
u32  RomGbaSideRecordSubHp28Ex(u8 *ewram, u32 side, u32 amount, u32 *outRecAddr);
u32  RomGbaElemWeaknessShiftEx(const u8 *rom, u32 romSize,
                               u32 defenderElem, u32 attackerElem,
                               RomGbaBusRead8Fn busRead8, void *ctx);

/* --- cprep14: N8 B8 u32 Ex prototypes --- */
void *RomBattleFindPlayerEx(u32 side,
                            u8 battleSide,
                            void *playerActor,
                            void *const opponents[3]);
u32   RomSoulChipSpecialBonusEx(u8 chipSubKind07, u32 soulId);
u32   RomSoulProtoSwordBonusEx(u8 chipSubKind07, u8 chipFlags09, u32 soulId);

/* --- cprep15: Part B NaviCust apply step prototypes (core_navicust_rom.c) --- */
typedef void (*RomNaviCustDispatchAddrFn)(u32 handlerGbaAddr, u8 *ewram, u32 slAddr,
                                          u32 flagsBaseAddr, void *ctx);

u32  RomGbaNaviCustCmdLineListAddr(void);
u32  RomGbaNaviCustPass2ListAddr(void);
u32  RomGbaNaviCustPass3ListAddr(void);
void RomGbaNaviCustApplyGroupHandler(u32 group, u8 *ewram, u32 slAddr, u32 flagsBaseAddr);
u32  RomGbaNaviCustApplyHandlerByAddr(u32 handlerGbaAddr, u8 *ewram, u32 slAddr,
                                      u32 flagsBaseAddr, u8 isBlueMoon);
void RomGbaNaviCustApplyHpBonus(u8 *ewram, u32 slAddr);
void RomGbaNaviCustValidateRegChipMb(u8 *ewram, u32 slAddr,
                                     const struct RomChipRecord44 *chipTable, u32 chipCount);
void RomGbaNaviCustApplyAll(u8 *ewram, const u8 *rom, u32 romSize,
                            u32 slAddr, u32 flagsBaseAddr,
                            u32 handlerTableAddr, u32 progTableAddr,
                            const struct RomChipRecord44 *chipTable, u32 chipCount,
                            u8 isBlueMoon,
                            RomNaviCustDispatchAddrFn dispatchFn, void *ctx);

/* --- cprep16: Part C prototypes (NPC op 0x03/0x21 callees in core_oam_rom.c) --- */
void RomGbaSpriteObjSetFlag3Bit2(u8 *ewram, u32 objAddr);
void RomGbaIwramSpriteInitFrame(u8 *ewram, u32 spAddr,
                                RomGbaBusRead8Fn busRead8,
                                RomGbaBusRead32Fn busRead32,
                                void *ctx);
void RomGbaIwramSpriteInitFrameObj(u8 *ewram, u32 objAddr,
                                   RomGbaBusRead8Fn busRead8,
                                   RomGbaBusRead32Fn busRead32,
                                   void *ctx);
void RomGbaSpriteObjInitFromData(u8 *ewram, u32 spAddr, u32 dataPtr);
void RomGbaSpriteLoad(u8 *ewram, u32 objAddr, u8 flags0,
                      u32 listOff, u32 spriteIdx,
                      u32 spriteListsTableAddr, u32 fallbackCompressedPtr,
                      RomGbaBusRead32Fn busRead32, void *ctx);
void RomGbaOamAffinePoolFree(u8 *ewram, u32 slot);
void RomGbaSpriteObjFreeAffine(u8 *ewram, u32 objAddr);
void RomGbaObjectKind2Delete(u8 *ewram, u32 objAddr);

/* --- cprep17: Part D prototypes (ModCard var 0x12 writers in core_navicust_rom.c) --- */
void RomGbaNaviCustAddBug(u8 *ewram, u32 slAddr, u32 bugId, u32 delta);
void RomGbaModCardCustomPlus2(u8 *ewram, u32 slAddr);
void RomGbaModCardCustomPlus3(u8 *ewram, u32 slAddr);
void RomGbaModCardCustomMinus1(u8 *ewram, u32 slAddr);
void RomGbaModCardCustomMinus2(u8 *ewram, u32 slAddr);

/* --- cprep18: Part A prototypes (Custom Screen slot-8/9 owners in core_custom_screen_rom.c) --- */
typedef u32 (*RomCustomRngFn)(void *ctx);
u8   RomCustomInitHandSize(u8 *ewram, u32 slAddr, u32 customAddr);
u32  RomCustomInitSearchSoulShuffle(u8 *ewram, u32 customAddr);
void RomCustomSpawnDarkChips(u8 *ewram, const u8 *rom, u32 romSize,
                             u32 slAddr, u32 customAddr,
                             u32 tableIdx, u32 modeR4,
                             RomCustomRngFn rngNextFn, void *ctx);
u32  RomCustomCheckDarkChips(u8 *ewram, const u8 *rom, u32 romSize,
                             u32 slAddr, u32 flagsBaseAddr, u32 customAddr,
                             RomCustomRngFn rngNextFn, void *ctx);
void RomCustomSpawnJunkSoulChips(u8 *ewram, u32 slAddr, u32 customAddr,
                                 const struct RomChipRecord44 *chipTable, u32 chipCount,
                                 RomShuffleU16Fn shuffleFn,
                                 RomCustomRngFn rngNextFn, void *ctx);

/* --- cprep21: Emotion/Mood callers, Full Synchro trigger & aura (core_karma_rom.c) --- */
void RomGbaNaviCustClearMoodVar0(u8 *ewram, u32 slAddr);
u32  RomGbaBattleIsNotActive(const u8 *ewram, u32 slAddr);
u16  RomGbaBattleGetState32(const u8 *ewram, u32 slAddr);
u32  RomGbaBattleCountEnemiesInIdRange(const u8 *ewram, u32 slAddr, s32 minId, s32 maxId);
void RomGbaBattleSetSideFlag(u8 *ewram, u32 side, u32 flagIdx, u8 val);
void RomGbaClearAngerActionBuf(u8 *ewram);
void RomGbaBattleCalmAnger(u8 *ewram, u32 flagsBaseAddr, u32 actorAddr);
void RomGbaBattleStepAngerMode(u8 *ewram, u32 flagsBaseAddr, u32 actorAddr);
u32  RomGbaBattleCheckDarkSoulAutoFlag(u8 *ewram, u32 slAddr, u32 actorAddr);
void RomGbaBattleApplyHitMoodDelta(u8 *ewram, u32 slAddr, u32 flagsBaseAddr, u32 actorAddr);
u32  RomGbaBattleCheckDarkHoleCleanse(u8 *ewram, u32 actorAddr, u32 targetObjAddr, u8 timeStop);
void RomGbaBattleInitActorMoodAndFlags(u8 *ewram, u32 actorAddr,
                                       u8 battleMode, u16 battleModeFlags,
                                       void (*altInitFn)(void *ctx),
                                       void (*barrierSpawnFn)(u8 barrierKind, u32 actorAddr, void *ctx),
                                       void *ctx);
u32  RomGbaSynchroAuraSpawn(u8 *ewram, u32 actorAddr, u32 slotPtrAddr,
                            u32 (*spawnObj1Fn)(u8 kindId, void *ctx), void *ctx);
u32  RomGbaSynchroAuraStep(u8 *ewram, u32 slAddr, u32 auraAddr,
                           u32 oppFlagOk, u8 pausedBlinkHide,
                           void (*deleteObjFn)(u32 objAddr, void *ctx), void *ctx);

/* --- cprep22: Hit & damage application leaves and BattleActorSubHP callers (core_status_effects_rom.c) --- */
typedef void (*RomGbaBattleDispatchFn)(u32 targetAddr, u32 actorAddr, void *ctx);
typedef u32  (*RomGbaBattleSpawnObj4Fn)(u8 kindId, u32 r1, u32 r2, u32 r3, u32 r4, void *ctx);
typedef void (*RomGbaBattleActorCbFn)(u32 actorAddr, void *ctx);
typedef void (*RomGbaBattleStateDispatchFn)(u32 stateTableAddr, u8 state, u32 actorAddr, void *ctx);

u8   RomGbaBattleGetSideFlagByte(const u8 *ewram, u32 slAddr, u32 side);
u32  RomGbaBattleSideBugDrainStep(u8 *ewram, u32 slAddr, u32 side);
u32  RomGbaBattleActorKnockbackDispatch(const u8 *ewram, u32 actorAddr,
                                        RomGbaBattleDispatchFn dispatchFn, void *ctx);
u32  RomGbaBattleActorFreezeCrushDispatch(const u8 *ewram, u32 actorAddr,
                                          RomGbaBattleDispatchFn dispatchFn, void *ctx);
u32  RomGbaBattleActorBubbleTrapDispatch(const u8 *ewram, u32 actorAddr,
                                         RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaBattleActorUpdateDrawVis(u8 *ewram, u32 slAddr, u32 actorAddr);
void RomGbaBattleActorTimeStopJitterStep(u8 *ewram, u32 slAddr, u32 actorAddr);
u32  RomGbaBattleSpawnPanelCrackFx(u32 xQ16, u32 yQ16, u32 zQ16, u32 variantR4,
                                   RomGbaBattleSpawnObj4Fn spawnObj4Fn, void *ctx);
u32  RomGbaBattlePanelChangerSpawn(u8 *ewram, u32 actorAddr,
                                   u8 col, u8 row, u32 clearPtrR3, u32 kindR4,
                                   RomGbaBattleSpawnObj4Fn spawnObj4Fn, void *ctx);
void RomGbaBattlePanelDamageApplyStep(u8 *ewram, u32 objAddr,
                                      RomGbaBattleSpawnObj4Fn spawnObj4Fn, void *ctx);
u32  RomGbaBattleEnemyHitAndRunNormal(u8 *ewram, u32 slAddr, u32 actorAddr, u32 stateTableAddr,
                                      RomStatusPlaySfxFn sfxFn,
                                      RomGbaBattleActorCbFn freezeCrushFn,
                                      RomGbaBattleActorCbFn bubbleTrapFn,
                                      RomGbaBattleStateDispatchFn runStateFn,
                                      void *ctx);
u32  RomGbaBattleEnemyHitAndRunStopAll(u8 *ewram, u32 slAddr, u32 actorAddr, u32 stateTableAddr,
                                       RomStatusPlaySfxFn sfxFn,
                                       RomGbaBattleActorCbFn freezeCrushFn,
                                       RomGbaBattleActorCbFn bubbleTrapFn,
                                       RomGbaBattleStateDispatchFn runStateFn,
                                       void *ctx);
u32  RomGbaBattleEnemyHitAndRunBoss(u8 *ewram, u32 slAddr, u32 actorAddr, u32 stateTableAddr,
                                    RomStatusPlaySfxFn sfxFn,
                                    RomGbaBattleActorCbFn freezeCrushFn,
                                    RomGbaBattleActorCbFn bubbleTrapFn,
                                    RomGbaBattleStateDispatchFn runStateFn,
                                    void *ctx);

/* --- cprep24: Battle runner callees & BN4_STATE_RUNNER / BN4_NAVI_RUNNER / BN4_ACTOR_RUN (core_status_effects_rom.c) --- */
typedef void (*RomGbaBattleBitMaskFn)(u32 bitMask, void *ctx);

struct RomGbaBattleRunnerCbs {
    u32                         flagsBaseAddr;       /* 0x080131E4 demo/lock flags base */
    RomStatusVfxSpawnFn         ailmentVfxFn;        /* 0x080133CE VFX spawn */
    RomStatusCounterBannerFn    counterBannerFn;     /* 0x08013410 HUD banner */
    RomStatusPlaySfxFn          sfxFn;               /* 0x08000560 PlaySoundEffect */
    RomStatusMoodFn             moodHitFn;           /* 0x080131E4 attacker mood add */
    RomStatusMoodFn             moodDmgFn;           /* 0x080131E4 defender mood sub */
    RomGbaBattleDispatchFn      knockbackDispatchFn; /* 0x08010278 / 0x08010F00 target */
    RomGbaBattleBitMaskFn       blindClearFn;        /* 0x08015E78 */
    RomGbaBattleBitMaskFn       blindSetFn;          /* 0x08015B9E */
    RomGbaBattleSpawnObj4Fn     spawnObj4Fn;         /* 0x08003344 BN4_SPAWN_4 (hide FX) */
    RomGbaBattleStateDispatchFn runStateFn;          /* stateTable[state] handler */
};

void RomGbaBattlePickCloserPanelXY(u8 refX, u8 refY,
                                   u8 candAX, u8 candAY,
                                   u8 candBX, u8 candBY,
                                   u8 *outX, u8 *outY);
void RomGbaBattleRecordHitPanelPos(u8 *ewram, u32 actorAddr);
u32  RomGbaBattleNaviKnockbackDispatch(const u8 *ewram, u32 actorAddr,
                                       RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaBattleActorPoisonFlashStep(u8 *ewram, u32 slAddr, u32 actorAddr);
void RomGbaBattleActorStunFlashStep(u8 *ewram, u32 slAddr, u32 actorAddr);
void RomGbaBattleActorCounterFlashStep(u8 *ewram, u32 slAddr, u32 actorAddr);
void RomGbaBattleActorTimeStopJitterOnly(u8 *ewram, u32 actorAddr);
void RomGbaBattleActorUpdateVisAndBlind(u8 *ewram, u32 slAddr, u32 actorAddr,
                                        RomGbaBattleBitMaskFn blindClearFn,
                                        RomGbaBattleBitMaskFn blindSetFn,
                                        void *ctx);
u32  RomGbaBattleSpawnHideFx(u8 *ewram, u32 actorAddr,
                             RomGbaBattleSpawnObj4Fn spawnObj4Fn, void *ctx);
void RomGbaBattleDeleteHideFx(u8 *ewram, u32 fxObjAddr);
void RomGbaBattleHideStep(u8 *ewram, u32 actorAddr,
                          RomGbaBattleSpawnObj4Fn spawnObj4Fn, void *ctx);
u32  RomGbaBattleStateRunner(u8 *ewram, u32 slAddr, u32 actorAddr, u32 stateTableAddr,
                             const struct RomGbaBattleRunnerCbs *cbs,
                             u8 *outTimedFxMask, void *ctx);
u32  RomGbaBattleNaviRunner(u8 *ewram, u32 slAddr, u32 actorAddr, u32 stateTableAddr,
                            const struct RomGbaBattleRunnerCbs *cbs,
                            u8 *outTimedFxMask, void *ctx);
u32  RomGbaBattleActorRun(u8 *ewram, u32 slAddr, u32 actorAddr, u32 stateTableAddr,
                          RomStatusPlaySfxFn sfxFn,
                          RomGbaBattleActorCbFn freezeCrushFn,
                          RomGbaBattleActorCbFn bubbleTrapFn,
                          RomGbaBattleStateDispatchFn runStateFn,
                          void *ctx);

/* --- cprep26: AI framework leaves & Generic Navi States 0-5 (core_status_effects_rom.c) --- */
typedef void (*RomGbaBattleExplosionsFn)(u32 actorAddr, u32 kindR4, void *ctx);
typedef u32  (*RomGbaBattleSpawnEffectFn)(u32 xQ16, u32 yQ16, u32 zQ16, u32 kindR4, void *ctx);
typedef void (*RomGbaBattleFadeStartFn)(u32 mode, u32 speed, void *ctx);
typedef u32  (*RomGbaBattleFadeBusyFn)(void *ctx);
typedef u32  (*RomGbaBattleGetBossFlagIdxFn)(u32 actorAddr, void *ctx);
typedef void (*RomGbaBattleSetEventFlagFn)(u32 flagId, void *ctx);

void RomGbaBattleSideAliveCountDec(u8 *ewram, u32 slAddr, u32 actorAddr);
u8   RomGbaBattleActorGetSide(const u8 *ewram, u32 actorAddr);
void RomGbaBattleCollFreeRecord(u8 *ewram, u32 collAddr);
void RomGbaBattleSharedDamageClearActor(u8 *ewram, u32 actorAddr);
void RomGbaBattleActorCleanupAndDelete(u8 *ewram, u32 slAddr, u32 actorAddr,
                                       RomGbaBattleActorCbFn deleteObjFn, void *ctx);
u32  RomGbaBattleNaviState0Appear(const u8 *ewram, u32 slAddr, u32 actorAddr,
                                  RomGbaBattleDispatchFn dispatchFn, void *ctx);
u32  RomGbaBattleNaviState2DeletionDispatch(const u8 *ewram, u32 actorAddr,
                                            RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaBattleNaviDeletionInit(u8 *ewram, u32 slAddr, u32 actorAddr);
void RomGbaBattleNaviDeletionStep(u8 *ewram, u32 slAddr, u32 actorAddr,
                                  RomGbaBattleExplosionsFn explosionsFn,
                                  RomGbaBattleSpawnEffectFn spawnEffectFn,
                                  void *ctx);
u32  RomGbaBattleDuoDeletionDispatch(const u8 *ewram, u32 actorAddr,
                                     RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaBattleDuoDeletionFlashStep(u8 *ewram, u32 slAddr, u32 actorAddr,
                                      RomGbaBattleExplosionsFn explosionsFn,
                                      RomGbaBattleFadeStartFn fadeStartFn,
                                      void *ctx);
void RomGbaBattleDuoDeletionFadeWait(u8 *ewram, u32 actorAddr,
                                     RomGbaBattleFadeBusyFn fadeBusyFn,
                                     void *ctx);
void RomGbaBattleNaviState3Flinch(u8 *ewram, u32 actorAddr);
void RomGbaBattleNaviState4StunHold(u8 *ewram, u32 actorAddr);
void RomGbaBattleNaviDeleteWithFlag(u8 *ewram, u32 slAddr, u32 actorAddr,
                                    RomGbaBattleGetBossFlagIdxFn getBossIdxFn,
                                    RomGbaBattleSetEventFlagFn setEventFlagFn,
                                    RomGbaBattleActorCbFn deleteObjFn,
                                    void *ctx);
u32  RomGbaBattleNaviState1IdleWrapper(u32 actorAddr,
                                       RomGbaBattleDispatchFn dispatchFn, void *ctx);
u32  RomGbaBattleNaviState5FreezeDispatch(const u8 *ewram, u32 actorAddr,
                                          RomGbaBattleDispatchFn dispatchFn, void *ctx);

/* --- cprep27: Duo 1 — Frame, Decision, Wait & 5-Stage Move State Machine (core_status_effects_rom.c) --- */
typedef void (*RomGbaDuoPhaseInitFn)(u32 actorAddr, u32 phase, void *ctx);
typedef u32  (*RomGbaDuoPickMovePanelFn)(u8 curCol, u8 curRow, u8 *outCol, u8 *outRow, void *ctx);
typedef void (*RomGbaDuoCamShakeFn)(u32 kind, u32 frames, void *ctx);

u32  RomGbaDuoState1Idle(u8 *ewram, u32 actorAddr,
                         RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaDuoState4StunHold(u8 *ewram, u32 actorAddr);
u32  RomGbaDuoState6DecisionDispatch(const u8 *ewram, u32 actorAddr,
                                     RomGbaBattleDispatchFn dispatchFn, void *ctx);
u32  RomGbaDuoDecisionPhaseDispatch(const u8 *ewram, u32 actorAddr,
                                    RomGbaBattleDispatchFn dispatchFn, void *ctx);
u32  RomGbaDuoRoll6In16(u8 *ewram);
void RomGbaDuoDecisionChooseAction(u8 *ewram, u32 actorAddr,
                                   RomGbaDuoPhaseInitFn phaseInitFn,
                                   RomGbaBattleActorCbFn startMoveFn,
                                   void *ctx);
void RomGbaDuoDecisionFollowUp(u8 *ewram, u32 actorAddr);
void RomGbaDuoStartMove(u8 *ewram, u32 actorAddr,
                        RomGbaDuoPickMovePanelFn pickPanelFn,
                        RomGbaBattleActorCbFn moveStepFn,
                        void *ctx);
void RomGbaDuoState7WaitTimer(u8 *ewram, u32 actorAddr);
u32  RomGbaDuoState8MoveDispatch(const u8 *ewram, u32 actorAddr,
                                 RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaDuoMoveInit(u8 *ewram, u32 actorAddr, u8 canMove);
void RomGbaDuoMoveRise(u8 *ewram, u32 actorAddr,
                       RomGbaBattleActorCbFn syncPanelFromWorldFn,
                       RomGbaBattleActorCbFn releaseAuxObjFn,
                       void *ctx);
void RomGbaDuoMoveSlide(u8 *ewram, u32 actorAddr,
                        RomGbaBattleActorCbFn syncPanelFromWorldFn,
                        void *ctx);
void RomGbaDuoMoveDrop(u8 *ewram, u32 actorAddr,
                       RomGbaBattleActorCbFn syncPanelFromWorldFn,
                       RomGbaBattleActorCbFn spawnAuraFn,
                       RomGbaDuoCamShakeFn camShakeFn,
                       RomStatusPlaySfxFn sfxFn,
                       void *ctx);
void RomGbaDuoMoveLandWait(u8 *ewram, u32 actorAddr);

/* --- cprep34: Field Camera Follow, Map Bounds & BG Scroll Delta (core_camera_scroll_rom.c) --- */
typedef void (*RomFieldCamShakeFn)(u32 slAddr, void *ctx);

u32  RomFieldCamDiv256ByStep(s32 step);
void RomFieldCamClearAuxBuffers(u8 *ewram);
void RomFieldCamSavePrevScreenPos(u8 *ewram, u32 camAddr);
void RomFieldCamFollowNoop(void);
void RomFieldCamFollowTarget(u8 *ewram, u32 camAddr);
void RomFieldCamSetTargetPos(u8 *ewram, u32 slAddr, s32 x, s32 y, s32 z);
void RomFieldCamProjectIso(u8 *ewram, u32 camAddr);
void RomFieldCamProjectOrthoClamp(u8 *ewram, u32 camAddr);
void RomFieldCamProjectByMode(u8 *ewram, u32 camAddr);
void RomFieldCamAddDeltaBg01(u8 *ewram, u32 slAddr);
void RomFieldCamAddDeltaBg1(u8 *ewram, u32 slAddr);
void RomFieldCamAddDeltaBg0(u8 *ewram, u32 slAddr);
void RomFieldCamApplyScrollByMode(u8 *ewram, u32 slAddr);
void RomFieldCamUpdateTick(u8 *ewram, u32 slAddr, RomFieldCamShakeFn shakeFn, void *ctx);
void RomFieldCamInitBoundsAndPos(u8 *ewram, u32 slAddr,
                                 s32 initX, s32 initY, s32 initZ, u8 camMode,
                                 RomFieldCamShakeFn shakeFn, void *ctx);

/* --- cprep35: Map Tile Streaming & Metatile Layer Writers (core_camera_scroll_rom.c) --- */
typedef void (*RomMapTileWriteFn)(u8 *ewram, u32 slAddr, u16 bg1Tile, u16 bg2Tile,
                                  u32 col, u32 row, void *ctx);

void RomMapTileSetDefaultDims(u8 *ewram);
void RomMapTileReadPair(const u8 *ewram, s32 tx, s32 ty, u16 *outBg1, u16 *outBg2);
void RomMapTileWriteBg12(u8 *ewram, u32 slAddr, u16 bg1Tile, u16 bg2Tile, u32 col, u32 row);
void RomMapTileWriteBg2(u8 *ewram, u32 slAddr, u16 bg2Tile, u32 col, u32 row);
void RomMapTileWriteBg1(u8 *ewram, u32 slAddr, u16 tile, u32 col, u32 row);
void RomMapTileStreamFullRedraw(u8 *ewram, u32 slAddr, RomMapTileWriteFn writeFn, void *ctx);
void RomMapTileStreamLeft(u8 *ewram, u32 slAddr, s32 tileX, s32 tileY, s32 delta,
                          RomMapTileWriteFn writeFn, void *ctx);
void RomMapTileStreamRight(u8 *ewram, u32 slAddr, s32 tileX, s32 tileY, s32 delta,
                           RomMapTileWriteFn writeFn, void *ctx);
void RomMapTileStreamUp(u8 *ewram, u32 slAddr, s32 tileX, s32 tileY, s32 delta,
                        RomMapTileWriteFn writeFn, void *ctx);
void RomMapTileStreamDown(u8 *ewram, u32 slAddr, s32 tileX, s32 tileY, s32 delta,
                          RomMapTileWriteFn writeFn, void *ctx);
void RomMapTileStreamStep(u8 *ewram, u32 slAddr, RomMapTileWriteFn writeFn, void *ctx);

/* --- cprep28: Duo 2 — Attack Dispatchers, Panel Highlighters, Waiters & Recoil (core_status_effects_rom.c) --- */
typedef void (*RomGbaDuoHighlightPanelFn)(u8 col, u8 row, void *ctx);
typedef u32  (*RomGbaDuoBarrageNextFn)(u32 actorAddr, void *ctx);

void RomGbaDuoHighlight2x2(u8 col, u8 row, RomGbaDuoHighlightPanelFn hlFn, void *ctx);
void RomGbaDuoHighlightStored2x2(const u8 *ewram, u32 actorAddr, RomGbaDuoHighlightPanelFn hlFn, void *ctx);
void RomGbaDuoHighlight2x3(u8 col, RomGbaDuoHighlightPanelFn hlFn, void *ctx);
u32  RomGbaDuoStateAMeteorDispatch(const u8 *ewram, u32 actorAddr,
                                   RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaDuoMeteorWait(u8 *ewram, u32 actorAddr);
u32  RomGbaDuoStateEFistDispatch(const u8 *ewram, u32 actorAddr,
                                 RomGbaBattleDispatchFn dispatchFn, void *ctx);
u32  RomGbaDuoStateBHandDispatch(const u8 *ewram, u32 actorAddr,
                                 RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaDuoHandWait1(u8 *ewram, u32 actorAddr);
void RomGbaDuoHandWait2(u8 *ewram, u32 actorAddr);
u32  RomGbaDuoStateDSweepDispatch(const u8 *ewram, u32 actorAddr,
                                  RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaDuoSweepWait(u8 *ewram, u32 actorAddr);
u32  RomGbaDuoStateCLaserDispatch(const u8 *ewram, u32 actorAddr,
                                  RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaDuoLaserWait(u8 *ewram, u32 actorAddr);
u32  RomGbaDuoState9BarrageDispatch(const u8 *ewram, u32 actorAddr,
                                    RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaDuoBarrageStep(u8 *ewram, u32 actorAddr,
                          RomGbaDuoBarrageNextFn barrageNextFn, void *ctx);
void RomGbaDuoBarrageInit(u8 *ewram, u32 actorAddr,
                          RomGbaDuoBarrageNextFn barrageNextFn, void *ctx);
void RomGbaDuoRecoilInit(u8 *ewram, u32 actorAddr, u32 mode);
void RomGbaDuoRecoilBack(u8 *ewram, u32 actorAddr);
void RomGbaDuoRecoilReturn(u8 *ewram, u32 actorAddr);
void RomGbaDuoRecoilStep(u8 *ewram, u32 actorAddr);

/* --- cprep23: Part A4 *Ex prototype + Part B deferred callers & callees --- */
u8   RomGbaChipAttackResolveEx(u8 *ewram, const u8 *rom, u32 romSize,
                               u32 slAddr, u32 actorAddr, u32 atkOutAddr,
                               u8 useFlagR0,
                               const struct RomChipRecord44 *chipTable, u32 chipCount,
                               const struct RomChipAttackExtCallbacks *ext);

typedef u32  (*RomGbaBattleSpawnObjRetFn)(u32 actorAddr, void *ctx);
typedef void (*RomGbaBattleSetPanelTypeFn)(u8 col, u8 row, u8 type, void *ctx);
typedef u32  (*RomGbaBattleDimChipCheckFn)(u16 chipId, u32 actorAddr, void *ctx);
typedef u32  (*RomGbaBattleDimChipRunFn)(u16 chipId, u32 actorAddr, void *ctx);

struct RomGbaMegaManTimeStopCbs {
    RomGbaBattleDimChipCheckFn canFireDimChipFn;
    RomGbaBattleDimChipRunFn   runDimChipRoutineFn;
    RomGbaBattleSpawnEffectFn  spawnEffectFn;
    RomGbaBattleActorCbFn      afterDimChipB7ACFn;
};

struct RomGbaMegaManApplyHitCbs {
    struct RomGbaBattleRunnerCbs     runner;
    struct RomGbaMegaManTimeStopCbs  timeStop;
    RomGbaBattleSpawnObjRetFn        checkDarkSoulAutoFn; /* 0x0800EBC8 */
    RomGbaBattleActorCbFn            stepAngerModeFn;     /* 0x0800C560 */
    RomGbaBattleSpawnObjRetFn        spawnAttackAuraFn;   /* 0x080E228E */
};

struct RomGbaNaviPrestepCbs {
    RomGbaBattleActorCbFn      collScan129FCFn;
    RomGbaBattleActorCbFn      panelDamage1309EFn;
    RomGbaBattleActorCbFn      barrierStep12DF8Fn;
    RomGbaBattleActorCbFn      poisonGrass12FF2Fn;
    RomGbaBattleSetPanelTypeFn setPanelTypeFn;
    RomGbaBattleActorCbFn      sumDamageAC3AFn;
    RomGbaBattleActorCbFn      invisHitC110Fn;
    RomStatusPlaySfxFn         sfxFn;
    RomGbaBattleSpawnEffectFn  spawnGuardVfxFn;
};

void RomGbaBattleSpawnCounterChipFx(u32 side, RomGbaBattleSpawnEffectFn spawnEffectFn, void *ctx);
u32  RomGbaBattleCanCounterDimChip(const u8 *ewram, u32 actorAddr);
void RomGbaBattleRegisterDimChipObj(u8 *ewram, u32 actorAddr, u32 side, u8 flag2, u32 chipObjAddr);
void RomGbaBattleAddSideDamageTaken(u8 *ewram, u32 actorAddr, u32 dmg);
u32  RomGbaBattleCheckSoulUniteReq(u8 *ewram, u32 actorAddr);
void RomGbaBattleAngerRedFlashStep(u8 *ewram, u32 actorAddr);
void RomGbaBattleDarkSoulBlueFlashStep(u8 *ewram, u32 slAddr, u32 actorAddr);
void RomGbaBattleEnsureAttackAuraFx(u8 *ewram, u32 actorAddr,
                                    RomGbaBattleSpawnObjRetFn spawnAuraFxFn, void *ctx);
u32  RomGbaBattleCheckGuardHitFx(u8 *ewram, u32 actorAddr,
                                 RomStatusPlaySfxFn sfxFn,
                                 RomGbaBattleSpawnEffectFn spawnGuardVfxFn,
                                 void *ctx);
void RomGbaBattleAccumOppHits3A(u8 *ewram, u32 actorAddr);
u32  RomGbaBattleCheckHolyPanelBreak(u8 *ewram, u32 actorAddr,
                                     RomGbaBattleSetPanelTypeFn setPanelFn, void *ctx);
u32  RomGbaBattleCheckIcePanelSlide(u8 *ewram, u32 actorAddr);
void RomGbaBattleMegaManTimeStopStep(u8 *ewram, u32 slAddr, u32 actorAddr,
                                     const struct RomGbaMegaManTimeStopCbs *cbs, void *ctx);
u32  RomGbaBattleMegaManApplyHit(u8 *ewram, u32 slAddr, u32 actorAddr, u32 stateTableAddr,
                                 const struct RomGbaMegaManApplyHitCbs *cbs,
                                 u8 *outTimedFxMask, void *ctx);
void RomGbaBattleNaviPrestep(u8 *ewram, u32 slAddr, u32 actorAddr,
                             const struct RomGbaNaviPrestepCbs *cbs, void *ctx);

/* --- cprep30: Virus Appear Engine, Summoned Appear, Enemy Record & Battle Spawn (core_status_effects_rom.c) --- */
typedef void (*RomGbaBattleSpriteAlphaFn)(u32 actorAddr, u32 val, void *ctx);
typedef void (*RomGbaBattleHpBarRegFn)(u32 actorAddr, u32 arg0, u32 arg1, void *ctx);
typedef u32  (*RomGbaBattleIdRaiseFn)(u32 enemyId, void *ctx);
typedef u32  (*RomGbaBattleSpawnObj1Fn)(u8 objType, u32 xQ16, u32 yQ16, u32 zQ16, u32 paramR4, void *ctx);
typedef u32  (*RomGbaBattleFreePanelsFn)(u8 side, u8 *outPackedPanels, u32 maxCount, void *ctx);

u32  RomGbaBattleAppearAltDispatch(const u8 *ewram, u32 actorAddr,
                                   RomGbaBattleDispatchFn dispatchFn, void *ctx);
u32  RomGbaBattleAppearDispatch(const u8 *ewram, u32 actorAddr,
                                RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaBattleAppearPlainWait(u8 *ewram, u32 slAddr, u32 actorAddr,
                                 u32 introFlags19C0, u32 isQueueHead7F04,
                                 RomGbaBattleActorCbFn queuePush7F1CFn,
                                 RomStatusPlaySfxFn sfxFn,
                                 RomGbaBattleSpriteAlphaFn setAlpha2CE6Fn,
                                 void *ctx);
void RomGbaBattleAppearPlainFadeIn(u8 *ewram, u32 actorAddr,
                                   RomGbaBattleSpriteAlphaFn setMosaic2F48Fn,
                                   RomGbaBattleSpriteAlphaFn setAlpha2CE6Fn,
                                   RomGbaBattleActorCbFn finishBlendFn,
                                   void *ctx);
void RomGbaBattleAppearPlainDone(u8 *ewram, u32 slAddr, u32 actorAddr,
                                 u32 introFlags19C0,
                                 RomGbaBattleHpBarRegFn regHpBar15ABCFn, void *ctx);
u32  RomGbaBattleAppearWarpDispatch(const u8 *ewram, u32 actorAddr,
                                    RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaBattleAppearWarpInit(u8 *ewram, u32 actorAddr,
                                RomStatusPlaySfxFn sfxFn,
                                RomGbaBattleSpawnEffectFn spawnEffectFn,
                                void *ctx);
u32  RomGbaBattleSummonedAppearDispatch(const u8 *ewram, u32 actorAddr,
                                        RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaBattleSummonedAppearFlashOut(u8 *ewram, u32 actorAddr,
                                        RomGbaBattleSpawnEffectFn spawnEffectFn, void *ctx);
void RomGbaBattleSummonedAppearDone(u8 *ewram, u32 slAddr, u32 actorAddr,
                                    RomGbaBattleHpBarRegFn regHpBar15ABCFn, void *ctx);
void RomGbaBattleActorState1Idle(u8 *ewram, u32 actorAddr);
u32  RomGbaBattleEnemyRecordAddr(u32 enemyStatsTableAddr, u32 enemyId);
u32  RomGbaBattleSpawnEnemy(u8 *ewram, const u8 *rom, u32 romSize,
                            u32 battleStateAddr, u32 specAddr,
                            u32 enemyStatsTableAddr,
                            RomGbaBattleIdRaiseFn idRaiseB036Fn,
                            RomGbaBattleSpawnObj1Fn spawnObj1Fn,
                            void *ctx);
u32  RomGbaBattleSummonEnemy(u8 *ewram, const u8 *rom, u32 romSize,
                             u32 slAddr, u32 summonerAddr, u32 enemyId,
                             u32 enemyStatsTableAddr,
                             RomGbaBattleFreePanelsFn freePanelsFn,
                             RomGbaBattleSpawnObj1Fn spawnObj1Fn,
                             RomStatusPlaySfxFn sfxFn,
                             void *ctx);

/* --- core_camera_scroll_rom.c (cprep36: 16:9 Object, NPC & Menu-Sprite Culling) --- */
typedef s32  (*RomGbaGroundHeightFn)(u32 posAddr, void *ctx);
typedef u8   (*RomGbaReadMem8Fn)(u32 addr, void *ctx);
typedef void (*RomGbaMenuSpriteSlotCbFn)(u32 slotAddr, void *ctx);
typedef void (*RomGbaMenuSpriteTypeCbFn)(u8 typeId, u32 slotAddr, void *ctx);
typedef void (*RomGbaMenuSpriteDrawCbFn)(u32 spriteAddr, u8 flags0, void *ctx);
typedef void (*RomGbaDeleteKindsCbFn)(u32 kindMask, void *ctx);
typedef u32  (*RomGbaSpawnKind2CbFn)(u8 subType, void *ctx);

void RomIwramProjectWorldIso(u8 *ewram, u32 slAddr, u32 posAddr, u32 spriteAddr,
                             RomGbaGroundHeightFn groundHeightFn, void *ctx,
                             s32 *outScreenX, s32 *outScreenY, s32 *outShadowY);
void RomIwramProjectWorldOrtho(u8 *ewram, u32 slAddr, u32 posAddr, u32 spriteAddr,
                               u8 flipFlag,
                               s32 *outScreenX, s32 *outScreenY, s32 *outShadowY);
u32  RomIwramSpriteProjectAndCull(u8 *ewram, u32 slAddr, u32 posAddr, u32 objAddr,
                                  RomGbaGroundHeightFn groundHeightFn,
                                  RomGbaReadMem8Fn readMem8Fn, void *ctx);
u32  RomMenuSpriteCullSubOams(u8 *ewram, u32 spriteAddr,
                              RomGbaReadMem8Fn readMem8Fn, void *ctx);
void RomMenuSpriteInitAll(u8 *ewram);
u32  RomMenuSpriteSpawn(u8 *ewram, u8 typeId, u8 slotIdx, u32 paramWord);
void RomMenuSpriteSpawnList(u8 *ewram, u32 listAddr, RomGbaReadMem8Fn readMem8Fn, void *ctx);
void RomMenuSpriteUpdateAll(u8 *ewram, RomGbaMenuSpriteTypeCbFn typeCb, void *ctx);
void RomMenuSpriteRenderAll(u8 *ewram, RomGbaReadMem8Fn readMem8Fn,
                            RomGbaMenuSpriteDrawCbFn drawCb, void *ctx);
void RomMenuSpriteFree(u8 *ewram, u32 slotAddr, RomGbaMenuSpriteSlotCbFn freeAffineCb, void *ctx);
void RomMenuSpriteFreeByIndex(u8 *ewram, u8 slotIdx, RomGbaMenuSpriteSlotCbFn freeAffineCb, void *ctx);
void RomMenuSpriteFreeAll(u8 *ewram, RomGbaMenuSpriteSlotCbFn freeAffineCb, void *ctx);
void RomMenuSpriteResetAll(u8 *ewram, RomGbaMenuSpriteSlotCbFn freeAffineCb, void *ctx);
u8   RomMenuSpriteIsActive(const u8 *ewram, u8 slotIdx);
u32  RomScriptCmdPositionTextCenter(u8 *ewram, u32 textCtxAddr, u32 *ioScriptAddr,
                                    RomGbaReadMem8Fn readMem8Fn, void *ctx);
u32  RomNpcSpawnEntry(u8 *ewram, u8 npcIdx, u32 scriptPtr,
                      RomGbaSpawnKind2CbFn spawnKind2Cb, void *ctx);
void RomNpcSpawnList(u8 *ewram, u32 slAddr, u32 listAddr,
                     RomGbaReadMem8Fn readMem8Fn,
                     RomGbaDeleteKindsCbFn deleteKindsCb,
                     RomGbaSpawnKind2CbFn spawnKind2Cb, void *ctx);

/* --- core_status_effects_rom.c (cprep29: Duo 3 — Attack Spawners, Sub-States & 4 Forms) --- */
typedef void (*RomGbaDuoShuffleBytesFn)(u8 *buf, u32 count, u32 swaps, void *ctx);
typedef void (*RomGbaDuoPanelToWorldFn)(u8 col, u8 row, u32 *outX, u32 *outY, void *ctx);
typedef s32  (*RomGbaDuoFacingDirFn)(u32 actorAddr, void *ctx);
typedef u32  (*RomGbaDuoPanelFlagsFn)(u8 col, u8 row, void *ctx);
typedef void (*RomGbaDuoPanelCoordCbFn)(u8 col, u8 row, void *ctx);
typedef u8   (*RomGbaDuoPlayerRowFn)(u32 actorAddr, void *ctx);
typedef void (*RomGbaDuoPickTargetFn)(u32 actorAddr, u16 *outCol, u16 *outRow, void *ctx);
typedef u32  (*RomGbaDuoSpawnAttackFn)(u8 col, u8 row, u32 r2, u32 r3, u32 r4, u32 r6, u32 r7, void *ctx);
typedef u32  (*RomGbaDuoSpawnObj3Fn)(u8 objType, u32 r4, void *ctx);
typedef u8   (*RomGbaDuoAnimStatusFn)(u32 actorAddr, void *ctx);
typedef void (*RomGbaDuoToggleVisFn)(u32 visible, u32 actorAddr, void *ctx);

void RomGbaDuoHandRetract(u8 *ewram, u32 handObjAddr);
void RomGbaDuoHandReturnObj(u8 *ewram, u32 handObjAddr);
void RomGbaDuoHandSetAnim3(u8 *ewram, u32 handObjAddr);
void RomGbaDuoArmDismiss(u8 *ewram, u32 armAddr);
u32  RomGbaDuoArmSpawn(u8 *ewram, u32 parentAddr, u32 slotPtrAddr, u32 r4Param,
                       RomGbaDuoSpawnObj3Fn spawnObj3Fn, void *ctx);
void RomGbaDuoPatternShuffle(u8 *ewram, u32 actorAddr, u32 phase,
                             RomGbaDuoShuffleBytesFn shuffleFn, void *ctx);
u32  RomGbaDuoSweepSpawn(const u8 *ewram, u32 actorAddr, u32 sweepIdx,
                         RomGbaDuoSpawnAttackFn spawnSweepFn, void *ctx);
u32  RomGbaDuoSpawnFxOffset(const u8 *ewram, u32 actorAddr, u32 dx, u32 z, u32 fxType,
                            RomGbaDuoPanelToWorldFn panelToWorldFn,
                            RomGbaBattleSpawnEffectFn spawnFxFn, void *ctx);
void RomGbaDuoCrackFrontPanels(const u8 *ewram, u32 actorAddr,
                               RomGbaDuoFacingDirFn facingDirFn,
                               RomGbaDuoPanelFlagsFn panelFlagsFn,
                               RomGbaDuoPanelCoordCbFn crackPanelFn, void *ctx);
u32  RomGbaDuoBarrageParamInit(const u8 *ewram, u32 actorAddr, u8 *outCol, u8 *outRow);
u8   RomGbaDuoBarrageFireStep(u8 *ewram, u32 actorAddr,
                              RomGbaDuoPlayerRowFn playerRowFn,
                              RomGbaDuoShuffleBytesFn shuffleFn,
                              RomGbaDuoSpawnAttackFn spawnMissileFn,
                              RomGbaDuoSpawnAttackFn spawnWaveFn,
                              RomGbaBattleSpawnEffectFn spawnFxFn, void *ctx);
void RomGbaDuoMeteorInit(u8 *ewram, u32 actorAddr,
                         RomGbaDuoPanelToWorldFn panelToWorldFn,
                         RomGbaBattleSpawnEffectFn spawnFxFn,
                         RomStatusPlaySfxFn sfxFn,
                         RomGbaDuoToggleVisFn hideFn, void *ctx);
void RomGbaDuoMeteorSpawn(u8 *ewram, u32 actorAddr,
                          RomGbaDuoFacingDirFn facingDirFn,
                          RomGbaDuoSpawnAttackFn spawnMeteorFn, void *ctx);
void RomGbaDuoMeteorFinish(u8 *ewram, u32 actorAddr,
                           RomGbaDuoPanelToWorldFn panelToWorldFn,
                           RomGbaBattleSpawnEffectFn spawnFxFn,
                           RomGbaDuoToggleVisFn showFn,
                           RomGbaDuoSpawnObj3Fn spawnObj3Fn, void *ctx);
void RomGbaDuoFistInit(u8 *ewram, u32 actorAddr, RomStatusPlaySfxFn sfxFn, void *ctx);
void RomGbaDuoFistStep(u8 *ewram, u32 actorAddr,
                       RomGbaDuoPanelToWorldFn panelToWorldFn,
                       RomGbaBattleSpawnEffectFn spawnFxFn,
                       RomGbaDuoFacingDirFn facingDirFn,
                       RomGbaDuoSpawnAttackFn spawnFistFn,
                       RomGbaDuoPanelFlagsFn panelFlagsFn,
                       RomGbaDuoPanelCoordCbFn crackPanelFn,
                       RomGbaDuoCamShakeFn camShakeFn, void *ctx);
void RomGbaDuoFistRecover(u8 *ewram, u32 actorAddr,
                          RomGbaDuoAnimStatusFn animStatusFn,
                          RomGbaDuoPanelToWorldFn panelToWorldFn,
                          RomGbaBattleSpawnEffectFn spawnFxFn, void *ctx);
void RomGbaDuoHandAim1(u8 *ewram, u32 actorAddr,
                       RomGbaDuoPickTargetFn pickTargetFn,
                       RomGbaDuoHighlightPanelFn hlFn,
                       RomGbaDuoSpawnAttackFn spawnHandFn, void *ctx);
void RomGbaDuoHandAim2(u8 *ewram, u32 actorAddr,
                       RomGbaDuoPickTargetFn pickTargetFn,
                       RomGbaDuoHighlightPanelFn hlFn,
                       RomGbaDuoSpawnAttackFn spawnHandFn, void *ctx);
void RomGbaDuoHandReturn(u8 *ewram, u32 actorAddr);
void RomGbaDuoSweepAim1(u8 *ewram, u32 actorAddr,
                        RomGbaDuoHighlightPanelFn hlFn,
                        RomGbaDuoSpawnAttackFn spawnSweepFn, void *ctx);
void RomGbaDuoSweepAim2(u8 *ewram, u32 actorAddr,
                        RomGbaDuoHighlightPanelFn hlFn,
                        RomGbaDuoSpawnAttackFn spawnSweepFn, void *ctx);
void RomGbaDuoLaserInit(u8 *ewram, u32 actorAddr,
                        RomGbaDuoShuffleBytesFn shuffleFn, void *ctx);
void RomGbaDuoLaserFireStep(u8 *ewram, u32 actorAddr,
                            RomGbaDuoHighlightPanelFn hlFn,
                            RomGbaDuoSpawnAttackFn spawnLaserFn, void *ctx);

/* --- cprep25: Part A fixes (*Ex variants) & Part B leaf --- */
u8   RomAiTargetRowOrSelfEx(const u8 *ewram, u32 actorAddr, u32 targetActorAddr,
                            RomGbaReadMem8Fn readMem8Fn, void *ctx);
void RomEnemyMettaurPanelFlagsEx(const u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 tableAddr, u32 actorAddr,
                                 u32 *outReq, u32 *outForbid);
u16  RomGbaBattleCurrentQueuedChipEx(const u8 *ewram, u32 side);
u32  RomStatusPanelBitClearEx(u8 *ewram, u32 col, u32 row, u32 collAddr, u32 *outWasSet);
void RomStatusApplyPanelShapeEx(u8 *ewram, const u8 *rom, u32 romSize,
                                u32 patternsTableAddr, u32 masksTableAddr,
                                u32 collAddr, u32 *ioR8,
                                RomPanelCheckFn panelCheckFn,
                                RomPanelMarkFn panelMarkFn,
                                void *ctx);
void RomCustomHidePreview(u8 *ewram, u32 customAddr);

/* --- core_virus_ai_rom.c (cprep31: BN4_VIRUS_PRESENT + Billy & Shrimpy virus families) --- */
typedef void (*RomGbaVirusSetAnimFn)(u32 actorAddr, u8 animIdx, void *ctx);
typedef void (*RomGbaVirusCounterFlashFn)(u32 frames, void *ctx);

u32  RomGbaVirusPresent(u8 *ewram, u32 actorAddr, u32 timeStopped,
                        RomGbaVirusSetAnimFn setAnimFn,
                        RomGbaBattleActorCbFn spriteUpdateFn, void *ctx);
u32  RomGbaBillyTypeRoutine(u8 *ewram, u32 actorAddr, u32 timeStopped,
                            RomGbaBattleDispatchFn dispatchFn,
                            RomGbaVirusSetAnimFn setAnimFn,
                            RomGbaBattleActorCbFn spriteUpdateFn, void *ctx);
u32  RomGbaBillyUpdateDispatch(const u8 *ewram, u32 actorAddr,
                               RomGbaBattleDispatchFn dispatchFn, void *ctx);
u32  RomGbaBillyState6Dispatch(const u8 *ewram, u32 actorAddr,
                               u32 subsysByte, u32 battleBusy,
                               RomGbaBattleDispatchFn dispatchFn, void *ctx);
u32  RomGbaBillyAiSub0Dispatch(const u8 *ewram, u32 actorAddr,
                               RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaBillyAiInitWait(u8 *ewram, u32 actorAddr);
u8   RomGbaBillyAdvanceMoveCount(u8 *ewram, u32 actorAddr, u32 rngVal);
void RomGbaBillyResetToWait(u8 *ewram, u32 actorAddr);
void RomGbaBillyState7Wait(u8 *ewram, u32 actorAddr);
u32  RomGbaBillyState8WarpDispatch(const u8 *ewram, u32 actorAddr,
                                   RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaBillyWarpStart(u8 *ewram, u32 actorAddr, u32 canMove,
                          RomGbaBattleSpawnEffectFn spawnFxFn, void *ctx);
void RomGbaBillyWarpArrive(u8 *ewram, u32 actorAddr,
                           RomGbaBattleActorCbFn updateFacingFn,
                           RomGbaBattleSpawnEffectFn spawnFxFn, void *ctx);
void RomGbaBillyWarpCooldown(u8 *ewram, u32 actorAddr);
void RomGbaBillyFinishToState6(u8 *ewram, u32 actorAddr);
u32  RomGbaBillyState9AttackDispatch(const u8 *ewram, u32 actorAddr,
                                     RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaBillyAttackCharge(u8 *ewram, u32 actorAddr,
                             RomGbaVirusCounterFlashFn counterFlashFn, void *ctx);
void RomGbaBillyAttackFire(u8 *ewram, u32 actorAddr,
                           RomGbaDuoAnimStatusFn animStatusFn,
                           RomGbaDuoFacingDirFn facingDirFn,
                           RomGbaDuoSpawnAttackFn spawnThunderFn, void *ctx);
u32  RomGbaShrimpyTypeRoutine(u8 *ewram, u32 actorAddr, u32 timeStopped,
                              RomGbaBattleDispatchFn dispatchFn,
                              RomGbaVirusSetAnimFn setAnimFn,
                              RomGbaBattleActorCbFn spriteUpdateFn, void *ctx);
u32  RomGbaShrimpyUpdateDispatch(u8 *ewram, u32 actorAddr,
                                 RomGbaBattleDispatchFn dispatchFn,
                                 RomGbaDuoAnimStatusFn animStatusFn, void *ctx);
void RomGbaShrimpyStartAttack(u8 *ewram, u32 actorAddr);
u32  RomGbaShrimpyDecideAction(u8 *ewram, u32 actorAddr, u32 rngVal);
u32  RomGbaShrimpyPickMove(u8 *ewram, u32 actorAddr, u32 rngVal,
                           RomPanelCheckFn walkCheckFn, void *ctx);
void RomGbaShrimpyState7Wait(u8 *ewram, u32 actorAddr);
u32  RomGbaShrimpyState8MoveDispatch(const u8 *ewram, u32 actorAddr,
                                     RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaShrimpySlideStep(u8 *ewram, u32 actorAddr,
                            RomGbaBattleActorCbFn updatePanelFromPosFn,
                            RomGbaBattleActorCbFn updateFacingFn, void *ctx);
void RomGbaShrimpySlideStart(u8 *ewram, u32 actorAddr, u32 canMove,
                             RomGbaBattleActorCbFn updatePanelFromPosFn,
                             RomGbaBattleActorCbFn updateFacingFn, void *ctx);
u32  RomGbaShrimpyState9AttackDispatch(const u8 *ewram, u32 actorAddr,
                                       RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaShrimpyAttackSpawn(u8 *ewram, u32 actorAddr,
                              RomGbaDuoFacingDirFn facingDirFn,
                              RomGbaDuoSpawnAttackFn spawnBubbleFn,
                              RomGbaVirusCounterFlashFn counterFlashFn, void *ctx);
void RomGbaShrimpyAttackRecover(u8 *ewram, u32 actorAddr);

/* cprep32: Soul Navi bosses group 1 — GutsMan, FireMan, AquaMan (core_navi_boss_rom.c) */
typedef void (*RomGbaBossSetActionFn)(u8 actionId, u32 actorAddr, void *ctx);

u32  RomGbaGutsManTypeRoutine(const u8 *ewram, u32 actorAddr,
                              RomGbaBattleDispatchFn dispatchFn, void *ctx);
u32  RomGbaGutsManUpdateDispatch(const u8 *ewram, u32 actorAddr,
                                 RomGbaBattleDispatchFn dispatchFn, void *ctx);
u8   RomGbaGutsManMoveDelay(const u8 *ewram, const u8 *rom, u32 romSize,
                            u32 tableAddr, u32 actorAddr);
u32  RomGbaGutsManState6Dispatch(const u8 *ewram, u32 actorAddr,
                                 RomGbaBattleDispatchFn dispatchFn, void *ctx);
u32  RomGbaGutsManSub0Dispatch(const u8 *ewram, u32 actorAddr,
                               RomGbaBattleDispatchFn dispatchFn, void *ctx);
u32  RomGbaGutsManPostMoveShockwave(u8 *ewram, const u8 *rom, u32 romSize,
                                    u32 shockTableAddr, u32 actorAddr, u32 rngVal,
                                    RomGbaBossSetActionFn setActionFn, void *ctx);
void RomGbaGutsManHammerSetup(u8 *ewram, const u8 *rom, u32 romSize,
                              u32 dmgTableAddr, u32 flagTableAddr, u32 actorAddr,
                              RomGbaBossSetActionFn setActionFn, void *ctx);
void RomGbaGutsManToRocketState(u8 *ewram, u32 actorAddr);
u32  RomGbaGutsManPunchDispatch(const u8 *ewram, u32 actorAddr,
                                RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaGutsManPunchMove(u8 *ewram, u32 actorAddr, u32 pickerAddr,
                            RomGbaBossSetActionFn setActionFn, void *ctx);
u32  RomGbaGutsManPunchFire(u8 *ewram, const u8 *rom, u32 romSize,
                            u32 dmgTableAddr, u32 flagTableAddr, u32 actorAddr,
                            RomGbaBossSetActionFn setActionFn, void *ctx);
u32  RomGbaGutsManRocketFire(u8 *ewram, const u8 *rom, u32 romSize,
                             u32 rocketDmgAddr, u32 actorAddr,
                             RomGbaBossSetActionFn setActionFn, void *ctx);
u32  RomGbaFireManTypeRoutine(const u8 *ewram, u32 actorAddr,
                              RomGbaBattleDispatchFn dispatchFn, void *ctx);
u32  RomGbaFireManUpdateDispatch(const u8 *ewram, u32 actorAddr,
                                 RomGbaBattleDispatchFn dispatchFn, void *ctx);
u32  RomGbaFireManDismissCompanionGuard(const u8 *ewram, u32 actorAddr, u32 guardOff,
                                        RomGbaBattleActorCbFn dismissFn, void *ctx);
u32  RomGbaFireManPostStep(const u8 *ewram, u32 actorAddr,
                           RomGbaBattleActorCbFn dismissFn, void *ctx);
u8   RomGbaFireManMoveDelay(const u8 *ewram, const u8 *rom, u32 romSize,
                            u32 tableAddr, u32 actorAddr);
u32  RomGbaFireManState6Dispatch(const u8 *ewram, u32 actorAddr,
                                 RomGbaBattleDispatchFn dispatchFn, void *ctx);
u8   RomGbaFireManDecideAttack(u8 *ewram, u32 actorAddr, u32 rngVal);
u32  RomGbaFireManSub4Dispatch(const u8 *ewram, u32 actorAddr,
                               RomGbaBattleDispatchFn dispatchFn, void *ctx);
u32  RomGbaAquaManTypeRoutine(const u8 *ewram, u32 actorAddr,
                              RomGbaBattleDispatchFn dispatchFn, void *ctx);
u32  RomGbaAquaManUpdateDispatch(const u8 *ewram, u32 actorAddr,
                                 RomGbaBattleDispatchFn dispatchFn, void *ctx);
u8   RomGbaAquaManMoveDelay(const u8 *ewram, const u8 *rom, u32 romSize,
                            u32 tableAddr, u32 actorAddr);
u32  RomGbaAquaManState6Dispatch(const u8 *ewram, u32 actorAddr,
                                 RomGbaBattleDispatchFn dispatchFn, void *ctx);
u32  RomGbaAquaManSub4Dispatch(const u8 *ewram, u32 actorAddr,
                               RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaAquaManWaterBombSetup(u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 dmgTableAddr, u32 countTableAddr,
                                 u32 actorAddr, u32 isSpecialMode,
                                 RomGbaBossSetActionFn setActionFn, void *ctx);
void RomGbaAquaManPipeSetup(u8 *ewram, const u8 *rom, u32 romSize,
                            u32 dmgTableAddr, u32 pick16Addr,
                            u32 actorAddr, u32 rngVal,
                            RomGbaBossSetActionFn setActionFn, void *ctx);

/* cprep32b */
typedef u32 (*RomGbaSpawnObjFn)(void *ctx, u32 objType, u32 r1, u32 r2, u32 r3, u32 r4);

struct RomGbaNaviAtkCbs {
    void *ctx;
    u32  (*can_move)(void *ctx, u32 actorAddr);
    void (*pick_move_panel)(void *ctx, u32 actorAddr, u32 pickerAddr,
                            u8 arg0, u8 arg1, u8 *outCol, u8 *outRow);
    void (*reserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*unreserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*snap_to_panel)(void *ctx, u32 actorAddr);
    void (*update_occupant)(void *ctx, u32 actorAddr);
    void (*set_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    void (*clear_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    void (*attack_end)(void *ctx, u32 actorAddr);
    void (*chip_attack_end)(void *ctx, u32 actorAddr);
    void (*counter_flash)(void *ctx, u32 actorAddr, u8 frames);
    s32  (*front_dir)(void *ctx, u32 actorAddr);
    void (*panel_to_pos)(void *ctx, u8 col, u8 row, u32 *outX, u32 *outY);
    u32  (*get_flip)(void *ctx, u32 actorAddr);
    u32  (*find_player)(void *ctx, u8 side);
    void (*play_sfx)(void *ctx, u16 sfxId);
    u32  (*panel_check)(void *ctx, u8 col, u8 row, u32 req, u32 forb);
    u32  (*collect_panels)(void *ctx, u32 req, u32 forb, u8 *outBuf, u32 maxCount);
    u8   (*pick_row_panel)(void *ctx, u8 side, u8 row, u32 req, u32 forb);
    u32  (*get_pos_rng)(void *ctx);
    u32  (*spawn_custom)(void *ctx, u32 spawnerAddr, u32 actorAddr,
                         u32 a0, u32 a1, u32 a2, u32 a3, u32 dmg, u32 extra);
};

void RomGbaNaviMoveChipEnd(u8 *ewram, u32 actorAddr, const struct RomGbaNaviAtkCbs *cbs);
void RomGbaGutsManExecMove(u8 *ewram, u32 actorAddr, const struct RomGbaNaviAtkCbs *cbs);
void RomGbaAquaManExecMove(u8 *ewram, u32 actorAddr, const struct RomGbaNaviAtkCbs *cbs);
void RomGbaGutsManExecHammer(u8 *ewram, u32 actorAddr, const struct RomGbaNaviAtkCbs *cbs);
void RomGbaGutsManExecPunch(u8 *ewram, u32 actorAddr, const struct RomGbaNaviAtkCbs *cbs);
void RomGbaGutsManExecMachineGun(u8 *ewram, u32 actorAddr, const struct RomGbaNaviAtkCbs *cbs);
void RomGbaFireManExecFireArm(u8 *ewram, u32 actorAddr, const struct RomGbaNaviAtkCbs *cbs);
void RomGbaFireManExecFlameTower(u8 *ewram, u32 actorAddr, const struct RomGbaNaviAtkCbs *cbs);
void RomGbaFireManExecFireStorm(u8 *ewram, u32 actorAddr, u32 toolkitAddr, const struct RomGbaNaviAtkCbs *cbs);
void RomGbaFireManExecSuperFlame(u8 *ewram, u32 actorAddr, const struct RomGbaNaviAtkCbs *cbs);
void RomGbaFireManPickPanelMask(u8 *ewram, u32 actorAddr, u8 prevCol, u8 prevRow,
                                const struct RomGbaNaviAtkCbs *cbs, u8 *outCol, u8 *outRow);
void RomGbaAquaManExecAquaShot(u8 *ewram, u32 actorAddr, const struct RomGbaNaviAtkCbs *cbs);
void RomGbaAquaManExecWaterBomb(u8 *ewram, u32 actorAddr, const struct RomGbaNaviAtkCbs *cbs);
u32  RomGbaAquaManCountPipes(const u8 *ewram, u32 pipeSlotsAddr);
u32  RomGbaAquaManTrySpawnPipe(u8 *ewram, u32 actorAddr, u32 mode, u32 rowIdx, u32 paramWord,
                               u32 pipeSlotsAddr, u32 dmg, const struct RomGbaNaviAtkCbs *cbs);
void RomGbaAquaManExecPipe(u8 *ewram, u32 actorAddr, const struct RomGbaNaviAtkCbs *cbs);
u32  RomGbaSpawnShockwave(u8 *ewram, u32 actorAddr, u8 col, u8 row, u8 elem,
                          u32 r3, u32 r4, u32 dmg, u32 flagsWord, RomGbaSpawnObjFn spawn3, void *ctx);
u32  RomGbaSpawnGutsHammer(u8 *ewram, u32 actorAddr, u8 col, u8 row, u8 elem,
                           u32 r3, u32 r4, u32 dmg, RomGbaSpawnObjFn spawn3, void *ctx);
u32  RomGbaSpawnGutsPunch(u8 *ewram, u32 actorAddr, u8 col, u8 row, u8 elem,
                          u32 r3, u32 r4, u32 dmg, RomGbaSpawnObjFn spawn3, void *ctx);
u32  RomGbaSpawnGutsMachineGun(u8 *ewram, u32 actorAddr, u32 px, u32 py, u32 pz,
                               u32 r4, u32 dmg, RomGbaSpawnObjFn spawn3, void *ctx);
u32  RomGbaFireCompanionSpawn(u8 *ewram, u32 actorAddr, u32 r1, u32 r2, u32 r3, u32 r4,
                              RomGbaSpawnObjFn spawn1, void *ctx);
void RomGbaFireCompanionTell(u8 *ewram, u32 compAddr);
u32  RomGbaSpawnFireArm(u8 *ewram, u32 actorAddr, u32 px, u32 py, u32 pz,
                        u32 r4, u32 dmg, RomGbaSpawnObjFn spawn3, void *ctx);
u32  RomGbaSpawnFireFlame(u8 *ewram, u32 actorAddr, u8 col, u8 row, u8 elem,
                          u32 r3, u32 r4, u32 dmg, u8 palIdx, RomGbaSpawnObjFn spawn3, void *ctx);
u32  RomGbaSpawnFireStorm(u8 *ewram, u32 actorAddr, u8 col, u8 row, u32 r3, u32 r4,
                          u32 dmg, u32 targetActor, RomGbaSpawnObjFn spawn3, void *ctx);
u32  RomGbaSpawnSuperFlame(u8 *ewram, u32 actorAddr, u8 col, u8 row, u8 elem,
                           u32 r3, u32 r4, u32 dmg, RomGbaSpawnObjFn spawn3, void *ctx);
u32  RomGbaSpawnAquaShot(u8 *ewram, u32 actorAddr, u32 px, u32 py, u32 r4, u32 dmg,
                         RomGbaSpawnObjFn spawn3, void *ctx);
u32  RomGbaSpawnWaterBomb(u8 *ewram, u32 actorAddr, u32 px, u32 py, u32 pz,
                          u32 r4, u32 dmg, RomGbaSpawnObjFn spawn3, void *ctx);
u32  RomGbaSpawnAquaPipe(u8 *ewram, u32 actorAddr, u8 col, u8 row, u8 elem,
                         u32 r3, u32 r4, u32 dmg, u32 slotAddr, RomGbaSpawnObjFn spawn3, void *ctx);
/* cprep37: scripted cameras, follow/project dispatch, TileAnim & ScreenFade EWRAM leaves */
typedef void (*RomGbaTileAnimHandlerFn)(u8 handlerIdx, u32 slotAddr, u32 framePtr, void *ctx);

void RomGbaCameraSetPos(u8 *ewram, u32 slAddr, s32 x, s32 y, s32 z);
u32  RomGbaCameraFollowDispatch(u8 *ewram, u32 slAddr);
u32  RomGbaCameraProjectAndClampDispatch(u8 *ewram, u32 slAddr);
void RomGbaTileAnimClearAll(u8 *ewram);
void RomGbaTileAnimStop(u8 *ewram, u32 slotIdx);
u8   RomGbaTileAnimIsActive(const u8 *ewram, u32 slotIdx);
void RomGbaTileAnimStart(u8 *ewram, const u8 *rom, u32 romSize, u32 descAddr,
                         RomGbaTileAnimHandlerFn handlerFn, void *ctx);
u32  RomGbaScreenFadeIsBusyCh0(const u8 *ewram);

/* cprep37b */
void RomGbaScreenFadeStartCh0(u8 *ewram, const u8 *rom, u32 romSize, u32 mode, u32 speed);
u32  RomGbaSoundQueueEnqueue(u8 *ewram, u32 r0, u32 r1, u32 r2, u32 r3);
u32  RomGbaSoundQueueMPlayFadeOut(u8 *ewram, const u8 *rom, u32 romSize,
                                  u32 slAddr, u32 playerIdx, u32 speed);
u32  RomGbaPlayMusic(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr, u32 songId);
/* cprep39: Nintendo AGB MultiSio (16-bit Multi-Play SIO) driver (core_sio_rom.c) */
typedef u16  (*RomGbaSioRead16Fn)(u32 regAddr, void *ctx);
typedef void (*RomGbaSioWrite16Fn)(u32 regAddr, u16 val, void *ctx);
typedef void (*RomGbaSioWrite32Fn)(u32 regAddr, u32 val, void *ctx);
typedef void (*RomGbaSioBufCopyFn)(u32 bufAddr, void *ctx);

struct RomGbaSioIoCbs {
    RomGbaSioRead16Fn  read16;
    RomGbaSioWrite16Fn write16;
    RomGbaSioWrite32Fn write32;
    void *ctx;
};

void RomGbaMultiSioDisable(u8 *ewram, const struct RomGbaSioIoCbs *io);
void RomGbaMultiSioInit(u8 *ewram, const struct RomGbaSioIoCbs *io);
void RomGbaMultiSioReset(u8 *ewram, const struct RomGbaSioIoCbs *io);
void RomGbaMultiSioCheckParent(u8 *ewram, const struct RomGbaSioIoCbs *io);
void RomGbaMultiSioTimerInit(u8 *ewram, const struct RomGbaSioIoCbs *io);
u32  RomGbaMultiSioMain(u8 *ewram, u32 cmdAddr, u32 sendBufAddr, u32 recvBufAddr,
                        const struct RomGbaSioIoCbs *io,
                        RomGbaSioBufCopyFn sendCopyFn,
                        RomGbaSioBufCopyFn recvCopyFn, void *ctx);
void RomGbaMultiSioStartTransfer(const struct RomGbaSioIoCbs *io);
void RomGbaMultiSioTimerStop(const u8 *ewram, const struct RomGbaSioIoCbs *io);
void RomGbaMultiSioTimerIntr(const u8 *ewram, const struct RomGbaSioIoCbs *io);
void RomGbaMultiSioTimerRestartOrReset(u8 *ewram, const struct RomGbaSioIoCbs *io);
void RomGbaMultiSioClearSendBuf(u8 *ewram);
void RomGbaMultiSioClearRecvBuf(u8 *ewram);
u8   RomGbaMultiSioGetState(const u8 *ewram);
u8   RomGbaMultiSioGetRecvIdx(const u8 *ewram);
void RomGbaMultiSioSetRetryCounter(u8 *ewram, u8 val);
u8   RomGbaMultiSioGetPlayerStatus(const u8 *ewram, u8 idx);
u8   RomGbaMultiSioGetSendErrCount(const u8 *ewram);
u8   RomGbaMultiSioGetRecvErrCount(const u8 *ewram);
u32  RomGbaMultiSioHasLinkError(const u8 *ewram);

/* cprep40 */
typedef void (*RomGbaSioRecvMirrorFn)(u16 word, u8 playerIdx, u8 wordIdx, void *ctx);

struct RomGbaCommCbs {
    void *ctx;
    u32  (*multi_sio_main)(void *ctx, u32 cmdAddr, u32 sendBufAddr, u32 recvBufAddr);
    u32  (*get_link_state)(void *ctx);
    u32  (*test_event_flag_118b)(void *ctx);
    u32  (*rx_screen_handler)(void *ctx, u8 rxMode, u8 screenType, s32 nPlayers);
};

void RomGbaMultiSioSendCopy(u8 *ewram, u32 sendBufAddr, const struct RomGbaSioIoCbs *io);
void RomGbaMultiSioRecvCopy(u8 *ewram, u32 recvBufAddr, const struct RomGbaSioIoCbs *io);
void RomGbaMultiSioVBlankSyncKick(u8 *ewram, const struct RomGbaSioIoCbs *io);
u32  RomGbaMultiSioSyncHandshake(u8 *ewram, const struct RomGbaSioIoCbs *io);
void RomGbaMultiSioPacketRecv(u8 *ewram, const struct RomGbaSioIoCbs *io,
                              RomGbaSioRecvMirrorFn mirrorFn, void *mirrorCtx);
void RomGbaMultiSioPacketSend(u8 *ewram, const struct RomGbaSioIoCbs *io);
void RomGbaMultiSioSioIntr(u8 *ewram, const struct RomGbaSioIoCbs *io,
                           RomGbaSioRecvMirrorFn mirrorFn, void *mirrorCtx);

void RomGbaCommMirrorRecvWord(u8 *ewram, u16 word, u8 playerIdx, u8 wordIdx);
u32  RomGbaCommGetMyId(const u8 *ewram);
u32  RomGbaCommIsChild(const u8 *ewram);
void RomGbaCommEnableVBlankKick(u8 *ewram);
void RomGbaCommDisableVBlankKick(u8 *ewram);
void RomGbaCommVBlankKick(u8 *ewram, const struct RomGbaSioIoCbs *io);
void RomGbaCommClearBuffers(u8 *ewram);
void RomGbaCommResetDriver(u8 *ewram, const struct RomGbaSioIoCbs *io);
u32  RomGbaCommDecodeStatusErrors(u32 sioStatus);
u32  RomGbaCommIsPlayerActive(const u8 *ewram, u32 oneBasedIdx);
u16  RomGbaCommReadPeerWord(const u8 *ewram, u32 wordIdx, u32 *outErr);
void RomGbaCommDebouncePeerWord(u8 *ewram, u32 commAddr, u16 word);
void RomGbaCommPackSend(u8 *ewram);
u32  RomGbaCommDeinterleaveRecv(u8 *ewram);
u32  RomGbaCommWaitReady62(u8 *ewram, s32 nPlayers);
u32  RomGbaCommUnpackRecv(u8 *ewram, s32 nPlayers, const struct RomGbaCommCbs *cbs);
u32  RomGbaCommStepActive(u8 *ewram, u32 sioStatus);
u32  RomGbaCommMainStep(u8 *ewram, const struct RomGbaSioIoCbs *io, const struct RomGbaCommCbs *cbs);

/* cprep41 */
typedef void (*RomGbaNetBattlePackDeckFn)(u32 deckSrcAddr, u32 dstAddr, void *ctx);
typedef u32  (*RomGbaNetBattleSideBufFn)(u8 side, void *ctx);
typedef void (*RomGbaNetBattleSetupCommFn)(u32 a0, u32 a1, u32 a2, u32 a3, void *ctx);

struct RomGbaNetBattleExchangeCbs {
    void *ctx;
    void (*push_side_input)(u8 side, u16 keys, void *ctx);
};

void RomGbaNetBattleClearSyncMagic(u8 *ewram);
u32  RomGbaNetBattleCheckSyncMagic(const u8 *ewram, u32 magic);
u8   RomGbaNetBattleIsActive(const u8 *ewram);
void RomGbaNetBattleDeactivate(u8 *ewram);
u8   RomGbaNetBattleGetLastStatus(const u8 *ewram);
void RomGbaNetBattleArmBulkTx(u8 *ewram, u8 wordCount);
void RomGbaNetBattleQueueCtrlSync(u8 *ewram, u32 magic, u32 word1);
void RomGbaNetBattlePackFolderSync(u8 *ewram, u32 slAddr,
                                   RomGbaNetBattlePackDeckFn packDeckFn, void *ctx);
void RomGbaNetBattleUnpackFolderSync(u8 *ewram, u32 battleMode);
void RomGbaNetBattlePackCustomSync(u8 *ewram, u32 slAddr, u32 magic,
                                   RomGbaNetBattleSideBufFn getSideBufFn, void *ctx);
void RomGbaNetBattleUnpackSideFlags(u8 *ewram, u32 battleMode);
void RomGbaNetBattleInitLink(u8 *ewram, u32 slAddr, u32 forceLink,
                             RomGbaNetBattleSetupCommFn setupCommFn, void *ctx);
u8   RomGbaNetBattleStepComm(u8 *ewram, u32 slAddr, u32 flag1187,
                             const struct RomGbaSioIoCbs *io,
                             const struct RomGbaCommCbs *commCbs);
void RomGbaNetBattleExchangeFrame(u8 *ewram, u32 slAddr, u32 commStatus,
                                  const struct RomGbaNetBattleExchangeCbs *cbs);
void RomGbaNetBattleAssignLocalSide(u8 *ewram, u32 battleStateAddr, u32 battleMode);
/* cprep42 */
typedef void (*RomGbaTradeSaveFn)(void *ctx);

void RomGbaWaitingRoomSyncToPool(u8 *ewram);
void RomGbaWaitingRoomFillDebugPreset(u8 *ewram);
u32  RomGbaWaitingRoomHasDupTrainer(const u8 *ewram, u32 slAddr, u32 stateAddr, u32 trainerId);
u32  RomGbaWaitingRoomValidateIncoming(u8 *ewram, u32 slAddr, u32 stateAddr, u32 *outSlot);
u32  RomGbaWaitingRoomReceiveTradedNavi(u8 *ewram, u32 slAddr, u32 stateAddr,
                                       RomGbaTradeSaveFn saveFn, void *ctx);
void RomGbaWaitingRoomDeleteSlotRam(u8 *ewram, u32 slAddr, u16 slotIdx);
void RomGbaWaitingRoomClearSlotForSendRam(u8 *ewram, u32 stateAddr, u16 slotIdx);
u32  RomGbaIsNaviTraded(const u8 *ewram, u8 naviIdx, u32 *outTotal);
u32  RomGbaFreeTournamentClassifyEntrant(const u8 *ewram, u32 entrantIdx,
                                        u8 *outSlot, u8 *outEntrantId);
u8   RomGbaFreeTournamentNaviOrder(u8 naviIdx);
u8   RomGbaTradeComputeChipKey(u16 chipId, u8 isBlueMoon);
/* cprep44 */
typedef void (*RomGbaDispInvokeFn)(u32 fnAddr, void *ctx);

struct RomGbaDispIoCbs {
    void *ctx;
    void (*write16)(u32 regAddr, u16 val, void *ctx);
    void (*write32)(u32 regAddr, u32 val, void *ctx);
    u32  (*read32)(u32 regAddr, void *ctx);
    void (*zero_fill)(u32 dstAddr, u32 sizeArg, void *ctx);
    void (*dma_copy)(u32 srcAddr, u32 dstAddr, u32 sizeArg, void *ctx);
};

void RomGbaInitInterruptVectorTable(u8 *iwram, const u32 vectors[14],
                                    const struct RomGbaDispIoCbs *io);
void RomGbaSetInterruptCallback(u8 *iwram, u32 slotOff, u32 handlerAddr,
                                const struct RomGbaDispIoCbs *io);
void RomGbaInitToolkit(u8 *ewram);
void RomGbaRenderCommitRegisters(const u8 *ewram, u32 slAddr,
                                 const struct RomGbaDispIoCbs *io);
void RomGbaClearBgCharBlocks(const struct RomGbaDispIoCbs *io);
void RomGbaClearPaletteStaging(const struct RomGbaDispIoCbs *io);
void RomGbaClearPaletteStagingAndHw(const struct RomGbaDispIoCbs *io);
void RomGbaClearBlendRegs(u8 *ewram, u32 slAddr);
void RomGbaFlushFadePaletteToHw(const struct RomGbaDispIoCbs *io);
void RomGbaClearBgTileIdBlocks(const u8 *ewram, u8 *iwram, u32 slAddr,
                               const struct RomGbaDispIoCbs *io);
void RomGbaSetHBlankAndVBlankCbs(u8 *ewram, u8 *iwram,
                                 u32 hblankPrepAddr, u32 fadeUpdateAddr, u32 hblankIrqAddr,
                                 const struct RomGbaDispIoCbs *io);
void RomGbaResetHBlankAndVBlankCbs(u8 *ewram, u8 *iwram, const struct RomGbaDispIoCbs *io);
u32  RomGbaRunHBlankPrepCb(const u8 *ewram, RomGbaDispInvokeFn invokeFn, void *ctx);
u32  RomGbaRunScreenFadeCb(const u8 *ewram, RomGbaDispInvokeFn invokeFn, void *ctx);
void RomGbaHBlankDmaSet(u8 *ewram, u32 srcAddr, u32 dstReg, u8 count, u32 dmaControl);
void RomGbaHBlankDmaStop(u8 *ewram);
void RomGbaIwramVBlankHBlankDmaArm(u8 *ewram, const struct RomGbaDispIoCbs *io);
void RomGbaIwramVBlankHandler(u8 *ewram, const struct RomGbaDispIoCbs *io,
                              RomGbaDispInvokeFn commVBlankKickFn, void *commCtx);
/* cprep31b */
typedef u32 (*RomGbaVirusSpawn3Fn)(u32 objType, u32 r3, u32 r4, void *ctx);

u32  RomGbaBillySelectMoveOrAttack(u8 *ewram, u32 actorAddr, u32 statusBits,
                                   u8 pickedCol, u8 pickedRow,
                                   RomGbaBattleActorCbFn startMoveFn,
                                   RomGbaBattleActorCbFn startAttackFn, void *ctx);
u32  RomGbaSpikeyTypeRoutine(const u8 *ewram, u32 actorAddr,
                             RomGbaBattleDispatchFn dispatchFn, void *ctx);
u32  RomGbaSpikeyUpdateDispatch(const u8 *ewram, u32 actorAddr,
                                RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaSpikeyResetMoves(u8 *ewram, u32 actorAddr, u32 rngVal);
u32  RomGbaSpikeyShouldAttack(const u8 *ewram, u32 actorAddr);
void RomGbaSpikeyState7Wait(u8 *ewram, u32 actorAddr);
u32  RomGbaSpikeyState8MoveDispatch(const u8 *ewram, u32 actorAddr,
                                    RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaSpikeyWarpStart(u8 *ewram, u32 actorAddr, u32 canMove);
void RomGbaSpikeyWarpCommit(u8 *ewram, u32 actorAddr,
                             RomGbaBattleActorCbFn updateFacingFn, void *ctx);
void RomGbaSpikeyWarpCooldown(u8 *ewram, u32 actorAddr, u32 rngVal);
void RomGbaSpikeyWarpFinish(u8 *ewram, u32 actorAddr);
u32  RomGbaSpikeyState9AttackDispatch(const u8 *ewram, u32 actorAddr,
                                      RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaSpikeyAttackFire(u8 *ewram, u32 actorAddr,
                             RomGbaDuoFacingDirFn facingDirFn,
                             RomGbaDuoSpawnAttackFn spawnFireFn,
                             RomGbaVirusCounterFlashFn counterFlashFn, void *ctx);
u32  RomGbaSpawnSpikeyFireball(u8 *ewram, u32 actorAddr,
                               u8 col, u8 row, u8 elem, u32 r3, u32 r4, u32 r6,
                               RomGbaVirusSpawn3Fn spawn3Fn, void *ctx);
u32  RomGbaBoomerTypeRoutine(const u8 *ewram, u32 actorAddr,
                           RomGbaBattleDispatchFn dispatchFn, void *ctx);
u32  RomGbaBoomerUpdateDispatch(u8 *ewram, u32 actorAddr,
                              RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaBoomerState7Wait(u8 *ewram, u32 actorAddr);
u32  RomGbaBoomerState8MoveDispatch(const u8 *ewram, u32 actorAddr,
                                  RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaBoomerSlideStep(u8 *ewram, u32 actorAddr,
                          RomGbaBattleActorCbFn updatePanelFromPosFn,
                          RomGbaBattleActorCbFn updateFacingFn, void *ctx);
void RomGbaBoomerSlideStart(u8 *ewram, u32 actorAddr, u32 canMove,
                           RomGbaBattleActorCbFn updatePanelFromPosFn,
                           RomGbaBattleActorCbFn updateFacingFn, void *ctx);
u32  RomGbaBoomerState9AttackDispatch(const u8 *ewram, u32 actorAddr,
                                    RomGbaBattleDispatchFn dispatchFn, void *ctx);
void RomGbaBoomerAttackFire(u8 *ewram, u32 actorAddr,
                           RomGbaDuoFacingDirFn facingDirFn,
                           RomGbaDuoSpawnAttackFn spawnBoomerFn,
                           RomGbaVirusCounterFlashFn counterFlashFn, void *ctx);

/* cprep31c — Shared Helpers + Melody (#6) & VolGear (#7) */
struct RomGbaVirusC31cCbs {
    void *ctx;
    void (*dispatch)(void *ctx, u32 targetAddr, u32 actorAddr);
    void (*virus_present)(void *ctx, u32 actorAddr);
    void (*prestep)(void *ctx, u32 actorAddr);
    void (*hit_effect)(void *ctx, u32 actorAddr);
    void (*state_runner)(void *ctx, u32 actorAddr, u32 stateTableAddr);
    void (*collision_present)(void *ctx, u32 actorAddr);
    void (*hide_collision)(void *ctx, u32 actorAddr);
    void (*show_collision)(void *ctx, u32 actorAddr, u32 mode);
    void (*coll_region_set)(void *ctx, u32 actorAddr, u8 a, u8 b, u8 c);
    u32  (*get_status)(void *ctx, u32 actorAddr);
    void (*set_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    void (*clear_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    u32  (*can_move)(void *ctx, u32 actorAddr);
    s32  (*facing_dir)(void *ctx, u32 actorAddr);
    u32  (*rng)(void *ctx);
    u32  (*anim_status)(void *ctx, u32 actorAddr);
    void (*play_sfx)(void *ctx, u16 sfxId);
    void (*set_counter_window)(void *ctx, u32 actorAddr, u8 frames);
    void (*highlight_panel)(void *ctx, u8 col, u8 row);
    u32  (*panel_flags)(void *ctx, u8 col, u8 row);
    u32  (*check_panel)(void *ctx, u8 col, u8 row, u32 want, u32 refuse);
    u32  (*free_panels_col)(void *ctx, u8 col, u32 want, u32 refuse, u8 *outBuf);
    u32  (*free_panels_all)(void *ctx, u32 want, u32 refuse, u8 *outBuf);
    void (*shuffle_buf)(void *ctx, u8 *buf, u32 count);
    u8   (*enemy_player_row)(void *ctx, u32 actorAddr);
    void (*enemy_player_panel)(void *ctx, u32 actorAddr, u8 *outCol, u8 *outRow);
    void (*pick_move_panel)(void *ctx, u32 actorAddr, u8 *outCol, u8 *outRow);
    void (*reserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*unreserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*snap_to_panel)(void *ctx, u32 actorAddr);
    void (*pos_to_panel)(void *ctx, u32 actorAddr);
    void (*update_occupant)(void *ctx, u32 actorAddr);
    void (*spawn_fx)(void *ctx, u32 actorAddr, u8 fxType);
    u32  (*spawn_held_chip)(void *ctx, u32 actorAddr, u8 col, u8 row, u32 delay, u16 chip);
    void (*register_battle_obj)(void *ctx, u8 side, u8 kind, u32 objAddr);
    void (*spawn_volgear_atk)(void *ctx, u32 spawnerAddr, u32 actorAddr,
                              u8 col, u8 row, u32 dmgWord, u32 param, u32 targetOrFlag);
};

void RomGbaVirusHeldChipThrow(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31cCbs *cbs);
u32  RomGbaVirusFindByNameRange(const u8 *ewram, u32 battleStateAddr,
                                u8 minId, u8 maxId, u32 *outAddrs);
u32  RomGbaMelodyTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31cCbs *cbs);
void RomGbaMelodyUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31cCbs *cbs);
void RomGbaMelodyFlashTargetPanel(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31cCbs *cbs);
void RomGbaMelodyCalcJumpArc(u8 *ewram, u32 actorAddr);
void RomGbaMelodyUpdateAirCollision(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31cCbs *cbs);
u8   RomGbaMelodyPickRandomEnemyPanel(const u8 *ewram, u32 actorAddr,
                                      const struct RomGbaVirusC31cCbs *cbs,
                                      u8 *outCol, u8 *outRow);
u32  RomGbaMelodyJumpStart(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31cCbs *cbs);
u32  RomGbaMelodyJumpStep(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31cCbs *cbs);
void RomGbaMelodyState8Move(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31cCbs *cbs);
void RomGbaMelodyState9Attack(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31cCbs *cbs);
void RomGbaMelodyState7Wait(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31cCbs *cbs);
void RomGbaMelodyState6Decision(u8 *ewram, u32 actorAddr, u32 battleStateAddr,
                                const struct RomGbaVirusC31cCbs *cbs);
u32  RomGbaVolGearTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31cCbs *cbs);
void RomGbaVolGearUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31cCbs *cbs);
u32  RomGbaVolGearCheckHeldChip(u8 *ewram, u32 actorAddr, u32 battleFrames,
                                const struct RomGbaVirusC31cCbs *cbs);
void RomGbaVolGearPickMoveAway(const u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31cCbs *cbs,
                               u8 *outCol, u8 *outRow);
void RomGbaVolGearPickMoveAny(const u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31cCbs *cbs,
                              u8 *outCol, u8 *outRow);
u32  RomGbaVolGearPick3VolcanoPanels(const u8 *ewram, u32 actorAddr,
                                     const struct RomGbaVirusC31cCbs *cbs);
void RomGbaVolGearState6Decision(u8 *ewram, u32 actorAddr, u32 battleStateAddr,
                                 u32 battleFrames, const struct RomGbaVirusC31cCbs *cbs);
void RomGbaVolGearState7Wait(u8 *ewram, u32 actorAddr);
void RomGbaVolGearState8Warp(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31cCbs *cbs);
void RomGbaVolGearState9MagmaShot(u8 *ewram, u32 actorAddr, u32 battleStateAddr,
                                  const struct RomGbaVirusC31cCbs *cbs);
void RomGbaVolGearState10Volcano(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31cCbs *cbs);

/* cprep33 — Soul Navi Bosses Group 2 / Round 33a (Roll, WindMan, ThunderMan) */
struct RomGbaNaviBoss2Cbs {
    void *ctx;
    void (*dispatch)(void *ctx, u32 targetAddr, u32 actorAddr);
    void (*after_step)(void *ctx, u32 actorAddr);
    void (*navi_prestep)(void *ctx, u32 actorAddr);
    void (*navi_runner)(void *ctx, u32 actorAddr, u32 stateTableAddr);
    void (*collision_present)(void *ctx, u32 actorAddr);
    void (*set_action)(void *ctx, u32 actorAddr, u8 action);
    void (*attack_end)(void *ctx, u32 actorAddr);
    u32  (*rng)(void *ctx);
    u32  (*get_status)(void *ctx, u32 actorAddr);
    void (*set_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    void (*clear_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    u32  (*can_move)(void *ctx, u32 actorAddr);
    u32  (*can_move_kin)(void *ctx, u32 actorAddr);
    s32  (*facing_dir)(void *ctx, u32 actorAddr);
    u32  (*find_player)(void *ctx, u8 side);
    u8   (*enemy_player_row)(void *ctx, u32 actorAddr);
    void (*enemy_player_panel)(void *ctx, u32 actorAddr, u8 *outCol, u8 *outRow);
    u32  (*check_panel)(void *ctx, u8 col, u8 row, u32 want, u32 refuse);
    u32  (*free_panels_row)(void *ctx, u8 row, u32 want, u32 refuse, u8 *outBuf);
    u32  (*free_panels_other_rows)(void *ctx, u8 skipRow, u32 want, u32 refuse, u8 *outBuf);
    u32  (*free_panels_all)(void *ctx, u32 want, u32 refuse, u8 *outBuf);
    void (*pick_panel)(void *ctx, u32 pickerAddr, u32 actorAddr, u8 *outCol, u8 *outRow);
    u32  (*reserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*unreserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*snap_to_panel)(void *ctx, u32 actorAddr);
    void (*update_occupant)(void *ctx, u32 actorAddr);
    void (*hide_collision)(void *ctx, u32 actorAddr);
    void (*show_collision)(void *ctx, u32 actorAddr, u32 mode);
    void (*set_counter_window)(void *ctx, u32 actorAddr, u8 frames);
    void (*play_sfx)(void *ctx, u16 sfxId);
    u32  (*spawn_obj)(void *ctx, u32 spawnerAddr, u32 actorAddr,
                      u32 a0, u32 a1, u32 a2, u32 a3, u32 a4);
    u32  (*spawn_enemy)(void *ctx, u32 actorAddr, u8 enemyId);
    u32  (*wind_spawn)(void *ctx, u32 actorAddr, u32 dir);
    void (*wind_end)(void *ctx, u32 windObjAddr);
    void (*shuffle_bytes)(void *ctx, u32 bufAddr, u32 count, u32 swaps);
};

u32  RomGbaRollTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaRollPre(u8 *ewram, u32 actorAddr);
void RomGbaRollUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaRollState1(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaRollState2(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
u32  RomGbaRollFindFreeSummonSlot(const u8 *ewram, u32 actorAddr);
u8   RomGbaRollNextSummonEnemyId(u8 *ewram, u32 actorAddr);
u8   RomGbaRollPickMovePanel(const u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs,
                             u8 *outCol, u8 *outRow);
void RomGbaRollDecision(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                        const struct RomGbaNaviBoss2Cbs *cbs);
u8   RomGbaRollPickWhipPanel(const u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs,
                             u8 *outCol, u8 *outRow);
void RomGbaRollPickDodgePanel(const u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs,
                              u8 *outCol, u8 *outRow);
u32  RomGbaRollCheckPlayerSameRow(const u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaRollExecWhip(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaRollExecArrow(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaRollExecWaitDodge(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaRollExecSummon(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaRollExecMove(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
u32  RomGbaWindManTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaWindManUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaWindManState3(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaWindManState4(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaWindManDecision(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                           const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaWindManExecMove(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaWindManExecTornado(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaWindManExecPropeller(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaWindManExecWindRacket(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
u32  RomGbaThunderManTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaThunderManUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaThunderManSetMoveDelay(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
u32  RomGbaThunderManPickMovePanel(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
u32  RomGbaThunderManPickLightningTarget(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaThunderManSetupAttackDmg(u8 *ewram, u32 actorAddr, u32 attackOff, const u8 *rom, u32 romSize);
void RomGbaThunderManExecMove(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaThunderManExecBolt(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaThunderManExecShockwave(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaThunderManDecision(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                              const struct RomGbaNaviBoss2Cbs *cbs);

/* cprep33b — Shared 0x080EE752 + SearchMan, ProtoMan, NumberMan */
void RomGbaNaviWaitChipEnd(u8 *ewram, u32 actorAddr, const struct RomGbaNaviAtkCbs *cbs);
u32  RomGbaSearchManTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaSearchManUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaSearchManSetupAttackDmg(u8 *ewram, u32 actorAddr, u32 attackOff, const u8 *rom, u32 romSize);
u32  RomGbaSearchManPickBackPanel(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
u8   RomGbaSearchManPickFrontPanel(const u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs,
                                   u8 *outCol, u8 *outRow);
void RomGbaSearchManExecMove(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaSearchManExecGrenade(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaSearchManExecScopeGun(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaSearchManExecSearchEye(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaSearchManDecision(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                             const struct RomGbaNaviBoss2Cbs *cbs);
u32  RomGbaProtoManTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaProtoManSetupAttackDmg(u8 *ewram, u32 actorAddr, u32 attackOff, const u8 *rom, u32 romSize);
void RomGbaProtoManCounterPoll(u8 *ewram, u32 actorAddr, u32 timeStop,
                               const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaProtoManUpdate(u8 *ewram, u32 actorAddr, u32 timeStop,
                          const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaProtoManState1(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                          const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaProtoManSetupGuardTimers(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                    const struct RomGbaNaviBoss2Cbs *cbs);
u32  RomGbaProtoManPickMovePanel(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaProtoManExecMoveGuard(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaProtoManExecWideSword(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaProtoManExecStepSword(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaProtoManExecStepCross(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaProtoManExecDeltaRay(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaProtoManDecision(u8 *ewram, u32 actorAddr, u32 oppKarma, const u8 *rom, u32 romSize,
                            const struct RomGbaNaviBoss2Cbs *cbs);
u32  RomGbaNumberManTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaNumberManUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
u8   RomGbaNumberManMoveDelay(const u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize);
void RomGbaNumberManDecision(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                             const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaNumberManExecTimeBomb(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaNumberManExecNumberBall(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaNumberManExecDice(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                             const struct RomGbaNaviBoss2Cbs *cbs);

/* cprep45 */
void RomGbaSetBgPreset(u8 *ewram, u32 slAddr, u32 presetId);
u8   RomGbaSetMapBgPreset(u8 *ewram, u32 slAddr, u8 group, u8 map,
                          const u8 *rom, u32 romSize);
void RomGbaSceneSetupMapLeaveBg(u8 *ewram, u32 slAddr);
void RomGbaSceneSetupBattleReturnBg(u8 *ewram, u32 slAddr);
void RomGbaSceneSetupContinueBg(u8 *ewram, u32 slAddr);
void RomGbaSceneSetupPetMainBg(u8 *ewram, u32 slAddr);
void RomGbaSceneSetupPetSubmenuBg(u8 *ewram, u32 slAddr);
void RomGbaSceneSetupBootBg(u8 *ewram, u32 slAddr, u8 forcedBlankFlag);
void RomGbaSceneSetupBracketBg(u8 *ewram, u32 slAddr);
void RomGbaSceneSetupTitleBg(u8 *ewram, u32 slAddr);
/* end cprep45 */
/* cprep46 */
void RomGbaSpriteObjSetBlendMode(u8 *ewram, u32 actorAddr, u32 slAddr, u8 eva, u8 modeBits);
void RomGbaSpriteObjSetSemiTransparent(u8 *ewram, u32 actorAddr);
u32  RomGbaOamQueuePush(u8 *iwram, u32 w0, u32 w1, u32 w2, u32 w3);
void RomGbaOamQueueReset(u8 *iwram);
u32  RomGbaIwramSpriteCullPoint(s32 x, s32 y, s32 screenX);
u32  RomGbaIwramSpriteCullSubOamMask(const u8 *subOamTable, u32 maxEntries,
                                    s32 baseX, s32 baseY, s32 screenX,
                                    u8 hflip, u8 vflip);
/* end cprep46 */
/* cprep31d */
struct RomGbaVirusC31dCbs {
    void *ctx;
    void (*dispatch)(void *ctx, u32 fnAddr, u32 actorAddr);
    void (*virus_present)(void *ctx, u32 actorAddr);
    void (*prestep)(void *ctx, u32 actorAddr);
    void (*state_runner)(void *ctx, u32 actorAddr, u32 tableAddr);
    void (*post_update)(void *ctx, u32 actorAddr);
    u32  (*is_time_stopped)(void *ctx);
    u32  (*side_can_use_chip)(void *ctx, u8 side);
    s32  (*battle_timer)(void *ctx);
    u32  (*get_status)(void *ctx, u32 actorAddr);
    void (*set_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    void (*clear_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    u32  (*check_panel)(void *ctx, u8 col, u8 row, u32 want, u32 refuse);
    u32  (*find_move_dir)(void *ctx, u8 col, u8 row, u32 want, u32 refuse,
                          u32 dirListAddr, u8 *outCol, u8 *outRow);
    u32  (*can_move)(void *ctx, u32 actorAddr);
    u32  (*reserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*unreserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*update_panel_from_pos)(void *ctx, u32 actorAddr);
    void (*snap_to_panel)(void *ctx, u32 actorAddr);
    void (*update_occupant)(void *ctx, u32 actorAddr);
    u32  (*anim_status)(void *ctx, u32 actorAddr);
    void (*set_counter_window)(void *ctx, u32 actorAddr, u8 frames);
    u8   (*enemy_player_row)(void *ctx, u32 actorAddr);
    void (*heal_actor)(void *ctx, u32 actorAddr, u16 amount);
    void (*spawn_fx)(void *ctx, u32 actorAddr, u8 fxId);
    void (*play_sfx)(void *ctx, u16 sfxId);
    void (*show_chip_name)(void *ctx, u32 actorAddr, u32 chipId);
    void (*spawn_atk)(void *ctx, u32 spawnerAddr, u32 actorAddr,
                      u8 col, u8 row, u32 dmgWord, u32 param, u32 extra);
}; /* RomGbaVirusC31dCbs */

u32  RomGbaLarkTypeRoutine(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31dCbs *cbs);
void RomGbaLarkUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31dCbs *cbs);
void RomGbaLarkResetHeldChip(u8 *ewram, u32 actorAddr);
u32  RomGbaLarkCheckHeldChip(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31dCbs *cbs);
void RomGbaLarkTryMove(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31dCbs *cbs);
void RomGbaLarkDecision(u8 *ewram, u32 actorAddr, u32 listBaseAddr,
                        const struct RomGbaVirusC31dCbs *cbs);
void RomGbaLarkState7Slide(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31dCbs *cbs);
void RomGbaLarkState8Attack(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31dCbs *cbs);
u32  RomGbaWallaTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31dCbs *cbs);
void RomGbaWallaUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31dCbs *cbs);
void RomGbaWallaResetHeldChip(u8 *ewram, u32 actorAddr);
u32  RomGbaWallaCheckHeldChip(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31dCbs *cbs);
void RomGbaWallaDecision(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31dCbs *cbs);
void RomGbaWallaState7Attack(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31dCbs *cbs);
/* end cprep31d */
/* cprep33c */
u32  RomGbaMetalManTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaMetalManCrackTick(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaMetalManUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
u32  RomGbaMetalManCheckResetFlag6D(u8 *ewram, u32 actorAddr);
void RomGbaMetalManToggleGearLane(u8 *ewram, u32 actorAddr);
void RomGbaMetalManToggleGearSide(u8 *ewram, u32 actorAddr);
void RomGbaMetalManSetupAttackDmg(u8 *ewram, u32 actorAddr, u32 attackOff,
                                  const u8 *rom, u32 romSize);
u32  RomGbaMetalManPickMovePanel(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                 const struct RomGbaNaviBoss2Cbs *cbs);
u32  RomGbaMetalManPickGearRowPanel(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
u32  RomGbaMetalManPickFistTarget(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaMetalManDecision(u8 *ewram, u32 actorAddr, u32 timeStop, u32 gearBlocked,
                            const u8 *rom, u32 romSize, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaMetalManExecMove(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaMetalManExecBlade(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaMetalManExecMissile(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                               const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaMetalManExecMetalFist(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaMetalManExecGearSpawn(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
u32  RomGbaJunkManTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaJunkManClearFlag73(u8 *ewram, u32 actorAddr, u8 expectAction);
void RomGbaJunkManJunkTick(u8 *ewram, u32 actorAddr, u32 battleActive, u32 timeStop,
                           u32 slowFlag, const u8 *rom, u32 romSize,
                           const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaJunkManUpdate(u8 *ewram, u32 actorAddr, u32 battleActive, u32 timeStop,
                         u32 slowFlag, const u8 *rom, u32 romSize,
                         const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaJunkManSetupAttackDmg(u8 *ewram, u32 actorAddr, u32 attackOff,
                                 const u8 *rom, u32 romSize);
void RomGbaJunkManSetMoveDelay(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                               const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaJunkManDecision(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                           const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaJunkManExecMove(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaJunkManExecCubeThrow(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaJunkManExecPoltergeist(u8 *ewram, u32 actorAddr, u32 animStatus,
                                  const struct RomGbaNaviBoss2Cbs *cbs);
u32  RomGbaWoodManTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaWoodManUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaWoodManDecision(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                           const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaWoodManExecJumpSlam(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaWoodManExecWoodTower(u8 *ewram, u32 actorAddr, u32 animStatus,
                                const struct RomGbaNaviBoss2Cbs *cbs);
void RomGbaWoodManExecWoodShot(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                               const struct RomGbaNaviBoss2Cbs *cbs);
/* end cprep33c */
/* cprep33d */
struct RomGbaNaviBoss3Cbs {
    void *ctx;
    void (*dispatch)(void *ctx, u32 targetAddr, u32 actorAddr);
    void (*after_step)(void *ctx, u32 actorAddr);
    void (*navi_prestep)(void *ctx, u32 actorAddr);
    void (*navi_runner)(void *ctx, u32 actorAddr, u32 stateTableAddr);
    void (*collision_present)(void *ctx, u32 actorAddr);
    void (*coll_region_set)(void *ctx, u32 actorAddr, u32 a1, u32 a2, u32 a3);
    u32  (*rng)(void *ctx);
    u32  (*get_status)(void *ctx, u32 actorAddr);
    void (*set_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    void (*clear_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    u32  (*can_move)(void *ctx, u32 actorAddr);
    s32  (*facing_dir)(void *ctx, u32 actorAddr);
    void (*enemy_player_panel)(void *ctx, u32 actorAddr, u8 *outCol, u8 *outRow);
    u32  (*pick_move_panel)(void *ctx, u32 pickerAddr, u32 actorAddr, u8 *outCol, u8 *outRow);
    u32  (*reserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*unreserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*snap_to_panel)(void *ctx, u32 actorAddr);
    void (*update_occupant)(void *ctx, u32 actorAddr);
    void (*hide_collision)(void *ctx, u32 actorAddr);
    void (*show_collision)(void *ctx, u32 actorAddr, u32 mode);
    u32  (*anim_status)(void *ctx, u32 actorAddr);
    void (*set_counter_window)(void *ctx, u32 actorAddr, u8 frames);
    void (*spawn_fx)(void *ctx, u32 actorAddr, u8 fxId);
    void (*play_sfx)(void *ctx, u16 sfxId);
    u32  (*spawn_obj)(void *ctx, u32 spawnerAddr, u32 actorAddr,
                      u32 a0, u32 a1, u32 a2, u32 a3, u32 a4);
}; /* RomGbaNaviBoss3Cbs */

u32  RomGbaTopManTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss3Cbs *cbs);
void RomGbaTopManUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss3Cbs *cbs);
void RomGbaTopManState3Flinch(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss3Cbs *cbs);
void RomGbaTopManDecision(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss3Cbs *cbs);
void RomGbaTopManSetSpinVelocity(u8 *ewram, u32 actorAddr, u32 mode, u32 speedRow,
                                  const struct RomGbaNaviBoss3Cbs *cbs);
void RomGbaTopManBounceBounds(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss3Cbs *cbs);
u32  RomGbaTopManCheckPastRightEdge(const u8 *ewram, u32 actorAddr);
void RomGbaTopManState7Wait(u8 *ewram, u32 actorAddr);
void RomGbaTopManState8Teleport(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                const struct RomGbaNaviBoss3Cbs *cbs);
void RomGbaTopManState9SpinDash(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                const struct RomGbaNaviBoss3Cbs *cbs);
void RomGbaTopManState10MiniTops(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss3Cbs *cbs);
void RomGbaTopManState11AirDropCrush(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                     const struct RomGbaNaviBoss3Cbs *cbs);
u32  RomGbaSparkManTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss3Cbs *cbs);
void RomGbaSparkManUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss3Cbs *cbs);
void RomGbaSparkManState6To7(u8 *ewram, u32 actorAddr);
void RomGbaSparkManReserveMovePanel(u8 *ewram, u32 actorAddr, u8 col, u8 row,
                                    const struct RomGbaNaviBoss3Cbs *cbs);
void RomGbaSparkManChooseNext(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                              const struct RomGbaNaviBoss3Cbs *cbs);
void RomGbaSparkManState7HideAndPick(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                     const struct RomGbaNaviBoss3Cbs *cbs);
void RomGbaSparkManState8Teleport(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                  const struct RomGbaNaviBoss3Cbs *cbs);
void RomGbaSparkManState9SparkWave(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                   const struct RomGbaNaviBoss3Cbs *cbs);
void RomGbaSparkManState10SparkArm(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                   const struct RomGbaNaviBoss3Cbs *cbs);
void RomGbaSparkManState11FlashBolt(u8 *ewram, u32 actorAddr, u32 timeStop,
                                    const u8 *rom, u32 romSize,
                                    const struct RomGbaNaviBoss3Cbs *cbs);
/* end cprep33d */
/* cprep33f */
struct RomGbaNaviBoss5Cbs {
    void *ctx;
    void (*dispatch)(void *ctx, u32 targetAddr, u32 actorAddr);
    void (*after_step)(void *ctx, u32 actorAddr);
    u32  (*sprite_init)(void *ctx, u32 actorAddr, u8 a0, u8 a1, u8 a2, u8 pal);
    void (*delete_obj)(void *ctx, u32 actorAddr);
    void (*coll_init)(void *ctx, u32 actorAddr, u32 a1, u32 a2, u32 a3);
    void (*navi_prestep)(void *ctx, u32 actorAddr);
    void (*navi_runner)(void *ctx, u32 actorAddr, u32 stateTableAddr);
    void (*collision_present)(void *ctx, u32 actorAddr);
    void (*coll_region_set)(void *ctx, u32 actorAddr, u32 a1, u32 a2, u32 a3);
    void (*generic_state)(void *ctx, u32 fnAddr, u32 actorAddr);
    void (*set_palette)(void *ctx, u32 actorAddr, u8 pal);
    u32  (*rng)(void *ctx);
    u32  (*get_status)(void *ctx, u32 actorAddr);
    void (*set_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    void (*clear_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    u32  (*can_move)(void *ctx, u32 actorAddr);
    s32  (*facing_dir)(void *ctx, u32 actorAddr);
    void (*enemy_player_panel)(void *ctx, u32 actorAddr, u8 *outCol, u8 *outRow);
    u32  (*has_enemy_at)(void *ctx, u32 actorAddr, u8 col, u8 row);
    u32  (*check_counter_trigger)(void *ctx, u32 actorAddr);
    u32  (*panel_check)(void *ctx, u32 actorAddr, u8 col, u8 row, u32 r2, u32 r3);
    u32  (*pick_move_panel)(void *ctx, u32 pickerAddr, u32 actorAddr, u8 *outCol, u8 *outRow);
    u32  (*reserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*unreserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*snap_to_panel)(void *ctx, u32 actorAddr);
    void (*update_panel_from_pos)(void *ctx, u32 actorAddr);
    void (*update_occupant)(void *ctx, u32 actorAddr);
    void (*hide_collision)(void *ctx, u32 actorAddr);
    void (*show_collision)(void *ctx, u32 actorAddr, u32 mode);
    void (*highlight_panel)(void *ctx, u8 col, u8 row);
    u32  (*anim_status)(void *ctx, u32 actorAddr);
    void (*set_counter_window)(void *ctx, u32 actorAddr, u8 frames);
    u32  (*battle_blocked)(void *ctx);
    u32  (*time_stop)(void *ctx);
    void (*heal_actor)(void *ctx, u32 actorAddr, u16 amount);
    void (*spawn_fx)(void *ctx, u32 actorAddr, u8 fxId);
    void (*play_sfx)(void *ctx, u16 sfxId);
    u32  (*spawn_obj)(void *ctx, u32 spawnerAddr, u32 actorAddr,
                      u32 a0, u32 a1, u32 a2, u32 a3, u32 a4);
}; /* RomGbaNaviBoss5Cbs */

u32  RomGbaKendoManTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                               const struct RomGbaNaviBoss5Cbs *cbs);
void RomGbaKendoManInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                        const struct RomGbaNaviBoss5Cbs *cbs);
void RomGbaKendoManUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                          const struct RomGbaNaviBoss5Cbs *cbs);
void RomGbaKendoManState3Flinch(u8 *ewram, u32 actorAddr,
                                const struct RomGbaNaviBoss5Cbs *cbs);
void RomGbaKendoManState5Cleanup(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviBoss5Cbs *cbs);
u32  RomGbaKendoManCheckPanel(const u8 *ewram, u32 actorAddr, u8 col, u8 row,
                              u8 useOwnSide, const struct RomGbaNaviBoss5Cbs *cbs);
void RomGbaKendoManChooseSlide(u8 *ewram, u32 actorAddr,
                               const struct RomGbaNaviBoss5Cbs *cbs);
void RomGbaKendoManDecision(u8 *ewram, u32 actorAddr,
                            const struct RomGbaNaviBoss5Cbs *cbs);
void RomGbaKendoManState7Wait(u8 *ewram, u32 actorAddr);
void RomGbaKendoManState8Teleport(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                                  const struct RomGbaNaviBoss5Cbs *cbs);
void RomGbaKendoManState10DashSlide(u8 *ewram, u32 actorAddr,
                                    const struct RomGbaNaviBoss5Cbs *cbs);
void RomGbaKendoManState9CounterSlash(u8 *ewram, u32 actorAddr,
                                      const struct RomGbaNaviBoss5Cbs *cbs);
void RomGbaKendoManState11MenStrike(u8 *ewram, u32 actorAddr,
                                    const struct RomGbaNaviBoss5Cbs *cbs);
void RomGbaKendoManState12KoteCharge(u8 *ewram, u32 actorAddr,
                                     const struct RomGbaNaviBoss5Cbs *cbs);
void RomGbaKendoManState13KendoMasters(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                                       const struct RomGbaNaviBoss5Cbs *cbs);
u32  RomGbaVideoManTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                               const struct RomGbaNaviBoss5Cbs *cbs);
void RomGbaVideoManInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                        const struct RomGbaNaviBoss5Cbs *cbs);
void RomGbaVideoManUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                          const struct RomGbaNaviBoss5Cbs *cbs);
void RomGbaVideoManState3Flinch(u8 *ewram, u32 actorAddr,
                                const struct RomGbaNaviBoss5Cbs *cbs);
void RomGbaVideoManReelTick(u8 *ewram, u32 actorAddr,
                            const struct RomGbaNaviBoss5Cbs *cbs);
void RomGbaVideoManRewindHealTick(u8 *ewram, u32 actorAddr,
                                  const struct RomGbaNaviBoss5Cbs *cbs);
void RomGbaVideoManDecision(u8 *ewram, u32 actorAddr,
                            const struct RomGbaNaviBoss5Cbs *cbs);
void RomGbaVideoManState7Wait(u8 *ewram, u32 actorAddr);
void RomGbaVideoManState8Teleport(u8 *ewram, u32 actorAddr,
                                  const struct RomGbaNaviBoss5Cbs *cbs);
void RomGbaVideoManPickLaserTarget(u32 rng0, u32 rng1, u8 pCol, u8 pRow,
                                   u8 *outCol, u8 *outRow);
void RomGbaVideoManState9VideoLaser(u8 *ewram, u32 actorAddr,
                                    const struct RomGbaNaviBoss5Cbs *cbs);
void RomGbaVideoManState10_11TapeMode(u8 *ewram, u32 actorAddr,
                                      const struct RomGbaNaviBoss5Cbs *cbs);
void RomGbaVideoManState12VideoTape(u8 *ewram, u32 actorAddr,
                                    const struct RomGbaNaviBoss5Cbs *cbs);
/* end cprep33f */
/* cprep33g */
struct RomGbaNaviBoss6Cbs {
    void *ctx;
    void (*dispatch)(void *ctx, u32 targetAddr, u32 actorAddr);
    void (*after_step)(void *ctx, u32 actorAddr);
    u32  (*sprite_init)(void *ctx, u32 actorAddr, u8 a0, u8 a1, u8 a2, u8 pal);
    void (*delete_obj)(void *ctx, u32 actorAddr);
    void (*coll_init)(void *ctx, u32 actorAddr, u32 a1, u32 a2, u32 a3);
    void (*navi_prestep)(void *ctx, u32 actorAddr);
    void (*alt_prestep)(void *ctx, u32 actorAddr);
    void (*navi_runner)(void *ctx, u32 actorAddr, u32 stateTableAddr);
    void (*collision_present)(void *ctx, u32 actorAddr);
    void (*coll_region_set)(void *ctx, u32 actorAddr, u32 a1, u32 a2, u32 a3);
    void (*generic_state)(void *ctx, u32 fnAddr, u32 actorAddr);
    void (*set_flash_color)(void *ctx, u32 actorAddr, u16 rgb555);
    u32  (*rng)(void *ctx);
    u32  (*get_status)(void *ctx, u32 actorAddr);
    void (*set_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    void (*clear_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    u32  (*can_move)(void *ctx, u32 actorAddr);
    s32  (*facing_dir)(void *ctx, u32 actorAddr);
    void (*enemy_player_panel)(void *ctx, u32 actorAddr, u8 *outCol, u8 *outRow);
    u32  (*check_player_flag)(void *ctx, u32 actorAddr, u32 mask);
    u32  (*test_event_flag)(void *ctx, u8 bank, u8 bit);
    u32  (*panel_count)(void *ctx, u8 panelType, u8 side);
    u32  (*pick_move_panel)(void *ctx, u32 pickerAddr, u32 actorAddr, u8 *outCol, u8 *outRow);
    u32  (*reserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*unreserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*snap_to_panel)(void *ctx, u32 actorAddr);
    void (*update_occupant)(void *ctx, u32 actorAddr);
    void (*hide_collision)(void *ctx, u32 actorAddr);
    void (*show_collision)(void *ctx, u32 actorAddr, u32 mode);
    void (*set_counter_window)(void *ctx, u32 actorAddr, u8 frames);
    u32  (*battle_blocked)(void *ctx);
    u32  (*time_stop)(void *ctx);
    void (*heal_actor)(void *ctx, u32 actorAddr, u16 amount);
    void (*camera_shake)(void *ctx, u8 mode, u8 dur);
    void (*spawn_fx)(void *ctx, u32 actorAddr, u8 fxId);
    void (*play_sfx)(void *ctx, u16 sfxId);
    u32  (*spawn_obj)(void *ctx, u32 spawnerAddr, u32 actorAddr,
                      u32 a0, u32 a1, u32 a2, u32 a3, u32 a4);
}; /* RomGbaNaviBoss6Cbs */

u32  RomGbaShadeManTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                               const struct RomGbaNaviBoss6Cbs *cbs);
void RomGbaShadeManInit(u8 *ewram, u32 actorAddr,
                        const struct RomGbaNaviBoss6Cbs *cbs);
void RomGbaShadeManUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                          const struct RomGbaNaviBoss6Cbs *cbs);
void RomGbaShadeManState3Flinch(u8 *ewram, u32 actorAddr,
                                const struct RomGbaNaviBoss6Cbs *cbs);
void RomGbaShadeManState5Cleanup(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviBoss6Cbs *cbs);
void RomGbaShadeManDarkDrainCheck(u8 *ewram, u32 actorAddr,
                                  const struct RomGbaNaviBoss6Cbs *cbs);
void RomGbaShadeManHitReactCheck(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviBoss6Cbs *cbs);
void RomGbaShadeManSetBatVelocity(u8 *ewram, u32 actorAddr, u8 packedPanel, u8 flyOut);
void RomGbaShadeManDecision(u8 *ewram, u32 actorAddr,
                            const struct RomGbaNaviBoss6Cbs *cbs);
void RomGbaShadeManState8Wait(u8 *ewram, u32 actorAddr);
void RomGbaShadeManState7Teleport(u8 *ewram, u32 actorAddr,
                                  const struct RomGbaNaviBoss6Cbs *cbs);
void RomGbaShadeManState9ClawWave(u8 *ewram, u32 actorAddr,
                                  const struct RomGbaNaviBoss6Cbs *cbs);
void RomGbaShadeManState10BatAttack(u8 *ewram, u32 actorAddr,
                                    const struct RomGbaNaviBoss6Cbs *cbs);
void RomGbaShadeManState11Vanish(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviBoss6Cbs *cbs);
void RomGbaShadeManState12BatSwarm(u8 *ewram, u32 actorAddr,
                                   const struct RomGbaNaviBoss6Cbs *cbs);
u32  RomGbaLaserManTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                               const struct RomGbaNaviBoss6Cbs *cbs);
void RomGbaLaserManInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                        const struct RomGbaNaviBoss6Cbs *cbs);
void RomGbaLaserManUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                          const struct RomGbaNaviBoss6Cbs *cbs);
u32  RomGbaLaserManValidateChargeFx(const u8 *ewram, u32 objAddr);
void RomGbaLaserManState5Cleanup(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviBoss6Cbs *cbs);
void RomGbaLaserManPanelHealTick(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviBoss6Cbs *cbs);
void RomGbaLaserManSkyBeamTick(u8 *ewram, u32 actorAddr,
                               const struct RomGbaNaviBoss6Cbs *cbs);
void RomGbaLaserManDecision(u8 *ewram, u32 actorAddr,
                            const struct RomGbaNaviBoss6Cbs *cbs);
void RomGbaLaserManState7Wait(u8 *ewram, u32 actorAddr);
void RomGbaLaserManState8Teleport(u8 *ewram, u32 actorAddr,
                                  const struct RomGbaNaviBoss6Cbs *cbs);
void RomGbaLaserManState9LaserBeam(u8 *ewram, u32 actorAddr,
                                   const struct RomGbaNaviBoss6Cbs *cbs);
void RomGbaLaserManState10DarkHole(u8 *ewram, u32 actorAddr,
                                   const struct RomGbaNaviBoss6Cbs *cbs);
void RomGbaLaserManState11StatusBeam(u8 *ewram, u32 actorAddr,
                                     const struct RomGbaNaviBoss6Cbs *cbs);
void RomGbaLaserManState12SkyLaserCharge(u8 *ewram, u32 actorAddr,
                                         const struct RomGbaNaviBoss6Cbs *cbs);
/* end cprep33g */
/* cprep33h */
struct RomGbaNaviBassCbs {
    void *ctx;
    void (*dispatch)(void *ctx, u32 targetAddr, u32 actorAddr);
    void (*after_step)(void *ctx, u32 actorAddr);
    u32  (*sprite_init)(void *ctx, u32 actorAddr, u8 a0, u8 a1, u8 a2, u8 pal);
    void (*delete_obj)(void *ctx, u32 actorAddr);
    void (*coll_init)(void *ctx, u32 actorAddr, u32 a1, u32 a2, u32 a3);
    void (*navi_prestep)(void *ctx, u32 actorAddr);
    void (*navi_runner)(void *ctx, u32 actorAddr, u32 stateTableAddr);
    void (*collision_present)(void *ctx, u32 actorAddr);
    void (*generic_state)(void *ctx, u32 fnAddr, u32 actorAddr);
    void (*set_event_flag)(void *ctx, u8 bank, u8 bit);
    void (*set_flip)(void *ctx, u32 objAddr, u32 flip);
    u32  (*rng)(void *ctx);
    u32  (*get_status)(void *ctx, u32 actorAddr);
    void (*set_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    void (*clear_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    u32  (*can_move)(void *ctx, u32 actorAddr);
    u32  (*panel_flags)(void *ctx, u8 col, u8 row);
    void (*crack_panel)(void *ctx, u8 col, u8 row);
    u32  (*pick_move_panel)(void *ctx, u32 pickerAddr, u32 actorAddr, u8 *outCol, u8 *outRow);
    u32  (*reserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*unreserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*snap_to_panel)(void *ctx, u32 actorAddr);
    void (*update_occupant)(void *ctx, u32 actorAddr);
    void (*hide_collision)(void *ctx, u32 actorAddr);
    void (*show_collision)(void *ctx, u32 actorAddr, u32 mode);
    void (*barrier_set)(void *ctx, u32 actorAddr, u8 kind);
    u32  (*anim_status)(void *ctx, u32 actorAddr);
    void (*set_counter_window)(void *ctx, u32 actorAddr, u8 frames);
    u32  (*time_stop)(void *ctx);
    void (*spawn_fx)(void *ctx, u32 actorAddr, u8 fxId);
    void (*play_sfx)(void *ctx, u16 sfxId);
    u32  (*spawn_obj)(void *ctx, u32 spawnerAddr, u32 actorAddr,
                      u32 a0, u32 a1, u32 a2, u32 a3, u32 a4);
}; /* RomGbaNaviBassCbs */

u32  RomGbaBassTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                           const struct RomGbaNaviBassCbs *cbs);
void RomGbaBassInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                    const struct RomGbaNaviBassCbs *cbs);
void RomGbaBassUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                      const struct RomGbaNaviBassCbs *cbs);
void RomGbaBassDefeatedSetFlag(const u8 *ewram, u32 actorAddr,
                               const struct RomGbaNaviBassCbs *cbs);
void RomGbaBassState3Flinch(u8 *ewram, u32 actorAddr,
                            const struct RomGbaNaviBassCbs *cbs);
u32  RomGbaBassEaseStep(u16 totalFrames, u16 curTimer);
void RomGbaBassRakeCooldownTick(u8 *ewram, u32 actorAddr);
void RomGbaBassCrackPlayerCols(const struct RomGbaNaviBassCbs *cbs);
void RomGbaBassAuraTick(u8 *ewram, u32 actorAddr,
                        const struct RomGbaNaviBassCbs *cbs);
void RomGbaBassSyncFlips(const u8 *ewram, u32 actorAddr,
                         const struct RomGbaNaviBassCbs *cbs);
void RomGbaBassDecision(u8 *ewram, u32 actorAddr,
                        const struct RomGbaNaviBassCbs *cbs);
void RomGbaBassState7Wait(u8 *ewram, u32 actorAddr);
void RomGbaBassDashStart(u8 *ewram, u32 actorAddr,
                         const struct RomGbaNaviBassCbs *cbs);
void RomGbaBassState8Teleport(u8 *ewram, u32 actorAddr,
                              const struct RomGbaNaviBassCbs *cbs);
void RomGbaBassFireBusterRakeShot(u8 *ewram, u32 actorAddr,
                                  const struct RomGbaNaviBassCbs *cbs);
void RomGbaBassState9BusterRake(u8 *ewram, u32 actorAddr,
                                const struct RomGbaNaviBassCbs *cbs);
void RomGbaBassFireDarknessOverload(const u8 *ewram, u32 actorAddr, u32 waveIdx,
                                    const struct RomGbaNaviBassCbs *cbs);
void RomGbaBassState10DarknessOverload(u8 *ewram, u32 actorAddr,
                                       const struct RomGbaNaviBassCbs *cbs);
void RomGbaBassSpawnDarkArmSlash(const u8 *ewram, u32 actorAddr, u32 sideIdx, u32 wide,
                                 const struct RomGbaNaviBassCbs *cbs);
void RomGbaBassState11VanishingWorld(u8 *ewram, u32 actorAddr,
                                     const struct RomGbaNaviBassCbs *cbs);
void RomGbaBassState12DarkArmBlade(u8 *ewram, u32 actorAddr,
                                    const struct RomGbaNaviBassCbs *cbs);
/* end cprep33h */

/* cprep47 */
enum RomGbaSceneId {
    ROM_SCENE_UNKNOWN = 0,
    ROM_SCENE_OVERWORLD = 1,
    ROM_SCENE_BATTLE = 2,
    ROM_SCENE_PET_MAIN = 3,
    ROM_SCENE_JACK_IN = 4,
    ROM_SCENE_CONTINUE = 5,
    ROM_SCENE_BOOT = 6,
    ROM_SCENE_TITLE = 7,
    ROM_SCENE_PET_SUBMENU = 8,
    ROM_SCENE_BRACKET = 9
};

enum RomGbaDepthRole {
    ROM_DEPTH_ROLE_OFF = 0,
    ROM_DEPTH_ROLE_HUD = 1,
    ROM_DEPTH_ROLE_FG_OVERLAY = 2,
    ROM_DEPTH_ROLE_MID_FLOOR = 3,
    ROM_DEPTH_ROLE_BACKDROP = 4
};

struct RomGbaSceneDepth {
    u8 sceneId;     /* enum RomGbaSceneId */
    u8 flags;       /* bit 0: stereo enabled */
    u8 bgRole[4];   /* enum RomGbaDepthRole per BG0..BG3 */
    u8 bgDepth[4];  /* 0 = screen plane, 1..4 = further back */
    u8 objDepth[4]; /* relative depth per OAM priority 0..3 */
}; /* RomGbaSceneDepth */

u8 RomGbaSceneDepthClassify(const u8 *ewram, struct RomGbaSceneDepth *out);
/* end cprep47 */

/* cprep31e */
struct RomGbaVirusC31eCbs {
    void *ctx;
    void (*dispatch)(void *ctx, u32 fnAddr, u32 actorAddr);
    void (*virus_present)(void *ctx, u32 actorAddr);
    void (*prestep)(void *ctx, u32 actorAddr);
    void (*state_runner)(void *ctx, u32 actorAddr, u32 tableAddr);
    void (*post_update)(void *ctx, u32 actorAddr);
    u32  (*rng)(void *ctx);
    u32  (*is_time_stopped)(void *ctx);
    u32  (*side_can_use_chip)(void *ctx, u8 side);
    s32  (*battle_timer)(void *ctx);
    u32  (*get_status)(void *ctx, u32 actorAddr);
    void (*set_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    void (*clear_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    u32  (*can_move)(void *ctx, u32 actorAddr);
    s32  (*facing_dir)(void *ctx, u32 actorAddr);
    u32  (*reserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*unreserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*snap_to_panel)(void *ctx, u32 actorAddr);
    u32  (*anim_status)(void *ctx, u32 actorAddr);
    void (*set_counter_window)(void *ctx, u32 actorAddr, u8 frames);
    void (*play_sfx)(void *ctx, u16 sfxId);
    void (*spawn_atk)(void *ctx, u32 spawnerAddr, u32 actorAddr,
                      u8 col, u8 row, u32 dmgWord, u32 param, u32 extra);
}; /* RomGbaVirusC31eCbs */

u32  RomGbaGaiaTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31eCbs *cbs);
void RomGbaGaiaUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31eCbs *cbs);
void RomGbaGaiaState2Death(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31eCbs *cbs);
void RomGbaGaiaResetHeldChip(u8 *ewram, u32 actorAddr);
u32  RomGbaGaiaCheckHeldChip(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31eCbs *cbs);
void RomGbaGaiaDecision(u8 *ewram, u32 actorAddr, u32 battleStateAddr,
                        const struct RomGbaVirusC31eCbs *cbs);
void RomGbaGaiaState7Wait(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                          const struct RomGbaVirusC31eCbs *cbs);
void RomGbaGaiaState8Attack(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                            const struct RomGbaVirusC31eCbs *cbs);
u32  RomGbaKilbyTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31eCbs *cbs);
void RomGbaKilbyUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31eCbs *cbs);
void RomGbaKilbyRollMoveCount(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                              const struct RomGbaVirusC31eCbs *cbs);
void RomGbaKilbyDecision(u8 *ewram, u32 actorAddr, u32 battleStateAddr,
                         const struct RomGbaVirusC31eCbs *cbs);
void RomGbaKilbyDecelStep(u8 *ewram, u32 actorAddr);
void RomGbaKilbyState7Wait(u8 *ewram, u32 actorAddr);
void RomGbaKilbyState8Slide(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                            const struct RomGbaVirusC31eCbs *cbs);
void RomGbaKilbyState9Attack(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                             const struct RomGbaVirusC31eCbs *cbs);
u32  RomGbaWeatherTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31eCbs *cbs);
void RomGbaWeatherUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31eCbs *cbs);
void RomGbaWeatherDecision(u8 *ewram, u32 actorAddr, u32 battleStateAddr,
                           const struct RomGbaVirusC31eCbs *cbs);
void RomGbaWeatherState7Ascend(u8 *ewram, u32 actorAddr, const struct RomGbaVirusC31eCbs *cbs);
void RomGbaWeatherState8Descend(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                const struct RomGbaVirusC31eCbs *cbs);
void RomGbaWeatherState9Attack(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                               const struct RomGbaVirusC31eCbs *cbs);
/* end cprep31e */

/* cprep33e */
struct RomGbaNaviBoss4Cbs {
    void *ctx;
    void (*dispatch)(void *ctx, u32 targetAddr, u32 actorAddr);
    void (*after_step)(void *ctx, u32 actorAddr);
    void (*navi_prestep)(void *ctx, u32 actorAddr);
    void (*navi_runner)(void *ctx, u32 actorAddr, u32 stateTableAddr);
    void (*collision_present)(void *ctx, u32 actorAddr);
    void (*coll_region_set)(void *ctx, u32 actorAddr, u32 a1, u32 a2, u32 a3);
    u32  (*rng)(void *ctx);
    u32  (*get_status)(void *ctx, u32 actorAddr);
    void (*set_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    void (*clear_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    u32  (*can_move)(void *ctx, u32 actorAddr);
    s32  (*facing_dir)(void *ctx, u32 actorAddr);
    u32  (*check_panel)(void *ctx, u8 col, u8 row, u32 want, u32 refuse);
    u32  (*pick_move_panel)(void *ctx, u32 pickerAddr, u32 actorAddr, u8 *outCol, u8 *outRow);
    u32  (*reserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*unreserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*snap_to_panel)(void *ctx, u32 actorAddr);
    void (*update_occupant)(void *ctx, u32 actorAddr);
    u32  (*anim_status)(void *ctx, u32 actorAddr);
    void (*set_counter_window)(void *ctx, u32 actorAddr, u8 frames);
    void (*play_sfx)(void *ctx, u16 sfxId);
    u32  (*spawn_obj)(void *ctx, u32 spawnerAddr, u32 actorAddr,
                      u32 a0, u32 a1, u32 a2, u32 a3, u32 a4);
}; /* RomGbaNaviBoss4Cbs */

u32  RomGbaBurnerManTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss4Cbs *cbs);
void RomGbaBurnerManSpawnFlame(u8 *ewram, u32 actorAddr, u32 flameIdx, u32 slotOff,
                               const u8 *rom, u32 romSize, const struct RomGbaNaviBoss4Cbs *cbs);
void RomGbaBurnerManFlameTick(u8 *ewram, u32 actorAddr, u32 slotOff, u32 timeStop,
                              const u8 *rom, u32 romSize, const struct RomGbaNaviBoss4Cbs *cbs);
void RomGbaBurnerManUpdate(u8 *ewram, u32 actorAddr, u32 timeStop, const u8 *rom, u32 romSize,
                           const struct RomGbaNaviBoss4Cbs *cbs);
void RomGbaBurnerManState0Appear(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss4Cbs *cbs);
void RomGbaBurnerManState3Flinch(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss4Cbs *cbs);
void RomGbaBurnerManDecision(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss4Cbs *cbs);
void RomGbaBurnerManState7Wait(u8 *ewram, u32 actorAddr);
void RomGbaBurnerManState8Teleport(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                   const struct RomGbaNaviBoss4Cbs *cbs);
void RomGbaBurnerManState9Flamethrower(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                       const struct RomGbaNaviBoss4Cbs *cbs);
void RomGbaBurnerManState10Dash(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                const struct RomGbaNaviBoss4Cbs *cbs);
u32  RomGbaColdManTypeRoutine(const u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss4Cbs *cbs);
void RomGbaColdManUpdate(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss4Cbs *cbs);
void RomGbaColdManResetCollision(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss4Cbs *cbs);
u32  RomGbaColdManPackCubePanels(u32 patternIdx, const struct RomGbaNaviBoss4Cbs *cbs);
void RomGbaColdManDecision(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss4Cbs *cbs);
void RomGbaColdManState7Wait(u8 *ewram, u32 actorAddr);
void RomGbaColdManState8Teleport(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                 const struct RomGbaNaviBoss4Cbs *cbs);
void RomGbaColdManState9JumpSlam(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss4Cbs *cbs);
void RomGbaColdManState10IceBreath(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                   const struct RomGbaNaviBoss4Cbs *cbs);
void RomGbaColdManState11SpawnIceCubes(u8 *ewram, u32 actorAddr, const u8 *rom, u32 romSize,
                                       const struct RomGbaNaviBoss4Cbs *cbs);
void RomGbaColdManState12KickIceCube(u8 *ewram, u32 actorAddr, const struct RomGbaNaviBoss4Cbs *cbs);
/* end cprep33e */
/* cprep48 */
u32 RomGbaMsOp04_JumpIfFlagRangeAllSet(const u8 *code, const u8 *ewram, u32 flagsBaseAddr, u32 *ioPc);
u32 RomGbaMsOp06_JumpIfFlagRangeNotAllSet(const u8 *code, const u8 *ewram, u32 flagsBaseAddr, u32 *ioPc);
u32 RomGbaMsOp1E_SetFlagRange(const u8 *code, u8 *ewram, u32 flagsBaseAddr, u32 *ioPc);
u32 RomGbaMsOp1F_ClearFlagRange(const u8 *code, u8 *ewram, u32 flagsBaseAddr, u32 *ioPc);
u32 RomGbaMsOp20_SetFlagList(const u8 *code, u8 *ewram, u32 flagsBaseAddr,
                             const struct RomMapScriptMemView *mem, u32 *ioPc);
u32 RomGbaMsOp21_ClearFlagList(const u8 *code, u8 *ewram, u32 flagsBaseAddr,
                               const struct RomMapScriptMemView *mem, u32 *ioPc);
/* end cprep48 */
/* cprep31f */
struct RomGbaVirusC31fCbs {
    void *ctx;
    void (*dispatch)(void *ctx, u32 targetAddr, u32 actorAddr);
    void (*virus_present)(void *ctx, u32 actorAddr);
    u32  (*sprite_init)(void *ctx, u32 actorAddr, u8 a0, u8 a1, u8 a2, u8 pal);
    void (*delete_obj)(void *ctx, u32 actorAddr);
    void (*coll_init)(void *ctx, u32 actorAddr, u32 a1, u32 a2, u32 a3);
    void (*prestep)(void *ctx, u32 actorAddr);
    void (*state_runner)(void *ctx, u32 actorAddr, u32 stateTableAddr);
    void (*collision_present)(void *ctx, u32 actorAddr);
    u32  (*rng)(void *ctx);
    u32  (*get_status)(void *ctx, u32 actorAddr);
    void (*set_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    void (*clear_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    u32  (*can_move)(void *ctx, u32 actorAddr);
    u32  (*can_move_third)(void *ctx, u32 actorAddr);
    s32  (*facing_dir)(void *ctx, u32 actorAddr);
    void (*enemy_player_panel)(void *ctx, u32 actorAddr, u8 *outCol, u8 *outRow);
    u32  (*panel_check)(void *ctx, u32 actorAddr, u8 col, u8 row, u32 r2, u32 r3);
    u32  (*pick_move_panel)(void *ctx, u32 pickerAddr, u32 actorAddr, u8 *outCol, u8 *outRow);
    u32  (*reserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*unreserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*snap_to_panel)(void *ctx, u32 actorAddr);
    void (*set_counter_window)(void *ctx, u32 actorAddr, u8 frames);
    u32  (*time_stop)(void *ctx);
    void (*heal_actor)(void *ctx, u32 actorAddr, u16 amount);
    void (*play_sfx)(void *ctx, u16 sfxId);
    u32  (*spawn_atk)(void *ctx, u32 spawnerAddr, u32 actorAddr,
                      u32 a0, u32 a1, u32 a2, u32 a3, u32 a4);
}; /* RomGbaVirusC31fCbs */

u32  RomGbaMagTectTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                              const struct RomGbaVirusC31fCbs *cbs);
void RomGbaMagTectInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                       const struct RomGbaVirusC31fCbs *cbs);
void RomGbaMagTectShake(u8 *ewram, u32 actorAddr,
                        const struct RomGbaVirusC31fCbs *cbs);
void RomGbaMagTectUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                         const struct RomGbaVirusC31fCbs *cbs);
void RomGbaMagTectDecision(u8 *ewram, u32 actorAddr, u32 objListAddr,
                           const struct RomGbaVirusC31fCbs *cbs);
void RomGbaMagTectState7Wait(u8 *ewram, u32 actorAddr,
                             const struct RomGbaVirusC31fCbs *cbs);
void RomGbaMagTectState8Slide(u8 *ewram, u32 actorAddr,
                              const struct RomGbaVirusC31fCbs *cbs);
void RomGbaMagTectState9MagnetAttack(u8 *ewram, u32 actorAddr,
                                     const struct RomGbaVirusC31fCbs *cbs);
u32  RomGbaElemperorTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                                const struct RomGbaVirusC31fCbs *cbs);
void RomGbaElemperorInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                         const struct RomGbaVirusC31fCbs *cbs);
void RomGbaElemperorHealTick(u8 *ewram, u32 actorAddr,
                             const struct RomGbaVirusC31fCbs *cbs);
void RomGbaElemperorUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                           const struct RomGbaVirusC31fCbs *cbs);
u32  RomGbaElemperorDetectPanelElem(u32 panelFlags);
void RomGbaElemperorDecision(u8 *ewram, u32 actorAddr, u32 objListAddr);
void RomGbaElemperorState7Wait(u8 *ewram, u32 actorAddr, u32 curPanelFlags);
void RomGbaElemperorState8Attack(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaVirusC31fCbs *cbs);
void RomGbaElemperorState9FormChange(u8 *ewram, u32 actorAddr,
                                     const struct RomGbaVirusC31fCbs *cbs);
u32  RomGbaCirKillTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                              const struct RomGbaVirusC31fCbs *cbs);
void RomGbaCirKillInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                       const struct RomGbaVirusC31fCbs *cbs);
void RomGbaCirKillUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                         const struct RomGbaVirusC31fCbs *cbs);
u32  RomGbaCirKillCountActiveShots(const u8 *ewram, u32 objListAddr);
void RomGbaCirKillShootTick(u8 *ewram, u32 actorAddr, u32 objListAddr,
                            const struct RomGbaVirusC31fCbs *cbs);
void RomGbaCirKillDecision(u8 *ewram, u32 actorAddr, u32 objListAddr,
                           const struct RomGbaVirusC31fCbs *cbs);
void RomGbaCirKillState7Slide(u8 *ewram, u32 actorAddr, u32 objListAddr,
                              const struct RomGbaVirusC31fCbs *cbs);
/* end cprep31f */
/* cprep33i */
struct RomGbaNaviGenericCbs {
    void *ctx;
    void (*dispatch)(void *ctx, u32 targetAddr, u32 actorAddr);
    void (*after_step)(void *ctx, u32 actorAddr);
    u32  (*sprite_init)(void *ctx, u32 actorAddr, u8 a0, u8 a1, u8 a2, u8 pal);
    void (*delete_obj)(void *ctx, u32 actorAddr);
    void (*coll_init)(void *ctx, u32 actorAddr, u32 a1, u32 a2, u32 a3);
    void (*set_navi_byte)(void *ctx, u32 actorAddr, u8 field, u8 val);
    void (*navi_prestep)(void *ctx, u32 actorAddr);
    void (*navi_runner)(void *ctx, u32 actorAddr, u32 stateTableAddr);
    void (*collision_present)(void *ctx, u32 actorAddr);
    void (*generic_state)(void *ctx, u32 fnAddr, u32 actorAddr);
    void (*use_held_chip)(void *ctx, u32 actorAddr, u32 fnAddr);
    u32  (*rng)(void *ctx);
    u32  (*get_status)(void *ctx, u32 actorAddr);
    void (*set_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    void (*clear_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    u32  (*can_move)(void *ctx, u32 actorAddr);
    s32  (*facing_dir)(void *ctx, u32 actorAddr);
    void (*enemy_player_panel)(void *ctx, u32 actorAddr, u8 *outCol, u8 *outRow);
    u32  (*pick_move_panel)(void *ctx, u32 pickerAddr, u32 actorAddr, u8 *outCol, u8 *outRow);
    u32  (*reserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*unreserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*snap_to_panel)(void *ctx, u32 actorAddr);
    void (*set_counter_window)(void *ctx, u32 actorAddr, u8 frames);
    void (*heal_actor)(void *ctx, u32 actorAddr, u16 amount);
    void (*play_sfx)(void *ctx, u16 sfxId);
    u32  (*spawn_obj)(void *ctx, u32 spawnerAddr, u32 actorAddr,
                      u32 a0, u32 a1, u32 a2, u32 a3, u32 a4);
}; /* RomGbaNaviGenericCbs */

u32  RomGbaHealNavi1TypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                                const struct RomGbaNaviGenericCbs *cbs);
void RomGbaHealNavi1Init(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                         const struct RomGbaNaviGenericCbs *cbs);
void RomGbaHealNavi1Update(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                           const struct RomGbaNaviGenericCbs *cbs);
void RomGbaHealNavi1Decision(u8 *ewram, u32 actorAddr,
                             const struct RomGbaNaviGenericCbs *cbs);
void RomGbaHealNavi1State7Wait(u8 *ewram, u32 actorAddr);
void RomGbaHealNavi1State8Teleport(u8 *ewram, u32 actorAddr,
                                   const struct RomGbaNaviGenericCbs *cbs);
void RomGbaHealNavi1State9Sword(u8 *ewram, u32 actorAddr,
                                const struct RomGbaNaviGenericCbs *cbs);
void RomGbaHealNavi1State10Bomb(u8 *ewram, u32 actorAddr,
                                const struct RomGbaNaviGenericCbs *cbs);
u32  RomGbaNormalNaviTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                                 const struct RomGbaNaviGenericCbs *cbs);
void RomGbaNormalNaviInit(u8 *ewram, u32 actorAddr,
                          const struct RomGbaNaviGenericCbs *cbs);
void RomGbaNormalNaviUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                            const struct RomGbaNaviGenericCbs *cbs);
void RomGbaNormalNaviDecision(u8 *ewram, u32 actorAddr,
                              const struct RomGbaNaviGenericCbs *cbs);
void RomGbaNormalNaviState7Wait(u8 *ewram, u32 actorAddr);
void RomGbaNormalNaviState8Teleport(u8 *ewram, u32 actorAddr,
                                    const struct RomGbaNaviGenericCbs *cbs);
void RomGbaNormalNaviState9Buster(u8 *ewram, u32 actorAddr,
                                  const struct RomGbaNaviGenericCbs *cbs);
void RomGbaNormalNaviState10Sword(u8 *ewram, u32 actorAddr,
                                  const struct RomGbaNaviGenericCbs *cbs);
void RomGbaNormalNaviState11Bomb(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviGenericCbs *cbs);
u32  RomGbaHealNavi2TypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                                const struct RomGbaNaviGenericCbs *cbs);
void RomGbaHealNavi2Init(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                         const struct RomGbaNaviGenericCbs *cbs);
void RomGbaHealNavi2Update(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                           const struct RomGbaNaviGenericCbs *cbs);
void RomGbaHealNavi2State2Delete(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviGenericCbs *cbs);
void RomGbaHealNavi2Decision(u8 *ewram, u32 actorAddr,
                             const struct RomGbaNaviGenericCbs *cbs);
void RomGbaHealNavi2State7Wait(u8 *ewram, u32 actorAddr);
void RomGbaHealNavi2State8Teleport(u8 *ewram, u32 actorAddr,
                                   const struct RomGbaNaviGenericCbs *cbs);
void RomGbaHealNavi2State9Sword(u8 *ewram, u32 actorAddr,
                                const struct RomGbaNaviGenericCbs *cbs);
void RomGbaHealNavi2State10Bomb(u8 *ewram, u32 actorAddr,
                                const struct RomGbaNaviGenericCbs *cbs);
void RomGbaHealNavi2State11Summon(u8 *ewram, u32 actorAddr,
                                  const struct RomGbaNaviGenericCbs *cbs);
/* end cprep33i */

/* cprep33j */
/* NavShado (RS 0x080C6278..0x080C684F) and NavBlack (RS 0x080C6850..0x080C6ED3), BM = RS + 0x0C. */
struct RomGbaNaviDarkCbs {
    void *ctx;
    void (*dispatch)(u32 targetAddr, u32 actorAddr, void *ctx);
    void (*post_step)(u32 actorAddr, void *ctx);                        /* sub_080143FC */
    void (*sprite_load)(u32 actorAddr, u8 r0, u8 cat, u8 id, void *ctx);/* BN4_SPRITE_LOAD */
    void (*sprite_pause_anim)(u32 actorAddr, void *ctx);                /* SpriteObj_PauseAnim */
    void (*sprite_set_anim_alt)(u32 actorAddr, u8 anim, void *ctx);     /* SpriteObj_SetAnimIndex_Alt */
    void (*sprite_iwram_call)(u32 actorAddr, void *ctx);                /* IwramSpriteCall_632C_Obj */
    void (*sprite_set_palette)(u32 actorAddr, u8 pal, void *ctx);       /* BN4_SPRITE_PALETTE_SET */
    void (*init_facing_and_flip)(u32 actorAddr, void *ctx);             /* sub_0800ACA6 + SpriteObj_SetFlip */
    u32  (*init_collision)(u32 actorAddr, void *ctx);                   /* sub_08012496 */
    void (*object_delete)(u32 actorAddr, void *ctx);                    /* Object_Delete */
    void (*setup_collision_box)(u32 actorAddr, u8 r1, u8 r2, u8 r3, void *ctx); /* sub_080129AC */
    void (*set_status_bits)(u32 actorAddr, u32 mask, void *ctx);        /* BattleSetStatusBits */
    void (*clear_status_bits)(u32 actorAddr, u32 mask, void *ctx);      /* BattleClearStatusBits */
    u32  (*get_status_bits)(u32 actorAddr, void *ctx);                  /* sub_08012F96 */
    void (*navi_prestep)(u32 actorAddr, void *ctx);                     /* BN4_NAVI_PRESTEP */
    void (*navi_runner)(u32 actorAddr, u32 stateTableAddr, void *ctx);  /* BN4_NAVI_RUNNER */
    void (*collision_present)(u32 actorAddr, void *ctx);                /* sub_08012D62 */
    u32  (*rng)(void *ctx);                                             /* GetPositiveSignedRNG */
    u32  (*can_move)(u32 actorAddr, void *ctx);                         /* BN4_CAN_MOVE */
    void (*reserve_panel)(u32 actorAddr, u8 col, u8 row, void *ctx);    /* BN4_RESERVE_PANEL */
    void (*unreserve_and_snap)(u32 actorAddr, u8 col, u8 row, u8 doUnreserve, void *ctx); /* 080143CA + 0800AB64 + 08012D9A */
    u32  (*pick_panel_normal)(u32 actorAddr, void *ctx);                /* sub_080B552A */
    u32  (*pick_panel_blind)(u32 actorAddr, void *ctx);                 /* sub_080B56A4 */
    u32  (*pick_widesword_panel)(u32 actorAddr, void *ctx);             /* sub_080BB8FC */
    u32  (*pick_random_enemy_panel)(u32 actorAddr, void *ctx);          /* Melody_PickRandomEnemyPanel */
    u32  (*get_player_panel)(u32 actorAddr, void *ctx);                 /* sub_0800A192 */
    u32  (*check_panel_mask)(u32 actorAddr, u8 col, u8 row, u32 r2, u32 r3, void *ctx); /* sub_080B5770 */
    void (*use_held_chip)(u32 actorAddr, void *ctx);                    /* sub_080B54B4 */
    void (*set_counter_window)(u32 actorAddr, u8 frames, void *ctx);    /* sub_0800AFBC */
    void (*spawn_charge_fx)(u32 actorAddr, u8 kind, u32 outSlotAddr, void *ctx); /* sub_080CD6E0 */
    s32  (*get_facing_sign)(u32 actorAddr, void *ctx);                  /* sub_0800AB88 */
    void (*spawn_buster_shot)(u32 actorAddr, u32 x, u32 y, u32 z, u32 speed, u32 dmgWord, void *ctx); /* sub_080CE80E */
    void (*spawn_sword_hitbox)(u32 actorAddr, u8 col, u8 row, u32 r4, u32 dmgWord, u32 r7, u32 z, void *ctx); /* sub_080CD7E2 */
    void (*spawn_panel_fx)(u32 actorAddr, u8 col, u8 row, u32 z, u32 fxId, void *ctx); /* 0800AB3E + BN4_SPAWN_EFFECT */
    void (*spawn_world_fx)(u32 actorAddr, u32 x, u32 y, u32 z, u32 fxId, void *ctx);   /* BN4_SPAWN_EFFECT */
    void (*spawn_bomb)(u32 actorAddr, u32 x, u32 y, u32 z, u32 targetWord, u32 dmgWord, void *ctx); /* sub_080D3A3C */
    void (*play_sfx)(u32 sfxId, void *ctx);                             /* PlaySoundEffect */
}; /* RomGbaNaviDarkCbs */

u32  RomGbaNavShadoTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                               const struct RomGbaNaviDarkCbs *cbs);
void RomGbaNavShadoInit(u8 *ewram, u32 actorAddr, const struct RomGbaNaviDarkCbs *cbs);
void RomGbaNavShadoUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                          const struct RomGbaNaviDarkCbs *cbs);
u32  RomGbaNavShadoFindStepPanel(const u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviDarkCbs *cbs);
void RomGbaNavShadoDecision(u8 *ewram, u32 actorAddr, const struct RomGbaNaviDarkCbs *cbs);
void RomGbaNavShadoState7Wait(u8 *ewram, u32 actorAddr);
void RomGbaNavShadoState8Teleport(u8 *ewram, u32 actorAddr, const struct RomGbaNaviDarkCbs *cbs);
void RomGbaNavShadoState9Buster(u8 *ewram, u32 actorAddr, const struct RomGbaNaviDarkCbs *cbs);
void RomGbaNavShadoState10StepSword(u8 *ewram, u32 actorAddr, const struct RomGbaNaviDarkCbs *cbs);
u32  RomGbaNavBlackTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                               const struct RomGbaNaviDarkCbs *cbs);
void RomGbaNavBlackInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                        const struct RomGbaNaviDarkCbs *cbs);
void RomGbaNavBlackUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon,
                          const struct RomGbaNaviDarkCbs *cbs);
void RomGbaNavBlackDecision(u8 *ewram, u32 actorAddr, const struct RomGbaNaviDarkCbs *cbs);
void RomGbaNavBlackState7Wait(u8 *ewram, u32 actorAddr);
void RomGbaNavBlackState8Teleport(u8 *ewram, u32 actorAddr, const struct RomGbaNaviDarkCbs *cbs);
void RomGbaNavBlackState9WideSword(u8 *ewram, u32 actorAddr, const struct RomGbaNaviDarkCbs *cbs);
void RomGbaNavBlackState10Bomb(u8 *ewram, u32 actorAddr, const struct RomGbaNaviDarkCbs *cbs);
/* end cprep33j */

/* cprep31g */
/* Moloko (T1=0x07, RS 0x080B5C84..0x080B6207), Dharma (T1=0x15, RS 0x080B9B44..0x080BA0AB),
 * Trumpy (T1=0x21, RS 0x080BD4B0..0x080BD9BF); BM = RS + 0x0C. */
struct RomGbaVirus31gCbs {
    void *ctx;
    void (*dispatch)(void *ctx, u32 targetAddr, u32 actorAddr);
    u32  (*time_stop)(void *ctx);
    void (*t3_sprite_step)(void *ctx, u32 actorAddr);
    void (*virus_present)(void *ctx, u32 actorAddr);
    void (*sprite_load)(void *ctx, u32 actorAddr, u8 r0, u8 cat, u8 id);
    void (*sprite_pause_anim)(void *ctx, u32 actorAddr);
    void (*sprite_finish_init)(void *ctx, u32 actorAddr, u8 pal);
    u32  (*init_collision)(void *ctx, u32 actorAddr);
    void (*object_delete)(void *ctx, u32 actorAddr);
    void (*setup_collision_box)(void *ctx, u32 actorAddr, u8 r1, u8 r2, u8 r3);
    void (*set_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    void (*clear_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    u32  (*get_status)(void *ctx, u32 actorAddr);
    u32  (*get_anim_status)(void *ctx, u32 actorAddr);
    void (*shield_block_hit)(void *ctx, u32 actorAddr);
    void (*prestep)(void *ctx, u32 actorAddr);
    void (*hit_effect)(void *ctx, u32 actorAddr);
    void (*state_runner)(void *ctx, u32 actorAddr, u32 stateTableAddr);
    void (*collision_present)(void *ctx, u32 actorAddr);
    u32  (*rng)(void *ctx);
    u32  (*can_move)(void *ctx, u32 actorAddr);
    void (*reserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*unreserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*snap_to_panel)(void *ctx, u32 actorAddr);
    s32  (*get_facing_sign)(void *ctx, u32 actorAddr);
    void (*set_counter_window)(void *ctx, u32 actorAddr, u8 frames);
    void (*spawn_world_fx)(void *ctx, u32 actorAddr, u32 x, u32 y, u32 z, u32 fxId);
    void (*spawn_panel_fx)(void *ctx, u32 actorAddr, u8 col, u8 row, u32 z, u32 fxId);
    void (*play_sfx)(void *ctx, u32 sfxId);
    u32  (*moloko_charge_step_panel)(void *ctx, u32 actorAddr);
    u32  (*moloko_pick_reenter_row)(void *ctx, u32 actorAddr);
    u32  (*check_held_chip)(void *ctx, u32 actorAddr);
    u32  (*dharma_pick_slide_panel)(void *ctx, u32 actorAddr);
    u32  (*spawn_dharma_puck)(void *ctx, u32 actorAddr, u8 col, u8 row, u32 param, u32 dmgWord);
    u32  (*trumpy_pick_vert_panel)(void *ctx, u32 actorAddr);
    void (*trumpy_allies_invinc)(void *ctx, u32 actorAddr, u32 objListAddr, u8 enable);
    void (*trumpy_allies_heal)(void *ctx, u32 actorAddr, u32 objListAddr);
    void (*trumpy_status_wave)(void *ctx, u32 actorAddr, u8 kind);
    void (*camera_shake)(void *ctx, u8 strength, u8 frames);
}; /* RomGbaVirus31gCbs */

u32  RomGbaMolokoTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31gCbs *cbs);
void RomGbaMolokoResetShield(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31gCbs *cbs);
void RomGbaMolokoSetAnim(u8 *ewram, u32 actorAddr, u8 anim);
void RomGbaMolokoShieldStep(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31gCbs *cbs);
void RomGbaMolokoInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31gCbs *cbs);
void RomGbaMolokoUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31gCbs *cbs);
void RomGbaMolokoState6Decision(u8 *ewram, u32 actorAddr);
u32  RomGbaMolokoHasSiblingAtPanel(const u8 *ewram, u32 actorAddr, u32 objListAddr, u8 col, u8 row);
void RomGbaMolokoState7Charge(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31gCbs *cbs);
void RomGbaMolokoState8Return(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31gCbs *cbs);
u32  RomGbaDharmaTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31gCbs *cbs);
void RomGbaDharmaInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31gCbs *cbs);
void RomGbaDharmaUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31gCbs *cbs);
void RomGbaDharmaState6Decision(u8 *ewram, u32 actorAddr, u32 objListAddr, const struct RomGbaVirus31gCbs *cbs);
void RomGbaDharmaState7Wait(u8 *ewram, u32 actorAddr);
void RomGbaDharmaState8Slide(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31gCbs *cbs);
void RomGbaDharmaState9Attack(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31gCbs *cbs);
u32  RomGbaTrumpyTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31gCbs *cbs);
void RomGbaTrumpyInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31gCbs *cbs);
void RomGbaTrumpyUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31gCbs *cbs);
u32  RomGbaTrumpyFindAllies(const u8 *ewram, u32 objListAddr, u32 *outBuf);
void RomGbaTrumpyState6Decision(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31gCbs *cbs);
void RomGbaTrumpyState7Wait(u8 *ewram, u32 actorAddr);
void RomGbaTrumpyState8Teleport(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31gCbs *cbs);
void RomGbaTrumpyState9Song(u8 *ewram, u32 actorAddr, u32 objListAddr, const struct RomGbaVirus31gCbs *cbs);
/* end cprep31g */

/* cprep31h */
/* Spidy (T1=0x27, RS 0x080BF0E0..0x080BF657), BomBoy (T1=0x28, RS 0x080BF658..0x080BFAEB),
 * WindBox (T1=0x39, RS 0x080C6064..0x080C6277); BM = RS + 0x0C. */
struct RomGbaVirus31hCbs {
    void *ctx;
    void (*dispatch)(void *ctx, u32 targetAddr, u32 actorAddr);
    void (*virus_present)(void *ctx, u32 actorAddr);
    void (*sprite_load)(void *ctx, u32 actorAddr, u8 r0, u8 cat, u8 id);
    void (*sprite_pause_anim)(void *ctx, u32 actorAddr);
    void (*sprite_finish_init)(void *ctx, u32 actorAddr, u8 pal);
    void (*sprite_set_flip)(void *ctx, u32 actorAddr, u8 flip);
    u32  (*init_collision)(void *ctx, u32 actorAddr);
    void (*object_delete)(void *ctx, u32 actorAddr);
    void (*setup_collision_box)(void *ctx, u32 actorAddr, u8 r1, u8 r2, u8 r3);
    void (*set_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    void (*clear_status_bits)(void *ctx, u32 actorAddr, u32 mask);
    u32  (*get_status)(void *ctx, u32 actorAddr);
    void (*prestep)(void *ctx, u32 actorAddr);
    void (*hit_effect)(void *ctx, u32 actorAddr);
    void (*state_runner)(void *ctx, u32 actorAddr, u32 stateTableAddr);
    void (*collision_present)(void *ctx, u32 actorAddr);
    u32  (*rng)(void *ctx);
    u32  (*can_move)(void *ctx, u32 actorAddr);
    void (*reserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*unreserve_panel)(void *ctx, u32 actorAddr, u8 col, u8 row);
    void (*snap_to_panel)(void *ctx, u32 actorAddr);
    s32  (*get_facing_sign)(void *ctx, u32 actorAddr);
    u32  (*get_player_panel)(void *ctx, u32 actorAddr);
    u32  (*check_panel_open)(void *ctx, u32 actorAddr, u8 col, u8 row, u32 r2, u32 r3);
    void (*set_counter_window)(void *ctx, u32 actorAddr, u8 frames);
    void (*spawn_world_fx)(void *ctx, u32 actorAddr, u32 x, u32 y, u32 z, u32 fxId);
    void (*spawn_panel_fx)(void *ctx, u32 actorAddr, u8 col, u8 row, u32 z, u32 fxId);
    void (*play_sfx)(void *ctx, u32 sfxId);
    void (*spawn_spidy_web)(void *ctx, u32 actorAddr, u8 col, u8 row, u32 dmgWord, u32 countAddr);
    void (*spawn_bomboy_bomb)(void *ctx, u32 actorAddr, u8 col, u8 row, u32 dmgWord, u32 outSlotAddr);
    u32  (*bomboy_pick_back_panel)(void *ctx, u32 actorAddr);
    u32  (*bomboy_push_bomb)(void *ctx, u32 bombX, u32 bombAddr);
    void (*bomboy_detonate_bomb)(void *ctx, u32 bombAddr);
    u32  (*windbox_find_gust_panel)(void *ctx, u32 actorAddr, u8 row);
    void (*spawn_gust)(void *ctx, u32 actorAddr, u8 col, u8 row, u8 side, u8 pullFlag);
}; /* RomGbaVirus31hCbs */

u32  RomGbaSpidyTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31hCbs *cbs);
void RomGbaSpidyInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31hCbs *cbs);
void RomGbaSpidyUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31hCbs *cbs);
void RomGbaSpidyApplyDirAnim(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31hCbs *cbs);
void RomGbaSpidyPickChaseDir(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31hCbs *cbs);
void RomGbaSpidyState6Decision(u8 *ewram, u32 actorAddr, u32 objListAddr, const struct RomGbaVirus31hCbs *cbs);
void RomGbaSpidyState7Wait(u8 *ewram, u32 actorAddr);
void RomGbaSpidyState8Chase(u8 *ewram, u32 actorAddr, u32 objListAddr, const struct RomGbaVirus31hCbs *cbs);
u32  RomGbaBomBoyTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31hCbs *cbs);
void RomGbaBomBoyInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31hCbs *cbs);
void RomGbaBomBoyUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31hCbs *cbs);
u32  RomGbaBomBoyCheckBombAligned(u8 *ewram, u32 actorAddr);
void RomGbaBomBoyState6Decision(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31hCbs *cbs);
void RomGbaBomBoyState7Wait(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31hCbs *cbs);
void RomGbaBomBoyState8Teleport(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31hCbs *cbs);
void RomGbaBomBoyState9PushBomb(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31hCbs *cbs);
u32  RomGbaWindBoxTypeRoutine(const u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31hCbs *cbs);
void RomGbaWindBoxInit(u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31hCbs *cbs);
void RomGbaWindBoxUpdate(u8 *ewram, u32 actorAddr, u8 isBlueMoon, const struct RomGbaVirus31hCbs *cbs);
void RomGbaWindBoxState6Start(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31hCbs *cbs);
void RomGbaWindBoxState7Blow(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31hCbs *cbs);
void RomGbaWindBoxDeleteCleanup(u8 *ewram, u32 actorAddr, const struct RomGbaVirus31hCbs *cbs);
/* end cprep31h */

/* cprep53 */
/* RS/BM 0x0800C560: callback form of BattleStepAngerMode (callees in asm order). */
struct RomGbaBattleStepAngerModeCalls {
    u8   (*naviByte)(void *ctx, u32 actorAddr, u8 offset);              /* 0x0800D7CA */
    u8   (*battleGetEmotion)(void *ctx, u8 side);                       /* 0x0800F49C */
    u32  (*statusGetBits)(void *ctx, u32 actorAddr);                    /* 0x08012F96 */
    u32  (*statusGetAilmentBits)(void *ctx, u32 actorAddr);             /* 0x08012FB0 */
    void (*statusClearAilmentBits)(void *ctx, u32 actorAddr, u32 mask); /* 0x08012FA6 */
    void (*statusSetBits)(void *ctx, u32 actorAddr, u32 mask);          /* 0x08012F82 */
    void (*moodSet)(void *ctx, u8 side, u8 mood);                       /* 0x0800F4DE */
    void (*clearAngerState)(void *ctx, u32 actorAddr);                  /* 0x0800C5EA */
    void (*statusClearBits)(void *ctx, u32 actorAddr, u32 mask);        /* 0x08012F8C */
}; /* RomGbaBattleStepAngerModeCalls */

void RomGbaBattleStepAngerModeCb(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaBattleStepAngerModeCalls *calls, void *ctx);
/* end cprep53 */

/* cprep54 */
/* RS/BM 0x0800C194: callback form of BattleSideBugDrainStep (callees in asm order). */
struct RomGbaBattleSideBugDrainStepCalls {
    u8   (*battleGetSideFlagByte)(void *ctx, u32 side);               /* 0x08007EE2 */
    u8   (*naviByteSide)(void *ctx, u32 side, u8 offset);             /* 0x0800D772 */
    u32  (*battleFindPlayer)(void *ctx, u32 side);                    /* 0x0800C456 */
    void (*battleActorSubHP)(void *ctx, u32 actorAddr, u32 amount);   /* 0x0800AB92 */
}; /* RomGbaBattleSideBugDrainStepCalls */

u32 RomGbaBattleSideBugDrainStepCb(u8 *ewram, u32 side,
                                   const struct RomGbaBattleSideBugDrainStepCalls *calls,
                                   void *ctx);

/* RS/BM 0x080117FC: callback form of BattleActorTimeStopJitterStep (callees in asm order). */
struct RomGbaBattleActorTimeStopJitterStepCalls {
    void (*updateDrawVis)(void *ctx, u32 actorAddr);                  /* 0x080117B6 */
    void (*battleJitterXZ)(void *ctx, u32 mask, s32 *ioX, s32 *ioZ);  /* 0x08014620 */
}; /* RomGbaBattleActorTimeStopJitterStepCalls */

void RomGbaBattleActorTimeStopJitterStepCb(u8 *ewram, u32 actorAddr,
                                           const struct RomGbaBattleActorTimeStopJitterStepCalls *calls,
                                           void *ctx);
/* end cprep54 */

/* cprep55 */
struct RomCutsceneStepCalls {
    void *ctx;
    /* EWRAM & ROM context for EWRAM-backed cutscene opcodes (04, 07, 31, 32, 37-44, 50, 58-5C) */
    u8 *ewram;
    const u8 *rom;
    u32 romSize;
    u32 slAddr;
    u32 vmAddr;
    u32 flagsBaseAddr;
    u32 moveStepsTableAddr;
    u32 presetFoldersAddr;
    const struct RomChipRecord44 *chipTable;
    u32 chipCount;
    /* Map-script external callbacks for shared RomMsOp* opcodes (1C, 1D, 20, 21, 24, 33-35, 49-4F, 56, 57, 5E-63, 66) */
    const struct RomMapScriptExtCallbacks *msExt;
    /* Wait-poll callbacks (05, 06, 07, 0B, 0C, 0F) */
    u32  (*pollSubA6F4C)(void *ctx);                                        /* 0x05: sub_080A6F4C */
    u32  (*pollSubA6E38)(void *ctx);                                        /* 0x06: sub_080A6E38 */
    u32  (*pollFadeNotBusy)(void *ctx);                                     /* 0x07: !ScreenFadeIsBusy (0x08005B7C) */
    u32  (*pollScreenEffect)(void *ctx);                                    /* 0x0B: ScreenEffect_IsActive (0x0800266C) */
    u32  (*pollCam2DA1C)(void *ctx);                                        /* 0x0C: sub_0802DA1C(1) */
    u32  (*pollOverlayTask)(void *ctx);                                     /* 0x0F: OverlayTask_IsActive (0x080038C0) */
    /* Cutscene-specific external callbacks (36, 3A, 3B, 3C, 45-48, 51-54, 59, 5D, 64) */
    void (*openDialogueFn)(u32 textArc, u32 idx, void *ctx);                /* 0x36: OpenCustomDialogue */
    RomCsLz77Fn lz77Fn;                                                     /* 0x3A: SWI_LZ77UnCompWram */
    void (*npcAction15Fn)(u32 tableByteOff, void *ctx);                     /* 0x3B: optional override */
    void (*npcParam4Fn)(u32 tableByteOff, u32 arg, void *ctx);              /* 0x3C: optional override */
    void (*obj5SpawnFn)(u32 kind, u32 x, u32 y, u32 z, u32 param, void *ctx);             /* 0x45 sub 0 */
    void (*obj5SpawnRelFn)(u32 x, u32 y, u32 z, u32 kind, u32 param, void *ctx);          /* 0x45 sub 1 */
    void (*obj5SpawnSlotFn)(u32 slot, u32 x, u32 y, u32 z, u32 kind, u32 param, void *ctx); /* 0x45 sub 2 */
    void (*obj5DelFn)(u32 slot, void *ctx);                                 /* 0x45 sub 3 */
    void (*obj5DelAllFn)(void *ctx);                                        /* 0x45 sub 4 */
    void (*reloadFn)(u32 mode, u32 arg, void *ctx);                         /* 0x46: SceneOrMapReload */
    void (*callNativeFn)(u32 fnAddr, void *ctx);                            /* 0x47: indirect bx r4 */
    void (*warpFn)(u32 mode, u32 target, void *ctx);                        /* 0x48: Warp */
    void (*storyBattleFn)(u32 battleId, u32 arg2, void *ctx);               /* 0x51: StoryBattle */
    void (*startTourFn)(u32 tourId, void *ctx);                             /* 0x52: StartTournament */
    void (*advanceRoundFn)(u32 arg, void *ctx);                             /* 0x53: AdvanceRound */
    void (*openBracketFn)(u32 a0, u32 a1, u32 a2, void *ctx);               /* 0x54: OpenBracket */
    void (*call430ACFn)(u32 arg, void *ctx);                                /* 0x59: optional override for 0x080430AC */
    void (*resetHBlankFn)(void *ctx);                                       /* 0x5D: ResetHBlankAndVBlankCallbacks */
    void (*setTradedNaviFn)(u32 side, u32 slot, u32 naviId, u32 ver, void *ctx); /* 0x64: BattleSetSideTradedNavi */
}; /* RomCutsceneStepCalls */

u32 RomCutsceneStepFrameEx(struct RomCutsceneVmRam *vm,
                           const struct RomMapScriptMemView *mem,
                           u8 skipPressed,
                           u8 isBlueMoon,
                           u32 maxStepsPerThread,
                           RomCutsceneAuxFn auxFn,
                           void *auxCtx,
                           const struct RomCutsceneStepCalls *calls,
                           u8 *outUnhandledOp);
/* end cprep55 */

/* cprep57 */
struct RomGbaSpawnWrapperCalls {
    u32  (*spawnCommon)(void *ctx, u32 kind, const u32 params[5]); /* 0x08003210 */
    void (*insertNode)(void *ctx, u32 nodeAddr);                   /* 0x0800337C / 33A4 / 33BC */
}; /* RomGbaSpawnWrapperCalls */

struct RomObjSpawnListEntry {
    u8  kind;
    u8  typeId;
    u16 pad;
    u32 p1;
    u32 p2;
    u32 p3;
    u32 p4;
}; /* RomObjSpawnListEntry */

struct RomObjDeleteKindTables {
    u32 numKinds;
    const u32 *deleteTable;       /* gObjectDeleteTable       0x080030CC */
    const u32 *poolBaseTable;     /* gObjectPoolBaseTable     0x080030E4 */
    const u32 *allocMaskPtrTable; /* gObjectAllocMaskPtrTable 0x080030FC */
    const u32 *strideTable;       /* gObjectStrideTable       0x08003114 */
}; /* RomObjDeleteKindTables */

u32  RomGbaSpawn1(u8 *ewram, const struct RomGbaObjPool *pool1, const u32 params[5]);
u32  RomGbaSpawn1Cb(const u32 params[5], const struct RomGbaSpawnWrapperCalls *calls, void *ctx);
u32  RomGbaSpawn1Last(u8 *ewram, const struct RomGbaObjPool *pool1, const u32 params[5]);
u32  RomGbaSpawn1LastCb(const u32 params[5], const struct RomGbaSpawnWrapperCalls *calls, void *ctx);
u32  RomGbaSpawn3(u8 *ewram, const struct RomGbaObjPool *pool3, const u32 params[5]);
u32  RomGbaSpawn3Cb(const u32 params[5], const struct RomGbaSpawnWrapperCalls *calls, void *ctx);
u32  RomGbaSpawn3Last(u8 *ewram, const struct RomGbaObjPool *pool3, const u32 params[5]);
u32  RomGbaSpawn3LastCb(const u32 params[5], const struct RomGbaSpawnWrapperCalls *calls, void *ctx);
u32  RomGbaSpawn3First(u8 *ewram, const struct RomGbaObjPool *pool3, const u32 params[5]);
u32  RomGbaSpawn3FirstCb(const u32 params[5], const struct RomGbaSpawnWrapperCalls *calls, void *ctx);
u32  RomGbaSpawn4(u8 *ewram, const struct RomGbaObjPool *pool4, const u32 params[5]);
u32  RomGbaSpawn4Cb(const u32 params[5], const struct RomGbaSpawnWrapperCalls *calls, void *ctx);
u32  RomGbaSpawn1Last2(u8 *ewram, const struct RomGbaObjPool *pool1, const u32 params[5]);
u32  RomGbaSpawn1Last2Cb(const u32 params[5], const struct RomGbaSpawnWrapperCalls *calls, void *ctx);

u32  RomGbaObjKind5Spawn(u8 *ewram, const u32 params[5]);
void RomGbaObjKind5Delete(u8 *ewram, u32 objAddr);
void RomGbaObjKind5DeleteCb(u8 *ewram, u32 objAddr,
                            void (*freeAffineFn)(void *ctx, u32 objAddr), void *ctx);

u32  RomGbaObjSpawnListCb(const struct RomObjSpawnListEntry *entries, u32 maxEntries,
                          const u32 *spawnTable, u32 spawnTableLen,
                          u32 (*indirectSpawnFn)(void *ctx, u32 target, u32 r0, u32 r1, u32 r2, u32 r3, u32 r4),
                          void *ctx);
void RomGbaObjDeleteKindsByMaskCb(const u8 *ewram, u32 kindMask,
                                  const struct RomObjDeleteKindTables *tables,
                                  void (*indirectDeleteFn)(void *ctx, u32 target, u32 objAddr),
                                  void *ctx);
u32  RomGbaTileAnimStartListCb(const u32 *descriptors, u32 maxEntries,
                               void (*tileAnimStartFn)(void *ctx, u32 desc), void *ctx);

u32  RomGbaSpawnEffect(u8 *ewram, const struct RomGbaObjPool *pool4,
                       u32 x, u32 y, u32 z, u32 effectId);
u32  RomGbaSpawnEffectCb(u32 x, u32 y, u32 z, u32 effectId,
                         u32 (*spawn4Fn)(void *ctx, const u32 params[5]), void *ctx);
u32  RomGbaSpawnKind4WithParent6B(u8 *ewram, const struct RomGbaObjPool *pool4,
                                  u32 x, u32 y, u32 z, u32 param4, u32 parentAddr);
u32  RomGbaSpawnKind4WithParent6BCb(u8 *ewram, u32 x, u32 y, u32 z, u32 param4, u32 parentAddr,
                                    u32 (*spawn4Fn)(void *ctx, const u32 params[5]), void *ctx);
/* end cprep57 */

/* cprep58 */
struct RomGbaSceneReqCalls {
    void (*screenFadeStart)(void *ctx, u32 mode, u32 speed); /* 0x08005AFC (0x080054EE only) */
    void (*stopAllSound)(void *ctx);                         /* 0x080006D4 */
    void (*playSfx)(void *ctx, u32 sfxId);                   /* 0x08000560 */
}; /* RomGbaSceneReqCalls */

struct RomGbaWarpCalls {
    void (*objectDeleteKindsByMask)(void *ctx, u32 mask);          /* 0x08003516 (cprep57) */
    void (*clearEventFlagHL)(void *ctx, u32 hi, u32 lo);           /* 0x08025064 (x2) */
    void (*copyWarpEntry16)(void *ctx, u32 srcAddr, u32 dstAddr);  /* 0x08000994 */
    void (*onLeaveMap)(void *ctx, u32 group, u32 map);             /* 0x08001CB4 */
    u32  (*testEventFlagHL)(void *ctx, u32 hi, u32 lo);            /* 0x0802509C */
}; /* RomGbaWarpCalls */

struct RomGbaSceneTeardownCalls {
    void (*objectDeleteKindsByMask)(void *ctx, u32 mask); /* 0x08003516 (56C0/5710) */
    void (*preHook)(void *ctx);                           /* 567E:08048AE4, 56C0:0802D094, 5710:0802D76C */
    void (*resetHBlankVBlank)(void *ctx);                 /* 0x08001E94 */
    void (*sub08002028)(void *ctx);
    void (*sub08002554)(void *ctx);
    void (*sub0800264E)(void *ctx);
    void (*sub08003856)(void *ctx);
    void (*sub08001D80)(void *ctx);
    void (*sub08035130)(void *ctx);
}; /* RomGbaSceneTeardownCalls */

struct RomGbaMapSpawnNpcsCalls {
    u32  (*testEventFlagHL)(void *ctx, u32 hi, u32 lo);  /* 0x0802509C */
    void (*spawnNpcList)(void *ctx, u32 listPtr);        /* 0x08026748 */
    void (*clearEventFlagHL)(void *ctx, u32 hi, u32 lo); /* 0x08025064 */
}; /* RomGbaMapSpawnNpcsCalls */

struct RomKeyFlagEntry {
    u16 key;
    u16 flag;
}; /* RomKeyFlagEntry */

void RomGbaSceneReq54EECb(u8 *ewram, u32 slAddr, u32 r0, u32 r1, u32 r2, u32 r3, u32 r4,
                          const struct RomGbaSceneReqCalls *calls, void *ctx);
void RomGbaSceneReq5520Cb(u8 *ewram, u32 slAddr, u32 r0, u32 r1, u32 r2, u32 r3, u32 r4,
                          const struct RomGbaSceneReqCalls *calls, void *ctx);
void RomGbaStartBattleDefaultFCb(u32 r0, u32 r1, u32 r2, u32 r3,
                                 void (*startBattleFn)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3, u32 r4),
                                 void *ctx);
void RomGbaSceneReq554ECb(u8 *ewram, u32 slAddr, u32 r1, u32 r2,
                          const struct RomGbaSceneReqCalls *calls, void *ctx);
void RomGbaSceneReq555CCb(u8 *ewram, u32 slAddr, u32 r0, u32 r1, u32 r2, u32 r3, u32 r4,
                          const struct RomGbaSceneReqCalls *calls, void *ctx);
void RomGbaSceneReq5564Cb(u8 *ewram, u32 slAddr, u32 r1, u32 r2,
                          const struct RomGbaSceneReqCalls *calls, void *ctx);
void RomGbaWarpCb(u8 *ewram, u32 slAddr, u32 mode,
                  const struct RomGbaWarpCalls *calls, void *ctx);
void RomGbaWarpRequest(u8 *ewram, u32 slAddr, u32 listPtr, u32 entryIdx);
u32  RomGbaWarpIsPending(const u8 *ewram, u32 slAddr);
void RomGbaSceneChangeMode18Cb(u8 *ewram, u32 slAddr,
                               const struct RomGbaSceneTeardownCalls *calls, void *ctx);
void RomGbaSceneChangeMode10Cb(u8 *ewram, u32 slAddr,
                               const struct RomGbaSceneTeardownCalls *calls, void *ctx);
void RomGbaSceneChangeMode14Cb(u8 *ewram, u32 slAddr,
                               const struct RomGbaSceneTeardownCalls *calls, void *ctx);
void RomGbaSceneReq5760(u8 *ewram, u32 slAddr, u32 r0, u32 r1);
void RomGbaSceneReq5774(u8 *ewram, u32 slAddr);
u32  RomStoryBattleEntryAddr(u32 tableBaseAddr, u32 idx);
u32  RomStoryBattleEntryAddrAlt(u32 tableBaseAddr, u32 idx);
void RomGbaMapSpawnNpcsCb(const u8 *ewram, const u8 *rom, u32 romSize,
                          u32 slAddr, u32 rwTableAddr, u32 cwTableAddr,
                          const struct RomGbaMapSpawnNpcsCalls *calls, void *ctx);
u32  RomGbaApplyKeyFlagsCb(u32 key, const struct RomKeyFlagEntry *table, u32 maxEntries,
                           void (*setEventFlagFn)(void *ctx, u32 flag), void *ctx);
/* end cprep58 */

/* cprep59 */
struct RomGbaDialogueClearTextBuffersCalls {
    void (*zeroFillByEightWords)(void *ctx, u32 dst, u32 size); /* 0x08000958 (x3: 0200D920, 0200E820, 06015700) */
}; /* RomGbaDialogueClearTextBuffersCalls */

struct RomGbaOpenCustomDialogueAddrs {
    u32 dat0804E4A8Addr; /* RS 0x0804E4A8: 4 x u16 copied to [dlg+0x68] */
    u32 dat08756028Addr; /* RS 0x08756028: DMA src to VRAM 0x0600D580 (0x280 B) */
    u32 dat087562A8Addr; /* RS 0x087562A8: CopyByEightWords src to IWRAM 0x03002C30 (0x20 B, when [gs]!=0x18) */
    u32 dat0869F4BCAddr; /* RS 0x0869F4BC: CopyByEightWords src to IWRAM 0x03002800 (0x20 B) */
}; /* RomGbaOpenCustomDialogueAddrs */

struct RomGbaOpenCustomDialogueIo {
    void (*vramZeroByEightWords)(void *ctx, u32 dst, u32 size);
    void (*dmaQueuePushMode2)(void *ctx, u32 src, u32 dst, u32 size);
    void (*copyByEightWords)(void *ctx, u32 src, u32 dst, u32 size);
}; /* RomGbaOpenCustomDialogueIo */

struct RomGbaOpenCustomDialogueCalls {
    void (*zeroFillByWord)(void *ctx, u32 dst, u32 size);           /* 0x08000938 */
    void (*copyHalfwords)(void *ctx, u32 src, u32 dst, u32 size);   /* 0x08000982 */
    void (*dialogueSetFlags)(void *ctx, u32 mask);                  /* 0x080538F8 */
    void (*dialogueClearTextBuffers)(void *ctx, u32 dlgAddr);       /* 0x0805393C */
    void (*dialogueSetSubFlags)(void *ctx, u32 dlgAddr, u32 mask);  /* 0x0804E660 */
    void (*dmaQueuePushMode2)(void *ctx, u32 src, u32 dst, u32 size); /* 0x0800087C */
    void (*copyByEightWords)(void *ctx, u32 src, u32 dst, u32 size);  /* 0x080009A8 (x1 or x2) */
}; /* RomGbaOpenCustomDialogueCalls */

void RomGbaDialogueSetSubFlags(u8 *ewram, u32 dlgAddr, u32 mask);
void RomGbaDialogueClearTextBuffers(u8 *ewram, u32 dlgAddr,
                                    void (*vramZeroFn)(void *ctx, u32 dst, u32 size),
                                    void *ctx);
void RomGbaDialogueClearTextBuffersCb(u8 *ewram, u32 dlgAddr,
                                      const struct RomGbaDialogueClearTextBuffersCalls *calls,
                                      void *ctx);
void RomGbaOpenCustomDialogue(u8 *ewram, const u8 *rom, u32 romSize,
                              u32 slAddr, u32 textArcAddr, u32 msgIdx,
                              const struct RomGbaOpenCustomDialogueAddrs *addrs,
                              const struct RomGbaOpenCustomDialogueIo *io,
                              void *ctx);
void RomGbaOpenCustomDialogueCb(u8 *ewram, const u8 *rom, u32 romSize,
                                u32 slAddr, u32 textArcAddr, u32 msgIdx,
                                const struct RomGbaOpenCustomDialogueAddrs *addrs,
                                const struct RomGbaOpenCustomDialogueCalls *calls,
                                void *ctx);
/* end cprep59 */

/* cprep60 */
struct RomGbaTourneyCallbacks {
    u32  (*getTertiaryRng)(void *ctx);                      /* 0x08001B60 */
    s32  (*getPosSignedRng)(void *ctx);                     /* 0x08001B16 */
    u32  (*testEventFlag)(void *ctx, u32 flag);             /* 0x080250A0 */
    u32  (*testEventFlagHL)(void *ctx, u32 hi, u32 lo);     /* 0x0802509C */
    void (*setEventFlag)(void *ctx, u32 flag);              /* 0x0802504C */
    void (*setEventFlagPair)(void *ctx, u32 hi, u32 lo);    /* 0x08025048 */
}; /* RomGbaTourneyCallbacks */

struct RomGbaStartTournamentCalls {
    void (*freeTournamentSetup)(void *ctx);                 /* 0x080448C0 (tourneyId == 3) */
    void (*pickSoulPair)(void *ctx);                        /* 0x08043FE4 */
    void (*fillEntrants)(void *ctx);                        /* 0x08044058 */
    void (*fillGenericPoolA)(void *ctx);                    /* 0x0804422C */
    void (*fillGenericPoolB)(void *ctx);                    /* 0x0804428C */
    void (*drawBracket)(void *ctx);                         /* 0x080442EC */
    void (*entrantIn)(void *ctx);                           /* 0x08043EEC */
    u32  (*nextOpponent)(void *ctx);                        /* 0x08044744 (tourneyId != 3) */
}; /* RomGbaStartTournamentCalls */

struct RomGbaStartTournamentTables {
    const u8 *entrantLists[3];   /* BN4_TOURNAMENT_ENTRANTS (0xFF-terminated) */
    const u8 *priorityPairs[3];  /* dat_080441FC (2 bytes each) */
    const u8 *poolALists[3];     /* dat_08044278 (0xFF-terminated) */
    const u8 *poolBLists[3];     /* dat_080442D8 (0xFF-terminated) */
    const u8 *rankTable;         /* dat_080445D6 (11 bytes for pool[0..10]) */
    const u8 *entrantInPairs;    /* dat_08043F20 (16 bytes: 8 x {0xFF, 0x40}) */
}; /* RomGbaStartTournamentTables */

void RomGbaTourneyEntrantIn(u8 *ewram, const u8 *entrantInPairs16);
u32  RomGbaTourneyIsNaviTraded(const u8 *ewram, u8 naviId, u32 *outTotalTraded);
void RomGbaTourneyFillEntrants(u8 *ewram, const u8 *entrantList, const u8 priorityPair[2],
                               const struct RomGbaTourneyCallbacks *cbs, void *ctx);
void RomGbaTourneyFillGenericPoolA(u8 *ewram, const u8 *poolAList);
void RomGbaTourneyFillGenericPoolB(u8 *ewram, const u8 *poolBList);
void RomGbaTourneyDrawBracket(u8 *ewram, const u8 rankTable[11],
                              const struct RomGbaTourneyCallbacks *cbs, void *ctx);
void RomGbaFreeTourneySetup(u8 *ewram, const struct RomGbaTourneyCallbacks *cbs, void *ctx);
void RomGbaStartTournamentCb(u8 *ewram, u32 tourneyId,
                             const struct RomGbaStartTournamentCalls *calls, void *ctx);
void RomGbaStartTournament(u8 *ewram, u32 slAddr, u32 tourneyId, u32 isBlueMoon,
                           const struct RomGbaStartTournamentTables *tables,
                           const struct RomGbaTourneyCallbacks *cbs, void *ctx);
/* end cprep60 */

/* cprep62 */
struct RomGbaNpcSpawnListCalls {
    void (*objectDeleteKindsByMask)(void *ctx, u32 mask);                  /* 0x08003516 (mask=4) */
    u32  (*npcSpawnEntry)(void *ctx, u32 listPtr, u32 idx, u32 scriptPtr); /* 0x08026774 */
}; /* RomGbaNpcSpawnListCalls */

u32  RomGbaZeroFillByByte(u8 *ewram, u32 dstAddr, u32 size);
u32  RomGbaByteFill(u8 *ewram, u32 dstAddr, u32 size, u8 val);
void RomGbaZeroFillByEightWordsCb(u32 dstAddr, u32 size,
                                  void (*cpuFastSetFillFn)(void *ctx, u32 fillVal, u32 dstAddr, u32 ctrlWord),
                                  void *ctx);
u32  RomGbaZeroFillByEightWords(u8 *ewram, u32 dstAddr, u32 size);
void RomGbaCopyByEightWordsCb(u32 srcAddr, u32 dstAddr, u32 size,
                              void (*cpuFastSetCopyFn)(void *ctx, u32 srcAddr, u32 dstAddr, u32 ctrlWord),
                              void *ctx);
u32  RomGbaCopyByEightWords(u8 *ewram, const u8 *rom, u32 romSize,
                            u32 srcAddr, u32 dstAddr, u32 size);
void RomGbaHalfwordFillCb(u32 dstAddr, u32 size, u16 val,
                          void (*cpuSetFillFn)(void *ctx, u32 fillVal, u32 dstAddr, u32 ctrlWord),
                          void *ctx);
u32  RomGbaHalfwordFill(u8 *ewram, u32 dstAddr, u32 size, u16 val);

u32  RomGbaObjKind2SpawnCb(u8 *ewram, const u32 params[5],
                           void (*byteFillFn)(void *ctx, u32 dstAddr, u32 size, u8 val),
                           void *ctx);
u32  RomGbaObjKind2Spawn(u8 *ewram, const u32 params[5]);
u32  RomGbaOverlayTaskResetIfTransientCb(u8 *ewram,
                                         void (*zeroFillByWordFn)(void *ctx, u32 dstAddr, u32 size),
                                         void *ctx);
u32  RomGbaOverlayTaskResetIfTransient(u8 *ewram);

u32  RomGbaNpcSpawnEntryCb(u8 *ewram, u32 idx, u32 scriptPtr,
                           u32 (*objKind2SpawnFn)(void *ctx, u32 r0), void *ctx);
u32  RomGbaNpcSpawnListCb(u8 *ewram, const u8 *rom, u32 romSize,
                          u32 slAddr, u32 listAddr, u32 maxEntries,
                          const struct RomGbaNpcSpawnListCalls *calls, void *ctx);
u32  RomGbaMapGroupDispatchCb(const u8 *ewram, u32 slAddr,
                              const u32 *rwTable, u32 rwLen,
                              const u32 *cwTable, u32 cwLen,
                              void (*indirectFn)(void *ctx, u32 target, u32 groupByteOff),
                              void *ctx);
void RomGbaNpcClearListCb(u32 emptyListAddr,
                          void (*npcSpawnListFn)(void *ctx, u32 listAddr), void *ctx);
/* end cprep62 */

/* cprep63 */
struct RomGbaMapColQueryCalls {
    u16 (*cellIndex)(void *ctx, u32 colStateAddr, u32 posAddr);                  /* 0x080273E0 */
    u32 (*binSearch)(void *ctx, u32 colStateAddr, u16 cellIdx);                  /* 0x08026806 */
    u32 (*indirectShapeFn)(void *ctx, u32 target, u32 posAddr, u32 shapeAddr);   /* dat_08027788[type] */
    u32 (*testEventFlag)(void *ctx, u32 flag);                                   /* 0x080250A0 */
}; /* RomGbaMapColQueryCalls */

struct RomGbaChipPackAddCalls {
    void (*writeChipKey)(void *ctx, u32 chipId, u32 code);                       /* 0x080063B4 */
    void (*setEventFlag)(void *ctx, u32 flag);                                   /* 0x0802504C */
    u32  (*getPackSlotAddr)(void *ctx, u32 chipId, u32 code);                    /* 0x080192BC */
    u32  (*addClamped)(void *ctx, u32 slotAddr, u32 qty);                        /* 0x080191AA */
}; /* RomGbaChipPackAddCalls */

struct RomGbaLoadPresetFolderCalls {
    void (*decPack)(void *ctx, u8 presetArg);                                    /* 0x08043128 */
    void (*loadSlot)(void *ctx, u8 presetArg);                                   /* 0x08043154 */
    void (*copySlot)(void *ctx, u32 srcSlot, u32 dstSlot);                       /* 0x08043170 */
}; /* RomGbaLoadPresetFolderCalls */

void RomGbaMoveStepsSetSpeed(u8 *ewram, u16 speed);
u32  RomGbaSub080A6E38(void);
void RomGbaPlayerSetFacingByte(u8 *ewram, u32 slAddr, u8 facing);
void RomGbaPlayerAffineSet(u8 *ewram, u8 sx, u8 sy, u8 rot);
void RomGbaPlayerAffineReset(u8 *ewram);
void RomGbaPlayerAffineAdd(u8 *ewram, s8 dx, s8 dy, s8 dr);
void RomGbaPlayerFlashSet(u8 *ewram, u16 timer);
void RomGbaPlayerFlashClear(u8 *ewram);
u32  RomGbaPlayerGetAnimFrameStatusCb(const u8 *ewram, u32 slAddr,
                                      u32 (*getAnimFrameStatusFn)(void *ctx, u32 playerObj),
                                      void *ctx);
void RomGbaMoveStepsSetPtr(u8 *ewram, u32 ptr);
u32  RomGbaCam2DA1CTestMask(const u8 *ewram, u32 mask);
u8   RomGbaMapMusicLookup(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr, u32 mapMusicTableAddr);
void RomGbaMapMusicPlayCb(const u8 *ewram, u32 slAddr,
                          void (*playMusicFn)(void *ctx, u32 songId), void *ctx);
u16  RomGbaMapColCellIndex(u8 *ewram, u32 colStateAddr, u32 posAddr);
u32  RomGbaMapColBinSearch(const u8 *ewram, const u8 *rom, u32 romSize, u32 colStateAddr, u16 cellIdx);
u32  RomGbaMapColQueryCb(u8 *ewram, const u8 *rom, u32 romSize, u32 posAddr,
                         const u32 *shapeTable, u32 shapeTableLen,
                         const struct RomGbaMapColQueryCalls *calls, void *ctx,
                         u32 *outR1, u32 *outR2);
void RomGbaMapHelper297ACCb(u8 *ewram, u32 val, void (*playSfxFn)(void *ctx, u32 sfxId), void *ctx);
void RomGbaHealFullHp(u8 *ewram, u32 slAddr);
void RomGbaApplyHpMemItemCb(u8 *ewram, u32 slAddr, u32 shift, u32 qty, u32 itemId,
                            u32 (*testEventFlagHLFn)(void *ctx, u32 hi, u32 lo), void *ctx);

u32  RomGbaChipPackSlotAddClamped(u8 *ewram, u32 slotAddr, u32 qty);
u32  RomGbaChipPackSlotAddrCb(const u8 *ewram, u32 slAddr, u32 chipId, u32 code,
                              const u8 *(*getChipCodesFn)(void *ctx, u32 chipId), void *ctx);
u32  RomGbaChipPackAddWithFlagCb(u32 chipId, u32 code, u32 qty,
                                 const struct RomGbaChipPackAddCalls *calls, void *ctx);
void RomGbaPresetFolderDecPackCb(u8 *ewram, u32 slAddr, u8 presetArg,
                                 u32 (*getPackSlotAddrFn)(void *ctx, u32 chipId, u32 code), void *ctx);
void RomGbaPresetFolderLoadSlotCb(u32 presetFoldersAddr, u8 presetArg,
                                  void (*loadFolderFn)(void *ctx, u32 srcAddr, u32 dstFolderSlot), void *ctx);
void RomGbaPresetFolderCopySlotCb(const u8 *ewram, u32 slAddr, u32 srcSlot, u32 dstSlot,
                                  void (*copyWordsFn)(void *ctx, u32 srcAddr, u32 dstAddr, u32 size), void *ctx);
void RomGbaLoadPresetFolderCb(u8 *ewram, u32 slAddr, u8 presetArg,
                              const struct RomGbaLoadPresetFolderCalls *calls, void *ctx);
void RomGbaSub080431CC(u8 *ewram, u32 r0, u32 r1);
/* end cprep63 */

/* cprep64 */
struct RomGbaSaveStatsReset4Calls {
    u32  (*getVar8)(void *ctx, u32 off);                  /* 0x0800D792 */
    u16  (*getVar16)(void *ctx, u32 off);                 /* 0x0800D7A2 */
    void (*saveNaviStatsInit)(void *ctx, u32 slot);       /* 0x0800D67E */
    void (*setVar8)(void *ctx, u32 off, u32 val);         /* 0x0800D78A */
    void (*setVar16)(void *ctx, u32 off, u16 val);        /* 0x0800D79A */
}; /* RomGbaSaveStatsReset4Calls */

struct RomGbaModCardApplyCalls {
    void (*indirectHandler)(void *ctx, u32 target, u32 cardId); /* dat_08041E8C[cardId] */
    void (*applyHpBonus)(void *ctx);                            /* 0x08042FD0 */
    void (*clampStats)(void *ctx);                              /* 0x08042F60 */
}; /* RomGbaModCardApplyCalls */

struct RomGbaBugApplyCalls {
    void (*clearEventFlagHL)(void *ctx, u32 hi, u32 lo);        /* 0x08025064 */
    u32  (*getVar8)(void *ctx, u32 off);                        /* 0x0800D792 (0x08042A94 only) */
    void (*clearBugTable)(void *ctx);                           /* 0x080477DC (0x08042A94 only) */
    u32  (*getBugLevel)(void *ctx, u32 bugId);                  /* 0x08047694 */
    void (*indirectBugHandler)(void *ctx, u32 target, u32 r1, u32 r2); /* dat_08042B18[idx] */
    void (*setEventFlagPair)(void *ctx, u32 hi, u32 lo);        /* 0x08025048 */
}; /* RomGbaBugApplyCalls */

struct RomGbaNaviCustApplyCalls {
    void (*zeroFillByByte)(void *ctx, u32 dstAddr, u32 size);   /* 0x0800090C */
    u32  (*getCmdLineList)(void *ctx);                          /* 0x0804767C -> r7 */
    u32  (*getNonCmdListA)(void *ctx);                          /* 0x08047684 -> r7 */
    u32  (*getNonCmdListB)(void *ctx);                          /* 0x08047688 -> r7 */
    u32  (*getPlacedProgram)(void *ctx, u32 idx);               /* 0x08046DAC -> r7 */
    u32  (*getProgram)(void *ctx, u32 progId);                  /* 0x08046D9C -> r7 */
    void (*indirectHandler)(void *ctx, u32 target, u32 progId); /* dat_08041A50[progId>>2] */
    void (*applyHpBonus)(void *ctx);                            /* 0x08042FD0 */
    void (*clampStats)(void *ctx);                              /* 0x08042F60 */
}; /* RomGbaNaviCustApplyCalls */

struct RomGbaSaveStatsRebuildCalls {
    void (*compileBugs)(void *ctx);                             /* 0x08047344 */
    void (*resetPreserve4)(void *ctx);                          /* 0x08036CC0 */
    void (*hpBonusClear)(void *ctx);                            /* 0x08042FC4 */
    void (*clearEventFlagHL)(void *ctx, u32 hi, u32 lo);        /* 0x08025064 */
    void (*applyInstalled)(void *ctx);                          /* 0x08041974 */
    void (*applyPreBugs)(void *ctx);                            /* 0x08042A94 */
    void (*modCardClearActive)(void *ctx);                      /* 0x08041E50 */
    u32  (*checkCardRefused)(void *ctx, u8 cardId);             /* 0x0800653A */
    void (*modCardSetAndApply)(void *ctx, u8 cardId);           /* 0x08041E6A */
    void (*applyPostBugs)(void *ctx);                           /* 0x08042A58 */
    void (*setEventFlagPair)(void *ctx, u32 hi, u32 lo);        /* 0x08025048 */
}; /* RomGbaSaveStatsRebuildCalls */

void RomGbaNaviStatSet16(u8 *ewram, u32 slAddr, u32 off, u16 val);
void RomGbaNaviStatsInitDefaultsCb(u8 *ewram, u32 statsAddr,
                                   void (*zeroFillByWordFn)(void *ctx, u32 dstAddr, u32 size),
                                   void *ctx);
void RomGbaSaveNaviStatsInitCb(const u8 *ewram, u32 slAddr, u32 slot,
                               void (*initDefaultsFn)(void *ctx, u32 statsAddr), void *ctx);
void RomGbaSaveStatsResetPreserve4Cb(const struct RomGbaSaveStatsReset4Calls *calls, void *ctx);
void RomGbaHpBonusClear(u8 *ewram, u32 slAddr);
void RomGbaModCardClearActive(u8 *ewram, u32 slAddr);
void RomGbaModCardApplyActiveCb(const u8 *ewram, u32 slAddr,
                                const u32 *modCardTable, u32 tableLen,
                                const struct RomGbaModCardApplyCalls *calls, void *ctx);
void RomGbaModCardSetAndApplyCb(u8 *ewram, u32 slAddr, u8 cardId,
                                const u32 *modCardTable, u32 tableLen,
                                const struct RomGbaModCardApplyCalls *calls, void *ctx);
void RomGbaNaviCustClearBugTableCb(const u8 *ewram, u32 slAddr,
                                   void (*zeroFillByByteFn)(void *ctx, u32 dstAddr, u32 size),
                                   void *ctx);
void RomGbaModCardApplyPostBugsCb(const u32 *bugHandlerTable, u32 tableLen,
                                  const struct RomGbaBugApplyCalls *calls, void *ctx);
void RomGbaModCardApplyPreBugsCb(const u32 *bugHandlerTable, u32 tableLen,
                                 const struct RomGbaBugApplyCalls *calls, void *ctx);
u32  RomGbaNaviCustGetProgramAddr(u32 programTableBase, u32 progId);
u32  RomGbaNaviCustGetPlacedProgramAddr(const u8 *ewram, u32 slAddr, u32 idx);
void RomGbaNaviCustApplyInstalledCb(u8 *ewram, const u8 *rom, u32 romSize,
                                    const u32 *handlerTable, u32 handlerTableLen,
                                    const struct RomGbaNaviCustApplyCalls *calls, void *ctx);
void RomGbaSaveStatsRebuildCb(u8 *ewram, u32 slAddr,
                              const struct RomGbaSaveStatsRebuildCalls *calls, void *ctx);
/* end cprep64 */

/* cprep65 */
struct RomGbaModCardCalls {
    void (*varSet8)(void *ctx, u32 off, u32 val);                     /* 0x0800D78A */
    u32  (*varGet8)(void *ctx, u32 off);                              /* 0x0800D792 */
    void (*addBug)(void *ctx, u32 bugId, u32 amt);                    /* 0x080476E0 */
    void (*clearBug)(void *ctx, u32 bugId);                           /* 0x080476EC */
    void (*naviByteSet)(void *ctx, u32 naviSlot, u32 off, u32 val);   /* 0x0800D756 (dat_08042B18 r2!=0) */
    void (*helper2A18)(void *ctx);                                    /* optional override for 0x08042A18 */
    void (*helper2A38)(void *ctx);                                    /* optional override for 0x08042A38 */
}; /* RomGbaModCardCalls */

u32 RomGbaModCardApply(u8 *ewram, u32 slAddr, u32 target, u8 isBlueMoon,
                       const struct RomGbaModCardCalls *calls, void *ctx);
u32 RomGbaModCardBugApply(u8 *ewram, u32 slAddr, u32 target, u8 isBlueMoon,
                          u32 naviSlot, u32 isNaviMode,
                          const struct RomGbaModCardCalls *calls, void *ctx);
/* end cprep65 */

/* cprep66 */
struct RomGbaInterruptIoCalls {
    void (*writeIo16)(void *ctx, u32 ioAddr, u16 val);       /* 0x04000208 REG_IME */
    void (*writeIwram32)(void *ctx, u32 iwramAddr, u32 val); /* 0x03002000 + offset */
}; /* RomGbaInterruptIoCalls */

struct RomGbaStartBattleCalls {
    void (*screenFadeStart)(void *ctx, u32 mode, u32 speed); /* 0x08005AFC */
    void (*objectDeleteKindsByMask)(void *ctx, u32 mask);    /* 0x08003516 */
    void (*stopAllSound)(void *ctx);                         /* 0x080006D4 */
    void (*playSfx)(void *ctx, u32 sfxId);                   /* 0x08000560 */
}; /* RomGbaStartBattleCalls */

void RomGbaClearSceneBuf48AE4Cb(u8 *ewram,
                                void (*zeroFillByWord)(void *ctx, u32 dst, u32 size),
                                void *ctx);
void RomGbaClearSceneBuf2D094Cb(u8 *ewram,
                                void (*zeroFillByWord)(void *ctx, u32 dst, u32 size),
                                void *ctx);
void RomGbaClearSceneBuf2D76CCb(u8 *ewram,
                                void (*zeroFillByWord)(void *ctx, u32 dst, u32 size),
                                void *ctx);
void RomGbaSetInterruptCallbackCb(u32 offset, u32 fnAddr,
                                  const struct RomGbaInterruptIoCalls *calls,
                                  void *ctx);
void RomGbaResetHBlankAndVBlankCallbacksCb(u8 *ewram,
                                           void (*setInterruptCallback)(void *ctx, u32 offset, u32 fnAddr),
                                           void *ctx);
void RomGbaTileAnimClearAllCb(u8 *ewram,
                              void (*zeroFillByWord)(void *ctx, u32 dst, u32 size),
                              void *ctx);
void RomGbaPaletteEffectClearFirst18Cb(u8 *ewram,
                                       void (*zeroFillByWord)(void *ctx, u32 dst, u32 size),
                                       void *ctx);
void RomGbaScreenEffectClearCb(u8 *ewram,
                               void (*zeroFillByWord)(void *ctx, u32 dst, u32 size),
                               void *ctx);
void RomGbaSetMapBgPresetCb(const u8 *rom, u32 romSize,
                            s32 group, u32 mapId,
                            u32 tableLoAddr, u32 tableHiAddr,
                            void (*setBgPreset)(void *ctx, u32 presetId),
                            void *ctx);
void RomGbaStartBattleCb(u8 *ewram, u32 slAddr,
                         u32 encPtr, u32 flags, u32 battleType, u32 saveEnc,
                         u8 r4In,
                         const struct RomGbaStartBattleCalls *calls,
                         void *ctx);
/* end cprep66 */

/* cprep67 */
struct RomGbaPlayMusicCalls {
    void (*mplayAllStop)(void *ctx, u32 songId); /* 0x080005B0 */
    void (*songNumStart)(void *ctx, u32 songId); /* 0x0800059E */
}; /* RomGbaPlayMusicCalls */

struct RomGbaSoundEnqueueCalls {
    void (*soundQueueEnqueue)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3FnPtr); /* 0x0800073C */
}; /* RomGbaSoundEnqueueCalls */

struct RomGbaScreenFxCalls {
    void (*zeroFillByWord)(void *ctx, u32 dst, u32 size);         /* 0x08000938 */
    void (*indirectFn)(void *ctx, u32 targetFn, u32 stateAddr);   /* mov lr, pc; bx r0 */
}; /* RomGbaScreenFxCalls */

void RomGbaPlayMusicCb(u8 *ewram, u32 slAddr, u32 songId,
                       const struct RomGbaPlayMusicCalls *calls,
                       void *ctx);
void RomGbaMPlayAllStopCb(u32 slAddr, u32 r0In, u32 r2In, u32 m4aStopFnPtr,
                          const struct RomGbaSoundEnqueueCalls *calls,
                          void *ctx);
void RomGbaMPlayFadeOutCb(const u8 *rom, u32 romSize, u32 slAddr,
                          u32 playerTableAddr, u32 playerIdx, u32 speed,
                          u32 m4aFadeOutFnPtr,
                          const struct RomGbaSoundEnqueueCalls *calls,
                          void *ctx);
void RomGbaPlayMusicFadedCb(u8 *ewram, u32 slAddr, const u8 *rom, u32 romSize,
                            u32 playerTableAddr,
                            u32 songId, u32 fadeSpeed, u32 playerIdx,
                            const u32 m4aFnPtrs[5],
                            const struct RomGbaSoundEnqueueCalls *calls,
                            void *ctx);
void RomGbaScreenFxStartCb(u8 *ewram, u32 updateFn, u32 stopFn, u32 param,
                           const struct RomGbaScreenFxCalls *calls,
                           void *ctx);
void RomGbaScreenFxStopCb(u8 *ewram,
                          const struct RomGbaScreenFxCalls *calls,
                          void *ctx);
void RomGbaOverlayTaskStartCb(u8 *ewram, const u8 *rom, u32 romSize,
                              u32 overlayTableAddr, u32 taskId,
                              const struct RomGbaScreenFxCalls *calls,
                              void *ctx);
void RomGbaOverlayTaskStopCb(u8 *ewram, const u8 *rom, u32 romSize,
                             u32 overlayTableAddr,
                             const struct RomGbaScreenFxCalls *calls,
                             void *ctx);
/* end cprep67 */

/* cprep68 */
struct RomGbaTileAnimComposeCalls {
    void (*indirectCopyFn)(void *ctx, u32 copyFn, u32 srcAddr, u32 dstAddr); /* dat_08002210[flip] */
    void (*dmaQueuePushMode2)(void *ctx, u32 src, u32 dst, u32 size);        /* 0x0800087C */
}; /* RomGbaTileAnimComposeCalls */

struct RomGbaTileAnimFlagCalls {
    void (*setEventFlag)(void *ctx, u32 flagId);   /* 0x0802504C */
    void (*clearEventFlag)(void *ctx, u32 flagId); /* 0x08025068 */
}; /* RomGbaTileAnimFlagCalls */

void RomGbaTileAnimStartCb(u8 *ewram, const u8 *rom, u32 romSize,
                           u32 descAddr, u32 handlersTableAddr,
                           void (*indirectHandler)(void *ctx, u32 targetFn, u32 framePtr, u32 slotAddr),
                           void *ctx);
void RomGbaTileAnimStopCb(u8 *ewram, u32 slotIdx,
                          void (*paletteEffectStop)(void *ctx, u32 slotIdx),
                          void *ctx);
void RomGbaTileAnimUpdateAllCb(u8 *ewram, const u8 *rom, u32 romSize,
                               u32 stridesTableAddr, u32 handlersTableAddr,
                               void (*indirectHandler)(void *ctx, u32 targetFn, u32 framePtr, u32 slotAddr),
                               void *ctx);
void RomGbaTileAnimHandlerDmaCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                u32 framePtr, u32 slotAddr,
                                void (*dmaQueuePushMode2)(void *ctx, u32 src, u32 dst, u32 size),
                                void *ctx);
void RomGbaTileAnimHandlerPatchMapCb(u8 *ewram, const u8 *rom, u32 romSize,
                                     u32 framePtr, u32 slotAddr,
                                     void (*mapTileStreamFullRedraw)(void *ctx, u32 r5StateAddr),
                                     void *ctx);
void RomGbaTileAnimHandlerComposeCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                    u32 framePtr, u32 slotAddr,
                                    u32 scratchTableAddr, u32 flipTableAddr,
                                    const struct RomGbaTileAnimComposeCalls *calls,
                                    void *ctx);
void RomGbaTileAnimHandlerPalFxCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                  u32 framePtr, u32 slotAddr,
                                  void (*palFxSet)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3, u32 r4),
                                  void *ctx);
void RomGbaTileAnimHandlerSfxCb(const u8 *rom, u32 romSize, u32 framePtr,
                                void (*playSfx)(void *ctx, u32 sfxId),
                                void *ctx);
void RomGbaTileAnimHandlerFlagCb(const u8 *rom, u32 romSize, u32 framePtr,
                                 const struct RomGbaTileAnimFlagCalls *calls,
                                 void *ctx);
void RomGbaPalFxSet(u8 *ewram, u32 r0, u32 r1, u32 r2, u32 slotIdx, u32 r4);
/* end cprep68 */

/* cprep69 */
struct RomGbaNaviCustCompileCalls {
    void (*zeroFillByByte)(void *ctx, u32 dst, u32 size); /* 0x0800090C */
    void (*pass73D4)(void *ctx, u32 ip);                  /* 0x080473D4 */
    void (*pass7458)(void *ctx, u32 ip);                  /* 0x08047458 */
    void (*pass74CC)(void *ctx, u32 ip);                  /* 0x080474CC */
    void (*pass7614)(void *ctx, u32 ip);                  /* 0x08047614 */
    void (*pass7644)(void *ctx, u32 ip);                  /* 0x08047644 */
}; /* RomGbaNaviCustCompileCalls */

struct RomGbaNaviCustPassCalls {
    u32 (*getCell)(void *ctx, u32 x, u32 y);        /* 0x08046F68 -> r0 */
    u32 (*getPlacedProgram)(void *ctx, u32 idx);    /* 0x08046DAC -> r7 */
    u32 (*getProgram)(void *ctx, u32 progId);       /* 0x08046D9C -> r7 */
}; /* RomGbaNaviCustPassCalls */

struct RomGbaNaviCustPass74CCCalls {
    void (*zeroFillByByte)(void *ctx, u32 dst, u32 size); /* 0x0800090C */
    u32  (*getPlacedProgram)(void *ctx, u32 idx);         /* 0x08046DAC -> r7 */
    void (*collectNeighbors)(void *ctx, u32 progId, u32 cx, u32 cy, u32 rot,
                             u32 selfIdx, u32 *ioR8, u32 sb); /* 0x08047588 */
    void (*pass753C)(void *ctx, u32 progId, u32 selfIdx, u32 ip); /* 0x0804753C */
}; /* RomGbaNaviCustPass74CCCalls */

struct RomGbaValidateRegMbCalls {
    u32 (*varGet8)(void *ctx, u32 off);     /* 0x0800D792 */
    u32 (*getChip)(void *ctx, u32 chipId);  /* 0x080190D0 */
}; /* RomGbaValidateRegMbCalls */

void RomGbaNaviCustCompileBugsCb(const u8 *ewram, u32 slAddr,
                                 const struct RomGbaNaviCustCompileCalls *calls,
                                 void *ctx);
void RomGbaNaviCustBugPass73D4Cb(u8 *ewram, const u8 *rom, u32 romSize, u32 ip,
                                 const struct RomGbaNaviCustPassCalls *calls,
                                 void *ctx);
void RomGbaNaviCustBugPass7458Cb(u8 *ewram, const u8 *rom, u32 romSize, u32 ip,
                                 const struct RomGbaNaviCustPassCalls *calls,
                                 void *ctx);
void RomGbaNaviCustBugPass74CCCb(const u8 *ewram, u32 ip,
                                 const struct RomGbaNaviCustPass74CCCalls *calls,
                                 void *ctx);
void RomGbaNaviCustBugPass753CCb(u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 progId, u32 selfIdx, u32 ip,
                                 const struct RomGbaNaviCustPassCalls *calls,
                                 void *ctx);
void RomGbaNaviCustCollectNeighborsCb(u8 *ewram, u32 slAddr,
                                      u32 progId, s32 cx, s32 cy, u32 rot,
                                      u32 selfIdx, u32 *ioR8, u32 sb,
                                      u32 (*rotateShape)(void *ctx, u32 progId, u32 rot),
                                      void *ctx);
void RomGbaNaviCustBugPass7614Cb(u8 *ewram, const u8 *rom, u32 romSize, u32 ip,
                                 const struct RomGbaNaviCustPassCalls *calls,
                                 void *ctx);
void RomGbaNaviCustBugPass7644(u8 *ewram, u32 slAddr, u32 ip);
u32  RomGbaNaviCustRotateShapeCb(const u8 *rom, u32 romSize,
                                 u32 programTableAddr, u32 rotTableAddr,
                                 u32 progId, u32 rot,
                                 void (*indirectRotate)(void *ctx, u32 rotFn, u32 shapeSrcAddr, u32 dstAddr),
                                 void *ctx);
u32  RomGbaNaviCustGetCell(const u8 *ewram, u32 slAddr, u32 x, u32 y);
void RomGbaNaviCustClearBug(u8 *ewram, u32 slAddr, u32 bugId);
void RomGbaNaviCustValidateRegChipMbCb(u8 *ewram, u32 slAddr, const u8 *rom, u32 romSize,
                                       const struct RomGbaValidateRegMbCalls *calls,
                                       void *ctx);
/* end cprep69 */

/* cprep70 */
struct RomGbaTourneyFillCalls {
    u32  (*isNaviTraded)(void *ctx, u8 naviId);                         /* 0x08044618 */
    u32  (*getTertiaryRng)(void *ctx);                                  /* 0x08001B60 */
    void (*halfwordFill)(void *ctx, u32 dst, u32 size, u32 val);        /* 0x080009C4 */
    u32  (*testEventFlag)(void *ctx, u32 flagId);                       /* 0x080250A0 */
    void (*setEventFlag)(void *ctx, u32 flagId);                        /* 0x0802504C */
}; /* RomGbaTourneyFillCalls */

struct RomGbaTourneyDrawCalls {
    void (*halfwordFill)(void *ctx, u32 dst, u32 size, u32 val);                        /* 0x080009C4 */
    u32  (*testEventFlagHL)(void *ctx, u32 hi, u32 lo);                                 /* 0x0802509C */
    u32  (*getTertiaryRng)(void *ctx);                                                  /* 0x08001B60 */
    void (*appendIfAbsent)(void *ctx, u8 id, u32 checkBuf, u32 dstBuf, u32 *ioCnt);     /* 0x080445E4 */
    void (*copyBytes)(void *ctx, u32 src, u32 dst, u32 len);                            /* 0x08000978 */
}; /* RomGbaTourneyDrawCalls */

struct RomGbaFreeTourneySetupCalls {
    void (*clear48A8)(void *ctx);                                 /* 0x080448A8 */
    s32  (*getPositiveSignedRng)(void *ctx);                      /* 0x08001B16 */
    s32  (*biosDivRem)(void *ctx, s32 num, s32 den);              /* svc #6 -> r1 rem */
    void (*setSlot)(void *ctx, u32 id, u32 rank, u32 slotIdx);    /* 0x08044974 */
}; /* RomGbaFreeTourneySetupCalls */

struct RomGbaTourneySoulSwapCalls {
    u32  (*testEventFlagHL)(void *ctx, u32 hi, u32 lo);  /* 0x0802509C */
    s32  (*getPositiveSignedRng)(void *ctx);             /* 0x08001B16 */
    void (*setEventFlagPair)(void *ctx, u32 hi, u32 lo); /* 0x08025048 */
}; /* RomGbaTourneySoulSwapCalls */

struct RomGbaTourneyPickSoulCalls {
    u32 (*checkSoulPairSwap)(void *ctx, u32 tourneyId); /* 0x0804480C -> 0/1 */
    u32 (*testEventFlagHL)(void *ctx, u32 hi, u32 lo);  /* 0x0802509C */
    u32 (*getTertiaryRng)(void *ctx);                   /* 0x08001B60 */
}; /* RomGbaTourneyPickSoulCalls */

struct RomGbaTourneyAdvanceCalls {
    void (*halfwordFill)(void *ctx, u32 dst, u32 size, u32 val); /* 0x080009C4 */
    u32  (*getTertiaryRng)(void *ctx);                           /* 0x08001B60 */
}; /* RomGbaTourneyAdvanceCalls */

void RomGbaTourneyAppendIfAbsent(u8 *ewram, u8 id, u32 checkBuf, u32 dstBuf, u32 *ioCnt);
void RomGbaTourneyFillEntrantsCb(u8 *ewram, const u8 *entrantList, const u8 priorityPair[2],
                                 const struct RomGbaTourneyFillCalls *calls, void *ctx);
void RomGbaTourneyDrawBracketCb(u8 *ewram, const u8 rankTable[11],
                                const struct RomGbaTourneyDrawCalls *calls, void *ctx);
void RomGbaFreeTourneyClear489CCb(void (*zeroFillByEightWords)(void *ctx, u32 dst, u32 size),
                                  void *ctx);
void RomGbaFreeTourneyClearCb(u8 *ewram,
                              void (*zeroFillByEightWords)(void *ctx, u32 dst, u32 size),
                              void *ctx);
void RomGbaFreeTourneySetSlot(u8 *ewram, u32 id, u32 rank, u32 slotIdx);
void RomGbaFreeTourneySetupCb(u8 *ewram, const struct RomGbaFreeTourneySetupCalls *calls, void *ctx);
u32  RomGbaOpenFreeBracketCb(u8 *ewram, u32 slAddr,
                             void (*clear489C)(void *ctx), void *ctx);
u32  RomGbaTourneySoulPairSwapCb(const u8 *ewram, u32 slAddr, u32 tourneyId,
                                 const struct RomGbaTourneySoulSwapCalls *calls, void *ctx);
void RomGbaTourneyPickSoulPairCb(u8 *ewram, u8 isBlueMoon,
                                 const struct RomGbaTourneyPickSoulCalls *calls, void *ctx);
void RomGbaTourneyAdvanceRoundCb(u8 *ewram, u32 tourneyId,
                                 const struct RomGbaTourneyAdvanceCalls *calls, void *ctx);
u32  RomGbaTourneyNextOpponentCb(u8 *ewram, u32 slAddr, const u8 *rom, u32 romSize,
                                 u32 battleTableAddr,
                                 u32 (*getPlaythrough)(void *ctx), void *ctx);
/* end cprep70 */

/* cprep71 */
struct RomGbaChipCodeGateCalls {
    u32 (*chipGate)(void *ctx, u32 chipId);                  /* 0x080063C8 -> 1 on match (Z=1), 0 on mismatch */
    u32 (*getChip)(void *ctx, u32 chipId);                   /* 0x080190D0 -> record addr */
    u32 (*chipPackSlotPtr)(void *ctx, u32 chipId, u32 code); /* 0x080192BC -> EWRAM slot addr */
}; /* RomGbaChipCodeGateCalls */

struct RomGbaChipPackAdd71Calls {
    void (*writeChipKey)(void *ctx, u32 chipId);                                   /* 0x080063B4 */
    void (*setEventFlag)(void *ctx, u32 flagId);                                   /* 0x0802504C */
    u32  (*chipPackSlotPtr)(void *ctx, u32 chipId, u32 code, u32 *outR3);          /* 0x080192BC */
    u32  (*chipPackAddCap99)(void *ctx, u32 slotAddr, u32 qty);                    /* 0x080191AA -> r3 (0/1/2) */
    void (*updateChipHistory)(void *ctx, u32 slotAddr, u32 r3Val);                 /* 0x080431CC */
}; /* RomGbaChipPackAdd71Calls */

struct RomGbaChipPackCountCalls {
    u32 (*chipCodeGate)(void *ctx, u32 chipId, u32 code);    /* 0x080063E8 -> 0 on pass (Z=1), 1 on fail */
    u32 (*chipPackSlotPtr)(void *ctx, u32 chipId, u32 code); /* 0x080192BC -> EWRAM slot addr */
}; /* RomGbaChipPackCountCalls */

struct RomGbaInventoryAddCalls {
    void (*writeItemKey)(void *ctx, u32 itemId); /* 0x08006380 */
    void (*recalcHp)(void *ctx);                 /* 0x0802D508 */
    void (*recalcMemory)(void *ctx);             /* 0x0802D570 */
}; /* RomGbaInventoryAddCalls */

u32  RomGbaChipGate(const u8 *ewram, u32 slAddr, u32 chipId, u8 isBlueMoon, u32 *outMatch);
void RomGbaWriteItemKey(u8 *ewram, u32 slAddr, u32 itemId, u8 isBlueMoon);
u32  RomGbaItemGate(const u8 *ewram, u32 slAddr, u32 itemId, u8 isBlueMoon, u32 *outMatch);
u32  RomGbaChipCodeGateCb(const u8 *ewram, const u8 *rom, u32 romSize,
                          u32 chipId, u32 code,
                          const struct RomGbaChipCodeGateCalls *calls,
                          void *ctx);
u32  RomGbaUnpackFolderEntry(u32 packed, u32 *outCode);
u32  RomGbaChipPackAdd71Cb(u32 chipId, u32 code, u32 qty,
                           const struct RomGbaChipPackAdd71Calls *calls,
                           void *ctx);
u32  RomGbaChipPackCountCb(const u8 *ewram, u32 chipId, u32 code,
                           const struct RomGbaChipPackCountCalls *calls,
                           void *ctx);
u32  RomGbaChipPackCountByIdCb(const u8 *ewram, u32 slAddr, u32 chipId,
                               u32 (*chipGate)(void *ctx, u32 chipId),
                               void *ctx);
u32  RomGbaInventoryAddItemCb(u8 *ewram, u32 slAddr, u32 itemId, u32 count,
                              const struct RomGbaInventoryAddCalls *calls,
                              void *ctx);
u32  RomGbaInventoryGetItemCb(const u8 *ewram, u32 slAddr, u32 itemId,
                              u32 (*itemGate)(void *ctx, u32 itemId),
                              void *ctx);
u32  RomGbaInventoryRecalcMemory(u8 *ewram, u32 slAddr);
/* end cprep71 */

/* cprep72 */
struct RomGbaCsSetFlag1165Calls {
    void (*setEventFlagPair)(void *ctx, u32 hi, u32 lo); /* 0x08025048 */
    void (*csSetState2)(void *ctx);                      /* 0x080431B4 */
}; /* RomGbaCsSetFlag1165Calls */

void RomGbaCsSetFlag1165Cb(u8 *ewram, u32 slAddr,
                           const struct RomGbaCsSetFlag1165Calls *calls,
                           void *ctx);
void RomGbaCsClearFlag1165Cb(void (*clearEventFlagHL)(void *ctx, u32 hi, u32 lo),
                             void *ctx);
u32  RomGbaCsSetState2(u8 *ewram, u32 slAddr);
void RomGbaCsCamStartCb(u8 *ewram, u32 scriptPtr,
                        void (*camSetSource)(void *ctx, u32 mode, u32 ptr),
                        void *ctx);
void RomGbaCsCamStopCb(const u8 *ewram, u32 slAddr,
                       void (*camSetSource)(void *ctx, u32 mode, u32 ptr),
                       void *ctx);
void RomGbaCamSetSource(u8 *ewram, u32 slAddr, u32 mode, u32 ptr);
void RomGbaDialogueCloseCb(u8 *ewram, u32 slAddr,
                           void (*dialogueClearFlags)(void *ctx, u32 mask),
                           void *ctx);
void RomGbaDialogueClearFlags53908(u8 *ewram, u32 mask);
void RomGbaCsNpcSetFacingFlagCb(u8 *ewram, u32 facing,
                                void (*setEventFlagPair)(void *ctx, u32 hi, u32 lo),
                                void *ctx);
u32  RomGbaSetEventFlagLogged1200Cb(u8 *ewram, u32 flag,
                                    void (*setEventFlag)(void *ctx, u32 flagId),
                                    void *ctx);
/* end cprep72 */

/* cprep73 */
struct RomGbaObjInitAllCalls {
    void (*zeroFillByEightWords)(void *ctx, u32 dst, u32 size); /* 0x08000958 */
    void (*loadDefaultObjPalette)(void *ctx);                   /* 0x08002814 */
    void (*init34A8)(void *ctx);                                /* 0x080034A8 */
    void (*init34D0)(void *ctx);                                /* 0x080034D0 */
    void (*init34DA)(void *ctx);                                /* 0x080034DA */
    void (*oamResetObjects)(void *ctx);                         /* 0x080029E0 */
    void (*zeroFillByByte)(void *ctx, u32 dst, u32 size);       /* 0x0800090C */
}; /* RomGbaObjInitAllCalls */

struct RomGbaSpriteCopyPalCalls {
    void (*writeIwram32)(void *ctx, u32 iwramAddr, u32 val);
    void (*indirectBlend)(void *ctx, u32 fnAddr, u32 color, u32 mode, u32 count, u32 dstIwram);
}; /* RomGbaSpriteCopyPalCalls */

void RomGbaObjInitAllCb(const struct RomGbaObjInitAllCalls *calls, void *ctx);
void RomGbaFlushObjPaletteCb(void (*copyByEightWords)(void *ctx, u32 src, u32 dst, u32 size), void *ctx);
void RomGbaLoadDefaultObjPaletteCb(void (*copyByEightWords)(void *ctx, u32 src, u32 dst, u32 size), void *ctx);
void RomGbaMenuSpriteSetCb(u8 *ewram, const u8 *rom, u32 romSize,
                           u32 objAddr, u32 id, u32 fallbackData, u32 menuPtrTableAddr,
                           void (*spriteObjInitFromData)(void *ctx, u32 spAddr, u32 dataPtr),
                           void *ctx);
void RomGbaMenuSpriteSetNoFlagCb(u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 objAddr, u32 id, u32 fallbackData, u32 menuPtrTableAddr,
                                 void (*spriteObjInitFromData)(void *ctx, u32 spAddr, u32 dataPtr),
                                 void *ctx);
void RomGbaMenuSpriteSetMugshotCb(u8 *ewram, const u8 *rom, u32 romSize,
                                  u32 objAddr, u32 id, u32 mugshotTableAddr,
                                  void (*spriteObjInitFromData)(void *ctx, u32 spAddr, u32 dataPtr),
                                  void *ctx);
void RomGbaSpriteGlobalSet294C(u8 *ewram);
void RomGbaSpriteGlobalClear29B0(u8 *ewram);
void RomGbaSpriteGlobalRead2A04(u8 *ewram, u32 idx);
void RomGbaSpriteCopyPaletteCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 spAddr,
                               const struct RomGbaSpriteCopyPalCalls *calls, void *ctx);
void RomGbaSpriteQueueTileUploadCb(u8 *ewram, const u8 *rom, u32 romSize, u32 spAddr,
                                   void (*dmaQueuePushMode2)(void *ctx, u32 src, u32 dst, u32 size),
                                   void *ctx);
void RomGbaOamResetObjectsCb(u8 *ewram,
                             void (*wordFill)(void *ctx, u32 dst, u32 size, u32 val),
                             void *ctx);
void RomGbaSpriteSetAffineParamsRawCb(const u8 *ewram, u32 spAddr,
                                      u32 angle, u32 scaleX, u32 scaleY,
                                      void (*oamAffineSetMatrix)(void *ctx, u32 angle, u32 scaleX, u32 scaleY, u32 slot),
                                      void *ctx);
void RomGbaSpriteSetAffineParamsCb(const u8 *ewram, u32 objAddr,
                                   u32 angle, u32 scaleX, u32 scaleY,
                                   void (*oamAffineSetMatrix)(void *ctx, u32 angle, u32 scaleX, u32 scaleY, u32 slot),
                                   void *ctx);
void RomGbaSpriteSetMode2Bits(u8 *ewram, u32 objAddr);
void RomGbaSpriteClearModeBits(u8 *ewram, u32 objAddr);
u32  RomGbaSpriteGetBlendState(const u8 *ewram, u32 slAddr, u32 objAddr, u32 *outModeBits);
u32  RomGbaSpriteIsSemiTransparent(const u8 *ewram, u32 objAddr);
u32  RomGbaSpriteAllocAffineRawCb(u8 *ewram, u32 spAddr,
                                  u32 (*oamAffinePoolAlloc)(void *ctx), void *ctx);
u32  RomGbaSpriteAllocAffineCb(u8 *ewram, u32 objAddr,
                               u32 (*oamAffinePoolAlloc)(void *ctx), void *ctx);
u32  RomGbaOamAffinePoolAlloc(u8 *ewram);
void RomGbaOamAffineSetMatrixCb(u8 *ewram, const u8 *rom, u32 romSize,
                                u32 angle, u32 scaleX, u32 scaleY, u32 slot,
                                u32 sinTableAddr, u32 cosTableAddr,
                                u32 (*div256Fn)(void *ctx, u32 denom), void *ctx);
u32  RomGbaSpriteIsFlag3Bit3(const u8 *ewram, u32 objAddr);
u32  RomGbaSpriteFrameTileCount(const u8 *ewram, const u8 *rom, u32 romSize, u32 spAddr);
void RomGbaSpriteGetScreenPos(const u8 *ewram, u32 objAddr, u32 out[3]);
void RomGbaSpriteSetFlag16Bit1(u8 *ewram, u32 objAddr);
void RomGbaSpriteClearFlag16Bit1(u8 *ewram, u32 objAddr);
u32  RomGbaSpriteGetSubOamMask(const u8 *ewram, u32 objAddr);
void RomGbaSpriteSetField30(u8 *ewram, u32 objAddr, u32 val);
void RomGbaSpriteSetPalettePtr(u8 *ewram, u32 objAddr, u32 val);
void RomGbaSpriteClearFlag3Bit5(u8 *ewram, u32 objAddr);
void RomGbaSpriteSetFlag16Bits23(u8 *ewram, u32 objAddr, u32 val);
void RomGbaObjKind0DeleteCb(u8 *ewram, u32 objAddr,
                            void (*spriteObjFreeAffine)(void *ctx, u32 objAddr), void *ctx);
void RomGbaObjKind2DeleteCb(u8 *ewram, u32 objAddr,
                            void (*spriteObjFreeAffine)(void *ctx, u32 objAddr), void *ctx);
/* end cprep73 */

/* cprep74 */
struct RomGbaCollWorkSetupCalls {
    u32  (*buildMask12EF6)(void *ctx, u32 side, u32 arg); /* 0x08012EF6 */
    u32  (*timeStop)(void *ctx);                          /* 0x08007948 */
    void (*finalize12860)(void *ctx, u32 workAddr);       /* 0x08012860 */
}; /* RomGbaCollWorkSetupCalls */

struct RomGbaCollWorkStampCalls {
    s32  (*sideToDir0AB8A)(void *ctx, u32 side);                  /* 0x0800AB8A */
    u32  (*stamp12980)(void *ctx, u32 x, u32 y, u32 workAddr);    /* 0x08012980 */
    void (*mark09ADC)(void *ctx, u32 x, u32 y);                   /* 0x08009ADC */
    void (*panelHit12A98)(void *ctx, u32 x, u32 y, u32 workAddr); /* 0x08012A98 */
    void (*panelElem13058)(void *ctx, u32 x, u32 y, u32 workAddr);/* 0x08013058 */
}; /* RomGbaCollWorkStampCalls */

struct RomGbaCollPanelElemCalls {
    u32  (*panelGetPtr)(void *ctx, u32 x, u32 y);            /* 0x08009ABC */
    void (*setPanelType)(void *ctx, u32 x, u32 y, u32 type); /* 0x08009DC4 */
}; /* RomGbaCollPanelElemCalls */

struct RomGbaHitEffectCalls {
    void (*spawnHit14620)(void *ctx, u32 kind, u32 x, u32 y, u32 z, u32 fx); /* 0x08014620 */
    void (*postEffectE2140)(void *ctx);                                      /* 0x080E2140 */
}; /* RomGbaHitEffectCalls */

struct RomGbaNaviValueC208Calls {
    u32 (*naviByte)(void *ctx, u32 r5, u32 off);   /* 0x0800D7CA */
    u32 (*isFlat406A4)(void *ctx, u32 r5);         /* 0x080406A4 */
}; /* RomGbaNaviValueC208Calls */

struct RomGbaDimChipStoreCalls {
    u32  (*timeFreezeSlotGet)(void *ctx, u32 slot);          /* 0x080090FE */
    void (*tail90D4)(void *ctx, u32 r0, u32 r1, u32 r2);     /* b _080090D4 */
}; /* RomGbaDimChipStoreCalls */

u32  RomGbaCollWorkAllocCb(u8 *ewram, u32 slAddr, u32 r5,
                           void (*zeroFillByWord)(void *ctx, u32 dst, u32 size),
                           void *ctx);
void RomGbaCollWorkSetupCb(u8 *ewram, u32 workAddr, u32 r1, u32 r2, u32 r3, u32 r5,
                           const struct RomGbaCollWorkSetupCalls *calls, void *ctx);
void RomGbaCollWorkStampCb(const u8 *ewram, const u8 *rom, u32 romSize,
                           u32 r5, u32 patternTableAddr,
                           const struct RomGbaCollWorkStampCalls *calls, void *ctx);
void RomGbaCollPanelHitCb(u8 *ewram, u32 slAddr, u32 x, u32 y, u32 workAddr,
                          void (*pairCheck12AE0)(void *ctx, u32 a, u32 b), void *ctx);
void RomGbaCollPanelElementCb(const u8 *ewram, u32 x, u32 y, u32 workAddr,
                              const struct RomGbaCollPanelElemCalls *calls, void *ctx);
void RomGbaHitEffectCb(const u8 *ewram, u32 r5,
                       const struct RomGbaHitEffectCalls *calls, void *ctx);
void RomGbaCollSetEffect(u8 *ewram, u32 r5, u32 val);
void RomGbaCollSetEffectFromObj(u8 *ewram, u32 r5);
u32  RomGbaObjPanelInBoundsCb(const u8 *ewram, u32 r5,
                              u32 (*panelInBounds)(void *ctx, u32 x, u32 y), void *ctx);
u32  RomGbaNaviValueC208Cb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r5,
                           u32 waitTableAddr, u32 flatTableAddr,
                           const struct RomGbaNaviValueC208Calls *calls, void *ctx);
void RomGbaHitboxRowC3FCCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r5,
                           u32 tableAddr, u32 out[2],
                           u32 (*getStatusBits12F96)(void *ctx, u32 r5), void *ctx);
void RomGbaAiClearRequestBits(u8 *ewram, u32 r5, u32 mask);
void RomGbaGlobalSetBits4C(u8 *ewram, u32 mask);
void RomGbaGlobalClearBits4C(u8 *ewram, u32 mask);
void RomGbaDimChipStoreByteCb(u8 *ewram, u32 r0, u32 r1, u32 r2,
                              const struct RomGbaDimChipStoreCalls *calls, void *ctx);
u32  RomGbaXorSideByte(const u8 *ewram, u32 slAddr, u32 r0);
void RomGbaStoreWordByIndex(u8 *ewram, u32 idx, u32 val);
u32  RomGbaAiFlagByteGet(const u8 *ewram, u32 r5);
void RomGbaAiFlagByteSet(u8 *ewram, u32 r5);
u32  RomGbaAiChargeCountCb(u8 *ewram, u32 r5,
                           u32 (*battleGetMode)(void *ctx), void *ctx);
void RomGbaBattleGetFormSprite(const u8 *rom, u32 romSize, u32 formId, u32 r1,
                               u32 spriteTableAddr, u32 out[2]);
void RomGbaObjClearByte19(u8 *ewram, u32 r5);
/* end cprep74 */

/* cprep75 */
struct RomGbaMsOp08Calls {
    u32 (*readU8)(void *ctx, u32 pc, u32 off);     /* 0x0802AF80 (optional; NULL reads code[off]) */
    u32 (*getItemCount)(void *ctx, u32 itemId);    /* 0x0802D4A8 */
    u32 (*readU32)(void *ctx, u32 pc, u32 off);    /* 0x0802AFB4 (optional; NULL reads code[off..]) */
}; /* RomGbaMsOp08Calls */

struct RomGbaMsOp09Calls {
    u32 (*readU8)(void *ctx, u32 pc, u32 off);                    /* 0x0802AF80 */
    u32 (*readU16)(void *ctx, u32 pc, u32 off);                   /* 0x0802AF94 */
    u32 (*chipPackCountById)(void *ctx, u32 chipId);              /* 0x0801922C */
    u32 (*chipPackCount)(void *ctx, u32 chipId, u32 chipCode);    /* 0x08019214 */
    u32 (*readU32)(void *ctx, u32 pc, u32 off);                   /* 0x0802AFB4 */
}; /* RomGbaMsOp09Calls */

struct RomGbaMsOp0CCalls {
    u32 (*getMapCol)(void *ctx, u32 posAddr, u32 *outR1); /* 0x080276F2 (returns r0, writes r1) */
    u32 (*readU8)(void *ctx, u32 pc, u32 off);            /* 0x0802AF80 */
    u32 (*readU32)(void *ctx, u32 pc, u32 off);           /* 0x0802AFB4 */
}; /* RomGbaMsOp0CCalls */

struct RomGbaMsOp17Calls {
    u32 (*readU32)(void *ctx, u32 pc, u32 off);    /* 0x0802AFB4 */
    u32 (*screenFadeCheck)(void *ctx);             /* 0x08005B7C (Z=1 / 0 -> jump) */
}; /* RomGbaMsOp17Calls */

struct RomGbaMsOp18Calls {
    u32 (*readU32)(void *ctx, u32 pc, u32 off);    /* 0x0802AFB4 */
    u32 (*screenEffectIsActive)(void *ctx);        /* 0x0800266C */
}; /* RomGbaMsOp18Calls */

struct RomGbaMsOp19Calls {
    u32 (*readU32)(void *ctx, u32 pc, u32 off);    /* 0x0802AFB4 */
    u32 (*camWaitCheck)(void *ctx, u32 arg0);      /* 0x0802DA1C */
}; /* RomGbaMsOp19Calls */

struct RomGbaMsOp1ACalls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);            /* 0x0802AF80 */
    void (*screenFadeStart)(void *ctx, u32 mode, u32 spd); /* 0x08005AFC */
}; /* RomGbaMsOp1ACalls */

struct RomGbaMsOp22Calls {
    u32  (*readU32)(void *ctx, u32 pc, u32 off);           /* 0x0802AFB4 */
    void (*indirectFn)(void *ctx, u32 target, u32 arg0);   /* bx r4 */
}; /* RomGbaMsOp22Calls */

struct RomGbaMsOp23Calls {
    u32  (*readU32)(void *ctx, u32 pc, u32 off);              /* 0x0802AFB4 */
    void (*startCutscene)(void *ctx, u32 script, u32 arg1);   /* 0x0802BD10 */
}; /* RomGbaMsOp23Calls */

struct RomGbaCsOp04Calls {
    u32 (*readU8)(void *ctx, u32 pc, u32 off);     /* 0x0802AF80 */
    u32 (*dialogueIsBusy)(void *ctx, u32 mask);    /* 0x08053918 */
}; /* RomGbaCsOp04Calls */

struct RomGbaCsOp05Calls {
    u32 (*readU8)(void *ctx, u32 pc, u32 off);     /* 0x0802AF80 */
    u32 (*getSubA6F4C)(void *ctx);                 /* 0x080A6F4C */
}; /* RomGbaCsOp05Calls */

struct RomGbaCsOp06Calls {
    u32 (*getSubA6E38)(void *ctx);                 /* 0x080A6E38 */
}; /* RomGbaCsOp06Calls */

struct RomGbaCsOp07Calls {
    u32 (*screenFadeCheck)(void *ctx);             /* 0x08005B7C */
}; /* RomGbaCsOp07Calls */

struct RomGbaCsOp0BCalls {
    u32 (*screenEffectIsActive)(void *ctx);        /* 0x0800266C */
}; /* RomGbaCsOp0BCalls */

struct RomGbaCsOp0CCalls {
    u32 (*camWaitCheck)(void *ctx, u32 arg0);      /* 0x0802DA1C */
}; /* RomGbaCsOp0CCalls */

struct RomGbaCsOp0FCalls {
    u32 (*overlayTaskIsActive)(void *ctx);         /* 0x080038C0 */
}; /* RomGbaCsOp0FCalls */

u32 RomGbaMsOp08_JumpIfItemCountInRangeCb(const u8 *code, u32 *ioPc,
                                          const struct RomGbaMsOp08Calls *calls, void *ctx);
u32 RomGbaMsOp09_JumpIfChipPackCountInRangeCb(const u8 *code, u32 *ioPc,
                                              const struct RomGbaMsOp09Calls *calls, void *ctx);
u32 RomGbaMsOp0C_JumpIfMapColEqCb(const u8 *ewram, u32 slAddr, const u8 *code, u32 *ioPc,
                                  const struct RomGbaMsOp0CCalls *calls, void *ctx);
u32 RomGbaMsOp0D_JumpIfMapColNeCb(const u8 *ewram, u32 slAddr, const u8 *code, u32 *ioPc,
                                  const struct RomGbaMsOp0CCalls *calls, void *ctx);
u32 RomGbaMsOp17_JumpIfFadeNotBusyCb(const u8 *code, u32 *ioPc,
                                     const struct RomGbaMsOp17Calls *calls, void *ctx);
u32 RomGbaMsOp18_JumpIfScreenEffectActiveCb(const u8 *code, u32 *ioPc,
                                            const struct RomGbaMsOp18Calls *calls, void *ctx);
u32 RomGbaMsOp19_JumpIfCamWaitActiveCb(const u8 *code, u32 *ioPc,
                                       const struct RomGbaMsOp19Calls *calls, void *ctx);
u32 RomGbaMsOp1A_StartScreenFadeCb(const u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                                   const struct RomGbaMsOp1ACalls *calls, void *ctx);
u32 RomGbaMsOp22_CallNativeCb(const u8 *code, u32 *ioPc,
                              const struct RomGbaMsOp22Calls *calls, void *ctx);
u32 RomGbaMsOp23_StartCutsceneCb(const u8 *code, u32 *ioPc,
                                 const struct RomGbaMsOp23Calls *calls, void *ctx);
u32 RomGbaCsOp04_WaitDialogueMaskCb(const u8 *code, u32 *ioPc,
                                    const struct RomGbaCsOp04Calls *calls, void *ctx);
u32 RomGbaCsOp05_WaitSubA6F4CEqCb(const u8 *code, u32 *ioPc,
                                  const struct RomGbaCsOp05Calls *calls, void *ctx);
u32 RomGbaCsOp06_WaitSubA6E38ZeroCb(u32 *ioPc,
                                    const struct RomGbaCsOp06Calls *calls, void *ctx);
u32 RomGbaCsOp07_WaitFadeDoneCb(u32 *ioPc,
                                const struct RomGbaCsOp07Calls *calls, void *ctx);
u32 RomGbaCsOp0B_WaitScreenEffectDoneCb(u32 *ioPc,
                                        const struct RomGbaCsOp0BCalls *calls, void *ctx);
u32 RomGbaCsOp0C_WaitCam2DA1CCb(u32 *ioPc,
                                const struct RomGbaCsOp0CCalls *calls, void *ctx);
u32 RomGbaCsOp0F_WaitOverlayTaskDoneCb(u32 *ioPc,
                                       const struct RomGbaCsOp0FCalls *calls, void *ctx);
u32 RomGbaScreenFxIsActive(const u8 *ewram);
u32 RomGbaOverlayTaskIsActive(const u8 *ewram);
/* end cprep75 */

/* cprep76 */
struct RomGbaMsOp29Calls {
    u32  (*readU32)(void *ctx, u32 pc, u32 off);     /* 0x0802AFB4 */
    void (*tileAnimStart)(void *ctx, u32 arg0);      /* 0x08002048 */
}; /* RomGbaMsOp29Calls */

struct RomGbaMsOp2ACalls {
    u32  (*readU32)(void *ctx, u32 pc, u32 off);     /* 0x0802AFB4 */
    void (*tileAnimStartList)(void *ctx, u32 arg0);  /* 0x08002500 */
}; /* RomGbaMsOp2ACalls */

struct RomGbaMsOp2BCalls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);      /* 0x0802AF80 */
    void (*tileAnimStop)(void *ctx, u32 slot);       /* 0x08002098 */
}; /* RomGbaMsOp2BCalls */

struct RomGbaMsOp32Calls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);      /* 0x0802AF80 */
    void (*mapHelper297AC)(void *ctx, u32 val);      /* 0x080297AC */
}; /* RomGbaMsOp32Calls */

struct RomGbaMsOp3DCalls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);             /* 0x0802AF80 */
    u32  (*readU32)(void *ctx, u32 pc, u32 off);            /* 0x0802AFB4 */
    void (*objectSpawnList)(void *ctx, u32 listAddr);       /* 0x080034E4 */
    void (*objectDeleteKindsByMask)(void *ctx, u32 mask);   /* 0x08003516 */
}; /* RomGbaMsOp3DCalls */

struct RomGbaMsOp2CCalls {
    u32  (*readU16)(void *ctx, u32 pc, u32 off);     /* 0x0802AF94 */
    void (*playSfx)(void *ctx, u32 sfxId);           /* 0x08000560 */
}; /* RomGbaMsOp2CCalls */

struct RomGbaMsOp2DCalls {
    s32  (*readS16)(void *ctx, u32 pc, u32 off);     /* 0x0802AFA2 */
    void (*sub2BCCC)(void *ctx);                     /* 0x0802BCCC */
    void (*sub2BD00)(void *ctx);                     /* 0x0802BD00 */
    void (*playMusic)(void *ctx, u32 song);          /* 0x08000568 */
}; /* RomGbaMsOp2DCalls */

struct RomGbaMsOp2ECalls {
    u32  (*readU16)(void *ctx, u32 pc, u32 off);                     /* 0x0802AF94 */
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                      /* 0x0802AF80 */
    void (*playMusicFaded)(void *ctx, u32 song, u32 arg1, u32 arg2); /* 0x080005F2 */
}; /* RomGbaMsOp2ECalls */

struct RomGbaMsOp2FCalls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);            /* 0x0802AF80 */
    void (*musicFadeOut)(void *ctx, u32 arg0, u32 arg1);   /* 0x080005DA */
}; /* RomGbaMsOp2FCalls */

struct RomGbaMsOp30Calls {
    void (*stopAllSound)(void *ctx);                 /* 0x080006D4 */
}; /* RomGbaMsOp30Calls */

struct RomGbaMsOp31Calls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);           /* 0x0802AF80 */
    void (*itemAdd)(void *ctx, u32 itemId, u32 qty);      /* 0x0802D42C */
    void (*itemRemove)(void *ctx, u32 itemId, u32 qty);   /* 0x0802D488 */
}; /* RomGbaMsOp31Calls */

struct RomGbaMsOp34Calls {
    u32  (*readU32)(void *ctx, u32 pc, u32 off);                        /* 0x0802AFB4 */
    void (*screenEffectStart)(void *ctx, u32 arg0, u32 arg1, u32 arg2); /* 0x08002614 */
}; /* RomGbaMsOp34Calls */

struct RomGbaMsOp35Calls {
    void (*screenEffectStop)(void *ctx);             /* 0x08002630 */
}; /* RomGbaMsOp35Calls */

struct RomGbaMsOp37Calls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);      /* 0x0802AF80 */
    void (*overlayTaskStart)(void *ctx, u32 taskId); /* 0x08003808 */
}; /* RomGbaMsOp37Calls */

struct RomGbaMsOp38Calls {
    void (*overlayTaskStop)(void *ctx);              /* 0x08003834 */
}; /* RomGbaMsOp38Calls */

struct RomGbaMsOp39Calls {
    void (*fn0800F59C)(void *ctx);                   /* 0x0800F59C */
}; /* RomGbaMsOp39Calls */

struct RomGbaMsOp3ACalls {
    void (*saveStatsRebuild)(void *ctx);             /* 0x08035130 */
    void (*sub2D4C4)(void *ctx);                     /* 0x0802D4C4 */
}; /* RomGbaMsOp3ACalls */

struct RomGbaMsOp3BCalls {
    void (*sub0800D67E)(void *ctx, u32 arg0);        /* 0x0800D67E */
}; /* RomGbaMsOp3BCalls */

struct RomGbaMsOp3CCalls {
    void (*resetPreserve4)(void *ctx);               /* 0x08036CC0 */
    void (*fn0800F59C)(void *ctx);                   /* 0x0800F59C */
}; /* RomGbaMsOp3CCalls */

struct RomGbaMsOp3ECalls {
    u32  (*readU16)(void *ctx, u32 pc, u32 off);        /* 0x0802AF94 */
    u32  (*readU8)(void *ctx, u32 pc, u32 off);         /* 0x0802AF80 */
    void (*setFlagLogged1200)(void *ctx, u32 flagId);   /* 0x0802519C */
}; /* RomGbaMsOp3ECalls */

struct RomGbaMsOp3FCalls {
    u32  (*readU16)(void *ctx, u32 pc, u32 off);     /* 0x0802AF94 */
    void (*writeChipKey)(void *ctx, u32 keyId);      /* 0x080063B4 */
}; /* RomGbaMsOp3FCalls */

u32 RomGbaMsOp29_TileAnimStartCb(const u8 *code, u32 *ioPc,
                                 const struct RomGbaMsOp29Calls *calls, void *ctx);
u32 RomGbaMsOp2A_TileAnimStartListCb(const u8 *code, u32 *ioPc,
                                     const struct RomGbaMsOp2ACalls *calls, void *ctx);
u32 RomGbaMsOp2B_TileAnimStopCb(const u8 *code, u32 *ioPc,
                                const struct RomGbaMsOp2BCalls *calls, void *ctx);
u32 RomGbaMsOp32_MapHelper297ACCb(const u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                                  const struct RomGbaMsOp32Calls *calls, void *ctx);
u32 RomGbaMsOp3D_ObjectSpawnOrDeleteCb(const u8 *code, u32 *ioPc,
                                       const struct RomGbaMsOp3DCalls *calls, void *ctx);
u32 RomGbaMsOp2C_PlaySfxCb(const u8 *code, u32 *ioPc,
                           const struct RomGbaMsOp2CCalls *calls, void *ctx);
u32 RomGbaMsOp2D_PlayMusicCb(const u8 *code, u32 *ioPc,
                             const struct RomGbaMsOp2DCalls *calls, void *ctx);
u32 RomGbaMsOp2E_PlayMusicFadedCb(const u8 *code, u32 *ioPc,
                                  const struct RomGbaMsOp2ECalls *calls, void *ctx);
u32 RomGbaMsOp2F_MusicFadeOutCb(u8 *ewram, u32 slAddr, const u8 *code, u32 *ioPc,
                                const struct RomGbaMsOp2FCalls *calls, void *ctx);
u32 RomGbaMsOp30_StopAllSoundCb(u32 *ioPc,
                                const struct RomGbaMsOp30Calls *calls, void *ctx);
u32 RomGbaMsOp31_ItemAddOrRemoveCb(const u8 *code, u32 *ioPc,
                                   const struct RomGbaMsOp31Calls *calls, void *ctx);
u32 RomGbaMsOp34_ScreenEffectStartCb(const u8 *code, u32 *ioPc,
                                     const struct RomGbaMsOp34Calls *calls, void *ctx);
u32 RomGbaMsOp35_ScreenEffectStopCb(u32 *ioPc,
                                    const struct RomGbaMsOp35Calls *calls, void *ctx);
u32 RomGbaMsOp37_OverlayTaskStartCb(const u8 *code, u32 *ioPc,
                                    const struct RomGbaMsOp37Calls *calls, void *ctx);
u32 RomGbaMsOp38_OverlayTaskStopCb(u32 *ioPc,
                                   const struct RomGbaMsOp38Calls *calls, void *ctx);
u32 RomGbaMsOp39_Call0800F59CCb(u32 *ioPc,
                                const struct RomGbaMsOp39Calls *calls, void *ctx);
u32 RomGbaMsOp3A_Call08035130And2D4C4Cb(u32 *ioPc,
                                        const struct RomGbaMsOp3ACalls *calls, void *ctx);
u32 RomGbaMsOp3B_Call0800D67ECb(u32 *ioPc,
                                const struct RomGbaMsOp3BCalls *calls, void *ctx);
u32 RomGbaMsOp3C_Call08036CC0And0F59CCb(u32 *ioPc,
                                        const struct RomGbaMsOp3CCalls *calls, void *ctx);
u32 RomGbaMsOp3E_SetFlagLoggedRangeCb(const u8 *code, u32 *ioPc,
                                      const struct RomGbaMsOp3ECalls *calls, void *ctx);
u32 RomGbaMsOp3F_WriteChipKeyCb(const u8 *code, u32 *ioPc,
                                const struct RomGbaMsOp3FCalls *calls, void *ctx);
/* end cprep76 */

/* cprep77 */
struct RomGbaCsOp36Calls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                    /* 0x0802AF80 */
    void (*openCustomDialogue)(void *ctx, u32 archAddr, u32 idx);  /* 0x0804E3B4 */
}; /* RomGbaCsOp36Calls */

struct RomGbaCsOp37Calls {
    void (*closeDialogue)(void *ctx);                              /* 0x0804E558 */
}; /* RomGbaCsOp37Calls */

struct RomGbaCsOp38Calls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                    /* 0x0802AF80 */
    void (*setDialogueFlag)(void *ctx, u32 flag);                  /* 0x080538F8 */
    void (*clearDialogueFlag)(void *ctx, u32 flag);                /* 0x08053908 */
}; /* RomGbaCsOp38Calls */

struct RomGbaCsOp39Calls {
    u32  (*getChoiceResult)(void *ctx);                            /* 0x08053928 */
    u32  (*readU32)(void *ctx, u32 pc, u32 off);                   /* 0x0802AFB4 */
}; /* RomGbaCsOp39Calls */

struct RomGbaCsOp3ACalls {
    u32  (*readU32)(void *ctx, u32 pc, u32 off);                   /* 0x0802AFB4 */
    void (*lz77UnCompVram)(void *ctx, u32 srcAddr, u32 dstAddr);   /* 0x08111894 */
}; /* RomGbaCsOp3ACalls */

struct RomGbaCsOp49Calls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                    /* 0x0802AF80 */
    u32  (*readU32)(void *ctx, u32 pc, u32 off);                   /* 0x0802AFB4 */
    void (*objectSpawnList)(void *ctx, u32 listAddr);              /* 0x080034E4 */
    void (*objectDeleteKindsByMask)(void *ctx, u32 mask);          /* 0x08003516 */
    void (*sub08026748)(void *ctx, u32 arg0);                      /* 0x08026748 */
    void (*sub0802A3D2)(void *ctx);                                /* 0x0802A3D2 */
    void (*sub0802A410)(void *ctx);                                /* 0x0802A410 */
    void (*sub0802A438)(void *ctx);                                /* 0x0802A438 */
}; /* RomGbaCsOp49Calls */

struct RomGbaCsOp48Calls {
    u32  (*readU32)(void *ctx, u32 pc, u32 off);                   /* 0x0802AFB4 */
    u32  (*indirectFn)(void *ctx, u32 target);                     /* bx r4 (Z=1/0 advances) */
}; /* RomGbaCsOp48Calls */

struct RomGbaCsOp4ACalls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                    /* 0x0802AF80 */
    u32  (*readU32)(void *ctx, u32 pc, u32 off);                   /* 0x0802AFB4 */
    u32  (*warp2)(void *ctx, u32 arg0, u32 arg1);                  /* 0x08005664 */
    void (*warp)(void *ctx, u32 arg0);                             /* 0x08005572 */
    void (*sub08005760)(void *ctx, u32 r0, u32 r1);                /* 0x08005760 */
}; /* RomGbaCsOp4ACalls */

struct RomGbaCsOp50Calls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                    /* 0x0802AF80 */
    u32  (*readU32)(void *ctx, u32 pc, u32 off);                   /* 0x0802AFB4 */
    void (*camSubVmStart)(void *ctx, u32 ptr);                     /* 0x0802BDE8 */
    void (*camSubVmStop)(void *ctx);                               /* 0x0802BDFA */
}; /* RomGbaCsOp50Calls */

struct RomGbaCsOp51Calls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                    /* 0x0802AF80 */
    u32  (*storyBattle)(void *ctx, u32 id);                        /* 0x08007BEC */
    void (*startBattle)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3);/* 0x08005544 */
    void (*sub0802A4C8)(void *ctx, u32 id);                        /* 0x0802A4C8 */
}; /* RomGbaCsOp51Calls */

struct RomGbaCsOp52Calls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                    /* 0x0802AF80 */
    void (*startTournament)(void *ctx, u32 id);                    /* 0x08043FA0 */
}; /* RomGbaCsOp52Calls */

struct RomGbaCsOp53Calls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                    /* 0x0802AF80 */
    void (*advanceRound)(void *ctx, u32 arg0);                     /* 0x08044640 */
    void (*nextOpponent)(void *ctx);                               /* 0x08044744 */
}; /* RomGbaCsOp53Calls */

struct RomGbaCsOp54Calls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                    /* 0x0802AF80 */
    void (*openBracket)(void *ctx, u32 a0, u32 a1, u32 a2);        /* 0x08005792 */
}; /* RomGbaCsOp54Calls */

struct RomGbaCsOp56Calls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                    /* 0x0802AF80 */
    void (*cameraShake)(void *ctx, u32 a0, u32 a1);                /* 0x0802608C */
}; /* RomGbaCsOp56Calls */

struct RomGbaCsOp57Calls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                    /* 0x0802AF80 */
    void (*fn080430AC)(void *ctx, u32 a0);                         /* 0x080430AC */
}; /* RomGbaCsOp57Calls */

struct RomGbaCsOp58Calls {
    void (*fn080431B4)(void *ctx);                                 /* 0x080431B4 */
}; /* RomGbaCsOp58Calls */

struct RomGbaCsOp59Calls {
    void (*fn08043190)(void *ctx);                                 /* 0x08043190 */
}; /* RomGbaCsOp59Calls */

struct RomGbaCsOp5ACalls {
    void (*fn080431A8)(void *ctx);                                 /* 0x080431A8 */
}; /* RomGbaCsOp5ACalls */

struct RomGbaCsOp5BCalls {
    void (*resetHBlankVBlank)(void *ctx);                          /* 0x08001E94 */
}; /* RomGbaCsOp5BCalls */

struct RomGbaCsOp64Calls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                    /* 0x0802AF80 */
    void (*setTradedNavi)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3); /* 0x0800EB98 */
}; /* RomGbaCsOp64Calls */

u32  RomGbaCsOp36_OpenDialogueCb(const u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                                 const struct RomGbaCsOp36Calls *calls, void *ctx);
u32  RomGbaCsOp37_CloseDialogueCb(u32 *ioPc,
                                  const struct RomGbaCsOp37Calls *calls, void *ctx);
u32  RomGbaCsOp38_DialogueFlagCb(const u8 *code, u32 *ioPc,
                                 const struct RomGbaCsOp38Calls *calls, void *ctx);
u32  RomGbaCsOp39_JumpChoiceCb(const u8 *code, u32 *ioPc,
                               const struct RomGbaCsOp39Calls *calls, void *ctx);
u32  RomGbaCsOp3A_LoadTextArchiveCb(u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                                    const struct RomGbaCsOp3ACalls *calls, void *ctx);
u32  RomGbaCsOp49_SceneOrMapReloadCb(const u8 *code, u32 *ioPc,
                                     const struct RomGbaCsOp49Calls *calls, void *ctx);
u32  RomGbaCsOp48_CallNativeCb(const u8 *code, u32 *ioPc,
                               const struct RomGbaCsOp48Calls *calls, void *ctx);
u32  RomGbaCsOp4A_WarpCb(const u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                         const struct RomGbaCsOp4ACalls *calls, void *ctx);
u32  RomGbaCsOp50_StartOrStopCamSubVmCb(u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                                        const struct RomGbaCsOp50Calls *calls, void *ctx);
u32  RomGbaCsOp51_StoryBattleCb(const u8 *code, u32 *ioPc,
                                const struct RomGbaCsOp51Calls *calls, void *ctx);
u32  RomGbaCsOp52_StartTournamentCb(const u8 *code, u32 *ioPc,
                                    const struct RomGbaCsOp52Calls *calls, void *ctx);
u32  RomGbaCsOp53_AdvanceRoundCb(const u8 *code, u32 *ioPc,
                                 const struct RomGbaCsOp53Calls *calls, void *ctx);
u32  RomGbaCsOp54_OpenBracketCb(const u8 *code, u32 *ioPc,
                                const struct RomGbaCsOp54Calls *calls, void *ctx);
u32  RomGbaCsOp56_CameraShakeCb(const u8 *code, u32 *ioPc,
                                const struct RomGbaCsOp56Calls *calls, void *ctx);
u32  RomGbaCsOp57_Call080430ACCb(const u8 *code, u32 *ioPc,
                                 const struct RomGbaCsOp57Calls *calls, void *ctx);
u32  RomGbaCsOp58_GsSetState2Cb(u32 *ioPc,
                                const struct RomGbaCsOp58Calls *calls, void *ctx);
u32  RomGbaCsOp59_SetFlag1165Cb(u32 *ioPc,
                                const struct RomGbaCsOp59Calls *calls, void *ctx);
u32  RomGbaCsOp5A_ClearFlag1165Cb(u32 *ioPc,
                                  const struct RomGbaCsOp5ACalls *calls, void *ctx);
u32  RomGbaCsOp5B_ResetHBlankVBlankCb(u32 *ioPc,
                                      const struct RomGbaCsOp5BCalls *calls, void *ctx);
u32  RomGbaCsOp64_SetTradedNaviCb(const u8 *code, u32 *ioPc,
                                  const struct RomGbaCsOp64Calls *calls, void *ctx);
void RomGbaOpenBracketTransition(u8 *ewram, u32 slAddr, u32 r0, u32 r1, u32 r2);
u32  RomGbaBattleSetSideTradedNavi(u8 *ewram, u32 side, u32 slot, u32 naviId, u32 extra);
/* end cprep77 */

/* cprep78 */
struct RomGbaCsOp34Calls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                    /* 0x0802AF80 */
}; /* RomGbaCsOp34Calls */

struct RomGbaCsOp35Calls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                    /* 0x0802AF80 */
}; /* RomGbaCsOp35Calls */

struct RomGbaCsOp3BCalls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                    /* 0x0802AF80 */
    void (*indirectFn)(void *ctx, u32 target);                     /* bx r0 */
}; /* RomGbaCsOp3BCalls */

struct RomGbaCsOp3CCalls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                    /* 0x0802AF80 */
    void (*indirectFn)(void *ctx, u32 target, u32 arg0);           /* bx r3 */
}; /* RomGbaCsOp3CCalls */

struct RomGbaCsOp3DCalls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                                /* 0x0802AF80 */
    s32  (*readS16)(void *ctx, u32 pc, u32 off);                               /* 0x0802AFA2 */
    u32  (*testWaitBit)(void *ctx, u32 bit);                                   /* 0x0802D084 */
    void (*setWaitBit)(void *ctx, u32 bit);                                    /* 0x0802D064 */
    void (*clearWaitBit)(void *ctx, u32 bit);                                  /* 0x0802D074 */
    void (*indirectFn)(void *ctx, u32 target, u32 x, u32 y, u32 z);            /* bx r3 */
}; /* RomGbaCsOp3DCalls */

struct RomGbaCsOp3ECalls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                                /* 0x0802AF80 */
    u32  (*readU16)(void *ctx, u32 pc, u32 off);                               /* 0x0802AF94 */
    u32  (*getPlayerFacing)(void *ctx);                                        /* 0x080A6EDC */
    u32  (*testWaitBit)(void *ctx, u32 bit);                                   /* 0x0802D084 */
    void (*setWaitBit)(void *ctx, u32 bit);                                    /* 0x0802D064 */
    void (*clearWaitBit)(void *ctx, u32 bit);                                  /* 0x0802D074 */
    void (*movePlayer)(void *ctx, u32 dx, u32 dy, u32 dz);                     /* 0x080A6E0A */
}; /* RomGbaCsOp3ECalls */

struct RomGbaCsOp3FCalls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                    /* 0x0802AF80 */
    void (*setMoveStepsSpeed)(void *ctx, u32 speed);               /* 0x080A6E28 */
}; /* RomGbaCsOp3FCalls */

struct RomGbaCsOp40Calls {
    u32  (*readU32)(void *ctx, u32 pc, u32 off);                   /* 0x0802AFB4 */
    void (*setMoveStepsPtr)(void *ctx, u32 ptr);                   /* 0x080A6FF4 */
}; /* RomGbaCsOp40Calls */

struct RomGbaCsOp41Calls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                    /* 0x0802AF80 */
    s32  (*readS8)(void *ctx, u32 pc, u32 off);                    /* 0x0802AF88 */
    void (*setScale)(void *ctx, u32 a0, u32 a1, u32 a2);           /* 0x080A6EEC */
    void (*resetScale)(void *ctx);                                 /* 0x080A6EE6 */
    u32  (*testWaitBit)(void *ctx, u32 bit);                       /* 0x0802D084 */
    void (*setWaitBit)(void *ctx, u32 bit);                        /* 0x0802D064 */
    void (*clearWaitBit)(void *ctx, u32 bit);                      /* 0x0802D074 */
    void (*addScale)(void *ctx, u32 a0, u32 a1, u32 a2);           /* 0x080A6F00 */
}; /* RomGbaCsOp41Calls */

struct RomGbaCsOp42Calls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                    /* 0x0802AF80 */
    u32  (*readU16)(void *ctx, u32 pc, u32 off);                   /* 0x0802AF94 */
    void (*setFlash)(void *ctx, u32 timer);                        /* 0x080A6F1A */
    void (*clearFlash)(void *ctx);                                 /* 0x080A6F18 */
}; /* RomGbaCsOp42Calls */

struct RomGbaCsOpFacingCalls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                    /* 0x0802AF80 */
    u32  (*getPlayerFacing)(void *ctx);                            /* 0x080A6EDC */
    void (*setPlayerFacing)(void *ctx, u32 facing);                /* 0x080A6D7C */
}; /* RomGbaCsOpFacingCalls */

struct RomGbaCsOpCopyNpcCalls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                    /* 0x0802AF80 */
    void (*setPlayerPos)(void *ctx, u32 x, u32 y, u32 z);          /* 0x080A6DD0 */
    void (*setPlayerFacing)(void *ctx, u32 facing);                /* 0x080A6D7C */
    void (*sub080A6ED2)(void *ctx, u32 arg0);                      /* 0x080A6ED2 */
}; /* RomGbaCsOpCopyNpcCalls */

struct RomGbaCsOpObj5DispCalls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                    /* 0x0802AF80 */
    u32  (*indirectFn)(void *ctx, u32 target, u32 param);          /* bx r3 */
}; /* RomGbaCsOpObj5DispCalls */

struct RomGbaCsOp43Calls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                                        /* 0x0802AF80 */
    u32  (*readU16)(void *ctx, u32 pc, u32 off);                                       /* 0x0802AF94 */
    u32  (*readU32)(void *ctx, u32 pc, u32 off);                                       /* 0x0802AFB4 */
    u32  (*spawnObjKind5)(void *ctx, u32 a0, u32 x, u32 y, u32 z, u32 a4);             /* 0x08004460 */
}; /* RomGbaCsOp43Calls */

struct RomGbaCsOp44Calls {
    u32  (*readU8)(void *ctx, u32 pc, u32 off);                                        /* 0x0802AF80 */
    u32  (*readU16)(void *ctx, u32 pc, u32 off);                                       /* 0x0802AF94 */
    u32  (*readU32)(void *ctx, u32 pc, u32 off);                                       /* 0x0802AFB4 */
    void (*getPlayerPos)(void *ctx, u32 *outX, u32 *outY, u32 *outZ);                  /* 0x080A6DDA */
    u32  (*spawnObjKind5)(void *ctx, u32 a0, u32 x, u32 y, u32 z, u32 a4);             /* 0x08004460 */
}; /* RomGbaCsOp44Calls */

struct RomGbaCsOp46Calls {
    void (*deleteObjKind5)(void *ctx, u32 objAddr);                /* 0x0800449A */
}; /* RomGbaCsOp46Calls */

u32 RomGbaCsOp34_WriteNpcPtrByteCb(u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                                   const struct RomGbaCsOp34Calls *calls, void *ctx);
u32 RomGbaCsOp35_WriteVmByteCb(u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                               const struct RomGbaCsOp35Calls *calls, void *ctx);
u32 RomGbaCsOp3B_NpcActionTable15Cb(const u8 *code, u32 *ioPc,
                                    const u8 *rom, u32 romSize, u8 isBlueMoon,
                                    const struct RomGbaCsOp3BCalls *calls, void *ctx);
u32 RomGbaCsOp3C_NpcParamTable4Cb(const u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                                  const u8 *rom, u32 romSize, u8 isBlueMoon,
                                  const struct RomGbaCsOp3CCalls *calls, void *ctx);
u32 RomGbaCsOp3D_MoveOrSetPosCb(u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                                const u8 *rom, u32 romSize, u8 isBlueMoon,
                                const struct RomGbaCsOp3DCalls *calls, void *ctx);
u32 RomGbaCsOp3E_MoveAlongFacingCb(u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                                   const u8 *rom, u32 romSize, u8 isBlueMoon,
                                   const struct RomGbaCsOp3ECalls *calls, void *ctx);
u32 RomGbaCsOp3F_SetMoveStepsSpeedCb(const u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                                     const struct RomGbaCsOp3FCalls *calls, void *ctx);
u32 RomGbaCsOp40_SetMoveStepsPtrCb(const u8 *code, u32 *ioPc,
                                   const struct RomGbaCsOp40Calls *calls, void *ctx);
u32 RomGbaCsOp41_PlayerScaleAffineCb(u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                                     const struct RomGbaCsOp41Calls *calls, void *ctx);
u32 RomGbaCsOp42_PlayerFlashTimerCb(const u8 *code, u32 *ioPc,
                                    const struct RomGbaCsOp42Calls *calls, void *ctx);
u32 RomGbaCsOp_SetPlayerFacingCb(const u8 *ewram, u32 vmAddr, const u8 *code, u32 *ioPc,
                                 const struct RomGbaCsOpFacingCalls *calls, void *ctx);
u32 RomGbaCsOp_CopyNpcPosToPlayerCb(const u8 *ewram, const u8 *code, u32 *ioPc,
                                    const struct RomGbaCsOpCopyNpcCalls *calls, void *ctx);
u32 RomGbaCsOp_ObjKind5DispatchCb(const u8 *code, u32 *ioPc,
                                  const u8 *rom, u32 romSize, u8 isBlueMoon,
                                  const struct RomGbaCsOpObj5DispCalls *calls, void *ctx);
u32 RomGbaCsOp43_SpawnObjKind5Cb(u8 *ewram, u32 vmAddr, u32 r4Param, const u8 *code, u32 *ioPc,
                                 const struct RomGbaCsOp43Calls *calls, void *ctx);
u32 RomGbaCsOp44_SpawnObjKind5RelCb(u8 *ewram, u32 vmAddr, u32 r4Param, const u8 *code, u32 *ioPc,
                                    const struct RomGbaCsOp44Calls *calls, void *ctx);
u32 RomGbaCsOp45_SpawnObjKind5AtSlotCb(u8 *ewram, u32 vmAddr, u32 r4Param, const u8 *code, u32 *ioPc,
                                       const struct RomGbaCsOp43Calls *calls, void *ctx);
u32 RomGbaCsOp46_DeleteObjKind5Cb(u8 *ewram, u32 vmAddr, u32 r4Param, u32 *ioPc,
                                  const struct RomGbaCsOp46Calls *calls, void *ctx);
u32 RomGbaCsOp47_DeleteObjKind5AllCb(u8 *ewram, u32 vmAddr, u32 *ioPc,
                                     const struct RomGbaCsOp46Calls *calls, void *ctx);
u32 RomGbaPlayerGetFacing(const u8 *ewram, u32 slAddr);
u32 RomGbaPlayerGetPos(const u8 *ewram, u32 slAddr, u32 *outX, u32 *outY, u32 *outZ);
/* end cprep78 */

/* cprep79 */
struct RomGbaBattleQueueAction7Calls {
    void (*setAction)(void *ctx, u32 action, u32 actorAddr);       /* 0x0800C9AC */
    void (*postQueue080EB1D8)(void *ctx, u32 actorAddr);           /* 0x080EB1D8 */
}; /* RomGbaBattleQueueAction7Calls */

struct RomGbaBattleChipAttackEndCalls {
    void (*aiRequestsClear)(void *ctx, u32 mask, u32 actorAddr);   /* 0x0800BFC0 */
    void (*clearAtkState)(void *ctx, u32 actorAddr);               /* 0x0800BDAA */
    void (*clearStatusBits)(void *ctx, u32 mask, u32 actorAddr);   /* 0x08012F8C */
}; /* RomGbaBattleChipAttackEndCalls */

struct RomGbaBattleAttackEndCalls {
    void (*aiRequestsClear)(void *ctx, u32 mask, u32 actorAddr);   /* 0x0800BFC0 */
    void (*clearAtkState)(void *ctx, u32 actorAddr);               /* 0x0800BDAA */
    void (*clearStatusBits)(void *ctx, u32 mask, u32 actorAddr);   /* 0x08012F8C */
}; /* RomGbaBattleAttackEndCalls */

struct RomGbaObjSpriteStepT1Calls {
    u32  (*pauseByte)(void *ctx);                                  /* 0x080078EC */
    u32  (*timeStop)(void *ctx);                                   /* 0x08007948 */
    void (*setAnimIndexAlt)(void *ctx, u32 anim, u32 actorAddr);   /* 0x08002E10 */
    void (*iwramSprite632C)(void *ctx, u32 actorAddr);             /* 0x0800283C */
    void (*spriteUpdate)(void *ctx, u32 actorAddr);                /* 0x0800285C */
}; /* RomGbaObjSpriteStepT1Calls */

struct RomGbaObjSpriteStepT3Calls {
    u32  (*pauseByte)(void *ctx);                                  /* 0x080078EC */
    void (*setAnimIndexAlt)(void *ctx, u32 anim, u32 actorAddr);   /* 0x08002E10 */
    void (*iwramSprite632C)(void *ctx, u32 actorAddr);             /* 0x0800283C */
    void (*spriteUpdate)(void *ctx, u32 actorAddr);                /* 0x0800285C */
}; /* RomGbaObjSpriteStepT3Calls */

struct RomGbaObjSpriteStepActiveCalls {
    u32  (*timeStop)(void *ctx);                                   /* 0x08007948 */
    void (*setAnimIndexAlt)(void *ctx, u32 anim, u32 actorAddr);   /* 0x08002E10 */
    void (*iwramSprite632C)(void *ctx, u32 actorAddr);             /* 0x0800283C */
    void (*spriteUpdate)(void *ctx, u32 actorAddr);                /* 0x0800285C */
}; /* RomGbaObjSpriteStepActiveCalls */

struct RomGbaBattleActorSyncPanelFromWorldCalls {
    void (*worldToPanel)(void *ctx, u32 x, u32 y, u32 z,
                         u32 *outCol, u32 *outRow);                /* 0x0800AB20 */
}; /* RomGbaBattleActorSyncPanelFromWorldCalls */

struct RomGbaBattleHudDispatchCalls {
    void (*indirectFn)(void *ctx, u32 target, u32 hudAddr);        /* bx r0 (r5=0x020363F0) */
}; /* RomGbaBattleHudDispatchCalls */

struct RomGbaBattleSideCanAppearCalls {
    u32 (*appearBitsGet)(void *ctx);                               /* 0x080019C0 */
}; /* RomGbaBattleSideCanAppearCalls */

struct RomGbaBattleSideCanActCalls {
    u32 (*getSideAi)(void *ctx, u32 side);                         /* 0x0800BFF4 */
    u32 (*appearBitsGet)(void *ctx);                               /* 0x080019C0 */
}; /* RomGbaBattleSideCanActCalls */

struct RomGbaHandQueueAdvanceCalls {
    u32 (*getHandQueue)(void *ctx, u32 side);                      /* 0x0800BFEA */
}; /* RomGbaHandQueueAdvanceCalls */

struct RomGbaBattlePausedBlinkCalls {
    u32 (*getBattleFlags)(void *ctx);                              /* 0x08007A8C */
    u32 (*appearBitsGet)(void *ctx);                               /* 0x080019C0 */
}; /* RomGbaBattlePausedBlinkCalls */

void RomGbaBattleSetAction(u8 *ewram, u32 r0, u32 r5);
void RomGbaBattleQueueAction7Cb(u8 *ewram, u32 r0, u32 r1, u32 r2, u32 r5,
                                const struct RomGbaBattleQueueAction7Calls *calls, void *ctx);
void RomGbaBattleChipAttackEndCb(u8 *ewram, u32 r5,
                                 const struct RomGbaBattleChipAttackEndCalls *calls, void *ctx);
void RomGbaBattleAttackEndCb(u8 *ewram, u32 r5, u32 r7,
                             const struct RomGbaBattleAttackEndCalls *calls, void *ctx);
void RomGbaNaviCustVarSet8(u8 *ewram, u32 slAddr, u32 off, u32 val);
void RomGbaObjSpriteStepT1Cb(u8 *ewram, u32 r5,
                             const struct RomGbaObjSpriteStepT1Calls *calls, void *ctx);
void RomGbaObjSpriteStepT3Cb(u8 *ewram, u32 r5,
                             const struct RomGbaObjSpriteStepT3Calls *calls, void *ctx);
void RomGbaObjSpriteStepActiveCb(u8 *ewram, u32 r5,
                                 const struct RomGbaObjSpriteStepActiveCalls *calls, void *ctx);
s32  RomGbaBattleActorFacingSign(const u8 *ewram, u32 r5);
void RomGbaBattleActorSyncPanelFromWorldCb(u8 *ewram, u32 r5,
                                           const struct RomGbaBattleActorSyncPanelFromWorldCalls *calls,
                                           void *ctx);
u32  RomGbaNaviPaletteIndex(const u8 *ewram, const u8 *rom, u32 romSize, u32 r0, u32 r5);
void RomGbaBattleHudMaskedDispatchCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r0,
                                     const struct RomGbaBattleHudDispatchCalls *calls, void *ctx);
void RomGbaBattleHudDirectDispatchCb(const u8 *rom, u32 romSize, u32 r0,
                                     const struct RomGbaBattleHudDispatchCalls *calls, void *ctx);
u32  RomGbaSideRecordGet(u32 side);
u32  RomGbaPauseByte(const u8 *ewram, u32 slAddr);
u32  RomGbaBattleSideCanAppearCb(u32 side,
                                 const struct RomGbaBattleSideCanAppearCalls *calls, void *ctx);
u32  RomGbaBattleSideCanActCb(const u8 *ewram, u32 side,
                              const struct RomGbaBattleSideCanActCalls *calls, void *ctx);
void RomGbaHandQueueAdvanceCb(u8 *ewram, u32 r5,
                              const struct RomGbaHandQueueAdvanceCalls *calls, void *ctx);
void RomGbaBattlePausedBlinkCb(u8 *ewram, u32 slAddr, u32 r5,
                               const struct RomGbaBattlePausedBlinkCalls *calls, void *ctx);
/* end cprep79 */

/* cprep80 */
struct RomGbaBattlePickRandomPanelCalls {
    u32 (*collectMatchingExcept)(void *ctx, u32 reqMask, u32 forbidMask,
                                 u32 actorAddr, u8 *outBuf, u32 outCap); /* 0x08009FC4 */
    u32 (*rngNext)(void *ctx);                                           /* 0x08001B16 */
    s32 (*biosDivRem)(void *ctx, s32 num, s32 denom);                    /* svc #6 */
}; /* RomGbaBattlePickRandomPanelCalls */

struct RomGbaBattlePickRandomRelPatternCalls {
    s32 (*actorFacingSign)(void *ctx, u32 actorAddr);                    /* 0x0800AB88 */
    u32 (*panelMatch)(void *ctx, u32 col, u32 row,
                      u32 reqMask, u32 forbidMask);                      /* 0x08009EAC */
    u32 (*rngNext)(void *ctx);                                           /* 0x08001B16 */
    s32 (*biosDivRem)(void *ctx, s32 num, s32 denom);                    /* svc #6 */
}; /* RomGbaBattlePickRandomRelPatternCalls */

struct RomGbaPanelCollectMatchingExceptCalls {
    u32 (*panelFlagsGet)(void *ctx, u32 col, u32 row);                   /* 0x08009A86 */
}; /* RomGbaPanelCollectMatchingExceptCalls */

struct RomGbaPanelMatchCalls {
    u32 (*panelMatch)(void *ctx, u32 col, u32 row,
                      u32 reqMask, u32 forbidMask);                      /* 0x08009EAC */
}; /* RomGbaPanelMatchCalls */

struct RomGbaPanelCollectFrontlineOwnedCalls {
    s32 (*sideToFacingSign)(void *ctx, u32 side);                        /* 0x0800AB8A */
    u32 (*panelGet)(void *ctx, u32 col, u32 row);                        /* 0x08009ABC */
    u32 (*panelMatch)(void *ctx, u32 col, u32 row,
                      u32 reqMask, u32 forbidMask);                      /* 0x08009EAC */
}; /* RomGbaPanelCollectFrontlineOwnedCalls */

struct RomGbaPanelMutCalls {
    u32  (*panelGet)(void *ctx, u32 col, u32 row);                       /* 0x08009ABC */
    void (*playSfx)(void *ctx, u32 sfxId);                               /* 0x08000560 */
}; /* RomGbaPanelMutCalls */

struct RomGbaPanelSetOwnerCalls {
    u32  (*panelGet)(void *ctx, u32 col, u32 row);                       /* 0x08009ABC */
    void (*panelRefreshFlags)(void *ctx, u32 col, u32 row);              /* 0x08009ADC */
}; /* RomGbaPanelSetOwnerCalls */

struct RomGbaActorOnFloorCalls {
    u32 (*panelIsFloor)(void *ctx, u32 col, u32 row);                    /* 0x08009ED8 */
}; /* RomGbaActorOnFloorCalls */

struct RomGbaActorApplyPanelPatternCalls {
    void (*panelPattern)(void *ctx, u32 col, u32 row,
                         u32 patIdx, u32 side);                          /* 0x08009EF6 */
}; /* RomGbaActorApplyPanelPatternCalls */

struct RomGbaPanelPatternCalls {
    void (*panelApply08009DA0)(void *ctx, u32 col, u32 row);             /* 0x08009DA0 */
}; /* RomGbaPanelPatternCalls */

u32  RomGbaBattlePickRandomPanelCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r5,
                                   u32 *outCol, u32 *outRow,
                                   const struct RomGbaBattlePickRandomPanelCalls *calls, void *ctx);
u32  RomGbaBattlePickRandomRelPatternCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                        u32 r0, u32 r1, u32 r2, u32 r3, u32 r4, u32 r5,
                                        u32 *outCol, u32 *outRow,
                                        const struct RomGbaBattlePickRandomRelPatternCalls *calls, void *ctx);
u32  RomGbaPanelCollectMatchingExceptCb(const u8 *ewram, u32 r2, u32 r3, u32 r5,
                                        u8 *outBuf, u32 outCap,
                                        const struct RomGbaPanelCollectMatchingExceptCalls *calls, void *ctx);
u32  RomGbaPanelCollectExceptRowCb(u32 skipRow, u32 r2, u32 r3, u8 *outBuf, u32 outCap,
                                   const struct RomGbaPanelMatchCalls *calls, void *ctx);
u32  RomGbaPanelCollectColCb(u32 col, u32 r2, u32 r3, u8 *outBuf, u32 outCap,
                             const struct RomGbaPanelMatchCalls *calls, void *ctx);
u32  RomGbaPanelCollectRowCb(u32 row, u32 r2, u32 r3, u8 *outBuf, u32 outCap,
                             const struct RomGbaPanelMatchCalls *calls, void *ctx);
u32  RomGbaPanelCollectFrontlineOwnedCb(const u8 *ewram, u32 side, u32 r2, u32 r3,
                                        u8 *outBuf, u32 outCap,
                                        const struct RomGbaPanelCollectFrontlineOwnedCalls *calls, void *ctx);
u32  RomGbaPanelCrackCb(u8 *ewram, u32 col, u32 row,
                        const struct RomGbaPanelMutCalls *calls, void *ctx);
u32  RomGbaPanelBreakFreeCb(u8 *ewram, u32 col, u32 row,
                            const struct RomGbaPanelMutCalls *calls, void *ctx);
u32  RomGbaPanelBreakOrCrackCb(u8 *ewram, u32 col, u32 row,
                               const struct RomGbaPanelMutCalls *calls, void *ctx);
void RomGbaPanelSetOwnerCb(u8 *ewram, u32 col, u32 row, u32 owner,
                           const struct RomGbaPanelSetOwnerCalls *calls, void *ctx);
void RomGbaPanelBlinkSet(u8 *ewram, u32 col, u32 row, u32 r2, u32 r3);
void RomGbaPanelBlinkClearBit40(u8 *ewram, u32 col, u32 row);
u32  RomGbaActorOnFloorCb(const u8 *ewram, u32 r5,
                          const struct RomGbaActorOnFloorCalls *calls, void *ctx);
void RomGbaActorApplyPanelPatternCb(const u8 *ewram, u32 r5,
                                    const struct RomGbaActorApplyPanelPatternCalls *calls, void *ctx);
void RomGbaPanelPatternCb(const u8 *rom, u32 romSize,
                          u32 baseCol, u32 baseRow, u32 patIdx, u32 side,
                          const struct RomGbaPanelPatternCalls *calls, void *ctx);
void RomGbaObstacleRegistryAdd(u8 *ewram, u32 slAddr, u32 r0, u32 r1, u32 r2);
void RomGbaObstacleRegistryRemove(u8 *ewram, u32 slAddr, u32 r5);
/* end cprep80 */

/* cprep81 */
struct RomGbaPrestepCalls {
    u32  (*getBattleFlags)(void *ctx);                                   /* 0x08007A8C */
    void (*clearPaletteBank)(void *ctx, u32 actorAddr);                  /* 0x08002E44 */
    void (*sub080129FC)(void *ctx, u32 actorAddr);                       /* 0x080129FC */
    u32  (*sub08007A12)(void *ctx);                                      /* 0x08007A12 */
    u32  (*getStatusBits)(void *ctx, u32 actorAddr);                     /* 0x08012F96 */
    void (*lavaPanelStep)(void *ctx, u32 actorAddr);                     /* 0x0801309E */
    void (*barrierStepAndAbsorb)(void *ctx, u32 actorAddr);              /* 0x08012DF8 */
    void (*poisonAndGrassStep)(void *ctx, u32 actorAddr);                /* 0x08012FF2 */
    void (*sub080132E6)(void *ctx, u32 actorAddr);                       /* 0x080132E6 */
    void (*sub0801335A)(void *ctx, u32 actorAddr);                       /* 0x0801335A */
    void (*setStatusFlag2)(void *ctx, u32 mask, u32 actorAddr);          /* 0x08012F9C */
    void (*clearStatusFlag2)(void *ctx, u32 mask, u32 actorAddr);        /* 0x08012FA6 */
    void (*collCheckStunHit)(void *ctx, u32 actorAddr);                  /* 0x0800B08E */
    void (*sub08013470)(void *ctx, u32 actorAddr);                       /* 0x08013470 */
    void (*sub0801324A)(void *ctx, u32 actorAddr);                       /* 0x0801324A */
    void (*sub08013288)(void *ctx, u32 actorAddr);                       /* 0x08013288 */
    void (*sumHitSlotsHolyPanel)(void *ctx, u32 actorAddr);              /* 0x0800AC3A */
    void (*sub080133C0)(void *ctx, u32 actorAddr);                       /* 0x080133C0 */
    void (*invisibleHit)(void *ctx, u32 actorAddr);                      /* 0x0800C110 */
    void (*sub08013548)(void *ctx, u32 actorAddr);                       /* 0x08013548 */
    void (*sub0800B0F6)(void *ctx, u32 actorAddr);                       /* 0x0800B0F6 */
}; /* RomGbaPrestepCalls */

struct RomGbaStepBeginCalls {
    u32  (*getBattleFlags)(void *ctx);                                   /* 0x08007A8C */
    void (*clearPaletteBank)(void *ctx, u32 actorAddr);                  /* 0x08002E44 */
    void (*sub080129FC)(void *ctx, u32 actorAddr);                       /* 0x080129FC */
    u32  (*sub08007A12)(void *ctx);                                      /* 0x08007A12 */
    u32  (*getStatusBits)(void *ctx, u32 actorAddr);                     /* 0x08012F96 */
    void (*lavaPanelStep)(void *ctx, u32 actorAddr);                     /* 0x0801309E */
    void (*sub0801335A)(void *ctx, u32 actorAddr);                       /* 0x0801335A */
    void (*setStatusFlag2)(void *ctx, u32 mask, u32 actorAddr);          /* 0x08012F9C */
    void (*clearStatusFlag2)(void *ctx, u32 mask, u32 actorAddr);        /* 0x08012FA6 */
    void (*sub0800AC72)(void *ctx, u32 actorAddr);                       /* 0x0800AC72 */
    void (*sub0800B0F6)(void *ctx, u32 actorAddr);                       /* 0x0800B0F6 */
}; /* RomGbaStepBeginCalls */

struct RomGbaEffectPatternCalls {
    s32  (*sideToFacingSign)(void *ctx, u32 side);                       /* 0x0800AB8A */
    u32  (*panelValid)(void *ctx, u32 col, u32 row);                     /* 0x08009E98 */
    u32  (*panelMatch)(void *ctx, u32 col, u32 row,
                       u32 reqMask, u32 forbidMask);                     /* 0x08009EAC */
    void (*panelToWorld)(void *ctx, u32 col, u32 row,
                         u32 *outX, u32 *outY);                          /* 0x0800AB3E */
    void (*spawnEffect)(void *ctx, u32 wx, u32 wy, u32 extra,
                        u32 effectId, u32 actorAddr);                    /* 0x080E18EE */
}; /* RomGbaEffectPatternCalls */

struct RomGbaLavaPanelStepCalls {
    u32  (*timeStop)(void *ctx);                                         /* 0x08007948 */
    u32  (*getStatusBits)(void *ctx, u32 actorAddr);                     /* 0x08012F96 */
    u32  (*panelGet)(void *ctx, u32 col, u32 row);                       /* 0x08009ABC */
    u32  (*elemWeakness)(void *ctx, u32 targetElem, u32 atkElem);        /* 0x08012C94 */
    void (*setPanelType)(void *ctx, u32 col, u32 row, u32 ptype);        /* 0x08009DC4 */
    void (*panelToWorld)(void *ctx, u32 col, u32 row,
                         u32 *outX, u32 *outY);                          /* 0x0800AB3E */
    void (*jitterCoords)(void *ctx, u32 range, u32 *ioX, u32 y, u32 *ioZ); /* 0x08014620 */
    void (*spawnLavaFx)(void *ctx, u32 wx, u32 wy, u32 wz,
                        u32 kind, u32 actorAddr);                        /* 0x080E2140 */
}; /* RomGbaLavaPanelStepCalls */

struct RomGbaBarrierStepAndAbsorbCalls {
    u32 (*timeStop)(void *ctx);                                          /* 0x08007948 */
    u32 (*panelGet)(void *ctx, u32 col, u32 row);                        /* 0x08009ABC */
}; /* RomGbaBarrierStepAndAbsorbCalls */

struct RomGbaBattlePoisonAndGrassStepCalls {
    u32  (*timeStop)(void *ctx);                                         /* 0x08007948 */
    u32  (*panelGet)(void *ctx, u32 col, u32 row);                       /* 0x08009ABC */
    u32  (*getStatusBits)(void *ctx, u32 actorAddr);                     /* 0x08012F96 */
    void (*healHp)(void *ctx, u32 amount, u32 actorAddr);                /* 0x0800ABBA */
}; /* RomGbaBattlePoisonAndGrassStepCalls */

struct RomGbaBattleCollCheckStunHitCalls {
    void (*setStatusFlag2)(void *ctx, u32 mask, u32 actorAddr);          /* 0x08012F9C */
    void (*clearStatusFlag2)(void *ctx, u32 mask, u32 actorAddr);        /* 0x08012FA6 */
}; /* RomGbaBattleCollCheckStunHitCalls */

struct RomGbaBattleSumHitSlotsHolyPanelCalls {
    u32 (*panelGet)(void *ctx, u32 col, u32 row);                        /* 0x08009ABC */
    u32 (*clampDamage)(void *ctx, u32 totalDmg);                         /* 0x08022258 */
}; /* RomGbaBattleSumHitSlotsHolyPanelCalls */

struct RomGbaBattleCollCheckOppositeFlagCalls {
    u32 (*getStatusBits)(void *ctx, u32 actorAddr);                      /* 0x08012F96 */
}; /* RomGbaBattleCollCheckOppositeFlagCalls */

struct RomGbaBattleCollGuardTimerCalls {
    void (*statusBitsOp)(void *ctx, u32 mask, u32 actorAddr);            /* 0x08012F82 / 0x08012F8C */
}; /* RomGbaBattleCollGuardTimerCalls */

struct RomGbaBattleCollSetCounterCalls {
    u32 (*sub080406A4)(void *ctx);                                       /* 0x080406A4 */
    u32 (*getEmotion)(void *ctx);                                        /* 0x08007E46 */
}; /* RomGbaBattleCollSetCounterCalls */

struct RomGbaBattleCounterWindowFramesCalls {
    u32  (*getEmotion)(void *ctx);                                       /* 0x08007E46 */
    void (*setCounter)(void *ctx, u32 frames, u32 actorAddr);            /* 0x0800AFBC */
}; /* RomGbaBattleCounterWindowFramesCalls */

struct RomGbaBattleHitTakenCalls {
    void (*sub0800B0F6)(void *ctx, u32 actorAddr);                       /* 0x0800B0F6 */
    u32  (*sub0800AC20)(void *ctx, u32 actorAddr);                       /* 0x0800AC20 */
    void (*clearPaletteBank)(void *ctx, u32 actorAddr);                  /* 0x08002E44 */
    void (*setPaletteBankMax)(void *ctx, u32 actorAddr);                 /* 0x08002E1C */
    void (*playSfx)(void *ctx, u32 sfxId);                               /* 0x08000560 */
}; /* RomGbaBattleHitTakenCalls */

struct RomGbaBattleObjFreeAndDeleteCalls {
    void (*freeColl080124C8)(void *ctx, u32 collAddr);                   /* 0x080124C8 */
    void (*objectDelete)(void *ctx, u32 actorAddr);                      /* 0x080033D4 */
}; /* RomGbaBattleObjFreeAndDeleteCalls */

void RomGbaPrestepCb(const u8 *ewram, u32 r5,
                     const struct RomGbaPrestepCalls *calls, void *ctx);
void RomGbaStepBeginCb(const u8 *ewram, u32 r5,
                       const struct RomGbaStepBeginCalls *calls, void *ctx);
void RomGbaEffectPatternCb(const u8 *rom, u32 romSize,
                           u32 r0, u32 r1, u32 r2, u32 r3, u32 r4, u32 r5, u32 r7,
                           const struct RomGbaEffectPatternCalls *calls, void *ctx);
void RomGbaLavaPanelStepCb(u8 *ewram, u32 r5,
                           const struct RomGbaLavaPanelStepCalls *calls, void *ctx);
void RomGbaBarrierStepAndAbsorbCb(u8 *ewram, u32 r5,
                                  const struct RomGbaBarrierStepAndAbsorbCalls *calls, void *ctx);
void RomGbaBattlePoisonAndGrassStepCb(u8 *ewram, u32 slAddr, u32 r5,
                                      const struct RomGbaBattlePoisonAndGrassStepCalls *calls,
                                      void *ctx);
void RomGbaBattleCollCheckStunHitCb(u8 *ewram, u32 r5,
                                    const struct RomGbaBattleCollCheckStunHitCalls *calls, void *ctx);
void RomGbaBattleSumHitSlotsHolyPanelCb(u8 *ewram, u32 r5,
                                        const struct RomGbaBattleSumHitSlotsHolyPanelCalls *calls,
                                        void *ctx);
u32  RomGbaBattleCollCheckOppositeFlagCb(const u8 *ewram, u32 slAddr, u32 r0,
                                         const struct RomGbaBattleCollCheckOppositeFlagCalls *calls,
                                         void *ctx);
void RomGbaBattleCollSetGuardTimerCb(u8 *ewram, u32 r0, u32 r5,
                                     const struct RomGbaBattleCollGuardTimerCalls *calls, void *ctx);
void RomGbaBattleCollClearGuardTimerCb(u8 *ewram, u32 r5,
                                       const struct RomGbaBattleCollGuardTimerCalls *calls, void *ctx);
void RomGbaBattleCollSetCounterCb(u8 *ewram, u32 r0, u32 r5,
                                  const struct RomGbaBattleCollSetCounterCalls *calls, void *ctx);
void RomGbaBattleCounterWindowFramesCb(u32 r5,
                                       const struct RomGbaBattleCounterWindowFramesCalls *calls,
                                       void *ctx);
s32  RomGbaBattleResolveKnockback(const u8 *ewram, const u8 *rom, u32 romSize, u32 r5,
                                  s32 *outDx, s32 *outDy, u32 *outExtra);
u32  RomGbaStatusGetCollMask(const u8 *rom, u32 romSize, u32 r0, u32 r1);
s32  RomGbaBattleHitTakenCb(u8 *ewram, u32 r0, u32 r5,
                            const struct RomGbaBattleHitTakenCalls *calls, void *ctx);
void RomGbaBattleObjFreeAndDeleteCb(const u8 *ewram, u32 r5,
                                    const struct RomGbaBattleObjFreeAndDeleteCalls *calls, void *ctx);
/* end cprep81 */

/* cprep82 */
struct RomGbaInventorySetItemCalls {
    u32 (*inventoryAddItem)(void *ctx, u32 itemId, u32 count); /* 0x0802D42C */
}; /* RomGbaInventorySetItemCalls */

struct RomGbaWalletAddZennyCalls {
    u32  (*checkZennyShadow)(void *ctx); /* 0x080064B0 */
    void (*writeZennyShadow)(void *ctx); /* 0x08006498 */
}; /* RomGbaWalletAddZennyCalls */

struct RomGbaWalletGetZennyCalls {
    u32 (*checkZennyShadow)(void *ctx); /* 0x080064B0 */
}; /* RomGbaWalletGetZennyCalls */

struct RomGbaWalletAddBugFragsCalls {
    u32  (*checkBugFragShadow)(void *ctx); /* 0x080064EC */
    void (*writeBugFragShadow)(void *ctx); /* 0x080064D4 */
}; /* RomGbaWalletAddBugFragsCalls */

struct RomGbaWalletGetBugFragsCalls {
    u32 (*checkBugFragShadow)(void *ctx); /* 0x080064EC */
}; /* RomGbaWalletGetBugFragsCalls */

struct RomGbaChipPackTakeCalls {
    u32  (*chipPackSlotAddr)(void *ctx, u32 chipId, u32 code, u32 *outCodeIdx); /* 0x080192BC */
    void (*clearPackSlotTag)(void *ctx, u32 slotAddr, u32 codeIdx);             /* 0x080431F0 */
}; /* RomGbaChipPackTakeCalls */

struct RomGbaLibraryCountCalls {
    u32 (*testEventFlag)(void *ctx, u32 flagId); /* 0x080250A0 */
    u32 (*getChip)(void *ctx, u32 chipId);       /* 0x080190D0 */
}; /* RomGbaLibraryCountCalls */

struct RomGbaLibraryCountPACalls {
    u32 (*testEventFlag)(void *ctx, u32 flagId); /* 0x080250A0 */
}; /* RomGbaLibraryCountPACalls */

struct RomGbaSaveCheckChipGateCodeCalls {
    u32 (*chipGate)(void *ctx, u32 chipId); /* 0x080063C8 */
    u32 (*getChip)(void *ctx, u32 chipId);  /* 0x080190D0 */
}; /* RomGbaSaveCheckChipGateCodeCalls */

struct RomGbaSaveCheckChipOrLibGateCalls {
    u32 (*chipGate)(void *ctx, u32 chipId); /* 0x080063C8 */
}; /* RomGbaSaveCheckChipOrLibGateCalls */

struct RomGbaToolkitRelocateSaveBlockCalls {
    u32  (*rngNext)(void *ctx);                                            /* 0x08001B00 */
    void (*indirectFn)(void *ctx, u32 target, u32 src, u32 dst, u32 size); /* 0x03006FA9 */
}; /* RomGbaToolkitRelocateSaveBlockCalls */

struct RomGbaEventFlagSetLogged15C0Calls {
    void (*setEventFlag)(void *ctx, u32 flagId); /* 0x0802504C */
}; /* RomGbaEventFlagSetLogged15C0Calls */

struct RomGbaFolderCopyHalfwordsCalls {
    void (*copyHalfwords)(void *ctx, u32 srcAddr, u32 dstAddr, u32 size); /* 0x08000982 */
}; /* RomGbaFolderCopyHalfwordsCalls */

struct RomGbaFolderBackupAndDeductPackCalls {
    void (*copyByEightWords)(void *ctx, u32 srcAddr, u32 dstAddr, u32 size); /* 0x080009A8 */
    u32  (*getChip)(void *ctx, u32 chipId);                                  /* 0x080190D0 */
}; /* RomGbaFolderBackupAndDeductPackCalls */

u32  RomGbaInventorySetItemCb(u8 *ewram, u32 slAddr, u32 itemId, u32 count,
                              const struct RomGbaInventorySetItemCalls *calls, void *ctx);
u32  RomGbaInventorySubItem(u8 *ewram, u32 slAddr, u32 itemId, u32 count);
u32  RomGbaWalletAddZennyCb(u8 *ewram, u32 slAddr, u32 amount,
                            const struct RomGbaWalletAddZennyCalls *calls, void *ctx);
u32  RomGbaWalletGetZennyCb(const u8 *ewram, u32 slAddr,
                            const struct RomGbaWalletGetZennyCalls *calls, void *ctx);
u32  RomGbaWalletAddBugFragsCb(u8 *ewram, u32 slAddr, u32 amount,
                               const struct RomGbaWalletAddBugFragsCalls *calls, void *ctx);
u32  RomGbaWalletGetBugFragsCb(const u8 *ewram, u32 slAddr,
                               const struct RomGbaWalletGetBugFragsCalls *calls, void *ctx);
u32  RomGbaChipPackTakeCb(u8 *ewram, u32 chipId, u32 code, u32 qty,
                          const struct RomGbaChipPackTakeCalls *calls, void *ctx);
u32  RomGbaLibraryCountStandardCb(const u8 *rom, u32 romSize,
                                  const struct RomGbaLibraryCountCalls *calls, void *ctx);
u32  RomGbaLibraryCountMegaCb(const u8 *rom, u32 romSize, u8 isBlueMoon,
                              const struct RomGbaLibraryCountCalls *calls, void *ctx);
u32  RomGbaLibraryCountGigaCb(const u8 *rom, u32 romSize, u8 isBlueMoon,
                              const struct RomGbaLibraryCountCalls *calls, void *ctx);
u32  RomGbaLibraryCountPACb(const struct RomGbaLibraryCountPACalls *calls, void *ctx);
u32  RomGbaSaveCheckChipGateCodeCb(const u8 *rom, u32 romSize, u32 chipId, u32 code,
                                   const struct RomGbaSaveCheckChipGateCodeCalls *calls, void *ctx);
u32  RomGbaSaveCheckChipOrLibGateCb(const u8 *ewram, u32 slAddr, u32 chipId, u8 isBlueMoon,
                                    const struct RomGbaSaveCheckChipOrLibGateCalls *calls, void *ctx);
void RomGbaSaveWriteZennyShadow(u8 *ewram, u32 slAddr);
u32  RomGbaSaveCheckZennyShadow(const u8 *ewram, u32 slAddr);
void RomGbaSaveWriteBugFragShadow(u8 *ewram, u32 slAddr);
u32  RomGbaSaveCheckBugFragShadow(const u8 *ewram, u32 slAddr);
void RomGbaToolkitRelocateSaveBlockCb(u8 *ewram, u32 slAddr,
                                      const struct RomGbaToolkitRelocateSaveBlockCalls *calls, void *ctx);
u32  RomGbaEventFlagSetLogged15C0Cb(u8 *ewram, u32 flagId,
                                    const struct RomGbaEventFlagSetLogged15C0Calls *calls, void *ctx);
void RomGbaFolderPromoteRegularToTopCb(u8 *ewram, u32 slAddr, u32 regIdx, u32 folderIdx,
                                       const struct RomGbaFolderCopyHalfwordsCalls *calls, void *ctx);
void RomGbaFolderRestoreRegularFromTopCb(u8 *ewram, u32 slAddr, u32 regIdx, u32 folderIdx,
                                         const struct RomGbaFolderCopyHalfwordsCalls *calls, void *ctx);
void RomGbaFolderBackupAndDeductPackCb(u8 *ewram, u32 slAddr, const u8 *rom, u32 romSize,
                                       const struct RomGbaFolderBackupAndDeductPackCalls *calls, void *ctx);
/* end cprep82 */

/* cprep83 */
struct RomGbaScreenFxUpdateCalls {
    void (*indirectFn)(void *ctx, u32 target, u32 r5);
}; /* RomGbaScreenFxUpdateCalls */

struct RomGbaOverlayTaskUpdateCalls {
    void (*indirectFn)(void *ctx, u32 target, u32 r5, u32 r7);
}; /* RomGbaOverlayTaskUpdateCalls */

struct RomGbaScreenFadeClearChannelCalls {
    void (*disableChannel)(void *ctx, u32 chanOff, u32 chanAddr); /* 0x08005BB4 */
    void (*zeroFillByWord)(void *ctx, u32 dstAddr, u32 size);     /* 0x08000938 */
}; /* RomGbaScreenFadeClearChannelCalls */

struct RomGbaNaviPaletteBaseStepCalls {
    u32 (*getNaviStatU8)(void *ctx, u32 r5, u32 statOff); /* 0x0800D7CA */
}; /* RomGbaNaviPaletteBaseStepCalls */

struct RomGbaBattleLoadFormLoadoutCalls {
    u32 (*getNaviStatU8)(void *ctx, u32 r5, u32 statOff); /* 0x0800D7CA */
}; /* RomGbaBattleLoadFormLoadoutCalls */

struct RomGbaMysteryDataContentTableCalls {
    u32 (*getPlaythrough)(void *ctx); /* 0x08000C44 */
}; /* RomGbaMysteryDataContentTableCalls */

struct RomGbaRewardRowForEncounterCalls {
    u32 (*findBossIndex)(void *ctx);                   /* 0x080083E8 */
    s32 (*getKarmaOrTimer)(void *ctx, u32 arg0);       /* 0x0800F5A6 */
    u32 (*checkBattleCond)(void *ctx, u32 a0, u32 a1); /* 0x0800802A */
}; /* RomGbaRewardRowForEncounterCalls */

struct RomGbaGetCompletionStarsCalls {
    u32 (*testEventFlagHL)(void *ctx, u32 hi, u32 lo); /* 0x0802509C */
    u32 (*testEventFlag)(void *ctx, u32 flagId);       /* 0x080250A0 */
    u32 (*getLibraryCountStandard)(void *ctx);         /* 0x080373A8 */
    u32 (*getLibraryCountMega)(void *ctx);             /* 0x080373F0 */
    u32 (*getLibraryCountGiga)(void *ctx);             /* 0x08037450 */
    u32 (*getLibraryCountPA)(void *ctx);               /* 0x080374F0 */
}; /* RomGbaGetCompletionStarsCalls */

void RomGbaScreenFxUpdateCb(const u8 *ewram,
                            const struct RomGbaScreenFxUpdateCalls *calls, void *ctx);
void RomGbaOverlayTaskUpdateCb(const u8 *ewram, const u8 *rom, u32 romSize,
                               const struct RomGbaOverlayTaskUpdateCalls *calls, void *ctx);
void RomGbaOverlayTaskPause(u8 *ewram);
void RomGbaOverlayTaskResume(u8 *ewram);
void RomGbaScreenFadeClearChannelCb(const struct RomGbaScreenFadeClearChannelCalls *calls, void *ctx);
u32  RomGbaCsCamReadU8(const u8 *ewram, const u8 *rom, u32 romSize, u32 off, u32 baseAddr);
u32  RomGbaCsCamReadU16(const u8 *ewram, const u8 *rom, u32 romSize, u32 off, u32 baseAddr);
s32  RomGbaCsCamReadS16(const u8 *ewram, const u8 *rom, u32 romSize, u32 off, u32 baseAddr);
u32  RomGbaCsCamReadU32(const u8 *ewram, const u8 *rom, u32 romSize, u32 off, u32 baseAddr);
s32  RomGbaCutsceneCamEaseDelta(s32 delta);
u32  RomGbaBattlePauseSet(u8 *ewram, u32 slAddr);
u32  RomGbaBattleGetModeFlags(const u8 *ewram, u32 slAddr);
u32  RomGbaBattleFindBossIndex(const u8 *ewram, u32 slAddr);
s32  RomGbaBattleEval3RoundMatch(const u8 *ewram, u32 slAddr);
u32  RomGbaNaviPaletteBaseStepCb(const u8 *rom, u32 romSize, u32 r5,
                                 const struct RomGbaNaviPaletteBaseStepCalls *calls, void *ctx);
void RomGbaBattleLoadFormLoadoutCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r5,
                                   const struct RomGbaBattleLoadFormLoadoutCalls *calls, void *ctx);
u32  RomGbaMysteryDataGetSlot(const u8 *ewram, u32 slAddr, u32 flagId);
u32  RomGbaMysteryDataContentByteOffsetCb(u32 kind, u32 tableBaseAddr,
                                          const struct RomGbaMysteryDataContentTableCalls *calls, void *ctx);
u32  RomGbaRewardRowForEncounterCb(u32 defaultRow,
                                   const struct RomGbaRewardRowForEncounterCalls *calls, void *ctx);
u32  RomGbaGetCompletionStarsCb(u8 isBlueMoon, u32 *outMask,
                                const struct RomGbaGetCompletionStarsCalls *calls, void *ctx);
void RomGbaSpriteObjSetSubOamBit(u8 *ewram, u32 mask, u32 r5);
/* end cprep83 */

/* cprep84 */
struct RomGbaHudPopupAllocCalls {
    void (*hudFlagSet)(void *ctx, u32 mask); /* 0x0801599C */
}; /* RomGbaHudPopupAllocCalls */

struct RomGbaChipAttackCalls {
    u32 (*getChip)(void *ctx, u32 chipId); /* 0x080190D0 */
}; /* RomGbaChipAttackCalls */

struct RomGbaChipNaviStepCalls {
    u32 (*spawnKind4)(void *ctx, u32 type, u32 r1, u32 r2, u32 r3, u32 r4); /* 0x08003344 */
    u32 (*xorBattleSide)(void *ctx, u32 side);                              /* 0x08007EFA */
}; /* RomGbaChipNaviStepCalls */

struct RomGbaKind4SpawnCalls {
    u32 (*spawnKind4)(void *ctx, u32 type, u32 r1, u32 r2, u32 r3, u32 r4); /* 0x08003344 */
}; /* RomGbaKind4SpawnCalls */

struct RomGbaChipNameBannerOpenCalls {
    void (*hudFlagClear)(void *ctx, u32 mask);                                                    /* 0x08015B9E */
    void (*oamSlotFree)(void *ctx, u32 slot);                                                     /* 0x08025CC6 */
    u32  (*bannerSetup)(void *ctx, u32 chipId, u32 dmg, u32 bonus, u32 sideFlag, u32 r4, u32 r5); /* 0x0801650C */
    void (*hudFlagSet)(void *ctx, u32 mask);                                                      /* 0x0801599C */
    void (*hudDirtySet)(void *ctx, u32 mask);                                                     /* 0x08015E78 */
}; /* RomGbaChipNameBannerOpenCalls */

struct RomGbaChipNameBannerSetupCalls {
    u32  (*oamSlotAlloc)(void *ctx);                                                                          /* 0x08025CA4 */
    void (*oamSlotInit)(void *ctx, u32 a0, u32 a1, u32 a2, u32 slot);                                         /* 0x08025CD6 */
    u32  (*getChipNamePtr)(void *ctx, u32 chipId);                                                            /* 0x0801FD80 */
    void (*getBannerVramBufs)(void *ctx, u32 sideFlag, u32 *outEwBuf, u32 *outVramDst);                       /* 0x0801662A */
    u32  (*drawBannerText)(void *ctx, u32 strPtr, u32 ewBuf, u32 vramDst, u32 r4, u32 r5, u32 font, u32 r7);  /* 0x0805397C */
    u32  (*getChip)(void *ctx, u32 chipId);                                                                   /* 0x080190D0 */
    u32  (*bcdConvert)(void *ctx, u32 val);                                                                   /* 0x08000A38 */
    u32  (*countBcdDigits)(void *ctx, u32 bcd);                                                               /* 0x08000A94 */
    void (*drawBannerDigits)(void *ctx, u32 packedBcd, u32 vramDst);                                          /* 0x08016604 */
    void (*dmaPushMode2)(void *ctx, u32 src, u32 dst, u32 size);                                              /* 0x0800087C */
    void (*dmaPushListMode2)(void *ctx, u32 listAddr);                                                        /* 0x080008F4 */
}; /* RomGbaChipNameBannerSetupCalls */

struct RomGbaHudCounterPopupAllocCalls {
    u32 (*getActorMeta)(void *ctx, u32 actorId); /* 0x08011878 */
    s32 (*getSideDir)(void *ctx, u32 r5);        /* 0x0800AB88 */
}; /* RomGbaHudCounterPopupAllocCalls */

struct RomGbaBattleAiStepDispatchCalls {
    void (*indirectFn)(void *ctx, u32 target, u32 r5, u32 r6, u32 r7);
}; /* RomGbaBattleAiStepDispatchCalls */

struct RomGbaRegionSpawnFrozenCalls {
    u32 (*spawnRegion)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3, u32 r4, u32 r5, u32 r6, u32 r7); /* 0x080CD7E2 */
}; /* RomGbaRegionSpawnFrozenCalls */

struct RomGbaCompanionSpawnCalls {
    u32 (*spawnKind1)(void *ctx, u32 type, u32 r1, u32 r2, u32 r3, u32 r4); /* 0x080032B8 */
}; /* RomGbaCompanionSpawnCalls */

struct RomGbaBattleObjFreezeAllCalls {
    void (*freezeSub50)(void *ctx, u32 objAddr); /* 0x080E2656 */
    u32  (*xorBattleSide)(void *ctx, u32 side);  /* 0x08007EFA */
    void (*hudDirtySet)(void *ctx, u32 mask);    /* 0x08015E78 */
    void (*freezeSub58)(void *ctx, u32 objAddr); /* 0x080E22B2 */
    void (*freezeSub60)(void *ctx, u32 objAddr); /* 0x080CD2A2 */
}; /* RomGbaBattleObjFreezeAllCalls */

u32  RomGbaHudPopupAllocCb(u8 *ewram, u32 arg0, u32 arg1, u32 r5,
                           const struct RomGbaHudPopupAllocCalls *calls, void *ctx);
u32  RomGbaChipAttackCb(u8 *ewram, const u8 *rom, u32 romSize, u32 chipId, u32 r7,
                        const struct RomGbaChipAttackCalls *calls, void *ctx);
u32  RomGbaChipNaviStepCb(u8 *ewram, u32 slAddr, u32 side, u32 stepKind, u32 r2, u32 r3, u32 r4,
                          const struct RomGbaChipNaviStepCalls *calls, void *ctx);
u32  RomGbaExplosionsSpawnCb(u8 *ewram, u32 r1, u32 r2, u32 r3, u32 r4, u32 r5,
                             const struct RomGbaKind4SpawnCalls *calls, void *ctx);
void RomGbaWindEnd(u8 *ewram, u32 objAddr);
u32  RomGbaFreeTournamentIsActive(const u8 *ewram);
u32  RomGbaStatusFxSpawnCb(u8 *ewram, u32 r1, u32 r2, u32 r3, u32 r4, u32 r5,
                           const struct RomGbaKind4SpawnCalls *calls, void *ctx);
u32  RomGbaChipNameBannerOpenCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                u32 chipId, u32 dmg, u32 bonus, u32 sideIdx,
                                const struct RomGbaChipNameBannerOpenCalls *calls, void *ctx);
u32  RomGbaChipNameBannerSetupCb(u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 chipId, u32 dmg, u32 bonus, u32 sideFlag, u32 bannerKind, u32 r5,
                                 const struct RomGbaChipNameBannerSetupCalls *calls, void *ctx);
u32  RomGbaHudCounterPopupAllocCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r5,
                                  const struct RomGbaHudCounterPopupAllocCalls *calls, void *ctx);
void RomGbaBattleAiStepDispatchCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r5,
                                  const struct RomGbaBattleAiStepDispatchCalls *calls, void *ctx);
u32  RomGbaRegionSpawnFrozenCb(u8 *ewram, u32 r0, u32 r1, u32 r2, u32 r3, u32 r4, u32 r5, u32 r6, u32 r7,
                               const struct RomGbaRegionSpawnFrozenCalls *calls, void *ctx);
u32  RomGbaCompanionSpawnCb(u8 *ewram, u32 r1, u32 r2, u32 r3, u32 r4, u32 r5,
                            const struct RomGbaCompanionSpawnCalls *calls, void *ctx);
void RomGbaBattleObjFreezeAllCb(u8 *ewram, u32 objAddr,
                                const struct RomGbaBattleObjFreezeAllCalls *calls, void *ctx);
u32  RomGbaAttackFxSpawn28Cb(u8 *ewram, u32 r1, u32 r2, u32 r3, u32 r4, u32 r5, u32 r6, u32 r7,
                             const struct RomGbaKind4SpawnCalls *calls, void *ctx);
/* end cprep84 */

/* cprep85 */
struct RomGbaNaviWaitRollCalls {
    u32 (*getPositiveSignedRng)(void *ctx);                     /* 0x08001B16 */
    u32 (*naviByte)(void *ctx, u32 r5, u32 field);              /* 0x0800D7CA */
}; /* RomGbaNaviWaitRollCalls */

struct RomGbaNaviActionTriggerCalls {
    u32  (*naviByte)(void *ctx, u32 r5, u32 field);             /* 0x0800D7CA */
    void (*setAction)(void *ctx, u32 r5, u32 actionId);         /* 0x0800C9AC */
    void (*afterAction)(void *ctx, u32 r5);                     /* 0x080EB1D8 */
}; /* RomGbaNaviActionTriggerCalls */

struct RomGbaMapGfxLoadCalls {
    void (*copyByEightWords)(void *ctx, u32 src, u32 dst, u32 bytes); /* 0x080009A8 */
    void (*lz77UnCompVram)(void *ctx, u32 src, u32 dst);        /* 0x08111894 */
    void (*copyWords)(void *ctx, u32 src, u32 dst, u32 bytes);  /* 0x08000994 */
    void (*indirect)(void *ctx, u32 targetAddr);                /* mov lr, pc; bx r0 */
}; /* RomGbaMapGfxLoadCalls */

struct RomGbaMapOverlayDecompCalls {
    void (*lz77UnCompVram)(void *ctx, u32 src, u32 dst);        /* 0x08111894 */
}; /* RomGbaMapOverlayDecompCalls */

struct RomGbaMapOverlayUploadCalls {
    void (*copyByEightWords)(void *ctx, u32 src, u32 dst, u32 bytes); /* 0x080009A8 */
}; /* RomGbaMapOverlayUploadCalls */

struct RomGbaMapCoordLoadCalls {
    void (*lz77UnCompVram)(void *ctx, u32 src, u32 dst);        /* 0x08111894 */
    void (*initCollision)(void *ctx, u32 addr);                 /* 0x080267F4 */
    void (*initHeight)(void *ctx, u32 addr);                    /* 0x080272E8 */
    void (*initWarp)(void *ctx, u32 addr);                      /* 0x08027514 */
    void (*initSpecial)(void *ctx, u32 addr);                   /* 0x080276E0 */
}; /* RomGbaMapCoordLoadCalls */

struct RomGbaMapWarpCheckCalls {
    u32 (*calcCell)(void *ctx, u32 posAddr, u32 gridCtxAddr);   /* 0x080273E0 */
    u32 (*searchCell)(void *ctx, u32 cellIdx, u32 gridCtxAddr); /* 0x08026806 */
    u32 (*indirect)(void *ctx, u32 targetAddr, u32 posAddr, u32 gridCtxAddr);
}; /* RomGbaMapWarpCheckCalls */

struct RomGbaMapWeatherDispatchCalls {
    u32  (*checkActive)(void *ctx, u32 arg0);                   /* 0x0802DA1C */
    u32  (*testEventFlag)(void *ctx, u32 hi, u32 lo);           /* 0x0802509C */
    void (*indirect)(void *ctx, u32 targetAddr);                /* mov lr, pc; bx r0 */
}; /* RomGbaMapWeatherDispatchCalls */

struct RomGbaMapAreaChangeScriptCalls {
    u32  (*testEventFlag)(void *ctx, u32 hi, u32 lo);           /* 0x0802509C */
    u32  (*checkScriptFree)(void *ctx);                         /* 0x0802BDA2 */
    void (*startScript)(void *ctx, u32 scriptAddr, u32 arg1);   /* 0x0802BD10 */
    void (*clearEventFlag)(void *ctx, u32 hi, u32 lo);          /* 0x08025064 */
}; /* RomGbaMapAreaChangeScriptCalls */

struct RomGbaMapEnterMenuModeCalls {
    void (*setBgPreset)(void *ctx, u32 preset);                 /* 0x08001BE8 */
    void (*fnA8EB0)(void *ctx);                                 /* 0x080A8EB0 */
    void (*fn4E558)(void *ctx);                                 /* 0x0804E558 */
    void (*fn53908)(void *ctx, u32 arg0);                       /* 0x08053908 */
}; /* RomGbaMapEnterMenuModeCalls */

void RomGbaTilemap24CopyRect(u8 *ewram, const u8 *rom, u32 romSize,
                             u32 x, u32 y, u32 srcAddr, u32 width, u32 height);
u32  RomGbaNaviWaitRollCb(const u8 *rom, u32 romSize, u32 tableAddr, u32 r5,
                          const struct RomGbaNaviWaitRollCalls *calls, void *ctx);
void RomGbaNaviActionTriggerCb(u8 *ewram, u32 r5, u8 arg0, u8 arg1, u16 arg2,
                               u32 specialCbAddr,
                               const struct RomGbaNaviActionTriggerCalls *calls, void *ctx);
u32  RomGbaBattleSlotClear(u8 *ewram, u32 slotIdx);
void RomGbaMapGfxSelectArea(u8 *ewram, const u8 *rom, u32 romSize,
                            s32 areaGroup, u32 subArea,
                            u32 mapTableRwAddr, u32 mapCbTableRwAddr,
                            u32 mapTableNetAddr, u32 mapCbTableNetAddr);
void RomGbaMapGfxLoadCb(const u8 *ewram, const u8 *rom, u32 romSize,
                        const struct RomGbaMapGfxLoadCalls *calls, void *ctx);
void RomGbaMapOverlayDecompCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 descAddr,
                              const struct RomGbaMapOverlayDecompCalls *calls, void *ctx);
void RomGbaMapOverlayUploadCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 descAddr,
                              const struct RomGbaMapOverlayUploadCalls *calls, void *ctx);
void RomGbaMapCoordLoadCb(const u8 *rom, u32 romSize, s32 areaGroup, u32 subArea,
                          u32 coordTableRwAddr, u32 coordTableNetAddr,
                          const struct RomGbaMapCoordLoadCalls *calls, void *ctx);
void RomGbaMapCoordApplyDelta(u8 *ewram, u32 dx, u32 dy);
u32  RomGbaMapCoordCalcLocalPos(u8 *ewram, u32 posAddr, u32 gridCtxAddr);
u32  RomGbaMapWarpCheckCb(u8 *ewram, const u8 *rom, u32 romSize, u32 posAddr,
                          u32 handlerTableAddr,
                          const struct RomGbaMapWarpCheckCalls *calls, void *ctx);
u32  RomGbaMapSpecialGetParam(const u8 *ewram, u32 active);
void RomGbaMapWeatherDispatchCb(const u8 *ewram, u32 slAddr, const u8 *rom, u32 romSize,
                                u32 rwTableAddr, u32 netTableAddr,
                                const struct RomGbaMapWeatherDispatchCalls *calls, void *ctx);
void RomGbaMapAreaChangeScriptCb(const u8 *ewram, u32 slAddr,
                                 u32 scriptAAddr, u32 scriptBAddr,
                                 const struct RomGbaMapAreaChangeScriptCalls *calls, void *ctx);
void RomGbaMapEnterMenuModeCb(u8 *ewram, u32 slAddr,
                              const struct RomGbaMapEnterMenuModeCalls *calls, void *ctx);
/* end cprep85 */

/* cprep86 */
struct RomGbaMenuThemeGetAssetCalls {
    void (*copyWords)(void *ctx, u32 src, u32 dst, u32 bytes);  /* 0x08000994 */
    u32  (*testEventFlag)(void *ctx, u32 hi, u32 lo);           /* 0x0802509C */
}; /* RomGbaMenuThemeGetAssetCalls */

struct RomGbaMenuSpriteSpawnCalls {
    void (*menuSpriteSpawn)(void *ctx, u32 r0, u32 r1, u32 r2); /* 0x08054056 */
}; /* RomGbaMenuSpriteSpawnCalls */

struct RomGbaObjVramZeroFillCalls {
    void (*zeroFillByEightWords)(void *ctx, u32 dst, u32 bytes);/* 0x08000958 */
}; /* RomGbaObjVramZeroFillCalls */

struct RomGbaMenuPlaySfx11BCalls {
    void (*playSoundEffect)(void *ctx, u32 sfxId);              /* 0x08000560 */
}; /* RomGbaMenuPlaySfx11BCalls */

struct RomGbaMenuDrawHpBoxCalls {
    void (*bgCopyTilemap1)(void *ctx, u32 x, u32 y, u32 bg,
                           u32 srcAddr, u32 w, u32 h);          /* 0x08001DFC */
    void (*formatHpTiles)(void *ctx, u32 hp, u32 pal, u32 dst); /* 0x08032534 */
}; /* RomGbaMenuDrawHpBoxCalls */

struct RomGbaBgCopyTilemap1Calls {
    void (*bgCopyTilemap1)(void *ctx, u32 x, u32 y, u32 bg,
                           u32 srcAddr, u32 w, u32 h);          /* 0x08001DFC */
}; /* RomGbaBgCopyTilemap1Calls */

struct RomGbaMenuRenderVisibleLabelsCalls {
    void (*renderLabel)(void *ctx, u32 labelId, u32 vramOff,
                        u32 vramBase, u32 archiveAddr, u32 stagingAddr); /* 0x08034234 */
}; /* RomGbaMenuRenderVisibleLabelsCalls */

struct RomGbaMenuOpenAreaDialogWrapperCalls {
    void (*openAreaDialog)(void *ctx, u32 slAddr, u32 msgIdx);  /* 0x08034878 */
}; /* RomGbaMenuOpenAreaDialogWrapperCalls */

struct RomGbaMenuOpenAreaDialogCalls {
    u32  (*testEventFlag)(void *ctx, u32 hi, u32 lo);           /* 0x0802509C */
    void (*openDialog)(void *ctx, u32 archiveAddr, u32 msgIdx); /* 0x0804E0B0 */
}; /* RomGbaMenuOpenAreaDialogCalls */

struct RomGbaMenuLoadThemePaletteCalls {
    u32  (*getThemeAsset)(void *ctx, u32 assetKind);            /* 0x0802F714 */
    void (*copyWords)(void *ctx, u32 src, u32 dst, u32 bytes);  /* 0x08000994 */
    void (*initMenuState)(void *ctx, u32 flag, u32 r5);         /* 0x08035894 */
}; /* RomGbaMenuLoadThemePaletteCalls */

u32  RomGbaMenuThemeGetAssetCb(u8 *ewram, const u8 *rom, u32 romSize, u32 assetKind,
                               u32 assetTableAddr, u32 colorTableAAddr, u32 colorTableBAddr,
                               const struct RomGbaMenuThemeGetAssetCalls *calls, void *ctx);
void RomGbaMenuSpriteSpawnListCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 listAddr,
                                 const struct RomGbaMenuSpriteSpawnCalls *calls, void *ctx);
void RomGbaObjVramZeroFillCb(u32 vramOff, u32 byteSize,
                             const struct RomGbaObjVramZeroFillCalls *calls, void *ctx);
void RomGbaMenuPlaySfx11BCb(const struct RomGbaMenuPlaySfx11BCalls *calls, void *ctx);
void RomGbaMenuDrawHpBoxCb(const u8 *ewram, u32 slAddr, u32 baseX,
                           u32 frameTilemapAddr, u32 slashNormalAddr, u32 slashLowAddr,
                           u32 scratchBufAddr,
                           const struct RomGbaMenuDrawHpBoxCalls *calls, void *ctx);
void RomGbaMenuSpawnTabSpriteCb(u8 *ewram, u32 arg0, u32 r5,
                                const struct RomGbaMenuSpriteSpawnCalls *calls, void *ctx);
void RomGbaMenuDrawDescBoxBg3Cb(u32 tilemapAddr,
                                const struct RomGbaBgCopyTilemap1Calls *calls, void *ctx);
void RomGbaMenuDrawPanelACb(const u8 *ewram, u32 r5, u32 tilemapAddr,
                            const struct RomGbaBgCopyTilemap1Calls *calls, void *ctx);
void RomGbaMenuDrawPanelBCb(const u8 *ewram, u32 r5, u32 tilemapAddr,
                            const struct RomGbaBgCopyTilemap1Calls *calls, void *ctx);
void RomGbaMenuDrawPanelCCb(const u8 *ewram, u32 r5, u32 tilemapAddr,
                            const struct RomGbaBgCopyTilemap1Calls *calls, void *ctx);
void RomGbaMenuRenderVisibleLabelsCb(const u8 *ewram, u32 r5, u32 textArchiveAddr,
                                     const struct RomGbaMenuRenderVisibleLabelsCalls *calls,
                                     void *ctx);
void RomGbaMenuOpenAreaDialogWrapperCb(u32 slAddr, u32 msgIdx,
                                       const struct RomGbaMenuOpenAreaDialogWrapperCalls *calls,
                                       void *ctx);
void RomGbaMenuOpenAreaDialogCb(const u8 *ewram, u32 slAddr, u32 msgIdx,
                                u32 archiveAAddr, u32 archiveBAddr,
                                const struct RomGbaMenuOpenAreaDialogCalls *calls, void *ctx);
void RomGbaMenuLoadThemePaletteAndInitCb(u32 mode, u32 r5,
                                         const struct RomGbaMenuLoadThemePaletteCalls *calls,
                                         void *ctx);
/* end cprep86 */

/* cprep87 */
struct RomGbaPackRedrawRightPaneCalls {
    void (*fn37F5C)(void *ctx, u32 scroll, u32 bufAddr);                          /* 0x08037F5C */
    void (*fn37FC0)(void *ctx, u32 x, u32 y, u32 bufAddr, u32 count);             /* 0x08037FC0 */
    u32  (*getAltPalette)(void *ctx, u32 r7);                                     /* 0x08037BC4 */
    void (*renderChipNames)(void *ctx, u32 startIdx, u32 listAddr, u32 dstAddr,
                            u32 palNormal, u32 palAlt, u32 packedCountMode);      /* 0x08037FEC */
    void (*blitNameColumn)(void *ctx, u32 x, u32 y, u32 srcAddr, u32 height);     /* 0x08038184 */
    void (*fn381B4)(void *ctx, u32 scroll, u32 listAddr, u32 bufAddr,
                    u32 iconTmplAddr, u32 vramAddr);                              /* 0x080381B4 */
    void (*fn38208)(void *ctx, u32 x, u32 y, u32 bufAddr);                        /* 0x08038208 */
    void (*fn38234)(void *ctx, u32 scroll, u32 listAddr, u32 bufAddr);            /* 0x08038234 */
    void (*fn38284)(void *ctx, u32 x, u32 y, u32 bufAddr);                        /* 0x08038284 */
}; /* RomGbaPackRedrawRightPaneCalls */

struct RomGbaPackRenderChipNamesCalls {
    u32  (*checkChipInvalid)(void *ctx, u32 chipId);                              /* 0x080065BE */
    void (*renderChipNameRow)(void *ctx, u32 strAddr, u32 dstLo, u32 dstHi,
                              u32 tileAttr);                                      /* 0x08038150 */
}; /* RomGbaPackRenderChipNamesCalls */

struct RomGbaPackBlitNameColumnCalls {
    void (*bgFillRect)(void *ctx, u32 x, u32 y, u32 bg, u32 val, u32 w, u32 h);   /* 0x08001E18 */
    void (*bgCopyTilemap1)(void *ctx, u32 x, u32 y, u32 bg, u32 src, u32 w, u32 h); /* 0x08001DFC */
}; /* RomGbaPackBlitNameColumnCalls */

struct RomGbaPackFrameUpdateCalls {
    void (*fn53FA8)(void *ctx);                                                   /* 0x08053FA8 */
    void (*fn53FE4)(void *ctx);                                                   /* 0x08053FE4 */
    void (*fn376B0)(void *ctx, u32 r5);                                           /* 0x080376B0 */
    void (*fn382B0)(void *ctx, u32 r5);                                           /* 0x080382B0 */
}; /* RomGbaPackFrameUpdateCalls */

struct RomGbaOamTrampolineCalls {
    void (*oamDraw)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3);                   /* 0x08025C84 */
}; /* RomGbaOamTrampolineCalls */

struct RomGbaMenuDrawScrollbarCalls {
    s32  (*biosDiv)(void *ctx, s32 num, s32 den);                                 /* svc #6 */
    void (*oamDraw)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3);                   /* 0x08025C84 */
}; /* RomGbaMenuDrawScrollbarCalls */

struct RomGbaMenuListScrollInputCalls {
    void (*playSoundEffect)(void *ctx, u32 sfxId);                                /* 0x08000560 */
}; /* RomGbaMenuListScrollInputCalls */

struct RomGbaScreen03BgCopyCalls {
    void (*bgCopyTilemap1)(void *ctx, u32 x, u32 y, u32 bg, u32 src, u32 w, u32 h); /* 0x08001DFC */
}; /* RomGbaScreen03BgCopyCalls */

struct RomGbaSubmenuUpdateDialogCalls {
    void (*openAreaDialog)(void *ctx, u32 slAddr, u32 msgIdx);                    /* 0x08034878 */
}; /* RomGbaSubmenuUpdateDialogCalls */

struct RomGbaCommMenuInitSessionCalls {
    void (*fn482CC)(void *ctx);                                                   /* 0x080482CC */
    void (*fn111818)(void *ctx, u32 arg0);                                        /* 0x08111818 */
    void (*fn481A8)(void *ctx, u32 magic, u32 modeVal, u32 arg2);                 /* 0x080481A8 */
    void (*fn481B8)(void *ctx, u32 a0, u32 a1, u32 a2, u32 a3);                   /* 0x080481B8 */
}; /* RomGbaCommMenuInitSessionCalls */

struct RomGbaCommMenuPollConnectCalls {
    u32  (*pollStatus)(void *ctx);                                                /* 0x080482F0 */
    u32  (*getPeerInfo)(void *ctx);                                               /* 0x080481F0 */
    void (*onConnected)(void *ctx, u32 r5);                                       /* 0x0803B674 */
}; /* RomGbaCommMenuPollConnectCalls */

u32  RomGbaPackGetAltPalette(const u8 *rom, u32 romSize, u32 tableAddr);
void RomGbaPackRedrawRightPaneCb(const u8 *ewram, u32 r5, u32 iconTmplAddr,
                                 const struct RomGbaPackRedrawRightPaneCalls *calls, void *ctx);
void RomGbaPackRenderChipNamesCb(u8 *ewram, u32 slAddr, const u8 *rom, u32 romSize,
                                 u32 startIdx, u32 listAddr, u32 dstAddr,
                                 u32 palNormal, u32 palAlt, u32 packedCountMode,
                                 u32 chipNameBankTableAddr, u32 blankNameBankTableAddr,
                                 const struct RomGbaPackRenderChipNamesCalls *calls, void *ctx);
void RomGbaPackBlitNameColumnCb(const u8 *ewram, u32 slAddr,
                                u32 x, u32 y, u32 srcAddr, u32 height,
                                const struct RomGbaPackBlitNameColumnCalls *calls, void *ctx);
void RomGbaPackFrameUpdateCb(u8 *ewram, u32 r5,
                             const struct RomGbaPackFrameUpdateCalls *calls, void *ctx);
u32  RomGbaMenuDrawCursorSpriteCb(const u8 *ewram, u32 slAddr, const u8 *rom, u32 romSize,
                                  u32 x, u32 y, u32 frameIdx, u32 blinkFlag, u32 animTableAddr,
                                  const struct RomGbaOamTrampolineCalls *calls, void *ctx);
void RomGbaMenuDrawScrollbarThumbCb(u32 x, u32 baseY, s32 totalCount, u32 trackLen,
                                    s32 visibleCount, u32 prioOrPal, u32 scrollPos,
                                    const struct RomGbaMenuDrawScrollbarCalls *calls, void *ctx);
u32  RomGbaMenuListScrollInputCb(u8 *ewram, u32 inputMask, u32 visibleCount, u32 wrapFlag,
                                 u32 r5, u32 fieldOff,
                                 const struct RomGbaMenuListScrollInputCalls *calls, void *ctx);
void RomGbaSubmenuDrawBg1AndBg2Cb(u32 bg1TilemapAddr, u32 bg2TilemapAddr,
                                  const struct RomGbaScreen03BgCopyCalls *calls, void *ctx);
void RomGbaSubmenuDrawDescBoxBg3Cb(u32 tilemapAddr,
                                   const struct RomGbaScreen03BgCopyCalls *calls, void *ctx);
void RomGbaSubmenuDrawStatusPanelsCb(const u8 *ewram, u32 slAddr,
                                     u32 topTilemapAddr, u32 botTilemapAddr,
                                     const struct RomGbaScreen03BgCopyCalls *calls, void *ctx);
void RomGbaSubmenuUpdateDialogIfChangedCb(u8 *ewram, u32 slAddr, u32 msgIdx, u32 r5,
                                          const struct RomGbaSubmenuUpdateDialogCalls *calls,
                                          void *ctx);
void RomGbaCommMenuInitSessionCb(u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 r5, u32 modeIdx, u32 modeTableAddr,
                                 const struct RomGbaCommMenuInitSessionCalls *calls, void *ctx);
u32  RomGbaCommMenuPollConnectCb(u8 *ewram, u32 r5,
                                 const struct RomGbaCommMenuPollConnectCalls *calls, void *ctx);
/* end cprep87 */

/* cprep88 */
struct RomGbaLinkPacketGetValidatedBufCalls {
    u32 (*getLinkRole)(void *ctx); /* 0x08048208 */
}; /* RomGbaLinkPacketGetValidatedBufCalls */

struct RomGbaLinkTradeScreenRefreshCalls {
    void (*step53FA8)(void *ctx);    /* 0x08053FA8 */
    void (*step53FE4)(void *ctx);    /* 0x08053FE4 */
    void (*refresh3E64C)(void *ctx); /* 0x0803E64C */
    void (*refresh3E690)(void *ctx); /* 0x0803E690 */
    void (*refresh3E548)(void *ctx); /* 0x0803E548 */
}; /* RomGbaLinkTradeScreenRefreshCalls */

struct RomGbaLinkTradeDrawLabelCalls {
    void (*renderTextOrGfx)(void *ctx, u32 srcTable, u32 idx, u32 ewramDst, u32 vramDst,
                            u32 r4, u32 r5, u32 extraAddr, u32 r7); /* 0x0805397C */
}; /* RomGbaLinkTradeDrawLabelCalls */

struct RomGbaLinkMsgOpenCalls {
    u32  (*testEventFlagHL)(void *ctx, u32 hi, u32 lo); /* 0x0802509C */
    void (*openMsg)(void *ctx, u32 tableAddr, u32 idx); /* 0x0804E0B0 */
}; /* RomGbaLinkMsgOpenCalls */

struct RomGbaScreen03bTilemap1Calls {
    void (*bgCopyTilemap1)(void *ctx, u32 x, u32 y, u32 bg, u32 srcAddr, u32 w, u32 h); /* 0x08001DFC */
}; /* RomGbaScreen03bTilemap1Calls */

struct RomGbaLinkDrawCursorCalls {
    u32 (*drawCursor)(void *ctx, u32 x, u32 y, u32 animIdx, u32 blinkFlag); /* 0x080384D8; returns r2 */
}; /* RomGbaLinkDrawCursorCalls */

struct RomGbaLinkOpenMsgIfChangedCalls {
    void (*openMsg)(void *ctx, u32 tableAddr, u32 msgId); /* 0x0804E0B0 */
}; /* RomGbaLinkOpenMsgIfChangedCalls */

struct RomGbaLinkPoll4PlayerReadyCalls {
    u32 (*pollLinkStatus)(void *ctx);          /* 0x080482F0 */
    u32 (*getValidatedBuf)(void *ctx, u32 id); /* 0x0803D344 */
    u32 (*getPlayerState)(void *ctx, u32 idx); /* 0x08111824 */
}; /* RomGbaLinkPoll4PlayerReadyCalls */

u32  RomGbaLinkPacketGetValidatedBufCb(u8 *ewram, u32 packetKind, u32 r5,
                                       const struct RomGbaLinkPacketGetValidatedBufCalls *calls,
                                       void *ctx);
void RomGbaLinkPacketWriteHeader(u8 *ewram, u32 field8, u32 field6, u32 field4);
void RomGbaLinkTradeScreenRefreshCb(u8 *ewram, u32 r5,
                                    const struct RomGbaLinkTradeScreenRefreshCalls *calls,
                                    void *ctx);
void RomGbaLinkTradeDrawLabelCb(u32 entryId, u32 slot,
                                u32 emptyTableAddr, u32 iconTableAddr, u32 extraAddr,
                                const struct RomGbaLinkTradeDrawLabelCalls *calls, void *ctx);
void RomGbaLinkMsgOpenTourneyACb(const u8 *ewram, u32 slAddr, u32 msgIndex,
                                 u32 defaultTableAddr, u32 altTableAddr,
                                 const struct RomGbaLinkMsgOpenCalls *calls, void *ctx);
void RomGbaLinkMsgOpenTourneyBCb(const u8 *ewram, u32 slAddr, u32 msgIndex,
                                 u32 defaultTableAddr, u32 altTableAddr,
                                 const struct RomGbaLinkMsgOpenCalls *calls, void *ctx);
void RomGbaLinkCopyTourneyTilemapACb(u32 tilemapSrcAddr,
                                     const struct RomGbaScreen03bTilemap1Calls *calls, void *ctx);
void RomGbaLinkCopyTourneyTilemapBCb(u32 tilemapSrcAddr,
                                     const struct RomGbaScreen03bTilemap1Calls *calls, void *ctx);
void RomGbaLinkDrawCursorCb(u8 *ewram, u32 r5,
                            const struct RomGbaLinkDrawCursorCalls *calls, void *ctx);
void RomGbaLinkOpenMsgIfChangedCb(u8 *ewram, u32 msgId, u32 r5,
                                  const struct RomGbaLinkOpenMsgIfChangedCalls *calls, void *ctx);
u32  RomGbaLinkPoll4PlayerReadyCb(u8 *ewram, u32 r5,
                                  const struct RomGbaLinkPoll4PlayerReadyCalls *calls, void *ctx);
/* end cprep88 */

/* cprep89 */
struct RomGbaNaviCustHpTierCalls {
    s32 (*biosDiv)(void *ctx, s32 num, s32 denom); /* BIOS svc #6 */
}; /* RomGbaNaviCustHpTierCalls */

struct RomGbaNaviCustDrawGridTilesCalls {
    u32  (*getPlacedProgram)(void *ctx, u32 slotIdx);    /* 0x08046DAC -> r7 */
    u32  (*getProgram)(void *ctx, u32 progId);           /* 0x08046D9C -> r7 */
    void (*iwramWrite16)(void *ctx, u32 addr, u32 val);  /* IWRAM 0x03002B30+ */
}; /* RomGbaNaviCustDrawGridTilesCalls */

struct RomGbaLinkOpenCustomDialogueCalls {
    void (*openCustomDialogue)(void *ctx, u32 tableAddr, u32 msgId); /* 0x0804E3B4 */
}; /* RomGbaLinkOpenCustomDialogueCalls */

struct RomGbaLinkIsBusyCalls {
    u32 (*check483D4)(void *ctx, u32 linkWord); /* 0x080483D4 */
}; /* RomGbaLinkIsBusyCalls */

struct RomGbaMailListRenderCalls {
    void (*bgFillRect)(void *ctx, u32 x, u32 y, u32 bg, u32 tile, u32 w, u32 h); /* 0x08001E18 */
    void (*step53FA8)(void *ctx);                                                /* 0x08053FA8 */
    void (*step53FE4)(void *ctx);                                                /* 0x08053FE4 */
    u32  (*check4A49C)(void *ctx);                                               /* 0x0804A49C */
    u32  (*rebuildList4ABBC)(void *ctx, u32 arg0);                               /* 0x0804ABBC */
    void (*update4ACCC)(void *ctx);                                              /* 0x0804ACCC */
    void (*update4AD04)(void *ctx);                                              /* 0x0804AD04 */
    void (*drawList4A678)(void *ctx, u32 scrollPos, u32 dstBuf);                 /* 0x0804A678 */
    void (*update4A914)(void *ctx);                                              /* 0x0804A914 */
    void (*update4A670)(void *ctx);                                              /* 0x0804A670 */
    void (*update4A8E0)(void *ctx);                                              /* 0x0804A8E0 */
    u32  (*drawCursor384E0)(void *ctx, u32 x, u32 y, u32 anim, u32 blink);       /* 0x080384E0 -> r2 */
    void (*drawArrow4A334)(void *ctx, u32 x, u32 y, u32 dir);                    /* 0x0804A334 */
}; /* RomGbaMailListRenderCalls */

struct RomGbaDialogueDecompressArchivesCalls {
    u32  (*getArchive4E4B8)(void *ctx, u32 which);          /* 0x0804E4B8 */
    u32  (*getArchive4E524)(void *ctx);                     /* 0x0804E524 */
    void (*lz77UnCompVram)(void *ctx, u32 src, u32 dst);    /* 0x08111894 */
}; /* RomGbaDialogueDecompressArchivesCalls */

struct RomGbaDialogueOpenWithIconsCalls {
    void (*openCustomDialogue)(void *ctx, u32 tableAddr, u32 msgId);       /* 0x0804E3B4 */
    void (*copyHalfwords)(void *ctx, u32 src, u32 dst, u32 byteLen);       /* 0x08000982 */
}; /* RomGbaDialogueOpenWithIconsCalls */

struct RomGbaTextWindowSelectScriptCalls {
    void (*init5393C)(void *ctx, u32 arg0);                /* 0x0805393C */
    void (*clearFlags4E66C)(void *ctx, u32 mask, u32 r5);  /* 0x0804E66C */
}; /* RomGbaTextWindowSelectScriptCalls */

u32  RomGbaNaviCustHpTierGetCb(const u8 *ewram, u32 slAddr, u32 altTable,
                               const struct RomGbaNaviCustHpTierCalls *calls, void *ctx);
void RomGbaNaviCustDrawGridTilesCb(const u8 *ewram, u32 slAddr, const u8 *rom, u32 romSize,
                                   u32 styleIdx, u32 r7Init,
                                   u32 baseTableAddr, u32 plusTableAddr,
                                   const struct RomGbaNaviCustDrawGridTilesCalls *calls,
                                   void *ctx);
void RomGbaLinkOpenCustomDialogueCb(u32 msgId,
                                    const struct RomGbaLinkOpenCustomDialogueCalls *calls,
                                    void *ctx);
void RomGbaLinkInputMaskCopy(u8 *ewram, u32 slAddr, u32 mask, u32 r5);
void RomGbaLinkStateSetParams(u8 *ewram, u32 param1C, u32 param0A, u32 param0E);
void RomGbaLinkStateInitSession(u8 *ewram, u32 transferSize, u32 profileIdx,
                                u32 modeByte3, u32 modeByte2);
u32  RomGbaLinkIsBusyCb(const u8 *ewram, const struct RomGbaLinkIsBusyCalls *calls, void *ctx);
void RomGbaMailListRenderCb(u8 *ewram, u32 slAddr, u32 r5,
                            const struct RomGbaMailListRenderCalls *calls, void *ctx);
void RomGbaDialogueDecompressArchivesCb(const struct RomGbaDialogueDecompressArchivesCalls *calls,
                                        void *ctx);
void RomGbaDialogueOpenWithIconsCb(const u8 *ewram, u32 slAddr, u32 tableAddr, u32 msgId,
                                   u32 srcHalfwordsAddr,
                                   const struct RomGbaDialogueOpenWithIconsCalls *calls,
                                   void *ctx);
u32  RomGbaTextWindowSelectScriptCb(u8 *ewram, const u8 *rom, u32 romSize, u32 msgIndex, u32 r5,
                                    const struct RomGbaTextWindowSelectScriptCalls *calls,
                                    void *ctx);
void RomGbaTextWindowClearFlags(u8 *ewram, u32 mask, u32 r5);
u32  RomGbaTextWindowTestFlags(const u8 *ewram, u32 mask, u32 r5);
/* end cprep89 */

/* cprep90 */
struct RomGbaHeldChipAttackRegs {
    u32 r0;
    u32 r1;
    u32 r2;
    u32 r4;
    u32 r6;
    u32 r7;
}; /* RomGbaHeldChipAttackRegs */

struct RomGbaHeldChipLoadAttackRegsCalls {
    u32 (*getChip)(void *ctx, u32 chipId); /* 0x080190D0 */
}; /* RomGbaHeldChipLoadAttackRegsCalls */

struct RomGbaObjSpawn47ClearFlag4Calls {
    u32 (*spawnE70D6)(void *ctx, u32 r3, u32 r5, u32 r6); /* 0x080E70D6 */
}; /* RomGbaObjSpawn47ClearFlag4Calls */

struct RomGbaObjStepAndNotifyCF7CCalls {
    void (*step53FA8)(void *ctx);                  /* 0x08053FA8 */
    void (*step53FE4)(void *ctx);                  /* 0x08053FE4 */
    void (*notifyCF7C)(void *ctx, u32 r0, u32 r1); /* 0x0810CF7C */
}; /* RomGbaObjStepAndNotifyCF7CCalls */

struct RomGbaCutsceneBoxDrawCalls {
    void (*bgCopyTilemap1)(void *ctx, u32 x, u32 y, u32 bg, u32 srcAddr, u32 w, u32 h); /* 0x08001DFC */
    void (*renderTextOrGfx)(void *ctx, u32 srcTable, u32 idx, u32 ewramDst, u32 vramDst,
                            u32 r4, u32 r5, u32 extraAddr, u32 r7);                     /* 0x0805397C */
}; /* RomGbaCutsceneBoxDrawCalls */

struct RomGbaEventFlagCountCalls {
    u32 (*testEventFlag)(void *ctx, u32 flagId); /* 0x080250A0 */
}; /* RomGbaEventFlagCountCalls */

struct RomGbaSpriteSet3DigitSubOamMaskCalls {
    void (*biosDivRem)(void *ctx, s32 num, s32 denom, s32 *qOut, s32 *rOut); /* BIOS svc #6 */
    void (*setSubOamMask)(void *ctx, u32 mask);                              /* 0x08002FF8 */
}; /* RomGbaSpriteSet3DigitSubOamMaskCalls */

struct RomGbaObjInitSpriteRowCalls {
    void (*call2E10)(void *ctx);           /* 0x08002E10 */
    void (*call283C)(void *ctx);           /* 0x0800283C */
    void (*call2FE2)(void *ctx);           /* 0x08002FE2 */
    void (*call2E80)(void *ctx, u32 arg0); /* 0x08002E80 */
}; /* RomGbaObjInitSpriteRowCalls */

u32  RomGbaHeldChipTest(const u8 *ewram, u32 r5);
void RomGbaHeldChipLoadAttackRegsCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r5,
                                    struct RomGbaHeldChipAttackRegs *out,
                                    const struct RomGbaHeldChipLoadAttackRegsCalls *calls,
                                    void *ctx);
u32  RomGbaObjSpawn47ClearFlag4Cb(u8 *ewram, u32 r5, u32 r6,
                                  const struct RomGbaObjSpawn47ClearFlag4Calls *calls, void *ctx);
void RomGbaObjStepAndNotifyCF7CCb(const u8 *ewram, u32 flag, u32 r5,
                                  const struct RomGbaObjStepAndNotifyCF7CCalls *calls, void *ctx);
void RomGbaOverworldNpcSetStateOrPending(u8 *ewram, u32 newState, u32 r5);
void RomGbaPlayerNpcClearField0C(u8 *ewram, u32 slAddr);
u32  RomGbaOverworldStateGetField1A(const u8 *ewram, u32 slAddr);
u32  RomGbaOverworldNpcFindById(const u8 *ewram, u32 targetId);
void RomGbaCutsceneBoxDrawCb(u8 *ewram, u32 slAddr, u32 baseX, u32 r5,
                             u32 tilemap1Addr, u32 tilemap2Addr, u32 extraAddr,
                             const struct RomGbaCutsceneBoxDrawCalls *calls, void *ctx);
u32  RomGbaEventFlagCountRange436Cb(const u8 *ewram, u32 slAddr,
                                    const struct RomGbaEventFlagCountCalls *calls, void *ctx);
u32  RomGbaEventFlagCountRange159Cb(const u8 *ewram, u32 slAddr,
                                    const struct RomGbaEventFlagCountCalls *calls, void *ctx);
s32  RomGbaLerpHalfStep(s32 cur, s32 target);
void RomGbaSpriteSet3DigitSubOamMaskCb(u8 *ewram, s32 value, u32 r5,
                                       const struct RomGbaSpriteSet3DigitSubOamMaskCalls *calls,
                                       void *ctx);
void RomGbaObjInitSpriteRowCb(u8 *ewram, u32 r5, u32 r7,
                              const struct RomGbaObjInitSpriteRowCalls *calls, void *ctx);
u32  RomGbaSlotTable14C0GetByte1(const u8 *ewram, u32 idx);
/* end cprep90 */

/* cprep91 */
struct RomGbaLoadDefaultFontCalls {
    void (*copyByEightWords)(void *ctx, u32 src, u32 dst, u32 len); /* 0x080009A8 */
}; /* RomGbaLoadDefaultFontCalls */

struct RomGbaObjectPoolClearKindCalls {
    void (*zeroFill)(void *ctx, u32 dst, u32 len); /* 0x080009E4 */
}; /* RomGbaObjectPoolClearKindCalls */

struct RomGbaGameStateResetCalls {
    void (*sub_080A6CDA)(void *ctx);
    void (*sub_0802DA28)(void *ctx);
    void (*clearKind2SpriteTileCache)(void *ctx); /* 0x0800437A */
    void (*clearEventFlagHL)(void *ctx, u32 hi, u32 lo); /* 0x08025064 */
    void (*sub_0802F6F0)(void *ctx);
    void (*sub_0800388E)(void *ctx);
}; /* RomGbaGameStateResetCalls */

struct RomGbaNewGameInitCalls {
    void (*clearTournaments)(void *ctx);      /* 0x080438C4 */
    void (*sub_0804489C)(void *ctx);
    void (*sub_08044600)(void *ctx);
    void (*clearAllEventFlags)(void *ctx);    /* 0x08024FFC */
    void (*clearFlagLog15C0)(void *ctx);      /* 0x080251D6 */
    void (*sub_080251F4)(void *ctx);
    void (*shopStockInit)(void *ctx);         /* 0x0804BB60 */
    void (*inventoryInit)(void *ctx);         /* 0x0802D410 */
    void (*sub_080A6EE6)(void *ctx);
    void (*sub_080A6F18)(void *ctx);
    void (*sub_080A6F20)(void *ctx);
    void (*sub_080A6F3A)(void *ctx);
    void (*sub_08047310)(void *ctx);
    void (*sub_08042FC4)(void *ctx);
    void (*sub_08047330)(void *ctx);
    void (*sub_0808F410)(void *ctx);
    void (*sub_0809F588)(void *ctx);
    void (*sub_080A5270)(void *ctx);
    void (*sub_080037FC)(void *ctx);
    void (*sub_08050DB8)(void *ctx);
    void (*mysteryDataInitState)(void *ctx);  /* 0x080ADD8C */
    void (*mysteryDataAdvanceAll)(void *ctx); /* 0x080ADE5C */
    void (*setEventFlagPair)(void *ctx, u32 hi, u32 lo); /* 0x08025048 */
    void (*setEventFlagRangeHL)(void *ctx, u32 hi, u32 lo, u32 count); /* 0x080250B6 */
    void (*sub_0802D734)(void *ctx, u32 arg);
    void (*modCardSlotsInit)(void *ctx);      /* 0x08034FAC */
    void (*sub_08034FC0)(void *ctx);
    void (*clearEventFlagHL)(void *ctx, u32 hi, u32 lo); /* 0x08025064 */
    void (*mysteryDataRollAllGreen)(void *ctx); /* 0x080ADDA0 */
    void (*sub_08043F34)(void *ctx);
    void (*sub_08006208)(void *ctx);
    void (*sub_08019708)(void *ctx);
    void (*chipPackInit)(void *ctx);          /* 0x080192A8 */
    void (*loadPresetFolder)(void *ctx, u32 tableAddr, u32 folderIdx); /* 0x080190E0 */
    void (*sub_08043098)(void *ctx);
    void (*sub_080431FC)(void *ctx);
    void (*sub_08043218)(void *ctx);
    void (*sub_0800D668)(void *ctx);
    void (*sub_08007FE8)(void *ctx);
    void (*sub_0803C57E)(void *ctx);
    void (*sub_0800E8DA)(void *ctx);
    void (*sub_0800EC4C)(void *ctx);
    void (*sub_0800EBB6)(void *ctx);
    void (*sub_080477DC)(void *ctx);
    void (*sub_080A0510)(void *ctx);
}; /* RomGbaNewGameInitCalls */

struct RomGbaBattleWorkAreaInitCalls {
    u32  (*sub_080406A4)(void *ctx);
    void (*sub_08035130)(void *ctx);
    void (*zeroFillWords)(void *ctx, u32 dst, u32 len); /* 0x08000938 */
    void (*byteFill)(void *ctx, u32 dst, u32 len, u32 val); /* 0x080009BC */
    void (*zeroFill090C)(void *ctx, u32 dst, u32 len);  /* 0x0800090C */
    void (*zeroFill0958)(void *ctx, u32 dst, u32 len);  /* 0x08000958 */
    void (*sub_080078CC)(void *ctx);
    void (*sub_08006A40)(void *ctx);
    void (*sub_080853F8)(void *ctx);
    void (*sub_08006AA0)(void *ctx);
    void (*sub_08017AC4)(void *ctx);
    void (*sub_0800B7CE)(void *ctx);
    void (*sub_0800D690)(void *ctx, u32 side);
    void (*sub_08009108)(void *ctx);
    void (*sub_08007AA4)(void *ctx);
    void (*sub_08007D68)(void *ctx);
    void (*sub_08007E20)(void *ctx);
    void (*sub_0801910C)(void *ctx);
    void (*sub_0800805A)(void *ctx);
    void (*sub_0800C67E)(void *ctx);
    void (*sub_08002814)(void *ctx);
    void (*sub_0800EF08)(void *ctx);
    void (*sub_08022FA8)(void *ctx);
    void (*sub_08007C6A)(void *ctx);
    void (*sub_080078E2)(void *ctx);
    void (*sub_08022D3E)(void *ctx);
}; /* RomGbaBattleWorkAreaInitCalls */

struct RomGbaBattleResultCodeCalls {
    u32 (*checkBattleInactive)(void *ctx); /* 0x08007948 */
}; /* RomGbaBattleResultCodeCalls */

struct RomGbaBattleEnterState14Calls {
    void (*sub_0800B5C4)(void *ctx);
    u32  (*sub_0800F5BC)(void *ctx, u32 side);
    void (*sub_0800F5B0)(void *ctx, u32 side, u32 val);
    void (*sub_0800F6C4)(void *ctx, u32 side);
}; /* RomGbaBattleEnterState14Calls */

struct RomGbaBattleSpawnBannerEffectCalls {
    void (*panelToCoords)(void *ctx, u32 col, u32 row, u32 *outX, u32 *outY); /* 0x0800AB3E */
    void (*spawnEffect)(void *ctx, u32 x, u32 y, u32 z, u32 param4);          /* 0x080E18EE */
    void (*playSfx)(void *ctx, u32 sfxId);                                    /* 0x08000560 */
}; /* RomGbaBattleSpawnBannerEffectCalls */

struct RomGbaBattleSideValueLookupCalls {
    u32 (*getSideVar)(void *ctx, u32 side, u32 off); /* 0x0800D772 */
}; /* RomGbaBattleSideValueLookupCalls */

struct RomGbaPanelCountByTypeCalls {
    u32 (*getPanelAddr)(void *ctx, u32 col, u32 row); /* 0x08009ABC */
}; /* RomGbaPanelCountByTypeCalls */

struct RomGbaActorScalePairCalls {
    u32 (*getActorFacingDir)(void *ctx, u32 actorAddr); /* 0x0800AB88 */
}; /* RomGbaActorScalePairCalls */

struct RomGbaActorTryMoveTableCalls {
    u32 (*isValidPanel)(void *ctx, u32 col, u32 row);                  /* 0x08009E98 */
    u32 (*getActorStatusFlags)(void *ctx, u32 actorAddr);              /* 0x08012F96 */
    u32 (*panelTestMasks)(void *ctx, u32 col, u32 row, u32 m0, u32 m1);/* 0x08009EAC */
}; /* RomGbaActorTryMoveTableCalls */

struct RomGbaActorTryMoveOwnSideCalls {
    u32 (*isValidPanel)(void *ctx, u32 col, u32 row);                  /* 0x08009E98 */
    u32 (*getActorStatusFlags)(void *ctx, u32 actorAddr);              /* 0x08012F96 */
    u32 (*panelIsOwnSide)(void *ctx, u32 col, u32 row);                /* 0x08009ED8 */
    u32 (*panelTestMasks)(void *ctx, u32 col, u32 row, u32 m0, u32 m1);/* 0x08009EAC */
}; /* RomGbaActorTryMoveOwnSideCalls */

u32  RomGbaSpriteFrameBuildOam(u8 *ewram, const u8 *rom, u32 romSize, u32 sizeTableAddr,
                               u32 frameTblAddr, u32 animFlags, u32 oamDstAddr,
                               s32 x, s32 y, u32 pal, u32 tileBase, s32 tileBudget,
                               u32 *outR1, u32 *outR2);
void RomGbaLoadDefaultFontAndPaletteCb(u32 fontRomAddr, u32 palRomAddr,
                                       const struct RomGbaLoadDefaultFontCalls *calls, void *ctx);
u32  RomGbaTileAnimGetScratchBuffer(const u8 *rom, u32 romSize, u32 tableAddr, u32 index);
void RomGbaObjectPoolClearKindCb(u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 allocMaskPtrTableAddr, u32 poolInitDescsAddr, u32 kind,
                                 const struct RomGbaObjectPoolClearKindCalls *calls, void *ctx);
void RomGbaObjectKind2ClearSpriteTileCache(u8 *ewram);
void RomGbaGameStateResetForNewMapCb(u8 *ewram, u32 slAddr,
                                     const struct RomGbaGameStateResetCalls *calls, void *ctx);
void RomGbaNewGameInitCb(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr,
                         u32 startPosAddr, u32 presetFoldersAddr,
                         const struct RomGbaNewGameInitCalls *calls, void *ctx);
void RomGbaBattleWorkAreaInitCb(u8 *ewram, u32 slAddr,
                                const struct RomGbaBattleWorkAreaInitCalls *calls, void *ctx);
u32  RomGbaBattleResultCodeCb(const u8 *ewram, u32 slAddr,
                              const struct RomGbaBattleResultCodeCalls *calls, void *ctx);
void RomGbaBattleFlags11Clear(u8 *ewram, u32 slAddr, u32 mask);
void RomGbaBattleEnterState14Cb(u8 *ewram, u32 slAddr,
                                const struct RomGbaBattleEnterState14Calls *calls, void *ctx);
void RomGbaBattleSpawnBannerEffectCb(const u8 *ewram, u32 slAddr, u32 col, u32 row,
                                     const struct RomGbaBattleSpawnBannerEffectCalls *calls, void *ctx);
u32  RomGbaBattleSideValueLookupCb(const u8 *rom, u32 romSize, u32 tableAddr, u32 side,
                                   const struct RomGbaBattleSideValueLookupCalls *calls, void *ctx);
u32  RomGbaPanelCountByTypeInColumnCb(const u8 *ewram, u32 col, u32 type,
                                      const struct RomGbaPanelCountByTypeCalls *calls, void *ctx);
u32  RomGbaActorScalePairByFlagBitCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 tableAddr,
                                     u32 actorAddr, const struct RomGbaActorScalePairCalls *calls,
                                     void *ctx, u32 *outR1, u32 *outR2);
u32  RomGbaActorTryMoveByTableCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 tableAddr,
                                 u32 col, u32 row, u32 actorAddr,
                                 const struct RomGbaActorTryMoveTableCalls *calls, void *ctx);
u32  RomGbaActorTryMoveByTableOwnSideCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 tableAddr,
                                        u32 col, u32 row, u32 actorAddr,
                                        const struct RomGbaActorTryMoveOwnSideCalls *calls, void *ctx);
/* end cprep91 */

/* cprep92 */
struct RomGbaActorSetDirectionCalls {
    u32 (*computeDirection)(void *ctx, u32 arg0, u32 actorAddr); /* 0x0800AF90 */
}; /* RomGbaActorSetDirectionCalls */

struct RomGbaActorTimedStatusTickCalls {
    u32  (*isBattlePaused)(void *ctx);       /* 0x08007A12 */
    u32  (*checkBattleInactive)(void *ctx);  /* 0x08007948 */
    void (*onExpire)(void *ctx, u32 actorAddr); /* 0x08012DC0 */
}; /* RomGbaActorTimedStatusTickCalls */

struct RomGbaActorPickAutoDodgeCalls {
    u32 (*getActorVar)(void *ctx, u32 actorAddr, u32 off);              /* 0x0800D7CA */
    u32 (*getActorStatusFlags)(void *ctx, u32 actorAddr);               /* 0x08012F96 */
    u32 (*tryMoveOwnSide)(void *ctx, u32 col, u32 row, u32 actorAddr);  /* 0x0800ADA8 */
}; /* RomGbaActorPickAutoDodgeCalls */

struct RomGbaActorSpawnEffectAheadCalls {
    u32  (*getActorFacingDir)(void *ctx, u32 actorAddr); /* 0x0800AB88 */
    void (*spawnEffectAhead)(void *ctx, u32 col, u32 row, u32 arg3, u32 arg0, u32 arg1, u32 actorAddr); /* 0x080CD45A */
    u32  (*getSideVar)(void *ctx, u32 side, u32 off);    /* 0x0800D772 */
    void (*claimPanel)(void *ctx, u32 col, u32 row, u32 val, u32 actorAddr); /* 0x0800B6DC */
}; /* RomGbaActorSpawnEffectAheadCalls */

struct RomGbaActorDispatchChargeKindCalls {
    u32 (*getActorVar)(void *ctx, u32 actorAddr, u32 off);       /* 0x0800D7CA */
    u32 (*sub_080CC614)(void *ctx, u32 arg0, u32 actorAddr);     /* 0x080CC614 */
    u32 (*indirectFn)(void *ctx, u32 target, u32 arg0, u32 actorAddr); /* indirect */
}; /* RomGbaActorDispatchChargeKindCalls */

struct RomGbaActorRespawnAuraCalls {
    void (*deleteObj)(void *ctx, u32 objAddr);                   /* 0x080CC614 */
    u32  (*getActorVar)(void *ctx, u32 actorAddr, u32 off);      /* 0x0800D7CA */
    u32  (*spawnCompanion)(void *ctx, u32 compId, u32 actorAddr);/* 0x080CC5F4 */
}; /* RomGbaActorRespawnAuraCalls */

struct RomGbaActorSpawnStatusObjCalls {
    u32  (*getActorVar)(void *ctx, u32 actorAddr, u32 off);      /* 0x0800D7CA */
    u32  (*spawnCompanion)(void *ctx, u32 compId, u32 actorAddr);/* 0x080CC5F4 */
    void (*indirectFn)(void *ctx, u32 target, u32 actorAddr, u32 outSlotAddr); /* indirect */
}; /* RomGbaActorSpawnStatusObjCalls */

struct RomGbaActorInputSampleCalls {
    u32 (*getSideInputRec)(void *ctx, u32 side); /* 0x0800BFF4 */
    u32 (*isBattlePaused)(void *ctx);            /* 0x08007A12 */
    u32 (*sub_08007E46)(void *ctx);              /* 0x08007E46 */
    u32 (*checkBattleInactive)(void *ctx);       /* 0x08007948 */
}; /* RomGbaActorInputSampleCalls */

struct RomGbaActorStartHitReactionCalls {
    void (*clearFlags4C)(void *ctx, u32 mask, u32 actorAddr);                     /* 0x0800C1F2 */
    void (*sub_08015B9E)(void *ctx, u32 flags);                                   /* 0x08015B9E */
    void (*readNaviAttackRow)(void *ctx, u32 side, u32 *outR0, u32 *outR1, u32 *outR2); /* 0x08022FCC */
    u32  (*sub_08007EFA)(void *ctx, u32 side);                                    /* 0x08007EFA */
    void (*sub_080164B4)(void *ctx, u32 id14, u32 v8, u32 v6, u32 arg3);          /* 0x080164B4 */
    void (*sub_0800C9AC)(void *ctx, u32 state, u32 actorAddr);                    /* 0x0800C9AC */
}; /* RomGbaActorStartHitReactionCalls */

struct RomGbaActorRecord70EnterCalls {
    u32 (*getChipRecord)(void *ctx, u32 chipId); /* 0x080190D0 */
}; /* RomGbaActorRecord70EnterCalls */

struct RomGbaActorEnterFormCalls {
    void (*sub_0800D8C2)(void *ctx, u32 actorAddr);              /* 0x0800D8C2 */
    u32  (*getSideSlot)(void *ctx, u32 side);                    /* 0x0800BFEA */
    void (*zeroFill0918)(void *ctx, u32 dst, u32 len);           /* 0x08000918 */
    u32  (*getActorVar)(void *ctx, u32 actorAddr, u32 off);      /* 0x0800D7CA */
    void (*indirectFn)(void *ctx, u32 target, u32 actorAddr);    /* indirect */
    void (*sub_0800BA3C)(void *ctx, u32 form, u32 actorAddr);    /* 0x0800BA3C */
    void (*sub_0800BDAA)(void *ctx, u32 actorAddr);              /* 0x0800BDAA */
    void (*sub_0800BD48)(void *ctx, u32 actorAddr);              /* 0x0800BD48 */
    void (*sub_0800BCF4)(void *ctx, u32 actorAddr);              /* 0x0800BCF4 */
    void (*sub_0800C93C)(void *ctx, u32 actorAddr);              /* 0x0800C93C */
}; /* RomGbaActorEnterFormCalls */

struct RomGbaSideRecordReshuffleCalls {
    void (*sub_08000CFC)(void *ctx, u32 recAddr, u32 count); /* 0x08000CFC */
}; /* RomGbaSideRecordReshuffleCalls */

struct RomGbaActorClearQueueBlockCalls {
    void (*zeroFill0958)(void *ctx, u32 dst, u32 len); /* 0x08000958 */
}; /* RomGbaActorClearQueueBlockCalls */

struct RomGbaActorLoadChipRec70Calls {
    u32  (*getChipRecord)(void *ctx, u32 chipId);                 /* 0x080190D0 */
    u32  (*getChipPower)(void *ctx, u32 chipId, u32 side);        /* 0x08019348 */
    void (*sub_0800C9AC)(void *ctx, u32 family, u32 actorAddr);   /* 0x0800C9AC */
}; /* RomGbaActorLoadChipRec70Calls */

struct RomGbaTilemapRowCopyStride4Calls {
    void (*halfwordFill)(void *ctx, u32 dst, u32 byteLen, u32 fillVal); /* 0x080009C4 */
}; /* RomGbaTilemapRowCopyStride4Calls */

struct RomGbaPanelSearchAheadCalls {
    u32 (*getSideDir)(void *ctx, u32 side);                           /* 0x0800AB8A */
    u32 (*getPanelFlags)(void *ctx, u32 col, u32 row);                /* 0x08009A86 */
    u32 (*panelTestMasks)(void *ctx, u32 col, u32 row, u32 m0, u32 m1); /* 0x08009EAC */
    u32 (*isValidPanel)(void *ctx, u32 col, u32 row);                 /* 0x08009E98 */
    u32 (*getRng)(void *ctx);                                         /* 0x08001B16 */
    u32 (*biosDivMod)(void *ctx, u32 num, u32 den);                   /* svc #6 remainder */
}; /* RomGbaPanelSearchAheadCalls */

struct RomGbaPanelCollectCalls {
    u32 (*collectByPattern)(void *ctx, u32 col, u32 row, u32 m0, u32 m1,
                            u32 patPtr, u32 side, u32 *outR1, u32 *outR2); /* 0x0800F922 */
}; /* RomGbaPanelCollectCalls */

u32  RomGbaActorSetDirectionCb(u8 *ewram, u32 arg0, u32 actorAddr,
                               const struct RomGbaActorSetDirectionCalls *calls, void *ctx);
void RomGbaActorTimedStatusTickCb(u8 *ewram, u32 actorAddr,
                                  const struct RomGbaActorTimedStatusTickCalls *calls, void *ctx);
u32  RomGbaActorPickAutoDodgePanelCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                     u32 dirTableAddr, u32 flipTableAddr, u32 actorAddr,
                                     const struct RomGbaActorPickAutoDodgeCalls *calls, void *ctx,
                                     u32 *outR1);
void RomGbaActorSpawnEffectAheadAndClaimCb(const u8 *ewram, u32 arg0, u32 arg1, u32 arg3,
                                           u32 actorAddr,
                                           const struct RomGbaActorSpawnEffectAheadCalls *calls, void *ctx);
u32  RomGbaActorDispatchChargeKindCb(const u8 *rom, u32 romSize, u32 tableAddr,
                                     u32 arg0, u32 actorAddr,
                                     const struct RomGbaActorDispatchChargeKindCalls *calls, void *ctx);
void RomGbaActorRespawnAuraObjectCb(u8 *ewram, const u8 *rom, u32 romSize,
                                    u32 companionsTableAddr, u32 actorAddr,
                                    const struct RomGbaActorRespawnAuraCalls *calls, void *ctx);
void RomGbaActorSpawnStatusObjectCb(u8 *ewram, const u8 *rom, u32 romSize,
                                    u32 companionsTableAddr, u32 handlerTableAddr,
                                    u32 actorAddr, u32 outSlotAddr,
                                    const struct RomGbaActorSpawnStatusObjCalls *calls, void *ctx);
void RomGbaActorInputSampleCb(u8 *ewram, u32 side,
                              const struct RomGbaActorInputSampleCalls *calls, void *ctx);
u32  RomGbaActorFlags4CTest(const u8 *ewram, u32 slAddr, u32 mask, u32 side);
u32  RomGbaActorFlags4CSet(u8 *ewram, u32 mask, u32 actorAddr);
void RomGbaActorStartHitReactionCb(u8 *ewram, u32 reactionFlags, u32 actorAddr,
                                   const struct RomGbaActorStartHitReactionCalls *calls, void *ctx);
u32  RomGbaActorRecord70EnterCb(u8 *ewram, const u8 *rom, u32 romSize, u32 chipId, u32 actorAddr,
                                const struct RomGbaActorRecord70EnterCalls *calls, void *ctx);
void RomGbaActorEnterFormCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 formEntersTableAddr,
                            u32 actorAddr, const struct RomGbaActorEnterFormCalls *calls, void *ctx);
u32  RomGbaSideSlotAddress(const u8 *ewram, u32 index, u32 actorAddr);
void RomGbaSideRecordReshuffleCb(u8 *ewram, u32 actorAddr,
                                 const struct RomGbaSideRecordReshuffleCalls *calls, void *ctx);
void RomGbaActorClearQueueBlockCb(const u8 *ewram, u32 actorAddr,
                                  const struct RomGbaActorClearQueueBlockCalls *calls, void *ctx);
void RomGbaActorLoadChipIntoRecord70Cb(u8 *ewram, const u8 *rom, u32 romSize, u32 chipId, u32 actorAddr,
                                       const struct RomGbaActorLoadChipRec70Calls *calls, void *ctx);
void RomGbaTilemapRowCopyStride4Cb(u8 *ewram, u32 dstAddr, s32 count, u32 srcAddr, s32 max,
                                   const struct RomGbaTilemapRowCopyStride4Calls *calls, void *ctx);
u32  RomGbaPanelSearchAheadForNthTargetCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                          u32 sideMaskTableAddr, u32 col, u32 row,
                                          u32 mask0, u32 mask1, s32 nth, u32 actorAddr,
                                          const struct RomGbaPanelSearchAheadCalls *calls, void *ctx,
                                          u32 *outR1, u32 *outR2, u32 *outR3);
u32  RomGbaPanelCollectForSideCb(const u8 *rom, u32 romSize, u32 tableAddr,
                                 u32 col, u32 row, u32 mask0, u32 mask1, u32 patternIdx, u32 side,
                                 const struct RomGbaPanelCollectCalls *calls, void *ctx,
                                 u32 *outR1, u32 *outR2);
u32  RomGbaPanelCollectForOtherSideCb(const u8 *rom, u32 romSize, u32 tableAddr,
                                      u32 col, u32 row, u32 mask0, u32 mask1, u32 patternIdx, u32 side,
                                      const struct RomGbaPanelCollectCalls *calls, void *ctx,
                                      u32 *outR1, u32 *outR2);
/* end cprep92 */

/* cprep93 */
struct RomGbaBattleGaugeResetCalls {
    void (*clearBattleFlag)(void *ctx, u32 mask); /* 0x08007A80 */
}; /* RomGbaBattleGaugeResetCalls */

struct RomGbaHudStartNumberChangeCalls {
    void (*hudSetFlag)(void *ctx, u32 mask); /* 0x0801599C */
    void (*hudUpdate)(void *ctx, u32 mask);  /* 0x08015E78 */
}; /* RomGbaHudStartNumberChangeCalls */

struct RomGbaHudShowPortraitMessageCalls {
    u32  (*hudBusyMask)(void *ctx);                                     /* 0x0801627C */
    u32  (*allocSlot)(void *ctx);                                       /* 0x08025CA4 */
    void (*configSlot)(void *ctx, u32 r0, u32 r1, u32 r2, u32 slot);    /* 0x08025CD6 */
    void (*dmaQueuePushMode2)(void *ctx, u32 src, u32 dst, u32 size);   /* 0x0800087C */
    u32  (*bcdConvert)(void *ctx, u32 val);                             /* 0x08000A38 */
    void (*hudSetFlag)(void *ctx, u32 mask);                            /* 0x0801599C */
    void (*hudUpdate)(void *ctx, u32 mask);                             /* 0x08015E78 */
    void (*hudClearFlag)(void *ctx, u32 mask);                          /* 0x08015B9E */
}; /* RomGbaHudShowPortraitMessageCalls */

struct RomGbaHudCloseMessage100Calls {
    u32  (*hudBusyMask)(void *ctx);                                     /* 0x0801627C */
    void (*hudClearFlag)(void *ctx, u32 mask);                          /* 0x08015B9E */
    void (*freeSlot)(void *ctx, u32 slot);                              /* 0x08025CC6 */
    u32  (*hudSetupBanner)(void *ctx, u32 r0, u32 r1, u32 r2,
                           u32 r3, u32 r4, u32 recAddr);                /* 0x0801650C */
    void (*hudSetFlag)(void *ctx, u32 mask);                            /* 0x0801599C */
    void (*hudClearFlag2)(void *ctx, u32 mask);                         /* 0x08015988 */
}; /* RomGbaHudCloseMessage100Calls */

struct RomGbaHudDrawDigitByTableCalls {
    u32 (*drawText)(void *ctx, u32 textArcAddr, u32 msgId, u32 ewramBuf,
                    u32 vramDst, u32 r4, u32 r5, u32 fontGfxAddr, u32 r7); /* 0x0805397C */
}; /* RomGbaHudDrawDigitByTableCalls */

struct RomGbaHudCopyDigitTilesCalls {
    void (*dmaQueuePushMode2)(void *ctx, u32 src, u32 dst, u32 size); /* 0x0800087C */
}; /* RomGbaHudCopyDigitTilesCalls */

struct RomGbaActorTickPadEffectCalls {
    void (*loadPadPalette)(void *ctx, u32 idx); /* 0x0801E670 */
}; /* RomGbaActorTickPadEffectCalls */

struct RomGbaSpriteLoadPalette2E0Calls {
    void (*dmaQueuePushMode2)(void *ctx, u32 src, u32 dst, u32 size); /* 0x0800087C */
}; /* RomGbaSpriteLoadPalette2E0Calls */

struct RomGbaMapStateResetCalls {
    void (*zeroFillByWord)(void *ctx, u32 dst, u32 size); /* 0x08000938 */
}; /* RomGbaMapStateResetCalls */

struct RomGbaMapShowActorDialogueCalls {
    u32  (*getNaviStats)(void *ctx, u32 side);                    /* 0x0800D742 */
    void (*openCustomDialogue)(void *ctx, u32 textArc, u32 idx);  /* 0x0804E3B4 */
}; /* RomGbaMapShowActorDialogueCalls */

struct RomGbaNaviSetupAttackRecordCalls {
    u32  (*naviByte)(void *ctx, u32 actorAddr, u32 off);                  /* 0x0800D7CA */
    u32  (*indirectFn)(void *ctx, u32 target, u32 actorAddr, u32 rec70);  /* table 0x08022324 */
    void (*setElemLow)(void *ctx, u32 side, u32 val);                     /* 0x08022D4C */
    void (*setElemHigh)(void *ctx, u32 side, u32 val);                    /* 0x08022D68 */
}; /* RomGbaNaviSetupAttackRecordCalls */

struct RomGbaNaviChargeTimeValueCalls {
    u32 (*statusGetBits)(void *ctx, u32 actorAddr); /* 0x08012F96 */
    u32 (*getSideStruct)(void *ctx, u32 side);      /* 0x0800BFEA */
}; /* RomGbaNaviChargeTimeValueCalls */

struct RomGbaActorLoadChipRecord70FullCalls {
    u32  (*getChip)(void *ctx, u32 chipId);                      /* 0x080190D0 */
    void (*setAction)(void *ctx, u32 actorAddr, u32 actionId);   /* 0x0800C9AC */
    void (*hudClearFlag)(void *ctx, u32 mask);                   /* 0x08015B9E */
}; /* RomGbaActorLoadChipRecord70FullCalls */

struct RomGbaActorFlagsNotTestCalls {
    u32 (*statusGetBits)(void *ctx, u32 actorAddr); /* 0x08012F96 */
}; /* RomGbaActorFlagsNotTestCalls */

struct RomGbaPanelPatternContainsCalls {
    u32 (*getPattern)(void *ctx, u32 pattern);       /* 0x0801DAC8 */
    s32 (*getFacingSign)(void *ctx, u32 actorAddr);  /* 0x0800AB88 */
}; /* RomGbaPanelPatternContainsCalls */

void RomGbaBattleGaugeResetCb(u8 *ewram, const struct RomGbaBattleGaugeResetCalls *calls, void *ctx);
u32  RomGbaBattleObjectListDeactivate(u8 *ewram, u32 actorAddr);
void RomGbaHudStartNumberChangeCb(u8 *ewram, u32 slAddr, u32 r0, u32 r1,
                                  const struct RomGbaHudStartNumberChangeCalls *calls, void *ctx);
u32  RomGbaHudFlag20State(const u8 *ewram);
u32  RomGbaHudShowPortraitMessageCb(u8 *ewram, const u8 *rom, u32 romSize,
                                    u32 msgOff, u32 numVal,
                                    u32 msgTableAddr, u32 digitTableAddr, u32 palSrcAddr,
                                    const struct RomGbaHudShowPortraitMessageCalls *calls, void *ctx);
u32  RomGbaHudBusyMask(const u8 *ewram);
u32  RomGbaHudFlag100Active(const u8 *ewram);
u32  RomGbaHudCloseMessage100Cb(const u8 *ewram, u32 r0, u32 r1, u32 r2,
                                const struct RomGbaHudCloseMessage100Calls *calls, void *ctx);
u32  RomGbaHudFlag8000Active(const u8 *ewram);
void RomGbaHudDrawDigitByTableCb(u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 r0, u32 r1, u32 r2, u32 r3, u32 r4,
                                 u32 mapTableAddr, u32 baseTableAddr,
                                 u32 textArcAddr, u32 fontGfxAddr,
                                 const struct RomGbaHudDrawDigitByTableCalls *calls, void *ctx);
void RomGbaHudCopyDigitTilesCb(const u8 *ewram, u32 slAddr, u32 fontGfxAddr,
                               u32 row, u32 set, u32 dst,
                               const struct RomGbaHudCopyDigitTilesCalls *calls, void *ctx);
void RomGbaHudSetByte16(u8 *ewram, u8 val);
void RomGbaActorTickPadEffectCb(const u8 *ewram, u32 actorAddr,
                                const struct RomGbaActorTickPadEffectCalls *calls, void *ctx);
void RomGbaSpriteLoadPalette2E0Cb(u8 *ewram, u32 actorAddr, u32 palSrcAddr,
                                  const struct RomGbaSpriteLoadPalette2E0Calls *calls, void *ctx);
void RomGbaMapStateResetCb(u8 *ewram, u32 r0,
                           const struct RomGbaMapStateResetCalls *calls, void *ctx);
void RomGbaMapShowActorDialogueCb(const u8 *ewram, u32 slAddr, u32 r0, u32 textArcAddr,
                                  const struct RomGbaMapShowActorDialogueCalls *calls, void *ctx);
u32  RomGbaNaviSetupAttackRecordCb(u8 *ewram, const u8 *rom, u32 romSize,
                                   u32 r0, u32 actorAddr,
                                   u32 fnTableAddr, u32 dmgTableAddr, u32 elemTableAddr,
                                   const struct RomGbaNaviSetupAttackRecordCalls *calls, void *ctx);
u32  RomGbaNaviChargeTimeValueCb(const u8 *ewram, u32 actorAddr,
                                 const struct RomGbaNaviChargeTimeValueCalls *calls, void *ctx);
void RomGbaActorLoadChipRecord70FullCb(u8 *ewram, const u8 *rom, u32 romSize,
                                       u32 chipId, u32 r1, u32 r2, u32 actorAddr,
                                       const struct RomGbaActorLoadChipRecord70FullCalls *calls, void *ctx);
u32  RomGbaNaviAttackRowRead(const u8 *ewram, u32 index, u32 *outR1, u32 *outR2, u32 *outR3);
u32  RomGbaActorFlagsNotTestCb(u32 actorAddr, const struct RomGbaActorFlagsNotTestCalls *calls, void *ctx);
u32  RomGbaPanelPatternContainsCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                  u32 col, u32 row, u32 pattern, u32 actorAddr,
                                  const struct RomGbaPanelPatternContainsCalls *calls, void *ctx);
/* end cprep93 */

/* cprep94 */
struct RomGbaMapWorkClear28Calls {
    void (*zeroFillByWord)(void *ctx, u32 dst, u32 len); /* 0x08000938 */
}; /* RomGbaMapWorkClear28Calls */

struct RomGbaTextWaitAdvanceTickCalls {
    u32  (*readStatus41394)(void *ctx);    /* 0x08041394 */
    void (*onTimerZero3B304)(void *ctx);   /* 0x0803B304 */
    void (*onResetDelay110C08)(void *ctx); /* 0x08110C08 */
}; /* RomGbaTextWaitAdvanceTickCalls */

struct RomGbaGraphicsLoadListCalls {
    void (*lz77UncompVram)(void *ctx, u32 srcAddr, u32 dstAddr);            /* 0x08111894 */
    void (*copyByEightWords)(void *ctx, u32 srcAddr, u32 dstAddr, u32 len); /* 0x080009A8 */
}; /* RomGbaGraphicsLoadListCalls */

struct RomGbaSpriteLoadBySlotCalls {
    void (*queueOam25C84)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3); /* 0x08025C84 */
}; /* RomGbaSpriteLoadBySlotCalls */

struct RomGbaSpriteSlotPoolResetCalls {
    void (*copyWords)(void *ctx, u32 src, u32 dst, u32 len);            /* 0x08000994 */
    void (*wordFill)(void *ctx, u32 dst, u32 len, u32 val);             /* 0x080009E4 */
    void (*zeroFillByEightWords)(void *ctx, u32 dst, u32 len);          /* 0x08000958 */
    void (*writeIwram32)(void *ctx, u32 addr, u32 val);                 /* 0x03002A40 */
}; /* RomGbaSpriteSlotPoolResetCalls */

struct RomGbaColClipSegmentCalls {
    s32 (*divideBySub)(void *ctx, s32 dividend, s32 divisor); /* 0x08026D30 -> r7 */
}; /* RomGbaColClipSegmentCalls */

struct RomGbaColProjectDeltaCalls {
    s32 (*colRecordProject)(void *ctx, u32 outAddr, u32 r5, u32 r6); /* 0x08026DD4 */
}; /* RomGbaColProjectDeltaCalls */

struct RomGbaColShapeReadOut {
    s32 r0;
    u32 r1;
    u32 r3;
    u32 r5;
}; /* RomGbaColShapeReadOut */

void RomGbaMapWorkClear28Cb(const struct RomGbaMapWorkClear28Calls *calls, void *ctx);
void RomGbaTextWaitAdvanceTickCb(u8 *ewram, u32 r5,
                                 const struct RomGbaTextWaitAdvanceTickCalls *calls, void *ctx);
void RomGbaGraphicsLoadListCb(u8 *ewram, const u8 *rom, u32 romSize,
                              u32 listAddr, u32 dstListAddr, u32 workBufAddr,
                              const struct RomGbaGraphicsLoadListCalls *calls, void *ctx);
void RomGbaSpriteLoadBySlotCb(const u8 *rom, u32 romSize, u32 tableAddr,
                              u32 x, u32 y, u32 slot, u32 palOff,
                              const struct RomGbaSpriteLoadBySlotCalls *calls, void *ctx);
void RomGbaSpriteLoadBySlotNoOffsetCb(const u8 *rom, u32 romSize, u32 tableAddr,
                                      u32 x, u32 y, u32 slot,
                                      const struct RomGbaSpriteLoadBySlotCalls *calls, void *ctx);
void RomGbaSpriteSlotPoolResetCb(const u8 *rom, u32 romSize, u32 tableAddr,
                                 const struct RomGbaSpriteSlotPoolResetCalls *calls, void *ctx);
u32  RomGbaMapTileQueuePush(u8 *ewram, s32 x, s32 y);
void RomGbaColClipSegmentACb(const u8 *ewram, u32 edgeAddr,
                             s32 r2, s32 r3, s32 r4, s32 r5, u32 r6Mode,
                             const struct RomGbaColClipSegmentCalls *calls, void *ctx,
                             s32 *outR0, s32 *outR1);
void RomGbaColClipSegmentBCb(const u8 *ewram, u32 edgeAddr,
                             s32 r2, s32 r3, s32 r4, s32 r5, u32 r6Mode,
                             const struct RomGbaColClipSegmentCalls *calls, void *ctx,
                             s32 *outR0, s32 *outR1);
void RomGbaColClipSegmentCCb(const u8 *ewram, u32 edgeAddr,
                             s32 r2, s32 r3, s32 r4, s32 r5, u32 r6Mode,
                             const struct RomGbaColClipSegmentCalls *calls, void *ctx,
                             s32 *outR0, s32 *outR1);
void RomGbaColClipSegmentDCb(const u8 *ewram, u32 edgeAddr,
                             s32 r2, s32 r3, s32 r4, s32 r5, u32 r6Mode,
                             const struct RomGbaColClipSegmentCalls *calls, void *ctx,
                             s32 *outR0, s32 *outR1);
s32  RomGbaColDivideBySubtraction(s32 dividend, s32 divisor, s32 *outRem);
s32  RomGbaColRecordProject(u8 *ewram, u32 outAddr, u32 r5, u32 r6);
s32  RomGbaColProjectNoDeltaCb(u8 *ewram, u32 r0Src, u32 r5,
                               const struct RomGbaColProjectDeltaCalls *calls, void *ctx);
s32  RomGbaColProjectDiagonalPositiveCb(u8 *ewram, u32 r0Src, u32 r5,
                                        const struct RomGbaColProjectDeltaCalls *calls, void *ctx);
s32  RomGbaColProjectDiagonalNegativeCb(u8 *ewram, u32 r0Src, u32 r5,
                                        const struct RomGbaColProjectDeltaCalls *calls, void *ctx);
s32  RomGbaColProjectAxisOnlyCb(u8 *ewram, u32 r0Src, u32 r5,
                                const struct RomGbaColProjectDeltaCalls *calls, void *ctx);
u32  RomGbaColEdgeTestLtA(const u8 *ewram, u32 edgeAddr, s32 r2, s32 r3, s32 r4, s32 r5);
u32  RomGbaColEdgeTestLtB(const u8 *ewram, u32 edgeAddr, s32 r2, s32 r3, s32 r4, s32 r5);
u32  RomGbaColEdgeTestGtA(const u8 *ewram, u32 edgeAddr, s32 r2, s32 r3, s32 r4, s32 r5);
u32  RomGbaColEdgeTestGtB(const u8 *ewram, u32 edgeAddr, s32 r2, s32 r3, s32 r4, s32 r5);
s32  RomGbaColShapeRead(const u8 *ewram, const u8 *rom, u32 romSize, u32 mode,
                        struct RomGbaColShapeReadOut *out);
u32  RomGbaColModeSelect(u32 mode, u32 *outR5);
/* end cprep94 */

/* cprep95 */
struct RomGbaHpBoxGfxAddrs {
    u32 realTiles0;
    u32 realTiles1;
    u32 realPal;
    u32 cyberTiles;
    u32 cyberPal;
}; /* RomGbaHpBoxGfxAddrs */

struct RomGbaHpBoxLoadGraphicsCalls {
    void (*dmaPushMode2)(void *ctx, u32 src, u32 dst, u32 len); /* 0x0800087C */
}; /* RomGbaHpBoxLoadGraphicsCalls */

struct RomGbaHudOamCalls {
    void (*queueOam25C84)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3); /* 0x08025C84 */
}; /* RomGbaHudOamCalls */

struct RomGbaHudCounterDrawCalls {
    void (*copyByEightWords)(void *ctx, u32 src, u32 dst, u32 len);    /* 0x080009A8 */
    u32  (*bcdConvert)(void *ctx, u32 val);                            /* 0x08000A38 */
    void (*queueOam25C84)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3);  /* 0x08025C84 */
}; /* RomGbaHudCounterDrawCalls */

struct RomGbaPetOpenAllowedCalls {
    u32 (*checkFadeClear)(void *ctx);                    /* 0x08005B7C */
    u32 (*testEventFlag)(void *ctx, u32 bank, u32 bit);  /* 0x0802509C */
    u32 (*checkA6F7A)(void *ctx);                        /* 0x080A6F7A */
    u32 (*checkTextFlag53918)(void *ctx, u32 mask);      /* 0x08053918 */
    u32 (*checkCutscene2BDA2)(void *ctx);                /* 0x0802BDA2 */
}; /* RomGbaPetOpenAllowedCalls */

struct RomGbaInventoryAddNaviCustCalls {
    u32 (*findByColour)(void *ctx, u32 partId, u32 colour); /* 0x0802D6E8 */
    u32 (*inventoryAdd)(void *ctx, u32 id, u32 count);      /* 0x0802D42C */
}; /* RomGbaInventoryAddNaviCustCalls */

struct RomGbaInventoryGetNaviCustCalls {
    u32 (*findByColour)(void *ctx, u32 partId, u32 colour); /* 0x0802D6E8 */
    u32 (*inventoryGet)(void *ctx, u32 id);                 /* 0x0802D4A8 */
}; /* RomGbaInventoryGetNaviCustCalls */

struct RomGbaNaviCustPartByColourCalls {
    u32 (*getProgram)(void *ctx, u32 idx); /* 0x08046D9C -> r7 */
}; /* RomGbaNaviCustPartByColourCalls */

struct RomGbaMenuListCopy8Calls {
    u32  (*lookupEntry2DD98)(void *ctx);                   /* 0x0802DD98 -> r6 */
    u32  (*testEventFlag)(void *ctx, u32 bank, u32 bit);   /* 0x0802509C */
    void (*writeIwram16)(void *ctx, u32 addr, u16 val);    /* 0x03002C20+ */
}; /* RomGbaMenuListCopy8Calls */

struct RomGbaMenuCursorSpritesCalls {
    u32  (*testEventFlag)(void *ctx, u32 bank, u32 bit);   /* 0x0802509C */
    void (*writeIwram16)(void *ctx, u32 addr, u16 val);    /* 0x03002C10+ */
}; /* RomGbaMenuCursorSpritesCalls */

struct RomGbaGameEnterTitleModeCalls {
    void (*setBgPreset)(void *ctx, u32 preset); /* 0x08001BE8 */
    void (*subA8EB0)(void *ctx);                /* 0x080A8EB0 */
    void (*sub4E558)(void *ctx);                /* 0x0804E558 */
    void (*sub53908)(void *ctx, u32 mask);      /* 0x08053908 */
}; /* RomGbaGameEnterTitleModeCalls */

struct RomGbaGameResetFieldRecordCalls {
    void (*zeroFillByWord)(void *ctx, u32 dst, u32 len); /* 0x08000938 */
}; /* RomGbaGameResetFieldRecordCalls */

struct RomGbaOamListDigitsPairCalls {
    u32 (*bcdConvert)(void *ctx, u32 val); /* 0x08000A38 */
}; /* RomGbaOamListDigitsPairCalls */

struct RomGbaMenuIconTilesCopyCalls {
    u32  (*getChip)(void *ctx, u32 chipId);                      /* 0x080190D0 */
    void (*dmaPushMode1)(void *ctx, u32 src, u32 dst, u32 len);  /* 0x08000878 */
    void (*copyWords)(void *ctx, u32 src, u32 dst, u32 len);     /* 0x08000994 */
}; /* RomGbaMenuIconTilesCopyCalls */

struct RomGbaChipNameBankAddrs {
    u32 bank0;
    u32 bank1;
    u32 extTable;
}; /* RomGbaChipNameBankAddrs */

struct RomGbaMenuChipNameTilesCalls {
    void (*drawNameTiles2F5D0)(void *ctx, u32 bankAddr, u32 idx, u32 r2, u32 r3, u32 baseTile); /* 0x0802F5D0 */
}; /* RomGbaMenuChipNameTilesCalls */

struct RomGbaMenuChipElementTilesCalls {
    u32  (*getChip)(void *ctx, u32 chipId);                  /* 0x080190D0 */
    void (*copyWords)(void *ctx, u32 src, u32 dst, u32 len); /* 0x08000994 */
}; /* RomGbaMenuChipElementTilesCalls */

struct RomGbaMenuChipPowerCellsCalls {
    u32  (*getChip)(void *ctx, u32 chipId);                                  /* 0x080190D0 */
    void (*swiDiv)(void *ctx, u32 num, u32 den, u32 *outQuot, u32 *outRem);  /* svc #6 */
}; /* RomGbaMenuChipPowerCellsCalls */

struct RomGbaMenuChipListRedrawCalls {
    u32  (*check2FA40)(void *ctx, u32 chipId, u32 code);                                    /* 0x0802FA40 */
    void (*drawCodeCell)(void *ctx, u32 dst, u32 chipId, u32 code, u32 row);                /* 0x0802F228 */
    void (*drawIconTiles)(void *ctx, u32 dst, u32 chipId, u32 modeOff, u32 r5, u32 row);    /* 0x0802F098 */
    void (*drawNameTiles)(void *ctx, u32 dst, u32 chipId, u32 row);                         /* 0x0802F154 */
    void (*drawElemTiles)(void *ctx, u32 dst, u32 chipId, u32 row);                         /* 0x0802F1F0 */
    void (*drawPowerCells)(void *ctx, u32 dst, u32 chipId, u32 row);                        /* 0x0802F254 */
    void (*drawTextLine)(void *ctx, u32 index, u32 lineId);                                 /* 0x0802F590 */
    void (*clearWork2FA58)(void *ctx);                                                      /* 0x0802FA58 */
    void (*bgCopyTilemap1)(void *ctx, u32 x, u32 y, u32 bg, u32 src, u32 w, u32 h);         /* 0x08001DFC */
    void (*finish2F9B4)(void *ctx, u32 r5);                                                 /* 0x0802F9B4 */
}; /* RomGbaMenuChipListRedrawCalls */

struct RomGbaTabHeaderTables {
    u32 widthsAddr;
    u32 xAddr;
    u32 colOffTblAddr;
    u32 tilemapTblAddr;
}; /* RomGbaTabHeaderTables */

/* struct RomGbaBgCopyTilemap1Calls: defined by cprep86 above (cprep95's copy dropped in the merge) */

struct RomGbaMenuTabLabelDrawCalls {
    void (*copyWords)(void *ctx, u32 src, u32 dst, u32 len);                        /* 0x08000994 */
    void (*bgCopyTilemap1)(void *ctx, u32 x, u32 y, u32 bg, u32 src, u32 w, u32 h); /* 0x08001DFC */
}; /* RomGbaMenuTabLabelDrawCalls */

struct RomGbaMenuTextLineAddrs {
    u32 archiveAddr;
    u32 ewDstTbl;
    u32 vramDstTbl;
    u32 fontAddr;
}; /* RomGbaMenuTextLineAddrs */

struct RomGbaMenuTextLineDrawCalls {
    void (*drawText5397C)(void *ctx, u32 archive, u32 lineId, u32 ewDst, u32 vramDst,
                          u32 r4, u32 r5, u32 fontAddr, u32 r7); /* 0x0805397C */
}; /* RomGbaMenuTextLineDrawCalls */

struct RomGbaBgFillRectCalls {
    void (*bgFillRect)(void *ctx, u32 x, u32 y, u32 bg, u32 fillVal, u32 w, u32 h); /* 0x08001E18 */
}; /* RomGbaBgFillRectCalls */

struct RomGbaFolderListRedrawCalls {
    void (*drawDigitsPair)(void *ctx, u32 dst, u32 chipId, u32 count, u32 row);             /* 0x0802F038 */
    void (*drawCodeCell)(void *ctx, u32 dst, u32 chipId, u32 code, u32 row);                /* 0x0802F228 */
    void (*drawIconTiles)(void *ctx, u32 dst, u32 chipId, u32 modeOff, u32 r5, u32 row);    /* 0x0802F098 */
    void (*drawNameTiles)(void *ctx, u32 dst, u32 chipId, u32 row);                         /* 0x0802F154 */
    void (*drawElemTiles)(void *ctx, u32 dst, u32 chipId, u32 row);                         /* 0x0802F1F0 */
    void (*drawPowerCells)(void *ctx, u32 dst, u32 chipId, u32 row);                        /* 0x0802F254 */
    void (*bgCopyTilemap1)(void *ctx, u32 x, u32 y, u32 bg, u32 src, u32 w, u32 h);         /* 0x08001DFC */
}; /* RomGbaFolderListRedrawCalls */

void RomGbaHpBoxLoadGraphicsCb(const u8 *ewram, u32 slAddr,
                               const struct RomGbaHpBoxGfxAddrs *addrs,
                               const struct RomGbaHpBoxLoadGraphicsCalls *calls, void *ctx);
void RomGbaHudIconCycleDrawCb(u8 *ewram, const u8 *rom, u32 romSize, u32 tableAddr,
                              u32 setIdx, u32 r5,
                              const struct RomGbaHudOamCalls *calls, void *ctx);
void RomGbaHudStaticIconDrawCb(const struct RomGbaHudOamCalls *calls, void *ctx);
void RomGbaHudZennyCounterDrawCb(u8 *ewram, u32 slAddr, u32 r5, u32 palBaseAddr,
                                 const struct RomGbaHudCounterDrawCalls *calls, void *ctx);
u32  RomGbaPetOpenAllowedCb(const struct RomGbaPetOpenAllowedCalls *calls, void *ctx);
u32  RomGbaCutsceneActorSpawnEntry(u32 tableBase, u32 index);
u32  RomGbaInventoryAddNaviCustCb(u32 partId, u32 colour, u32 count,
                                  const struct RomGbaInventoryAddNaviCustCalls *calls, void *ctx);
u32  RomGbaInventoryGetNaviCustCb(u32 partId, u32 colour,
                                  const struct RomGbaInventoryGetNaviCustCalls *calls, void *ctx);
u32  RomGbaNaviCustPartIndexByColourCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                       u32 partId, u32 colour,
                                       const struct RomGbaNaviCustPartByColourCalls *calls, void *ctx);
void RomGbaMenuFlagsClear(u8 *ewram, u32 mask);
void RomGbaMenuListCopy8Cb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r5,
                           const struct RomGbaMenuListCopy8Calls *calls, void *ctx);
void RomGbaMenuCursorSpritesCb(const u8 *ewram, const u8 *rom, u32 romSize,
                               u32 table0Addr, u32 table1Addr,
                               const struct RomGbaMenuCursorSpritesCalls *calls, void *ctx);
void RomGbaGameEnterTitleModeCb(u8 *ewram, u32 slAddr,
                                const struct RomGbaGameEnterTitleModeCalls *calls, void *ctx);
void RomGbaGameResetFieldRecordCb(u8 *ewram, u32 slAddr,
                                  const struct RomGbaGameResetFieldRecordCalls *calls, void *ctx);
void RomGbaOamListDigitsPairCb(u8 *ewram, u32 dstAddr, u32 flag, u32 value, u32 row,
                               const struct RomGbaOamListDigitsPairCalls *calls, void *ctx);
void RomGbaMenuIconTilesCopyCb(u8 *ewram, const u8 *rom, u32 romSize, u32 tableAddr,
                               u32 dstAddr, u32 chipId, u32 modeOff, u32 r5, u32 row,
                               const struct RomGbaMenuIconTilesCopyCalls *calls, void *ctx);
void RomGbaMenuChipNameTilesCb(u8 *ewram, const u8 *rom, u32 romSize,
                               const struct RomGbaChipNameBankAddrs *banks,
                               u32 dstAddr, u32 chipId, u32 row,
                               const struct RomGbaMenuChipNameTilesCalls *calls, void *ctx);
void RomGbaMenuChipElementTilesCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 tableAddr,
                                  u32 dstAddr, u32 chipId, u32 row,
                                  const struct RomGbaMenuChipElementTilesCalls *calls, void *ctx);
void RomGbaMenuChipCodeCell(u8 *ewram, u32 dstAddr, u32 flag, u32 code, u32 row);
void RomGbaMenuChipPowerCellsCb(u8 *ewram, const u8 *rom, u32 romSize, u32 tableAddr,
                                u32 dstAddr, u32 chipId, u32 row,
                                const struct RomGbaMenuChipPowerCellsCalls *calls, void *ctx);
void RomGbaMenuChipListRedrawCb(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr,
                                u32 r5, u32 topIdx, u32 tabTilemapAddr,
                                const struct RomGbaMenuChipListRedrawCalls *calls, void *ctx);
void RomGbaMenuTabHeaderDrawCb(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr, u32 r5,
                               const struct RomGbaTabHeaderTables *tbl,
                               const struct RomGbaBgCopyTilemap1Calls *calls, void *ctx);
void RomGbaMenuTabLabelDrawCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr, u32 r5,
                              u32 glyphTblAddr, u32 xTblAddr,
                              const struct RomGbaMenuTabLabelDrawCalls *calls, void *ctx);
void RomGbaMenuTextLineDrawCb(const u8 *rom, u32 romSize, u32 index, u32 lineId,
                              const struct RomGbaMenuTextLineAddrs *addrs,
                              const struct RomGbaMenuTextLineDrawCalls *calls, void *ctx);
void RomGbaMenuClearTabColumnsCb(const u8 *ewram, u32 r5,
                                 const struct RomGbaBgFillRectCalls *calls, void *ctx);
u32  RomGbaMenuTabIndexLookup(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr, u32 tableAddr);
void RomGbaMenuDrawScrollMarkCb(const u8 *ewram, u32 r5, u32 tilemapAddr,
                                const struct RomGbaBgCopyTilemap1Calls *calls, void *ctx);
void RomGbaFolderListRedrawCb(u8 *ewram, u32 r5, u32 tabTilemapAddr,
                              const struct RomGbaFolderListRedrawCalls *calls, void *ctx);
/* end cprep95 */

/* cprep96 */
struct RomGbaPackListRedrawCalls {
    void (*drawDigitsPair)(void *ctx, u32 dst, u32 chipId, u32 count, u32 row);          /* 0x0802F038 */
    void (*drawCodeCell)(void *ctx, u32 dst, u32 chipId, u32 code, u32 row);             /* 0x0802F228 */
    void (*drawIconTiles)(void *ctx, u32 dst, u32 chipId, u32 modeOff, u32 r5, u32 row); /* 0x0802F098 */
    void (*drawNameTiles)(void *ctx, u32 dst, u32 chipId, u32 row);                      /* 0x0802F154 */
    void (*drawElemTiles)(void *ctx, u32 dst, u32 chipId, u32 row);                      /* 0x0802F1F0 */
    void (*drawPowerCells)(void *ctx, u32 dst, u32 chipId, u32 row);                     /* 0x0802F254 */
    void (*bgCopyTilemap1)(void *ctx, u32 x, u32 y, u32 bg, u32 src, u32 w, u32 h);      /* 0x08001DFC */
}; /* RomGbaPackListRedrawCalls */

struct RomGbaListClearColumnsCalls {
    void (*bgFillRect)(void *ctx, u32 x, u32 y, u32 bg, u32 fillVal, u32 w, u32 h); /* 0x08001E18 */
}; /* RomGbaListClearColumnsCalls */

struct RomGbaMenuGreyTabsCalls {
    u32 (*findObj540AA)(void *ctx, u32 objId, u32 *outObjAddr); /* 0x080540AA */
}; /* RomGbaMenuGreyTabsCalls */

struct RomGbaMenuHandleToggleKeyCalls {
    void (*playSfx)(void *ctx, u32 sfxId);                      /* 0x08000560 */
    u32  (*findObj540AA)(void *ctx, u32 objId, u32 *outObjAddr);/* 0x080540AA */
    void (*sub105B30)(void *ctx, u32 objAddr);                  /* 0x08105B30 */
}; /* RomGbaMenuHandleToggleKeyCalls */

struct RomGbaMenuMarkCardShowCalls {
    void (*spawnMenuSprite)(void *ctx, u32 r0, u32 r1, u32 r2); /* 0x08054056 */
    void (*playSfx)(void *ctx, u32 sfxId);                      /* 0x08000560 */
}; /* RomGbaMenuMarkCardShowCalls */

struct RomGbaMenuListEntryReadCalls {
    void (*refresh31630)(void *ctx, u32 r0); /* 0x08031630 */
}; /* RomGbaMenuListEntryReadCalls */

struct RomGbaChipUsableCheckCalls {
    u32 (*getChip)(void *ctx, u32 chipId); /* 0x080190D0 */
}; /* RomGbaChipUsableCheckCalls */

struct RomGbaMenuDrawTextFixedCalls {
    void (*drawText539E4)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3, u32 r4, u32 r5); /* 0x080539E4 */
}; /* RomGbaMenuDrawTextFixedCalls */

struct RomGbaMenuSetWindowRegsCalls {
    u32  (*getRecord2F714)(void *ctx, u32 r0);           /* 0x0802F714 */
    u32  (*testEventFlag)(void *ctx, u32 bank, u32 bit); /* 0x0802509C */
    void (*writeIwram16)(void *ctx, u32 addr, u16 val);  /* 0x03002BC4..CE */
}; /* RomGbaMenuSetWindowRegsCalls */

struct RomGbaMenuCollectSpecialChipsCalls {
    void (*zeroFillByByte)(void *ctx, u32 dst, u32 len); /* 0x0800090C */
    u32  (*inventoryGet)(void *ctx, u32 id);             /* 0x0802D4A8 */
}; /* RomGbaMenuCollectSpecialChipsCalls */

struct RomGbaMenuLoadPanelGraphicsCalls {
    void (*dmaPushMode2)(void *ctx, u32 src, u32 dst, u32 len); /* 0x0800087C */
    void (*dmaPushMode1)(void *ctx, u32 src, u32 dst, u32 len); /* 0x08000878 */
}; /* RomGbaMenuLoadPanelGraphicsCalls */

struct RomGbaSpecialChipCursorRefreshCalls {
    u32  (*drawText5397C)(void *ctx, u32 archive, u32 lineId, u32 ewDst, u32 vramDst,
                          u32 r4, u32 r5, u32 fontAddr, u32 r7); /* 0x0805397C */
    void (*drawMark327B8)(void *ctx, u32 r5);                    /* 0x080327B8 */
}; /* RomGbaSpecialChipCursorRefreshCalls */

struct RomGbaSpecialChipMarkDrawCalls {
    void (*bgFillRect)(void *ctx, u32 x, u32 y, u32 bg, u32 fillVal, u32 w, u32 h); /* 0x08001E18 */
    void (*bgCopyTilemap1)(void *ctx, u32 x, u32 y, u32 bg, u32 src, u32 w, u32 h); /* 0x08001DFC */
}; /* RomGbaSpecialChipMarkDrawCalls */

struct RomGbaLibraryFrameAddrs {
    u32 bg0;
    u32 panel0;
    u32 panel1;
    u32 panel2;
    u32 panel3;
}; /* RomGbaLibraryFrameAddrs */

struct RomGbaLinkMiscBgCopyCalls {
    void (*bgCopyTilemap1)(void *ctx, u32 x, u32 y, u32 bg, u32 src, u32 w, u32 h); /* 0x08001DFC */
}; /* RomGbaLinkMiscBgCopyCalls */

struct RomGbaMenuBlinkCursorDrawCalls {
    void (*queueOam25C84)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3); /* 0x08025C84 */
}; /* RomGbaMenuBlinkCursorDrawCalls */

struct RomGbaMenuBlinkCursorGateCalls {
    void (*drawBlinkCursor341A0)(void *ctx, u32 r4Off, u32 r5, u32 r6Idx, u32 r7Off); /* 0x080341A0 */
}; /* RomGbaMenuBlinkCursorGateCalls */

struct RomGbaTextWindowRefreshCalls {
    void (*refresh4E0B0)(void *ctx, u32 dst, u32 arg1); /* 0x0804E0B0 */
}; /* RomGbaTextWindowRefreshCalls */

struct RomGbaLinkStateResetCalls {
    void (*sub4823C)(void *ctx); /* 0x0804823C */
}; /* RomGbaLinkStateResetCalls */

struct RomGbaLinkSessionStartCalls {
    void (*sub482CC)(void *ctx);                                     /* 0x080482CC */
    void (*sub482E8)(void *ctx);                                     /* 0x080482E8 */
    void (*sub481A8)(void *ctx, u32 r0, u32 r1, u32 r2);             /* 0x080481A8 */
    void (*sub481B8)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3);     /* 0x080481B8 */
}; /* RomGbaLinkSessionStartCalls */

struct RomGbaLinkPollStatusCalls {
    u32  (*sub482F0)(void *ctx);         /* 0x080482F0 */
    u32  (*sub481F0)(void *ctx);         /* 0x080481F0 */
    void (*sub34DB0)(void *ctx, u32 r5); /* 0x08034DB0 */
}; /* RomGbaLinkPollStatusCalls */

void RomGbaPackListRedrawCb(u8 *ewram, u32 r5, u32 tabTilemapAddr, u32 highlightTilemapAddr,
                            const struct RomGbaPackListRedrawCalls *calls, void *ctx);
void RomGbaListClearColumnsCb(const u8 *ewram, u32 r5,
                              const struct RomGbaListClearColumnsCalls *calls, void *ctx);
void RomGbaMenuGreyTabsIfBusyCb(u8 *ewram,
                                const struct RomGbaMenuGreyTabsCalls *calls, void *ctx);
void RomGbaMenuHandleToggleKeyCb(u8 *ewram, u32 slAddr, u32 r5,
                                 const struct RomGbaMenuHandleToggleKeyCalls *calls, void *ctx);
void RomGbaMenuMarkCardShowCb(u8 *ewram, u32 val, u32 r5,
                              const struct RomGbaMenuMarkCardShowCalls *calls, void *ctx);
u32  RomGbaMenuListEntryReadCb(const u8 *ewram, u32 r0,
                               const struct RomGbaMenuListEntryReadCalls *calls, void *ctx,
                               u32 *outR7);
u32  RomGbaChipUsableCheckCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 chipId,
                             const struct RomGbaChipUsableCheckCalls *calls, void *ctx,
                             u32 *outR1);
void RomGbaMenuDrawTextFixedCb(u32 r1, const struct RomGbaMenuDrawTextFixedCalls *calls, void *ctx);
void RomGbaMenuSetWindowRegsCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr,
                               const struct RomGbaMenuSetWindowRegsCalls *calls, void *ctx);
void RomGbaMenuCollectSpecialChipsCb(u8 *ewram, u32 r5,
                                     const struct RomGbaMenuCollectSpecialChipsCalls *calls, void *ctx);
void RomGbaMenuLoadPanelGraphicsCb(u32 variant, u32 tilesAddr, u32 palBaseAddr,
                                   const struct RomGbaMenuLoadPanelGraphicsCalls *calls, void *ctx);
void RomGbaSpecialChipCursorRefreshCb(u8 *ewram, u32 r5, u32 archiveAddr, u32 fontAddr,
                                      const struct RomGbaSpecialChipCursorRefreshCalls *calls, void *ctx);
void RomGbaSpecialChipMarkDrawCb(const u8 *ewram, u32 r5, u32 tilemapAddr,
                                 const struct RomGbaSpecialChipMarkDrawCalls *calls, void *ctx);
void RomGbaMenuFlag800Set(u8 *ewram, u32 r5);
void RomGbaLibraryScreenFrameDrawCb(const u8 *ewram, u32 r5,
                                    const struct RomGbaLibraryFrameAddrs *addrs,
                                    const struct RomGbaLinkMiscBgCopyCalls *calls, void *ctx);
void RomGbaMenuBlinkCursorDrawCb(u8 *ewram, const u8 *rom, u32 romSize, u32 tableAddr,
                                 u32 r4Off, u32 r5, u32 r6Idx, u32 r7Off,
                                 const struct RomGbaMenuBlinkCursorDrawCalls *calls, void *ctx);
void RomGbaMenuBlinkCursorGateCb(const u8 *ewram, u32 r5,
                                 const struct RomGbaMenuBlinkCursorGateCalls *calls, void *ctx);
void RomGbaLibraryTabMarksDrawCb(const u8 *ewram, u32 r5,
                                 const struct RomGbaLinkMiscBgCopyCalls *calls, void *ctx);
void RomGbaTextWindowRefreshIfChangedCb(u8 *ewram, u32 r0, u32 r5,
                                        const struct RomGbaTextWindowRefreshCalls *calls, void *ctx);
void RomGbaLinkStateResetCb(u8 *ewram, const struct RomGbaLinkStateResetCalls *calls, void *ctx);
void RomGbaLinkSessionStartCb(u8 *ewram, u32 r5,
                              const struct RomGbaLinkSessionStartCalls *calls, void *ctx);
u32  RomGbaLinkPollStatusCb(u8 *ewram, u32 r5,
                            const struct RomGbaLinkPollStatusCalls *calls, void *ctx);
u32  RomGbaModCardSlotsAllEmpty(const u8 *ewram, u32 slAddr);
/* end cprep96 */

/* cprep97 */
struct RomGbaModCardScreenDrawFrameCalls {
    void (*bgCopyTilemap1)(void *ctx, u32 x, u32 y, u32 bg, u32 srcAddr, u32 w, u32 h); /* 0x08001DFC */
}; /* RomGbaModCardScreenDrawFrameCalls */

struct RomGbaModCardBuildPartListCalls {
    void (*byteFill)(void *ctx, u32 dstAddr, u32 size, u32 val);  /* 0x080009BC */
    u32  (*getItemCount)(void *ctx, u32 itemId);                  /* 0x0802D4A8 -> r0 */
    u32  (*getPlacedProgram)(void *ctx, u32 slot);                /* 0x08046DAC -> r7 */
    u32  (*getProgram)(void *ctx, u32 progId);                    /* 0x08046D9C -> r7 */
}; /* RomGbaModCardBuildPartListCalls */

struct RomGbaModCardScrollOnKeyCalls {
    u32  (*scrollList)(void *ctx, u32 keys, u32 pageSize, u32 flags); /* 0x08036370 -> r7 */
    void (*playSoundEffect)(void *ctx, u32 sfxId);                    /* 0x08000560 */
}; /* RomGbaModCardScrollOnKeyCalls */

struct RomGbaBattleHudGaugeSubtractCalls {
    void (*drawMark)(void *ctx, u32 col, u32 row, u32 blinkBit);  /* 0x08046E9C */
}; /* RomGbaBattleHudGaugeSubtractCalls */

struct RomGbaBattleHudBarDrawCalls {
    void (*bgCopyTilemap1)(void *ctx, u32 x, u32 y, u32 bg, u32 srcAddr, u32 w, u32 h); /* 0x08001DFC */
}; /* RomGbaBattleHudBarDrawCalls */

struct RomGbaChipDetailDrawCalls {
    void (*drawHeader)(void *ctx, u32 slotIdx, u32 scratchBuf);                                      /* 0x08037F5C */
    void (*copyHeader)(void *ctx, u32 col, u32 row, u32 scratchBuf, u32 count);                      /* 0x08037FC0 */
    u32  (*loadPaletteIdx)(void *ctx, u32 slotIdx, u32 listBuf, u32 scratchBuf, u32 count);          /* 0x08037BC4 -> r4 */
    void (*drawBody)(void *ctx, u32 slotIdx, u32 listBuf, u32 scratchBuf, u32 count, u32 pal, u32 mode); /* 0x08037FEC */
    void (*copyBody)(void *ctx, u32 col, u32 row, u32 scratchBuf, u32 count);                        /* 0x08038184 */
    void (*drawIcon)(void *ctx, u32 slotIdx, u32 listBuf, u32 scratchBuf, u32 romData, u32 vram);    /* 0x080381B4 */
    void (*copyIcon)(void *ctx, u32 col, u32 row, u32 scratchBuf);                                   /* 0x08038208 */
    void (*drawCode)(void *ctx, u32 slotIdx, u32 listBuf, u32 scratchBuf);                           /* 0x08038234 */
    void (*copyCode)(void *ctx, u32 col, u32 row, u32 scratchBuf);                                   /* 0x08038284 */
}; /* RomGbaChipDetailDrawCalls */

struct RomGbaOamBlinkListPushCalls {
    void (*oamPush)(void *ctx, u32 attr01, u32 attr2, u32 r2, u32 r3); /* 0x08025C84 */
}; /* RomGbaOamBlinkListPushCalls */

struct RomGbaScreenBeginFadeStateCalls {
    void (*playSoundEffect)(void *ctx, u32 sfxId);         /* 0x08000560 */
    void (*startFade)(void *ctx, u32 mode, u32 speed);     /* 0x08005AFC */
}; /* RomGbaScreenBeginFadeStateCalls */

void RomGbaModCardScreenDrawFrameCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                    u32 r5, u32 bgTilemapAddr, u32 panelTableAddr,
                                    const struct RomGbaModCardScreenDrawFrameCalls *calls,
                                    void *ctx);
void RomGbaModCardBuildPartListCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r5,
                                  const struct RomGbaModCardBuildPartListCalls *calls,
                                  void *ctx);
u32  RomGbaModCardListEntry(u32 index);
u32  RomGbaModCardScrollOnKeyCb(u8 *ewram, u32 keys, u32 keyMask, u32 scrollDir, u32 r5,
                                const struct RomGbaModCardScrollOnKeyCalls *calls, void *ctx);
void RomGbaModCardCursorSeed(u8 *ewram, const u8 *rom, u32 romSize, u32 r5, u32 tableAddr);
void RomGbaBattleHudGaugeSubtractCb(u8 *ewram, u32 slAddr, u32 delta, u32 r5,
                                    const struct RomGbaBattleHudGaugeSubtractCalls *calls,
                                    void *ctx);
void RomGbaBattleHudBarDrawCb(u8 *ewram, u32 slAddr, u32 delta, u32 r5, u32 barTilemapAddr,
                              const struct RomGbaBattleHudBarDrawCalls *calls, void *ctx);
void RomGbaChipDetailDrawSlotACb(const u8 *ewram, u32 r5, u32 romDataAddr,
                                 const struct RomGbaChipDetailDrawCalls *calls, void *ctx);
void RomGbaChipDetailDrawSlotBCb(const u8 *ewram, u32 r5, u32 romDataAddr,
                                 const struct RomGbaChipDetailDrawCalls *calls, void *ctx);
void RomGbaChipDetailDrawSlotCCb(const u8 *ewram, u32 r5, u32 romDataAddr,
                                 const struct RomGbaChipDetailDrawCalls *calls, void *ctx);
void RomGbaChipDetailDrawSlotDCb(const u8 *ewram, u32 r5,
                                 const struct RomGbaChipDetailDrawCalls *calls, void *ctx);
void RomGbaChipDetailDrawSlotECb(const u8 *ewram, u32 r5,
                                 const struct RomGbaChipDetailDrawCalls *calls, void *ctx);
void RomGbaOamBlinkListPushCb(const u8 *ewram, u32 slAddr, const u8 *rom, u32 romSize,
                              u32 r0, u32 r1, u32 r2, u32 tableAddr,
                              const struct RomGbaOamBlinkListPushCalls *calls, void *ctx);
void RomGbaScreenBeginFadeStateCb(u8 *ewram, u32 nextState, u32 r5,
                                  const struct RomGbaScreenBeginFadeStateCalls *calls, void *ctx);
/* end cprep97 */

/* cprep98 */
struct RomGbaMenuYesNoInputCalls {
    void (*playSoundEffect)(void *ctx, u32 sfxId);                                  /* 0x08000560 */
    void (*stepList)(void *ctx, u32 keys, u32 count, u32 mode, u32 r8Val);          /* 0x080389CC */
}; /* RomGbaMenuYesNoInputCalls */

struct RomGbaMenuDrawTextRectCalls {
    void (*drawTextRect)(void *ctx, u32 archive, u32 msgIdx, u32 ewBuf, u32 vramDst,
                         u32 width, u32 height, u32 fontAddr, u32 flags);           /* 0x0805397C */
}; /* RomGbaMenuDrawTextRectCalls */

struct RomGbaRewardPickRandomCalls {
    u32 (*getPositiveRng)(void *ctx);                                               /* 0x08001B16 */
    s32 (*biosDivRem)(void *ctx, s32 num, s32 den);                                 /* svc #6 -> r1 */
}; /* RomGbaRewardPickRandomCalls */

struct RomGbaLinkTradeStartSessionCalls {
    void (*linkReset)(void *ctx);                                                   /* 0x080482CC */
    void (*sioInit)(void *ctx, u32 arg0);                                           /* 0x08111818 */
    void (*linkConfigBuf)(void *ctx, u32 magic, u32 modeMask, u32 arg2);            /* 0x080481A8 */
    void (*linkStartMode)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3);               /* 0x080481B8 */
}; /* RomGbaLinkTradeStartSessionCalls */

struct RomGbaLinkTradeStartSessionNoBufCalls {
    void (*linkReset)(void *ctx);                                                   /* 0x080482CC */
    void (*sioInit)(void *ctx, u32 arg0);                                           /* 0x08111818 */
    void (*linkStartMode)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3);               /* 0x080481B8 */
}; /* RomGbaLinkTradeStartSessionNoBufCalls */

struct RomGbaLinkTradeAbortSessionCalls {
    void (*linkReset)(void *ctx);                                                   /* 0x080482CC */
    void (*sioInit)(void *ctx, u32 arg0);                                           /* 0x08111818 */
    void (*linkStartMode)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3);               /* 0x080481B8 */
    void (*sendLinkPacket)(void *ctx, u32 r0, u32 r1, u32 r2);                      /* 0x0803D4E4 */
    void (*setEventFlagPair)(void *ctx, u32 hi, u32 lo);                            /* 0x08025048 */
}; /* RomGbaLinkTradeAbortSessionCalls */

struct RomGbaLinkPlayerDataOffsetCalls {
    u32 (*isPlayerPresent)(void *ctx, u32 slot);                                    /* 0x08048728 */
    u32 (*getLocalPlayerId)(void *ctx);                                             /* 0x080481F0 */
}; /* RomGbaLinkPlayerDataOffsetCalls */

struct RomGbaLinkScreenDrawBgCalls {
    void (*bgCopyTilemap1)(void *ctx, u32 x, u32 y, u32 bg, u32 srcAddr, u32 w, u32 h); /* 0x08001DFC */
}; /* RomGbaLinkScreenDrawBgCalls */

struct RomGbaLinkScreenScrollArrowsCalls {
    u32 (*drawCursor)(void *ctx, u32 x, u32 y, u32 anim, u32 flags);                /* 0x080384E0 -> r2 */
    u32 (*drawDownArrow)(void *ctx, u32 x, u32 y, u32 anim, u32 flags);             /* 0x0803C504 -> r2 */
    u32 (*drawUpArrow)(void *ctx, u32 x, u32 y, u32 anim, u32 flags);               /* 0x0803C4FC -> r2 */
}; /* RomGbaLinkScreenScrollArrowsCalls */

struct RomGbaTradeListTickCalls {
    void (*tickHeader)(void *ctx);                                                  /* 0x0803D7D0 */
    void (*buildListTiles)(void *ctx);                                              /* 0x0803D01C */
    void (*copyListTiles)(void *ctx);                                               /* 0x0803D0A8 */
    void (*updatePreview)(void *ctx);                                               /* 0x0803D1BC */
    void (*runMenuSprites)(void *ctx);                                              /* 0x08053FA8 */
    void (*drawMenuSprites)(void *ctx);                                             /* 0x08053FE4 */
}; /* RomGbaTradeListTickCalls */

struct RomGbaTradeListCursorDrawCalls {
    u32  (*drawCursor)(void *ctx, u32 x, u32 y, u32 anim, u32 flags);               /* 0x080384E0 -> r2 */
    void (*drawScrollBar)(void *ctx, u32 x, u32 y, u32 count, u32 scroll,
                          u32 vis, u32 r6, u32 r7);                                 /* 0x080385FC */
}; /* RomGbaTradeListCursorDrawCalls */

struct RomGbaTradeSelectionMarksCalls {
    void (*bgCopyTilemap1)(void *ctx, u32 x, u32 y, u32 bg, u32 srcAddr, u32 w, u32 h); /* 0x08001DFC */
}; /* RomGbaTradeSelectionMarksCalls */

struct RomGbaTradeHighlightClearCalls {
    void (*bgFillRect)(void *ctx, u32 x, u32 y, u32 bg, u32 tile, u32 w, u32 h);    /* 0x08001E18 */
}; /* RomGbaTradeHighlightClearCalls */

struct RomGbaTradeCursorSpriteSetCalls {
    void (*clearChipPreview)(void *ctx, u32 slot);                                  /* 0x08109958 */
    void (*setChipPreview)(void *ctx, u32 chipId, u32 code, u32 slot);              /* 0x08109AB8 */
    u32  (*findMenuObj)(void *ctx, u32 objId);                                      /* 0x080540AA -> r1 */
}; /* RomGbaTradeCursorSpriteSetCalls */

struct RomGbaTradeBlinkMarkerCalls {
    void (*bgFillRect)(void *ctx, u32 x, u32 y, u32 bg, u32 tile, u32 w, u32 h);    /* 0x08001E18 */
    void (*bgCopyTilemap1)(void *ctx, u32 x, u32 y, u32 bg, u32 srcAddr, u32 w, u32 h); /* 0x08001DFC */
}; /* RomGbaTradeBlinkMarkerCalls */

struct RomGbaTradeEntryStateCalls {
    u32 (*getLinkSlotPtr)(void *ctx, u32 slot);                                     /* 0x0803D344 -> r0 */
}; /* RomGbaTradeEntryStateCalls */

struct RomGbaSaveSlotValidateCalls {
    u32  (*getLinkRole)(void *ctx);                                                 /* 0x08048208 -> r0 */
    void (*copyPrimary)(void *ctx, u32 bufAddr);                                    /* 0x080487F0 (r5) */
    void (*copySecondary)(void *ctx, u32 bufAddr);                                  /* 0x08048818 (r5) */
}; /* RomGbaSaveSlotValidateCalls */

u32  RomGbaMenuYesNoInputCb(const u8 *ewram, u32 slAddr, u32 r8Val, u32 r5,
                            const struct RomGbaMenuYesNoInputCalls *calls, void *ctx);
void RomGbaMenuDrawTextRectCb(u32 r0, u32 r1, u32 r2, u32 r3, u32 r4, u32 fontAddr,
                              const struct RomGbaMenuDrawTextRectCalls *calls, void *ctx);
u32  RomGbaRewardPickRandomCb(const u8 *rom, u32 romSize, u32 tableIdx,
                              u32 moduliTableAddr, u32 idTableAddr, u32 *outR1,
                              const struct RomGbaRewardPickRandomCalls *calls, void *ctx);
void RomGbaLinkTradeStartSessionCb(u8 *ewram, const u8 *rom, u32 romSize,
                                   u32 r5, u32 r7, u32 modeTableAddr,
                                   const struct RomGbaLinkTradeStartSessionCalls *calls,
                                   void *ctx);
void RomGbaLinkTradeStartSessionNoBufferCb(u8 *ewram, u32 r5,
                                           const struct RomGbaLinkTradeStartSessionNoBufCalls *calls,
                                           void *ctx);
void RomGbaLinkTradeAbortSessionCb(u8 *ewram, u32 slAddr,
                                   const struct RomGbaLinkTradeAbortSessionCalls *calls,
                                   void *ctx);
void RomGbaLinkPacketBuild(u8 *ewram, u32 payload, u32 outAddr);
u32  RomGbaLinkPlayerDataOffsetCb(u32 base,
                                  const struct RomGbaLinkPlayerDataOffsetCalls *calls, void *ctx);
void RomGbaLinkScreenDrawBgCb(u32 bgTilemapAddr,
                              const struct RomGbaLinkScreenDrawBgCalls *calls, void *ctx);
void RomGbaLinkScreenScrollArrowsCb(u8 *ewram, u32 r5,
                                    const struct RomGbaLinkScreenScrollArrowsCalls *calls,
                                    void *ctx);
void RomGbaTradeListTickCb(u8 *ewram, u32 r5,
                           const struct RomGbaTradeListTickCalls *calls, void *ctx);
void RomGbaTradeListCursorDrawCb(u8 *ewram, u32 r5,
                                 const struct RomGbaTradeListCursorDrawCalls *calls, void *ctx);
void RomGbaTradeSelectionMarksCb(const u8 *ewram, u32 r5, u32 mark1Addr, u32 mark2Addr,
                                 const struct RomGbaTradeSelectionMarksCalls *calls, void *ctx);
void RomGbaTradeHighlightClearCb(const struct RomGbaTradeHighlightClearCalls *calls, void *ctx);
void RomGbaTradeCursorSpriteSetCb(u8 *ewram, u32 r0, u32 r1, u32 r2, u32 r3,
                                  const struct RomGbaTradeCursorSpriteSetCalls *calls, void *ctx);
void RomGbaTradeBlinkMarkerCb(const u8 *ewram, u32 slAddr, u32 r5, u32 markerTilemapAddr,
                              const struct RomGbaTradeBlinkMarkerCalls *calls, void *ctx);
u32  RomGbaTradeEntryStateCb(const u8 *ewram, u32 slot,
                             const struct RomGbaTradeEntryStateCalls *calls, void *ctx);
u32  RomGbaSaveSlotValidateCb(u8 *ewram, const u8 *rom, u32 romSize, u32 slot, u32 r5,
                              u32 ptrTableAddr, u32 verTableAddr,
                              const struct RomGbaSaveSlotValidateCalls *calls, void *ctx);
/* end cprep98 */

/* cprep99 */
struct RomGbaLinkSendRequestCalls {
    u32 (*readTimerA)(void *ctx);                                                   /* 0x08111838 */
    u32 (*readTimerB)(void *ctx);                                                   /* 0x08111844 */
}; /* RomGbaLinkSendRequestCalls */

struct RomGbaTradeShowMessageCalls {
    void (*closeMenuObj)(void *ctx, u32 objId);                                     /* 0x0805407C */
    void (*showMessage)(void *ctx, u32 msgPtr);                                     /* 0x08053F8C */
    void (*clearHighlights)(void *ctx);                                             /* 0x0803D004 */
    void (*playNotice)(void *ctx);                                                  /* 0x08110C08 */
}; /* RomGbaTradeShowMessageCalls */

struct RomGbaChipFolderReturnAllCalls {
    void (*copyByEightWords)(void *ctx, u32 src, u32 dst, u32 size);                /* 0x080009A8 */
    u32  (*returnChip)(void *ctx, u32 chipId, u32 code, u32 *outR3);                /* 0x080192BC -> r0, r3 */
    void (*recordChipReturn)(void *ctx, u32 r0, u32 r1);                            /* 0x080431CC */
}; /* RomGbaChipFolderReturnAllCalls */

struct RomGbaListScrollOnKeyBCalls {
    u32 (*scrollList)(void *ctx, u32 keys, u32 pageSize, u32 flags);                /* 0x0803E1F4 -> r7 */
}; /* RomGbaListScrollOnKeyBCalls */

struct RomGbaShopScreenDrawFrameCalls {
    void (*bgCopyTilemap1)(void *ctx, u32 x, u32 y, u32 bg, u32 srcAddr, u32 w, u32 h); /* 0x08001DFC */
}; /* RomGbaShopScreenDrawFrameCalls */

struct RomGbaShopItemNameDrawCalls {
    void (*bgFillRect)(void *ctx, u32 x, u32 y, u32 bg, u32 tile, u32 w, u32 h);    /* 0x08001E18 */
    void (*drawTextRect)(void *ctx, u32 archive, u32 msgIdx, u32 ewBuf, u32 vramDst,
                         u32 width, u32 height, u32 fontAddr, u32 flags);           /* 0x0805397C */
}; /* RomGbaShopItemNameDrawCalls */

struct RomGbaShopScreenTickCalls {
    void (*runMenuSprites)(void *ctx);                                              /* 0x08053FA8 */
    void (*drawMenuSprites)(void *ctx);                                             /* 0x08053FE4 */
    void (*drawItemName)(void *ctx);                                                /* 0x0803E5F8 */
    void (*drawFrame)(void *ctx);                                                   /* 0x0803E4E4 */
    u32  (*findMenuObj)(void *ctx, u32 objId);                                      /* 0x080540AA */
    u32  (*drawScrollArrow)(void *ctx, u32 x, u32 y, u32 anim, u32 flags, u32 dir); /* 0x0803E790 -> r2 */
}; /* RomGbaShopScreenTickCalls */

struct RomGbaShopCursorDrawCalls {
    u32 (*findMenuObj)(void *ctx, u32 objId);                                       /* 0x080540AA */
    u32 (*checkTextFlag)(void *ctx, u32 mask);                                      /* 0x08053918 */
    u32 (*drawCursor)(void *ctx, u32 x, u32 y, u32 anim, u32 flags);                /* 0x080384E0 -> r2 */
}; /* RomGbaShopCursorDrawCalls */

struct RomGbaShopBlinkMarkerCalls {
    void (*bgFillRect)(void *ctx, u32 x, u32 y, u32 bg, u32 tile, u32 w, u32 h);    /* 0x08001E18 */
    void (*bgCopyTilemap1)(void *ctx, u32 x, u32 y, u32 bg, u32 srcAddr, u32 w, u32 h); /* 0x08001DFC */
}; /* RomGbaShopBlinkMarkerCalls */

struct RomGbaShopDrawHeaderTilesCalls {
    void (*bgCopyTilemap1)(void *ctx, u32 x, u32 y, u32 bg, u32 srcAddr, u32 w, u32 h); /* 0x08001DFC */
}; /* RomGbaShopDrawHeaderTilesCalls */

struct RomGbaLinkRequestMode2Calls {
    void (*sendLinkPacket)(void *ctx, u32 r0, u32 r1, u32 r2);                      /* 0x0803D4E4 */
}; /* RomGbaLinkRequestMode2Calls */

struct RomGbaShopShowMessageCalls {
    void (*closeMenuObj)(void *ctx, u32 objId);                                     /* 0x0805407C */
    void (*resetText)(void *ctx);                                                   /* 0x0804E558 */
    void (*showMessage)(void *ctx, u32 msgPtr);                                     /* 0x08053F8C */
}; /* RomGbaShopShowMessageCalls */

struct RomGbaShopShowMessageAndMarkCalls {
    void (*closeMenuObj)(void *ctx, u32 objId);                                     /* 0x0805407C */
    void (*resetText)(void *ctx);                                                   /* 0x0804E558 */
    void (*showMessage)(void *ctx, u32 msgPtr);                                     /* 0x08053F8C */
    void (*playNotice)(void *ctx);                                                  /* 0x08110C08 */
}; /* RomGbaShopShowMessageAndMarkCalls */

struct RomGbaShopCheckCanContinueCalls {
    void (*playNotice)(void *ctx);                                                  /* 0x08110C08 */
    void (*showShopMessage)(void *ctx, u32 msg);                                    /* 0x0803E920 */
    u32  (*getLinkSlotPtr)(void *ctx, u32 slot);                                    /* 0x0803D344 */
}; /* RomGbaShopCheckCanContinueCalls */

struct RomGbaTraderScreenDrawBgCalls {
    void (*bgCopyTilemap1)(void *ctx, u32 x, u32 y, u32 bg, u32 srcAddr, u32 w, u32 h); /* 0x08001DFC */
}; /* RomGbaTraderScreenDrawBgCalls */

struct RomGbaTraderCursorDrawCalls {
    s32 (*biosDiv)(void *ctx, s32 num, s32 den, s32 *outRem);                       /* svc #6 -> r0, r1 */
    u32 (*drawCursor)(void *ctx, u32 x, u32 y, u32 anim, u32 flags);                /* 0x0803F828 -> r2 */
}; /* RomGbaTraderCursorDrawCalls */

struct RomGbaTraderListCompactCalls {
    void (*halfwordFill)(void *ctx, u32 dst, u32 size, u32 val);                    /* 0x080009C4 */
}; /* RomGbaTraderListCompactCalls */

struct RomGbaTraderListDrawCalls {
    void (*zeroFillByHalfword)(void *ctx, u32 dst, u32 size);                       /* 0x08000918 */
    void (*buildTraderTiles)(void *ctx, u32 scroll, u32 listAddr, u32 dstBuf,
                             u32 stride, u32 count);                                /* 0x0803F604 */
    void (*copyTraderTiles)(void *ctx, u32 x, u32 y, u32 srcBuf);                   /* 0x0803F6F4 */
}; /* RomGbaTraderListDrawCalls */

struct RomGbaTraderStartSpinCalls {
    void (*startSpinSfx)(void *ctx, u32 sfxId);                                     /* 0x0803F904 */
}; /* RomGbaTraderStartSpinCalls */

void RomGbaLinkSendRequestCb(u8 *ewram, u32 r0, u32 r1, u32 r2,
                             const struct RomGbaLinkSendRequestCalls *calls, void *ctx);
void RomGbaLinkRefreshTimersCb(u8 *ewram,
                               const struct RomGbaLinkSendRequestCalls *calls, void *ctx);
void RomGbaLinkSetRequest4(u8 *ewram, u32 r0, u32 r1, u32 r2, u32 r3);
void RomGbaTradeShowMessageCb(u8 *ewram, const u8 *rom, u32 romSize,
                              u32 msg, u32 r5, u32 msgTableAddr,
                              const struct RomGbaTradeShowMessageCalls *calls, void *ctx);
void RomGbaChipFolderReturnAllCb(const u8 *ewram, u32 slAddr, u32 r5,
                                 const struct RomGbaChipFolderReturnAllCalls *calls, void *ctx);
u32  RomGbaListScrollOnKeyBCb(u8 *ewram, u32 keys, u32 keyMask, u32 scrollDir, u32 r5,
                              const struct RomGbaListScrollOnKeyBCalls *calls, void *ctx);
void RomGbaShopScreenDrawFrameCb(u32 bgAddr, u32 panel1Addr, u32 panel2Addr, u32 panel3Addr,
                                 const struct RomGbaShopScreenDrawFrameCalls *calls, void *ctx);
void RomGbaShopItemNameDrawCb(const u8 *ewram, u32 r5, u32 archiveAddr, u32 fontAddr,
                              const struct RomGbaShopItemNameDrawCalls *calls, void *ctx);
void RomGbaShopScreenTickCb(u8 *ewram, u32 r5,
                            const struct RomGbaShopScreenTickCalls *calls, void *ctx);
void RomGbaShopCursorDrawCb(u8 *ewram, u32 r5,
                            const struct RomGbaShopCursorDrawCalls *calls, void *ctx);
void RomGbaShopBlinkMarkerCb(const u8 *ewram, u32 slAddr, u32 r5, u32 markerTilemapAddr,
                             const struct RomGbaShopBlinkMarkerCalls *calls, void *ctx);
void RomGbaShopDrawHeaderTilesCb(u32 rightHeaderAddr, u32 leftHeaderAddr,
                                 const struct RomGbaShopDrawHeaderTilesCalls *calls, void *ctx);
void RomGbaLinkRequestMode2Cb(u32 r0,
                              const struct RomGbaLinkRequestMode2Calls *calls, void *ctx);
void RomGbaShopShowMessageCb(u8 *ewram, const u8 *rom, u32 romSize,
                             u32 msg, u32 r5, u32 msgTableAddr,
                             const struct RomGbaShopShowMessageCalls *calls, void *ctx);
void RomGbaShopShowMessageAndMarkCb(u8 *ewram, const u8 *rom, u32 romSize,
                                    u32 msg, u32 r5, u32 msgTableAddr,
                                    const struct RomGbaShopShowMessageAndMarkCalls *calls,
                                    void *ctx);
u32  RomGbaShopCheckCanContinueCb(u8 *ewram, u32 r5,
                                  const struct RomGbaShopCheckCanContinueCalls *calls, void *ctx);
void RomGbaTraderScreenDrawBgCb(u32 bgTilemapAddr,
                                const struct RomGbaTraderScreenDrawBgCalls *calls, void *ctx);
void RomGbaTraderCursorDrawCb(u8 *ewram, u32 r4, u32 r5,
                              const struct RomGbaTraderCursorDrawCalls *calls, void *ctx);
u32  RomGbaTraderListCompactCb(u8 *ewram,
                               const struct RomGbaTraderListCompactCalls *calls, void *ctx);
void RomGbaTraderListDrawCb(const u8 *ewram, u32 r5,
                            const struct RomGbaTraderListDrawCalls *calls, void *ctx);
void RomGbaTraderStartSpinCb(u8 *ewram, u32 r5,
                             const struct RomGbaTraderStartSpinCalls *calls, void *ctx);
void RomGbaLinkRequestMode2bCb(u32 r0,
                               const struct RomGbaLinkRequestMode2Calls *calls, void *ctx);
/* end cprep99 */

/* cprep100 */
struct RomGbaBoardScreenDrawBgCalls {
    void (*bgCopyTilemap1)(void *ctx, u32 x, u32 y, u32 bg, u32 srcAddr, u32 w, u32 h); /* 0x08001DFC */
}; /* RomGbaBoardScreenDrawBgCalls */

struct RomGbaNaviSelectRunKeepingFieldsCalls {
    void (*run080405C8)(void *ctx); /* 0x080405C8 */
}; /* RomGbaNaviSelectRunKeepingFieldsCalls */

struct RomGbaMenuBoardInputCalls {
    void (*playSoundEffect)(void *ctx, u32 sfxId); /* 0x08000560 */
}; /* RomGbaMenuBoardInputCalls */

struct RomGbaMenuDrawTextRectH2Calls {
    void (*drawTextRect)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3, u32 w, u32 h, u32 fontAddr, u32 r7); /* 0x0805397C */
}; /* RomGbaMenuDrawTextRectH2Calls */

struct RomGbaMenuTextRefreshIfRowChangedCalls {
    void (*refreshText)(void *ctx, u32 r0, u32 r5); /* 0x08041304 */
}; /* RomGbaMenuTextRefreshIfRowChangedCalls */

struct RomGbaMenuQuerySelectionCalls {
    void (*query08048764)(void *ctx, u32 arg0, u32 *outR0, u32 *outR1, u32 *outR2); /* 0x08048764 */
}; /* RomGbaMenuQuerySelectionCalls */

struct RomGbaLinkScanMagicCalls {
    void (*scan08034F74)(void *ctx); /* 0x08034F74 */
}; /* RomGbaLinkScanMagicCalls */

struct RomGbaHpClampToMaxCalls {
    u32 (*testEventFlagHL)(void *ctx, u32 hi, u32 lo); /* 0x0802509C */
}; /* RomGbaHpClampToMaxCalls */

struct RomGbaFolderCountClassCalls {
    u32 (*getChip)(void *ctx, u32 chipId); /* 0x080190D0 */
}; /* RomGbaFolderCountClassCalls */

struct RomGbaTextSystemResetCalls {
    void (*zeroFillByWord)(void *ctx, u32 dstAddr, u32 size); /* 0x08000938 */
    void (*sub0804E558)(void *ctx);                           /* 0x0804E558 */
    void (*sub08053908)(void *ctx, u32 arg0);                 /* 0x08053908 */
    void (*sub08025D88)(void *ctx);                           /* 0x08025D88 */
}; /* RomGbaTextSystemResetCalls */

struct RomGbaMenuDrawBannerCalls {
    void (*bgCopyTilemap1)(void *ctx, u32 x, u32 y, u32 bg, u32 srcAddr, u32 w, u32 h); /* 0x08001DFC */
}; /* RomGbaMenuDrawBannerCalls */

struct RomGbaHBlankWaveTableFillCalls {
    void (*indirectFn)(void *ctx, u32 target, u32 r5); /* indirect via RS 0x08043C64 / BM 0x08043C6C */
}; /* RomGbaHBlankWaveTableFillCalls */

void RomGbaBoardScreenDrawBgCb(u8 isBlueMoon,
                               const struct RomGbaBoardScreenDrawBgCalls *calls, void *ctx);
void RomGbaNaviSelectRunKeepingFieldsCb(u8 *ewram, u32 slAddr,
                                        const struct RomGbaNaviSelectRunKeepingFieldsCalls *calls, void *ctx);
void RomGbaMenuBoardInputCb(u8 *ewram, u32 slAddr, u32 r5,
                            const struct RomGbaMenuBoardInputCalls *calls, void *ctx);
void RomGbaMenuDrawTextRectH2Cb(u32 r0, u32 r1, u32 r2, u32 r3, u32 r4, u8 isBlueMoon,
                                const struct RomGbaMenuDrawTextRectH2Calls *calls, void *ctx);
void RomGbaMenuTextRefreshIfRowChangedCb(u8 *ewram, u32 r0, u32 r5,
                                         const struct RomGbaMenuTextRefreshIfRowChangedCalls *calls, void *ctx);
void RomGbaMenuQuerySelectionCb(u8 *ewram, u32 r5,
                                const struct RomGbaMenuQuerySelectionCalls *calls, void *ctx);
void RomGbaMenuChipSelectionApply(u8 *ewram, const u8 *rom, u32 romSize, u32 r5, u8 isBlueMoon);
void RomGbaMenuFlagNoSelection(u8 *ewram, u32 r5);
u32  RomGbaMenuHasSelection(const u8 *ewram, u32 r5);
void RomGbaLinkScanMagicCb(const struct RomGbaLinkScanMagicCalls *calls, void *ctx);
void RomGbaHpClampToMaxCb(u8 *ewram, u32 slAddr,
                          const struct RomGbaHpClampToMaxCalls *calls, void *ctx);
u32  RomGbaChipPackHistoryRead(const u8 *ewram, u32 r0, u32 r1);
u32  RomGbaFolderCountClassCb(const u8 *ewram, const u8 *rom, u32 romSize,
                              u32 slAddr, u32 folder, u8 targetClass,
                              const struct RomGbaFolderCountClassCalls *calls, void *ctx);
u32  RomGbaFolderCountClass1Cb(const u8 *ewram, const u8 *rom, u32 romSize,
                               u32 slAddr, u32 folder,
                               const struct RomGbaFolderCountClassCalls *calls, void *ctx);
u32  RomGbaFolderCountClass2Cb(const u8 *ewram, const u8 *rom, u32 romSize,
                               u32 slAddr, u32 folder,
                               const struct RomGbaFolderCountClassCalls *calls, void *ctx);
void RomGbaTextSystemResetCb(const struct RomGbaTextSystemResetCalls *calls, void *ctx);
void RomGbaMenuDrawBannerCb(u8 isBlueMoon,
                            const struct RomGbaMenuDrawBannerCalls *calls, void *ctx);
void RomGbaHBlankWaveTableFillCb(u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 r5, u8 isBlueMoon,
                                 const struct RomGbaHBlankWaveTableFillCalls *calls, void *ctx);
/* end cprep100 */

/* cprep101 */
struct RomGbaNaviCustMargins {
    u32 left;   /* r0 */
    u32 right;  /* r1 */
    u32 top;    /* r2 */
    u32 bottom; /* r3 */
}; /* RomGbaNaviCustMargins */

struct RomGbaNaviCustPieceMarginsCalls {
    u32 (*memMapByte)(void *ctx, u32 progId); /* 0x08047000 -> r7 */
}; /* RomGbaNaviCustPieceMarginsCalls */

struct RomGbaNaviCustCollisionTestCalls {
    u32 (*boundsTest)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3);                /* 0x080471C6 */
    u32 (*overlapTest)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3, u32 *outPart); /* 0x08047216 */
}; /* RomGbaNaviCustCollisionTestCalls */

struct RomGbaNaviCustOverlapTestCalls {
    u32 (*memMapByte)(void *ctx, u32 progId); /* 0x08047000 -> r7 */
}; /* RomGbaNaviCustOverlapTestCalls */

struct RomGbaNaviCustOnCommandLineCalls {
    u32 (*memMapByte)(void *ctx, u32 progId); /* 0x08047000 -> r7 */
}; /* RomGbaNaviCustOnCommandLineCalls */

struct RomGbaDotCursorDrawCalls {
    void (*queueOam)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3); /* 0x08025C84 */
}; /* RomGbaDotCursorDrawCalls */

struct RomGbaTextRevealStepCalls {
    void (*playSoundEffect)(void *ctx, u32 sfxId);                   /* 0x08000560 */
    u32  (*keyTest)(void *ctx, u32 byteOff, u32 fieldOff, u32 r5);   /* 0x08048130 */
    void (*setEventFlagPair)(void *ctx, u32 hi, u32 lo);             /* 0x08025048 */
}; /* RomGbaTextRevealStepCalls */

struct RomGbaTextRevealResetCalls {
    void (*clearEventFlagHL)(void *ctx, u32 hi, u32 lo); /* 0x08025064 */
}; /* RomGbaTextRevealResetCalls */

struct RomGbaLinkListTickCalls {
    void (*sub08053FA8)(void *ctx);                                                  /* 0x08053FA8 */
    void (*sub08053FE4)(void *ctx);                                                  /* 0x08053FE4 */
    void (*redrawList)(void *ctx, u32 scrollTop, u32 r5);                            /* 0x0804974C */
    u32  (*drawCursor)(void *ctx, u32 x, u32 y, u32 r2, u32 r3);                     /* 0x080384E0 */
    void (*sub0804978C)(void *ctx, u32 r5);                                          /* 0x0804978C */
    void (*sub08049914)(void *ctx);                                                  /* 0x08049914 */
    void (*drawScrollBar)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3, u32 r4, u32 r6, u32 r7); /* 0x080385FC */
}; /* RomGbaLinkListTickCalls */

struct RomGbaMenuTilesCopyStaticCalls {
    void (*dmaQueuePushMode2)(void *ctx, u32 src, u32 dst, u32 size); /* 0x0800087C */
}; /* RomGbaMenuTilesCopyStaticCalls */

struct RomGbaMenuPaletteCopyCalls {
    void (*copyWords)(void *ctx, u32 src, u32 dst, u32 size); /* 0x08000994 */
}; /* RomGbaMenuPaletteCopyCalls */

struct RomGbaScrambledValueStoreCalls {
    u32 (*getPositiveRng)(void *ctx); /* 0x08001B16 */
}; /* RomGbaScrambledValueStoreCalls */

struct RomGbaShopTryPurchaseCalls {
    u32  (*checkCost1)(void *ctx, u32 r0, u32 r1, u32 count, u32 recAddr); /* 0x0804A4F4 */
    u32  (*checkCost2)(void *ctx, u32 r0, u32 r1, u32 count, u32 recAddr); /* 0x0804A510 */
    void (*zeroFillByWord)(void *ctx, u32 dst, u32 size);                  /* 0x08000938 */
    u32  (*checkType2)(void *ctx, u32 r0, u32 r1);                         /* 0x08006462 */
}; /* RomGbaShopTryPurchaseCalls */

struct RomGbaShopEntryDrawCalls {
    void (*sub0804ACF4)(void *ctx, u32 r0, u32 r2, u32 r4, u32 r5, u32 *outR0, u32 *outR1, u32 *outR3); /* 0x0804ACF4 */
    u32  (*testEventFlag)(void *ctx, u32 flagId);                                                       /* 0x080250A0 */
    void (*drawTextRect)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3, u32 w, u32 h, u32 font, u32 r7);    /* 0x0805397C */
}; /* RomGbaShopEntryDrawCalls */

struct RomGbaPackViewTickCalls {
    void (*sub08053FA8)(void *ctx);          /* 0x08053FA8 */
    void (*sub08053FE4)(void *ctx);          /* 0x08053FE4 */
    void (*sub0804C4D0)(void *ctx, u32 r5);  /* 0x0804C4D0 */
    void (*sub0804C54C)(void *ctx, u32 r5);  /* 0x0804C54C */
    void (*sub0804C5FC)(void *ctx, u32 r5);  /* 0x0804C5FC */
    void (*sub0804C638)(void *ctx, u32 r5);  /* 0x0804C638 */
}; /* RomGbaPackViewTickCalls */

struct RomGbaPackViewCursorsCalls {
    u32  (*checkMenuObj)(void *ctx, u32 objId);                                               /* 0x080540AA */
    u32  (*drawCursor)(void *ctx, u32 x, u32 y, u32 r2, u32 r3);                              /* 0x080384E0 */
    void (*drawScrollBar)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3, u32 r4, u32 r6, u32 r7); /* 0x080385FC */
    void (*drawDownArrow)(void *ctx, u32 x, u32 y, u32 r2);                                   /* 0x0804A334 */
}; /* RomGbaPackViewCursorsCalls */

struct RomGbaScriptCommandPairCalls {
    void (*indirectFn)(void *ctx, u32 target, u32 r0, u32 origR0); /* indirect via RS 0x0804C738/0x0804C758 */
    void (*sub0804C6C0)(void *ctx, u32 r1);                        /* 0x0804C6C0 */
}; /* RomGbaScriptCommandPairCalls */

struct RomGbaWeightedPickCalls {
    u32 (*getRng)(void *ctx);                     /* 0x08001B00 */
    u32 (*swiDivMod)(void *ctx, u32 num, u32 den); /* svc #6 -> remainder (r1) */
}; /* RomGbaWeightedPickCalls */

struct RomGbaOamTextGridDrawCalls {
    void (*queueOam)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3); /* 0x08025C84 */
}; /* RomGbaOamTextGridDrawCalls */

u32  RomGbaNaviCustMemMapByte(u8 *ewram, const u8 *rom, u32 romSize, u32 progId, u8 isBlueMoon);
void RomGbaNaviCustMapSelect(u8 *ewram, u32 r0);
void RomGbaNaviCustPieceMarginsCb(const u8 *ewram, u32 progId, struct RomGbaNaviCustMargins *out,
                                  const struct RomGbaNaviCustPieceMarginsCalls *calls, void *ctx);
u32  RomGbaNaviCustCollisionTestCb(u32 r0, u32 r1, u32 r2, u32 r3, u32 *outPart,
                                   const struct RomGbaNaviCustCollisionTestCalls *calls, void *ctx);
u32  RomGbaNaviCustOverlapTestCb(const u8 *ewram, u32 slAddr, u32 r0, u32 r1, u32 r2, u32 r3,
                                 u32 *outOccupant, const struct RomGbaNaviCustOverlapTestCalls *calls, void *ctx);
u32  RomGbaNaviCustOnCommandLineCb(const u8 *ewram, u32 r0, u32 r1, u32 r2,
                                   const struct RomGbaNaviCustOnCommandLineCalls *calls, void *ctx);
void RomGbaDotCursorDrawCb(u8 *ewram, const u8 *rom, u32 romSize,
                           u32 r0, u32 r1, u32 r2, u32 r5, u8 isBlueMoon,
                           const struct RomGbaDotCursorDrawCalls *calls, void *ctx);
u32  RomGbaTextRevealStepCb(u8 *ewram, u32 r5, const struct RomGbaTextRevealStepCalls *calls, void *ctx);
void RomGbaTextRevealResetCb(u8 *ewram, u32 r5, const struct RomGbaTextRevealResetCalls *calls, void *ctx);
u32  RomGbaKeyTestByTable(const u8 *ewram, const u8 *rom, u32 romSize,
                          u32 byteOff, u32 fieldOff, u32 r5, u8 isBlueMoon);
void RomGbaLinkWorkStartWait(u8 *ewram);
void RomGbaSaveCopyCheckCountA(u8 *ewram, u32 r5);
void RomGbaSaveCopyCheckCountB(u8 *ewram, u32 r5);
void RomGbaLinkListTickCb(u8 *ewram, u32 slAddr, u32 r5,
                          const struct RomGbaLinkListTickCalls *calls, void *ctx);
void RomGbaMenuTilesCopyStaticCb(const u8 *ewram, u32 slAddr, u8 isBlueMoon,
                                 const struct RomGbaMenuTilesCopyStaticCalls *calls, void *ctx);
void RomGbaMenuPaletteCopyCb(u8 isBlueMoon, const struct RomGbaMenuPaletteCopyCalls *calls, void *ctx);
void RomGbaScrambledValueStoreCb(u8 *ewram, u32 r0, u32 r5,
                                 const struct RomGbaScrambledValueStoreCalls *calls, void *ctx);
u32  RomGbaScrambledValueCompare(const u8 *ewram, u32 r0, u32 r5);
u32  RomGbaShopTryPurchaseCb(u8 *ewram, const u8 *rom, u32 romSize,
                             u32 r0, u32 r1, u32 r5, u8 isBlueMoon,
                             const struct RomGbaShopTryPurchaseCalls *calls, void *ctx);
void RomGbaShopEntryDrawCb(u8 *ewram, const u8 *rom, u32 romSize,
                           u32 slAddr, u32 r0, u32 r2, u32 r4, u32 r5, u8 isBlueMoon,
                           const struct RomGbaShopEntryDrawCalls *calls, void *ctx);
void RomGbaPackViewTickCb(u8 *ewram, u32 r5, const struct RomGbaPackViewTickCalls *calls, void *ctx);
void RomGbaPackViewCursorsCb(u8 *ewram, u32 r5, const struct RomGbaPackViewCursorsCalls *calls, void *ctx);
void RomGbaScriptCommandPairCb(const u8 *rom, u32 romSize, u32 r0, u32 r1, u8 isBlueMoon,
                               const struct RomGbaScriptCommandPairCalls *calls, void *ctx);
u32  RomGbaWeightedPickCb(const u8 *rom, u32 romSize, u32 weightsAddr, u32 count,
                          const struct RomGbaWeightedPickCalls *calls, void *ctx);
void RomGbaOamTextGridDrawCb(const u8 *rom, u32 romSize,
                             u32 style, u32 cols, u32 rows, u32 x, u32 y, u8 isBlueMoon,
                             const struct RomGbaOamTextGridDrawCalls *calls, void *ctx);
void RomGbaTextDrawGlyphShifted(u8 *ewram, const u8 *rom, u32 romSize, u32 glyphId, u8 isBlueMoon);
/* end cprep101 */

/* cprep102 */
struct RomGbaHasKeyItem1CCalls {
    u32 (*checkKeyItem)(void *ctx, u32 itemId); /* 0x0802D4A8 */
}; /* RomGbaHasKeyItem1CCalls */

struct RomGbaShowDialogueCalls {
    void (*openCustomDialogue)(void *ctx, u32 scriptAddr, u32 msgIdx); /* 0x0804E3B4 */
}; /* RomGbaShowDialogueCalls */

struct RomGbaRandomInRangeCalls {
    u32 (*getPositiveRng)(void *ctx); /* 0x08001B16 */
}; /* RomGbaRandomInRangeCalls */

struct RomGbaLoadSpriteByTableA3D08Calls {
    void (*loadSprite)(void *ctx, u32 r0, u32 r1, u32 entryAddr, u32 r3); /* 0x08025A20 */
}; /* RomGbaLoadSpriteByTableA3D08Calls */

struct RomGbaRoamScriptRunCalls {
    u32 (*indirectFn)(void *ctx, u32 target, u32 *inOutR4, u32 r5); /* indirect via RS 0x080A402C / BM 0x080A4038 */
}; /* RomGbaRoamScriptRunCalls */

struct RomGbaNpcPickRandomTimerCalls {
    u32 (*getRng)(void *ctx); /* 0x08001B00 */
}; /* RomGbaNpcPickRandomTimerCalls */

struct RomGbaNpcStoreLookupCalls {
    u32 (*lookup080B1DC2)(void *ctx); /* 0x080B1DC2 */
}; /* RomGbaNpcStoreLookupCalls */

struct RomGbaSpawnEffectFromRecordCalls {
    u32 (*spawnObjectKind5)(void *ctx, u32 id, u32 x, u32 y, u32 z, u32 param); /* 0x08004460 -> r5 */
}; /* RomGbaSpawnEffectFromRecordCalls */

struct RomGbaNpcSetColourWordCalls {
    void (*setColourWord)(void *ctx, u32 word); /* 0x080A6F1A */
}; /* RomGbaNpcSetColourWordCalls */

struct RomGbaPlayerFieldInputCalls {
    u32 (*sub08005B7C)(void *ctx);                         /* 0x08005B7C */
    u32 (*testEventFlagHL)(void *ctx, u32 hi, u32 lo);     /* 0x0802509C */
    u32 (*sub0802BDA2)(void *ctx);                         /* 0x0802BDA2 */
    u32 (*probePanel)(void *ctx, u32 x, u32 y, u32 z);     /* 0x080276F2 */
}; /* RomGbaPlayerFieldInputCalls */

struct RomGbaPlayerJackInAllowedCalls {
    u32 (*sub0802DA1C)(void *ctx, u32 arg0); /* 0x0802DA1C */
    u32 (*sub08005B7C)(void *ctx);           /* 0x08005B7C */
    u32 (*sub0802BDA2)(void *ctx);           /* 0x0802BDA2 */
}; /* RomGbaPlayerJackInAllowedCalls */

struct RomGbaFieldMenuFlagsBlockedCalls {
    u32 (*testEventFlagHL)(void *ctx, u32 hi, u32 lo); /* 0x0802509C */
}; /* RomGbaFieldMenuFlagsBlockedCalls */

struct RomGbaFieldFlag1178Calls {
    u32 (*testEventFlagHL)(void *ctx, u32 hi, u32 lo); /* 0x0802509C */
}; /* RomGbaFieldFlag1178Calls */

struct RomGbaSpriteDrawAtOffsetCalls {
    void (*cylinderColPush)(void *ctx, u32 x, u32 y, u32 z, u32 w3, u32 w4, u32 w5, u32 outAddr); /* 0x0800366C */
}; /* RomGbaSpriteDrawAtOffsetCalls */

struct RomGbaFieldEventStateStepCalls {
    u32  (*sub0802DA1C)(void *ctx, u32 arg0);        /* 0x0802DA1C */
    u32  (*sub0802BDA2)(void *ctx);                  /* 0x0802BDA2 */
    void (*indirectFn)(void *ctx, u32 target, u32 r5); /* indirect via RS 0x080A6B60 / BM 0x080A6B6C */
}; /* RomGbaFieldEventStateStepCalls */

struct RomGbaFieldSetLockByteCalls {
    void (*setEventFlagPair)(void *ctx, u32 hi, u32 lo); /* 0x08025048 */
}; /* RomGbaFieldSetLockByteCalls */

struct RomGbaFieldResetUnlessFlag116ACalls {
    u32 (*testEventFlagHL)(void *ctx, u32 hi, u32 lo); /* 0x0802509C */
}; /* RomGbaFieldResetUnlessFlag116ACalls */

u32  RomGbaToolkitFieldTest4C(const u8 *ewram, u32 slAddr);
u32  RomGbaHasKeyItem1CCb(const struct RomGbaHasKeyItem1CCalls *calls, void *ctx);
void RomGbaShowDialogue7EDB3CCb(u32 r0, u8 isBlueMoon, const struct RomGbaShowDialogueCalls *calls, void *ctx);
void RomGbaShowDialogueBufferCb(u32 r0, const struct RomGbaShowDialogueCalls *calls, void *ctx);
u32  RomGbaRandomInRangeCb(u32 mask, u32 base, const struct RomGbaRandomInRangeCalls *calls, void *ctx);
void RomGbaLoadSpriteByTableA3D08Cb(const u8 *rom, u32 romSize, u32 r0, u32 r1, u32 r2, u8 isBlueMoon,
                                    const struct RomGbaLoadSpriteByTableA3D08Calls *calls, void *ctx);
u32  RomGbaRoamScriptSelect(u8 *ewram, u32 r0);
u32  RomGbaRoamScriptRunCb(u8 *ewram, const u8 *rom, u32 romSize, u8 isBlueMoon,
                           const struct RomGbaRoamScriptRunCalls *calls, void *ctx);
void RomGbaRoamScriptIds(const u8 *ewram, u32 *outR0, u32 *outR1);
void RomGbaNpcPickRandomTimerCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r5, u32 r7, u8 isBlueMoon,
                                const struct RomGbaNpcPickRandomTimerCalls *calls, void *ctx);
void RomGbaNpcStoreLookupCb(u8 *ewram, u32 r5, const struct RomGbaNpcStoreLookupCalls *calls, void *ctx);
void RomGbaSpawnEffectFromRecordCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r5, u32 r7,
                                   const struct RomGbaSpawnEffectFromRecordCalls *calls, void *ctx);
void RomGbaNpcSetColourWordCb(const u8 *ewram, u32 r5, const struct RomGbaNpcSetColourWordCalls *calls, void *ctx);
void RomGbaPlayerFieldInputCb(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr, u32 r5, u8 isBlueMoon,
                              const struct RomGbaPlayerFieldInputCalls *calls, void *ctx);
u32  RomGbaPlayerKeyBit10(const u8 *ewram, u32 r5);
u32  RomGbaPlayerKeyBit20(const u8 *ewram, u32 r5);
u32  RomGbaPlayerJackInAllowedCb(const u8 *ewram, u32 slAddr, u32 r5,
                                 const struct RomGbaPlayerJackInAllowedCalls *calls, void *ctx);
u32  RomGbaPlayerKeyBit200(const u8 *ewram, u32 r5);
u32  RomGbaFieldMenuFlagsBlockedCb(const struct RomGbaFieldMenuFlagsBlockedCalls *calls, void *ctx);
u32  RomGbaFieldFlag1178Cb(const struct RomGbaFieldFlag1178Calls *calls, void *ctx);
void RomGbaSpriteDrawAtOffsetCb(u8 *ewram, const u8 *rom, u32 romSize, u32 offsetsAddr, u32 outAddr, u32 r5,
                                const struct RomGbaSpriteDrawAtOffsetCalls *calls, void *ctx);
void RomGbaFieldEventStateStepCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r5, u8 isBlueMoon,
                                 const struct RomGbaFieldEventStateStepCalls *calls, void *ctx);
u32  RomGbaFieldStateIs14(const u8 *ewram, u32 r5);
void RomGbaFieldSetLockByteCb(u8 *ewram, u32 slAddr, u32 r0,
                              const struct RomGbaFieldSetLockByteCalls *calls, void *ctx);
void RomGbaFieldClearByte17(u8 *ewram, u32 slAddr);
void RomGbaFieldSetByte0C(u8 *ewram, u32 slAddr);
void RomGbaFieldSetBit1(u8 *ewram, u32 slAddr);
void RomGbaFieldResetUnlessFlag116ACb(u8 *ewram, const struct RomGbaFieldResetUnlessFlag116ACalls *calls, void *ctx);
u32  RomGbaFieldScriptPointer(const u8 *ewram);
/* end cprep102 */

/* cprep103 */
struct RomGbaBossShieldHitCalls {
    void (*playSfx)(void *ctx, u32 sfxId);                   /* 0x08000560 */
    void (*spawnSpark)(void *ctx, u32 actorAddr, u32 kind);  /* 0x080B2890 */
}; /* RomGbaBossShieldHitCalls */

struct RomGbaBossShieldSparkCalls {
    void (*spawnKind5)(void *ctx, u32 typeId, u32 x, u32 y, u32 z, u32 param4); /* 0x08004460 */
}; /* RomGbaBossShieldSparkCalls */

struct RomGbaBossShieldExpireCalls {
    void (*spawnMenuSprite)(void *ctx, u32 param); /* 0x080B2B16 */
}; /* RomGbaBossShieldExpireCalls */

struct RomGbaPanelBitsEmitCalls {
    void (*emitParticle)(void *ctx, u32 x, u32 y, u32 z, u32 kind); /* 0x080B2E0E */
}; /* RomGbaPanelBitsEmitCalls */

struct RomGbaParticleListRunCalls {
    void (*indirectHandler)(void *ctx, u32 target, u32 entryAddr); /* table 0x080B2E60 */
}; /* RomGbaParticleListRunCalls */

struct RomGbaObjShadowSpriteDrawCalls {
    void (*worldToScreenIso)(void *ctx, u32 posAddr, u32 *outX, u32 *outY, u32 *outVis); /* 0x080035E0 */
    void (*oamQueue)(void *ctx, u32 attr01, u32 attr2, u32 r2, u32 r3);                  /* 0x08025C84 */
}; /* RomGbaObjShadowSpriteDrawCalls */

struct RomGbaNaviActionBeginCalls {
    void (*actionFn)(void *ctx, u32 actorAddr, u32 aiAddr); /* 0x080B5794 / 0x080B6D46 / 0x080BDDC8 */
}; /* RomGbaNaviActionBeginCalls */

struct RomGbaPanelListQueryCalls {
    u32 (*listPanelsRow)(void *ctx, u32 row, u32 maskA, u32 maskB, u32 bufAddr); /* 0x0800A10E */
}; /* RomGbaPanelListQueryCalls */

struct RomGbaObjSlideStepCalls {
    void (*panelToPos)(void *ctx, u32 col, u32 row, u32 *outX, u32 *outY); /* 0x0800AB3E */
    u32  (*checkCross)(void *ctx, u32 newY, u32 oldY, u32 panelY);         /* 0x0800AE30 */
    void (*snapToPanel)(void *ctx, u32 actorAddr);                         /* 0x0800AB64 */
    void (*endSlide)(void *ctx, u32 actorAddr);                            /* 0x0800AB74 */
}; /* RomGbaObjSlideStepCalls */

struct RomGbaObjJumpLandSmashCalls {
    void (*spawnEffect)(void *ctx, u32 x, u32 y, u32 z, u32 kind); /* 0x080E18EE */
    void (*unreservePanel)(void *ctx, u32 col, u32 row);           /* 0x080143CA */
    void (*snapToPanel)(void *ctx, u32 actorAddr);                 /* 0x0800AB64 */
    void (*refreshCollision)(void *ctx, u32 actorAddr);            /* 0x08012D9A */
}; /* RomGbaObjJumpLandSmashCalls */

struct RomGbaPanelMatchOwnColumnCalls {
    u32 (*listPanelsCol)(void *ctx, u32 col, u32 maskA, u32 maskB, u32 bufAddr);  /* 0x0800A0D8 */
    u32 (*checkPanel)(void *ctx, u32 col, u32 row, u32 maskA, u32 maskB);         /* 0x08009EAC */
}; /* RomGbaPanelMatchOwnColumnCalls */

struct RomGbaObjSpawnImpactCalls {
    void (*spawnEffect)(void *ctx, u32 x, u32 y, u32 z, u32 kind); /* 0x080E18EE */
}; /* RomGbaObjSpawnImpactCalls */

struct RomGbaHeldChipUseSpawnCalls {
    void (*preUse)(void *ctx, u32 actorAddr);                              /* 0x080B54D0 */
    u32  (*spawnAttack)(void *ctx, u32 actorAddr);                         /* 0x080E514E / 0x080E49DC */
    void (*notifySide)(void *ctx, u32 side, u32 r1, u32 spawnRet);         /* 0x080090B8 */
}; /* RomGbaHeldChipUseSpawnCalls */

struct RomGbaObjClearHitListCalls {
    u32  (*collectList)(void *ctx, u32 actorAddr, u32 *outBuf, u32 cap); /* 0x080BD8EC */
    void (*clearEntry)(void *ctx, u32 entryAddr);                        /* 0x0800B026 */
}; /* RomGbaObjClearHitListCalls */

struct RomGbaObjSpawnRowWaveCalls {
    void (*spawnWave)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r4,
                      u32 actorAddr, u32 r6, u32 r7); /* 0x080CD7E2 */
}; /* RomGbaObjSpawnRowWaveCalls */

struct RomGbaObjStopMotionCalls {
    void (*snapToPanel)(void *ctx, u32 actorAddr); /* 0x0800AB64 */
}; /* RomGbaObjStopMotionCalls */

struct RomGbaNaviRestorePanelAndFlagsCalls {
    void (*unreservePanel)(void *ctx, u32 col, u32 row);        /* 0x080143CA */
    void (*clearStatusBits)(void *ctx, u32 actorAddr, u32 mask); /* 0x08012F8C */
    void (*setStatusBits)(void *ctx, u32 actorAddr, u32 mask);   /* 0x08012F82 */
    void (*finishRestore)(void *ctx, u32 actorAddr);             /* 0x080BF7E4 */
}; /* RomGbaNaviRestorePanelAndFlagsCalls */

struct RomGbaNaviListTargetsCalls {
    void (*pickTarget)(void *ctx, u32 actorAddr, u32 *outCol, u32 *outRow);              /* 0x080B56A4 */
    void (*listTargets)(void *ctx, u32 col, u32 row, u32 r2, u32 actorAddr, u32 bufAddr); /* 0x080BFF3E */
}; /* RomGbaNaviListTargetsCalls */

u32  RomGbaObjWaveCrossStep(u8 *ewram, u32 actorAddr);
void RomGbaObjPhaseStep(u8 *ewram, u32 actorAddr);
void RomGbaBossShieldHitCb(u8 *ewram, u32 partId, u32 actorAddr,
                           const struct RomGbaBossShieldHitCalls *calls, void *ctx);
void RomGbaBossShieldSparkCb(const u8 *ewram, const u8 *rom, u32 romSize,
                             u32 kind, u32 actorAddr, u32 tableAddr,
                             const struct RomGbaBossShieldSparkCalls *calls, void *ctx);
u32  RomGbaBossShieldExpireCb(u8 *ewram, u32 actorAddr,
                              const struct RomGbaBossShieldExpireCalls *calls, void *ctx);
void RomGbaPanelBitsEmitCb(u8 *ewram, u32 r0, u32 actorAddr, u32 stateAddr,
                           const struct RomGbaPanelBitsEmitCalls *calls, void *ctx);
u32  RomGbaParticleListRunCb(const u8 *ewram, const u8 *rom, u32 romSize,
                             u32 handlerTableAddr,
                             const struct RomGbaParticleListRunCalls *calls, void *ctx);
void RomGbaObjShadowSpriteDrawCb(const u8 *ewram, u32 actorAddr,
                                 const struct RomGbaObjShadowSpriteDrawCalls *calls, void *ctx);
void RomGbaNaviActionBeginCb(u8 *ewram, u32 r0, u32 r1, u32 actorAddr, u32 aiAddr,
                             const struct RomGbaNaviActionBeginCalls *calls, void *ctx);
u32  RomGbaPanelListQueryCb(u32 row, u32 bufAddr,
                            const struct RomGbaPanelListQueryCalls *calls, void *ctx);
void RomGbaObjSlideStepCb(u8 *ewram, u32 actorAddr,
                          const struct RomGbaObjSlideStepCalls *calls, void *ctx);
void RomGbaObjJumpLandSmashCb(u8 *ewram, u32 actorAddr,
                              const struct RomGbaObjJumpLandSmashCalls *calls, void *ctx);
u32  RomGbaPanelMatchOwnColumnCb(u8 *ewram, u32 col, u32 actorAddr, u32 bufAddr,
                                 const struct RomGbaPanelMatchOwnColumnCalls *calls, void *ctx);
void RomGbaObjSpawnImpactCb(const u8 *ewram, u32 dx, u32 dz, u32 actorAddr,
                            const struct RomGbaObjSpawnImpactCalls *calls, void *ctx);
void RomGbaHeldChipUseSpawnCb(u8 *ewram, u32 actorAddr,
                              const struct RomGbaHeldChipUseSpawnCalls *calls, void *ctx);
void RomGbaNaviPhaseBeginBA(u8 *ewram, u32 actorAddr, u32 aiAddr);
void RomGbaNaviPhaseBeginBC(u8 *ewram, u32 actorAddr);
void RomGbaObjClearHitListCb(u8 *ewram, u32 actorAddr,
                             const struct RomGbaObjClearHitListCalls *calls, void *ctx);
void RomGbaObjSpawnRowWaveCb(const u8 *ewram, u32 r0, u32 actorAddr,
                             const struct RomGbaObjSpawnRowWaveCalls *calls, void *ctx);
void RomGbaNaviActionBeginBDCb(u8 *ewram, u32 r0, u32 r1, u32 actorAddr, u32 aiAddr,
                               const struct RomGbaNaviActionBeginCalls *calls, void *ctx);
void RomGbaObjStopMotionCb(u8 *ewram, u32 actorAddr,
                           const struct RomGbaObjStopMotionCalls *calls, void *ctx);
void RomGbaNaviRestorePanelAndFlagsCb(const u8 *ewram, u32 actorAddr,
                                      const struct RomGbaNaviRestorePanelAndFlagsCalls *calls, void *ctx);
void RomGbaNaviListTargetsCb(const u8 *ewram, u32 actorAddr,
                             const struct RomGbaNaviListTargetsCalls *calls, void *ctx);
/* end cprep103 */

/* cprep104 */
struct RomGbaNaviSpawnGuardOnceCalls {
    void (*spawnGuard)(void *ctx, u32 packedId, u32 actorAddr, u32 outSlotAddr); /* 0x080CD6E0 */
}; /* RomGbaNaviSpawnGuardOnceCalls */

struct RomGbaObjSpawnShot31Calls {
    void (*spawnShot)(void *ctx, u32 r0, u32 r1, u32 r2, u32 zOff, u32 packed,
                      u32 actorAddr, u32 dmgWord, u32 r7); /* 0x080CD81E */
}; /* RomGbaObjSpawnShot31Calls */

struct RomGbaObjSpawnBurstAtSelfCalls {
    void (*jitterXYZ)(void *ctx, u32 mask, u32 *ioX, u32 *ioY, u32 *ioZ); /* 0x08014620 */
    void (*spawnEffect)(void *ctx, u32 x, u32 y, u32 z, u32 kind);        /* 0x080E18EE */
}; /* RomGbaObjSpawnBurstAtSelfCalls */

struct RomGbaObjPanelSearchCalls {
    u32 (*panelSearch)(void *ctx, u32 col, u32 row, u32 maskA, u32 maskB,
                       u32 offsetListAddr, u32 *outR1); /* 0x0800F83C */
}; /* RomGbaObjPanelSearchCalls */

struct RomGbaObjPanelTestAtPositionCalls {
    void (*posToPanel)(void *ctx, u32 x, u32 y, u32 z, u32 *outCol, u32 *outRow); /* 0x0800AB20 */
    u32  (*checkPanel)(void *ctx, u32 col, u32 row, u32 maskA, u32 maskB);        /* 0x08009EAC */
}; /* RomGbaObjPanelTestAtPositionCalls */

struct RomGbaObjPanelEffectBCCalls {
    void (*getEnemyPanel)(void *ctx, u32 actorAddr, u32 *outCol, u32 *outRow); /* 0x0800A192 */
    u32  (*panelSearch)(void *ctx, u32 col, u32 row, u32 maskA, u32 maskB,
                        u32 offsetListAddr, u32 *outR1);                       /* 0x0800F83C */
}; /* RomGbaObjPanelEffectBCCalls */

struct RomGbaObjHomeVelocitySetCalls {
    void (*patternPanel)(void *ctx, u32 idx, u32 targetObj, u32 *outCol, u32 *outRow); /* 0x080C3D38 */
    void (*panelToPos)(void *ctx, u32 col, u32 row, u32 *outX, u32 *outY);             /* 0x0800AB3E */
}; /* RomGbaObjHomeVelocitySetCalls */

struct RomGbaNaviActionBeginC4Calls {
    void (*actionFn)(void *ctx, u32 actorAddr, u32 aiAddr); /* 0x080C4210 */
}; /* RomGbaNaviActionBeginC4Calls */

struct RomGbaNaviDropEndStepCalls {
    void (*clearStatusBits)(void *ctx, u32 actorAddr, u32 mask);           /* 0x08012F8C */
    void (*setStatusBits)(void *ctx, u32 actorAddr, u32 mask);             /* 0x08012F82 */
    void (*clearShadow)(void *ctx, u32 shadowAddr);                        /* 0x080DBC96 */
    u32  (*checkPanel)(void *ctx, u32 col, u32 row, u32 maskA, u32 maskB); /* 0x08009EAC */
    void (*spawnEffect)(void *ctx, u32 x, u32 y, u32 z, u32 kind);         /* 0x080E18EE */
    void (*unreservePanel)(void *ctx, u32 col, u32 row);                   /* 0x080143CA */
    void (*snapToPanel)(void *ctx, u32 actorAddr);                         /* 0x0800AB64 */
    void (*refreshCollision)(void *ctx, u32 actorAddr);                    /* 0x08012D9A */
    void (*deleteGuard)(void *ctx, u32 guardAddr);                         /* 0x080CD708 */
    void (*setVisFlag)(void *ctx, u32 actorAddr, u32 flag);                /* 0x08012DC8 */
}; /* RomGbaNaviDropEndStepCalls */

struct RomGbaNaviTargetRearPanelCalls {
    u32 (*canMoveKin)(void *ctx, u32 actorAddr);                           /* 0x0800AD54 */
    u32 (*statusGetBits)(void *ctx, u32 actorAddr);                        /* 0x08012F96 */
    u32 (*enemyPlayerRow)(void *ctx, u32 actorAddr);                       /* 0x0800A17A */
    u32 (*checkPanel)(void *ctx, u32 col, u32 row, u32 maskA, u32 maskB);  /* 0x08009EAC */
    u32 (*reservePanel)(void *ctx, u32 col, u32 row);                      /* 0x080143A8 */
}; /* RomGbaNaviTargetRearPanelCalls */

struct RomGbaNaviPickRetreatPanelCalls {
    u32 (*canMove)(void *ctx, u32 actorAddr);                                            /* 0x0800AD2A */
    u32 (*checkPanel)(void *ctx, u32 col, u32 row, u32 maskA, u32 maskB);                /* 0x08009EAC */
    u32 (*listPanelsCol)(void *ctx, u32 col, u32 maskA, u32 maskB, u8 *outBuf, u32 cap); /* 0x0800A0D8 */
    s32 (*getPosRng)(void *ctx);                                                         /* 0x08001B16 */
    void (*reservePanel)(void *ctx, u32 col, u32 row);                                   /* 0x080143A8 */
}; /* RomGbaNaviPickRetreatPanelCalls */

struct RomGbaNaviActionBeginC9Calls {
    u32  (*statusGetBits)(void *ctx, u32 actorAddr);                       /* 0x08012F96 */
    void (*pickTarget)(void *ctx, u32 actorAddr, u32 *outCol, u32 *outRow); /* 0x080BB8A0 */
    void (*actionFn)(void *ctx, u32 actorAddr, u32 aiAddr);                /* 0x080C9F00 */
}; /* RomGbaNaviActionBeginC9Calls */

struct RomGbaPanelSparkIfMatchCalls {
    u32  (*getPanelFlags)(void *ctx, u32 col, u32 row);               /* 0x08009A86 */
    void (*spawnSpark)(void *ctx, u32 col, u32 row, u32 r2, u32 r3);  /* 0x080E0B18 */
}; /* RomGbaPanelSparkIfMatchCalls */

struct RomGbaSpawnBombPackedCalls {
    void (*spawnBomb)(void *ctx, u32 col, u32 row, u32 r2, u32 r3,
                      u32 packed, u32 actorAddr, u32 dmgWord); /* 0x080DBA4C */
}; /* RomGbaSpawnBombPackedCalls */

struct RomGbaLoopCall2x3Calls {
    void (*indirectFn)(void *ctx, u32 fnAddr, u32 a, u32 b);
}; /* RomGbaLoopCall2x3Calls */

struct RomGbaSpawnObj3Calls {
    u32 (*spawn3)(void *ctx, u32 typeId); /* 0x080032F0 */
}; /* RomGbaSpawnObj3Calls */

void RomGbaNaviSpawnGuardOnceCb(const u8 *ewram, u32 actorAddr,
                                const struct RomGbaNaviSpawnGuardOnceCalls *calls, void *ctx);
void RomGbaObjSpawnShot31Cb(const u8 *ewram, u32 r0, u32 r1, u32 actorAddr,
                            const struct RomGbaObjSpawnShot31Calls *calls, void *ctx);
void RomGbaObjSpawnBurstAtSelfCb(const u8 *ewram, u32 actorAddr,
                                 const struct RomGbaObjSpawnBurstAtSelfCalls *calls, void *ctx);
u32  RomGbaObjPanelEffectACb(const u8 *ewram, u32 offsetListAddr, u32 actorAddr,
                             const struct RomGbaObjPanelSearchCalls *calls, void *ctx, u32 *outR1);
u32  RomGbaObjPanelTestAtPositionCb(const u8 *ewram, u32 actorAddr,
                                    const struct RomGbaObjPanelTestAtPositionCalls *calls, void *ctx);
u32  RomGbaObjPanelEffectBCCb(u32 offsetListAddr, u32 actorAddr,
                              const struct RomGbaObjPanelEffectBCCalls *calls, void *ctx, u32 *outR1);
void RomGbaObjHomeVelocitySetCb(u8 *ewram, const u8 *rom, u32 romSize,
                                u32 r0, u32 actorAddr, u32 r7, u32 speedTableAddr,
                                const struct RomGbaObjHomeVelocitySetCalls *calls, void *ctx);
u32  RomGbaObjPatternPanel(const u8 *ewram, const u8 *rom, u32 romSize,
                           u32 idx, u32 actorAddr, u32 tableAddr, u32 *outRow);
void RomGbaNaviActionBeginC4Cb(u8 *ewram, u32 r0, u32 r1, u32 actorAddr, u32 aiAddr,
                               const struct RomGbaNaviActionBeginC4Calls *calls, void *ctx);
void RomGbaNaviDropEndStepCb(u8 *ewram, u32 actorAddr, u32 aiAddr,
                             const struct RomGbaNaviDropEndStepCalls *calls, void *ctx);
void RomGbaActorSetRecordByte1A_5B(u8 *ewram, u32 actorAddr);
void RomGbaActorSetRecordByte1A_07(u8 *ewram, u32 actorAddr);
u32  RomGbaNaviTargetRearPanelCb(u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 actorAddr, u32 sideTableAddr,
                                 const struct RomGbaNaviTargetRearPanelCalls *calls, void *ctx);
u32  RomGbaNaviPickRetreatPanelCb(u8 *ewram, const u8 *rom, u32 romSize,
                                  u32 actorAddr, u32 sideTableAddr,
                                  const struct RomGbaNaviPickRetreatPanelCalls *calls, void *ctx);
void RomGbaNaviActionBeginC9Cb(u8 *ewram, u32 actorAddr, u32 aiAddr,
                               const struct RomGbaNaviActionBeginC9Calls *calls, void *ctx);
void RomGbaPanelSparkIfMatchCb(u32 col, u32 row,
                               const struct RomGbaPanelSparkIfMatchCalls *calls, void *ctx);
void RomGbaSpawnBombPackedCb(const u8 *ewram, u32 r0, u32 actorAddr,
                             const struct RomGbaSpawnBombPackedCalls *calls, void *ctx);
void RomGbaLoopCall2x3Cb(u32 r0, u32 fnAddr,
                         const struct RomGbaLoopCall2x3Calls *calls, void *ctx);
void RomGbaObjSetState8(u8 *ewram, u32 objAddr);
u32  RomGbaSpawnObj00Cb(u8 *ewram, u32 col, u32 row, u32 timer, u32 actorAddr, u32 dmgWord,
                        const struct RomGbaSpawnObj3Calls *calls, void *ctx);
u32  RomGbaSpawnObj16Cb(u8 *ewram, u32 col, u32 row, u32 actorAddr, u32 dmgWord,
                        const struct RomGbaSpawnObj3Calls *calls, void *ctx);
/* end cprep104 */

/* cprep105 */
struct RomGbaSpawnObj31Calls {
    u32 (*spawnObj3)(void *ctx, u32 type, u32 r4); /* 0x080032F0 */
}; /* RomGbaSpawnObj31Calls */

struct RomGbaShockwaveSpawnAtCalls {
    u32  (*panelTest)(void *ctx, u32 col, u32 row, u32 r2, u32 r3); /* 0x08009EAC */
    void (*panelToWorld)(void *ctx, u32 col, u32 row, u32 *outX, u32 *outY); /* 0x0800AB3E */
    u32  (*spawnEffectClearBit4)(void *ctx, u32 wx, u32 wy, u32 wz, u32 fxId); /* 0x080D3EDC */
    u32  (*spawnShot)(void *ctx, u32 col, u32 row, u32 r2, u32 r3, u32 r4, u32 r6, u32 r7); /* 0x080CD7E2 */
}; /* RomGbaShockwaveSpawnAtCalls */

struct RomGbaShockwaveSpawnEffectCalls {
    void (*panelToWorld)(void *ctx, u32 col, u32 row, u32 *outX, u32 *outY); /* 0x0800AB3E */
    u32  (*spawnEffectClearBit4)(void *ctx, u32 wx, u32 wy, u32 wz, u32 fxId); /* 0x080D3EDC */
}; /* RomGbaShockwaveSpawnEffectCalls */

struct RomGbaPanelBreakWithDustCalls {
    void (*panelToWorld)(void *ctx, u32 col, u32 row, u32 *outX, u32 *outY); /* 0x0800AB3E */
    u32  (*spawnEffectClearBit4)(void *ctx, u32 wx, u32 wy, u32 wz, u32 fxId); /* 0x080D3EDC */
    void (*setPanelType)(void *ctx, u32 col, u32 row, u32 panelType); /* 0x08009DC4 */
}; /* RomGbaPanelBreakWithDustCalls */

struct RomGbaShockwavePanelsStepCalls {
    void (*panelBreakWithDust)(void *ctx, u32 col, u32 row, u32 r5); /* 0x080D3DB6 */
    u32  (*getFacingDir)(void *ctx, u32 r5); /* 0x0800AB88 */
}; /* RomGbaShockwavePanelsStepCalls */

struct RomGbaSpawnEffectClearBit4Calls {
    u32 (*spawnEffect)(void *ctx, u32 wx, u32 wy, u32 wz, u32 fxId); /* 0x080E18EE */
}; /* RomGbaSpawnEffectClearBit4Calls */

struct RomGbaShockShotSpawnCalls {
    u32 (*spawnShot)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3, u32 r4, u32 r6, u32 r7); /* 0x080DCD3A */
}; /* RomGbaShockShotSpawnCalls */

struct RomGbaSpawnOnEachListedPanelCalls {
    u32  (*listPanels)(void *ctx, u32 mode, u32 mask0, u32 mask1, u8 *outBuf); /* 0x0800A10E */
    void (*spawnOnPanel)(void *ctx, u32 col, u32 row, u32 r2, u32 r3, u32 r4, u32 r5, u32 r7); /* 0x080D4E9C */
}; /* RomGbaSpawnOnEachListedPanelCalls */

struct RomGbaGustSpawnCalls {
    u32 (*spawnObj3)(void *ctx, u32 type, u32 r4); /* 0x080032F0 */
}; /* RomGbaGustSpawnCalls */

struct RomGbaPanelAnyOfThreeTestsCalls {
    u32 (*panelTest)(void *ctx, u32 col, u32 row, u32 r2, u32 r3); /* 0x08009EAC */
}; /* RomGbaPanelAnyOfThreeTestsCalls */

struct RomGbaSpawnObj59Calls {
    u32  (*spawnObj3)(void *ctx, u32 type, u32 r4); /* 0x080032F0 */
    void (*obstacleAdd)(void *ctx, u32 obj, u32 side, u32 param); /* 0x0800B230 */
}; /* RomGbaSpawnObj59Calls */

struct RomGbaSpawnShotByByte6Calls {
    u32 (*spawnShot)(void *ctx, u32 col, u32 row, u32 r2, u32 r3, u32 r4, u32 r6, u32 r7); /* 0x080CD7E2 */
    u32 (*spawnShotFrozen)(void *ctx, u32 col, u32 row, u32 r2, u32 r3, u32 r4, u32 r6, u32 r7); /* 0x080CD81E */
}; /* RomGbaSpawnShotByByte6Calls */

struct RomGbaSpawnShot21Calls {
    u32 (*spawnShot)(void *ctx, u32 col, u32 row, u32 r2, u32 r3, u32 r4, u32 r6, u32 r7); /* 0x080CD7E2 */
}; /* RomGbaSpawnShot21Calls */

struct RomGbaPanelCheckHoleStateCalls {
    u32 (*getPanelFlags)(void *ctx, u32 col, u32 row); /* 0x08009A86 */
}; /* RomGbaPanelCheckHoleStateCalls */

struct RomGbaObjTrailEvery6Calls {
    void (*spawnTrail)(void *ctx, u32 x, u32 y, u32 z, u32 r4, u32 r6, u32 r7); /* 0x080E5020 */
}; /* RomGbaObjTrailEvery6Calls */

u32  RomGbaSpawnObj31Cb(u8 *ewram, u32 col, u32 row, u32 param17, u32 r4, u32 r5, u32 r6,
                        const struct RomGbaSpawnObj31Calls *calls, void *ctx);
u32  RomGbaShockwaveSpawnAtCb(u8 *ewram, const u8 *rom, u32 romSize,
                              u32 col, u32 row, u32 r5, u8 isBlueMoon,
                              const struct RomGbaShockwaveSpawnAtCalls *calls, void *ctx);
u32  RomGbaShockwaveSpawnEffect3BCb(u8 *ewram, u32 col, u32 row,
                                    const struct RomGbaShockwaveSpawnEffectCalls *calls, void *ctx);
u32  RomGbaShockwaveSpawnEffect3DCb(u32 col, u32 row,
                                    const struct RomGbaShockwaveSpawnEffectCalls *calls, void *ctx);
void RomGbaPanelBreakWithDustCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                u32 col, u32 row, u32 r5, u8 isBlueMoon,
                                const struct RomGbaPanelBreakWithDustCalls *calls, void *ctx);
void RomGbaShockwavePanelsStepCb(const u8 *ewram, u32 r5,
                                 const struct RomGbaShockwavePanelsStepCalls *calls, void *ctx);
u32  RomGbaSpawnEffectClearBit4Cb(u8 *ewram, u32 wx, u32 wy, u32 wz, u32 fxId,
                                  const struct RomGbaSpawnEffectClearBit4Calls *calls, void *ctx);
u32  RomGbaShockShotSpawnCb(u8 *ewram, u32 r0, u32 r1, u32 r2, u32 timer, u32 r5,
                            const struct RomGbaShockShotSpawnCalls *calls, void *ctx);
u32  RomGbaSetByte10ByPhase(u8 *ewram, u32 r0, u32 r5);
s32  RomGbaPanelRowSigned2Bit(const u8 *ewram, u32 r5);
void RomGbaSpawnOnEachListedPanelCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                    u32 r1, u32 r2, u32 r3, u32 r4, u32 r5, u8 isBlueMoon,
                                    const struct RomGbaSpawnOnEachListedPanelCalls *calls, void *ctx);
u32  RomGbaGustSpawnCb(u8 *ewram, u32 col, u32 row, u32 side, u32 r4, u32 r6, u32 r7,
                       const struct RomGbaGustSpawnCalls *calls, void *ctx);
u32  RomGbaSpawnObj4FCb(u8 *ewram, u32 col, u32 row, u32 param17, u32 r4, u32 r5, u32 r6,
                        const struct RomGbaSpawnObj31Calls *calls, void *ctx);
u32  RomGbaPanelAnyOfThreeTestsCb(u32 col, u32 r2, u32 r3,
                                  const struct RomGbaPanelAnyOfThreeTestsCalls *calls, void *ctx);
u32  RomGbaSpawnObj56Cb(u8 *ewram, u32 col, u32 row, u32 param17, u32 r4, u32 r5, u32 r6,
                        const struct RomGbaSpawnObj31Calls *calls, void *ctx);
u32  RomGbaSpawnObj58Cb(u8 *ewram, u32 col, u32 row, u32 param17, u32 r4, u32 r5, u32 r6,
                        const struct RomGbaSpawnObj31Calls *calls, void *ctx);
u32  RomGbaSpawnObj59Cb(u8 *ewram, u32 col, u32 row, u32 side, u32 r4, u32 r6,
                        const struct RomGbaSpawnObj59Calls *calls, void *ctx);
u32  RomGbaSpawnShotByByte6Cb(const u8 *ewram, u32 col, u32 row, u32 r5,
                              const struct RomGbaSpawnShotByByte6Calls *calls, void *ctx);
u32  RomGbaNudgeX(u8 *ewram, u32 delta, u32 r5);
u32  RomGbaSpawnShot21Cb(const u8 *ewram, u32 col, u32 row, u32 r5,
                         const struct RomGbaSpawnShot21Calls *calls, void *ctx);
void RomGbaPanelCheckHoleStateCb(u8 *ewram, u32 r5,
                                 const struct RomGbaPanelCheckHoleStateCalls *calls, void *ctx);
void RomGbaObjTrailEvery6Cb(u8 *ewram, u32 r5,
                            const struct RomGbaObjTrailEvery6Calls *calls, void *ctx);
u32  RomGbaBoltSpawnCb(u8 *ewram, u32 velX, u32 velY, u32 param17, u32 r4, u32 r5, u32 r6, u32 r7,
                       const struct RomGbaSpawnObj31Calls *calls, void *ctx);
u32  RomGbaSpawnObj76Cb(u8 *ewram, u32 col, u32 row, u32 param17, u32 side, u32 r4, u32 r6, u32 r7,
                        const struct RomGbaSpawnObj59Calls *calls, void *ctx);
u32  RomGbaPanelShotSpawnCb(u8 *ewram, u32 col, u32 row, u32 param17, u32 r4, u32 r5, u32 r6, u32 r7,
                            const struct RomGbaSpawnObj31Calls *calls, void *ctx);
/* end cprep105 */

/* cprep106 */
struct RomGbaSoundAndMoodOnHitCalls {
    void (*appearBitsSet)(void *ctx, u32 bits); /* 0x080019A8 */
    u32  (*isLinkBattle)(void *ctx); /* 0x080406A4 (non-zero when Z==0) */
    void (*setMoodFlag)(void *ctx, u32 flag); /* 0x08015B9E */
}; /* RomGbaSoundAndMoodOnHitCalls */

struct RomGbaSpawnObj4Calls {
    u32 (*spawnObj4)(void *ctx, u32 type, u32 r4); /* 0x08003344 */
}; /* RomGbaSpawnObj4Calls */

struct RomGbaAttackObjTeardownCalls {
    void (*clearByte0C)(void *ctx, u32 obj); /* 0x080E2650 */
    u32  (*checkSide7EFA)(void *ctx, u32 side); /* 0x08007EFA */
    void (*setMoodFlag)(void *ctx, u32 flag); /* 0x08015B9E */
    void (*cleanupE22AC)(void *ctx, u32 obj); /* 0x080E22AC */
    void (*cleanupCD29C)(void *ctx, u32 obj); /* 0x080CD29C */
}; /* RomGbaAttackObjTeardownCalls */

struct RomGbaBlastsSpawnCalls {
    u32 (*spawnObj4)(void *ctx, u32 type, u32 r4); /* 0x08003344 */
    u32 (*buildPanelList)(void *ctx, u32 obj, u32 mask0, u32 mask1, u32 outListAddr); /* 0x08009FC4 */
}; /* RomGbaBlastsSpawnCalls */

struct RomGbaWindSpawnCalls {
    void (*getWindSlot)(void *ctx, u32 side, u32 *outObj, u32 *outPrio); /* 0x080E69E8 */
    u32  (*spawnObj4)(void *ctx, u32 type, u32 r4); /* 0x08003344 */
    void (*setWindSlot)(void *ctx, u32 obj, u32 side, u32 prio); /* 0x080E69C6 */
}; /* RomGbaWindSpawnCalls */

struct RomGbaSpawnEffectWithOffsetCalls {
    u32 (*spawnEffect70D6)(void *ctx, u32 r0, u32 r5); /* 0x080E70D6 */
}; /* RomGbaSpawnEffectWithOffsetCalls */

struct RomGbaPanelTestBySideCalls {
    u32 (*panelTest)(void *ctx, u32 col, u32 row, u32 mask0, u32 mask1); /* 0x08009EAC */
}; /* RomGbaPanelTestBySideCalls */

struct RomGbaFindActorOnPanelRowCalls {
    u32 (*getPanelFlags)(void *ctx, u32 col, u32 row); /* 0x08009A86 */
}; /* RomGbaFindActorOnPanelRowCalls */

struct RomGbaSideRecordByte11Calls {
    u32 (*getSideRecord)(void *ctx, u32 side); /* 0x08022D8A */
}; /* RomGbaSideRecordByte11Calls */

struct RomGbaStepTowardColumnCalls {
    u32  (*canMove)(void *ctx, u32 r5); /* 0x0800AD2A */
    void (*getPanelMasks)(void *ctx, u32 col, u32 row, u32 *outM2, u32 *outM3); /* 0x0800C3FC */
    u32  (*panelTest)(void *ctx, u32 col, u32 row, u32 mask0, u32 mask1); /* 0x08009EAC */
}; /* RomGbaStepTowardColumnCalls */

struct RomGbaNaviScaledDamageACalls {
    u32 (*getNaviByte)(void *ctx, u32 r0, u32 statOff, u32 r5); /* 0x0800D7CA */
}; /* RomGbaNaviScaledDamageACalls */

void RomGbaSoundAndMoodOnHitCb(const u8 *ewram, u32 slAddr, u32 r5,
                               const struct RomGbaSoundAndMoodOnHitCalls *calls, void *ctx);
u32  RomGbaSideKeyMaskTest(const u8 *ewram, u32 r5);
u32  RomGbaSpawnEffect02Flag4Cb(u8 *ewram, u32 r4,
                                const struct RomGbaSpawnObj4Calls *calls, void *ctx);
u32  RomGbaSpawnEffect07LinkedCb(u8 *ewram, u32 r4, u32 r5, u32 r7,
                                 const struct RomGbaSpawnObj4Calls *calls, void *ctx);
void RomGbaObjSetState8C(u8 *ewram, u32 objAddr);
void RomGbaAttackObjTeardownCb(u8 *ewram, u32 objAddr, u32 skipMask,
                               const struct RomGbaAttackObjTeardownCalls *calls, void *ctx);
u32  RomGbaSpawnEffect1DCb(u8 *ewram, u32 col, u32 row, u32 param17, u32 r4,
                           u32 r5, u32 r6, u32 r7,
                           const struct RomGbaSpawnObj4Calls *calls, void *ctx);
u32  RomGbaBlastsSpawnCb(u8 *ewram, const u8 *rom, u32 romSize,
                         u32 r0, u32 r1, u32 r4,
                         const struct RomGbaBlastsSpawnCalls *calls, void *ctx);
u32  RomGbaSpawnEffect38Cb(u32 r4, const struct RomGbaSpawnObj4Calls *calls, void *ctx);
u32  RomGbaWindSpawnCb(u8 *ewram, u32 r4, u32 r5,
                       const struct RomGbaWindSpawnCalls *calls, void *ctx);
void RomGbaBattleSlotsRelease(u8 *ewram, u32 slAddr, u32 objAddr);
u32  RomGbaActorRecordMaskAll(const u8 *ewram, u32 mask, u32 r5);
u32  RomGbaSpawnEffectWithOffsetCb(u8 *ewram, u32 r0, u32 r5,
                                   const struct RomGbaSpawnEffectWithOffsetCalls *calls, void *ctx);
u32  RomGbaPanelTestBySideCb(const u8 *ewram, const u8 *rom, u32 romSize,
                             u32 col, u32 row, u32 r5, u8 isBlueMoon,
                             const struct RomGbaPanelTestBySideCalls *calls, void *ctx);
u32  RomGbaFindActorOnPanelRowCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 slAddr, u32 col, u32 row, u32 maskOff, u8 isBlueMoon,
                                 const struct RomGbaFindActorOnPanelRowCalls *calls, void *ctx);
u32  RomGbaFirstPassingColumnCb(const u8 *rom, u32 romSize,
                                u32 side, u32 row, u32 maskIdx, u8 isBlueMoon,
                                const struct RomGbaPanelTestBySideCalls *calls, void *ctx);
u32  RomGbaSpawnEffect74Cb(u8 *ewram, u32 col, u32 row, u32 param17, u32 r4,
                           u32 r5, u32 r6, u32 r7,
                           const struct RomGbaSpawnObj4Calls *calls, void *ctx);
u32  RomGbaSideRecordByte11Cb(const u8 *ewram, u32 r5,
                              const struct RomGbaSideRecordByte11Calls *calls, void *ctx);
u32  RomGbaStepTowardColumnCb(const u8 *ewram, u32 targetCol, u32 r5,
                              const struct RomGbaStepTowardColumnCalls *calls, void *ctx);
u32  RomGbaNaviIdMatchByte1C(const u8 *ewram, u32 r0, u32 r1, u32 r7);
u32  RomGbaNaviScaledDamageACb(u8 *ewram, const u8 *rom, u32 romSize,
                               u32 r0, u32 r5, u32 r7, u8 isBlueMoon,
                               const struct RomGbaNaviScaledDamageACalls *calls, void *ctx);
/* end cprep106 */

/* cprep107 */
struct RomGbaNaviWaitFlag40Calls {
    void (*setStatusBits)(void *ctx, u32 bits); /* 0x08012F82 */
}; /* RomGbaNaviWaitFlag40Calls */

struct RomGbaNaviScaledDamageRecordCalls {
    u32 (*getNaviByte)(void *ctx, u32 r0, u32 statOff, u32 r5); /* 0x0800D7CA */
}; /* RomGbaNaviScaledDamageRecordCalls */

struct RomGbaPickFromListFilteredCalls {
    u32 (*getPosRng)(void *ctx); /* 0x08001B16 */
    u32 (*biosDivRem)(void *ctx, u32 num, u32 den); /* svc #6 remainder */
    u32 (*filterCheck)(void *ctx, u32 item); /* 0x080F5924 */
}; /* RomGbaPickFromListFilteredCalls */

struct RomGbaRandomRewardNibbleCalls {
    u32 (*getRng)(void *ctx); /* 0x08001B00 */
}; /* RomGbaRandomRewardNibbleCalls */

struct RomGbaPlateSpriteSetupCalls {
    void (*menuSpriteSet)(void *ctx, u32 sprType, u32 r5, u32 r6, u32 r7); /* 0x08002908 */
    void (*setAnimIndex)(void *ctx, u32 animIdx, u32 r5, u32 r7); /* 0x08002E10 */
    void (*iwramSprite632C)(void *ctx, u32 r5, u32 r7); /* 0x0800283C */
    void (*setFlag3Bit2)(void *ctx, u32 r5, u32 r7); /* 0x08002FE2 */
    void (*allocAffine)(void *ctx, u32 r5, u32 r7); /* 0x08002D80 */
    void (*setPriority)(void *ctx, u32 prio, u32 r5, u32 r7); /* 0x08002E80 */
}; /* RomGbaPlateSpriteSetupCalls */

struct RomGbaPlateStateDispatchCalls {
    void (*indirectFn)(void *ctx, u32 target, u32 r5); /* indirect handler */
    void (*spriteUpdate)(void *ctx, u32 r5); /* 0x0800285C */
}; /* RomGbaPlateStateDispatchCalls */

struct RomGbaListArrowSpriteDrawCalls {
    u32  (*testEventFlag)(void *ctx, u32 flagId); /* 0x080250A0 */
    u32  (*getSubOamMask)(void *ctx, u32 r5, u32 r7); /* 0x08003004 */
    void (*setSubOamMask)(void *ctx, u32 mask, u32 r5, u32 r7); /* 0x08002FF8 */
}; /* RomGbaListArrowSpriteDrawCalls */

struct RomGbaPackIconSpriteSetupCalls {
    void (*menuSpriteSet)(void *ctx, u32 sprType, u32 dstAddr, u32 r5, u32 r7); /* 0x08002908 */
    void (*setAnimIndex)(void *ctx, u32 animIdx, u32 r5, u32 r7); /* 0x08002E10 */
    void (*iwramSprite632C)(void *ctx, u32 r5, u32 r7); /* 0x0800283C */
    void (*setFlag3Bit2)(void *ctx, u32 r5, u32 r7); /* 0x08002FE2 */
    void (*setPriority)(void *ctx, u32 prio, u32 r5, u32 r7); /* 0x08002E80 */
}; /* RomGbaPackIconSpriteSetupCalls */

struct RomGbaMenuPageFillCalls {
    u32  (*iwramRead8)(void *ctx, u32 iwramAddr); /* 0x03006584 + i */
    void (*indirectFn)(void *ctx, u32 target, u32 r0, u32 r1, u32 base, u32 r7);
}; /* RomGbaMenuPageFillCalls */

struct RomGbaFolderRowNameDrawCalls {
    void (*drawName)(void *ctx, u32 textArchive, u32 strIdx, u32 dstEw, u32 dstVram,
                     u32 r4, u32 r5, u32 fontAddr, u32 r7); /* 0x0805397C */
}; /* RomGbaFolderRowNameDrawCalls */

struct RomGbaFolderRowIconSetCalls {
    void (*setSubOamMask)(void *ctx, u32 mask, u32 r5, u32 r6); /* 0x08002FF8 */
}; /* RomGbaFolderRowIconSetCalls */

void RomGbaNaviStoreInWindow(u8 *ewram, u32 r0, u32 r1, u32 r5, u32 r7);
u32  RomGbaNaviWaitFlag40Cb(u8 *ewram, u32 r0, u32 r5, u32 r7,
                            const struct RomGbaNaviWaitFlag40Calls *calls, void *ctx);
u32  RomGbaNaviScaledDamageRecordCb(u8 *ewram, const u8 *rom, u32 romSize,
                                    u32 r0, u32 r5, u32 mulTabAddr, u32 hiTabAddr,
                                    const struct RomGbaNaviScaledDamageRecordCalls *calls, void *ctx);
u32  RomGbaThirdsIndex(s32 r0);
u32  RomGbaPickFromListFilteredCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                  u32 listAddr, u32 count, u32 filterMode,
                                  const struct RomGbaPickFromListFilteredCalls *calls, void *ctx);
u32  RomGbaRandomRewardNibbleCb(const u8 *rom, u32 romSize, u32 row,
                                const struct RomGbaRandomRewardNibbleCalls *calls, void *ctx);
void RomGbaPlateSpriteSetupCb(u8 *ewram, const u8 *rom, u32 romSize,
                              u32 r5, u32 r6, u32 r7, u8 isBlueMoon,
                              const struct RomGbaPlateSpriteSetupCalls *calls, void *ctx);
void RomGbaPlateStateDispatchCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                u32 r5, u8 isBlueMoon,
                                const struct RomGbaPlateStateDispatchCalls *calls, void *ctx);
void RomGbaPlateSetFrameByFlags(u8 *ewram, const u8 *rom, u32 romSize,
                                u32 slAddr, u32 r5, u32 r7, u8 isBlueMoon);
void RomGbaBracketPlateSlide(u8 *ewram, u32 r5, u32 r6, u32 r7);
void RomGbaListArrowSpriteDrawCb(const u8 *ewram, u32 slAddr, u32 r5, u32 r6, u32 r7,
                                 const struct RomGbaListArrowSpriteDrawCalls *calls, void *ctx);
void RomGbaPackIconSpriteSetupCb(u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 r5, u32 r7, u8 isBlueMoon,
                                 const struct RomGbaPackIconSpriteSetupCalls *calls, void *ctx);
void RomGbaMenuPageFillCb(u8 *ewram, const u8 *rom, u32 romSize,
                          u32 r0, u32 r1, u32 pageIdx, u32 r5, u32 r7, u8 isBlueMoon,
                          const struct RomGbaMenuPageFillCalls *calls, void *ctx);
void RomGbaRowStoreTypeByte(u8 *ewram, u32 r5, u32 r6, u32 r7);
void RomGbaRowVisibleMark(u8 *ewram, u32 r5, u32 r6);
void RomGbaFolderRowNameDrawCb(u8 *ewram, const u8 *rom, u32 romSize,
                               u32 slAddr, u32 r5, u32 r6,
                               u32 textArchiveAddr, u32 fontAddr, u8 isBlueMoon,
                               const struct RomGbaFolderRowNameDrawCalls *calls, void *ctx);
void RomGbaFolderRowIconSetCb(const u8 *ewram, const u8 *rom, u32 romSize,
                              u32 r5, u32 r6, u8 isBlueMoon,
                              const struct RomGbaFolderRowIconSetCalls *calls, void *ctx);
/* end cprep107 */

/* cprep108 */
struct RomGbaCursorEaseCalls {
    u32 (*easeToward)(void *ctx, u32 target, u32 cur);                /* 0x08107F98 */
}; /* RomGbaCursorEaseCalls */

struct RomGbaPartColourByteCalls {
    u32 (*getProgram)(void *ctx, u32 partId);                         /* 0x08046D9C -> r7 */
}; /* RomGbaPartColourByteCalls */

struct RomGbaPartShapeMaskDrawCalls {
    u32  (*getPartShapeMap)(void *ctx, u32 partId, u32 rot);          /* 0x08047006 -> r7 */
    void (*setSubOamMask)(void *ctx, u32 mask);                       /* 0x08002FF8 */
}; /* RomGbaPartShapeMaskDrawCalls */

struct RomGbaChipCodePreviewBuildCalls {
    u32  (*resolveChipId)(void *ctx, u32 chipId);                     /* 0x08109A18 */
    u32  (*getChipRecord)(void *ctx, u32 chipId);                     /* 0x080190D0 */
    void (*loadChipArt)(void *ctx, u32 recAddr, u32 artPtr, u32 palPtr, u32 r8Slot);  /* 0x08109804 */
    void (*loadChipPal)(void *ctx, u32 recAddr, u32 artPtr, u32 palPtr, u32 r8Slot);  /* 0x08109860 */
    void (*loadChipCodeGfx)(void *ctx, u32 code, u32 r8Slot);         /* 0x08109848 */
    void (*loadChipFrameGfx)(void *ctx, u32 r8Slot);                  /* 0x081098B8 */
    u32  (*loadChipElemGfx)(void *ctx, u32 chipId, u32 r8Slot);       /* 0x08109874 -> r5 */
    void (*loadChipOverlayGfx)(void *ctx, u32 r8Slot);                /* 0x081098A4 */
    void (*loadChipAtkDigits)(void *ctx, u32 chipId, u32 r5Flags, u32 r8Slot);        /* 0x081098CC */
}; /* RomGbaChipCodePreviewBuildCalls */

struct RomGbaListEntryLookupKind3Calls {
    u32 (*lookupKind3)(void *ctx, u32 partId, u32 colourWord);        /* 0x0802D6E8 */
}; /* RomGbaListEntryLookupKind3Calls */

struct RomGbaListRowNameDrawCalls {
    void (*drawName)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3,
                     u32 r4, u32 r5, u32 r6, u32 r7);                 /* 0x0805397C */
}; /* RomGbaListRowNameDrawCalls */

struct RomGbaListRowIconSetCalls {
    void (*setSubOamMask)(void *ctx, u32 mask);                       /* 0x08002FF8 */
}; /* RomGbaListRowIconSetCalls */

struct RomGbaBgLoadMapCalls {
    void (*loadBgMap)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3);     /* 0x08002684 */
}; /* RomGbaBgLoadMapCalls */

struct RomGbaBgSetupCCalls {
    void (*loadBgRect)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3, u32 r4, u32 r5);    /* 0x08001DFC */
}; /* RomGbaBgSetupCCalls */

struct RomGbaTextBoxStepDrawCalls {
    void (*drawChar)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r3,
                     u32 r4, u32 r5, u32 r6, u32 r7);                 /* 0x080539A0 */
    void (*filterAndDma)(void *ctx, u32 r3, u32 r5);                  /* 0x081103BC */
    void (*writeTilemap)(void *ctx, u32 r3, u32 r5);                  /* 0x08110510 */
}; /* RomGbaTextBoxStepDrawCalls */

void RomGbaCursorEaseToCellACb(u8 *ewram, const u8 *rom, u32 romSize,
                               u32 tableAddr, u8 isBlueMoon,
                               u32 r5, u32 r6, u32 r7,
                               const struct RomGbaCursorEaseCalls *calls, void *ctx);
u32  RomGbaPartColourByteCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r6, u32 r7,
                            const struct RomGbaPartColourByteCalls *calls, void *ctx);
u32  RomGbaPartShapeMaskDrawCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r6,
                               const struct RomGbaPartShapeMaskDrawCalls *calls, void *ctx);
void RomGbaCursorEaseToCellBCb(u8 *ewram, const u8 *rom, u32 romSize,
                               u32 tableAddr, u8 isBlueMoon,
                               u32 r5, u32 r6, u32 r7,
                               const struct RomGbaCursorEaseCalls *calls, void *ctx);
u32  RomGbaScreenStateIs38(const u8 *ewram, u32 r6, u32 *outR0);
u32  RomGbaScreenStateIs1E(const u8 *ewram, u32 r6, u32 *outR0);
void RomGbaChipCodePreviewBuildCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                  u32 r0, u32 r1, u32 r2,
                                  const struct RomGbaChipCodePreviewBuildCalls *calls, void *ctx);
u32  RomGbaListEntryField2(const u8 *ewram, u32 r6, u32 *outR1, u32 *outZ);
u32  RomGbaListEntryLookupKind3Cb(const u8 *ewram, u32 r6,
                                  const struct RomGbaListEntryLookupKind3Calls *calls, void *ctx);
u32  RomGbaScreenField6(const u8 *ewram, u32 r6, u32 *outR1, u32 *outZ);
u32  RomGbaListCurrentIdOrZero(const u8 *ewram, u32 r5, u32 r6);
void RomGbaListRowVisibleMark(u8 *ewram, u32 r5, u32 r6);
void RomGbaListRowNameDrawCb(const u8 *ewram, const u8 *rom, u32 romSize,
                             u32 ewBufTableAddr, u32 vramBufTableAddr, u8 isBlueMoon,
                             u32 r5, u32 r6,
                             const struct RomGbaListRowNameDrawCalls *calls, void *ctx);
void RomGbaListRowIconSetCb(const u8 *ewram, const u8 *rom, u32 romSize,
                            u32 maskTableAddr, u8 isBlueMoon,
                            u32 r5, u32 r6,
                            const struct RomGbaListRowIconSetCalls *calls, void *ctx);
u32  RomGbaScreenField56(const u8 *ewram, u32 r6, u32 *outR1, u32 *outZ);
void RomGbaBgEnableAndLoadMapCb(u8 *ewram, const u8 *rom, u32 romSize,
                                u32 slAddr, u32 r7,
                                const struct RomGbaBgLoadMapCalls *calls, void *ctx);
void RomGbaBgSetupACb(u8 *ewram, u32 slAddr, u8 isBlueMoon,
                      const struct RomGbaBgLoadMapCalls *calls, void *ctx);
void RomGbaBgSetupBCb(u8 *ewram, u32 slAddr, u8 isBlueMoon,
                      const struct RomGbaBgLoadMapCalls *calls, void *ctx);
void RomGbaBgSetupCCb(u8 *ewram, u32 slAddr, u8 isBlueMoon,
                      const struct RomGbaBgSetupCCalls *calls, void *ctx);
u32  RomGbaTextBoxStepDrawCb(u8 *ewram, const u8 *rom, u32 romSize,
                             u32 r3, u32 r5, u8 isBlueMoon,
                             const struct RomGbaTextBoxStepDrawCalls *calls, void *ctx);
/* end cprep108 */

/* cprep109 */
struct RomGbaTextCmdEndCalls {
    void (*setFlag)(void *ctx, u32 mask);                             /* 0x0804E660 */
    u32  (*testFlag)(void *ctx, u32 mask);                            /* 0x0804E678 */
    u32  (*msgClose)(void *ctx, u32 r4, u32 r5, u32 *ioR4);           /* 0x0804EB3C */
    void (*clearWindowFlag)(void *ctx, u32 mask);                     /* 0x08053908 */
}; /* RomGbaTextCmdEndCalls */

struct RomGbaTextCmdKeyWaitCalls {
    void (*setFlag)(void *ctx, u32 mask);                             /* 0x0804E660 */
    void (*clearFlag)(void *ctx, u32 mask);                           /* 0x0804E66C */
}; /* RomGbaTextCmdKeyWaitCalls */

struct RomGbaTextGroupDispatchCalls {
    u32 (*indirectFn)(void *ctx, u32 target, u32 r4, u32 r5, u32 *ioR4);
}; /* RomGbaTextGroupDispatchCalls */

struct RomGbaTextCmdE8Calls {
    void (*setFlag)(void *ctx, u32 mask);                             /* 0x0804E660 */
}; /* RomGbaTextCmdE8Calls */

struct RomGbaTextCmdFlagOpCalls {
    void (*indirectFn)(void *ctx, u32 target, u32 flagId, u32 r4, u32 r5, u32 *ioR4);
}; /* RomGbaTextCmdFlagOpCalls */

struct RomGbaTextCmdOptionCalls {
    void (*setFlag)(void *ctx, u32 mask);                             /* 0x0804E660 */
}; /* RomGbaTextCmdOptionCalls */

struct RomGbaTextSkipOptionCalls {
    u32  (*testFlag)(void *ctx, u32 mask);                            /* 0x0804E678 */
    void (*playSfx)(void *ctx, u32 sfxId);                            /* 0x08000560 */
    u32  (*testWindowFlag)(void *ctx, u32 mask);                      /* 0x08053918 */
    void (*indirectFn)(void *ctx, u32 target, u32 r3, u32 r4, u32 r5);
}; /* RomGbaTextSkipOptionCalls */

struct RomGbaTextCmdSelectCalls {
    void (*setFlag)(void *ctx, u32 mask);                             /* 0x0804E660 */
    u32  (*testFlag)(void *ctx, u32 mask);                            /* 0x0804E678 */
    void (*playSfx)(void *ctx, u32 sfxId);                            /* 0x08000560 */
    void (*clearFlag)(void *ctx, u32 mask);                           /* 0x0804E66C */
    void (*clearWindowFlag)(void *ctx, u32 mask);                     /* 0x08053908 */
    void (*setWindowFlag)(void *ctx, u32 mask);                       /* 0x080538F8 */
    void (*clearTextTiles)(void *ctx);                                /* 0x0805393C */
    u32  (*jumpToLabel)(void *ctx, u32 label, u32 r4, u32 r5);        /* 0x0804E610 -> r4 */
}; /* RomGbaTextCmdSelectCalls */

struct RomGbaTextCmdWaitCalls {
    void (*setFlag)(void *ctx, u32 mask);                             /* 0x0804E660 */
    void (*clearFlag)(void *ctx, u32 mask);                           /* 0x0804E66C */
    void (*setWindowFlag)(void *ctx, u32 mask);                       /* 0x080538F8 */
    u32  (*testEventFlag)(void *ctx, u32 flagId);                     /* 0x080250A0 */
}; /* RomGbaTextCmdWaitCalls */

struct RomGbaTextCmdJumpRandomCalls {
    u32 (*jumpToLabel)(void *ctx, u32 label, u32 r4, u32 r5);         /* 0x0804E610 -> r4 */
    u32 (*getRng)(void *ctx);                                         /* 0x08001B00 */
    u32 (*testEventFlagHL)(void *ctx, u32 hi, u32 lo);                /* 0x0802509C */
    u32 (*divRem)(void *ctx, u32 num, u32 den);                       /* svc #6 remainder */
}; /* RomGbaTextCmdJumpRandomCalls */

struct RomGbaTextCmdTextSpeedCalls {
    void (*setFlag)(void *ctx, u32 mask);                             /* 0x0804E660 */
}; /* RomGbaTextCmdTextSpeedCalls */

struct RomGbaTextCmdClearMsgCalls {
    void (*setFlag)(void *ctx, u32 mask);                             /* 0x0804E660 */
    void (*clearFlag)(void *ctx, u32 mask);                           /* 0x0804E66C */
    void (*clearTextTiles)(void *ctx);                                /* 0x0805393C */
}; /* RomGbaTextCmdClearMsgCalls */

struct RomGbaTextCmdControlLockCalls {
    void (*setWindowFlag)(void *ctx, u32 mask);                       /* 0x080538F8 */
    void (*clearWindowFlag)(void *ctx, u32 mask);                     /* 0x08053908 */
}; /* RomGbaTextCmdControlLockCalls */

struct RomGbaTextCmdItemGiveCalls {
    u32  (*itemGiveChipExt)(void *ctx, u32 sub, u32 r4, u32 r5, u32 *ioR4); /* 0x0804F88C */
    void (*playSfx)(void *ctx, u32 sfxId);                            /* 0x08000560 */
    void (*inventoryAddItem)(void *ctx, u32 itemId, u32 qty);         /* 0x0802D42C */
    void (*inventoryTakeItem)(void *ctx, u32 itemId, u32 qty);        /* 0x0802D488 */
    void (*inventorySetItem)(void *ctx, u32 itemId, u32 qty);         /* 0x0802D478 */
}; /* RomGbaTextCmdItemGiveCalls */

struct RomGbaTextSkipItemGiveCalls {
    u32 (*skipHi10)(void *ctx, u32 sub, u32 r4, u32 r5);              /* 0x0804F91C */
    u32 (*skipHi20)(void *ctx, u32 sub, u32 r4, u32 r5);              /* 0x08050808 */
    u32 (*skipHi30)(void *ctx, u32 sub, u32 r4, u32 r5);              /* 0x080508FC */
    u32 (*skipHi40)(void *ctx, u32 sub, u32 r4, u32 r5);              /* 0x080509B4 */
    u32 (*skipHi50)(void *ctx, u32 sub, u32 r4, u32 r5);              /* 0x08050AA8 */
}; /* RomGbaTextSkipItemGiveCalls */

struct RomGbaTextCmdMugshotAnimCalls {
    u32  (*testFlag)(void *ctx, u32 mask);                            /* 0x0804E678 */
    void (*setFlag)(void *ctx, u32 mask);                             /* 0x0804E660 */
    u32  (*check2DA1C)(void *ctx, u32 arg);                           /* 0x0802DA1C */
    void (*mugshotSetup)(void *ctx, u32 r4, u32 r5);                  /* 0x0804E7D0 */
    void (*clearFlag)(void *ctx, u32 mask);                           /* 0x0804E66C */
}; /* RomGbaTextCmdMugshotAnimCalls */

struct RomGbaTextCmdColorCalls {
    void (*copyByEightWords)(void *ctx, u32 src, u32 dst, u32 size);  /* 0x080009A8 */
}; /* RomGbaTextCmdColorCalls */

u32 RomGbaTextCmdEndCb(u8 *ewram, u32 r4, u32 r5,
                       const struct RomGbaTextCmdEndCalls *calls, void *ctx, u32 *outR4);
u32 RomGbaTextSkipEnd(u8 *ewram, u32 r4, u32 r5);
u32 RomGbaTextCmdKeyWaitCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                           const struct RomGbaTextCmdKeyWaitCalls *calls, void *ctx, u32 *outR4);
u32 RomGbaTextSkip1(u32 r4);
u32 RomGbaTextSkip2(u32 r4);
u32 RomGbaTextSkip3(u32 r4);
u32 RomGbaTextSkip4(u32 r4);
u32 RomGbaTextGroupDispatchCb(const u8 *ewram, const u8 *rom, u32 romSize,
                              u32 tableAddr, u32 r4, u32 r5,
                              const struct RomGbaTextGroupDispatchCalls *calls, void *ctx,
                              u32 *outR4);
u32 RomGbaTextCmdE8Cb(u8 *ewram, const u8 *rom, u32 romSize,
                      u32 tableAddr, u8 isBlueMoon, u32 r4, u32 r5,
                      const struct RomGbaTextCmdE8Calls *calls, void *ctx, u32 *outR4);
u32 RomGbaTextSkipNewline(u8 *ewram, u32 r4, u32 r5);
u32 RomGbaTextCmdFlagOpCb(const u8 *ewram, const u8 *rom, u32 romSize,
                          u32 tableAddr, u8 isBlueMoon, u32 r4, u32 r5,
                          const struct RomGbaTextCmdFlagOpCalls *calls, void *ctx, u32 *outR4);
u32 RomGbaTextSkipByLengthTableA(const u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 tableAddr, u8 isBlueMoon, u32 r4);
u32 RomGbaTextSkipByLengthTableB(const u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 tableAddr, u8 isBlueMoon, u32 r4);
u32 RomGbaTextSkipByLengthTableC(const u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 tableAddr, u8 isBlueMoon, u32 r4);
u32 RomGbaTextSkipByLengthTableD(const u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 tableAddr, u8 isBlueMoon, u32 r4);
u32 RomGbaTextSkipByWordTable(const u8 *ewram, const u8 *rom, u32 romSize,
                              u32 tableAddr, u8 isBlueMoon, u32 r4);
u32 RomGbaTextCmdOptionCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                          const struct RomGbaTextCmdOptionCalls *calls, void *ctx, u32 *outR4);
u32 RomGbaTextSkipOptionCb(u8 *ewram, const u8 *rom, u32 romSize,
                           u32 keyTableAddr, u32 fnTableAddr, u8 isBlueMoon,
                           u32 r3, u32 r4, u32 r5,
                           const struct RomGbaTextSkipOptionCalls *calls, void *ctx);
u32 RomGbaTextCmdSpace(u8 *ewram, const u8 *rom, u32 romSize,
                       u32 lenTableAddr, u8 isBlueMoon, u32 r4, u32 r5, u32 *outR4);
u32 RomGbaTextSkipSpace(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5);
u32 RomGbaTextCmdSelectCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                          const struct RomGbaTextCmdSelectCalls *calls, void *ctx, u32 *outR4);
u32 RomGbaTextSkipByByte1(const u8 *ewram, const u8 *rom, u32 romSize, u32 r4);
u32 RomGbaTextCmdWaitCb(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr, u32 r4, u32 r5,
                        const struct RomGbaTextCmdWaitCalls *calls, void *ctx, u32 *outR4);
u32 RomGbaTextCmdJumpRandomCb(const u8 *ewram, const u8 *rom, u32 romSize,
                              u32 slAddr, u32 r4, u32 r5,
                              const struct RomGbaTextCmdJumpRandomCalls *calls, void *ctx,
                              u32 *outR4);
u32 RomGbaTextCmdTextSpeedCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                             const struct RomGbaTextCmdTextSpeedCalls *calls, void *ctx, u32 *outR4);
u32 RomGbaTextCmdClearMsgCb(u8 *ewram, u32 r4, u32 r5,
                            const struct RomGbaTextCmdClearMsgCalls *calls, void *ctx, u32 *outR4);
u32 RomGbaTextCmdControlLockCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r4,
                               const struct RomGbaTextCmdControlLockCalls *calls, void *ctx,
                               u32 *outR4);
u32 RomGbaTextCmdItemGiveCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                            const struct RomGbaTextCmdItemGiveCalls *calls, void *ctx, u32 *outR4);
u32 RomGbaTextSkipItemGiveCb(const u8 *ewram, const u8 *rom, u32 romSize,
                             u32 tableAddr, u8 isBlueMoon, u32 r4, u32 r5,
                             const struct RomGbaTextSkipItemGiveCalls *calls, void *ctx);
u32 RomGbaTextCmdMugshotAnimCb(u8 *ewram, const u8 *rom, u32 romSize,
                               u32 table1Addr, u32 table2Addr, u8 isBlueMoon,
                               u32 r4, u32 r5,
                               const struct RomGbaTextCmdMugshotAnimCalls *calls, void *ctx,
                               u32 *outR4);
u32 RomGbaTextCmdColorCb(const u8 *ewram, const u8 *rom, u32 romSize,
                         u8 isBlueMoon, u32 r4, u32 r5,
                         const struct RomGbaTextCmdColorCalls *calls, void *ctx, u32 *outR4);
/* end cprep109 */

/* cprep110 */
struct RomGbaTextCmdCopyBytesCalls {
    void (*copyBytes)(void *ctx, u32 src, u32 dst, u32 size);         /* 0x08000978 */
}; /* RomGbaTextCmdCopyBytesCalls */

struct RomGbaTextCmdPrintZennyCalls {
    u32  (*getZenny)(void *ctx);                                      /* 0x0802D610 */
    void (*formatZenny)(void *ctx, u32 val, u32 fmt, u32 dstSlot);    /* 0x080506EC */
}; /* RomGbaTextCmdPrintZennyCalls */

struct RomGbaTextCmdPrintStoryOptionCalls {
    void (*getStoryInfo)(void *ctx, u32 *outR1, u32 *outR4, u32 *outR7); /* 0x0809F244 */
    u32  (*testEventFlag)(void *ctx, u32 flagId);                     /* 0x080250A0 */
    void (*copyBytes)(void *ctx, u32 src, u32 dst, u32 size);         /* 0x08000978 */
}; /* RomGbaTextCmdPrintStoryOptionCalls */

struct RomGbaTextCmdPrintStoryChosenCalls {
    void (*getStoryInfo)(void *ctx, u32 *outR1, u32 *outR4, u32 *outR7); /* 0x0809F244 */
    void (*copyBytes)(void *ctx, u32 src, u32 dst, u32 size);         /* 0x08000978 */
}; /* RomGbaTextCmdPrintStoryChosenCalls */

struct RomGbaTextCmdSoundAreaBgmCalls {
    void (*step1)(void *ctx);                                         /* 0x0802BCCC */
    void (*step2)(void *ctx);                                         /* 0x0802BD00 */
}; /* RomGbaTextCmdSoundAreaBgmCalls */

struct RomGbaTextCmdCallSaveCalls {
    u32  (*saveGame)(void *ctx);                                      /* 0x08048858 */
    void (*playSfx)(void *ctx, u32 sfxId);                            /* 0x08000560 */
    u32  (*jumpToLabel)(void *ctx, u32 label, u32 r4, u32 r5);        /* 0x0804E610 -> r4 */
}; /* RomGbaTextCmdCallSaveCalls */

struct RomGbaTextCmdCallTournamentCalls {
    void (*fade)(void *ctx, u32 a, u32 b);                            /* 0x08005AFC */
    void (*openBracket)(void *ctx, u32 a, u32 b, u32 c);              /* 0x08005792 */
}; /* RomGbaTextCmdCallTournamentCalls */

struct RomGbaTextCmdCallWorldMapCalls {
    void (*fade)(void *ctx, u32 a, u32 b);                            /* 0x08005AFC */
    void (*openWorldMap)(void *ctx);                                  /* 0x08005774 */
}; /* RomGbaTextCmdCallWorldMapCalls */

struct RomGbaTextCmdCallFreeTournamentCalls {
    u32  (*openFreeBracket)(void *ctx);                               /* 0x080057C8 */
    void (*fade)(void *ctx, u32 a, u32 b);                            /* 0x08005AFC */
    u32  (*jumpToLabel)(void *ctx, u32 label, u32 r4, u32 r5);        /* 0x0804E610 -> r4 */
}; /* RomGbaTextCmdCallFreeTournamentCalls */

struct RomGbaTextCmdCheckOutsideJackInCalls {
    u32 (*getVar8)(void *ctx, u32 off);                               /* 0x0800D792 */
    u32 (*jumpToLabel)(void *ctx, u32 label, u32 r4, u32 r5);         /* 0x0804E610 -> r4 */
}; /* RomGbaTextCmdCheckOutsideJackInCalls */

struct RomGbaTextCmdNumberTraderSelectCalls {
    void (*setFlag)(void *ctx, u32 mask);                             /* 0x0804E660 */
    void (*playSfx)(void *ctx, u32 sfxId);                            /* 0x08000560 */
    void (*clearFlag)(void *ctx, u32 mask);                           /* 0x0804E66C */
    void (*clearWindowFlag)(void *ctx, u32 mask);                     /* 0x08053908 */
    void (*setWindowFlag)(void *ctx, u32 mask);                       /* 0x080538F8 */
}; /* RomGbaTextCmdNumberTraderSelectCalls */

struct RomGbaTextCmdSelectPasswordCalls {
    void (*setFlag)(void *ctx, u32 mask);                             /* 0x0804E660 */
    void (*playSfx)(void *ctx, u32 sfxId);                            /* 0x08000560 */
    void (*clearFlag)(void *ctx, u32 mask);                           /* 0x0804E66C */
    void (*setWindowFlag)(void *ctx, u32 mask);                       /* 0x080538F8 */
    u32  (*validateNumber)(void *ctx, u32 r5);                        /* 0x08050D48 */
    u32  (*validateWord)(void *ctx, u32 r5);                          /* 0x08050D70 */
    u32  (*jumpToLabel)(void *ctx, u32 label, u32 r4, u32 r5);        /* 0x0804E610 -> r4 */
}; /* RomGbaTextCmdSelectPasswordCalls */

struct RomGbaTextCmdSelectStoryDataCalls {
    void (*setFlag)(void *ctx, u32 mask);                             /* 0x0804E660 */
    void (*playSfx)(void *ctx, u32 sfxId);                            /* 0x08000560 */
    void (*clearFlag)(void *ctx, u32 mask);                           /* 0x0804E66C */
    void (*setWindowFlag)(void *ctx, u32 mask);                       /* 0x080538F8 */
    u32  (*jumpToLabel)(void *ctx, u32 label, u32 r4, u32 r5);        /* 0x0804E610 -> r4 */
}; /* RomGbaTextCmdSelectStoryDataCalls */

struct RomGbaTextCmdCheckStoryInputCalls {
    void (*setFlag)(void *ctx, u32 mask);                             /* 0x0804E660 */
    u32  (*checkInput)(void *ctx, u32 r5);                            /* 0x08050E94 */
    u32  (*jumpToLabel)(void *ctx, u32 label, u32 r4, u32 r5);        /* 0x0804E610 -> r4 */
}; /* RomGbaTextCmdCheckStoryInputCalls */

struct RomGbaTextCmdFinishStoryCalls {
    void (*getStoryInfo)(void *ctx, u32 *outR1, u32 *outR4, u32 *outR7); /* 0x0809F244 */
    void (*setEventFlag)(void *ctx, u32 flagId);                      /* 0x0802504C */
    void (*getStoryRank)(void *ctx, u32 *outR1, u32 *outR4, u32 *outR7); /* 0x0809F278 */
    void (*clearEventFlagHL)(void *ctx, u32 hi, u32 lo);              /* 0x08025064 */
    void (*setEventFlagPair)(void *ctx, u32 hi, u32 lo);              /* 0x08025048 */
}; /* RomGbaTextCmdFinishStoryCalls */

struct RomGbaTextCmdDeleteStoryDataCalls {
    void (*getStoryInfo)(void *ctx, u32 *outR1, u32 *outR4, u32 *outR7); /* 0x0809F244 */
    void (*inventoryTakeItem)(void *ctx, u32 itemId, u32 qty);        /* 0x0802D488 */
    void (*clearEventFlagRange)(void *ctx, u32 baseFlag, u32 count);  /* 0x080250E4 */
}; /* RomGbaTextCmdDeleteStoryDataCalls */

struct RomGbaTextCmdCancelStoryCalls {
    void (*getStoryInfo)(void *ctx, u32 *outR1, u32 *outR4, u32 *outR7); /* 0x0809F244 */
    void (*clearEventFlag)(void *ctx, u32 flagId);                    /* 0x08025068 */
}; /* RomGbaTextCmdCancelStoryCalls */

struct RomGbaTextCmdNextStoryCalls {
    void (*getStoryRank)(void *ctx, u32 *outR1, u32 *outR3, u32 *outR4); /* 0x0809F278 */
    void (*setEventFlag)(void *ctx, u32 flagId);                      /* 0x0802504C */
    void (*clearEventFlagHL)(void *ctx, u32 hi, u32 lo);              /* 0x08025064 */
    void (*setEventFlagPair)(void *ctx, u32 hi, u32 lo);              /* 0x08025048 */
}; /* RomGbaTextCmdNextStoryCalls */

struct RomGbaTextSkipInputRollerCalls {
    u32  (*testFlag)(void *ctx, u32 mask);                            /* 0x0804E678 */
    void (*playSfx)(void *ctx, u32 sfxId);                            /* 0x08000560 */
    void (*drawGlyphIwram)(void *ctx, u32 target, u32 r0, u32 glyph, u32 tileAddr); /* 0x03006A4D */
}; /* RomGbaTextSkipInputRollerCalls */

u32  RomGbaTextCmdPrintItemCb(u8 *ewram, const u8 *rom, u32 romSize,
                              u32 arcTableAddr, u32 biasTableAddr, u8 isBlueMoon,
                              u32 r4, u32 r5,
                              const struct RomGbaTextCmdCopyBytesCalls *calls, void *ctx,
                              u32 *outR4);
void RomGbaTextCmdPrintNop(void);
u32  RomGbaTextCmdPrintZennyCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                               const struct RomGbaTextCmdPrintZennyCalls *calls, void *ctx,
                               u32 *outR4);
u32  RomGbaTextCmdPrintWaitingRoomNameCb(u8 *ewram, const u8 *rom, u32 romSize,
                                         u32 tableAddr, u8 isBlueMoon,
                                         u32 slAddr, u32 r4, u32 r5,
                                         const struct RomGbaTextCmdCopyBytesCalls *calls, void *ctx,
                                         u32 *outR4);
u32  RomGbaTextCmdPrintStoryDataCb(u8 *ewram, const u8 *rom, u32 romSize,
                                   u32 rowTableAddr, u32 archiveAddr, u8 isBlueMoon,
                                   u32 slAddr, u32 r4, u32 r5,
                                   const struct RomGbaTextCmdCopyBytesCalls *calls, void *ctx,
                                   u32 *outR4);
u32  RomGbaTextCmdPrintStoryOptionCb(u8 *ewram, const u8 *rom, u32 romSize,
                                     u32 optTableAddr, u32 rowStartsAddr, u32 archiveAddr, u8 isBlueMoon,
                                     u32 slAddr, u32 r4, u32 r5,
                                     const struct RomGbaTextCmdPrintStoryOptionCalls *calls, void *ctx,
                                     u32 *outR4);
u32  RomGbaTextCmdPrintStoryOptionRemainingCb(u8 *ewram, const u8 *rom, u32 romSize,
                                              u32 optTableAddr, u32 rowStartsAddr, u32 archiveAddr, u8 isBlueMoon,
                                              u32 slAddr, u32 r4, u32 r5,
                                              const struct RomGbaTextCmdPrintStoryOptionCalls *calls, void *ctx,
                                              u32 *outR4);
u32  RomGbaTextCmdPrintStoryChosenCb(u8 *ewram, const u8 *rom, u32 romSize,
                                     u32 optTableAddr, u32 rowStartsAddr, u32 archiveAddr, u8 isBlueMoon,
                                     u32 slAddr, u32 r4, u32 r5,
                                     const struct RomGbaTextCmdPrintStoryChosenCalls *calls, void *ctx,
                                     u32 *outR4);
u32  RomGbaTextCmdPrintBufferedShortCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                                       const struct RomGbaTextCmdCopyBytesCalls *calls, void *ctx,
                                       u32 *outR4);
u32  RomGbaTextCmdPrintShortCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                               const struct RomGbaTextCmdCopyBytesCalls *calls, void *ctx,
                               u32 *outR4);
u32  RomGbaTextCmdSoundU16Cb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r4,
                             void (*soundFn)(void *ctx, u32 id), void *ctx, u32 *outR4);
u32  RomGbaTextCmdFlagMask2Cb(u32 r4, u32 mask,
                              void (*flagFn)(void *ctx, u32 mask), void *ctx, u32 *outR4);
u32  RomGbaTextCmdCallVoid2Cb(u32 r4, void (*voidFn)(void *ctx), void *ctx, u32 *outR4);
u32  RomGbaTextCmdSoundFadeOutCb(u8 *ewram, const u8 *rom, u32 romSize, u32 slAddr, u32 r4,
                                 void (*fadeOutFn)(void *ctx, u32 a, u32 b), void *ctx, u32 *outR4);
u32  RomGbaTextCmdSoundAreaBgmCb(u32 r4, const struct RomGbaTextCmdSoundAreaBgmCalls *calls,
                                 void *ctx, u32 *outR4);
u32  RomGbaTextCmdSoundFadeInCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r4,
                                void (*fadeInFn)(void *ctx, u32 a, u32 b, u32 vol),
                                void *ctx, u32 *outR4);
u32  RomGbaTextSkipByWordTableB(const u8 *ewram, const u8 *rom, u32 romSize,
                                u32 tableAddr, u8 isBlueMoon, u32 r4);
u32  RomGbaTextCmdCallSaveCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                             const struct RomGbaTextCmdCallSaveCalls *calls, void *ctx, u32 *outR4);
u32  RomGbaTextCmdCallTournamentCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r4,
                                   const struct RomGbaTextCmdCallTournamentCalls *calls,
                                   void *ctx, u32 *outR4);
u32  RomGbaTextCmdCallTerryPasswordCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                      u32 tableAddr, u8 isBlueMoon, u32 r4,
                                      void (*indirectFn)(void *ctx, u32 target, u32 arg0),
                                      void *ctx, u32 *outR4);
u32  RomGbaTextCmdCallWorldMapCb(u32 r4, const struct RomGbaTextCmdCallWorldMapCalls *calls,
                                 void *ctx, u32 *outR4);
u32  RomGbaTextCmdCallFreeTournamentCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                                       const struct RomGbaTextCmdCallFreeTournamentCalls *calls,
                                       void *ctx, u32 *outR4);
u32  RomGbaTextCmdCheckOutsideJackInCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                                       const struct RomGbaTextCmdCheckOutsideJackInCalls *calls,
                                       void *ctx, u32 *outR4);
u32  RomGbaTextSkipByByteTableIo(const u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 tableAddr, u32 r4);
u32  RomGbaTextCmdPositionBox(u8 *ewram, const u8 *rom, u32 romSize,
                              u32 tableAddr, u8 isBlueMoon, u32 r4, u32 r5, u32 *outR4);
u32  RomGbaTextCmdPositionSkipN(u32 r4, u32 delta, u32 *outR4);
u32  RomGbaTextCmdPositionText(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5, u32 *outR4);
u32  RomGbaTextCmdPositionArrow(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5, u32 *outR4);
u32  RomGbaTextCmdPositionMugshot(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5, u32 *outR4);
u32  RomGbaTextCmdPositionTextPrinter(u8 *ewram, const u8 *rom, u32 romSize,
                                      u32 tableAddr, u8 isBlueMoon, u32 r4, u32 r5, u32 *outR4);
u32  RomGbaTextSkipPositionGroupCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                   u32 tableAddr, u8 isBlueMoon, u32 r4, u32 r5,
                                   void (*onTextPrinterFn)(void *ctx, u32 r4, u32 r5), void *ctx);
u32  RomGbaTextCmdNumberTraderOption(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5, u32 *outR4);
u32  RomGbaTextCmdNumberTraderSelectCb(u8 *ewram, u32 r4, u32 r5,
                                       const struct RomGbaTextCmdNumberTraderSelectCalls *calls,
                                       void *ctx, u32 *outR4);
u32  RomGbaTextCmdMenuOptionNumber(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5, u32 *outR4);
u32  RomGbaTextCmdMenuOptionName(u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 slAddr, u32 r4, u32 r5, u32 *outR4);
u32  RomGbaTextCmdSelectPasswordCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                                   const struct RomGbaTextCmdSelectPasswordCalls *calls,
                                   void *ctx, u32 *outR4);
u32  RomGbaTextCmdRegisterName(u8 *ewram, u32 slAddr, u32 r4, u32 r5, u32 *outR4);
u32  RomGbaTextCmdSelectStoryDataCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                                    const struct RomGbaTextCmdSelectStoryDataCalls *calls,
                                    void *ctx, u32 *outR4);
u32  RomGbaTextCmdCheckStoryInputCb(const u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                                    const struct RomGbaTextCmdCheckStoryInputCalls *calls,
                                    void *ctx, u32 *outR4);
u32  RomGbaTextCmdBufferCorrectStoryCb(u8 *ewram, const u8 *rom, u32 romSize,
                                       u32 tableAddr, u8 isBlueMoon, u32 r4, u32 r5,
                                       void (*getStoryInfo)(void *ctx, u32 *outR1, u32 *outR4, u32 *outR7),
                                       void *ctx, u32 *outR4);
u32  RomGbaTextCmdFinishStoryCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                u32 tableAddr, u8 isBlueMoon, u32 r4,
                                const struct RomGbaTextCmdFinishStoryCalls *calls,
                                void *ctx, u32 *outR4);
u32  RomGbaTextCmdDeleteStoryDataCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                    u32 tableAddr, u8 isBlueMoon, u32 r4,
                                    const struct RomGbaTextCmdDeleteStoryDataCalls *calls,
                                    void *ctx, u32 *outR4);
u32  RomGbaTextCmdCancelStoryCb(const u8 *ewram, const u8 *rom, u32 romSize,
                                u32 tableAddr, u8 isBlueMoon, u32 r4,
                                const struct RomGbaTextCmdCancelStoryCalls *calls,
                                void *ctx, u32 *outR4);
u32  RomGbaTextCmdNextStoryCb(const u8 *ewram, const u8 *rom, u32 romSize,
                              u32 tableAddr, u8 isBlueMoon, u32 r4,
                              const struct RomGbaTextCmdNextStoryCalls *calls,
                              void *ctx, u32 *outR4);
u32  RomGbaTextCmdBufferRiddleAnswerCb(u8 *ewram, const u8 *rom, u32 romSize, u32 r4, u32 r5,
                                       void (*unpackRiddleFn)(void *ctx, u32 packed),
                                       void *ctx, u32 *outR4);
u32  RomGbaTextSkipNumberTraderInputCb(u8 *ewram, const u8 *rom, u32 romSize,
                                       u32 lineTableAddr, u8 isBlueMoon,
                                       u32 slAddr, u32 r4, u32 r5,
                                       const struct RomGbaTextSkipInputRollerCalls *calls, void *ctx);
u32  RomGbaTextSkipDigitInputCb(u8 *ewram, const u8 *rom, u32 romSize,
                                u32 lineTableAddr, u8 isBlueMoon,
                                u32 slAddr, u32 r4, u32 r5,
                                const struct RomGbaTextSkipInputRollerCalls *calls, void *ctx);
u32  RomGbaTextSkipPasswordCharInputCb(u8 *ewram, const u8 *rom, u32 romSize,
                                       u32 lineTableAddr, u8 isBlueMoon,
                                       u32 slAddr, u32 r4, u32 r5,
                                       const struct RomGbaTextSkipInputRollerCalls *calls, void *ctx);
u32  RomGbaTextSkipNameCharInputCb(u8 *ewram, const u8 *rom, u32 romSize,
                                   u32 lineTableAddr, u8 isBlueMoon,
                                   u32 slAddr, u32 r4, u32 r5,
                                   const struct RomGbaTextSkipInputRollerCalls *calls, void *ctx);
u32  RomGbaTextSkipConst(u32 r4, u32 delta);
/* end cprep110 */

/* cprep111 */
struct RomGbaNcRunStateResetCalls {
    void (*resetCursor)(void *ctx);           /* 0x080480B4 */
    void (*showMsg)(void *ctx, u32 msgId);    /* 0x08048034 */
}; /* RomGbaNcRunStateResetCalls */

struct RomGbaNcRunStateTextCalls {
    u32  (*testEventFlagHL)(void *ctx, u32 hi, u32 lo);             /* 0x0802509C */
    void (*drawCursor)(void *ctx, u32 x, u32 y, u32 dir);           /* 0x08048044 */
    u32  (*stepReveal)(void *ctx);                                  /* 0x08048072 */
    u32  (*testTextFlag)(void *ctx, u32 bit);                       /* 0x08053918 */
    void (*resetCursor)(void *ctx);                                 /* 0x080480B4 (unused in Text2/Text15/Text26) */
    void (*showMsg)(void *ctx, u32 msgId);                          /* 0x08048034 */
}; /* RomGbaNcRunStateTextCalls */

struct RomGbaNcRunStateTextBitCalls {
    u32 (*testTextFlag)(void *ctx, u32 bit);                        /* 0x08053918 */
}; /* RomGbaNcRunStateTextBitCalls */

struct RomGbaNcRunStateMsgCalls {
    void (*showMsg)(void *ctx, u32 msgId);                          /* 0x08048034 */
}; /* RomGbaNcRunStateMsgCalls */

struct RomGbaNcRunStateMenuACalls {
    void (*setInputMask)(void *ctx, u32 mask);                      /* 0x080480F8 */
    u32  (*checkInput)(void *ctx, u32 mode, u32 key);               /* 0x08048130 */
    void (*showMsg)(void *ctx, u32 msgId);                          /* 0x08048034 */
}; /* RomGbaNcRunStateMenuACalls */

struct RomGbaNcRunStateCheckCmdLineCalls {
    void (*setInputMask)(void *ctx, u32 mask);                      /* 0x080480F8 */
    u32  (*checkInput)(void *ctx, u32 mode, u32 key);               /* 0x08048130 */
    u32  (*checkCommandLine)(void *ctx, u32 progId, u32 col, u32 row); /* 0x08047788 */
    void (*showMsg)(void *ctx, u32 msgId);                          /* 0x08048034 */
}; /* RomGbaNcRunStateCheckCmdLineCalls */

struct RomGbaNcRunStateMenuBCalls {
    void (*setInputMask)(void *ctx, u32 mask);                      /* 0x080480F8 */
    u32  (*checkInput)(void *ctx, u32 mode, u32 key);               /* 0x08048130 */
    void (*showMsg)(void *ctx, u32 msgId);                          /* 0x08048034 */
    void (*resetCursor)(void *ctx);                                 /* 0x080480B4 */
    u32  (*checkGridCell)(void *ctx, u32 col, u32 row);             /* 0x08046F68 */
}; /* RomGbaNcRunStateMenuBCalls */

struct RomGbaNcRunStatePlaceCheckACalls {
    void (*setInputMask)(void *ctx, u32 mask);                      /* 0x080480F8 */
    u32  (*checkInput)(void *ctx, u32 mode, u32 key);               /* 0x08048130 */
    u32  (*checkCollision)(void *ctx, u32 progId, u32 rot, u32 col, u32 row); /* 0x080471AC */
    void (*showMsg)(void *ctx, u32 msgId);                          /* 0x08048034 */
    u32  (*checkCommandLine)(void *ctx, u32 progId, u32 col, u32 row); /* 0x08047788 */
}; /* RomGbaNcRunStatePlaceCheckACalls */

struct RomGbaNcRunStateAdjacencyCheckCalls {
    void (*setInputMask)(void *ctx, u32 mask);                      /* 0x080480F8 */
    u32  (*checkInput)(void *ctx, u32 mode, u32 key);               /* 0x08048130 */
    u32  (*checkCollision)(void *ctx, u32 progId, u32 rot, u32 col, u32 row); /* 0x080471AC */
    void (*showMsg)(void *ctx, u32 msgId);                          /* 0x08048034 */
    u32  (*checkCommandLine)(void *ctx, u32 progId, u32 col, u32 row); /* 0x08047788 */
    u32  (*checkOverlap)(void *ctx, u32 progId, u32 rot, s32 col, s32 row, u32 *outPlacedIdx); /* 0x08047216 */
    u32  (*getPlacedProgram)(void *ctx, u32 idx);                   /* 0x08046DAC -> r7 EWRAM addr */
}; /* RomGbaNcRunStateAdjacencyCheckCalls */

struct RomGbaNcRunStateMenuDCalls {
    void (*setInputMask)(void *ctx, u32 mask);                      /* 0x080480F8 */
    u32  (*checkInput)(void *ctx, u32 mode, u32 key);               /* 0x08048130 */
    u32  (*checkGridCell)(void *ctx, u32 col, u32 row);             /* 0x08046F68 */
    void (*showMsg)(void *ctx, u32 msgId);                          /* 0x08048034 */
}; /* RomGbaNcRunStateMenuDCalls */

struct RomGbaNcRunStateDelay60Calls {
    void (*resetCursor)(void *ctx);                                 /* 0x080480B4 */
    void (*showMsg)(void *ctx, u32 msgId);                          /* 0x08048034 */
    void (*finishTutorial)(void *ctx);                              /* 0x08047854 */
}; /* RomGbaNcRunStateDelay60Calls */

struct RomGbaNcRunStateWaitFieldDoneCalls {
    void (*completeRun)(void *ctx, u32 val);                        /* 0x08048114 */
}; /* RomGbaNcRunStateWaitFieldDoneCalls */

void RomGbaNcRunStateDelay20(u8 *ewram, u32 r5);
void RomGbaNcRunStateResetCb(u8 *ewram, u32 r5,
                             const struct RomGbaNcRunStateResetCalls *calls, void *ctx);
void RomGbaNcRunStateText0Cb(u8 *ewram, u32 r5,
                             const struct RomGbaNcRunStateTextCalls *calls, void *ctx);
void RomGbaNcRunStateText1Cb(u8 *ewram, u32 r5,
                             const struct RomGbaNcRunStateTextCalls *calls, void *ctx);
void RomGbaNcRunStateText2Cb(u8 *ewram, u32 r5,
                             const struct RomGbaNcRunStateTextCalls *calls, void *ctx);
void RomGbaNcRunStateWaitTextClearCb(u8 *ewram, u32 r5,
                                     const struct RomGbaNcRunStateTextBitCalls *calls,
                                     void *ctx);
void RomGbaNcRunStateMenuACb(u8 *ewram, u32 r5, u32 r7,
                             const struct RomGbaNcRunStateMenuACalls *calls, void *ctx);
void RomGbaNcRunStateBackIfTextDoneCb(u8 *ewram, u32 r5,
                                      const struct RomGbaNcRunStateTextBitCalls *calls,
                                      void *ctx);
void RomGbaNcRunStateCheckCommandLineCb(u8 *ewram, u32 r5, u32 r7,
                                        const struct RomGbaNcRunStateCheckCmdLineCalls *calls,
                                        void *ctx);
void RomGbaNcRunStateDelay20MsgCb(u8 *ewram, u32 r5, u32 msgId,
                                  const struct RomGbaNcRunStateMsgCalls *calls, void *ctx);
void RomGbaNcRunStateNextIfTextDoneCb(u8 *ewram, u32 r5,
                                      const struct RomGbaNcRunStateTextBitCalls *calls,
                                      void *ctx);
void RomGbaNcRunStateMenuBCb(u8 *ewram, u32 r5, u32 r7,
                             const struct RomGbaNcRunStateMenuBCalls *calls, void *ctx);
void RomGbaNcRunStateText15Cb(u8 *ewram, u32 r5,
                              const struct RomGbaNcRunStateTextCalls *calls, void *ctx);
void RomGbaNcRunStatePlaceCheckACb(u8 *ewram, u32 r5, u32 r7,
                                   const struct RomGbaNcRunStatePlaceCheckACalls *calls,
                                   void *ctx);
void RomGbaNcRunStateMenuCCb(u8 *ewram, u32 r5, u32 r7,
                             const struct RomGbaNcRunStateMenuBCalls *calls, void *ctx);
void RomGbaNcRunStateTextAtCellCb(u8 *ewram, u32 r5,
                                  const struct RomGbaNcRunStateTextCalls *calls, void *ctx);
void RomGbaNcRunStateText1ECb(u8 *ewram, u32 r5,
                              const struct RomGbaNcRunStateTextCalls *calls, void *ctx);
void RomGbaNcRunStateAdjacencyCheckCb(u8 *ewram, u32 r5, u32 r7,
                                      const struct RomGbaNcRunStateAdjacencyCheckCalls *calls,
                                      void *ctx);
void RomGbaNcRunStateMenuDCb(u8 *ewram, u32 r5, u32 r7,
                             const struct RomGbaNcRunStateMenuDCalls *calls, void *ctx);
void RomGbaNcRunStateWaitField(u8 *ewram, u32 r5, u32 r7);
void RomGbaNcRunStateDelay60Cb(u8 *ewram, u32 r5,
                               const struct RomGbaNcRunStateDelay60Calls *calls, void *ctx);
void RomGbaNcRunStateText26Cb(u8 *ewram, u32 r5,
                              const struct RomGbaNcRunStateTextCalls *calls, void *ctx);
void RomGbaNcRunStateWaitFieldDoneCb(u8 *ewram, u32 r5, u32 r7,
                                     const struct RomGbaNcRunStateWaitFieldDoneCalls *calls,
                                     void *ctx);
void RomGbaNcRunStateIdle(u8 *ewram, u32 r5);
/* end cprep111 */

/* cprep112 */
struct RomGbaChipRoutineSpawnCalls {
    u32 (*spawnKind4)(void *ctx, u32 typeId);                       /* 0x08003344 -> r5 obj addr */
}; /* RomGbaChipRoutineSpawnCalls */

struct RomGbaChipRoutineSpawnDarkCheckCalls {
    u32  (*isTimeStop)(void *ctx);                                  /* 0x08007948 */
    u32  (*getSideChip)(void *ctx, u32 side);                       /* 0x08022FCC */
    u32  (*spawnKind4)(void *ctx, u32 typeId);                      /* 0x08003344 -> r5 obj addr */
    void (*panelAction)(void *ctx, u32 col, u32 row);               /* 0x0800815C */
    void (*clearSideChip)(void *ctx, u32 side);                     /* 0x08022FFA */
    u32  (*spawnDarkAlt)(void *ctx, u32 r0, u32 r1, u32 r2, u32 r5, u32 r6, u32 r7); /* 0x080E5436 */
    void (*registerTimeFreeze)(void *ctx, u32 side, u32 arg1, u32 objAddr); /* 0x080090B8 */
}; /* RomGbaChipRoutineSpawnDarkCheckCalls */

u32 RomGbaChipRoutineSpawnLookupType(u32 addr, u8 isBlueMoon, u8 *outType);
u32 RomGbaChipRoutineSpawnCb(u8 *ewram, u8 type,
                             u32 r0, u32 r1, u32 r2, u32 r5, u32 r6, u32 r7,
                             const struct RomGbaChipRoutineSpawnCalls *calls, void *ctx);
u32 RomGbaChipRoutineSpawnByAddrCb(u8 *ewram, u32 addr, u8 isBlueMoon,
                                   u32 r0, u32 r1, u32 r2, u32 r5, u32 r6, u32 r7,
                                   const struct RomGbaChipRoutineSpawnCalls *calls, void *ctx,
                                   u32 *outObj);
u32 RomGbaChipRoutineSpawnDarkCheckCb(u8 *ewram,
                                      u32 r0, u32 r1, u32 r2, u32 r5, u32 r6, u32 r7,
                                      const struct RomGbaChipRoutineSpawnDarkCheckCalls *calls,
                                      void *ctx);
u32 RomGbaChipRoutineSpawnNoPanelCb(u8 *ewram,
                                    u32 r2, u32 r5, u32 r6, u32 r7,
                                    const struct RomGbaChipRoutineSpawnCalls *calls, void *ctx);
/* end cprep112 */

/* cprep113 */
struct RomGbaPowerAttackCalls {
    u32 (*getSideStat8)(void *ctx, u32 side, u32 statOff);          /* 0x0800D772 */
    u32 (*chipAttack)(void *ctx, u32 chipId);                       /* 0x0800D406 */
    u32 (*rngNext)(void *ctx);                                      /* 0x08001B16 */
    u32 (*biosDivMod)(void *ctx, s32 num, s32 denom);               /* BIOS svc #6 -> r1 remainder */
}; /* RomGbaPowerAttackCalls */

struct RomGbaFormHandlerCalls {
    u32  (*companionSpawn)(void *ctx, u32 r4Param);                 /* 0x080CCF34 */
    u32  (*fireCompanionSpawn)(void *ctx, u32 r4Param);             /* 0x080CC5F4 */
    u32  (*getNaviStat8)(void *ctx, u32 statOff);                   /* 0x0800D7CA */
    void (*thunderCompanion)(void *ctx, u32 arg0, u32 arg1);        /* 0x080C3D84 */
    void (*helperF30B0)(void *ctx, u32 arg0);                       /* 0x080F30B0 */
    void (*helperF3FE8)(void *ctx, u32 arg0);                       /* 0x080F3FE8 */
    void (*helperC795C)(void *ctx, u32 stat26);                     /* 0x080C795C */
    void (*helperC927C)(void *ctx);                                 /* 0x080C927C */
    void (*helperF4400)(void *ctx, u32 arg0, u32 r7Sub);            /* 0x080F4400 */
    u32  (*helperBFFE)(void *ctx);                                  /* 0x0800BFFE */
    void (*fireCompanionTell)(void *ctx, u32 objAddr);              /* 0x080CC61A */
    void (*helperC5FFC)(void *ctx, u32 objAddr);                    /* 0x080C5FFC */
    void (*junkmanClear)(void *ctx, u32 arg0);                      /* 0x080C9498 */
    void (*junkmanJunk)(void *ctx);                                 /* 0x080C94AE */
    void (*boostHandNullBreak30)(void *ctx, u32 side);              /* 0x0800E1CA */
    void (*setStatusBits)(void *ctx, u32 mask);                     /* 0x08012F82 */
    void (*collRegionSet)(void *ctx, u32 r1, u32 r2, u32 r3);       /* 0x08012ED0 */
    u32  (*windSpawn)(void *ctx, u32 r4Param);                      /* 0x080E68F8 */
    void (*boostHandWind10)(void *ctx, u32 side);                   /* 0x0800E208 */
    void (*helperE3604)(void *ctx, u32 r4Param);                    /* 0x080E3604 */
    void (*boostHandNull10)(void *ctx, u32 side);                   /* 0x0800E194 */
    void (*helperE6E4C)(void *ctx);                                 /* 0x080E6E4C */
    void (*regionSpawnFrozen)(void *ctx, u32 col, u32 row, u32 r2, u32 r3, u32 r4, u32 r6, u32 r7); /* 0x080CD81E */
    void (*helperE294)(void *ctx, u32 side);                        /* 0x0800E294 */
    void (*helperF4DE)(void *ctx, u32 side, u32 arg1);              /* 0x0800F4DE */
    void (*helperEAC6)(void *ctx);                                  /* 0x0800EAC6 */
    void (*helperCCF54)(void *ctx);                                 /* 0x080CCF54 */
}; /* RomGbaFormHandlerCalls */

u32  RomGbaPowerAttackDispatchCb(u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 addr, u32 r5, u32 r6, u32 r7,
                                 const struct RomGbaPowerAttackCalls *calls, void *ctx,
                                 u32 *outRet);
void RomGbaFormHandlerNoop(void);
u32  RomGbaFormHandlerDispatchCb(u8 *ewram, const u8 *rom, u32 romSize,
                                 u32 addr, u32 r5, u32 r7,
                                 const struct RomGbaFormHandlerCalls *calls, void *ctx);
/* end cprep113 */

#ifdef __cplusplus
}
#endif

#endif /* MMBN4_MODERN_API_H */
