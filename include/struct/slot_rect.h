#ifndef GUARD_STRUCT_SLOT_RECT_H
#define GUARD_STRUCT_SLOT_RECT_H

#include "global.h"

// One rectangle of a state block: tile column and row (1/8 units, scaled down by 3 later),
// width and height in tiles. The slots are 0x4C bytes apart.
struct SlotRect
{
    s16 x;
    s16 y;
    u8 cols;
    u8 rows;
    u8 filler6[0x4C - 0x6];
};

#endif // GUARD_STRUCT_SLOT_RECT_H
