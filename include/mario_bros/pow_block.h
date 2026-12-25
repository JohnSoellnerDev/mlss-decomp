#ifndef GUARD_MARIO_BROS_POW_BLOCK_H
#define GUARD_MARIO_BROS_POW_BLOCK_H

#include "global.h"
#include "mario_bros/actor.h"

struct MbPlayer;

/* MbActor.state of a POW block that has left its place: index into gPowHandlers */
enum MbPowState
{
    POW_HIT = 0,    /* the field goes down */
    POW_SETTLE = 1, /* the field comes up again */
    POW_CARRIED = 2,
    POW_THROWN = 3
};

/* MbGame.powShake */
enum MbPowShake
{
    SHAKE_NONE = 0,
    SHAKE_HIT = 1,
    SHAKE_FIELD = 2 /* what stands on a floor has been thrown up */
};

extern const u8 gPowCells[3][4]; /* enum MbCell: the block after the first, the second and the third hit */
extern MbActorFn *const gPowHandlers[4]; /* enum MbPowState */

void mb_players_pow(u8 id);
void mb_pow_hit(struct MbPlayer *player, s16 x, s16 y, u8 cell);
u16 mb_pow_lift(struct MbPlayer *player, s16 x, s16 y, u8 cell);
s32 mb_pow_shake(struct MbActor *actor);
void mb_pow_draw(struct MbActor *actor);
void mb_pow_state_hit(struct MbActor *actor);
void mb_pow_state_settle(struct MbActor *actor);
void mb_pow_state_carried(struct MbActor *actor);
void mb_pow_state_thrown(struct MbActor *actor);
void mb_pow_update(struct MbActor *actor);

#endif /* GUARD_MARIO_BROS_POW_BLOCK_H */
