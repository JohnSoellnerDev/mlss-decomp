#ifndef GUARD_TEXT_GET_FONT_H
#define GUARD_TEXT_GET_FONT_H

#include "global.h"

u32 **get_font(u32 index);

extern u8 *gTileDrawRoutines;
extern u8 tile_shape_routines[];
extern u8 tile_shape_routines_end[];
extern u8 tile_run_copy[];
extern u8 tile_draw[]; /* the block of the tile drawing routines starts with it */
extern u8 tile_draw_routines_end[];

/* The routines in the block (gfx/tile_draw.s) */
extern u8 tile_draw_row[];
extern u8 tile_repeat_right[];
extern u8 tile_repeat_down[];
extern u8 tile_row_repeat_right[];
extern u8 tile_column_repeat_down[];

#endif /* GUARD_TEXT_GET_FONT_H */
