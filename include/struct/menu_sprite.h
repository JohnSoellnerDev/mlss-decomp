#ifndef GUARD_STRUCT_MENU_SPRITE_H
#define GUARD_STRUCT_MENU_SPRITE_H

#include "global.h"

struct MenuSpriteBits12
{
    u8 b0 : 1;
    u8 prio : 2;
    u8 rest : 5;
} __attribute__((packed));

/* A sprite of the menu screen (the cursor and the hand). */
struct MenuSprite
{
    s16 x;
    s16 y;
    u8 filler4[0xE - 0x4];
    u16 attrE;
    u8 b0_10 : 1;
    u8 pal10 : 5;
    u8 hi10 : 2;
    u8 filler11;

    union
    {
        u8 byte; /* bit 3: animation done */
        struct MenuSpriteBits12 bits;
    } __attribute__((packed)) flags12;

    u8 filler13[0x1F - 0x13];
    u8 lo1F : 2;
    u8 b2_1F : 2;
    u8 b4_1F : 2;
    u8 b6_1F : 2;
    u8 filler20[0x29 - 0x20];
    u8 b0_29 : 1;
    u8 b1_29 : 1;
    u8 b2_29 : 3;
    u8 b5_29 : 1;
    u8 b6_29 : 2;
};

#endif // GUARD_STRUCT_MENU_SPRITE_H
