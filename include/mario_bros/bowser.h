#ifndef GUARD_MARIO_BROS_BOWSER_H
#define GUARD_MARIO_BROS_BOWSER_H

#include "global.h"
#include "mario_bros/actor.h"

/* MbActor.state of Bowser: index into gBowserStateTable */
enum MbBowserState
{
    BOWSER_SETUP = 0,
    BOWSER_WALK = 1,
    BOWSER_THROWN = 2, /* a hit from below or the POW block has thrown him up */
    BOWSER_REST = 3,
    BOWSER_BREATHE_FIRE = 4, /* at both ends of his way */
    BOWSER_KICKED = 5        /* a player with a star has run into him */
};

/* MbActor.state of his flame: index into gFlameStateTable */
enum MbFlameState
{
    FLAME_SETUP = 0,
    FLAME_BURN = 1
};

/* MbActor.tile of Bowser: index into gBowserFrames */
enum MbBowserFrame
{
    BOWSER_FRAME_NONE = 0,
    BOWSER_FRAME_WALK = 1,   /* to 4, and four more for the way to the right */
    BOWSER_FRAME_THROWN = 9, /* and one more for the right side */
    BOWSER_FRAME_COUNT = 11
};

/* MbActor.tile of the flame: index into gFlameFrames and gFlameBoxes. 0 is empty. */
#define FLAME_FRAMES 14 /* for each direction */

/* A sprite of a large actor, relative to its position */
struct MbSpritePart
{
    u8 end   : 3; /* SPRITE_PART_END after the last one */
    u8 hFlip : 1;
    u8 size  : 2;
    u8 shape : 2;
    u8 y;
    s8 x;
    u16 tile;
    u16 unused6;
};

#define SPRITE_PART_END 7

extern const s32 gBowserVx[2]; /* to the left and to the right */
extern const u16 gBowserStepTimes[4];
extern const struct MbSpritePart *const gBowserFrames[BOWSER_FRAME_COUNT];
extern MbActorFn *const gBowserStateTable[6];
extern MbActorFn *const gBowserAnimTable[6]; /* enum MbBowserState */
extern const struct MbSpritePart *const gFlameFrames[2 * FLAME_FRAMES + 1];
extern const u8 gFlameBoxes[2 * FLAME_FRAMES + 1][4]; /* boxX, boxW, boxY, boxH */
extern MbActorFn *const gFlameStateTable[2];

void mb_bowser_set_speed(struct MbActor *actor);
void mb_bowser_hop(struct MbActor *actor, u8 cell);
void mb_bowser_on_bump(struct MbActor *actor);
void mb_bowser_on_pow(struct MbActor *actor);
void mb_bowser_land(struct MbActor *actor);

void mb_bowser_setup(struct MbActor *actor);
void mb_bowser_walk(struct MbActor *actor);
void mb_bowser_thrown(struct MbActor *actor);
void mb_bowser_rest(struct MbActor *actor);

void mb_bowser_breathe_fire(struct MbActor *actor);
void mb_bowser_kicked(struct MbActor *actor);
void mb_bowser_animate_walk(struct MbActor *actor);
void mb_bowser_animate_kicked(struct MbActor *actor);
void mb_bowser_draw(struct MbActor *actor);
void mb_bowser_update(struct MbActor *actor);

void mb_flame_setup(struct MbActor *actor);
void mb_flame_burn(struct MbActor *actor);
void mb_flame_draw(struct MbActor *actor);
void mb_flame_update(struct MbActor *actor);

#endif /* GUARD_MARIO_BROS_BOWSER_H */
