#ifndef GUARD_MARIO_BROS_ICICLE_H
#define GUARD_MARIO_BROS_ICICLE_H

#include "global.h"
#include "mario_bros/actor.h"

/* MbActor.state of an icicle: index into gIcicleHandlers */
enum MbIcicleState
{
    ICICLE_START = 0,
    ICICLE_GROW = 1,
    ICICLE_FALL = 2,
    ICICLE_BREAK = 3,
    ICICLE_CRUMBLE = 4,
    ICICLE_REST = 5
};

/* MbActor.frame of an icicle */
enum MbIciclePicture
{
    ICICLE_HIDDEN = 0,
    ICICLE_TIP = 1,
    ICICLE_SMALL = 2, /* a player who touches it breaks it off */
    ICICLE_LONG = 3,
    ICICLE_LOOSE = 4,
    ICICLE_FALLS_1 = 5,
    ICICLE_FALLS_2 = 6,
    ICICLE_PIECES = 7,
    ICICLE_SPLINTERS = 8
};

/* A sprite of an icicle */
struct MbIcicleSprite
{
    /* 00 */ u8 end   : 3; /* 7: the list ends here */
    /* 00 */ u8 hFlip : 1;
    /* 00 */ u8 shape : 2;
    /* 00 */ u8 size  : 2;
    /* 01 */ u8 y;
    /* 02 */ s8 x;
    /* 04 */ u16 tile;
};

extern const u8 gIcicleGrowFrames[6];                        /* how long the pictures of ICICLE_GROW stay */
extern const struct MbIcicleSprite *const gIcicleSprites[9]; /* enum MbIciclePicture */
extern MbActorFn *const gIcicleHandlers[6];                  /* enum MbIcicleState */
extern const u8 gIcicleX[8];                                 /* the places below the upper pipes, pixels */
extern const u16 gIcicleY[8];
extern const u8 gIciclePlaces[32]; /* in which order they are used */

void mb_icicle_rest(struct MbActor *actor);
void mb_icicle_start(struct MbActor *actor);
void mb_icicle_grow(struct MbActor *actor);
void mb_icicle_fall(struct MbActor *actor);
void mb_icicle_break(struct MbActor *actor);
void mb_icicle_crumble(struct MbActor *actor);
void mb_icicle_draw(struct MbActor *actor);
void mb_icicle_update(struct MbActor *actor);

#endif /* GUARD_MARIO_BROS_ICICLE_H */
