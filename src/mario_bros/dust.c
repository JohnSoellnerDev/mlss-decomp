/* The cloud behind a player who brakes */

#include "mario_bros/dust.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/main.h"

#define PICTURE_FRAMES 4

const u16 gDustTiles[DUST_PICTURES] = {
#include "data/mario_bros/dust/gDustTiles.inc"
};

/* EFFECT_DUST */
void mb_dust_update(struct MbEffect *effect)
{
    u8 frame = effect->frame;
    u8 picture = effect->picture;
    struct MbSprite sprite;

    sprite.x = (effect->x >> 8) - gMb.scroll[1].x;
    sprite.y = (effect->y >> 8) - gMb.scroll[1].y;
    sprite.hFlip = false;
    sprite.vFlip = false;

    sprite.palette = 8;
    sprite.tile = gDustTiles[picture];
    sprite.priority = 8; /* only two bits of it count: 0 */
    sprite.objMode = 1;
    sprite.shape = OAM_SHAPE_SQUARE;
    sprite.size = 0;
    gMb.game->drawSprite(&sprite);

    if (!gMb.game->frozen)
    {
        frame++;
        if (frame >= PICTURE_FRAMES)
        {
            frame = 0;
            picture++;
        }
    }

    effect->frame = frame;
    effect->picture = picture;
    if (picture >= DUST_PICTURES)
        mb_effect_remove(effect);
}
