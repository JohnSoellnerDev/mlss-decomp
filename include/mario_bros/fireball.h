#ifndef GUARD_MARIO_BROS_FIREBALL_H
#define GUARD_MARIO_BROS_FIREBALL_H

#include "global.h"
#include "mario_bros/actor.h"

/* MbActor.tile of a new fireball, later in its work block */
enum MbFireballKind
{
    FIREBALL_RED = 0,  /* bounces between the floors */
    FIREBALL_GREEN = 1 /* flies across the field at the height of a player */
};

/* MbActor.state of a fireball: index into gFireballStateTable and gFireballAnimateTable */
enum MbFireballState
{
    FIREBALL_SETUP = 0,
    FIREBALL_APPEAR = 1, /* flickers and cannot hurt anybody yet */
    FIREBALL_FLY = 2,
    FIREBALL_VANISH = 3,
    FIREBALL_PUT_OUT = 4,
    FIREBALL_GONE = 5
};

#define FIREBALL_FRAMES 12 /* 1 to 4: burning, the others: smaller and smaller */

extern const u8 gFireballVanishFrames[FIREBALL_FRAMES];
extern const s32 gFireballStartX[2][2]; /* by enum MbFireballKind; to the left and to the right */
extern const s32 gGreenFireballVx[2];
extern const s32 gRedFireballVx[2][2]; /* slow and fast */
extern const s32 gRedFireballVy[2];
extern const u16 gFireballTiles[FIREBALL_FRAMES];
extern const u16 gFireballFlips[8];
extern MbActorFn *const gFireballStateTable[6];
extern MbActorFn *const gFireballAnimateTable[6];

void mb_fireball_set_speed(struct MbActor *actor);
void mb_fireball_on_pow(struct MbActor *actor);
void mb_fireball_on_bump(struct MbActor *actor);
void mb_fireball_bounce(struct MbActor *actor);
void mb_fireball_check_bump(struct MbActor *actor);
void mb_fireball_schedule_next(struct MbActor *actor);

void mb_fireball_setup(struct MbActor *actor);
void mb_fireball_appear(struct MbActor *actor);
void mb_fireball_fly(struct MbActor *actor);
void mb_fireball_vanish(struct MbActor *actor);
void mb_fireball_die(struct MbActor *actor);
void mb_fireball_animate_fly(struct MbActor *actor);
void mb_fireball_draw(struct MbActor *actor);
void mb_fireball_update(struct MbActor *actor);

bool mb_fireball_spawn_at(u8 kind, struct MbPlayer *player);

#endif /* GUARD_MARIO_BROS_FIREBALL_H */
