#ifndef GUARD_MARIO_BROS_FREEZIE_H
#define GUARD_MARIO_BROS_FREEZIE_H

#include "global.h"
#include "mario_bros/actor.h"

/* MbActor.state of a Freezie: index into gFreezieStateTable and gFreezieAnimateTable */
enum MbFreezieState
{
    FREEZIE_SETUP = 0,
    FREEZIE_WAIT_PIPE = 1,
    FREEZIE_LEAVE_PIPE = 2,
    FREEZIE_WALK = 3,
    FREEZIE_ENTER_PIPE = 4,

    FREEZIE_BURST = 5,
    FREEZIE_STOP = 6, /* in the middle of a floor that is not frozen yet */
    FREEZIE_MELT = 7, /* the floor turns to ice */
    FREEZIE_TAUNT = 8,
    FREEZIE_GONE = 9
};

/* MbField.frozenFloors: the floor in the middle, the two below it and the two above it */
#define FREEZIE_FLOORS    5
#define ALL_FLOORS_FROZEN ((1 << FREEZIE_FLOORS) - 1)

/* One sprite of the picture */
#define FREEZIE_PARTS_END 0xFF

struct MbFreeziePart
{
    u8 size; /* square: 0 to 3, or FREEZIE_PARTS_END */
    u8 y;
    s8 x;
    u16 tile;
};

struct MbFreezieSpeed
{
    s32 vx[2]; /* to the left and to the right */
};

extern const struct MbFreezieSpeed gFreezieSpeed;
extern const u8 gFreezieBurstFrames[6];                        /* for every picture from the third one on */
extern const struct MbFreeziePart *const gFreeziePartLists[9]; /* by MbActor.frame */
extern MbActorFn *const gFreezieStateTable[10];
extern MbActorFn *const gFreezieAnimateTable[10];

void mb_freezie_set_speed(struct MbActor *actor);
void mb_freezie_shatter(struct MbActor *actor);
void mb_freezie_on_bump(struct MbActor *actor);
void mb_freezie_on_pow(struct MbActor *actor);
void mb_freezie_land(struct MbActor *actor);
bool mb_freezie_find_floor(s16 x, s16 y, struct MbActor *actor, u8 floor);

void mb_freezie_setup(struct MbActor *actor);
void mb_freezie_leave_pipe(struct MbActor *actor);
void mb_freezie_walk(struct MbActor *actor);
void mb_freezie_enter_pipe(struct MbActor *actor);
void mb_freezie_burst(struct MbActor *actor);
void mb_freezie_stop(struct MbActor *actor);
void mb_freezie_freeze_floor(struct MbActor *actor);
void mb_freezie_taunt(struct MbActor *actor);

void mb_freezie_animate_walk(struct MbActor *actor);
void mb_freezie_animate_burst(struct MbActor *actor);
void mb_freezie_animate_melt(struct MbActor *actor);
void mb_freezie_draw(struct MbActor *actor);
void mb_freezie_update(struct MbActor *actor);

#endif /* GUARD_MARIO_BROS_FREEZIE_H */
