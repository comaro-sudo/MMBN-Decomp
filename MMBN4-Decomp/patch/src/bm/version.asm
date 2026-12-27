; Mega Man Battle Network 4: Blue Moon (USA) — B4BE
; SHA-1 5e017c803ddc768efb8010314b46bc17e9757f71
VER_BM          equ 1
VER_RS          equ 0

CHIP_TABLE      equ 0x080197EC      ; source: mmbn-chip-tables README; verified (identity build)
WOODMAN_FIX     equ 0x080B114E      ; source: BN4-WoodMan-Fix source/bmu.asm (used by WP-A1)
SOUL_FLAGS      equ 0x08020018      ; BN4_SOUL_FLAGS, 12 bytes (docs/re/save-and-flags.md §4); verified in both ROMs
REWARD_DECODE   equ 0x08021A9C      ; battle reward word -> r0 kind, r1 amount (docs/re/save-and-flags.md §4b); 0x38 bytes + literal
BASS_PAIR_HOOK  equ 0x080216E6      ; results screen: the bl CHIP_GIVE between push {r0} / pop {r0} (decomp/notes/bass-rematch.md 3)
BASS_PAIR_SPACE equ 0x08037C60      ; dead 86-byte block after an unconditional b in sub_08037BE4 (code_03; unreferenced)
REWARD_ROW_PTR  equ 0x080F5F4C      ; RewardGetRowPtr: r0 row -> &BN4_REWARD_ROWS[row] (RE-06); 12 bytes + literal
REWARD_ROWS     equ 0x080F5F5C      ; BN4_REWARD_ROWS, 276 x 40 bytes
RANDOM_ROW_SPACE equ 0x08037D38     ; second dead 86-byte block after an unconditional b in code_03 (unreferenced)
; Status screen, two Soul pages (wp_d4_status_two_pages.asm; docs/handoff-violet-eclipse.md)
STATUS_STUB_CALL  equ 0x08033678
STATUS_SPAWN_CALL equ 0x08034A68
STATUS_LIST_PTR   equ 0x08034A70
VENEER_TOGGLE     equ 0x08034A7C
UI_SPAWN          equ 0x08053F98
ICON_FLAG_READ    equ 0x0810DA0E
ICON_FLAGS_PTR    equ 0x0810DA8C
ICON_OAM_PTR      equ 0x0810DA90
ICON_ANIMS_PTR    equ 0x0810DA9C
ICON_PALS_PTR     equ 0x0810DAA0
ICON_FREE         equ 0x0810DACC
; NPC lists (wp_d0_npc_lists.asm; decomp/notes/lobby-npcs.md)
NPC_SLOT_ACDC     equ 0x08054440
NPC_SLOT_HIGSBY   equ 0x08054458
NPC_LIST_ACDC     equ 0x08054F64
NPC_LIST_HIGSBY   equ 0x0805655C
NPC_COUNT_ACDC    equ 13
NPC_COUNT_HIGSBY  equ 4
; Undernet 1 (94, 00) Z-Saver Blue Mystery Data (wp_d2_zsaver_md.asm)
MD_SLOT_UNDER1      equ 0x080AC6DC
MD_LIST_UNDER1      equ 0x080AC700
MD_COUNT_UNDER1     equ 4
CW_NPC_SLOT_UNDER1  equ 0x08082A0C
CW_NPC_LIST_UNDER1  equ 0x080834C0
CW_NPC_COUNT_UNDER1 equ 6
; Deterministic story tournaments (wp_b1_tournaments.asm)
TOURN_SOUL_PAIRS    equ 0x08044058
TOURN_PAIR_RNG      equ 0x08044028
TOURN_PAIR_NO_SWAP  equ 0x0804403A
TOURN_PAIR_SWAP     equ 0x08044814
TOURN_BRACKET_RNG   equ 0x08044336
TOURN_BRACKET_DET   equ 0x08044366
; Free Tournament 36-secret-chip fix (wp_d4_free_tournament.asm)
TEST_EVENT_FLAG         equ 0x080250A4
FREE_TOURN_SCAN         equ 0x080448E2
FREE_TOURN_SHUFFLE      equ 0x080448FA
FREE_TOURN_GET_SOUL     equ 0x08044B48
FREE_TOURN_PLAYER_CASE0 equ 0x08044F96
FREE_TOURN_SPAWN_MEGA   equ 0x08044FBE
FREE_TOURN_GET_TIER     equ 0x08045070
FREE_TOURN_CODE_PICK_1  equ 0x0804551C  ; FreeTournamentPickSecretChip: cmp r0,#0xFF; beq retry (WP-D5 D7)
FREE_TOURN_CODE_PICK_2  equ 0x08045592  ; FreeTournamentPickMissingSecretChip: the same retry
FREE_SECRET_CHIP_BASE   equ 0x08045530
; Lobby Rematches + JunkMan Trash Can (wp_d3_lobby_rematches.asm)
SET_EVENT_FLAG          equ 0x08025050
CLEAR_EVENT_FLAG        equ 0x0802506C
OPEN_MAP_DIALOGUE       equ 0x0804E0A8
OPEN_CUSTOM_DIALOGUE    equ 0x0804E3BC
CLOSE_DIALOGUE          equ 0x0804E668
SCRIPT_FC_TBL_PTR       equ 0x0805043C
SCRIPT_FC_TBL_ORIG      equ 0x08050440
RESULTS_DONE_HOOK       equ 0x08021750
LOBBY_RESULTS_VENEER    equ 0x08037CA4
NPC_IDLE_TALK_LOOP      equ 0x080A8EF4
WARP_CLEANUP_1          equ 0x080A6D6E
WARP_CLEANUP_2          equ 0x080A6CE6
NPC_SLOT_WTRGOD1        equ 0x08075F04
NPC_LIST_WTRGOD1        equ 0x08076524
NPC_COUNT_WTRGOD1       equ 1

