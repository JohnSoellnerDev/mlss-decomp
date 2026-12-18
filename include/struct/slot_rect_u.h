#ifndef GUARD_STRUCT_SLOT_RECT_U_H
#define GUARD_STRUCT_SLOT_RECT_U_H

#include "global.h"

struct SlotRectU
{
    u16 x;
    u16 y;
    u8 cols;
    u8 rows;
    u8 filler6[0x8 - 0x6];
    u16 mode; /* low 3 bits: how slot_tile_upload_draw_obj_tiles fills the tiles */
    u8 fillerA[0x4C - 0xA];
};

#endif // GUARD_STRUCT_SLOT_RECT_U_H
