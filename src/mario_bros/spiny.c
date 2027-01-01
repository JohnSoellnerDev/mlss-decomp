/* The Spiny: it cannot be jumped on. A hit from below turns it on its back, then it can be kicked away. */

#include "mario_bros/spiny.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/cell_grid.h"
#include "mario_bros/enemy.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/pipe.h"
#include "mario_bros/song.h"
#include "mario_bros/sprite_list.h"

/* ==========================================================================
 * Hits, landing and speed
 * ========================================================================== */

/* By MbActor.anger; to the left and to the right */
const s32 gSpinySpeed[SPINY_ANGER_MAX + 1][2] = {
#include "data/mario_bros/spiny/gSpinySpeed.inc"
};

const u8 gSpinyPalettes[SPINY_ANGER_MAX + 1] = {
#include "data/mario_bros/spiny/gSpinyPalettes.inc"
};

const u16 gSpinyWalkTiles[3] = {
#include "data/mario_bros/spiny/gSpinyWalkTiles.inc"
};

const u8 gSpinyWalkFrames[SPINY_ANGER_MAX + 1] = {
#include "data/mario_bros/spiny/gSpinyWalkFrames.inc"
};

/* on its back it kicks faster and faster */
const u8 gSpinyKickFrames[] = {
#include "data/mario_bros/spiny/gSpinyKickFrames.inc"
};

const u16 gSpinyTurnTiles[4] = {
#include "data/mario_bros/spiny/gSpinyTurnTiles.inc"
};

MbActorFn *const gSpinyStateTable[13] = {
#include "data/mario_bros/spiny/gSpinyStateTable.inc"
};

MbActorFn *const gSpinyAnimateTable[13] = {
#include "data/mario_bros/spiny/gSpinyAnimateTable.inc"
};

void mb_spiny_set_speed(struct MbActor *actor)
{
    u8 anger = actor->anger;
    u8 goesRight = actor->goesRight;

    anger &= 3;
    goesRight &= 1;
    actor->vx = gSpinySpeed[anger][goesRight];
}

void mb_spiny_set_palette(struct MbActor *actor)
{
    u8 anger = actor->anger;

    anger &= 3;
    actor->palette = gSpinyPalettes[anger];
}

/* The floor below it is hit at a cell of the bump: it falls on its back to that side. A Spiny that already
 * lies there gets on its feet again. */
void mb_spiny_bump(struct MbActor *actor, u8 cell)
{
    /* on its feet: a hit knocks it over; on its back it gets up again */
    if (!actor->onBack)
    {
        actor->state = SPINY_KNOCKED_OVER;
        actor->timer = 452;

        /* on its back for less time in the later levels */
        if (gMb.level < LEVEL_SHORT_REST)
            actor->timer = 452;
        else
            actor->timer = 226;

        /* on its back: the picture is flipped over */
        actor->onBack = true;
        actor->boxY = 9;
        actor->tile = 0x138;
        actor->vFlip = true;

        /* the bump on the left sends it to the right */
        if (cell >= CELL_BUMP_LEFT && cell <= CELL_BUMP_LEFT + 1)
        {
            if (actor->vx > 0)
                actor->vx = -actor->vx;

            actor->hFlip = true;
            actor->goesRight = true;
        }
        else if (cell >= CELL_BUMP_RIGHT && cell <= CELL_BUMP_RIGHT + 1)
        {
            if (actor->vx < 0)
                actor->vx = -actor->vx;

            actor->hFlip = false;
            actor->goesRight = false;
        }
        else
        {
            /* from the middle of the floor it stays in place and turns round */
            actor->vx = 0;
            actor->hFlip ^= 1;
        }

        /* knocking it over gives 10 points */
        mb_enemy_give_points(actor, POINTS_10);
    }
    else
    {
        /* it gets up on its feet and hops */
        actor->state = SPINY_HOP;
        actor->onBack = false;
        actor->boxY = 9;
        actor->tile = 0x136;
        actor->vFlip = false;

        if (cell >= CELL_BUMP_LEFT && cell <= CELL_BUMP_LEFT + 1)
        {
            if (actor->vx > 0)
                actor->vx = -actor->vx;

            actor->hFlip = false;
            actor->goesRight = false;
        }
        else if (cell >= CELL_BUMP_RIGHT && cell <= CELL_BUMP_RIGHT + 1)
        {
            if (actor->vx < 0)
                actor->vx = -actor->vx;

            actor->hFlip = true;
            actor->goesRight = true;
        }
        else
        {
            actor->vx = 0;
            actor->hFlip = actor->goesRight;
        }

        /* the last one left does its own thing; the others set their palette */
        if (gMb.game->targetsLeft == 1)
            actor->onLastOne(actor);
        else
            mb_spiny_set_palette(actor);
    }

    /* it is thrown up into the air */
    actor->vy = -0x200;
    actor->inAir = true;
    actor->frame = 0;
    actor->frameTimer = 0;
    actor->untouchable = false;
    actor->edgeTimer = 0;
    m4a_song_start(SONG_BUMP);
}

