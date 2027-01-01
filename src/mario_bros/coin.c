/* The coins that roll out of the pipes. A player takes one when he hits the floor below it; then it jumps up
 * and vanishes. */

#include "mario_bros/coin.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/cell_grid.h"
#include "mario_bros/enemy.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/pipe.h"
#include "mario_bros/song.h"
#include "mario_bros/spawn_schedule.h"
#include "mario_bros/sprite_list.h"

#define COIN_TAKEN_SPEED  0x200
#define COIN_PIPE_SPEED   0x1B0
#define COIN_ROLL_SPEED   166
#define COIN_THROWN_SPEED 498 /* out of an egg; it slows down to COIN_ROLL_SPEED */

/* ==========================================================================
 * Coins: bumps, landing and being taken
 * ========================================================================== */

const struct MbCoinSpeeds gCoinSpeed = {
#include "data/mario_bros/coin/gCoinSpeed.inc"
};

/* how long the pictures from COIN_PICTURE_TAKEN stay */
const u8 gCoinTakenFrames[6] = {
#include "data/mario_bros/coin/gCoinTakenFrames.inc"
};

const struct MbCoinPicture gCoinPictures[15] = {
#include "data/mario_bros/coin/gCoinPictures.inc"
};

MbActorFn *const gCoinStateTable[7] = {
#include "data/mario_bros/coin/gCoinStateTable.inc"
};

/* also for every MbCoinState */
MbActorFn *const gCoinAnimationTable[7] = {
#include "data/mario_bros/coin/gCoinAnimationTable.inc"
};

void mb_coin_set_speed(struct MbActor *actor)
{
    u8 goesRight = actor->goesRight;
    struct MbCoinSpeeds speeds = gCoinSpeed;

    goesRight &= 1;
    actor->vx = speeds.vx[goesRight];
}

/* A coin is gone: now a Freezie may come. */
void mb_coin_call_freezie(void)
{
    if (!gMb.scene->field.freezieOut)
        mb_spawn_freezie();
}

/* A player has hit the floor below it: it jumps away from him. */
void mb_coin_on_bump(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;
    u8 cell;

    /* the cell the player hit: 16 pixels under the coin */
    y = (y >> 8) + 16;

    x = (x >> 8) + actor->boxX;
    cell = gMb.game->tileKindAt(x, y);
    if (cell >= CELL_BUMP_LEFT && cell <= CELL_BUMP_LEFT + 1)
        actor->vx = -0xA0;
    else if (cell >= CELL_BUMP_RIGHT && cell <= CELL_BUMP_RIGHT + 1)
        actor->vx = 0xA0;
    else
        actor->vx = 0;

    actor->vy = -COIN_TAKEN_SPEED;
    actor->inAir = true;
    actor->untouchable = true;
    actor->tile = COIN_PICTURE_TAKEN;
    actor->frame = 0;
    actor->frameTimer = 0;
    actor->state = COIN_TAKEN;

    if (actor->edgeTimer != 0)
    {
        actor->edgeTimer = 0;
        actor->untouchable = false;
    }

    /* the sound plays in a battle, and in a classic stage while coins are left */
    if (gMbGameKind == GAME_BATTLE || gMb.game->targetsLeft != 0)
        m4a_song_start(SONG_TAKE_COIN);

    /* the freezie code is called for this hit */
    mb_coin_call_freezie();
}

/* The POW block takes it too, and so does the end of the stage. */
void mb_coin_take(struct MbActor *actor)
{
    actor->vy = -COIN_TAKEN_SPEED;
    actor->inAir = true;
    actor->untouchable = true;
    actor->tile = COIN_PICTURE_TAKEN;
    actor->frame = 0;
    actor->frameTimer = 0;
    actor->vx = 0;
    actor->state = COIN_TAKEN;

    if (actor->edgeTimer != 0)
    {
        actor->edgeTimer = 0;
        actor->untouchable = false;
    }

    if (gMbGameKind == GAME_BATTLE || gMb.game->targetsLeft != 0)
        m4a_song_start(SONG_TAKE_COIN);

    mb_coin_call_freezie();
}

