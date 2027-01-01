/* The Fighter Fly: it hops over the floors and can only be knocked over while it stands. */

#include "mario_bros/fighter_fly.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/cell_grid.h"
#include "mario_bros/enemy.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/pipe.h"
#include "mario_bros/song.h"
#include "mario_bros/sprite_list.h"

/* ==========================================================================
 * The fly's speed and colour
 * ========================================================================== */

/* By MbActor.anger; gravity */
const s32 gFlyGravity[3] = {
#include "data/mario_bros/fighter_fly/gFlyGravity.inc"
};

/* to the left and to the right */
const s32 gFlySpeed[3][2] = {
#include "data/mario_bros/fighter_fly/gFlySpeed.inc"
};

/* on the floors and at the bottom */
const s32 gFlyJumpSpeed[2][3] = {
#include "data/mario_bros/fighter_fly/gFlyJumpSpeed.inc"
};

const u8 gFlyPalettes[] = {
#include "data/mario_bros/fighter_fly/gFlyPalettes.inc"
};

/* frames between two jumps */
const u16 gFlyRestFrames[3] = {
#include "data/mario_bros/fighter_fly/gFlyRestFrames.inc"
};

const u16 gFlyWingTiles[4] = {
#include "data/mario_bros/fighter_fly/gFlyWingTiles.inc"
};

const u8 gFlyWingFrames[3] = {
#include "data/mario_bros/fighter_fly/gFlyWingFrames.inc"
};

/* on its back it kicks faster and faster */
const u8 gFlyKickFrames[] = {
#include "data/mario_bros/fighter_fly/gFlyKickFrames.inc"
};

MbActorFn *const gFlyStateTable[13] = {
#include "data/mario_bros/fighter_fly/gFlyStateTable.inc"
};

MbActorFn *const gFlyAnimateTable[13] = {
#include "data/mario_bros/fighter_fly/gFlyAnimateTable.inc"
};

void mb_fly_set_speed(struct MbActor *actor)
{
    u8 anger = actor->anger;
    u8 goesRight = actor->goesRight;

    if (anger > FLY_ANGER_MAX)
        anger = FLY_ANGER_MAX;
    actor->vx = gFlySpeed[anger][goesRight];
}

void mb_fly_set_jump_speed(struct MbActor *actor)
{
    u8 anger = actor->anger;

    if (anger > FLY_ANGER_MAX)
        anger = FLY_ANGER_MAX;

    if (actor->y < 464 << 8)
        actor->vy = gFlyJumpSpeed[0][anger];
    else
        actor->vy = gFlyJumpSpeed[1][anger];
}

void mb_fly_set_palette(struct MbActor *actor)
{
    u8 anger = actor->anger;

    if (anger > FLY_ANGER_MAX)
        anger = FLY_ANGER_MAX;
    actor->palette = gFlyPalettes[anger];
}

/* ==========================================================================
 * Hit from below and by the POW block
 * ========================================================================== */

/* The floor below the fly is hit at a cell of the bump: it falls on its back to the side of the bump. A fly
 * that already lies there gets on its feet again. */
void mb_fly_bump(struct MbActor *actor, u8 cell)
{
    /* the first hit knocks it on its back; it stays there for a while */
    if (!actor->onBack)
    {
        actor->state = FLY_KNOCKED_OVER;

        /* the lying time is shorter in later stages */
        if (gMb.level < LEVEL_SHORT_REST)
            actor->timer = 388;
        else
            actor->timer = 194;

        actor->vy = -0xE0;
        actor->onBack = true;
        actor->tile = 0x1B2;
        actor->frame = 0;

        /* it slides away from the side of the bump */
        if (cell >= CELL_BUMP_LEFT && cell <= CELL_BUMP_LEFT + 1)
        {
            actor->vx = -0x80;
            actor->hFlip = true;
            actor->goesRight = true;
        }
        else if (cell >= CELL_BUMP_RIGHT && cell <= CELL_BUMP_RIGHT + 1)
        {
            actor->vx = 0x80;
            actor->hFlip = false;
            actor->goesRight = false;
        }
        else
        {
            /* on a plain floor it slides back the way it came */
            if (actor->vx < 0)
                actor->vx = 0x80;
            else
                actor->vx = -0x80;

            actor->hFlip ^= 1;
        }

        mb_enemy_give_points(actor, POINTS_10);
    }
    else
    {
        /* a hit on its back turns it up: it gets on its feet */
        actor->state = FLY_TURNED_UP;
        actor->vy = -0xE0;
        actor->onBack = false;
        actor->tile = 0x1AE;

        /* it gets up facing away from the bump */
        if (cell >= CELL_BUMP_LEFT && cell <= CELL_BUMP_LEFT + 1)
        {
            actor->hFlip = false;
            actor->goesRight = false;
        }
        else if (cell >= CELL_BUMP_RIGHT && cell <= CELL_BUMP_RIGHT + 1)
        {
            actor->hFlip = true;
            actor->goesRight = true;
        }
        else
        {
            actor->hFlip = actor->goesRight;
        }

        /* its speed and colour are set again */
        mb_fly_set_speed(actor);
        mb_fly_set_palette(actor);
        actor->frame = 1;
    }

    /* in the air again; the timers start afresh */
    actor->inAir = true;
    actor->frameTimer = 0;
    actor->untouchable = false;
    actor->edgeTimer = 0;
    m4a_song_start(SONG_BUMP);
}

