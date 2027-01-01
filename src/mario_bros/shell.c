/* The shell: a Koopa that was hit leaves it behind, or a player finds one in a trash can of the battle. A
 * player can carry and throw it; it slides over the floors and kicks everything off the field that is in its
 * way. */

#include "mario_bros/shell.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/burst.h"
#include "mario_bros/cell_grid.h"
#include "mario_bros/enemy.h"
#include "mario_bros/game.h"
#include "mario_bros/heap.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/pipe.h"
#include "mario_bros/player.h"
#include "mario_bros/song.h"
#include "mario_bros/sprite_list.h"

#define SHELL_GRAVITY   0x30
#define SHELL_MAX_FALL  0x400
#define SHELL_MIN_SPEED 0x111 /* it slows down to this */

const u16 gShellTiles[SHELL_FRAMES] = {
#include "data/mario_bros/shell/gShellTiles.inc"
};

const u8 gShellFlips[SHELL_FRAMES] = {
#include "data/mario_bros/shell/gShellFlips.inc"
};

/* the speed to the left and to the right */
const s32 gShellBumpSpeed[2] = {
#include "data/mario_bros/shell/gShellBumpSpeed.inc"
};

/* enum MbShellState */
const u8 gShellFrameTimes[6] = {
#include "data/mario_bros/shell/gShellFrameTimes.inc"
};

MbActorFn *const gShellStateTable[6] = {
#include "data/mario_bros/shell/gShellStateTable.inc"
};

/* Prepares a shell as an actor: its box, its colours and its sliding state, and clears its work. */
void mb_shell_init(struct MbActor *actor)
{
    struct MbShellWork *work;

    actor->boxX = 8;
    actor->boxY = 9;
    actor->boxW = 6;
    actor->boxH = 6;
    actor->isThing = true;
    actor->priority = 3;
    actor->tauntState = SHELL_SLIDE;
    actor->kickedState = SHELL_SLIDE;

    actor->onBump = mb_shell_on_bump;
    actor->onPow = mb_shell_on_bump;
    actor->palette = 4;
    actor->tile = 0x2A6;

    /* the work space is allocated only the first time */
    if (!actor->work.shell)
    {
        work = mb_heap_alloc(&gMb.heap, sizeof(struct MbShellWork));
        actor->work.shell = work;
    }

    /* a new shell is not from a can, nobody holds it, and it has no hits */
    work = actor->work.shell;
    work->fromCan = false;
    work->player = NULL;
    work->hits = 0;
}

/* A new shell in the hands of a player, NO_ACTOR if there is no place for it */
u16 mb_shell_spawn_carried(struct MbPlayer *player)
{
    struct MbActor *actor;
    struct MbShellWork *work;
    u16 index = mb_actor_spawn(ACTOR_SHELL, player->x, player->y);

    if (index == NO_ACTOR)
        return NO_ACTOR;

    actor = gMb.actors[index];
    mb_shell_init(actor);
    actor->state = SHELL_CARRIED;

    work = actor->work.shell;
    work->fromCan = true;
    work->player = player;
    return index;
}

/* Hit from below and by the POW block it only hops. */
void mb_shell_on_bump(struct MbActor *actor)
{
    actor->vy = -0x200;
    actor->inAir = true;
    actor->untouchable = true;
    if (actor->edgeTimer != 0)
        actor->edgeTimer = 0;
}

/* SHELL_SETUP */
void mb_shell_setup(struct MbActor *actor)
{
    mb_shell_init(actor);
    actor->hFlip = actor->goesRight;
    actor->vx = gShellBumpSpeed[actor->goesRight];
    mb_enemy_set_spawn_pos(actor);
    actor->state++;
}

/* SHELL_LEAVE_PIPE */
void mb_shell_leave_pipe(struct MbActor *actor)
{
    if (mb_enemy_leave_pipe(actor))
    {
        actor->priority = 2;
        actor->untouchable = false;
        actor->state = SHELL_SLIDE;
    }
}

/* SHELL_CARRIED: it stays above the head of the player, and jumps out of his hands first while he lifts
 * it. */
