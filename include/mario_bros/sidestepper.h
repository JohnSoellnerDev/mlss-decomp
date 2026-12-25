#ifndef GUARD_MARIO_BROS_SIDESTEPPER_H
#define GUARD_MARIO_BROS_SIDESTEPPER_H

#include "global.h"
#include "mario_bros/actor.h"

/* MbActor.state of a Sidestepper: index into gSidestepperStateTable and gSidestepperAnimateTable */
enum MbSidestepperState
{
    SIDESTEPPER_SETUP = 0,
    SIDESTEPPER_WAIT_PIPE = 1,
    SIDESTEPPER_LEAVE_PIPE = 2,
    SIDESTEPPER_WALK = 3,
    SIDESTEPPER_ENTER_PIPE = 4,

    SIDESTEPPER_KNOCKED_OVER = 5,
    SIDESTEPPER_ON_BACK = 6,
    SIDESTEPPER_HOP = 7, /* hit from below without falling over */
    SIDESTEPPER_TURN = 8,
    SIDESTEPPER_KICKED = 9,
    SIDESTEPPER_FALL_OUT = 10,
    SIDESTEPPER_TAUNT = 11,
    SIDESTEPPER_GONE = 12
};

#define SIDESTEPPER_ANGER_MAX 2

/* by anger, one more after the first hit; to the left and to the right */
extern const s32 gSidestepperSpeed[4][2];
extern const u8 gSidestepperPalettes[]; /* by anger */

/* A turn has four pictures. */
extern const u16 gSidestepperTurnTiles[4];
extern const u8 gSidestepperTurnFlip[4];
extern const u16 gSidestepperTurnTiles2[4]; /* the same again, not used */
extern const u8 gSidestepperTurnFlip2[4];

/* By MbSidestepperWork.angry */
extern const u16 gSidestepperStandTiles[2];
extern const u16 gSidestepperLaughTiles[2];
extern const u16 gSidestepperStandTiles2[2];
extern const u16 gSidestepperWalkTiles[2][3];

extern const u8 gSidestepperWalkFrames[3]; /* by anger */
extern const u8 gSidestepperKickFrames[];  /* on its back it kicks faster and faster */
extern MbActorFn *const gSidestepperStateTable[13];
extern MbActorFn *const gSidestepperAnimateTable[13];

void mb_sidestepper_set_speed(struct MbActor *actor);
void mb_sidestepper_set_palette(struct MbActor *actor);
void mb_sidestepper_bump(struct MbActor *actor, u8 cell);
void mb_sidestepper_on_bump(struct MbActor *actor);
void mb_sidestepper_on_pow(struct MbActor *actor);
void mb_sidestepper_land(struct MbActor *actor);
void mb_sidestepper_on_last_one(struct MbActor *actor);

void mb_sidestepper_setup(struct MbActor *actor);
void mb_sidestepper_leave_pipe(struct MbActor *actor);
void mb_sidestepper_walk(struct MbActor *actor);
void mb_sidestepper_enter_pipe(struct MbActor *actor);

void mb_sidestepper_knocked_over(struct MbActor *actor);
void mb_sidestepper_on_back(struct MbActor *actor);
void mb_sidestepper_hop(struct MbActor *actor);
void mb_sidestepper_turn(struct MbActor *actor);
void mb_sidestepper_kicked(struct MbActor *actor);
void mb_sidestepper_fall_out(struct MbActor *actor);

void mb_sidestepper_taunt(struct MbActor *actor);
void mb_sidestepper_animate_walk(struct MbActor *actor);
void mb_sidestepper_animate_on_back(struct MbActor *actor);
void mb_sidestepper_animate_turn(struct MbActor *actor);
void mb_sidestepper_update(struct MbActor *actor);

#endif /* GUARD_MARIO_BROS_SIDESTEPPER_H */
