#ifndef GUARD_MINIGAME_DIALOG_WINDOW_H
#define GUARD_MINIGAME_DIALOG_WINDOW_H

#include "global.h"

struct DialogWindow;
struct TileCanvas;

extern u8 *const gTextGameOver[]; /* said in both games */

extern u8 tile_canvas_routines[];
extern u8 tile_canvas_routines_end[];

#define CANVAS_SPANS_SIZE (128 * 2 * sizeof(u32)) /* first and last column of each row */
#define CANVAS_SIZE       (16 * 16 * 32)

#endif /* GUARD_MINIGAME_DIALOG_WINDOW_H */
