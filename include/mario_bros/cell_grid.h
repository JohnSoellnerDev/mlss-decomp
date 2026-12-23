#ifndef GUARD_MARIO_BROS_CELL_GRID_H
#define GUARD_MARIO_BROS_CELL_GRID_H

#include "global.h"

/* The playing field is wider than the screen and closed to a ring: what leaves it on one side comes back on the other. */
#define FIELD_WIDTH 272

/* gMb.scene->field.cells: a byte for every 8 x 8 pixels, 0 is air */
#define CELL_COLUMNS 64

enum MbCell
{
    CELL_AIR = 0,
    CELL_BUMP_LEFT = 0x17, /* a floor that is pushed up by a hit from below: two cells each */
    CELL_BUMP_MIDDLE = 0x19,
    CELL_BUMP_RIGHT = 0x1B,
    CELL_BACKGROUND = 0x1D, /* to 0xAC: pipes and pictures, not solid */
    CELL_BACKGROUND_LAST = 0xAC,
    CELL_POW = 0xAD, /* the POW block: two cells for the upper half and two for the lower half */
    CELL_POW_HIT_ONCE = 0xB1,
    CELL_POW_HIT_TWICE = 0xB5,
    CELL_SOLID_LAST = 0xBE
};

#define CELL_IS_BUMP(cell) ((cell) >= CELL_BUMP_LEFT && (cell) <= CELL_BUMP_RIGHT + 1)
#define CELL_IS_BACKGROUND(cell) ((cell) >= CELL_BACKGROUND && (cell) <= CELL_BACKGROUND_LAST)
#define CELL_IS_POW(cell) ((cell) >= CELL_POW && (cell) <= CELL_POW_HIT_TWICE + 3)
/* The lower half of the POW block, on which nobody stands */
#define CELL_IS_POW_BOTTOM(cell)                                                              \
    (((cell) >= CELL_POW + 2 && (cell) <= CELL_POW + 3) || (cell) == CELL_POW_HIT_ONCE + 2 || \
     (cell) == CELL_POW_HIT_ONCE + 3 || (cell) == CELL_POW_HIT_TWICE + 2 ||                   \
     (cell) == CELL_POW_HIT_TWICE + 3)
/* For a cell that is neither air nor background: does it carry somebody? */
#define CELL_CARRIES(cell) (CELL_IS_POW(cell) ? !CELL_IS_POW_BOTTOM(cell) : (cell) <= CELL_SOLID_LAST)

/* A second form of the grid with rows of 32 */
#define CELL32_COLUMNS 32

void mb_free_cell_grid(void);
u8 mb_cell_get(s16 x, s16 y);
void mb_cell32_put(u8 kind, u8 x, u8 y);
void mb_cell_set(u8 kind, s16 x, s16 y);
void mb_bg_scroll_to_regs(void);
void mb_reset_players(void);

#endif /* GUARD_MARIO_BROS_CELL_GRID_H */
