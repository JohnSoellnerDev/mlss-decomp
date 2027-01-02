/* The fireballs: a red one bounces between the floors, a green one flies across the field in waves. */

#include "mario_bros/fireball.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/cell_grid.h"
#include "mario_bros/enemy.h"
#include "mario_bros/game.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/player.h"
#include "mario_bros/scene.h"
#include "mario_bros/song.h"
#include "mario_bros/sprite.h"
#include "mario_bros/sprite_list.h"

/* ==========================================================================
 * Speed, hits and bouncing off floors
 * ========================================================================== */

const u8 gFireballVanishFrames[FIREBALL_FRAMES] = {
#include "data/mario_bros/fireball/gFireballVanishFrames.inc"
};

/* by enum MbFireballKind; to the left and to the right */
const s32 gFireballStartX[2][2] = {
#include "data/mario_bros/fireball/gFireballStartX.inc"
};

const s32 gGreenFireballVx[2] = {
#include "data/mario_bros/fireball/gGreenFireballVx.inc"
};

/* slow and fast */
const s32 gRedFireballVx[2][2] = {
#include "data/mario_bros/fireball/gRedFireballVx.inc"
};

const s32 gRedFireballVy[2] = {
#include "data/mario_bros/fireball/gRedFireballVy.inc"
};

const u16 gFireballTiles[FIREBALL_FRAMES] = {
#include "data/mario_bros/fireball/gFireballTiles.inc"
};

const u16 gFireballFlips[8] = {
#include "data/mario_bros/fireball/gFireballFlips.inc"
};

MbActorFn *const gFireballStateTable[6] = {
#include "data/mario_bros/fireball/gFireballStateTable.inc"
};

MbActorFn *const gFireballAnimateTable[6] = {
#include "data/mario_bros/fireball/gFireballAnimateTable.inc"
};

void mb_fireball_set_speed(struct MbActor *actor)
{
    u8 goesRight = actor->goesRight;
    u8 kind = actor->work.fireball->kind;
    u8 fast = actor->anger;

    goesRight &= 1;
    kind &= 1;
    fast &= 1;

    if (kind == FIREBALL_RED)
    {
        actor->vx = gRedFireballVx[fast][goesRight];
        actor->vy = gRedFireballVy[fast];
    }
    else
    {
        actor->vx = gGreenFireballVx[goesRight];
        actor->vy = -0x100;
    }
}

void mb_fireball_on_pow(struct MbActor *actor)
{
    actor->frame = 9;
    actor->frameTimer = 0;
    actor->untouchable = true;
    actor->state = FIREBALL_PUT_OUT;
}

/* A player has put it out from below. */
void mb_fireball_on_bump(struct MbActor *actor)
{
    mb_fireball_on_pow(actor);

    if (actor->work.fireball->kind == FIREBALL_RED)
    {
        mb_show_points(actor->x, actor->y, POINTS_1000, actor->work.fireball->player);
        mb_add_score(actor->work.fireball->player, POINTS_1000);
    }
    else
    {
        mb_show_points(actor->x, actor->y, POINTS_200, actor->work.fireball->player);
        mb_add_score(actor->work.fireball->player, POINTS_200);
    }
}

/* A red fireball turns around at the floors and at the sides of the field. After a minute it vanishes at the
 * top. */
