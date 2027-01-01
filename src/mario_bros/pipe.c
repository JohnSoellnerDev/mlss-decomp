/* The mouths of the pipes: a bulge runs through them when an enemy comes out at the top or goes in at the
 * bottom */

#include "mario_bros/pipe.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/main.h"

/* Where the mouths are on the map of the playing field */
#define UPPER_PIPE_LEFT  (BG_MAP(20) + 0x148)
#define UPPER_PIPE_RIGHT (BG_MAP(20) + 0x174)
#define LOWER_PIPE_LEFT  (BG_MAP(20) + 0x644)
#define LOWER_PIPE_RIGHT (BG_MAP(20) + 0x678)

/* pipe->tile: which of the two pipes of a side; pipe->goesRight: the side */
#define PIPE_UPPER 0
#define PIPE_LOWER 1

#include "data/mario_bros/pipe/gUpperPipeImages_refs.inc"

/* MbActor.frame */
const u16 *const gUpperPipeImages[4] = {
#include "data/mario_bros/pipe/gUpperPipeImages.inc"
};

#include "data/mario_bros/pipe/gLowerPipeImages_refs.inc"

const u16 *const gLowerPipeImages[4] = {
#include "data/mario_bros/pipe/gLowerPipeImages.inc"
};

/* MbActor.state */
void (*const gPipeStateTable[3])(struct MbActor *pipe) = {
#include "data/mario_bros/pipe/gPipeStateTable.inc"
};

/* Draws the upper half of a pipe into the screen map, mirrored when it comes out to the right. */
void mb_pipe_draw_upper(struct MbActor *pipe)
{
    u8 frame = pipe->frame;
    u8 right = pipe->goesRight;
    const u16 *tiles = gUpperPipeImages[frame];
    u16 *map;
    u8 row;
    u8 column;

    /* a pipe that comes out to the right: its tiles are read backwards and flipped */
    if (right)
    {
        map = (u16 *)UPPER_PIPE_RIGHT;

        for (row = 0; row < PIPE_ROWS; row++)
        {
            for (column = 0; column < PIPE_COLUMNS; column++)
            {
                *(map + row * 32 + column) =
                    *(tiles + row * PIPE_COLUMNS + PIPE_COLUMNS - 1 - column) ^ TILEMAP_HFLIP;
            }
        }
    }
    else
    {
        /* a pipe that comes out to the left: the tiles are copied as they are */
        map = (u16 *)UPPER_PIPE_LEFT;

        for (row = 0; row < PIPE_ROWS; row++)
        {
            for (column = 0; column < PIPE_COLUMNS; column++)
                *(map + row * 32 + column) = *(tiles + row * PIPE_COLUMNS + column);
        }
    }
}

/* Draws the lower half of a pipe into the screen map, in the same way as the upper half. */
void mb_pipe_draw_lower(struct MbActor *pipe)
{
    u8 frame = pipe->frame;
    u8 right = pipe->goesRight;
    const u16 *tiles = gLowerPipeImages[frame];
    u16 *map;
    u8 row;
    u8 column;

    /* for the right pipe the columns come in reverse order, flipped */
    if (right)
    {
        map = (u16 *)LOWER_PIPE_RIGHT;

        /* the tiles go into the screen map row by row, 32 tiles to a row */
        for (row = 0; row < PIPE_ROWS; row++)
        {
            for (column = 0; column < PIPE_COLUMNS; column++)
            {
                *(map + row * 32 + column) =
                    *(tiles + row * PIPE_COLUMNS + PIPE_COLUMNS - 1 - column) ^ TILEMAP_HFLIP;
            }
        }
    }
    else
    {
        map = (u16 *)LOWER_PIPE_LEFT;

        /* the left pipe is copied as it is, without flipping */
        for (row = 0; row < PIPE_ROWS; row++)
        {
            for (column = 0; column < PIPE_COLUMNS; column++)
                *(map + row * 32 + column) = *(tiles + row * PIPE_COLUMNS + column);
        }
    }
}

