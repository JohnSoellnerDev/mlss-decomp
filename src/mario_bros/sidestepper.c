/* The Sidestepper: a crab that has to be hit twice. The first hit only makes it angry and faster. */

#include "mario_bros/sidestepper.h"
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

/* by anger, one more after the first hit; to the left and to the right */
const s32 gSidestepperSpeed[4][2] = {
#include "data/mario_bros/sidestepper/gSidestepperSpeed.inc"
};

/* by anger */
const u8 gSidestepperPalettes[] = {
#include "data/mario_bros/sidestepper/gSidestepperPalettes.inc"
};

/* A turn has four pictures. */
const u16 gSidestepperTurnTiles[4] = {
#include "data/mario_bros/sidestepper/gSidestepperTurnTiles.inc"
};

const u8 gSidestepperTurnFlip[4] = {
#include "data/mario_bros/sidestepper/gSidestepperTurnFlip.inc"
};

/* By MbSidestepperWork.angry */
const u16 gSidestepperStandTiles[2] = {
#include "data/mario_bros/sidestepper/gSidestepperStandTiles.inc"
};

const u16 gSidestepperLaughTiles[2] = {
#include "data/mario_bros/sidestepper/gSidestepperLaughTiles.inc"
};

const u16 gSidestepperStandTiles2[2] = {
#include "data/mario_bros/sidestepper/gSidestepperStandTiles2.inc"
};

const u16 gSidestepperWalkTiles[2][3] = {
#include "data/mario_bros/sidestepper/gSidestepperWalkTiles.inc"
};

/* by anger */
const u8 gSidestepperWalkFrames[3] = {
#include "data/mario_bros/sidestepper/gSidestepperWalkFrames.inc"
};

/* on its back it kicks faster and faster */
const u8 gSidestepperKickFrames[] = {
#include "data/mario_bros/sidestepper/gSidestepperKickFrames.inc"
};

/* the same again, not used */
const u16 gSidestepperTurnTiles2[4] = {
#include "data/mario_bros/sidestepper/gSidestepperTurnTiles2.inc"
};

const u8 gSidestepperTurnFlip2[4] = {
#include "data/mario_bros/sidestepper/gSidestepperTurnFlip2.inc"
};

MbActorFn *const gSidestepperStateTable[13] = {
#include "data/mario_bros/sidestepper/gSidestepperStateTable.inc"
};

MbActorFn *const gSidestepperAnimateTable[13] = {
#include "data/mario_bros/sidestepper/gSidestepperAnimateTable.inc"
};

void mb_sidestepper_set_speed(struct MbActor *actor)
{
    u8 anger = actor->anger;
    u8 goesRight = actor->goesRight;

    anger += actor->work.sidestepper->angry;
    if (anger > 3)
        anger = 3;
    actor->vx = gSidestepperSpeed[anger][goesRight];
}

void mb_sidestepper_set_palette(struct MbActor *actor)
{
    u8 anger = actor->anger;

    if (anger > SIDESTEPPER_ANGER_MAX)
        anger = SIDESTEPPER_ANGER_MAX;
    actor->palette = gSidestepperPalettes[anger];
}

/* The floor below it is hit at a cell of the bump: the first hit makes it angry, the second one turns it on
 * its back and the third one puts it on its feet again. It moves to the side of the bump. */
