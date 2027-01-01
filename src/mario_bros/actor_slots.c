/* The places of the actors and effects in gMb, and what many of them need: moving, touching a player,
 * points. */

#include "mario_bros/actor_slots.h"
#include "mario_bros/cell_grid.h"
#include "mario_bros/classic.h"
#include "mario_bros/enemy.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/song.h"
#include "mario_bros/burst.h"
#include "mario_bros/close_message.h"
#include "mario_bros/dust.h"
#include "mario_bros/points_effect.h"
#include "mario_bros/pow_dust.h"
#include "mario_bros/splash.h"
#include "mario_bros/star_sparkle.h"

#define SCORE_MAX 999990
#define LIVES_MAX 99

/* enum MbPoints */
const u32 gScorePointsTable[10] = {
#include "data/mario_bros/actor_slots/gScorePointsTable.inc"
};

const struct MbEffect gEffectTemplate = {
#include "data/mario_bros/actor_slots/gEffectTemplate.inc"
};

MbEffectFn *const gEffectHandlerTable[7] = {
#include "data/mario_bros/actor_slots/gEffectHandlerTable.inc"
};

/* A new actor. Returns its index in gMb.actors, NO_ACTOR_U16 when there is no room. */
u16 mb_actor_spawn(u16 kind, s32 x, s32 y)
{
    u16 index;
    u16 i;

    /* the first slot with no actor in it */
    for (i = 0; i < ACTOR_COUNT; i++)
    {
        if (gMb.actorKinds[i] == ACTOR_NONE)
            break;
    }

    if (i < ACTOR_COUNT)
    {
        struct MbActor *actor;

        /* the slot gets the template of an actor, then its position */
        gMb.actorKinds[i] = kind;
        *gMb.actors[i] = gActorTemplate;
        gMb.actors[i]->kind = kind;

        actor = gMb.actors[i];
        actor->x = x;
        actor->y = y;
        actor->index = i;
        index = i;
    }
    else
    {
        index = NO_ACTOR_U16;
    }

    return index;
}

void mb_actor_remove(struct MbActor *actor)
{
    u16 index = actor->index;

    if (actor->work.any != NULL)
    {
        mb_heap_free(&gMb.heap, actor->work.any);
        actor->work.any = NULL;
    }

    gMb.actorKinds[index] = ACTOR_NONE;
    *gMb.actors[index] = gActorTemplate;
}

void mb_actors_remove_all(void)
{
    u8 i;

    for (i = 0; i < ACTOR_COUNT; i++)
    {
        if (gMb.actorKinds[i] != ACTOR_NONE)
            mb_actor_remove(gMb.actors[i]);
    }
}

void mb_actors_free(void)
{
    u8 i;

    for (i = 0; i < ACTOR_COUNT; i++)
    {
        mb_actor_remove(gMb.actors[i]);
        mb_heap_free(&gMb.heap, gMb.actors[i]);
        gMb.actors[i] = NULL;
        gMb.actorKinds[i] = ACTOR_NONE;
    }
}

/* A new effect. Returns its index in gMb.effects, NO_EFFECT when there is no room. */
u16 mb_effect_spawn(u16 kind, s32 x, s32 y)
{
    u16 index;
    u16 i;

    for (i = 0; i < EFFECT_COUNT; i++)
    {
        if (gMb.effects[i]->kind == 0)
            break;
    }

    if (i < EFFECT_COUNT)
    {
        struct MbEffect *effect = gMb.effects[i];

        *effect = gEffectTemplate;
        effect->kind = kind;
        effect->x = x;
        effect->y = y;
        index = i;
    }
    else
    {
        index = NO_EFFECT;
    }

    return index;
}

void mb_effect_remove(struct MbEffect *effect)
{
    if (effect->work.any != NULL)
    {
        mb_heap_free(&gMb.heap, effect->work.any);
        effect->work.any = NULL;
    }

    *effect = gEffectTemplate;
}

void mb_effects_free(void)
{
    u8 i;

    for (i = 0; i < EFFECT_COUNT; i++)
    {
        mb_effect_remove(gMb.effects[i]);
        mb_heap_free(&gMb.heap, gMb.effects[i]);
        gMb.effects[i] = NULL;
    }
}

