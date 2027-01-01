/* The little stars that glitter around a player with a star */

#include "mario_bros/star_sparkle.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/main.h"
#include "mario_bros/player.h"
#include "mario_bros/screen_util.h"

const u8 gStarSparkleTimes[SPARKLE_PICTURES] = {
#include "data/mario_bros/star_sparkle/gStarSparkleTimes.inc"
};

const u16 gStarSparkleTiles[SPARKLE_PICTURES] = {
#include "data/mario_bros/star_sparkle/gStarSparkleTiles.inc"
};

/* One comes in every frame in which none of these bits of the frame counter is set. */
const u16 gStarSparkleRates[SPARKLE_RATES] = {
#include "data/mario_bros/star_sparkle/gStarSparkleRates.inc"
};

/* Called on every frame while he has the star. The longer it still lasts, the more often one comes. */
void mb_star_sparkle_spawn(struct MbPlayer *player)
{
    u16 timer = player->starTimer;
    u16 rates[SPARKLE_RATES];

    memcpy(rates, gStarSparkleRates, sizeof(rates));

    if (timer > 7 && (gMb.frameCounter & rates[timer >> 10]) == 0)
    {
        u8 height;

        if (player->size <= SIZE_SMALL)
            height = 15;
        else
            height = 31;

        mb_rand_step();
        mb_effect_spawn(EFFECT_STAR_SPARKLE, player->x + ((gMb.random[1] & 15) << 8),
                        player->y + ((gMb.random[2] & height) << 8));
    }
}

/* EFFECT_STAR_SPARKLE: the picture is a quarter of the star, the other three are the same tile mirrored. */
void mb_star_sparkle_update(struct MbEffect *effect)
{
    u8 frame = effect->frame;
    u8 picture = effect->picture;
    s32 x = (effect->x >> 8) - gMb.scroll[1].x;
    s32 y = (effect->y >> 8) - gMb.scroll[1].y;
    struct MbSprite sprite;

    sprite.palette = 13;
    sprite.priority = 0;
    sprite.objMode = 1;
    sprite.shape = OAM_SHAPE_SQUARE;
    sprite.size = 0;

    /* the top left part: the picture as it is */
    sprite.tile = gStarSparkleTiles[picture];
    sprite.x = x;
    sprite.y = y;
    sprite.hFlip = false;
    sprite.vFlip = false;
    gMb.game->drawSprite(&sprite);

    /* the top right part: the picture mirrored to the right */
    sprite.x = x + 8;
    sprite.hFlip = true;
    gMb.game->drawSprite(&sprite);

    /* the bottom left part: mirrored up and down */
    sprite.x = x;
    sprite.y = y + 8;
    sprite.hFlip = false;
    sprite.vFlip = true;
    gMb.game->drawSprite(&sprite);

    /* the bottom right part: mirrored both ways */
    sprite.x = x + 8;
    sprite.hFlip = true;
    gMb.game->drawSprite(&sprite);

    /* the pictures change only while the game is not frozen */
    if (!gMb.game->frozen)
    {
        frame++;
        if (frame >= gStarSparkleTimes[picture])
        {
            frame = 0;
            picture++;
            effect->picture = picture;
        }

        effect->frame = frame;
    }

    /* the last picture is done: the sparkle is removed */
    if (picture >= SPARKLE_PICTURES)
        mb_effect_remove(effect);
}
