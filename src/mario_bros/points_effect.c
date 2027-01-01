/* The numbers that rise from where a player has got points */

#include "mario_bros/points_effect.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/main.h"

/* The first tile of the numbers that are one wide sprite; those before are a digit and two zeros. */
#define WIDE_POINTS_TILE 0x2AC
#define ZEROS_TILE       0x208

/* enum MbPoints */
const u16 gPointsTiles[10] = {
#include "data/mario_bros/points_effect/gPointsTiles.inc"
};

/* how long they stay */
const u8 gPointsFrames[10] = {
#include "data/mario_bros/points_effect/gPointsFrames.inc"
};

/* MbEffect.phase */
MbEffectFn *const gPointsHandlers[2] = {
#include "data/mario_bros/points_effect/gPointsHandlers.inc"
};

/* The tile of the effect is the number (enum MbPoints) until here. */
void mb_points_start(struct MbEffect *effect)
{
    u8 points = effect->tile;

    effect->vy = -0x80;
    if (points > POINTS_1UP)
        points = POINTS_0;

    effect->tile = gPointsTiles[points];
    effect->palette = 8;
    effect->priority = 0;

    if (effect->x < 8 << 8)
        effect->x = 8 << 8;
    if (effect->x > 248 << 8)
        effect->x = 248 << 8;

    effect->timer = gPointsFrames[points];
    effect->phase++;
}

/* Lets a number of points rise on the screen, and removes it when its timer has run out. */
void mb_points_rise(struct MbEffect *effect)
{
    u16 tile = effect->tile;
    s32 y = effect->y;
    s32 vy = effect->vy;
    u16 timer = effect->timer;
    struct MbSprite sprite;
    u16 x;

    /* the points stop rising while the game is frozen */
    if (!gMb.game->frozen)
    {
        y += vy;
        timer--;
        effect->timer = timer;

        if (timer == 0)
        {
            mb_effect_remove(effect);
            return;
        }
    }

    effect->y = y;
    effect->vy = vy;

    /* the small points are a number followed by zeros, side by side */
    if (tile < WIDE_POINTS_TILE)
    {
        x = (effect->x >> 8) - gMb.scroll[1].x;
        sprite.x = x;
        sprite.y = (y >> 8) - gMb.scroll[1].y;
        sprite.hFlip = false;
        sprite.vFlip = false;
        sprite.palette = 13;
        sprite.tile = effect->tile;

        sprite.priority = 2;
        sprite.shape = OAM_SHAPE_SQUARE;
        sprite.size = 0;
        gMb.game->drawSprite(&sprite);
        sprite.x = x + 8;
        sprite.tile = ZEROS_TILE;
        gMb.game->drawSprite(&sprite);
    }
    else
    {
        /* the bigger points are one wide sprite */
        x = (effect->x >> 8) - gMb.scroll[1].x;
        sprite.x = x - 8;
        sprite.y = (y >> 8) - gMb.scroll[1].y - 4;
        sprite.hFlip = false;
        sprite.vFlip = false;
        sprite.palette = 11;

        sprite.tile = effect->tile;
        sprite.priority = 2;
        sprite.shape = OAM_SHAPE_WIDE;
        sprite.size = 2;
        gMb.game->drawSprite(&sprite);
    }
}

/* EFFECT_POINTS */
void mb_points_update(struct MbEffect *effect)
{
    gPointsHandlers[effect->phase](effect);
}