void mb_sidestepper_bump(struct MbActor *actor, u8 cell)
{
    /* on its feet: a hit makes it angry, the next hit knocks it over */
    if (!actor->onBack)
    {
        if (!actor->work.sidestepper->angry)
        {
            /* angry now, and it hops off the floor */
            actor->state = SIDESTEPPER_HOP;
            actor->work.sidestepper->angry = true;
            actor->tile = 0x17A;

            /* the bump on the left: it walks on to the left */
            if (cell >= CELL_BUMP_LEFT && cell <= CELL_BUMP_LEFT + 1)
            {
                if (actor->vx > 0)
                    actor->vx = -actor->vx;
            }
            else if (cell >= CELL_BUMP_RIGHT && cell <= CELL_BUMP_RIGHT + 1)
            {
                if (actor->vx < 0)
                    actor->vx = -actor->vx;
            }
            else
            {
                actor->vx = 0;
            }
        }
        else
        {
            /* knocked over: it lies on its back for a while */
            actor->state = SIDESTEPPER_KNOCKED_OVER;

            /* on its back longer in the early levels, less in the later ones */
            if (gMb.level < LEVEL_SHORT_REST)
                actor->timer = 464;
            else
                actor->timer = 232;

            actor->onBack = true;
            actor->tile = 0x1A0;
            actor->frame = 0;
            actor->frameTimer = 0;

            /* the bump on the left pushes it to the right */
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
                actor->vx = 0;
                actor->hFlip ^= 1;
            }

            /* the hit that knocks it over is worth 10 points */
            mb_enemy_give_points(actor, POINTS_10);
        }
    }
    else
    {
        /* on its back: a hit from below puts it on its feet again */
        actor->state = SIDESTEPPER_HOP;
        actor->onBack = false;
        actor->work.sidestepper->angry = false;
        actor->tile = 0x170;
        actor->frame = 0;
        actor->frameTimer = 0;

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
            mb_sidestepper_set_palette(actor);
    }

    /* the bump throws it up into the air */
    actor->vy = -0x200;
    actor->inAir = true;
    actor->untouchable = false;
    actor->edgeTimer = 0;
    m4a_song_start(SONG_BUMP);
}

void mb_sidestepper_on_bump(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;

    y = (y >> 8) + 16;
    x = (x >> 8) + 8;
    mb_sidestepper_bump(actor, gMb.game->tileKindAt(x, y));
}

/* The POW block: a Sidestepper on its feet gets angry or is knocked over, one on its back gets up. Then it
 * hops. */
void mb_sidestepper_on_pow(struct MbActor *actor)
{
    if (!actor->onBack)
    {
        if (!actor->work.sidestepper->angry)
        {
            actor->state = SIDESTEPPER_HOP;
            actor->work.sidestepper->angry = true;
            actor->tile = 0x17A;
        }
        else
        {
            actor->state = SIDESTEPPER_KNOCKED_OVER;

            if (gMb.level < LEVEL_SHORT_REST)
                actor->timer = 464;
            else
                actor->timer = 232;

            actor->onBack = true;
            actor->tile = 0x1A0;
            actor->hFlip ^= 1;
            actor->frame = 0;
            actor->frameTimer = 0;
        }
    }
    else
    {
        /* on its back: it gets up again and hops */
        actor->state = SIDESTEPPER_HOP;
        actor->onBack = false;
        actor->work.sidestepper->angry = false;
        actor->tile = 0x170;
        actor->hFlip = actor->goesRight;
        actor->frame = 0;
        actor->frameTimer = 0;

        if (gMb.game->targetsLeft == 1)
            actor->onLastOne(actor);
        else
            mb_sidestepper_set_palette(actor);
    }

    /* it stops walking while it hops */
    actor->vx = 0;
    actor->vy = -0x200;
    actor->inAir = true;

    /* a wait at the edge of the field ends, so it can be hit again */
    if (actor->edgeTimer != 0)
    {
        actor->edgeTimer = 0;
        actor->untouchable = false;
    }
}