/* An enemy wants to come out of an upper pipe: false when the pipe on the other side is still in use. */
u8 mb_pipe_open_upper(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;
    u8 right = actor->goesRight;
    u16 slot = mb_actor_spawn(ACTOR_PIPE, x & ~0xFFF, y & ~0xFFF);
    u16 i;
    s32 speed;
    s32 way;

    /* no room for the pipe: nothing comes out */
    if (slot == NO_ACTOR)
        return false;

    /* a pipe on the other side is still in use: this one goes away and the enemy waits */
    for (i = 0; i < ACTOR_COUNT; i++)
    {
        if (slot != i && gMb.actorKinds[i] == ACTOR_PIPE && gMb.actors[i]->goesRight != right)
        {
            mb_actor_remove(gMb.actors[slot]);
            return false;
        }
    }

    /* the pipe faces the opposite way to the enemy */
    if (right)
        gMb.actors[slot]->goesRight = false;
    else
        gMb.actors[slot]->goesRight = true;

    gMb.actors[slot]->tile = PIPE_UPPER;
    speed = actor->vx;
    if (speed < 0)
        speed = -speed;

    /* the steps to cover 0x400 units at this speed are the pipe's timer */
    way = 0;
    i = 0;
    do
    {
        i++;
        way += speed;
    } while (way <= 0x3FF);

    gMb.actors[slot]->frameTimer = i;
    return true;
}

/* An enemy goes into a lower pipe. The mouth bulges once it has walked 14 pixels. */
void mb_pipe_open_lower(struct MbActor *actor)
{
    u8 right = actor->goesRight;
    u16 slot = mb_actor_spawn(ACTOR_PIPE, 0, 0);
    u16 i;
    s32 speed;
    s32 way;

    if (slot == NO_ACTOR)
        return;

    /* an old lower pipe on the same side is taken away */
    for (i = 0; i < ACTOR_COUNT; i++)
    {
        if (i != slot && gMb.actorKinds[i] == ACTOR_PIPE)
        {
            struct MbActor *other = gMb.actors[i];

            if (other->tile == PIPE_LOWER && other->goesRight == right)
                mb_actor_remove(other);
        }
    }

    /* the new pipe takes the side and the lower picture */
    gMb.actors[slot]->goesRight = right;
    gMb.actors[slot]->tile = PIPE_LOWER;
    speed = actor->vx;
    if (speed < 0)
        speed = -speed;

    /* the steps to cover 0xE00 units at this speed are the pipe's timer */
    way = 0;
    i = 0;
    do
    {
        i++;
        way += speed;
    } while (way <= 0xDFF);

    gMb.actors[slot]->frameTimer = i;
}

/* The enemy has not reached the mouth yet. */
void mb_pipe_wait(struct MbActor *pipe)
{
    u8 timer = pipe->timer;

    timer++;
    if (timer >= pipe->frameTimer)
    {
        timer = 0;

        if (pipe->tile)
        {
            mb_pipe_draw_lower(pipe);
            pipe->frameTimer = 12;
        }
        else
        {
            mb_pipe_draw_upper(pipe);
        }

        pipe->state++;
    }

    pipe->timer = timer;
}

/* The mouth bulges. */
void mb_pipe_bulge(struct MbActor *pipe)
{
    u8 frame = pipe->frame;
    u8 timer = pipe->timer;

    timer++;
    if (timer >= pipe->frameTimer)
    {
        timer = 0;
        frame++;
        pipe->frame = frame;

        if (pipe->tile)
            mb_pipe_draw_lower(pipe);
        else
            mb_pipe_draw_upper(pipe);

        if (frame > 2)
            pipe->state++;
    }

    pipe->timer = timer;
}

/* The mouth is quiet again, but stays reserved for about a second. */
void mb_pipe_rest(struct MbActor *pipe)
{
    u8 timer = pipe->timer;

    timer++;
    if (timer >= 64)
        mb_actor_remove(pipe);
    else
        pipe->timer = timer;
}

void mb_pipe_update(struct MbActor *pipe)
{
    if (!gMb.game->frozen)
        gPipeStateTable[pipe->state](pipe);
}
