#ifndef GUARD_MARIO_BROS_LINK_MENU_H
#define GUARD_MARIO_BROS_LINK_MENU_H

#include "global.h"
#include "mario_bros/link.h"
#include "mario_bros/multiboot.h"

/* The screens before a game over the link cable: index into gLinkPhaseTable (gMb.phase) */
enum MbLinkPhase
{
    LINK_PHASE_INIT,
    LINK_PHASE_CHECK_CABLE,
    LINK_PHASE_WAIT_FOR_CABLE,
    LINK_PHASE_PARENT_BEGIN,
    LINK_PHASE_FIND_PLAYERS,

    /* consoles without the cartridge get the battle over the cable: */
    LINK_PHASE_BOOT_PRESS_START,
    LINK_PHASE_BOOT_OPTIONS,
    LINK_PHASE_BOOT_SEND,
    LINK_PHASE_BOOT_WAIT,

    /* the parent, when all have the cartridge: */
    LINK_PHASE_HANDSHAKE,
    LINK_PHASE_ASK_GAME_CODE,
    LINK_PHASE_CHECK_GAME_CODE,
    LINK_PHASE_PRESS_START,
    LINK_PHASE_GAME_KIND,
    LINK_PHASE_OPTIONS,
    LINK_PHASE_SEND_OPTIONS,
    LINK_PHASE_WAIT_FOR_START,
    LINK_PHASE_PARENT_LEAVE,

    /* the children: */
    LINK_PHASE_CHILD_WAIT,
    LINK_PHASE_CHILD_JOINED,
    LINK_PHASE_CHILD_WAIT_FOR_START,
    LINK_PHASE_CHILD_LEAVE,

    LINK_PHASE_ERROR,
    LINK_PHASE_LEAVE
};

/* The options of a battle: MbTitle.optionRow */
enum MbLinkRow
{
    LINK_ROW_LEVEL,
    LINK_ROW_FIREBALLS,
    LINK_ROW_HANDICAP
};

#define HANDICAP_MAX 4

/* Parameters behind the start of the program that goes over the cable (gBootProgram, copied to EWRAM) */
#define BOOT_BATTLE_PROGRAM     (*(const u8 **)0x020000C8)
#define BOOT_BATTLE_PROGRAM_END (*(const void **)0x020000CC)
#define BOOT_FLAGS              (*(u8 *)0x020000D0)
#define BOOT_OPTIONS            (*(u16 *)0x020000D2)
#define BOOT_OBJ_TILES_1        (*(const u8 **)0x020000D4)
#define BOOT_OBJ_TILES_2        (*(const u8 **)0x020000D8)
#define BOOT_BG_TILES           (*(const u8 **)0x020000DC)

/* BOOT_FLAGS */
#define BOOT_FLAG_PLAYERS      0x0F /* number of players; without cartridge that of the others (one less) */
#define BOOT_FLAG_NO_CARTRIDGE 0x10 /* the program came over the cable */
#define BOOT_FLAG_BATTLE       0x20 /* enum MbGameKind */

/* BOOT_OPTIONS: the handicap of the last player is in bits 0 to 2, the others are above it */
#define BOOT_OPTION_LEVEL_SHIFT     12
#define BOOT_OPTION_FIREBALLS_SHIFT 14

typedef void MbLinkPhaseFn(void);

extern struct MultiBootParam gMbMultiBoot;
extern const u8 *gMbBootProgram;
extern u32 gMbBootProgramSize;

extern MbLinkPhaseFn *const gLinkPhaseTable[]; /* enum MbLinkPhase */
extern const u16 gLevelTitleTiles[2 * 8];
extern const u16 gFireballTitleTiles[2 * 10];
extern const u16 gHandicapTitleTiles[2 * 10];
extern const u16 gLevelNameTiles[3 * 6];
extern const u16 gFireballNameTiles[2 * 3];
extern const u16 gHandicapMapOffsets[LINK_PLAYERS_MAX]; /* bytes */

extern const u8 gBootProgram[];
extern const u8 gBattleProgram[];
extern const u8 gBattleObjTiles1[];
extern const u8 gBattleObjTiles2[];
extern const u8 gBattleBgTiles[];

void mb_link_to_title(void);
void mb_link_fail(void);
void mb_link_copy_boot_program(void);
void mb_link_init_options(void);
void mb_link_choose_battle_options(void);
void mb_link_menu_init(void);
void mb_link_check_cable(void);
void mb_link_wait_for_cable(void);

void mb_link_parent_begin(void);
void mb_link_find_players(void);
void mb_link_boot_press_start(void);
void mb_link_boot_options(void);
void mb_link_boot_send(void);
void mb_link_boot_wait(void);

u8 mb_link_parent_lost(void);
void mb_link_parent_handshake(void);
void mb_link_ask_game_code(void);
void mb_link_check_game_code(void);

void mb_link_press_start(void);
void mb_link_choose_game_kind(void);
void mb_link_choose_options(void);
void mb_link_send_options(void);
void mb_link_wait_for_start(void);
void mb_link_parent_leave_menu(void);

void mb_link_child_wait(void);
void mb_link_child_joined(void);
void mb_link_child_wait_for_start(void);
void mb_link_child_leave_menu(void);

void mb_link_error(void);
void mb_link_leave(void);
void mb_link_menu_step(void);

#endif /* GUARD_MARIO_BROS_LINK_MENU_H */