void mb_fly_on_bump(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;

    y = (y >> 8) + 16;
    x = (x >> 8) + 8;
    mb_fly_bump(actor, gMb.game->tileKindAt(x, y));
}

/* The POW block turns the fly over like a bump does. The first hit knocks it on its back, the next one
 * gets it up. */
void mb_fly_on_pow(struct MbActor *actor)
{
    if (!actor->onBack)
    {
        actor->state = FLY_KNOCKED_OVER;

        if (gMb.level < LEVEL_SHORT_REST)
            actor->timer = 388;
        else
            actor->timer = 194;

        actor->vy = -0xE0;
        actor->onBack = true;
        actor->tile = 0x1B2;
        actor->hFlip ^= 1;

        if (actor->vx < 0)
            actor->vx = 0x80;
        else
            actor->vx = -0x80;

        actor->frame = 0;
    }
    else
    {
        /* the second hit: it gets back on its feet, facing the way it walks */
        actor->state = FLY_TURNED_UP;
        actor->vy = -0xE0;
        actor->onBack = false;
        actor->tile = 0x1AE;
        actor->hFlip = actor->goesRight;
        mb_fly_set_speed(actor);
        mb_fly_set_palette(actor);
        actor->frame = 1;
    }

    actor->inAir = true;
    actor->frameTimer = 0;
}

/* ==========================================================================
 * Landing on the floor
 * ========================================================================== */

/* Lands the fly: moves it to the top of the floor under its feet and returns true; false when there is only
 * air. */
bool mb_fly_land(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;
    u8 cell;

    /* the floor is looked for just below the feet */
    y += 15 << 8;

    x = (x >> 8) + 8;
    cell = gMb.game->tileKindAt(x, y >> 8);

    /* the air and the background: no floor here */
    if ((cell >= CELL_BACKGROUND && cell <= CELL_BACKGROUND_LAST) || cell == CELL_AIR)
    {
        actor->inAir = true;
        return false;
    }

    /* a bump under its feet knocks it over */
    if (cell >= CELL_BUMP_LEFT && cell <= CELL_BUMP_RIGHT + 1)
    {
        mb_fly_bump(actor, cell);
        return false;
    }

    if (cell >= CELL_POW && cell <= CELL_POW_HIT_TWICE + 3)
    {
        /* some parts of the POW block do not hold the fly */
        if ((cell >= CELL_POW + 2 && cell <= CELL_POW + 3) || cell == CELL_POW_HIT_ONCE + 2 ||
            cell == CELL_POW_HIT_ONCE + 3 || cell == CELL_POW_HIT_TWICE + 2 || cell == CELL_POW_HIT_TWICE + 3)
        {
            actor->inAir = true;
            return false;
        }
    }
    else if (cell > CELL_SOLID_LAST)
    {
        actor->inAir = true;
        return false;
    }

    /* stuck in a cell it cannot stand on: it stays in the air */
    if (mb_actor_lift_out(actor, x, y, cell) == 1)
    {
        actor->inAir = true;
        return false;
    }

    /* it stands on the floor now */
    actor->inAir = false;
    actor->vy = 0;
    return true;
}

void mb_fly_on_last_one(struct MbActor *actor) {}

/* ==========================================================================
 * Setup, jumps, resting and the pipes
 * ========================================================================== */

/* FLY_SETUP */
void mb_fly_setup(struct MbActor *actor)
{
    actor->hFlip = actor->goesRight;
    mb_fly_set_speed(actor);
    actor->vy = 0;
    mb_enemy_set_spawn_pos(actor);

    actor->boxX = 8;
    actor->boxY = 8;
    actor->boxW = 6;
    actor->boxH = 6;
    actor->untouchable = true;
    actor->onBack = false;
    actor->tile = 0x1AC;
    mb_fly_set_palette(actor);

    actor->priority = 3;
    actor->shakeX = 0;
    actor->tauntState = FLY_TAUNT;
    actor->kickedState = FLY_KICKED;
    actor->onBump = mb_fly_on_bump;
    actor->onPow = mb_fly_on_pow;
    actor->onLastOne = mb_fly_on_last_one;
    actor->state++;
}

