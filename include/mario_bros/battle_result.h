#ifndef GUARD_MARIO_BROS_BATTLE_RESULT_H
#define GUARD_MARIO_BROS_BATTLE_RESULT_H

#include "global.h"

/* Rounds that a player has to win to be the champion of the battle */
#define BATTLE_WINS_MAX 5

/* gMb.phase in a battle: index into gBattlePhaseTable */
enum MbBattlePhase
{
    BATTLE_LOAD = 0,
    BATTLE_TITLE = 1,
    BATTLE_PLAY = 2,
    BATTLE_IDLE = 3,
    BATTLE_NEXT_ROUND = 4,
    BATTLE_END = 5,
    BATTLE_WINNER_NAME = 6,

    BATTLE_RESULT_SLIDE_IN = 7,
    BATTLE_RESULT_HOLD = 8,
    BATTLE_RESULT_WAIT_1 = 9,
    BATTLE_RESULT_WAIT_2 = 10,
    BATTLE_FRAMES_DRAW = 11,
    BATTLE_FRAMES_READY = 12,

    BATTLE_PLAYERS_SLIDE_IN = 13,
    BATTLE_PLAYERS_REACT = 14,
    BATTLE_PLAYERS_SLIDE_OUT = 15,
    BATTLE_TOTAL_SLIDE_IN = 16,
    BATTLE_TOTAL_COUNT = 17,
    BATTLE_CHAMPION_CHECK = 18,
    BATTLE_PRESS_START = 19,
    BATTLE_CHAMPION = 20,
    BATTLE_TRY_AGAIN = 21
};

/* What mb_result_draw_table shows of every player */
enum MbResultView
{
    RESULT_VIEW_WAIT = 0,
    RESULT_VIEW_REACT = 1, /* the winner cheers, the others do not */
    RESULT_VIEW_TOTAL_SLIDE = 2,
    RESULT_VIEW_TOTAL = 3,   /* wins before this round */
    RESULT_VIEW_BIG_DOT = 4, /* in place of the winner's number */
    RESULT_VIEW_SMALL_DOT = 5,
    RESULT_VIEW_NEW_TOTAL = 6,
    RESULT_VIEW_CHAMPION = 7,
    RESULT_VIEW_LOCAL_BLINK = 8 /* only the player of this console */
};

/* The result of a round (gMb.game->result), on the heap while it is shown */
struct MbBattleResult
{
    /* 00 */ u16 flashTimer;
    /* 02 */ u8 flashFrame;
    /* 04 */ s32 titleX; /* of "ROUND n" */
    /* 08 */ s32 titleY;
    /* 0C */ u8 winner;

    /* 10 */ s32 unused10; /* only set: 0 or 224 */
    /* 14 */ u16 iconScale;
    /* 16 */ u16 unused16[7]; /* only set: 0x800, 0x900 and so on */
    /* 24 */ u8 unused24;     /* only set: 13 */
    /* 26 */ u16 unused26;    /* only cleared */

    /* 28 */ s32 slideY;        /* -0x100: above the screen, 0: arrived */
    /* 2C */ u8 frameTimers[4]; /* the picture of every player */
    /* 30 */ u8 frames[4];
    /* 34 */ u8 championTimer;
    /* 35 */ u8 blinkTimer;
};

extern const u8 gWinnerFaceDurations[4]; /* frames that a picture stays */
extern const u8 gLoserFaceDurations[4];
extern const u16 gResultObjPalettes[0x100];

void mb_battle_title(void);
void mb_battle_play(void);
void mb_battle_end(void);
void mb_battle_winner_name(void);
void mb_battle_result_slide_in(void);
void mb_battle_result_hold(void);
void mb_battle_draw_icon_step(struct MbBattleResult *result, s32 y, u8 player, u8 animated);

void mb_battle_result_wait_1(void);
void mb_battle_result_wait_2(void);
void mb_battle_frames_draw(void);
void mb_battle_frames_ready(void);
void mb_battle_players_slide_in(void);
void mb_battle_players_react(void);
void mb_fill_map(u16 tile, u16 *map);

void mb_battle_players_slide_out(void);
void mb_battle_total_slide_in(void);
void mb_battle_total_count(void);

void mb_battle_champion_check(void);
void mb_battle_press_start(void);
void mb_battle_champion(void);
void mb_battle_try_again(void);

#endif /* GUARD_MARIO_BROS_BATTLE_RESULT_H */