void mb_shell_carried(struct MbActor *actor)
{
    struct MbPlayer *player = actor->work.shell->player;
    s32 vy = actor->vy;
    s32 y = actor->y;

    actor->work.shell->hits = 0;
    actor->priority = 0;
    actor->timer = 0;
    actor->untouchable = true;
    actor->vx = 0;

    if (player->state == PLAYER_LIFT_THING)
    {
        y += vy;
        vy -= 0x180;
        actor->vy = vy;
    }
    else
    {
        y = player->y + (player->boxY << 8) - (player->boxH << 8) - ((actor->boxH + 1) << 9);
        if (player->pose == POSE_CARRY_1)
            y -= 1 << 8;
    }

    actor->y = y;
    actor->x = player->x + (player->boxX << 8) - (actor->boxX << 8);
}

/* SHELL_SLIDE */
void mb_shell_slide(struct MbActor *actor)
{
    u16 timer = actor->timer;
    struct MbShellWork *work = actor->work.shell;
    u8 hit = false;
    s32 x = actor->x;
    s32 vx = actor->vx;
    s32 vy = actor->vy;
    s32 cellX;
    s32 bottom;
    u8 index;
    u8 cell;

    /* the shell falls, but not faster than its maximum */
    vy += SHELL_GRAVITY;
    if (vy >= SHELL_MAX_FALL)
        vy = SHELL_MAX_FALL;
    actor->vy = vy;

    /* at the edge: a few frames untouchable, then it comes back on the other side */
    if (x + vx < -(FIELD_MARGIN << 8) || x + vx > (FIELD_WIDTH - FIELD_MARGIN) << 8)
    {
        if (actor->edgeTimer != 0)
        {
            actor->edgeTimer--;

            if (actor->edgeTimer == 0)
            {
                actor->untouchable = false;
                actor->x = mb_wrap_x(actor->x, actor->vx);
            }
        }
        else
        {
            actor->edgeTimer = 8;
            actor->untouchable = true;
        }
    }
    else
    {
        /* inside the field the shell moves freely */
        actor->edgeTimer = 0;
        actor->untouchable = false;
        actor->x = mb_wrap_x(actor->x, actor->vx);
    }

    actor->y += actor->vy;

    /* a shell that reaches a lower pipe goes into it */
    if (mb_enemy_at_lower_pipe(actor))
    {
        actor->vx >>= 2;
        actor->vy = -0x1B0;
        actor->priority = 3;
        actor->untouchable = true;
        actor->state = SHELL_ENTER_PIPE;
        mb_pipe_open_lower(actor);
        return;
    }

    actor->priority = 2;
    vx = actor->vx;
    actor->untouchable = false;

    /* an actor that overlaps the shell is hit by it */
    index = gMb.game->findOverlap(actor);
    if (index != NO_ACTOR && vx != 0)
    {
        struct MbActor *other = gMb.actors[index];
        u16 kind = other->kind;

        /* a flame does not stop the shell */
        if (kind != ACTOR_FLAME)
        {
            /* a sidestepper gets angry, and the shell counts as a hit */
            if (kind == ACTOR_SIDESTEPPER)
            {
                other->work.sidestepper->angry = true;
                hit = true;
            }

            /* a coin is pushed up into the air */
            if (kind == ACTOR_COIN)
            {
                other->vy = -0x100;
                other->inAir = true;
            }
            else if (kind == ACTOR_BOWSER)
            {
                /* Bowser turns the shell around */
                vx = -vx;
            }
            else if (kind == ACTOR_SHELL)
            {
                /* two shells meet: both are kicked the other way */
                mb_enemy_kick(index, actor->goesRight);
                actor->vx = -actor->vx;
                vx = -vx;

                actor->goesRight ^= 1;
                mb_enemy_kick(actor->index, actor->goesRight);
                hit = true;
                mb_burst_spawn(actor->x + (actor->boxX << 8), actor->y + (actor->boxY << 8),
                               other->x + (other->boxX << 8), other->y + (other->boxY << 8));
            }
            else
            {
                /* any other enemy is kicked away by the shell */
                mb_enemy_kick(index, actor->goesRight);
                hit = true;
            }

            /* each hit plays a knock sound, higher with each hit, up to three */
            if (hit && work)
            {
                hit = work->hits; /* now the height of the sound */
                if (hit > 3)
                    hit = 3;
                m4a_song_start(SONG_KNOCK + hit);

                if (work->hits < 3)
                    work->hits++;
            }
        }
    }

    /* for the first eight frames it is untouchable */
    if (timer < 8)
    {
        actor->untouchable = true;
        actor->timer = timer + 1;
    }
    else
    {
        if (actor->edgeTimer != 0)
            actor->untouchable = true;
        else
            actor->untouchable = false;

        work->player = NULL;
    }

    /* the cell under the shell decides whether it falls or lies on it */
    cellX = (actor->x >> 8) + actor->boxX;

    bottom = actor->y + ((actor->boxY + actor->boxH) << 8);
    cell = gMb.game->tileKindAt(cellX, bottom >> 8);
    if (cell != CELL_AIR)
    {
        /* a floor that somebody hits from below throws the shell up */
        if (cell >= CELL_BUMP_LEFT && cell <= CELL_BUMP_RIGHT + 1)
        {
            actor->edgeTimer = 0;
            actor->untouchable = false;
            actor->vy = -0x280;
            actor->inAir = true;
            return;
        }

        /* a cell that is not solid: the shell is in the air */
        if (cell > CELL_SOLID_LAST)
        {
            actor->inAir = true;
        }
        else
        {
            actor->inAir = false;

            /* falling onto solid ground: it is lifted out of it, or it stops */
            if (actor->vy > 0)
            {
                if (mb_actor_lift_out(actor, cellX, bottom, cell) == 0)
                    actor->vy = 0;
                else
                    actor->inAir = true;
            }
        }
    }
    else
    {
        actor->inAir = true;
    }

    /* the shell slows down to its minimum speed, and faces the way it goes */
    if (vx != 0)
    {
        if (vx > 0)
        {
            actor->goesRight = true;
            actor->hFlip = true;
            vx -= 0x10;
            if (vx <= SHELL_MIN_SPEED)
                vx = SHELL_MIN_SPEED;
        }
        else
        {
            actor->goesRight = false;
            actor->hFlip = false;
            vx += 0x10;
            if (vx >= -SHELL_MIN_SPEED)
                vx = -SHELL_MIN_SPEED;
        }
    }
    else
    {
        /* a shell that stands still has no hits left */
        work->hits = 0;
    }

    actor->vx = vx;
}

