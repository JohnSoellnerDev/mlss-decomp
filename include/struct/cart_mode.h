#ifndef GUARD_STRUCT_CART_MODE_H
#define GUARD_STRUCT_CART_MODE_H

#include "global.h"

/* How the light game is set up (gCartMode, minigame_start) */
struct CartMode
{
    s32 level : 5; /* 1-6 (minigame_start) */
    u8 bg2On : 1; /* BG2 shows the darkness */
    s32 lightMoves : 1;
    s8 shade : 3; /* 1: evenly dark (alpha), above: darker away from the middle line */
    s32 alpha : 5;
    u8 keepBlend : 1;
};

/* The level, for the functions that test the byte */
#define CART_LEVEL (*(u8 *)&gCartMode & 0x1F)

#endif // GUARD_STRUCT_CART_MODE_H
