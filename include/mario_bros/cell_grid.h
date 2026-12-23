#ifndef GUARD_MARIO_BROS_CELL_GRID_H
#define GUARD_MARIO_BROS_CELL_GRID_H

#include "global.h"

/* The playing field is wider than the screen and closed to a ring: what leaves it on one side comes back on the other. */
#define FIELD_WIDTH 272

/* gMb.scene->field.cells: a byte for every 8 x 8 pixels, 0 is air */
#define CELL_COLUMNS 64

/* A second form of the grid with rows of 32 */
#define CELL32_COLUMNS 32

void mb_free_cell_grid(void);
u8 mb_cell_get(s16 x, s16 y);
void mb_cell32_put(u8 kind, u8 x, u8 y);
void mb_cell_set(u8 kind, s16 x, s16 y);
void mb_bg_scroll_to_regs(void);
void mb_reset_players(void);

#endif /* GUARD_MARIO_BROS_CELL_GRID_H */
