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

#endif /* GUARD_TEXT_GET_FONT_H */
