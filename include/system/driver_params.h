#ifndef GUARD_SYSTEM_DRIVER_PARAMS_H
#define GUARD_SYSTEM_DRIVER_PARAMS_H

#include "global.h"

/* Returns the index of the driver parameter table gFonts, which the font code reads. */

u32 **get_font(u32 index);

extern u8 *gTileShiftCodeRam;
extern u8 var_block_routines[];
extern u8 rle_row_draw_routine[];
extern u8 var_block_routine[];
extern u8 tile_shift_copy[];

#endif /* GUARD_SYSTEM_DRIVER_PARAMS_H */