void mb_spiny_on_bump(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;

    y = (y >> 8) + actor->boxY + 7;
    x = (x >> 8) + 8;
    mb_spiny_bump(actor, gMb.game->tileKindAt(x, y));
}

/* The POW block: a Spiny on its feet is knocked over, one on its back gets up and hops. Both jump up into
 * the air. */
void mb_spiny_on_pow(struct MbActor *actor)
{
    if (!actor->onBack)
    {
        actor->state = SPINY_KNOCKED_OVER;

        /* knocked over: it lies on its back for a while */
        if (gMb.level < LEVEL_SHORT_REST)
            actor->timer = 452;
        else
            actor->timer = 226;

        actor->onBack = true;
        actor->boxY = 9;
        actor->tile = 0x138;
        actor->vFlip = true;
        actor->hFlip ^= 1;
    }
    else
    {
        /* it gets up on its feet again */
        actor->state = SPINY_HOP;
        actor->onBack = false;
        actor->boxY = 9;
        actor->vFlip = false;
        actor->hFlip = actor->goesRight;
        actor->tile = 0x136;
        actor->shakeX = 0;

        if (gMb.game->targetsLeft == 1)
            actor->onLastOne(actor);
        else
            mb_spiny_set_palette(actor);
    }

    /* it stops walking while it jumps */
    actor->vx = 0;
    actor->vy = -0x200;
    actor->inAir = true;
    actor->frame = 0;
    actor->frameTimer = 0;

    /* a wait at the edge of the field ends */
    if (actor->edgeTimer != 0)
    {
        actor->edgeTimer = 0;
        actor->untouchable = false;
    }
}

/* Lands it on the floor under its feet or lets it fall on. */
void mb_spiny_land(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;
    u8 cell;

    /* the cell under its feet */
    y += (actor->boxY + 6) << 8;

    x = (x >> 8) + 8;
    cell = gMb.game->tileKindAt(x, y >> 8);

    /* in the air or in the background: it keeps falling */
    if ((cell >= CELL_BACKGROUND && cell <= CELL_BACKGROUND_LAST) || cell == CELL_AIR)
    {
        actor->inAir = true;
        return;
    }

    /* a bump: a falling Spiny is knocked over by it */
    if (cell >= CELL_BUMP_LEFT && cell <= CELL_BUMP_RIGHT + 1)
    {
        if (actor->vy > 0)
        {
            if (actor->edgeTimer != 0)
            {
                actor->edgeTimer = 0;
                actor->untouchable = false;
            }

            mb_spiny_bump(actor, cell);
        }

        return;
    }

    /* the POW block: on these parts it keeps falling */
    if (cell >= CELL_POW && cell <= CELL_POW_HIT_TWICE + 3)
    {
        if ((cell >= CELL_POW + 2 && cell <= CELL_POW + 3) || cell == CELL_POW_HIT_ONCE + 2 ||
            cell == CELL_POW_HIT_ONCE + 3 || cell == CELL_POW_HIT_TWICE + 2 || cell == CELL_POW_HIT_TWICE + 3)
        {
            actor->inAir = true;
            return;
        }
    }
    else if (cell > CELL_SOLID_LAST)
    {
        actor->inAir = true;
        return;
    }

    /* inside a block: it is lifted out of it and stays in the air */
    if (mb_actor_lift_out(actor, x, y, cell) == 1)
    {
        actor->inAir = true;
        return;
    }

    /* it stands on the floor now */
    actor->inAir = false;
    actor->vy = 0;
}

