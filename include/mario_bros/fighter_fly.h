#ifndef GUARD_MARIO_BROS_FIGHTER_FLY_H
#define GUARD_MARIO_BROS_FIGHTER_FLY_H

#include "global.h"
#include "mario_bros/actor.h"

/* MbActor.state of a Fighter Fly: index into gFlyStateTable and gFlyAnimateTable */
enum MbFlyState
{
    FLY_SETUP = 0,
    FLY_WAIT_PIPE = 1,
    FLY_LEAVE_PIPE = 2,
    FLY_JUMP = 3,
    FLY_REST = 4,
    FLY_ENTER_PIPE = 5,
    FLY_KNOCKED_OVER = 6,

    FLY_ON_BACK = 7,
    FLY_TURNED_UP = 8,
    FLY_KICKED = 9,
    FLY_FALL_OUT = 10,
    FLY_TAUNT = 11,
    FLY_GONE = 12
};

#define FLY_ANGER_MAX 2

void mb_fly_set_speed(struct MbActor *actor);
void mb_fly_set_jump_speed(struct MbActor *actor);
void mb_fly_set_palette(struct MbActor *actor);
void mb_fly_bump(struct MbActor *actor, u8 cell);
void mb_fly_on_bump(struct MbActor *actor);
void mb_fly_on_pow(struct MbActor *actor);
bool mb_fly_land(struct MbActor *actor);
void mb_fly_on_last_one(struct MbActor *actor);

void mb_fly_setup(struct MbActor *actor);
void mb_fly_leave_pipe(struct MbActor *actor);
void mb_fly_jump(struct MbActor *actor);
void mb_fly_rest(struct MbActor *actor);
void mb_fly_enter_pipe(struct MbActor *actor);

void mb_fly_knocked_over(struct MbActor *actor);
void mb_fly_on_back(struct MbActor *actor);
void mb_fly_turned_up(struct MbActor *actor);
void mb_fly_kicked(struct MbActor *actor);
void mb_fly_fall_out(struct MbActor *actor);
void mb_fly_taunt(struct MbActor *actor);

void mb_fly_animate_jump(struct MbActor *actor);
void mb_fly_animate_pipe(struct MbActor *actor);
void mb_fly_animate_on_back(struct MbActor *actor);
void mb_fly_update(struct MbActor *actor);

#endif /* GUARD_MARIO_BROS_FIGHTER_FLY_H */
