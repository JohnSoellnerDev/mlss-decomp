#ifndef GUARD_STRUCT_CART_MODE_H
#define GUARD_STRUCT_CART_MODE_H

#include "global.h"

/* How the mine cart game is set up (gCartMode, minigame_start) */
struct CartMode
{
    int level      : 5; /* 0: the tutorial, 1-5, CART_LEVEL_ENDLESS: all levels in a row */
    u8 bg2On       : 1; /* BG2 shows the darkness */
    s32 lightMoves : 1;
    s8 shade       : 3; /* 1: evenly dark (alpha), above: darker away from the middle line */
    s32 alpha      : 5;
    u8 keepBlend   : 1;
};

#define CART_LEVEL_ENDLESS 6

extern struct CartMode gCartMode;

#endif /* GUARD_STRUCT_CART_MODE_H */
