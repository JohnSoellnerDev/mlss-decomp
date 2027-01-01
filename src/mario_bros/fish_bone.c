/* The fish bone from a trash can: a player who has been inside wears it on his head until he loses it. */

#include "mario_bros/fish_bone.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/enemy.h"
#include "mario_bros/game.h"
#include "mario_bros/main.h"
#include "mario_bros/player.h"
#include "mario_bros/sprite_list.h"

MbActorFn *const gFishBoneStateTable[2] = {
#include "data/mario_bros/fish_bone/gFishBoneStateTable.inc"
};

/* Returns the index of the actor or NO_ACTOR. */
u16 mb_fish_bone_spawn(struct MbPlayer *player)
{
    /* the bone starts 8 pixels left of the player's touch box */
    s16 x = (player->x >> 8) + player->boxX - 8;
    u16 slot = mb_actor_spawn(ACTOR_FISH_BONE, x << 8, 0);
    struct MbActor *actor;

    if (slot == NO_ACTOR)
        return NO_ACTOR;

    actor = gMb.actors[slot];
    actor->boxX = 8;
    actor->boxY = 8;
    actor->boxW = 7;
    actor->boxH = 5;
    actor->palette = 11;
    actor->tile = 0x2AE;
    actor->priority = 0;

    if (!actor->work.fishBone)
        actor->work.fishBone = mb_heap_alloc(&gMb.heap, sizeof(struct MbFishBoneWork));

    actor->work.fishBone->player = player;
    actor->timer = player->id;

    /* without the cartridge it is put above the player's touch box */
    if (gMbNoCartridge == 1)
    {
        actor->y = player->y + (player->boxY << 8) - (player->boxH << 8) - ((actor->boxH + 1) << 9);
        actor->x = player->x + (player->boxX << 8) - (actor->boxX << 8);
    }

    return slot;
}

/* FISH_BONE_ON_HEAD */
void mb_fish_bone_follow(struct MbActor *actor)
{
    struct MbPlayer *player = actor->work.fishBone->player;

    if (player->state < PLAYER_FINISHED)
    {
        actor->y = player->y + (player->boxY << 8) - (player->boxH << 8) - ((actor->boxH + 1) << 9);
        if (player->pose == POSE_CARRY_1)
            actor->y -= 1 << 8;

        actor->x = player->x + (player->boxX << 8) - (actor->boxX << 8);
        mb_actor_draw(actor);
    }
}

/* FISH_BONE_FALL: until it is below the field */
void mb_fish_bone_fall(struct MbActor *actor)
{
    s32 vy = actor->vy;

    if (!gMb.game->frozen)
    {
        mb_actor_move(actor);
        if (vy < 0x500)
            vy += 0x40;
        actor->vy = vy;
    }

    if (actor->y < 512 << 8)
        mb_actor_draw(actor);
    else
        mb_actor_remove(actor);
}

void mb_fish_bone_update(struct MbActor *actor)
{
    gFishBoneStateTable[actor->state](actor);
}