/* The last enemy goes at full speed. */
void mb_spiny_on_last_one(struct MbActor *actor)
{
    if (!actor->onBack && actor->anger < SPINY_ANGER_MAX)
    {
        actor->anger = SPINY_ANGER_MAX;
        mb_spiny_set_palette(actor);
        mb_spiny_set_speed(actor);
    }
}

/* ==========================================================================
 * Pipes and walking
 * ========================================================================== */

/* SPINY_SETUP */
void mb_spiny_setup(struct MbActor *actor)
{
    if (gMb.game->targetsLeft == 1)
        actor->anger = 2;

    actor->hFlip = actor->goesRight;
    mb_spiny_set_speed(actor);
    actor->vy = 0;
    mb_enemy_set_spawn_pos(actor);

    actor->boxX = 8;
    actor->boxY = 9;
    actor->boxW = 6;
    actor->boxH = 6;
    actor->untouchable = true;
    actor->onBack = false;
    actor->tile = 0x136;
    mb_spiny_set_palette(actor);

    actor->priority = 3;
    actor->tauntState = SPINY_TAUNT;
    actor->kickedState = SPINY_KICKED;
    actor->onBump = mb_spiny_on_bump;
    actor->onPow = mb_spiny_on_pow;
    actor->onLastOne = mb_spiny_on_last_one;
    actor->state = SPINY_WAIT_PIPE;
}

/* SPINY_LEAVE_PIPE */
void mb_spiny_leave_pipe(struct MbActor *actor)
{
    if (mb_enemy_leave_pipe(actor))
    {
        actor->priority = 2;
        actor->untouchable = false;
        actor->inAir = true;
        actor->state = SPINY_WALK;
        m4a_song_start(SONG_KOOPA);
    }
}

/* SPINY_WALK */
void mb_spiny_walk(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;
    s32 vx = actor->vx;
    s32 vy = actor->vy;

    /* walking: gravity pulls it down */
    actor->priority = 2;
    vy += ENEMY_GRAVITY;

    /* at the edge of the field it waits, then comes out on the other side */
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
        /* back inside the field: it can be hit again */
        actor->edgeTimer = 0;
        actor->untouchable = false;
        x = mb_wrap_x(x, vx);
    }

    /* it moves up or down by its speed */
    y += vy;
    actor->x = x;
    actor->y = y;
    actor->vx = vx;
    actor->vy = vy;

    /* it bumps into another enemy: it turns round */
    if (!actor->inAir && gMb.game->findOverlap(actor) != NO_ACTOR)
    {
        actor->vx = -actor->vx;
        actor->hFlip = actor->goesRight;
        actor->goesRight ^= 1;
        actor->timer = 24;
        actor->tile = 0x13C;
        actor->frame = 0;
        actor->frameTimer = 0;
        actor->state = SPINY_TURN;
    }

    /* it lands, or goes on falling */
    mb_spiny_land(actor);

    /* it reaches the lower pipe: it hops into it */
    if (mb_enemy_at_lower_pipe(actor))
    {
        actor->vy = -0x1B0;
        actor->priority = 3;
        actor->untouchable = true;
        actor->state = SPINY_ENTER_PIPE;
        mb_pipe_open_lower(actor);
    }
}