/* Lands it on the floor under its feet or lets it fall on. */
void mb_sidestepper_land(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;
    u8 cell;

    /* the cell under its feet */
    y += 15 << 8;

    x = (x >> 8) + 8;
    cell = gMb.game->tileKindAt(x, y >> 8);

    /* in the air or in the background: it keeps falling */
    if ((cell >= CELL_BACKGROUND && cell <= CELL_BACKGROUND_LAST) || cell == CELL_AIR)
    {
        actor->inAir = true;
        return;
    }

    /* a bump: a falling Sidestepper is hit by it */
    if (cell >= CELL_BUMP_LEFT && cell <= CELL_BUMP_RIGHT + 1)
    {
        if (actor->vy > 0)
        {
            if (actor->edgeTimer != 0)
            {
                actor->edgeTimer = 0;
                actor->untouchable = false;
            }

            mb_sidestepper_bump(actor, cell);
        }

        return;
    }

    /* the POW block: on these parts it does not stand, it keeps falling */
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
void mb_sidestepper_on_last_one(struct MbActor *actor)
{
    if (!actor->onBack && actor->anger < SIDESTEPPER_ANGER_MAX)
    {
        actor->anger = SIDESTEPPER_ANGER_MAX;
        mb_sidestepper_set_palette(actor);
        mb_sidestepper_set_speed(actor);
    }
}

/* ==========================================================================
 * Pipes and walking
 * ========================================================================== */

/* SIDESTEPPER_SETUP */
void mb_sidestepper_setup(struct MbActor *actor)
{
    if (!actor->work.sidestepper)
        actor->work.sidestepper = mb_heap_alloc(&gMb.heap, sizeof(struct MbSidestepperWork));
    if (gMb.game->targetsLeft == 1)
        actor->anger = SIDESTEPPER_ANGER_MAX;

    actor->hFlip = actor->goesRight;
    actor->work.sidestepper->angry = false;
    mb_sidestepper_set_speed(actor);
    actor->vy = 0;
    mb_enemy_set_spawn_pos(actor);

    actor->boxX = 8;
    actor->boxY = 8;
    actor->boxW = 5;
    actor->boxH = 6;
    actor->untouchable = true;
    actor->onBack = false;
    actor->tile = 0x170;
    mb_sidestepper_set_palette(actor);

    actor->priority = 3;
    actor->tauntState = SIDESTEPPER_TAUNT;
    actor->kickedState = SIDESTEPPER_KICKED;
    actor->onBump = mb_sidestepper_on_bump;
    actor->onPow = mb_sidestepper_on_pow;
    actor->onLastOne = mb_sidestepper_on_last_one;
    actor->state = SIDESTEPPER_WAIT_PIPE;
}

/* SIDESTEPPER_LEAVE_PIPE */
void mb_sidestepper_leave_pipe(struct MbActor *actor)
{
    if (mb_enemy_leave_pipe(actor))
    {
        actor->priority = 2;
        actor->untouchable = false;
        actor->inAir = true;
        actor->state = SIDESTEPPER_WALK;
        m4a_song_start(SONG_SIDESTEPPER);
    }
}

/* SIDESTEPPER_WALK */
void mb_sidestepper_walk(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;
    s32 vx = actor->vx;
    s32 vy = actor->vy;

    /* a walking Sidestepper: gravity pulls it down each frame */
    actor->priority = 2;
    vy += ENEMY_GRAVITY;

    /* at the edge of the field it waits a moment, then comes out on the other side */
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

    /* it runs into another enemy: it turns round */
    if (!actor->inAir && gMb.game->findOverlap(actor) != NO_ACTOR)
    {
        actor->vx = -actor->vx;
        actor->hFlip = actor->goesRight;
        actor->goesRight ^= 1;
        actor->timer = 32;
        actor->tile = 0x176;
        actor->frame = 0;
        actor->frameTimer = 0;
        actor->state = SIDESTEPPER_TURN;
    }

    /* it lands, or goes on falling */
    mb_sidestepper_land(actor);

    /* it reaches a lower pipe: it hops into it */
    if (mb_enemy_at_lower_pipe(actor))
    {
        actor->vy = -0x1B0;
        actor->priority = 3;
        actor->untouchable = true;
        actor->state = SIDESTEPPER_ENTER_PIPE;
        mb_pipe_open_lower(actor);
    }
}

/* SIDESTEPPER_ENTER_PIPE */
void mb_sidestepper_enter_pipe(struct MbActor *actor)
{
    if (mb_enemy_enter_pipe(actor) == 1)
    {
        actor->hFlip ^= 1;
        actor->goesRight = actor->hFlip;
        mb_enemy_set_spawn_pos(actor);
        mb_sidestepper_set_speed(actor);
        actor->vy = 0;
        actor->state = SIDESTEPPER_WAIT_PIPE;
    }
}

/* ==========================================================================
 * On its back
 * ========================================================================== */

/* SIDESTEPPER_KNOCKED_OVER */
void mb_sidestepper_knocked_over(struct MbActor *actor)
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
    mb_sidestepper_land(actor);

    if (!actor->inAir)
    {
        actor->vy = 0;
        actor->state = SIDESTEPPER_ON_BACK;
    }
}

