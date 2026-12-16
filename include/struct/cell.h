#ifndef GUARD_STRUCT_CELL_H
#define GUARD_STRUCT_CELL_H

#include "global.h"

/* The enemy's animated sprite, stepped by sprite_step_e6a0. */
struct Cell
{
    u8 filler0[0x4 - 0x0];
    s16 scaleX4; /* 8.8 sprite scale, 0x100 = normal */
    s16 scaleY6;
    u8 filler8[0x11 - 0x8];
    u8 flip; /* bit 6: mirrored horizontally, bit 7: vertically */
    u8 unk12; /* bits 1-2: at the end, 0 loop, 1 hold the last frame, 2 stop; bit 3: end reached */
    u8 filler13[0x20 - 0x13];
    s8 unk20; /* animation speed per step (sign: direction) */
    u8 unk21; /* record loaded (obj_load_record) */
    u8 filler22;
    u8 unk23; /* current frame of the animation */
    u8 filler24[0x2A - 0x24];
    s16 unk2A; /* time left on the current frame */
    s16 unk2C; /* time since the animation started */
};

#endif // GUARD_STRUCT_CELL_H