/* Lands it on the floor below it or lets it fall on. */
void mb_coin_land(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;
    s16 cellY = (y >> 8) + 15;

    s16 cellX = (x >> 8) + actor->boxX;
    u8 cell = gMb.game->tileKindAt(cellX, cellY);
    if (cell == CELL_AIR || (cell >= CELL_BACKGROUND && cell <= CELL_BACKGROUND_LAST))
    {
        actor->inAir = true;
        return;
    }

    if (cell > CELL_SOLID_LAST)
    {
        actor->inAir = true;
        return;
    }

    do
    {
        y -= 32;
        cellY = (y >> 8) + 15;
        cell = gMb.game->tileKindAt(cellX, cellY);
    } while (cell == 1 || cell == CELL_FLOOR || cell == CELL_ICE);

    actor->y = y;
    actor->inAir = false;
    actor->vy = 0;
}

/* ==========================================================================
 * Coins that come out of a pipe and roll
 * ========================================================================== */

/* COIN_SETUP */
void mb_coin_setup(struct MbActor *actor)
{
    struct MbCoinWork *work;

    /* in a classic stage with no coins left, the coin is removed at once */
    if (gMbGameKind == GAME_CLASSIC && gMb.game->targetsLeft == 0)
    {
        mb_actor_remove(actor);
        return;
    }

    /* it starts where an enemy starts */
    mb_enemy_set_spawn_pos(actor);
    mb_coin_set_speed(actor);
    actor->vy = 0;

    actor->boxX = 8;
    actor->boxY = 9;
    actor->boxW = 4;
    actor->boxH = 5;
    actor->onBack = true;
    actor->tile = 1;
    actor->priority = 3;

    if (actor->work.coin == NULL)
    {
        work = mb_heap_alloc(&gMb.heap, sizeof(struct MbCoinWork));
        actor->work.coin = work;
    }

    work = actor->work.coin;
    work->player = NO_PLAYER;
    work->fromField = false;

    /* kicked, it rolls; a hit of the POW block takes it */
    actor->kickedState = COIN_ROLL;
    actor->onBump = mb_coin_on_bump;
    actor->onPow = mb_coin_take;
    actor->anger = 0;
    actor->state++;
}

/* COIN_LEAVE_PIPE */
void mb_coin_leave_pipe(struct MbActor *actor)
{
    s32 x = actor->x;

    if (gMbGameKind == GAME_CLASSIC && gMb.game->targetsLeft == 0)
    {
        if (x > 52 << 8 && x < 212 << 8)
            mb_coin_take(actor);
    }
    else if (mb_enemy_leave_pipe(actor))
    {
        actor->priority = 2;
        actor->untouchable = false;
        actor->state = COIN_ROLL;
        m4a_song_start(SONG_ROLLS_OUT);
    }
}

/* COIN_ROLL */
void mb_coin_roll(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;
    s32 vx = actor->vx;
    s32 vy = actor->vy;

    actor->priority = 2;

    /* when the stage is cleared, the coin is taken at once */
    if (gMbGameKind == GAME_CLASSIC && gMb.game->targetsLeft == 0)
    {
        mb_coin_take(actor);
        return;
    }

    /* gravity pulls it down */
    vy += ENEMY_GRAVITY;

    /* the sideways speed goes back to the rolling speed */
    if (vx >= 0)
    {
        vx -= 4;
        if (vx < COIN_ROLL_SPEED)
            vx = COIN_ROLL_SPEED;
    }
    else
    {
        vx += 4;
        if (vx > -COIN_ROLL_SPEED)
            vx = -COIN_ROLL_SPEED;
    }

    /* at the edge of the field it waits a moment, then comes out on the other side */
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

    /* on the floor, a thing in the way turns the coin round, except a flame */
    if (!actor->inAir)
    {
        u8 other = gMb.game->findOverlap(actor);

        if (other != NO_ACTOR && gMb.actorKinds[other] != ACTOR_FLAME)
        {
            actor->vx = -actor->vx;
            actor->goesRight ^= 1;
        }
    }

    /* it lands on the floor below, or falls on */
    mb_coin_land(actor);

    /* at a lower pipe the coin goes in, and the pipe opens */
    if (mb_enemy_at_lower_pipe(actor))
    {
        actor->vy = -COIN_PIPE_SPEED;
        actor->priority = 3;
        actor->untouchable = true;
        actor->state = COIN_ENTER_PIPE;
        mb_pipe_open_lower(actor);
        mb_coin_call_freezie();
    }
}

