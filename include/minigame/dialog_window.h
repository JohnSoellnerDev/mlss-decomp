#ifndef GUARD_MINIGAME_DIALOG_WINDOW_H
#define GUARD_MINIGAME_DIALOG_WINDOW_H

#include "global.h"

class DialogWindow;
class TileCanvas;

extern u8 *const gTextGameOver[]; /* said in both games */

extern u8 tile_canvas_routines[];
extern u8 tile_canvas_routines_end[];

/* The routines in the block (minigame/tile_canvas_routines.s) */
extern u8 span_fill_rows[];
extern u8 span_extents_line[];
extern u8 span_clear_rows[];
extern u8 dot2x2_4bpp_clip[];
extern u8 pixel_4bpp_clip[];
extern u8 dot3x3_4bpp_clip[];
extern u8 line_3px_4bpp[];
extern u8 line_1px_4bpp[];

#define CANVAS_SPANS_SIZE (128 * 2 * sizeof(u32)) /* first and last column of each row */
#define CANVAS_SIZE       (16 * 16 * 32)

#endif /* GUARD_MINIGAME_DIALOG_WINDOW_H */
