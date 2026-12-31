#ifndef GUARD_MARIO_BROS_CELL_GRID_H
#define GUARD_MARIO_BROS_CELL_GRID_H

#include "global.h"

/* The playing field is wider than the screen and closed to a ring: what leaves it on one side comes back on
 * the other. */
#define FIELD_WIDTH        272
#define BATTLE_FIELD_WIDTH 384

/* gMb.scene->field.cells: a byte for every 8 x 8 pixels, 0 is air */
#define CELL_COLUMNS 64

enum MbCell
{
    CELL_AIR = 0,
    CELL_THIN = 0x0D, /* to 0x10: a floor through which one can jump from below */
    CELL_FLOOR = 0x11,
    CELL_ICE = 0x15, /* a frozen floor, two cells */

    CELL_BUMP_LEFT = 0x17, /* a floor that is pushed up by a hit from below: two cells each */
    CELL_BUMP_MIDDLE = 0x19,
    CELL_BUMP_RIGHT = 0x1B,

    CELL_BACKGROUND = 0x1D, /* to 0xAC: the two lower pipes with 36 cells each, in two styles; not solid */
    CELL_LEFT_PIPE = 0x1D,
    CELL_RIGHT_PIPE = 0x41,
    CELL_BACKGROUND_LAST = 0xAC,

    CELL_POW = 0xAD, /* the POW block: two cells for the upper half and two for the lower half */
    CELL_POW_HIT_ONCE = 0xB1,
    CELL_POW_HIT_TWICE = 0xB5,
    CELL_SOLID_LAST = 0xBE,
    CELL_COIN = 0xBF /* to 0xC6: two kinds of coins with four cells each */
};

/* mb_pow_lift: the block does not come from the field */
#define NO_CELL 0xFF

/* The tilemap of the field: 64 x 64 tiles in four blocks */
#define FIELD_MAP_OFFSET      0x9000 /* in VRAM */
#define FIELD_MAP_BLOCK_RIGHT 0x800
#define FIELD_MAP_BLOCK_DOWN  0x1000

/* A second form of the grid with rows of 32 */
#define CELL32_COLUMNS 32

void mb_free_cell_grid(void);
u8 mb_cell_get(s16 x, s16 y);
void mb_cell32_put(u8 kind, u8 x, u8 y);
void mb_cell_set(u8 kind, s16 x, s16 y);
void mb_bg_scroll_to_regs(void);
void mb_reset_players(void);

#endif /* GUARD_MARIO_BROS_CELL_GRID_H */
