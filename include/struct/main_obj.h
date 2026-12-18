#ifndef GUARD_STRUCT_MAIN_OBJ_H
#define GUARD_STRUCT_MAIN_OBJ_H

#include "global.h"

struct MainObj
{
    u8 filler0[0xC - 0x0];
    s32 x; /* 8.8 fixed point; the sprite's posX is whole pixels */
    s32 y; /* 8.8 fixed point; the sprite's posY is whole pixels */
    u8 filler14[0x20F - 0x14];
    u8 flags20F; /* bit 1: the sprite follows x and y */
    u8 filler210[0x214 - 0x210];
    u32 unk214_0 : 13;
    u32 unk214_13 : 4;
    u32 unk214_17 : 15;
    u8 filler218[0x23D - 0x218];
    u8 unk23D;
    u8 filler23E[0x294 - 0x23E];
    struct SpriteObj *sprite;
};

#endif // GUARD_STRUCT_MAIN_OBJ_H
