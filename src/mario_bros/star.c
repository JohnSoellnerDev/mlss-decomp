/* The star out of an egg: who touches it knocks over everything for a while. */

#include "mario_bros/star.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/enemy.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/song.h"
#include "mario_bros/sprite_list.h"

#define STAR_SPEED        0x80
#define STAR_FRAMES       240 /* that it stays */
#define STAR_BLINK_FRAMES 120 /* before it begins to blink */
#define STAR_POWER_FRAMES 380

void mb_star_spawn(s32 x, s32 y)
{
    u16 slot;
    struct MbActor *actor;
    struct MbHeartWork *work;

    x += 8 << 8;
    slot = mb_actor_spawn(ACTOR_STAR, x, y);
    if (slot == NO_ACTOR)
        return;

    actor = gMb.actors[slot];
    actor->boxX = 8;
    actor->boxY = 8;
    actor->boxW = 7;
    actor->boxH = 7;

    actor->palette = 9;
    actor->tile = 0x27D;
    actor->priority = 1;
    actor->vx = -STAR_SPEED;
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

/* ACTOR_STAR: rises and swings from side to side. */
void mb_star_update(struct MbActor *actor)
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
            if (vx <= -STAR_SPEED)
            {
                vx = -STAR_SPEED;
                swingsLeft = 0;
            }
        }
        else
        {
            vx += 8;
            if (vx >= STAR_SPEED)
            {
                vx = STAR_SPEED;
                swingsLeft = 1;
            }
        }

        actor->hFlip = swingsLeft;
        actor->vx = vx;
        timer++;
    }

    player = mb_actor_find_player(actor);
    if (player && player->size != SIZE_OUT)
    {
        player->starTimer = STAR_POWER_FRAMES;
        m4a_song_start(SONG_TAKE_COIN);
        m4a_song_start(SONG_STAR);
        mb_actor_remove(actor);
        return;
    }

    if (timer < STAR_FRAMES)
    {
        actor->timer = timer;

        if (timer > STAR_BLINK_FRAMES && !gMb.game->frozen)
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