void mb_fireball_bounce(struct MbActor *actor)
{
    s32 x = actor->x >> 8;
    s32 y = actor->y >> 8;
    u8 bottom;
    u8 left, right;
    u8 topLeft, topRight;
    u8 bottomLeft, bottomRight;
    s32 bounced = 0;
    u8 top = gMb.game->tileKindAt(x + 8, y);

    /* the cells around the fireball: its top, bottom, sides and corners */
    bottom = gMb.game->tileKindAt(x + 8, y + 15);
    left = gMb.game->tileKindAt(x, y + 8);
    right = gMb.game->tileKindAt(x + 15, y + 8);
    topLeft = gMb.game->tileKindAt(x + 3, y + 3);
    topRight = gMb.game->tileKindAt(x + 13, y + 3);
    bottomLeft = gMb.game->tileKindAt(x + 3, y + 13);
    bottomRight = gMb.game->tileKindAt(x + 13, y + 13);

    /* moving up: it bounces off what is above it */
    if (actor->vy < 0)
    {
        if ((topLeft > CELL_AIR && topLeft < CELL_BACKGROUND) ||
            (topRight > CELL_AIR && topRight < CELL_BACKGROUND) || (top > CELL_AIR && top < CELL_BACKGROUND))
        {
            actor->vy = -actor->vy;
            bounced = 1;
        }
    }
    else if (actor->vy > 0)
    {
        if ((bottomLeft > CELL_AIR && bottomLeft < CELL_BACKGROUND) ||
            (bottomRight > CELL_AIR && bottomRight < CELL_BACKGROUND) ||
            (bottom > CELL_AIR && bottom < CELL_BACKGROUND))
        {
            actor->vy = -actor->vy;
            bounced = 1;
        }
    }

    /* moving left: a wall or a floor on the left turns it */
    if (actor->vx < 0)
    {
        if ((topLeft > CELL_AIR && topLeft < CELL_BACKGROUND) ||
            (bottomLeft > CELL_AIR && bottomLeft < CELL_BACKGROUND) ||
            (left > CELL_AIR && left < CELL_BACKGROUND))
        {
            actor->vx = -actor->vx;
            bounced = 1;
        }
    }
    else if (actor->vx > 0)
    {
        if ((topRight > CELL_AIR && topRight < CELL_BACKGROUND) ||
            (bottomRight > CELL_AIR && bottomRight < CELL_BACKGROUND) ||
            (right > CELL_AIR && right < CELL_BACKGROUND))
        {
            actor->vx = -actor->vx;
            bounced = 1;
        }
    }

    /* the sides of the field turn it too */
    if (x < 9 || x > 247)
    {
        actor->vx = -actor->vx;
        bounced = 1;
    }

    /* at the top it vanishes when its age is over 3600, otherwise it bounces down */
    if (y <= 264)
    {
        if (actor->work.fireball->age > 3600)
        {
            actor->untouchable = true;
            actor->state = FIREBALL_VANISH;
        }
        else
        {
            actor->vy = -actor->vy;
            bounced = 1;
        }
    }

    /* a bounce makes its sound */
    if (bounced)
        m4a_song_start(SONG_FIREBALL);
}

/* A player puts it out with a hit against the floor below it. */
void mb_fireball_check_bump(struct MbActor *actor)
{
    s16 x = (actor->x >> 8) + actor->boxX;
    s16 y = (actor->y >> 8) + 16;
    u8 cell = gMb.game->tileKindAt(x, y);

    if (cell >= CELL_BUMP_LEFT && cell <= CELL_BUMP_RIGHT + 1)
    {
        actor->work.fireball->player = mb_bumped_floor_player(x, y);
        mb_fireball_on_bump(actor);
        m4a_song_start(SONG_FIREBALL_OUT);
    }
}

/* The next one of its kind comes four seconds later. */
void mb_fireball_schedule_next(struct MbActor *actor)
{
    struct MbField *field = &gMb.scene->field;

    if (actor->work.fireball->kind == FIREBALL_RED)
        field->redTimer = 240;
    else
        field->greenTimer = 240;
}

/* ==========================================================================
 * Setup, appearing and flying
 * ========================================================================== */

/* FIREBALL_SETUP */
void mb_fireball_setup(struct MbActor *actor)
{
    /* the stage is cleared: no new fireball */
    if (gMbGameKind == GAME_CLASSIC && gMb.game->targetsLeft == 0)
    {
        mb_actor_remove(actor);
        return;
    }

    /* its work area is allocated once and kept */
    if (!actor->work.fireball)
    {
        actor->work.fireball = mb_heap_alloc(&gMb.heap, sizeof(struct MbFireballWork));
        if (!actor->work.fireball)
            return;
    }

    actor->work.fireball->kind = actor->tile;
    actor->work.fireball->age = 0;
    actor->work.fireball->player = NO_PLAYER;

    /* no place given: a red fireball starts at its fixed place */
    if (actor->x == 0)
    {
        actor->work.fireball->kind = FIREBALL_RED;
        actor->anger = 1;
        actor->x = gFireballStartX[FIREBALL_RED][actor->goesRight];
        actor->y = 272 << 8;
    }

    /* its speed and the box for hits */
    mb_fireball_set_speed(actor);
    actor->boxX = 8;
    actor->boxY = 8;
    actor->boxW = 4;
    actor->boxH = 4;

    /* it cannot be touched while it appears */
    actor->untouchable = true;
    actor->inAir = false;
    actor->frame = FIREBALL_FRAMES;
    actor->frameTimer = 0;
    actor->palette = actor->work.fireball->kind + 4;
    actor->priority = 2;
    actor->objMode = 1;

    /* the states it changes to when something happens to it */
    actor->tauntState = FIREBALL_VANISH;
    actor->kickedState = FIREBALL_GONE;
    actor->onBump = mb_fireball_on_bump;
    actor->onPow = mb_fireball_on_pow;
    actor->onLastOne = mb_actor_no_step;
    actor->state++;
}

