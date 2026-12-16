#ifndef GUARD_STRUCT_STATUS_SPRITE_H
#define GUARD_STRUCT_STATUS_SPRITE_H

#include "global.h"

/* A sprite of the status screen (create_obj_de4). */
struct StatusSprite
{
    s16 x;
    s16 y;
    u8 filler4[0xE - 0x4];
    u16 attrE;
    u8 filler10;
    u8 lo11 : 2;
    u8 blend11 : 2;
    u8 hi11 : 4;
    u8 b0_12 : 1;
    u8 mode12 : 2;
    u8 done12 : 1; /* its animation reached the end */
    u8 b4_12 : 1;
    u8 hidden12 : 1;
    u8 hi12 : 2;
    u8 lo13 : 2;
    u8 hi13 : 6;
    u16 shift14;
    u8 filler16[0x1F - 0x16];
    u8 prio : 2;
    u8 rest : 6;
    u8 filler20;
    u8 anim21; /* the record it shows */
    u8 filler22[0x2C - 0x22];
    s16 unk2C;
};

#endif // GUARD_STRUCT_STATUS_SPRITE_H