/* SIDESTEPPER_ON_BACK: after a while it gets up and is faster than before. */
void mb_sidestepper_on_back(struct MbActor *actor)
{
    s32 y = actor->y;
    s32 vy = actor->vy;
    u16 timer = actor->timer;

    /* it lies on its back and still falls to the floor */
    vy += ENEMY_GRAVITY;
    y += vy;
    actor->y = y;
    actor->vy = vy;
    mb_sidestepper_land(actor);

    timer--;
    actor->timer = timer;

    if (timer == 0)
    {
        /* each time it gets up it is angrier, up to its maximum */
        if (actor->anger < SIDESTEPPER_ANGER_MAX)
            actor->anger++;

        mb_sidestepper_set_palette(actor);
        actor->goesRight ^= 1;
        actor->hFlip = actor->goesRight;
        actor->onBack = false;
        actor->work.sidestepper->angry = false;

        mb_sidestepper_set_speed(actor);
        actor->tile = 0x170;
        actor->frame = 0;
        actor->frameTimer = 0;
        actor->state = SIDESTEPPER_WALK;

        /* when it is the last enemy left, it calls its last-one function */
        if (gMb.game->targetsLeft == 1)
            actor->onLastOne(actor);
    }

    actor->untouchable = false;
}

/* ==========================================================================
 * Hops, turns and kicks
 * ========================================================================== */

/* SIDESTEPPER_HOP */
void mb_sidestepper_hop(struct MbActor *actor)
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
    mb_sidestepper_land(actor);

    if (!actor->inAir)
    {
        mb_sidestepper_set_speed(actor);
        actor->state = SIDESTEPPER_WALK;
    }
}

/* SIDESTEPPER_TURN: it has met another enemy and turns around on the spot. */
void mb_sidestepper_turn(struct MbActor *actor)
{
    u16 timer = actor->timer;
    u8 frame = actor->frame;
    s32 x, y;
    u8 cell;

    timer--;
    actor->timer = timer;

    /* every eighth frame the turn goes on to its next picture */
    if (!(timer & 7))
    {
        frame++;
        frame &= 3;
        actor->tile = gSidestepperTurnTiles[frame];
        actor->hFlip = actor->goesRight ^ gSidestepperTurnFlip[frame];
    }

    actor->frame = frame;

    /* the turn is over: it stands and walks on */
    if (timer == 0)
    {
        actor->tile = gSidestepperStandTiles[actor->work.sidestepper->angry];
        actor->hFlip = actor->goesRight;
        actor->frame = 0;
        actor->state = SIDESTEPPER_WALK;
    }

    y = actor->y + (16 << 8);
    x = (actor->x >> 8) + 8;
    cell = gMb.game->tileKindAt(x, y >> 8);
    if (cell >= CELL_BUMP_LEFT && cell <= CELL_BUMP_RIGHT + 1)
        mb_sidestepper_bump(actor, cell);
}