/* SHELL_ENTER_PIPE: like the enemies it comes out of the upper pipe again. */
void mb_shell_enter_pipe(struct MbActor *actor)
{
    if (mb_enemy_enter_pipe(actor) == 1)
    {
        if (actor->work.shell->fromCan)
        {
            mb_actor_remove(actor);
        }
        else
        {
            mb_shell_init(actor);
            actor->goesRight ^= 1;
            actor->vx = gShellBumpSpeed[actor->goesRight];
            mb_enemy_set_spawn_pos(actor);
            actor->timer = 300;
            actor->state = SHELL_WAIT_PIPE;
        }
    }
}

/* It turns only while it moves. */
void mb_shell_animate(struct MbActor *actor)
{
    u8 frameTimer = actor->frameTimer;
    u8 frame = actor->frame;

    if (actor->vx != 0)
    {
        frameTimer++;
        if (frameTimer >= gShellFrameTimes[actor->state])
        {
            frameTimer = 0;
            frame++;
            if (frame >= SHELL_FRAMES)
                frame = 0;

            actor->frame = frame;
            actor->tile = gShellTiles[frame];
            actor->hFlip = gShellFlips[frame];
        }

        actor->frameTimer = frameTimer;
    }
}

void mb_shell_update(struct MbActor *actor)
{
    if (actor->work.shell && actor->work.shell->player && actor->work.shell->player->state > PLAYER_SHRINK)
        return;

    if (!gMb.game->frozen)
    {
        gShellStateTable[actor->state](actor);
        mb_shell_animate(actor);
    }

    if (actor->tile != 0)
        mb_actor_draw(actor);
}
