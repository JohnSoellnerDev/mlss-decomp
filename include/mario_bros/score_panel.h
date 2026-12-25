#ifndef GUARD_MARIO_BROS_SCORE_PANEL_H
#define GUARD_MARIO_BROS_SCORE_PANEL_H

#include "global.h"

/* Tiles of BG0 with their palettes: the name of a player and the frame around what belongs to the player on
 * this console, whose lower edge has a gap for the name */
#define TILE_METER_P            0x5130
#define TILE_METER_NUMBER       0x5111 /* 1, then the others */
#define TILE_FRAME_TOP_LEFT     0x510D
#define TILE_FRAME_TOP_RIGHT    0x550D
#define TILE_FRAME_LEFT         0x5158
#define TILE_FRAME_RIGHT        0x5558
#define TILE_FRAME_BOTTOM_LEFT  0x590B
#define TILE_FRAME_BOTTOM       0x590C
#define TILE_FRAME_BOTTOM_RIGHT 0x5D0B

extern const u16 gPanelPlaces[4]; /* of the score of every player, as offset in the tilemap of BG0 */
extern const u16 gDigitTiles[10];

void mb_number_to_tiles(u32 number, u16 *tiles);
void mb_redraw_panel(void);

#endif /* GUARD_MARIO_BROS_SCORE_PANEL_H */