/* SIDESTEPPER_KICKED */
void mb_sidestepper_kicked(struct MbActor *actor)
{
    actor->tile = 0x1A8;
    actor->frame = 0;
    actor->frameTimer = 0;
    actor->state++;
}

/* SIDESTEPPER_FALL_OUT */
void mb_sidestepper_fall_out(struct MbActor *actor)
{
    mb_actor_fall_out(actor, SIDESTEPPER_GONE);
}

/* SIDESTEPPER_TAUNT: laughs at the player it has caught, then goes the other way. */
void mb_sidestepper_taunt(struct MbActor *actor)
{
    u16 timer = actor->timer;
    u16 laughTiles[2];
    u16 standTiles[2];

    memcpy(laughTiles, gSidestepperLaughTiles, sizeof(laughTiles));
    memcpy(standTiles, gSidestepperStandTiles2, sizeof(standTiles));
    actor->tile = laughTiles[actor->work.sidestepper->angry];
    timer--;
    actor->timer = timer;

    if (timer == 0)
    {
        actor->goesRight = actor->hFlip ^= 1;
        mb_sidestepper_set_speed(actor);
        actor->tile = standTiles[actor->work.sidestepper->angry];
        actor->frame = 0;
        actor->frameTimer = 0;
        actor->state = SIDESTEPPER_WALK;
    }
}

/* ==========================================================================
 * Animations and the update
 * ========================================================================== */

/* While it walks, faster when it is angry */
void mb_sidestepper_animate_walk(struct MbActor *actor)
{
    u8 anger = actor->anger;
    u8 frame = actor->frame;
    u8 frameTimer = actor->frameTimer;

    frameTimer++;
    if (actor->state == SIDESTEPPER_LEAVE_PIPE)
        anger = 0;

    if (frameTimer >= gSidestepperWalkFrames[anger])
    {
        frameTimer = 0;
        frame++;
        if (frame > 2)
            frame = 0;

        actor->tile = gSidestepperWalkTiles[actor->work.sidestepper->angry][frame];
        actor->frame = frame;
    }

    actor->frameTimer = frameTimer;
}

/* SIDESTEPPER_ON_BACK: moves its legs; it changes its colour two seconds before it gets up. */
void mb_sidestepper_animate_on_back(struct MbActor *actor)
{
    u8 anger = actor->anger;
    u8 frame = actor->frame;
    u8 frameTimer = actor->frameTimer;
    u16 timer = actor->timer;
    u8 frames;

    frameTimer++;
    frames = gSidestepperKickFrames[frame];
    if (gMb.level >= LEVEL_SHORT_REST)
        frames >>= 1;

    if (frameTimer >= frames)
    {
        frameTimer = 0;
        frame++;
        actor->tile ^= 0x1A0 ^ 0x1A2;
    }

    if (timer == 120 && anger < SIDESTEPPER_ANGER_MAX)
    {
        anger++;
        actor->palette = gSidestepperPalettes[anger];
    }

    actor->frame = frame;
    actor->frameTimer = frameTimer;
}

/* Not used: another picture of the turn in seven of eight frames */
void mb_sidestepper_animate_turn(struct MbActor *actor)
{
    u8 frame = actor->frame;
    u8 timer = actor->timer;

    if (timer & 7)
    {
        frame++;
        frame &= 3;
        actor->tile = gSidestepperTurnTiles2[frame];
        actor->hFlip = actor->goesRight ^ gSidestepperTurnFlip2[frame];
    }

    actor->frame = frame;
}

void mb_sidestepper_update(struct MbActor *actor)
{
    if (!gMb.game->frozen)
    {
        gSidestepperStateTable[actor->state](actor);
        gSidestepperAnimateTable[actor->state](actor);
    }

    if (actor->tile != 0)
    {
        if (actor->state != SIDESTEPPER_FALL_OUT)
            mb_actor_draw(actor);
        else
            mb_actor_draw_spinning(actor);
    }
}
