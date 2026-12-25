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

#define CELL_IS_THIN(cell)       ((cell) >= CELL_THIN && (cell) <= CELL_THIN + 3)
#define CELL_IS_FLOOR(cell)      ((cell) >= CELL_FLOOR && (cell) <= CELL_ICE + 1)
#define CELL_IS_ANY_FLOOR(cell)  ((cell) > CELL_AIR && (cell) < CELL_BACKGROUND)
#define CELL_IS_ICE(cell)        ((cell) >= CELL_ICE && (cell) <= CELL_ICE + 1)
#define CELL_IS_COIN(cell)       ((cell) >= CELL_COIN && (cell) <= CELL_COIN + 7)
#define CELL_IS_BUMP(cell)       ((cell) >= CELL_BUMP_LEFT && (cell) <= CELL_BUMP_RIGHT + 1)
#define CELL_IS_BACKGROUND(cell) ((cell) >= CELL_BACKGROUND && (cell) <= CELL_BACKGROUND_LAST)

/* The cells at the mouth of a lower pipe, CELL_LEFT_PIPE or CELL_RIGHT_PIPE, in both styles */
#define CELL_IS_PIPE_MOUTH(cell, pipe)                                                                      \
    (cell) == (pipe) + 2 || (cell) == (pipe) + 3 || (cell) == (pipe) + 13 || (cell) == (pipe) + 33 ||       \
        (cell) == (pipe) + 34 || (cell) == (pipe) + 35 || (cell) == (pipe) + 74 || (cell) == (pipe) + 75 || \
        (cell) == (pipe) + 85 || (cell) == (pipe) + 105 || (cell) == (pipe) + 106 || (cell) == (pipe) + 107

#define NO_CELL           0xFF /* mb_pow_lift: the block does not come from the field */
#define CELL_IS_POW(cell) ((cell) >= CELL_POW && (cell) <= CELL_POW_HIT_TWICE + 3)

#define CELL_IS_POW_RIGHT(cell)                                                             \
    ((cell) == CELL_POW + 1 || (cell) == CELL_POW + 3 || (cell) == CELL_POW_HIT_ONCE + 1 || \
     (cell) == CELL_POW_HIT_ONCE + 3 || (cell) == CELL_POW_HIT_TWICE + 1 ||                 \
     (cell) == CELL_POW_HIT_TWICE + 3)

/* The lower half of the POW block, on which nobody stands */
#define CELL_IS_POW_BOTTOM(cell)                                                              \
    (((cell) >= CELL_POW + 2 && (cell) <= CELL_POW + 3) || (cell) == CELL_POW_HIT_ONCE + 2 || \
     (cell) == CELL_POW_HIT_ONCE + 3 || (cell) == CELL_POW_HIT_TWICE + 2 ||                   \
     (cell) == CELL_POW_HIT_TWICE + 3)

/* The tilemap of the field: 64 x 64 tiles in four blocks */
#define FIELD_MAP_OFFSET      0x9000 /* in VRAM */
#define FIELD_MAP_BLOCK_RIGHT 0x800
#define FIELD_MAP_BLOCK_DOWN  0x1000

/* The byte offset of the column and of the line of a tile in the tilemap of the field, for a place in
 * pixels */
#define GET_MAP_COLUMN(column, x)            \
    {                                        \
        column = (((x) >> 3) * 2) & 0x3E;    \
        if ((x) > 255)                       \
            column |= FIELD_MAP_BLOCK_RIGHT; \
    }

#define GET_MAP_ROW(row, y)              \
    {                                    \
        row = ((y) & 0xF8) << 3;         \
        if ((y) > 255)                   \
            row |= FIELD_MAP_BLOCK_DOWN; \
    }

/* A second form of the grid with rows of 32 */
#define CELL32_COLUMNS 32

void mb_free_cell_grid(void);
u8 mb_cell_get(s16 x, s16 y);
void mb_cell32_put(u8 kind, u8 x, u8 y);
void mb_cell_set(u8 kind, s16 x, s16 y);
void mb_bg_scroll_to_regs(void);
void mb_reset_players(void);

#endif /* GUARD_MARIO_BROS_CELL_GRID_H */
