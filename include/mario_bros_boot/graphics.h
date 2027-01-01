#ifndef GUARD_MARIO_BROS_BOOT_GRAPHICS_H
#define GUARD_MARIO_BROS_BOOT_GRAPHICS_H

#include "global.h"

/* Rows of gBootBgPalette: the sky changes from one to the next. */
#define PALETTE_SKY_DAY     2
#define PALETTE_SKY_EVENING 3
#define PALETTE_SKY_NIGHT   4

/* Rows of gBootObjPalette; before them come the colours of Mario for each player. */
#define PALETTE_CLOUDS         4
#define PALETTE_CLOUDS_EVENING 5
#define PALETTE_TEXT           5

extern const u8 gBootBgTiles[];
extern const u16 gBootBgPalette[5 * 16];
extern const u16 gBootObjPalette[6 * 16];
extern const u8 gBootObjTiles[]; /* compressed: huff_uncomp */

#endif /* GUARD_MARIO_BROS_BOOT_GRAPHICS_H */
