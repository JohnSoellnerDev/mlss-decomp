/* Two clouds of dust beside a POW block that was thrown and has landed */

#include "mario_bros/pow_dust.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/main.h"

#define POW_DUST_FRAMES 24
#define POW_TILE        0x1DA /* the flat block is a part of the picture */

#include "data/mario_bros/pow_dust/gPowDustSprites_refs.inc"

const struct MbOam *const gPowDustSprites[POW_DUST_PICTURES] = {
#include "data/mario_bros/pow_dust/gPowDustSprites.inc"
};

/* MbEffect.phase */
MbEffectFn *const gPowDustHandlers[2] = {
#include "data/mario_bros/pow_dust/gPowDustHandlers.inc"
};

void mb_pow_dust_start(struct MbEffect *effect)
{
    effect->frame = POW_DUST_FRAMES;
    effect->phase++;
}

/* Draws the dust that a POW block leaves behind, from a list of sprites. */
void mb_pow_dust_draw(const struct MbOam *list, s32 x, s32 y)
{
    struct MbOam *oam;

    /* below the screen: nothing is drawn */
    if (y > 160)
        return;

    oam = &gMb.oam[gMb.oamCount++];

    /* the sprites of the list, until the end mark */
    while (list->affineParam != 0xFFFF)
    {
        oam->y = list->y + y;
        oam->affineMode = list->affineMode;
        oam->objMode = list->objMode;
        oam->mosaic = list->mosaic;
        oam->bpp = list->bpp;

        oam->shape = list->shape;
        oam->x = x + list->x;
        oam->matrixNum = list->matrixNum;
        oam->vFlip = list->vFlip;
        oam->hFlip = list->hFlip;
        oam->size = list->size;
        oam->tile = list->tile;
        oam->priority = 2;

        /* the block's own sprite is drawn in its palette */
        if (list->tile == POW_TILE)
            oam->palette = 9;
        else if (gMbGameKind == GAME_CLASSIC)
            oam->palette = 10;
        else
            oam->palette = 11;

        oam++;
        gMb.oamCount++;
        list++;
    }
}

void mb_pow_dust_fade(struct MbEffect *effect)
{
    u8 left;

    if (effect->frame == 0)
    {
        mb_effect_remove(effect);
        return;
    }

    effect->frame--;
    left = effect->frame >> 3;
    if (left > POW_DUST_PICTURES - 1)
        left = POW_DUST_PICTURES - 1;
    mb_pow_dust_draw(gPowDustSprites[POW_DUST_PICTURES - 1 - left], (effect->x >> 8) - gMb.scroll[1].x,
                     (effect->y >> 8) - gMb.scroll[1].y);
}

/* EFFECT_POW_DUST */
void mb_pow_dust_update(struct MbEffect *effect)
{
    gPowDustHandlers[effect->phase](effect);
}
