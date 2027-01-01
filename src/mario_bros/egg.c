/* Eggs of the battle: found in a trash can, carried over the head and thrown; they break on the floor and let
 * out a coin, a star or a heart. */

#include "mario_bros/egg.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/cell_grid.h"
#include "mario_bros/coin.h"
#include "mario_bros/heart.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/player.h"
#include "mario_bros/song.h"
#include "mario_bros/sprite_list.h"
#include "mario_bros/star.h"

/* Frames in which the player who throws an egg does not touch it */
#define EGG_THROWER_FRAMES 8

/* nothing uses it */
const u16 gUnusedEggTiles[] = {
#include "data/mario_bros/egg/gUnusedEggTiles.inc"
};

MbActorFn *const gEggStateTable[3] = {
#include "data/mario_bros/egg/gEggStateTable.inc"
};

/* A player finds an egg. Returns its index in gMb.actors, NO_ACTOR_U16 when there is no room. */
u16 mb_egg_spawn(struct MbPlayer *player, u8 content)
{
    struct MbActor *actor;
    struct MbEggWork *work;
    s16 x = (player->x >> 8) + player->boxX - 8;
    u16 index = mb_actor_spawn(ACTOR_EGG, x << 8, player->y);

    if (index == NO_ACTOR_U16)
        return index;

    actor = gMb.actors[index];
    actor->boxX = 8;
    actor->boxY = 8;
    actor->boxW = 7;
    actor->boxH = 6;
    actor->frame = content;
    actor->palette = 9;
    actor->tile = 0x2A0;
    actor->timer = 0;

    if (!actor->work.egg)
        actor->work.egg = mb_heap_alloc(&gMb.heap, sizeof(struct MbEggWork));

    work = actor->work.egg;
    work->fade = 0;
    work->player = player;
    return index;
}

/* EGG_CARRIED */
void mb_egg_carried(struct MbActor *actor)
{
    struct MbPlayer *player = actor->work.egg->player;

    if (player->state < PLAYER_FINISHED)
    {
        actor->y =
            player->y + (player->boxY << 8) - (player->boxH << 8) - ((actor->boxH + 1) * 2 << 8) + 0x200;
        if (player->pose == POSE_CARRY_1)
            actor->y -= 0x100;

        actor->x = player->x + (player->boxX << 8) - (actor->boxX << 8);
        mb_actor_draw(actor);
    }
}

/* The player that an egg touches, except the one who has thrown it */
struct MbPlayer *mb_egg_find_player(struct MbActor *actor)
{
    s16 x = (actor->x >> 8) + actor->boxX;
    s16 y = (actor->y >> 8) + actor->boxY;
    s16 w = actor->boxW;
    s16 h = actor->boxH;
    struct MbPlayer *thrower = actor->work.egg->player;
    u8 i;

    for (i = 0; i < PLAYER_COUNT; i++)
    {
        struct MbPlayer *player = gMb.players[i];

        if (player != thrower && player->state <= PLAYER_LIFT_PLAYER && !player->untouchable)
        {
            s16 dx, dy;
            u8 reach;

            /* the horizontal distance between the egg's box and the player's box */
            dx = (player->x >> 8) + player->boxX;
            dx -= x;
            if (dx < 0)
                dx = -dx;

            reach = player->boxW;
            if (dx <= reach + w)
            {
                /* the same test for the height, with the heights of both boxes */
                dy = (player->y >> 8) + player->boxY;
                dy -= y;
                if (dy < 0)
                    dy = -dy;

                reach = player->boxH;
                if (dy <= reach + h)
                    return player;
            }
        }
    }

    return NULL;
}