/* The index of the first actor of a kind, NO_ACTOR_U16 if there is none */
u16 mb_actor_find_kind(u16 kind)
{
    s32 i;

    for (i = 0; i < ACTOR_COUNT; i++)
    {
        if (gMb.actorKinds[i] == kind)
            return i;
    }

    return NO_ACTOR_U16;
}

/* The foot of an actor, x and y, is inside a solid cell: moves the actor up until it stands on it. Returns
 * true when it is only in the free part above a POW block, which becomes flatter with every hit. */
u8 mb_actor_lift_out(struct MbActor *actor, s16 x, s32 y, u8 cell)
{
    u8 (*tileKindAt)(s16 x, s16 y);
    u8 newCell = cell;

    /* each hit makes a POW block flatter, so the foot is measured from a higher point */
    if (newCell >= CELL_POW_HIT_ONCE && newCell <= CELL_POW_HIT_ONCE + 1)
    {
        if ((y & 0x700) < 0x200)
            return true;

        y -= 0x200;
    }

    if (newCell >= CELL_POW_HIT_TWICE && newCell <= CELL_POW_HIT_TWICE + 1)
    {
        if ((y & 0x700) < 0x400)
            return true;

        y -= 0x400;
    }

    tileKindAt = gMb.game->tileKindAt;

    /* the actor is moved up, 16 at a time, while the cell is still the same */
    while (newCell == cell)
    {
        actor->y -= 16;
        y -= 16;
        newCell = tileKindAt(x, y >> 8);
    }

    return false;
}

/* Fills a square of two by two cells and draws it. */
void mb_cell_set_block(u8 cell, s16 x, s16 y)
{
    u16 column;
    u16 row;
    u32 upperLine; /* addresses in VRAM */
    u32 lowerLine;
    u16 *map;

    mb_cell_set(cell, x, y);
    mb_cell_set(cell, x + 8, y);
    mb_cell_set(cell, x, y + 8);
    mb_cell_set(cell, x + 8, y + 8);

    column = ((x >> 3) * 2) & 0x3E;
    if (x > 255)
        column |= FIELD_MAP_BLOCK_RIGHT;

    row = (y & 0xF8) << 3;
    if (y > 255)
        row |= FIELD_MAP_BLOCK_DOWN;

    upperLine = VRAM + FIELD_MAP_OFFSET + row;
    map = (u16 *)(column + upperLine);
    map[0] = gCellTiles[cell];
    map[1] = gCellTiles[cell];

    row += 0x40;
    lowerLine = VRAM + FIELD_MAP_OFFSET + row;
    map = (u16 *)(column + lowerLine);
    map[0] = gCellTiles[cell];
    map[1] = gCellTiles[cell];
}

void mb_actor_move(struct MbActor *actor)
{
    actor->x = mb_wrap_x(actor->x, actor->vx);
    actor->y += actor->vy;
}

/* The first player whose touch box an actor touches */
struct MbPlayer *mb_actor_find_player(struct MbActor *actor)
{
    s16 x = (actor->x >> 8) + actor->boxX;
    s16 y = (actor->y >> 8) + actor->boxY;
    s16 w = actor->boxW;
    s16 h = actor->boxH;
    u8 i;

