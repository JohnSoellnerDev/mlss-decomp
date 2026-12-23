#ifndef GUARD_MARIO_BROS_ACTOR_H
#define GUARD_MARIO_BROS_ACTOR_H

#include "global.h"

struct MbActor;
struct MbPlayer;

typedef void MbActorFn(struct MbActor *actor);

/* The variables that only one kind of actor needs, a heap block of its own */
struct MbActorWork
{
    /* 00 */ union
    {
        u8 kind;
        struct MbPlayer *player;
    } u;

    /* 04 */ u32 unk4;
    /* 08 */ u32 unk8;
    /* 0C */ u16 unkC;
    /* 10 */ u16 unk10;
};

/* An enemy, a coin or another thing that moves over the playing field (gMb.actors) */
struct MbActor
{
    /* 00 */ u16 kind; /* the same as in gMb.actorKinds */
    /* 02 */ u16 index; /* into gMb.actors */
    /* 04 */ u8 state;
    /* 05 */ u8 unk5;
    /* 06 */ u16 tile;
    /* 08 */ u8 flags8;
    /* 09 */ u8 flags9;
    /* 0A */ u8 flagsA;
    /* 0B */ u8 frameTimer;
    /* 0C */ u8 frame;
    /* 10 */ s32 x; /* 24.8 */
    /* 14 */ s32 y;
    /* 18 */ s32 vx;
    /* 1C */ s32 vy;
    /* 20 */ u8 boxX; /* its touch box: the middle relative to the position and the half size */
    /* 21 */ u8 boxY;
    /* 22 */ u8 boxW;
    /* 23 */ u8 boxH;
    /* 24 */ u16 timer;
    /* 26 */ u8 counter;
    /* 27 */ u8 nextState;
    /* 28 */ u8 unk28;
    /* 29 */ s8 unk29;
    /* 2C */ MbActorFn *update;
    /* 30 */ MbActorFn *onHit;
    /* 34 */ MbActorFn *onTick;
    /* 38 */ struct MbActorWork *work;
};

#endif /* GUARD_MARIO_BROS_ACTOR_H */