/* SPINY_ENTER_PIPE */
void mb_spiny_enter_pipe(struct MbActor *actor)
{
    if (mb_enemy_enter_pipe(actor) == 1)
    {
        actor->hFlip ^= 1;
        actor->goesRight = actor->hFlip;
        mb_enemy_set_spawn_pos(actor);
        mb_spiny_set_speed(actor);
        actor->vy = 0;
        actor->state = SPINY_WAIT_PIPE;
    }
}

/* ==========================================================================
 * On its back, hops, turns and kicks
 * ========================================================================== */

/* SPINY_KNOCKED_OVER */
void mb_spiny_knocked_over(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;
    s32 vx = actor->vx;
    s32 vy = actor->vy;

    vy += ENEMY_GRAVITY;
    x = mb_wrap_x(x, vx);
    y += vy;
    actor->x = x;
    actor->y = y;
    actor->vx = vx;
    actor->vy = vy;
    mb_spiny_land(actor);

    if (!actor->inAir)
    {
        actor->vy = 0;
        actor->state = SPINY_ON_BACK;
    }
}

/* SPINY_ON_BACK: after a while it gets up and is faster than before. */
void mb_spiny_on_back(struct MbActor *actor)
{
    s32 y = actor->y;
    s32 vy = actor->vy;
    u16 timer = actor->timer;

    /* on its back it still falls to the floor */
    vy += ENEMY_GRAVITY;
    y += vy;
    actor->y = y;
    actor->vy = vy;
    mb_spiny_land(actor);

    timer--;
    actor->timer = timer;

    if (timer == 0)
    {
        /* each time it gets up it is angrier, up to the top anger */
        if (actor->anger < SPINY_ANGER_MAX - 1)
            actor->anger++;

        mb_spiny_set_palette(actor);
        actor->goesRight ^= 1;
        actor->hFlip = actor->goesRight;
        actor->onBack = false;
        actor->boxY = 9;

        mb_spiny_set_speed(actor);
        actor->tile = 0x136;
        actor->vFlip = false;
        actor->frame = 0;
        actor->frameTimer = 0;
        actor->state = SPINY_WALK;
        actor->shakeX = 0;

        /* when it is the last enemy left, it calls its last-one function */
        if (gMb.game->targetsLeft == 1)
            actor->onLastOne(actor);
    }
}

/* SPINY_HOP */
void mb_spiny_hop(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;
    s32 vx = actor->vx;
    s32 vy = actor->vy;

    vy += ENEMY_GRAVITY;
    x = mb_wrap_x(x, vx);
    y += vy;

    actor->x = x;
    actor->y = y;
    actor->vx = vx;
    actor->vy = vy;
    actor->shakeX = 0;
    mb_spiny_land(actor);

    if (!actor->inAir)
    {
        mb_spiny_set_speed(actor);
        actor->state = SPINY_WALK;
    }
}

/* SPINY_TURN: it has met another enemy and turns around on the spot. */
void mb_spiny_turn(struct MbActor *actor)
{
    u16 timer = actor->timer;
    s32 x, y;
    u8 cell;

    timer--;
    actor->timer = timer;

    if (timer == 0)
    {
        actor->tile = 0x136;
        actor->frame = 0;
        actor->frameTimer = 0;
        actor->state = SPINY_WALK;
    }

    y = actor->y + ((actor->boxY + 6) << 8);
    x = (actor->x >> 8) + 8;
    cell = gMb.game->tileKindAt(x, (y >> 8) + 1);
    if (cell >= CELL_BUMP_LEFT && cell <= CELL_BUMP_RIGHT + 1)
        mb_spiny_bump(actor, cell);
}

/* SPINY_KICKED */
void mb_spiny_kicked(struct MbActor *actor)
{
    actor->tile = 0x136;
    actor->frame = 2;
    actor->frameTimer = 0;
    actor->state++;
}

