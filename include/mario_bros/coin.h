#ifndef GUARD_MARIO_BROS_COIN_H
#define GUARD_MARIO_BROS_COIN_H

#include "global.h"
#include "mario_bros/actor.h"

struct MbPlayer;

/* MbActor.state of a coin: index into gCoinStateTable */
enum MbCoinState
{
    COIN_SETUP = 0,
    COIN_WAIT_PIPE = 1,
    COIN_LEAVE_PIPE = 2,
    COIN_ROLL = 3,
    COIN_ENTER_PIPE = 4,
    COIN_TAKEN = 5,
    COIN_FALL = 6
};

/* MbActor.tile of a coin: index + 1 into gCoinPictures. The first five are the coin that turns. */
#define COIN_PICTURE_TAKEN  6
#define COIN_PICTURE_EMPTY  10
#define COIN_PICTURE_NUMBER 11 /* battle: how many coins the player has now */

struct MbCoinPicture
{
    s16 x; /* relative to the position, 24.8 */
    u16 tile;
    u32 palette : 4;
    u32 shape   : 2;
    u32 size    : 2;
};

struct MbCoinSpeeds
{
    s32 vx[2]; /* to the left, to the right */
};

extern const struct MbCoinSpeeds gCoinSpeed;
extern const u8 gCoinTakenFrames[6]; /* how long the pictures from COIN_PICTURE_TAKEN stay */
extern const struct MbCoinPicture gCoinPictures[15];
extern MbActorFn *const gCoinStateTable[7];
extern MbActorFn *const gCoinAnimationTable[7]; /* also for every MbCoinState */

void mb_coin_set_speed(struct MbActor *actor);
void mb_coin_call_freezie(void);
void mb_coin_on_bump(struct MbActor *actor);
void mb_coin_take(struct MbActor *actor);

void mb_coin_land(struct MbActor *actor);
void mb_coin_setup(struct MbActor *actor);
void mb_coin_leave_pipe(struct MbActor *actor);
void mb_coin_roll(struct MbActor *actor);
void mb_coin_enter_pipe(struct MbActor *actor);
void mb_coin_fall(struct MbActor *actor);
void mb_coin_taken(struct MbActor *actor);

void mb_coin_animate(struct MbActor *actor);
void mb_coin_draw(struct MbActor *actor);
void mb_coin_update(struct MbActor *actor);

void mb_coin_spawn(s32 x, s32 y, u8 toRight);
void mb_coin_spawn_taken(s32 x, s32 y, struct MbPlayer *player);

#endif /* GUARD_MARIO_BROS_COIN_H */
