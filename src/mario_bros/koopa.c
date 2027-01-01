/* The Koopa: a hit from below throws it out of its shell, and the shell stays on the field. */

#include "mario_bros/koopa.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/cell_grid.h"
#include "mario_bros/enemy.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/pipe.h"
#include "mario_bros/shell.h"
#include "mario_bros/song.h"
#include "mario_bros/sprite_list.h"

/* By MbActor.anger; to the left and to the right */
const s32 gKoopaSpeed[KOOPA_ANGER_MAX + 1][2] = {
#include "data/mario_bros/koopa/gKoopaSpeed.inc"
};

const u8 gKoopaPalettes[KOOPA_ANGER_MAX + 1] = {
#include "data/mario_bros/koopa/gKoopaPalettes.inc"
};

const u16 gKoopaWalkTiles[3] = {
#include "data/mario_bros/koopa/gKoopaWalkTiles.inc"
};

const u8 gKoopaWalkFrames[] = {
#include "data/mario_bros/koopa/gKoopaWalkFrames.inc"
};

MbActorFn *const gKoopaStateTable[8] = {
#include "data/mario_bros/koopa/gKoopaStateTable.inc"
};

MbActorFn *const gKoopaAnimateTable[8] = {
#include "data/mario_bros/koopa/gKoopaAnimateTable.inc"
};

/* Not used, and its pictures are not those of a Koopa. */
void mb_koopa_stop(struct MbActor *actor)
{
    actor->untouchable = true;
    actor->timer = 90;
    actor->tile = actor->hFlip + 9;
    actor->frame = 0;
    actor->frameTimer = 0;
    actor->state = KOOPA_TURN;
}

void mb_koopa_set_speed(struct MbActor *actor)
{
    u8 anger = actor->anger;
    u8 goesRight = actor->goesRight;

    anger &= 3;
    goesRight &= 1;
    actor->vx = gKoopaSpeed[anger][goesRight];
}

void mb_koopa_set_palette(struct MbActor *actor)
{
    u8 anger = actor->anger;

    anger &= 3;
    actor->palette = gKoopaPalettes[anger];
}

/* Makes it a shell in the same place. */
void mb_koopa_to_shell(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;

    mb_reset_actor(actor);
    gMb.actorKinds[actor->index] = ACTOR_SHELL;

    actor->kind = ACTOR_SHELL;
    mb_shell_init(actor);
    actor->x = x;
    actor->y = y;
    actor->hFlip = actor->goesRight;

    actor->state = SHELL_SLIDE;
    actor->inAir = true;
    actor->untouchable = true;
    actor->priority = 2;
    m4a_song_start(SONG_BUMP);
}

/* The floor below it is hit at a cell of the bump: the shell flies to that side. */
void mb_koopa_bump(struct MbActor *actor, u8 cell)
{
    mb_koopa_to_shell(actor);

    if (cell >= CELL_BUMP_LEFT && cell <= CELL_BUMP_LEFT + 1)
    {
        actor->vx = gShellBumpSpeed[0];
        actor->hFlip = false;
        actor->goesRight = false;
    }
    else if (cell >= CELL_BUMP_RIGHT && cell <= CELL_BUMP_RIGHT + 1)
    {
        actor->vx = gShellBumpSpeed[1];
        actor->hFlip = true;
        actor->goesRight = true;
    }
    else
    {
        actor->vx = 0;
    }

    actor->vy = -0x200;
    actor->untouchable = false;
    actor->edgeTimer = 0;
}

/* The cell is asked for at its feet: they are 3 pixels before or 4 behind the middle, depending on where it
 * looks. */
void mb_koopa_on_bump(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;
    u8 onBack = actor->onBack;

    y = (y >> 8) + 24;
    x = (x >> 8) + 8 - ((onBack ^ actor->hFlip) * 7 - 3);
    mb_koopa_bump(actor, gMb.game->tileKindAt(x, y));
}