/* SPINY_FALL_OUT */
void mb_spiny_fall_out(struct MbActor *actor)
{
    mb_actor_fall_out(actor, SPINY_GONE);
}

/* ==========================================================================
 * Taunt, animations and the update
 * ========================================================================== */

/* SPINY_TAUNT: stops at the player it has caught, then goes the other way. */
void mb_spiny_taunt(struct MbActor *actor)
{
    u16 timer = actor->timer;

    timer--;
    actor->timer = timer;

    if (timer == 0)
    {
        actor->goesRight = actor->hFlip ^= 1;
        mb_spiny_set_speed(actor);
        actor->tile = 0x136;
        actor->frame = 0;
        actor->frameTimer = 0;
        actor->state = SPINY_WALK;
    }
}

/* While it walks, faster when it is angry */
void mb_spiny_animate_walk(struct MbActor *actor)
{
    u8 anger = actor->anger;
    u8 frame = actor->frame;
    u8 frameTimer = actor->frameTimer;

    if (!actor->inAir)
    {
        frameTimer++;
        if (actor->state == SPINY_LEAVE_PIPE)
            anger = 0;

        if (frameTimer >= gSpinyWalkFrames[anger])
        {
            frameTimer = 0;
            frame++;
            if (frame > 2)
                frame = 0;
            actor->tile = gSpinyWalkTiles[frame];
        }

        actor->frame = frame;
        actor->frameTimer = frameTimer;
    }
}

/* SPINY_ON_BACK: moves its legs; two seconds before it gets up it changes its colour and shakes. */
void mb_spiny_animate_on_back(struct MbActor *actor)
{
    u8 anger = actor->anger;
    u8 frame = actor->frame;
    u8 frameTimer = actor->frameTimer;
    u16 timer = actor->timer;

    /* the legs move only while it is on the floor */
    if (!actor->inAir)
    {
        u8 frames;

        frameTimer++;
        frames = gSpinyKickFrames[frame];
        if (gMb.level >= LEVEL_SHORT_REST)
            frames >>= 1;

        if (frameTimer >= frames)
        {
            frameTimer = 0;
            frame++;
            actor->tile ^= 0x138 ^ 0x13A;
        }

        /* the last 120 frames before it gets up */
        if (timer <= 120)
        {
            if (timer == 120 && anger < SPINY_ANGER_MAX)
            {
                anger++;
                actor->palette = gSpinyPalettes[anger];
            }

            /* it shakes left and right, switching every four frames */
            if (gMb.frameCounter & 4)
                actor->shakeX = 1;
            else
                actor->shakeX = 0;
        }

        actor->frame = frame;
        actor->frameTimer = frameTimer;
    }
}

/* SPINY_TURN: from the third picture on it looks to the other side. */
void mb_spiny_animate_turn(struct MbActor *actor)
{
    u8 frame = actor->frame;
    u8 frameTimer = actor->frameTimer;

    frameTimer++;
    if (frameTimer > 5)
    {
        frameTimer = 0;

        if (frame < 3)
        {
            frame++;
            if (frame == 2)
                actor->hFlip ^= 1;
        }

        actor->tile = gSpinyTurnTiles[frame];
    }

    actor->frame = frame;
    actor->frameTimer = frameTimer;
}

/* On its back it is drawn four pixels lower. */
void mb_spiny_update(struct MbActor *actor)
{
    if (!gMb.game->frozen)
    {
        gSpinyStateTable[actor->state](actor);
        gSpinyAnimateTable[actor->state](actor);
    }

    if (actor->tile != 0)
    {
        if (actor->state != SPINY_FALL_OUT)
        {
            s32 y = actor->y;

            if (actor->vFlip)
                actor->y = y + (4 << 8);

            mb_actor_draw(actor);
            actor->y = y;
        }
        else
        {
            mb_actor_draw_spinning(actor);
        }
    }
}
