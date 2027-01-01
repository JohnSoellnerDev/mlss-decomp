/* The actors: enemies, coins, blocks and everything else on the playing field that is not a player */

#include "mario_bros/actor.h"
#include "mario_bros/main.h"
#include "mario_bros/bowser.h"
#include "mario_bros/bumped_floor.h"
#include "mario_bros/coin.h"
#include "mario_bros/egg.h"
#include "mario_bros/fighter_fly.h"
#include "mario_bros/fireball.h"
#include "mario_bros/fish_bone.h"
#include "mario_bros/freezie.h"
#include "mario_bros/heart.h"
#include "mario_bros/icicle.h"
#include "mario_bros/koopa.h"
#include "mario_bros/pipe.h"
#include "mario_bros/pow_block.h"
#include "mario_bros/shell.h"
#include "mario_bros/sidestepper.h"
#include "mario_bros/spiny.h"
#include "mario_bros/star.h"
#include "mario_bros/trash_can.h"

const struct MbActor gActorTemplate = {
#include "data/mario_bros/actor/gActorTemplate.inc"
};

/* enum MbActorKind - 1 */
MbActorFn *const gActorUpdateTable[19] = {
#include "data/mario_bros/actor/gActorUpdateTable.inc"
};

/* matrices of the sprites: steps of 45 degrees */
const s16 gSpriteRotations[8][4] = {
#include "data/mario_bros/actor/gSpriteRotations.inc"
};

void mb_init_actors(void)
{
    s32 i;

    for (i = 0; i < ACTOR_COUNT; i++)
    {
        if (gMb.actors[i] == NULL)
            gMb.actors[i] = mb_heap_alloc(&gMb.heap, sizeof(struct MbActor));

        *gMb.actors[i] = gActorTemplate;
        gMb.actorKinds[i] = ACTOR_NONE;
    }
}

/* An actor becomes another one at its place (gMb.actorKinds); it keeps the side that it comes from. */
void mb_reset_actor(struct MbActor *actor)
{
    u16 index = actor->index;
    u8 fromRight = actor->fromRight;

    if (actor->work.any != NULL)
        mb_heap_free(&gMb.heap, actor->work.any);

    *gMb.actors[index] = gActorTemplate;
    actor->kind = gMb.actorKinds[index];
    actor->index = index;
    actor->fromRight = fromRight;
    actor->goesRight = fromRight ^ 1;
}

/* Moves and draws all actors. */
void mb_update_actors(void)
{
    struct MbOam *oam = &gMb.oam[64];
    u8 i;

    for (i = 0; i < 8; i++)
    {
        u8 j;

        for (j = 0; j < 4; j++)
        {
            oam->affineParam = gSpriteRotations[i][j];
            oam++;
        }
    }

    for (i = 0; i < ACTOR_COUNT; i++)
    {
        u16 kind = gMb.actorKinds[i];

        if (kind != ACTOR_NONE)
        {
            kind--;
            gActorUpdateTable[kind](gMb.actors[i]);
        }
    }
}
