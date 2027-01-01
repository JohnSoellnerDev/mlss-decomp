/* The heart out of an egg: it makes a player super again. */

#include "mario_bros/heart.h"
#include "mario_bros/actor.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/enemy.h"
#include "mario_bros/game.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/player.h"
#include "mario_bros/player_collision.h"
#include "mario_bros/song.h"
#include "mario_bros/sprite_list.h"

#define HEART_SPEED        0x80
#define HEART_FRAMES       490 /* that it stays */
#define HEART_BLINK_FRAMES 370 /* before it begins to blink */

void mb_heart_spawn(s32 x, s32 y)
{
    u16 slot;
    struct MbActor *actor;
    struct MbHeartWork *work;

    x += 8 << 8;
    slot = mb_actor_spawn(ACTOR_HEART, x, y);
    if (slot == NO_ACTOR)
        return;

    actor = gMb.actors[slot];
    actor->boxX = 8;
    actor->boxY = 8;
    actor->boxW = 7;
    actor->boxH = 7;

    actor->palette = 12;
    actor->tile = 0x2AC;
    actor->priority = 1;
    actor->vx = -HEART_SPEED;
    actor->vy = -0x60;

    if (!actor->work.heart)
    {
        work = mb_heap_alloc(&gMb.heap, sizeof(struct MbHeartWork));
        actor->work.heart = work;
    }

    work = actor->work.heart;
    work->phase = 0;
    work->speed = 0;
    work->wasOdd = 0;
}

/* Rises and swings from side to side. A small player who touches it grows. */
void mb_heart_update(struct MbActor *actor)
{
    u16 timer = actor->timer;
    u8 swingsLeft = actor->hFlip;
    struct MbPlayer *player;

    if (!gMb.game->frozen)
    {
        s32 vx;

        mb_actor_move(actor);
        vx = actor->vx;

        if (swingsLeft)
        {
            vx -= 8;
            if (vx <= -HEART_SPEED)
            {
                vx = -HEART_SPEED;
                swingsLeft = 0;
            }
        }
        else
        {
            vx += 8;
            if (vx >= HEART_SPEED)
            {
                vx = HEART_SPEED;
                swingsLeft = 1;
            }
        }

        actor->hFlip = swingsLeft;
        actor->vx = vx;
    }

    player = mb_actor_find_player(actor);
    if (player && player->size != SIZE_OUT)
    {
        if (player->size <= SIZE_SMALL)
        {
            player->untouchable = true;
            player->nextState = player->state;
            player->state = PLAYER_GROW;
            player->flashFrame = 1;
            m4a_song_start(SONG_GROW);
        }
        else
        {
            m4a_song_start(SONG_HEART);
        }

        player->size = SIZE_SUPER;
        mb_player_show_coins(player);
        mb_actor_remove(actor);
        return;
    }

    if (!gMb.game->frozen)
        timer++;

    if (timer < HEART_FRAMES)
    {
        actor->timer = timer;

        if (timer > HEART_BLINK_FRAMES)
        {
            struct MbHeartWork *work = actor->work.heart;
            s32 phase = work->phase;
            s32 speed = work->speed;
            u8 wasOdd = work->wasOdd;

            phase += speed;

            if (speed < 0x80)
                speed++;
            else
                speed = 0x100;

            work->speed = speed;
            work->phase = phase;

            if (!(phase & 0x100))
            {
                if (!wasOdd)
                    mb_actor_draw(actor);
                else
                    wasOdd = 0;
            }
            else
            {
                if (!wasOdd)
                    wasOdd = 1;
                else
                    mb_actor_draw(actor);
            }

            work->wasOdd = wasOdd;
        }
        else
        {
            mb_actor_draw(actor);
        }
    }
    else
    {
        mb_actor_remove(actor);
    }
}