void mb_koopa_on_pow(struct MbActor *actor)
{
    mb_koopa_to_shell(actor);
    actor->vx = 0;
    actor->vy = -0x200;

    if (actor->edgeTimer != 0)
    {
        actor->edgeTimer = 0;
        actor->untouchable = false;
    }
}

/* The last enemy goes at full speed. */
void mb_koopa_on_last_one(struct MbActor *actor)
{
    if (actor->anger < KOOPA_ANGER_MAX)
    {
        actor->anger = KOOPA_ANGER_MAX;

        if (!actor->onBack)
        {
            mb_koopa_set_palette(actor);
            mb_koopa_set_speed(actor);
        }
    }
}

/* Lands it on the floor under its feet or lets it fall on. */
void mb_koopa_land(struct MbActor *actor)
{
    s32 x = actor->x;
    u8 onBack = actor->onBack;
    s32 y = actor->y + ((actor->boxY + actor->boxH) << 8);
    u8 cell;

    x = (x >> 8) + 8 - ((onBack ^ actor->hFlip) * 7 - 3);
    cell = gMb.game->tileKindAt(x, y >> 8);

    /* air or background: no floor, it keeps falling */
    if ((cell >= CELL_BACKGROUND && cell <= CELL_BACKGROUND_LAST) || cell == CELL_AIR)
    {
        actor->inAir = true;
        return;
    }

    if (cell >= CELL_BUMP_LEFT && cell <= CELL_BUMP_RIGHT + 1)
    {
        if (actor->edgeTimer != 0)
        {
            actor->edgeTimer = 0;
            actor->untouchable = false;
        }

        mb_koopa_bump(actor, cell);
        return;
    }

    /* some cells of a POW block do not hold the koopa; it keeps falling */
    if (cell >= CELL_POW && cell <= CELL_POW_HIT_TWICE + 3 &&
        ((cell >= CELL_POW + 2 && cell <= CELL_POW + 3) || cell == CELL_POW_HIT_ONCE + 2 ||
         cell == CELL_POW_HIT_ONCE + 3 || cell == CELL_POW_HIT_TWICE + 2 || cell == CELL_POW_HIT_TWICE + 3))
    {
        actor->inAir = true;
        return;
    }

    /* a solid cell: it is lifted out of it, and stands */
    mb_actor_lift_out(actor, x, y, cell);
    actor->inAir = false;
    actor->vy = 0;
}

/* KOOPA_SETUP */
void mb_koopa_setup(struct MbActor *actor)
{
    actor->hFlip = actor->goesRight;
    mb_koopa_set_speed(actor);
    actor->vy = 0;
    mb_enemy_set_spawn_pos(actor);

    actor->boxX = 8;
    actor->boxY = 15;
    actor->boxW = 8;
    actor->boxH = 8;
    actor->untouchable = true;
    actor->onBack = false;
    actor->tile = 0x142;
    mb_koopa_set_palette(actor);

    actor->priority = 3;
    actor->tauntState = KOOPA_TAUNT;
    actor->kickedState = KOOPA_WALK;
    actor->onBump = mb_koopa_on_bump;
    actor->onPow = mb_koopa_on_pow;
    actor->onLastOne = mb_koopa_on_last_one;
    actor->state++;
}

/* KOOPA_LEAVE_PIPE */
void mb_koopa_leave_pipe(struct MbActor *actor)
{
    if (mb_enemy_leave_pipe(actor))
    {
        actor->priority = 2;
        actor->untouchable = false;
        actor->state = KOOPA_WALK;
        m4a_song_start(SONG_KOOPA);
    }
}

