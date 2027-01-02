#ifndef GUARD_STRUCT_MAP_UNITS_H
#define GUARD_STRUCT_MAP_UNITS_H

/* Positions and sizes on the map and in battle are 24.8 fixed point pixels: pos / ONE_PIXEL are the whole
 * pixels. Speeds, scales and the like have the same 8 bits of fraction: Q8(1.0) is 0x100. A cell of the
 * map is 16 pixels wide, so pos / ONE_CELL is the number of the cell, and pos & (ONE_CELL - 1) is how far into
 * it a position is. */
#define ONE_PIXEL 0x100
#define ONE_CELL  0x1000

/* pos & ~PIXEL_FRAC_MASK are the whole pixels, still 24.8; pos & CELL_OFFSET_MASK are the whole pixels
 * from the start of the cell */
#define PIXEL_FRAC_MASK  (ONE_PIXEL - 1)
#define CELL_OFFSET_MASK (ONE_CELL - ONE_PIXEL)

/* A height or end that is not there: the floor of a cell without one, or a block without an upper end */
#define NO_HEIGHT      (-1)
#define ENDLESS_HEIGHT 0x7FFFFFFF

#endif /* GUARD_STRUCT_MAP_UNITS_H */
