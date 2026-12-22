#ifndef GUARD_STRUCT_GAME_MODE_H
#define GUARD_STRUCT_GAME_MODE_H

#include "global.h"

/* How the light game is set up (gGameMode, scene_setup) */
struct GameMode
{
    s32 level : 5; /* 1-6 (scene_setup) */
    u8 bg2On : 1; /* BG2 shows the darkness */
    s32 lightMoves : 1;
    s8 shade : 3; /* 1: evenly dark (alpha), above: darker away from the middle line */
    s32 alpha : 5;
    u8 keepBlend : 1;
};

/* The level, for the functions that test the byte */
#define GAME_LEVEL (*(u8 *)&gGameMode & 0x1F)

#endif // GUARD_STRUCT_GAME_MODE_H
