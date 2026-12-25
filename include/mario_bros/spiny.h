#ifndef GUARD_MARIO_BROS_SPINY_H
#define GUARD_MARIO_BROS_SPINY_H

#include "global.h"
#include "mario_bros/actor.h"

/* MbActor.state of a Spiny: index into gSpinyStateTable and gSpinyAnimateTable */
enum MbSpinyState
{
    SPINY_SETUP = 0,
    SPINY_WAIT_PIPE = 1,
    SPINY_LEAVE_PIPE = 2,
    SPINY_WALK = 3,
    SPINY_ENTER_PIPE = 4,

    SPINY_KNOCKED_OVER = 5,
    SPINY_ON_BACK = 6,
    SPINY_HOP = 7, /* turned on its feet again by a hit from below */
    SPINY_TURN = 8,
    SPINY_KICKED = 9,
    SPINY_FALL_OUT = 10,
    SPINY_TAUNT = 11,
    SPINY_GONE = 12
};

#define SPINY_ANGER_MAX 3

/* By MbActor.anger */
extern const s32 gSpinySpeed[SPINY_ANGER_MAX + 1][2]; /* to the left and to the right */
extern const u8 gSpinyPalettes[SPINY_ANGER_MAX + 1];
extern const u8 gSpinyWalkFrames[SPINY_ANGER_MAX + 1];

extern const u16 gSpinyWalkTiles[3];
extern const u8 gSpinyKickFrames[]; /* on its back it kicks faster and faster */
extern const u16 gSpinyTurnTiles[4];
extern MbActorFn *const gSpinyStateTable[13];
extern MbActorFn *const gSpinyAnimateTable[13];

void mb_spiny_set_speed(struct MbActor *actor);
void mb_spiny_set_palette(struct MbActor *actor);
void mb_spiny_bump(struct MbActor *actor, u8 cell);
void mb_spiny_on_bump(struct MbActor *actor);
void mb_spiny_on_pow(struct MbActor *actor);
void mb_spiny_land(struct MbActor *actor);
void mb_spiny_on_last_one(struct MbActor *actor);

void mb_spiny_setup(struct MbActor *actor);
void mb_spiny_leave_pipe(struct MbActor *actor);
void mb_spiny_walk(struct MbActor *actor);
void mb_spiny_enter_pipe(struct MbActor *actor);

void mb_spiny_knocked_over(struct MbActor *actor);
void mb_spiny_on_back(struct MbActor *actor);
void mb_spiny_hop(struct MbActor *actor);
void mb_spiny_turn(struct MbActor *actor);
void mb_spiny_kicked(struct MbActor *actor);
void mb_spiny_fall_out(struct MbActor *actor);
void mb_spiny_taunt(struct MbActor *actor);

void mb_spiny_animate_walk(struct MbActor *actor);
void mb_spiny_animate_on_back(struct MbActor *actor);
void mb_spiny_animate_turn(struct MbActor *actor);
void mb_spiny_update(struct MbActor *actor);

#endif /* GUARD_MARIO_BROS_SPINY_H */