/* KOOPA_WALK */
void mb_koopa_walk(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;
    s32 vx = actor->vx;
    s32 vy = actor->vy;

    /* gravity pulls it down */
    vy += ENEMY_GRAVITY;

    /* at the edge it waits a moment, then comes round */
    if (x + vx < -(FIELD_MARGIN << 8) || x + vx > (FIELD_WIDTH - FIELD_MARGIN) << 8)
    {
        if (actor->edgeTimer == 0)
        {
            actor->edgeTimer = 8;
            actor->untouchable = true;
        }
        else
        {
            actor->edgeTimer--;

            if (actor->edgeTimer == 0)
            {
                actor->untouchable = false;
                x = mb_wrap_x(x, vx);
            }
        }
    }
    else
    {
        actor->untouchable = false;
        x = mb_wrap_x(x, vx);
    }

    y += vy;
    actor->x = x;
    actor->y = y;
    actor->vx = vx;
    actor->vy = vy;

    /* another actor in the way: it turns round and stops for a moment */
    if (!actor->inAir && gMb.game->findOverlap(actor) != NO_ACTOR)
    {
        actor->vx = -actor->vx;
        actor->goesRight ^= 1;
        actor->hFlip = actor->goesRight;
        actor->timer = 16;
        actor->tile = 0x148;
        actor->frame = 0;
        actor->frameTimer = 0;
        actor->state = KOOPA_TURN;
    }

    /* it lands on the floor below, or falls on */
    mb_koopa_land(actor);

    /* at a lower pipe it goes in */
    if (mb_enemy_at_lower_pipe(actor))
    {
        actor->vy = -0x170;
        actor->priority = 3;
        actor->untouchable = true;
        actor->state = KOOPA_ENTER_PIPE;
        mb_pipe_open_lower(actor);
    }
}

/* KOOPA_ENTER_PIPE */
void mb_koopa_enter_pipe(struct MbActor *actor)
{
    if (mb_enemy_enter_pipe(actor) == 1)
    {
        actor->hFlip ^= 1;
        actor->goesRight = actor->hFlip;
        mb_enemy_set_spawn_pos(actor);
        mb_koopa_set_speed(actor);

        actor->vy = 0;
        actor->boxY = 15;
        actor->boxH = 8;
        actor->isThing = false;
        actor->state = KOOPA_WAIT_PIPE;
    }
}

/* KOOPA_TURN: it has met another enemy and turns around on the spot. */
void mb_koopa_turn(struct MbActor *actor)
{
    u16 timer = actor->timer;

    timer--;
    actor->timer = timer;

    if (timer == 6)
        actor->tile = 0x148;
    else if (timer == 3)
        actor->tile = 0x146;

    if (timer == 0)
    {
        actor->tile = 0x142;
        actor->state = KOOPA_WALK;
    }
}

/* KOOPA_TAUNT: laughs at the player it has caught, then goes the other way. */
void mb_koopa_taunt(struct MbActor *actor)
{
    u16 timer = actor->timer;

    actor->tile = 0x14A;
    timer--;
    actor->timer = timer;

    if (timer == 0)
    {
        actor->goesRight = actor->hFlip ^= 1;
        mb_koopa_set_speed(actor);
        actor->tile = 0x142;
        actor->frame = 0;
        actor->frameTimer = 0;
        actor->state = KOOPA_WALK;
    }
}

/* While it walks, faster when it is angry */
void mb_koopa_animate_walk(struct MbActor *actor)
{
    u8 anger = actor->anger;
    u8 frame = actor->frame;
    u8 frameTimer = actor->frameTimer;

    if (!actor->inAir)
    {
        frameTimer++;
        if (frameTimer >= gKoopaWalkFrames[anger])
        {
            frameTimer = 0;
            frame++;
            if (frame > 2)
                frame = 0;

            actor->tile = gKoopaWalkTiles[frame];
            actor->frame = frame;
        }

        actor->frameTimer = frameTimer;
    }
}

/* In the frame in which it has become a shell it is drawn as one: a shell is only 16 pixels high. */
void mb_koopa_update(struct MbActor *actor)
{
    u16 tile;

    if (!gMb.game->frozen)
    {
        gKoopaStateTable[actor->state](actor);
        gKoopaAnimateTable[actor->state](actor);
    }

    tile = actor->tile;
    if (tile >= 0x2A6 && tile <= 0x2AA)
    {
        s32 y = actor->y;

        actor->y += 8 << 8;
        mb_actor_draw(actor);
        actor->y = y;
    }
    else if (tile != 0)
    {
        mb_actor_draw_tall(actor);
    }
}
