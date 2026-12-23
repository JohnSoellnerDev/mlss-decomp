#ifndef GUARD_TEXT_GET_FONT_H
#define GUARD_TEXT_GET_FONT_H

#include "global.h"

u32 **get_font(u32 index);

extern u8 *gTileShiftCodeRam;
extern u8 var_block_routines[];
extern u8 rle_row_draw_routine[];
extern u8 var_block_routine[];
extern u8 tile_shift_copy[];

#endif /* GUARD_TEXT_GET_FONT_H */