/* COIN_ENTER_PIPE: nobody has taken it. */
void mb_coin_enter_pipe(struct MbActor *actor)
{
    if (mb_enemy_enter_pipe(actor) == true)
    {
        mb_actor_remove(actor);
        if (gMbGameKind == GAME_BATTLE && gMb.actorsOut != 0)
            gMb.actorsOut--;
    }
}

/* COIN_FALL */
void mb_coin_fall(struct MbActor *actor)
{
    s32 y = actor->y;
    s32 vy = actor->vy;

    if (gMbGameKind == GAME_CLASSIC && gMb.game->targetsLeft == 0)
    {
        if (actor->state != COIN_WAIT_PIPE && actor->state != COIN_LEAVE_PIPE &&
            actor->state != COIN_ENTER_PIPE)
        {
            mb_coin_take(actor);
        }
    }
    else
    {
        vy += ENEMY_GRAVITY;
        y += vy;
        actor->y = y;
        actor->vy = vy;
        mb_coin_land(actor);

        if (!actor->inAir)
        {
            mb_coin_set_speed(actor);
            actor->state = COIN_ROLL;
        }
    }
}

/* ==========================================================================
 * A taken coin jumps up and vanishes
 * ========================================================================== */

/* COIN_TAKEN: it jumps up and vanishes. The player gets 800 points, which appear in its place; in a battle
 * the number of his coins appears. */
void mb_coin_taken(struct MbActor *actor)
{
    s32 y = actor->y;
    s32 vy = actor->vy;
    u8 frameTimer = actor->frameTimer;
    u16 picture = actor->tile;
    u8 last;
    struct MbCoinWork *work;

    /* the last picture: empty in a stage, the number in a battle */
    if (gMbGameKind == GAME_CLASSIC)
        last = COIN_PICTURE_EMPTY;
    else
        last = COIN_PICTURE_NUMBER;

    /* it rises until gravity has stopped it */
    if (vy < 0)
    {
        vy += ENEMY_GRAVITY;
        if (vy > 0)
            vy = 0;

        y += vy;
        actor->y = y;
        actor->vy = vy;
    }

    work = actor->work.coin;

    /* the player who took it gets the points, but not for a field coin in a stage */
    if (gMbGameKind != GAME_CLASSIC || work->fromField != true)
    {
        if (picture == COIN_PICTURE_TAKEN && frameTimer == 0 && work->player != NO_PLAYER)
            mb_add_score(work->player, POINTS_800);
    }

    /* each picture stays for its own number of frames */
    frameTimer++;
    if (frameTimer >= gCoinTakenFrames[picture - COIN_PICTURE_TAKEN])
    {
        frameTimer = 0;

        picture++;

        /* empty: a stage removes it once no targets are left, a battle shows the number */
        if (picture == COIN_PICTURE_EMPTY)
        {
            if (gMbGameKind == GAME_CLASSIC)
            {
                if (gMb.game->targetsLeft == 0)
                {
                    mb_actor_remove(actor);
                    return;
                }
            }
            else
            {
                picture = COIN_PICTURE_NUMBER;
            }
        }

        /* the animation is over: the coin is removed */
        if (picture > last)
        {
            if (gMb.game->targetsLeft != 0 && actor->anger == 0 && gMbGameKind == GAME_CLASSIC)
                mb_show_points(actor->x, actor->y, POINTS_800, actor->work.coin->player);

            mb_actor_remove(actor);
            if (gMbGameKind == GAME_BATTLE && gMb.actorsOut != 0)
                gMb.actorsOut--;

            return;
        }

        actor->tile = picture;
    }

    actor->frameTimer = frameTimer;
}

/* The coin turns. */
void mb_coin_animate(struct MbActor *actor)
{
    u8 frame = actor->frame;
    u8 frameTimer = actor->frameTimer;

    frameTimer++;
    if (frameTimer > 7)
    {
        frameTimer = 0;
        frame++;
        if (frame > 4)
            frame = 0;

        actor->frame = frame;
        actor->tile = frame + 1;
    }

    actor->frameTimer = frameTimer;
}

