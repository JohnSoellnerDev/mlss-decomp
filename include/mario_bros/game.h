#ifndef GUARD_MARIO_BROS_GAME_H
#define GUARD_MARIO_BROS_GAME_H

#include "global.h"

struct MbSprite;
struct MbRoller;

/* The running game (gMb.game): score, lives and the routines that differ between the kinds of game */
struct MbGame
{
    /* 00 */ u32 scores[4];
    /* 10 */ u32 bonusScores[4];
    /* 20 */ u16 timer;
    /* 22 */ u16 song;
    /* 24 */ u16 unk24;
    /* 26 */ u16 burstCount; /* bursting effects that are still there */
    /* 28 */ u8 unk28_0 : 4;
    /* 28 */ u8 frozen : 1; /* the playing field stands still */
    /* 28 */ u8 redrawPanel : 1;
    /* 28 */ u8 unk28_6 : 2;
    /* 29 */ u8 unk29;
    /* 2A */ u8 running;
    /* 2B */ u8 unk2B;
    /* 2C */ u8 sceneNumber;
    /* 2D */ u8 rowCounts[4];
    /* 31 */ u8 unk31;
    /* 32 */ u8 unk32;
    /* 33 */ u8 unk33;
    /* 34 */ u8 unk34;
    /* 35 */ u8 unk35;
    /* 36 */ u8 unk36;
    /* 37 */ u8 unk37;
    /* 38 */ u8 unk38;
    /* 39 */ u8 playerMax : 2; /* number of players - 1 */
    /* 39 */ u8 unk39_2 : 2;
    /* 39 */ u8 rowBits : 4;
    /* 3A */ u8 unk3A;
    /* 3B */ u8 unk3B;
    /* 3C */ u8 unk3C;
    /* 3D */ u8 unk3D_0 : 4;
    /* 3D */ u8 unk3D_4 : 4;
    /* 3E */ u8 unk3E[4];
    /* 42 */ u8 unk42;
    /* 43 */ u8 tensCounts[4];
    /* 47 */ u8 unk47;
    /* 48 */ u8 unk48;
    /* 49 */ u8 unk49;
    /* 4A */ u8 unk4A;
    /* 4B */ u8 unk4B;
    /* 4C */ u8 unk4C;
    /* 50 */ u32 unk50;
    /* 54 */ struct MbRoller *roller;
    /* 58 */ void (*moveActor)(void);
    /* 5C */ u8 (*tileKindAt)(s32 x, s32 y);
    /* 60 */ void (*unk60)(void);
    /* 64 */ void (*drawSprite)(struct MbSprite *sprite);
    /* 68 */ void (*drawPlayers)(void);
};

#endif /* GUARD_MARIO_BROS_GAME_H */
