#ifndef GUARD_MARIO_BROS_RESULT_DRAW_H
#define GUARD_MARIO_BROS_RESULT_DRAW_H

#include "global.h"

/* The face of a player, index into gFaceTiles. Winners and losers have two pictures each that take turns. */
enum MbFace
{
    FACE_SMILE = 0,
    FACE_LAUGH = 1,
    FACE_HIDDEN = 2, /* behind a hand */
    FACE_CRY = 3
};

/* Object tiles of the titles and of the table */
enum MbResultTile
{
    RESULT_TILE_SLASH = 0x9C,
    RESULT_TILE_TEAR_1 = 0x118,
    RESULT_TILE_TEAR_2 = 0x11F,
    RESULT_TILE_TEAR_3 = 0x11D,
    RESULT_TILE_TEAR_4 = 0x11E,
    RESULT_TILE_V_SIGN = 0x134,

    RESULT_TILE_DIGIT = 0x320,      /* 0, then the others */
    RESULT_TILE_CORNER_TOP = 0x32F, /* the marks around the number of a player, left side */
    RESULT_TILE_SMALL_DOT = 0x330,  /* a character that appears or changes */
    RESULT_TILE_BIG_DOT = 0x331,
    RESULT_TILE_BURST_LEFT_TOP = 0x332,
    RESULT_TILE_BURST_LEFT_BOTTOM = 0x333,
    RESULT_TILE_BURST_INSIDE = 0x334,
    RESULT_TILE_BURST_EDGE = 0x335,
    RESULT_TILE_P = 0x33F,
    RESULT_TILE_CORNER_BOTTOM = 0x34F
};

extern const u16 gStageTitleTiles[2][5]; /* "PHASE", "ROUND" */
extern const u16 gTotalTitleTiles[5];    /* "TOTAL" */
extern const u16 gCoinFlashTiles[10][5]; /* a light goes over the coins */
extern const u16 gFaceTiles[4];
extern const u16 gWinnerNumberTiles[4];
extern const u16 gFaceNumberTiles[4];
extern const u16 gResultPressStartTiles[10]; /* "PRESS START" */

extern const u16 gUnusedLabelTiles[5];
extern const u16 gTryAgainTiles[8]; /* "TRY AGAIN" */
extern const u16 gTryAgainX[8];
extern const s32 gResultPlayerX[4][4]; /* by the number of players - 1 */
extern const u16 gDrawTiles[3];        /* "DRAW" */

extern const u16 gYouLoseTiles[5]; /* "YOU LOSE" */
extern const u16 gYouWinTiles[4];  /* "YOU WIN" */
extern const u16 gILostTiles[7];   /* "I LOST..." */
extern const u16 gIWonTiles[6];    /* "I WON !" */
extern const u8 gIWonPalettes[10];

void mb_draw_stage_title(u16 age, s32 x, s32 y);
void mb_draw_total_title(s32 x, s32 y);
void mb_result_init(void);
void mb_result_draw_coins(void);
void mb_result_flash_coins(void);
void mb_result_draw_winner(s32 x, s32 y);
void mb_draw_face(s32 x, s32 y, u8 face, s32 palette, u8 affineMode);
void mb_result_scroll_home(void);

void mb_draw_framed_number(s32 x, s32 y);
void mb_draw_box(u16 *map, u8 columns, u8 rows, u8 palette);
void mb_result_draw_boxes(void);

void mb_result_draw_press_start(s32 x);
void mb_draw_unused_label(s32 x);
void mb_result_draw_try_again(s32 x);
void mb_result_count_win(void);

void mb_draw_burst(s32 x, s32 y);
void mb_draw_face_number(s32 x, s32 y, u8 player);
void mb_draw_wins(s32 x, s32 y, u8 view, u8 player);
void mb_result_draw_table(s32 x, u8 view);
void mb_result_nop(void);
void mb_draw_field(void);

#endif /* GUARD_MARIO_BROS_RESULT_DRAW_H */