/* ==========================================================================
 * Drawing the coin
 * ========================================================================== */

/* Draws a coin at its place on the field: one of its pictures, or in a battle a number in its player's
 * colour. */
void mb_coin_draw(struct MbActor *actor)
{
    struct MbCoinWork *work = actor->work.coin;
    u8 player = work->player;
    struct MbCoinPicture picture;
    struct MbSprite sprite;
    s32 y;

    /* the coin's own pictures come first, then the numbers */
    if (actor->tile < COIN_PICTURE_NUMBER)
    {
        picture = gCoinPictures[actor->tile - 1];
    }
    else
    {
        u8 number = work->number - 1;

        number = actor->tile - 1 + number;
        if (number > 14)
            number = 14;
        picture = gCoinPictures[number];
    }

    /* the place on the screen follows the scrolling field */
    y = (actor->y >> 8) - gMb.scroll[1].y;
    sprite.x = mb_screen_x(actor->x + picture.x);
    sprite.y = y;
    sprite.hFlip = actor->hFlip;
    sprite.vFlip = actor->vFlip;

    /* the number takes the colour of its player */
    if (actor->tile < COIN_PICTURE_NUMBER)
        sprite.palette = picture.palette;
    else
        sprite.palette = picture.palette + player;

    /* the sprite gets its shape and size from the picture */
    sprite.tile = picture.tile;
    sprite.priority = actor->priority;
    sprite.objMode = actor->objMode;
    sprite.shape = picture.shape;
    sprite.size = picture.size;
    gMb.game->drawSprite(&sprite);
}

/* ==========================================================================
 * Coins from broken eggs, and taking them
 * ========================================================================== */

/* A coin that is taken goes on while the field stands still. */
void mb_coin_update(struct MbActor *actor)
{
    if (!gMb.game->frozen || actor->state == COIN_TAKEN)
    {
        gCoinStateTable[actor->state](actor);
        gCoinAnimationTable[actor->state](actor);
    }

    if (actor->tile != 0)
        mb_coin_draw(actor);
}

/* A coin comes out of a broken egg. */
void mb_coin_spawn(s32 x, s32 y, u8 toRight)
{
    u16 index = mb_actor_spawn(ACTOR_COIN, x, y);

    if (index != NO_ACTOR)
    {
        struct MbActor *actor;

        /* one more actor is out on the field */
        gMb.actorsOut++;
        actor = gMb.actors[index];
        mb_coin_setup(actor);
        actor->x = x;
        actor->y = y;
        actor->vy = -COIN_PIPE_SPEED;

        /* the coin is thrown to the right or to the left, out of the egg */
        if (toRight)
        {
            actor->vx = COIN_THROWN_SPEED;
            actor->goesRight = true;
        }
        else
        {
            actor->vx = -COIN_THROWN_SPEED;
            actor->goesRight = false;
        }

        /* now the coin can be taken and rolls */
        actor->priority = 2;
        actor->untouchable = false;
        actor->state = COIN_ROLL;
        m4a_song_start(SONG_TAKE_COIN);
    }
}

/* A player takes a coin that lies on the field: only the coin that jumps up. */
void mb_coin_spawn_taken(s32 x, s32 y, struct MbPlayer *player)
{
    u16 index = mb_actor_spawn(ACTOR_COIN, x, y);

    if (index != NO_ACTOR)
    {
        struct MbActor *actor;
        struct MbCoinWork *work;

        /* like a spawned coin, the taken one counts as an actor out on the field */
        gMb.actorsOut++;
        actor = gMb.actors[index];
        actor->anger = 1;
        actor->vy = -COIN_TAKEN_SPEED;
        actor->inAir = true;
        actor->untouchable = true;

        actor->priority = 2;
        actor->tile = COIN_PICTURE_TAKEN;
        actor->frame = 0;
        actor->frameTimer = 0;
        actor->state = COIN_TAKEN;

        if (actor->work.coin == NULL)
        {
            work = mb_heap_alloc(&gMb.heap, sizeof(struct MbCoinWork));
            actor->work.coin = work;
        }

        /* the coin remembers who took it and how many coins he has */
        work = actor->work.coin;
        work->player = player->id;
        work->fromField = true;
        work->number = player->coins;
    }
}
