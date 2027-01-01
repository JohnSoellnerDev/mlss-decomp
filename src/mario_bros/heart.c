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

/* A heart appears at this place. It rises and drifts to the left. */
void mb_heart_spawn(s32 x, s32 y)
{
    u16 slot;
    struct MbActor *actor;
    struct MbHeartWork *work;

    /* the heart starts 8 pixels to the right of the spot */
    x += 8 << 8;
    slot = mb_actor_spawn(ACTOR_HEART, x, y);
    if (slot == NO_ACTOR)
        return;

    actor = gMb.actors[slot];
    actor->boxX = 8;
    actor->boxY = 8;
    actor->boxW = 7;
    actor->boxH = 7;

    /* the picture, and the speed it starts with */
    actor->palette = 12;
    actor->tile = 0x2AC;
    actor->priority = 1;
    actor->vx = -HEART_SPEED;
    actor->vy = -0x60;

    /* its work area is allocated once */
    if (!actor->work.heart)
    {
        work = mb_heap_alloc(&gMb.heap, sizeof(struct MbHeartWork));
        actor->work.heart = work;
    }

    /* the swinging starts from zero */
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

    /* the heart moves and swings only while the game runs */
    if (!gMb.game->frozen)
    {
        s32 vx;

        /* the heart moves, then its sideways speed swings back and forth */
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

    /* a player who touches the heart takes it */
    player = mb_actor_find_player(actor);
    if (player && player->size != SIZE_OUT)
    {
        /* a small player grows; a bigger one only hears the heart tune */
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

        /* the player is super size now */
        player->size = SIZE_SUPER;
        mb_player_show_coins(player);
        mb_actor_remove(actor);
        return;
    }

    /* the life of the heart goes on only while the game runs */
    if (!gMb.game->frozen)
        timer++;

    /* the heart disappears when its time is up */
    if (timer < HEART_FRAMES)
    {
        actor->timer = timer;

        /* near the end it blinks, faster and faster */
        if (timer > HEART_BLINK_FRAMES)
        {
            struct MbHeartWork *work = actor->work.heart;
            s32 phase = work->phase;
            s32 speed = work->speed;
            u8 wasOdd = work->wasOdd;

            /* the phase moves on; its speed grows */
            phase += speed;

            if (speed < 0x80)
                speed++;
            else
                speed = 0x100;

            work->speed = speed;
            work->phase = phase;

            /* the phase decides in which frames it is drawn */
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