DUO_DELETE_STATE_PTR    equ 0x080C050C      ; dat_080C04F8[2] = sub_08010DF8 (exclusive Duo deletion state; duo-story-grant-test.md)
NPC_SLOT_METEOR1        equ 0x0806DA28      ; Meteor Comp 1 (82,00) CW NPC list pointer (Gemini, duo-rematch-research.md)
NPC_LIST_METEOR1        equ 0x0806DCD8
NPC_COUNT_METEOR1       equ 3
MD_SLOT_ACDC2           equ 0x080AA440      ; ACDC Area 2 (90,01) Mystery Data list pointer (special-chip-md-design.md)
MD_LIST_ACDC2           equ 0x080AA6C0
MD_COUNT_ACDC2          equ 3
CW_NPC_SLOT_ACDC2       equ 0x08077498      ; ACDC Area 2 (90,01) CW NPC/object list pointer
CW_NPC_LIST_ACDC2       equ 0x08078100
CW_NPC_COUNT_ACDC2      equ 13
GMD_CONTENT_TABLE       equ 0x080ADF68      ; MysteryDataGetContentTable (re07-mystery-data.md); WP-B4
CHIP_NAME_EREADER_MIN   equ 0x0802F1C0      ; sub_0802F154's literal 0x137 (patch-test-results-4.md)
CHIP_DESC_EREADER_MIN   equ 0x08106C34      ; sub_08106BF0's literal 0x137
SP_REWARD_HOOK          equ 0x080F5810      ; ldr r0,[sp,#0x1c]; ldr r1,[sp,#0x20] exit of BN4_REWARD_CHOOSER
NPC_SLOT_DENDOME_HALL   equ 0x080593E4      ; DenDome Hall (02,01) RW NPC list pointer (friendly-matches-design.md)
NPC_LIST_DENDOME_HALL   equ 0x0805B030
NPC_SLOT_CASTILLO_WAIT  equ 0x0805D7AC      ; Castillo WaitRm (03,02) RW NPC list pointer
NPC_LIST_CASTILLO_WAIT  equ 0x0805FE24
NPC_SLOT_COLOSSEUM_LOBBY equ 0x08062B64     ; Colosseum Lobby (04,06) RW NPC list pointer
NPC_LIST_COLOSSEUM_LOBBY equ 0x0806677C
SHOP_STOCK_INIT         equ 0x0804ADA8      ; BN4_SHOP_STOCK_INIT (docs/re/shops.md); WP-A3 key-item prices
WAITING_ROOM_RECEIVE    equ 0x0803FA98      ; WaitingRoomReceiveTradedNavi (waiting-room-bug.md); WP-B6 Guard A
SPRITE_LIST_6           equ 0x08027CEC      ; BN4_SPRITE_LIST_6 (humans/Navis); WP-D0 sprite lazy load
SAVE_LOAD_RELOC_HOOK    equ 0x08048950      ; SaveLoad's bl 0x08006128 (SaveRelocateBlock); WP-A3 existing-save sync
; Wildcard Order shop, shop 17 (wp_d5_wildcard_shop.asm; docs/re/wildcard-chips.md)
SHOP_RECORDS        equ 0x08049CAC  ; BN4_SHOP_RECORDS, 17 x 16 bytes (docs/re/shops.md)
SHOP_REC_LIT_INIT   equ 0x08049DE8  ; ShopInit's literal of BN4_SHOP_RECORDS
SHOP_REC_LIT_STOCK  equ 0x0804BE88  ; the stock routines' shared literal of BN4_SHOP_RECORDS
SHOP_OPEN_CALL      equ 0x08049E50  ; ShopStateOpen: bl ShopBuildChipOrderList
SHOP_BUILD_FUNC     equ 0x0804BD20  ; ShopBuildChipOrderList
SHOP_BUILD_SITE     equ 0x0804BD36  ; ShopBuildChipOrderList: ldr r7,[r7,#8]; mov r3,sl; ldr r3,[r3,#0x58]; adds r7,r7,r3
SHOP_TAKE2_SITE     equ 0x0804BCE2  ; ShopTakeStock kind-2 path: ldr r7,[r7,#8]; mov r6,sl; ldr r6,[r6,#0x58]; adds r7,r7,r6
SHOP_DEAD           equ 0x0804BB80  ; ShopAddStockList, dead (no reference in the ROM; docs/re/wildcard-chips.md): 132 bytes for veneers

; WP-D6 StatMAX NaviCust program (wp_d6_stat_program.asm; plan/stat-program.md)
NCP_PROGRAMS            equ 0x08045644      ; BN4_NAVICUST_PROGRAMS, 189 x 16 B
NCP_HANDLERS            equ 0x08041A58      ; dat_08041A50: apply-step handler per program group (47 words)
INVENTORY_ADD_NAVICUST  equ 0x0802D6B0      ; r0 base id (0xC0 + 4 x group), r1 colour, r2 count
NCP_SHAPE_1CELL         equ 0x0804689F      ; Speed+1's one-cell shapes (+8 / +0xC of its record)
NCP_SHAPE_1CELL_ALT     equ 0x080468B8

; WP-D7 Custom3 (wp_d7_custom3.asm; plan/custom-ten.md)
NCP_SHAPE_2X2           equ 0x08046809      ; ElecWepn's 2x2 shapes (shape 61 / 62)
NCP_SHAPE_2X2_ALT       equ 0x08046822
NCP_CUSTOM1_FN          equ 0x08041B20      ; Custom1 (and HubBatc) apply handler: var 0x12 + 1, cap 8 at +0xA/+0xE
NCP_CUSTOM2_FN          equ 0x08041B38      ; Custom2: + 2
NCP_MODCARD_C2_FN       equ 0x0804213C      ; ModCard_CustomPlus2
NCP_MODCARD_C3_FN       equ 0x080429E0      ; ModCard_CustomPlus3
NCP_LOAD_WORKBUF        equ 0x08046DC0      ; NaviCustLoadToWorkBuf
NCP_MENU_LOAD_BL        equ 0x080353D8      ; sub_08035348 (NaviCust menu init): bl NCP_LOAD_WORKBUF
NCP_RULE5               equ 0x0804764C      ; NaviCustCompileBugs' last rule (too many colours)
NCP_RULE5_BL            equ 0x08047382      ; NaviCustCompileBugs: bl NCP_RULE5, then pop {r4-r7,pc}
LIB_COUNT_STANDARD      equ 0x080373B0      ; GetLibraryCountStandard (complete = 150)
LIB_COUNT_MEGA          equ 0x080373F8      ; GetLibraryCountMega (complete = 60)
