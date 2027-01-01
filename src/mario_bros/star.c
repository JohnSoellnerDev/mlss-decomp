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

/* Makes a star at this place, 8 pixels to the right of it. The star starts to the left and rises. */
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

    /* the hit box of the star */
    actor->boxX = 8;
    actor->boxY = 8;
    actor->boxW = 7;
    actor->boxH = 7;

    /* the look of the star: a palette and a tile */
    actor->palette = 9;
    actor->tile = 0x27D;
    actor->priority = 1;
    actor->vx = -STAR_SPEED;
    actor->vy = -0x60;

    /* the swing needs a work area, made only once */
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

    /* the star moves only while the game is not frozen */
    if (!gMb.game->frozen)
    {
        s32 vx;

        mb_actor_move(actor);
        vx = actor->vx;

        /* the swing: the sideways speed grows by 8 each frame, then it turns at the top speed */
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

    /* a player who touches the star gets the star power */
    player = mb_actor_find_player(actor);
    if (player && player->size != SIZE_OUT)
    {
        player->starTimer = STAR_POWER_FRAMES;
        m4a_song_start(SONG_TAKE_COIN);
        m4a_song_start(SONG_STAR);
        mb_actor_remove(actor);
        return;
    }

    /* the star lasts for a while, then it goes away */
    if (timer < STAR_FRAMES)
    {
        actor->timer = timer;

        /* in the last frames the star blinks: it is drawn only on some frames */
        if (timer > STAR_BLINK_FRAMES && !gMb.game->frozen)
        {
            struct MbHeartWork *work = actor->work.heart;
            s32 phase = work->phase;
            s32 speed = work->speed;
            u8 wasOdd = work->wasOdd;

            /* the blink phase moves on, faster and faster */
            phase += speed;

            if (speed < 0x80)
                speed++;
            else
                speed = 0x100;

            work->speed = speed;
            work->phase = phase;

            /* the star is drawn on every other frame while it blinks */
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
