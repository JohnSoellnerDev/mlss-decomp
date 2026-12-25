#ifndef GUARD_MARIO_BROS_BONUS_RESULT_H
#define GUARD_MARIO_BROS_BONUS_RESULT_H

#include "global.h"

extern const u8 gBonusResultMap1[]; /* the picture with the pipes of one to four players */
extern const u8 gBonusResultMap2[];
extern const u8 gBonusResultMap3[];
extern const u8 gBonusResultMap4[];
extern const u16 gBonusPipePlaces[4][4]; /* offset of every pipe in VRAM, by the number of players - 1 */
extern const s32 gBonusPlayerY[4][4];    /* 24.8 */
extern const u16 gNoBonusTiles[8];
extern const u16 gPerfectTiles[8];
extern const u16 gNoBonusPlaces[4];
extern const u16 gPerfectPlaces[4];
extern const u16 gPerfect3000Tiles[8]; /* "ALL 3000PTS.", a single player does not get the "ALL" */
extern const u16 gPerfect5000Tiles[8];

void mb_bonus_time_up(void);
void mb_bonus_result_load(void);
void mb_bonus_draw_players(void);
void mb_bonus_result_fade_in(void);
void mb_bonus_result_begin(void);
void mb_bonus_count_coins(void);
void mb_bonus_next_player(void);
void mb_bonus_all_counted(void);
void mb_bonus_verdict(void);
void mb_bonus_leave(void);

#endif /* GUARD_MARIO_BROS_BONUS_RESULT_H */
