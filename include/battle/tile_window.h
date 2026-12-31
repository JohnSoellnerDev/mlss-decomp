#ifndef GUARD_BATTLE_TILE_WINDOW_H
#define GUARD_BATTLE_TILE_WINDOW_H

#include "global.h"

struct TileWindow;

/* Clears tile `n` of `tiles` (u32 *, 8 words a tile). */

/* The frames of the battle's windows */
enum WindowFrame
{
    WINDOW_FRAME_OPEN_RIGHT, /* up to the right edge of the screen */
    WINDOW_FRAME_OPEN_LEFT,
    WINDOW_FRAME_WHOLE, /* one tile larger than the rectangle */
    WINDOW_FRAME_WHOLE_TOO,
    WINDOW_FRAME_PANEL /* at the bottom of the screen */
};

#endif /* GUARD_BATTLE_TILE_WINDOW_H */