/* FIREBALL_APPEAR: grows and flickers five times before it flies off. */
void mb_fireball_appear(struct MbActor *actor)
{
    u8 frame = actor->frame;
    u8 frameTimer = actor->frameTimer;

    /* in a classic stage with no coins left, the fireball vanishes at once */
    if (gMbGameKind == GAME_CLASSIC && gMb.game->targetsLeft == 0)
    {
        actor->untouchable = true;
        actor->state = FIREBALL_VANISH;
        return;
    }

    /* the picture changes when its number of steps is over */
    frameTimer++;
    if (frameTimer >= gFireballVanishFrames[frame - 1])
    {
        frameTimer = 0;

        frame--;
        if (frame <= 4)
        {
            actor->work.fireball->age++;

            /* the first five flashes show picture 8 again, then it flies */
            if (actor->work.fireball->age <= 5)
            {
                frame = 8;
            }
            else
            {
                actor->work.fireball->age = 0;
                actor->frame = 4;
                actor->frameTimer = 0;
                actor->untouchable = false;
                actor->timer = 72;
                actor->state = FIREBALL_FLY;
                return;
            }
        }

        actor->frame = frame;
        if (frame == 8 && (actor->work.fireball->age & 1))
            m4a_song_start(SONG_FIREBALL);
    }

    actor->frameTimer = frameTimer;
}

/* FIREBALL_FLY */
void mb_fireball_fly(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;
    s32 vx = actor->vx;
    s32 vy = actor->vy;

    /* the stage is cleared: it vanishes */
    if (gMbGameKind == GAME_CLASSIC && gMb.game->targetsLeft == 0)
    {
        actor->untouchable = true;
        actor->state = FIREBALL_VANISH;
        return;
    }

    /* it moves on round the field; its age counts up */
    x = mb_wrap_x(x, vx);
    y += vy;
    actor->x = x;
    actor->y = y;
    actor->vx = vx;
    actor->vy = vy;
    actor->work.fireball->age++;

    /* a red one bounces; the green one follows its timer */
    if (actor->work.fireball->kind == FIREBALL_RED)
    {
        mb_fireball_bounce(actor);
    }
    else
    {
        u16 timer;

        /* the green one turns up and down on a timer */
        timer = actor->timer;
        timer--;
        actor->timer = timer;

        if (timer == 12 || timer == 24 || timer == 48)
        {
            actor->vy = -actor->vy;
            m4a_song_start(SONG_FIREBALL);
        }
        else if (timer == 0)
        {
            actor->vy = -actor->vy;
            actor->timer = 72;
            m4a_song_start(SONG_FIREBALL);
        }

        /* the green one vanishes at the sides of the field */
        if (x < 8 << 8 || x > 248 << 8)
        {
            actor->untouchable = true;
            actor->state = FIREBALL_VANISH;
        }
    }

    /* a hit by a player can put it out */
    mb_fireball_check_bump(actor);
}

/* ==========================================================================
 * Vanishing and being put out
 * ========================================================================== */

/* FIREBALL_VANISH */
void mb_fireball_vanish(struct MbActor *actor)
{
    u8 frame = actor->frame;
    u8 frameTimer = actor->frameTimer;

    frameTimer++;
    if (frameTimer >= gFireballVanishFrames[frame - 1])
    {
        frameTimer = 0;

        frame++;
        if (frame > FIREBALL_FRAMES)
        {
            /* a green one schedules the next fireball and is removed; a red one waits, gone */
            if (actor->work.fireball->kind == FIREBALL_GREEN)
            {
                mb_fireball_schedule_next(actor);
                mb_actor_remove(actor);
            }
            else
            {
                /* the other kind stays in the gone state for 240 steps */
                actor->frame = 0;
                actor->timer = 240;
                actor->state = FIREBALL_GONE;
            }

            return;
        }

        actor->frame = frame;
    }

    actor->frameTimer = frameTimer;
}

/* FIREBALL_PUT_OUT: the same as when it vanishes on its own. */
void mb_fireball_die(struct MbActor *actor)
{
    u8 frame = actor->frame;
    u8 frameTimer = actor->frameTimer;

    frameTimer++;
    if (frameTimer >= gFireballVanishFrames[frame - 1])
    {
        frameTimer = 0;

        frame++;
        if (frame > FIREBALL_FRAMES)
        {
            /* a green one schedules the next fireball and is removed; a red one waits, gone */
            if (actor->work.fireball->kind == FIREBALL_GREEN)
            {
                mb_fireball_schedule_next(actor);
                mb_actor_remove(actor);
            }
            else
            {
                /* the other kind stays in the gone state for 240 steps */
                actor->frame = 0;
                actor->timer = 240;
                actor->state = FIREBALL_GONE;
            }

            return;
        }

        actor->frame = frame;
    }

    actor->frameTimer = frameTimer;
}