/* FLY_LEAVE_PIPE */
void mb_fly_leave_pipe(struct MbActor *actor)
{
    if (mb_enemy_leave_pipe(actor))
    {
        actor->priority = 2;
        actor->untouchable = false;
        actor->inAir = true;
        actor->state = FLY_JUMP;
        m4a_song_start(SONG_FIGHTER_FLY);
    }
}

/* FLY_JUMP */
void mb_fly_jump(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;
    s32 vx = actor->vx;
    s32 vy = actor->vy;

    /* the jump: gravity depends on how angry the fly is */
    actor->priority = 2;
    vy += gFlyGravity[actor->anger];

    /* at the edge it waits, then comes out on the other side */
    if (x + vx < -(FIELD_MARGIN << 8) || x + vx > (FIELD_WIDTH - FIELD_MARGIN) << 8)
    {
        if (actor->edgeTimer != 0)
        {
            actor->edgeTimer--;

            if (actor->edgeTimer == 0)
            {
                actor->untouchable = false;
                x = mb_wrap_x(x, vx);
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
        actor->edgeTimer = 0;
        actor->untouchable = false;
        x = mb_wrap_x(x, vx);
    }

    y += vy;
    actor->x = x;
    actor->y = y;
    actor->vx = vx;
    actor->vy = vy;

    /* another actor in the way: it turns round */
    if (gMb.game->findOverlap(actor) != NO_ACTOR)
    {
        actor->vx = 0;
        actor->goesRight ^= 1;
        actor->hFlip = actor->goesRight;
    }

    /* when it lands it rests, for a time that depends on its anger */
    if (mb_fly_land(actor))
    {
        actor->tile = 0x1B0;
        actor->timer = gFlyRestFrames[actor->anger];
        actor->state = FLY_REST;
    }
}

/* FLY_REST: stands on the floor until the next jump; at the lower pipe it goes in instead. */
void mb_fly_rest(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;
    s32 vy = actor->vy;
    u16 timer = actor->timer;

    /* gravity pulls it down onto the floor */
    actor->priority = 2;
    vy += ENEMY_GRAVITY;
    y += vy;
    actor->y = y;
    actor->vy = vy;

    /* another actor in the way: it turns round */
    if (mb_enemy_find_overlap(actor) != NO_ACTOR)
    {
        actor->goesRight ^= 1;
        actor->hFlip = actor->goesRight;
    }

    mb_fly_land(actor);

    /* on the floor the rest counts down */
    if (!actor->inAir)
    {
        timer--;
        actor->timer = timer;

        /* the rest is over: the next move is chosen */
        if (timer == 0)
        {
            mb_fly_set_speed(actor);

            /* at the bottom, on the side of a pipe, it goes into the pipe */
            if (y >= 464 << 8 && ((x < 64 << 8 && !actor->goesRight) || (x > 192 << 8 && actor->goesRight)))
            {
                actor->vy = -0x1B0;
                actor->priority = 3;
                actor->untouchable = true;
                actor->state = FLY_ENTER_PIPE;
                actor->vx = gFlySpeed[0][actor->goesRight];
            }
            else
            {
                /* otherwise it jumps again */
                mb_fly_set_jump_speed(actor);
                actor->tile = 0x1AC;
                actor->frame = 0;
                actor->frameTimer = 0;
                actor->state = FLY_JUMP;
            }
        }
    }
}

/* FLY_ENTER_PIPE */
void mb_fly_enter_pipe(struct MbActor *actor)
{
    s32 x = actor->x >> 8;

    if (actor->shakeX == 0 && (x == 48 || x == 208))
    {
        mb_pipe_open_lower(actor);
        actor->shakeX = 1;
    }

    if (mb_enemy_enter_pipe(actor) == 1)
    {
        actor->goesRight ^= 1;
        actor->hFlip = actor->goesRight;
        mb_enemy_set_spawn_pos(actor);
        mb_fly_set_speed(actor);
        actor->vy = 0;
        actor->state = FLY_WAIT_PIPE;
        actor->shakeX = 0;
    }
}

/* ==========================================================================
 * Lying on its back, turning up and kicks
 * ========================================================================== */

/* FLY_KNOCKED_OVER */
void mb_fly_knocked_over(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;
    s32 vx = actor->vx;
    s32 vy = actor->vy;

    vy += 7;
    x = mb_wrap_x(x, vx);
    y += vy;
    actor->x = x;
    actor->y = y;
    actor->vx = vx;
    actor->vy = vy;

    if (vy > 0)
        mb_fly_land(actor);

    if (!actor->inAir)
    {
        actor->vy = 0;
        actor->state = FLY_ON_BACK;
    }
}

/* FLY_ON_BACK: after a while it gets up and is angrier than before. */
void mb_fly_on_back(struct MbActor *actor)
{
    s32 y = actor->y;
    s32 vy = actor->vy;
    u16 timer = actor->timer;

    vy += ENEMY_GRAVITY;
    y += vy;
    actor->y = y;
    actor->vy = vy;
    mb_fly_land(actor);

    timer--;
    actor->timer = timer;

    /* time is up: it gets up; its anger goes up, to a maximum */
    if (timer == 0)
    {
        if (actor->anger < FLY_ANGER_MAX)
            actor->anger++;

        /* the palette shows its anger */
        mb_fly_set_palette(actor);
        actor->goesRight ^= 1;
        actor->hFlip = actor->goesRight;
        actor->onBack = false;
        mb_fly_set_speed(actor);
        mb_fly_set_jump_speed(actor);

        /* the jump picture: it gets up by jumping */
        actor->tile = 0x1AC;
        actor->frame = 0;
        actor->frameTimer = 0;
        actor->state = FLY_JUMP;
    }

    actor->untouchable = false;
}

/* FLY_TURNED_UP */
void mb_fly_turned_up(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;
    s32 vx = actor->vx;
    s32 vy = actor->vy;

    vy += 7;
    x = mb_wrap_x(x, vx);
    y += vy;
    actor->x = x;
    actor->y = y;
    actor->vx = vx;
    actor->vy = vy;

    if (vy >= 0)
        actor->state = FLY_JUMP;
}

/* FLY_KICKED */
void mb_fly_kicked(struct MbActor *actor)
{
    actor->tile = 0x1B8;
    actor->frame = 0;
    actor->frameTimer = 0;
    actor->state++;
}

/* FLY_FALL_OUT */
void mb_fly_fall_out(struct MbActor *actor)
{
    mb_actor_fall_out(actor, FLY_GONE);
}

/* FLY_TAUNT: laughs at the player it has caught, then goes the other way. */
void mb_fly_taunt(struct MbActor *actor)
{
    u16 timer = actor->timer;

    actor->tile = 0x1B6;
    timer--;
    actor->timer = timer;

    if (timer == 0)
    {
        actor->goesRight = actor->hFlip ^= 1;
        mb_fly_set_speed(actor);
        actor->tile = 0x1AC;
        actor->frame = 0;
        actor->frameTimer = 0;
        actor->state = FLY_JUMP;
    }
}

/* ==========================================================================
 * Animation of the fly and its update
 * ========================================================================== */

/* FLY_JUMP: moves the wings, faster when it is angry */
void mb_fly_animate_jump(struct MbActor *actor)
{
    u8 anger = actor->anger;
    u8 frame = actor->frame;
    u8 frameTimer = actor->frameTimer;

    frameTimer++;
    if (frameTimer >= gFlyWingFrames[anger])
    {
        frameTimer = 0;
        frame++;
        frame &= 3;
        actor->frame = frame;
        actor->tile = gFlyWingTiles[frame];
    }

    actor->frameTimer = frameTimer;
}

/* FLY_LEAVE_PIPE and FLY_ENTER_PIPE */
void mb_fly_animate_pipe(struct MbActor *actor)
{
    u8 frame = actor->frame;
    u8 frameTimer = actor->frameTimer;

    frameTimer++;
    if (frameTimer >= 8)
    {
        frameTimer = 0;
        frame++;
        frame &= 3;
        actor->frame = frame;
        actor->tile = gFlyWingTiles[frame];
    }

    actor->frameTimer = frameTimer;
}

/* FLY_ON_BACK: moves its legs; it changes its colour two seconds before it gets up. */
void mb_fly_animate_on_back(struct MbActor *actor)
{
    u8 anger = actor->anger;
    u8 frame = actor->frame;
    u8 frameTimer = actor->frameTimer;
    u16 timer = actor->timer;
    u8 frames;

    frameTimer++;
    frames = gFlyKickFrames[frame];
    if (gMb.level >= LEVEL_SHORT_REST)
        frames >>= 1;

    if (frameTimer >= frames)
    {
        frameTimer = 0;
        frame++;
        actor->tile ^= 0x1B2 ^ 0x1B4;
    }

    if (timer == 120 && anger < FLY_ANGER_MAX)
    {
        anger++;
        actor->palette = gFlyPalettes[anger];
    }

    actor->frame = frame;
    actor->frameTimer = frameTimer;
}

void mb_fly_update(struct MbActor *actor)
{
    if (!gMb.game->frozen)
    {
        gFlyStateTable[actor->state](actor);
        gFlyAnimateTable[actor->state](actor);
    }

    if (actor->tile != 0)
    {
        if (actor->state != FLY_FALL_OUT)
            mb_actor_draw(actor);
        else
            mb_actor_draw_spinning(actor);
    }
}