    for (i = 0; i < PLAYER_COUNT; i++)
    {
        struct MbPlayer *player = gMb.players[i];

        if (player->state <= PLAYER_LIFT_PLAYER && !player->untouchable)
        {
            s16 dx, dy;
            u8 reach;

            /* the horizontal distance between the two touch boxes */
            dx = (player->x >> 8) + player->boxX;
            dx -= x;
            if (dx < 0)
                dx = -dx;

            reach = player->boxW;
            if (dx <= reach + w)
            {
                /* the vertical distance is tested the same way, with the heights */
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

/* Points for a player, and an extra life when he has 20000 or gets POINTS_1UP. Nobody counts them in a
 * battle. */
void mb_add_score(u8 player, u8 points)
{
    if (gMbGameKind != GAME_BATTLE && player < PLAYER_COUNT)
    {
        u32 score = gMb.game->scores[player];
        u32 value = gScorePointsTable[points];
        u8 lives;

        /* the points are added; the score stops at its maximum */
        score += value;
        if (score > SCORE_MAX)
            score = SCORE_MAX;

        /* the best score so far is kept as the high score */
        gMb.game->scores[player] = score;
        if (gMb.highScore < score)
            gMb.highScore = score;

        /* the points to the next extra life count down; passing zero gives a life */
        if (gMb.game->scoreToLife[player] <= EXTRA_LIFE_SCORE)
        {
            s32 toLife;

            toLife = gMb.game->scoreToLife[player];
            if (toLife >= 0)
            {
                toLife -= value;
                if (toLife < 0)
                {
                    /* one more life, up to the maximum, and the extra life jingle */
                    lives = gMb.game->lives[player];
                    lives++;
                    if (lives > LIVES_MAX)
                        lives = LIVES_MAX;

                    m4a_song_start(SONG_EXTRA_LIFE);
                    gMb.game->lives[player] = lives;
                }
            }

            gMb.game->scoreToLife[player] = toLife;
        }

        /* a 1UP item always gives a life, up to the maximum */
        if (points == POINTS_1UP)
        {
            lives = gMb.game->lives[player];
            if (lives < LIVES_MAX)
            {
                gMb.game->lives[player] = lives + 1;
                m4a_song_start(SONG_EXTRA_LIFE);
            }
        }

        /* the score panel is drawn again */
        gMb.game->redrawPanel = true;
    }
}

/* The bumped floor at a place, also when the place is beyond an end of the field. NO_ACTOR: there is none.
 * A distance below 0 comes out one too large, so to that side the box is a pixel smaller. */
u8 mb_bumped_floor_find(s16 x, s16 y)
{
    s16 leftX = x - 264;
    s16 rightX = x + 264;
    u8 i;

    /* a bumped floor is found if its box covers the left, middle or right point */
    for (i = 0; i < ACTOR_COUNT; i++)
    {
        struct MbActor *actor = gMb.actors[i];

        /* only bumped floors count, not other actors */
        if (actor->kind == ACTOR_BUMPED_FLOOR)
        {
            /* the floor's center in x: its position plus its box offset */
            s16 actorX = (actor->x >> 8) + actor->boxX;
            s16 distance;
            s16 distanceY;

            /* the left point first, then the middle and the right point, all in x */
            distance = actorX - leftX;
            if (distance < 0)
                distance = -distance + 1;

            if (distance <= actor->boxW)
            {
                /* in y the same test, with the height of the box */
                distanceY = (actor->y >> 8) + actor->boxY - y;
                if (distanceY < 0)
                    distanceY = -distanceY + 1;
                if (distanceY <= actor->boxH)
                    return i;
            }

            distance = actorX - x;
            if (distance < 0)
                distance = -distance + 1;

            if (distance <= actor->boxW)
            {
                distanceY = (actor->y >> 8) + actor->boxY - y;
                if (distanceY < 0)
                    distanceY = -distanceY + 1;
                if (distanceY <= actor->boxH)
                    return i;
            }

            distance = actorX - rightX;
            if (distance < 0)
                distance = -distance + 1;

            if (distance <= actor->boxW)
            {
                distanceY = (actor->y >> 8) + actor->boxY - y;
                if (distanceY < 0)
                    distanceY = -distanceY + 1;
                if (distanceY <= actor->boxH)
                    return i;
            }
        }
    }

    return NO_ACTOR;
}

/* The player who has hit the floor at a place, or NO_PLAYER */
u8 mb_bumped_floor_player(s16 x, s16 y)
{
    u8 player;
    u8 index = mb_bumped_floor_find(x, y);

    if (index != NO_ACTOR)
        player = gMb.actors[index]->timer;
    else
        player = NO_PLAYER;

    return player;
}

void mb_effects_init(void)
{
    s32 i;

    for (i = 0; i < EFFECT_COUNT; i++)
    {
        if (gMb.effects[i] == NULL)
            gMb.effects[i] = mb_heap_alloc(&gMb.heap, sizeof(struct MbEffect));

        *gMb.effects[i] = gEffectTemplate;
    }
}

/* Moves and draws all effects. */
void mb_effects_update(void)
{
    u8 i;

    for (i = 0; i < EFFECT_COUNT; i++)
    {
        struct MbEffect *effect = gMb.effects[i];
        u16 kind = effect->kind;

        if (kind != 0)
        {
            kind--;
            gEffectHandlerTable[kind](effect);
        }
    }
}
