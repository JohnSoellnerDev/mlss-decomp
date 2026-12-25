#ifndef GUARD_STRUCT_MAP_UNITS_H
#define GUARD_STRUCT_MAP_UNITS_H

/* A number with a fraction as 24.8 fixed point */
#define FIXED(n) ((s32)((n) * 0x100))

/* Positions and sizes on the map and in battle are 24.8 fixed point pixels. A cell of the map is 16 pixels
 * wide, so the number of the cell a position is in are the bits above the lowest 12. */
#define ONE_PIXEL 0x100
#define ONE_CELL  0x1000

#define PIXELS(n)      ((n) * ONE_PIXEL)
#define CELLS(n)       ((n) * ONE_CELL)
#define TO_PIXELS(pos) ((pos) / ONE_PIXEL)
#define TO_CELL(pos)   ((pos) / ONE_CELL)

#define WHOLE_PIXELS(pos)      ((pos) & ~0xFF)
#define PIXELS_ROUNDED_UP(pos) (((pos) + (ONE_PIXEL - 1)) & -ONE_PIXEL)

/* How far into its cell a position is, in whole pixels */
#define IN_CELL(pos) ((pos) & 0xF00)

/* The same with the part of the pixel */
#define CELL_REST(pos) ((pos) & (ONE_CELL - 1))

/* Whole pixels of cells, and the pixel in the middle of a cell */
#define CELL_PIXELS(n) ((n) * 16)
#define CELL_MIDDLE(n) ((n) * 16 + 8)

/* A height or end that is not there: the floor of a cell without one, or a block without an upper end */
#define NO_HEIGHT      (-1)
#define ENDLESS_HEIGHT 0x7FFFFFFF

/* The heading (0-0xFF, clockwise from the back of the map) of one of the eight directions */
#define DIR8_HEADING(dir) ((dir) << 5)

/* A speed in one byte, as scripts and the parameters of the enemies have it: whole pixels a frame, or with
 * bit 6 sixteenths of one. SPEED_BYTE_16THS gives it in sixteenths, SPEED_BYTE as a 24.8 number. */
#define SPEED_BYTE_16THS(byte) (((byte) & 0x40) ? ((byte) & 0xF) : (byte) << 4)
#define SPEED_BYTE(byte)       (((byte) & 0x40) ? ((byte) & 0xF) << 4 : (byte) << 8)

#endif /* GUARD_STRUCT_MAP_UNITS_H */
