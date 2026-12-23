#ifndef GUARD_MARIO_BROS_PAUSE_H
#define GUARD_MARIO_BROS_PAUSE_H

#include "global.h"

#define PAUSE_BOX_COLUMNS 7

extern const u16 gPauseContinueTiles[8]; /* the letters of "CONTINUE", "QUIT" and "START OVER" */
extern const u16 gPauseContinueX[8];
extern const u16 gPauseQuitTiles[5];
extern const u16 gPauseQuitX[5];
extern const u16 gPauseStartOverTiles[9];
extern const u16 gPauseStartOverX[9];
extern const u16
    gPauseBoxTiles[3 * PAUSE_BOX_COLUMNS]; /* the box behind the menu, in sprites of 16 x 16 pixels */
extern const u16 gPauseWinsPlaces[4][2]; /* x and y for every player */

u32 mb_byte_to_bcd(u8 number);
void mb_pause_menu(u16 keys);

#endif /* GUARD_MARIO_BROS_PAUSE_H */
