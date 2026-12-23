#ifndef GUARD_MARIO_BROS_SCORE_PANEL_H
#define GUARD_MARIO_BROS_SCORE_PANEL_H

#include "global.h"

extern const u16 gPanelPlaces[4]; /* of the score of every player, as offset in the tilemap of BG0 */
extern const u16 gDigitTiles[10];

void mb_number_to_tiles(u32 number, u16 *tiles);
void mb_redraw_panel(void);

#endif /* GUARD_MARIO_BROS_SCORE_PANEL_H */