/* FIREBALL_FLY */
void mb_fireball_animate_fly(struct MbActor *actor)
{
    u8 frame = actor->frame;
    u8 frameTimer = actor->frameTimer;

    frameTimer++;
    if (frameTimer > 7)
    {
        frameTimer = 0;
        frame++;
        if (frame > 4)
            frame = 1;
        actor->frame = frame;
    }

    actor->frameTimer = frameTimer;
}

/* ==========================================================================
 * Drawing the fireball
 * ========================================================================== */

/* The large pictures are one sprite, the next ones four mirrored quarters, the last ones a single small
 * sprite. */
void mb_fireball_draw(struct MbActor *actor)
{
    struct MbSprite sprite;
    u8 frame = actor->frame;

    if (frame <= 8)
    {
        actor->tile = gFireballTiles[frame - 1];
        actor->vFlip = actor->hFlip = gFireballFlips[frame - 1];
        mb_actor_draw(actor);
    }
    else if (frame <= 10)
    {
        /* the place on the screen follows the scrolling field */
        u16 x = (actor->x >> 8) - gMb.scroll[1].x;
        u16 y = (actor->y >> 8) - gMb.scroll[1].y;

        sprite.x = x + 1;
        sprite.y = y + 1;
        sprite.hFlip = false;
        sprite.vFlip = false;
        sprite.palette = actor->palette;
        sprite.tile = gFireballTiles[frame - 1];

        sprite.priority = 2;
        sprite.shape = OAM_SHAPE_SQUARE;
        sprite.size = 0;
        sprite.objMode = 1;
        gMb.game->drawSprite(&sprite);

        sprite.x = x + 8;
        sprite.y = y + 1;
        sprite.hFlip = true;
        sprite.vFlip = false;
        gMb.game->drawSprite(&sprite);

        sprite.x = x + 1;
        sprite.y = y + 8;
        sprite.hFlip = false;
        sprite.vFlip = true;
        gMb.game->drawSprite(&sprite);

        sprite.x = x + 8;
        sprite.y = y + 8;
        sprite.hFlip = true;
        sprite.vFlip = true;
        gMb.game->drawSprite(&sprite);
    }
    else if (frame <= FIREBALL_FRAMES)
    {
        /* the small sprite is centered on the fireball */
        sprite.x = (actor->x >> 8) - gMb.scroll[1].x + 4;
        sprite.y = (actor->y >> 8) - gMb.scroll[1].y + 4;
        sprite.hFlip = false;
        sprite.vFlip = false;
        sprite.palette = actor->palette;
        sprite.tile = gFireballTiles[frame - 1];

        sprite.priority = 2;
        sprite.shape = OAM_SHAPE_SQUARE;
        sprite.size = 0;
        sprite.objMode = 1;
        gMb.game->drawSprite(&sprite);
    }
}

/* ==========================================================================
 * Where a new fireball starts
 * ========================================================================== */

void mb_fireball_update(struct MbActor *actor)
{
    if (!gMb.game->frozen)
    {
        gFireballStateTable[actor->state](actor);
        gFireballAnimateTable[actor->state](actor);
    }

    if (actor->frame != 0)
        mb_fireball_draw(actor);
}

/* It starts on the other half of the field than the player; a green one starts at the floor on which he
 * stands. Returns 0 when there is none, also in a battle that is played without fireballs. */
bool mb_fireball_spawn_at(u8 kind, struct MbPlayer *player)
{
    s32 x, y;
    u8 goesRight;
    u16 slot;

    /* in a battle without fireballs none is made */
    if (gMbGameKind == GAME_BATTLE && !gMb.game->battleFireballs)
        return false;

    x = player->x + (player->boxX << 8);
    y = player->y + (player->boxY << 8);
    if (x > FIELD_WIDTH << 8)
        x -= 0x10000;

    if (x < (FIELD_WIDTH / 2) << 8)
        goesRight = 0;
    else
        goesRight = 1;

    x = gFireballStartX[kind][goesRight];

    if (kind == FIREBALL_GREEN)
    {
        /* a green one starts at the height of the floor the player is on */
        if (y < 336 << 8)
            y = 328 << 8;
        else if (y < 392 << 8)
            y = 376 << 8;
        else if (y < 432 << 8)
            y = 424 << 8;
        else
            y = 472 << 8;
    }
    else
    {
        y = 272 << 8;
    }

    /* the actor is made; without room there is no fireball */
    slot = mb_actor_spawn(ACTOR_FIREBALL, x, y);
    if (slot == NO_ACTOR)
        return false;

    gMb.actors[slot]->tile = kind;
    gMb.actors[slot]->goesRight = goesRight;
    return true;
}