/* EGG_THROWN: flies in an arc, turns back at a player and breaks on the floor */
void mb_egg_thrown(struct MbActor *actor)
{
    s32 vx = actor->vx;
    s32 vy = actor->vy;
    s16 x = (actor->x >> 8) + actor->boxX;
    u16 timer = actor->timer;
    s32 y;
    u8 cell;

    /* the egg flies only while the game runs */
    if (!gMb.game->frozen)
    {
        struct MbPlayer *player;

        /* for the thrower's frames the egg uses its own search, then the usual one */
        if (timer < EGG_THROWER_FRAMES)
        {
            timer++;
            player = mb_egg_find_player(actor);
        }
        else
        {
            player = mb_actor_find_player(actor);
        }

        /* the egg turns back at a player it reaches */
        if (player)
        {
            s16 playerX;

            timer = EGG_THROWER_FRAMES;
            playerX = (player->x >> 8) + player->boxX;

            if (vx > 0)
            {
                if (x <= playerX)
                    vx = -vx;
            }
            else
            {
                if (x >= playerX)
                    vx = -vx;
            }

            actor->vx = vx;
        }

        actor->timer = timer;
        mb_actor_move(actor);

        /* gravity pulls the egg down, up to a limit */
        if (vy < 0x500)
            vy += 0x28;
        actor->vy = vy;
    }

    /* the cell below the egg decides */
    y = actor->y + ((actor->boxY + actor->boxH) << 8);
    cell = gMb.game->tileKindAt(x, y >> 8);

    /* in the air or in the background the egg is only drawn */
    if (cell == CELL_AIR || (cell >= 0xBF && cell <= 0xC2) ||
        (cell >= CELL_BACKGROUND && cell <= CELL_BACKGROUND_LAST))
    {
        mb_actor_draw(actor);
    }
    else if (!gMb.game->frozen)
    {
        u8 toRight = actor->vx >= 0;

        y += 0x100;

        /* the egg is lifted out of the floor if it can, else it breaks */
        if (mb_actor_lift_out(actor, x, y, cell) == 1)
        {
            mb_actor_draw_wide(actor);
        }
        else
        {
            /* the broken egg moves once more, then stays */
            actor->vx = -0x800;
            actor->vy = 0;
            mb_actor_move(actor);
            actor->vx = 0;
            actor->tile = 0x2A2;
            actor->state = EGG_BROKEN;

            m4a_song_start(SONG_KNOCK);
            mb_actor_draw_wide(actor);
            actor->priority = 2;

            /* the egg holds a coin, a star or a heart */
            switch (actor->frame)
            {
            case EGG_COIN:
                mb_coin_spawn(actor->x + 0x800, actor->y, toRight);
                break;
            case EGG_STAR:
                mb_star_spawn(actor->x, actor->y);
                break;
            case EGG_HEART:
                mb_heart_spawn(actor->x, actor->y);
                break;
            }
        }
    }
}

/* EGG_BROKEN: the shell blinks faster and faster, then it is gone. */
void mb_egg_broken(struct MbActor *actor)
{
    struct MbEggWork *work = actor->work.egg;
    s32 speed = actor->vx;
    s32 fade = work->fade;
    u8 hidden = actor->frameTimer;

    /* while the game is frozen the shell is drawn and does not blink */
    if (!gMb.game->frozen)
    {
        fade += speed;

        /* the speed grows by one each step; at 0x80 it jumps to 0x100 */
        if (speed < 0x80)
            speed++;
        else
            speed = 0x100;

        actor->vx = speed;
        work->fade = fade;

        /* the shell blinks: drawn in one stretch of the fade and hidden in the next */
        if (!(fade & 0x100))
        {
            if (hidden)
                hidden = 0;
            else
                mb_actor_draw_wide(actor);
        }
        else
        {
            if (!hidden)
                hidden = 1;
            else
                mb_actor_draw_wide(actor);
        }
    }
    else
    {
        mb_actor_draw_wide(actor);
    }

    actor->frameTimer = hidden;
    if (fade >= 0x3000)
        mb_actor_remove(actor);
}

void mb_egg_update(struct MbActor *actor)
{
    gEggStateTable[actor->state](actor);
}
