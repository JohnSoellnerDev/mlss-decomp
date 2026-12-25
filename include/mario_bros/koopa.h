#ifndef GUARD_MARIO_BROS_KOOPA_H
#define GUARD_MARIO_BROS_KOOPA_H

#include "global.h"
#include "mario_bros/actor.h"

/* MbActor.state of a Koopa: index into gKoopaStateTable and gKoopaAnimateTable */
enum MbKoopaState
{
    KOOPA_SETUP = 0,
    KOOPA_WAIT_PIPE = 1,
    KOOPA_LEAVE_PIPE = 2,
    KOOPA_WALK = 3,
    KOOPA_ENTER_PIPE = 4,
    KOOPA_TURN = 5,
    KOOPA_TAUNT = 6,
    KOOPA_GONE = 7
};

#define KOOPA_ANGER_MAX 3

/* By MbActor.anger */
extern const s32 gKoopaSpeed[KOOPA_ANGER_MAX + 1][2]; /* to the left and to the right */
extern const u8 gKoopaPalettes[KOOPA_ANGER_MAX + 1];
extern const u8 gKoopaWalkFrames[];

extern const u16 gKoopaWalkTiles[3];
extern MbActorFn *const gKoopaStateTable[8];
extern MbActorFn *const gKoopaAnimateTable[8];

void mb_koopa_stop(struct MbActor *actor);
void mb_koopa_set_speed(struct MbActor *actor);
void mb_koopa_set_palette(struct MbActor *actor);
void mb_koopa_to_shell(struct MbActor *actor);
void mb_koopa_bump(struct MbActor *actor, u8 cell);
void mb_koopa_on_bump(struct MbActor *actor);
void mb_koopa_on_pow(struct MbActor *actor);
void mb_koopa_on_last_one(struct MbActor *actor);

void mb_koopa_land(struct MbActor *actor);
void mb_koopa_setup(struct MbActor *actor);
void mb_koopa_leave_pipe(struct MbActor *actor);
void mb_koopa_walk(struct MbActor *actor);
void mb_koopa_enter_pipe(struct MbActor *actor);

void mb_koopa_turn(struct MbActor *actor);
void mb_koopa_taunt(struct MbActor *actor);
void mb_koopa_animate_walk(struct MbActor *actor);
void mb_koopa_update(struct MbActor *actor);

#endif /* GUARD_MARIO_BROS_KOOPA_H */
