/* Effects 217 to 308: the flash and sparks of a hit in every colour, the stars and flashes of the Bros.
 * Attacks, shock waves, lightning and splashes, and the functions that start them. */

#include "global.h"
#include "effect/battle_effects.h"
#include "effect/fx_flashes.h"
#include "effect/point_model.h"
#include "struct/obj_list_head.h"
#include "struct/point_model.h"
#include "struct/sprite.h"
#include "struct/text_printer.h"
#include "text/get_font.h"

extern const u32 gFxBlueFlashShrinkStart[];
extern const u32 gFxBlueSparkCircle5SpreadStart[];
extern const u32 gFxWhiteTwinklePairSpreadStart[];
extern const u32 gFxBlueSparkCircle6SpreadStart[];
extern const u32 gFxWhiteTwinkleCircle4SpreadStart[];
extern const u32 gFxBlueSparkCircle8Spread1Start[];
extern const u32 gFxWhiteTwinkleCircle6SpreadStart[];
extern const u32 gFxBlueRaysShrinkStart[];
extern const u32 gFxBlueFlashShrinkLargeStart[];
extern const u32 gFxBlueSparkCircle8Spread2Start[];
extern const u32 gFxWhiteTwinkleCircle8SpreadStart[];

extern const u32 gFxGoldFlashShrinkStart[];
extern const u32 gFxGreenSparkPairSpreadStart[];
extern const u32 gFxRedSparkPairSpreadStart[];
extern const u32 gFxGoldTwinklePairSpreadStart[];

extern const u32 gFxGreenSparkCircle3SpreadStart[];
extern const u32 gFxRedSparkCircle3SpreadStart[];
extern const u32 gFxGoldTwinkleCircle4SpreadStart[];
extern const u32 gFxGreenSparkCircle4Spread1Start[];
extern const u32 gFxRedSparkCircle4Spread1Start[];
extern const u32 gFxGoldTwinkleCircle6SpreadStart[];
extern const u32 gFxGoldRaysShrinkStart[];
extern const u32 gFxGoldFlashShrinkLargeStart[];
extern const u32 gFxGreenSparkCircle4Spread2Start[];
extern const u32 gFxRedSparkCircle4Spread2Start[];
extern const u32 gFxGoldTwinkleCircle8SpreadStart[];

extern const u32 gFxWhiteRaysShrinkStart[];
extern const u32 gFxWhiteRingShrinkStart[];
extern const u32 gFxWhiteTwinkleCircle4TurnStart[];
extern const u32 gFxGoldTwinkleCircle4TurnStart[];

extern const u32 gFxYellowRaysShrinkStart[];
extern const u32 gFxYellowFlashShrinkStart[];
extern const u32 gFxYellowSparkCircle8SpreadStart[];
extern const u32 gFxYellowTwinkleCircle8SpreadStart[];

extern const u32 gFxGreenSmokeRing4SpreadStart[];
extern const u32 gFxRedDropsStart[];
extern const u32 gFxBlueDropsStart[];
extern const u32 gFxBlueDiscSpinShrinkStart[];
extern const u32 gFxRedDiscSpinGrowStart[];

extern const u32 gFxStarTwinsShrink125Start[];
extern const u32 gFxStarTwinsShrink125FlipStart[];
extern const u32 gFxStarTwinsShrink140Start[];
extern const u32 gFxStarTwinsShrink140FlipStart[];
extern const u32 gFxStarTwinsShrink156Start[];
extern const u32 gFxStarTwinsShrink156FlipStart[];

extern const u32 gFxSparkleCircle6SpreadStart[];
extern const u32 gFxSparkleCircle8SpreadStart[];
extern const u32 gFxSpikyFlashGrowTinyStart[];
extern const u32 gFxSpikyFlashGrowLargeStart[];
extern const u32 gFxStarCircle6Spread125Start[];
extern const u32 gFxStarCircle6Spread140Start[];
extern const u32 gFxStarCircle6Spread156Start[];
extern const u32 gFxSpikyFlashGrowSmallStart[];
extern const u32 gFxSpikyFlashGrowMediumStart[];

extern const u32 gFxShockRingGrowSmallStart[];
extern const u32 gFxShockRingGrowLargeStart[];
extern const u32 gFxEmberCircle6SpreadStart[];
extern const u32 gFxEmberCircle8SpreadStart[];
extern const u32 gFxBigEmberCircle8SpreadStart[];
extern const u32 gFxExplosionGrowStart[];
extern const u32 gFxFireRingGrowSmallStart[];
extern const u32 gFxFireRingGrowLargeStart[];
extern const u32 gFxFlaresGrowSmallStart[];
extern const u32 gFxFlaresGrowMediumStart[];
extern const u32 gFxFlaresGrowLargeStart[];
extern const u32 gFxExplosionGrowLongStart[];

extern const u32 gFxBlueSparkRing8SpreadStart[];
extern const u32 gFxStormBallFlatGrowStart[];
extern const u32 gFxLightningFlatGrowEaseStart[];
extern const u32 gFxBlueDiscGrowEaseStart[];
extern const u32 gFxBoltsGrowEaseStart[];
extern const u32 gFxBlueDiscGrowStart[];
extern const u32 gFxBoltsGrowStart[];
extern const u32 gFxLightningFlatGrowStart[];

extern const u32 gFxGoldDiscFlatGrowStart[];
extern const u32 gFxGoldCrossGrowStart[];
extern const u32 gFxStarGlintGrowStart[];
extern const u32 gFxGoldRingGrowStart[];
extern const u32 gFxBlueCrossSpinGrowStart[];
extern const u32 gFxSwirlRingSpinGrowStart[];

extern const u32 gFxSmokeRing8SpreadFastStart[];
extern const u32 gFxSmokeRing8SpreadSlowStart[];
extern const u32 gFxSmokeRing4SpreadSmallStart[];
extern const u32 gFxSplashWideGrowStart[];
extern const u32 gFxSplashTallGrowStart[];

extern const u32 gFxFlatRingGrowStart[];
extern const u32 gFxSpikedRingFlatGrow1Start[];
extern const u32 gFxSpikedRingFlatGrow2Start[];
extern const u32 gFxOrangeRaysGrowLargeStart[];
extern const u32 gFxOrangeRaysGrowSmallStart[];
extern const u32 gFxYellowDiscGrowStart[];
extern const u32 gFxCyanRaysShrinkStart[];

/* ==========================================================================
 * Hits in blue
 * ========================================================================== */

static void fx_blue_flash_shrink(PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    /* Before the first point: finds the part count of the sprite's picture and its rows in the OAM list. */
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        /* Reads the next point of the model. */
        x = *data++;
        y = *data++;
        z = *data++;

        /* Moves a point to the object, mirrored when the object faces left, and from there to the screen. */
        MODEL_PLACE(x, y, z, obj);

        /* Draws the sprite at a point on the screen. The first one uses the rows of the sprite itself, the
         * others take the next free ones of the OAM list. */
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    /* Keeps the OAM rows that the points have taken. */
    MODEL_END(oam, oamTaken);

    size -= shrink;
    shrink = shrink * 31 / 32;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = size;
    *data = shrink;
}

/* Five blue sparks in a ring spread out from the middle, turning as they go, and shrink. */
static void fx_blue_spark_circle5_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 5; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down a little each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 6) / 7;
    spin -= 4;
    size -= 6;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = size;
}

/* Two white twinkles spread apart from the middle. */
static void fx_white_twinkle_pair_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 2; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 0);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread stops quickly */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Six blue sparks in a ring spread out from the middle, turning as they go, and shrink. */
static void fx_blue_spark_circle6_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 6; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down a little each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 6) / 7;
    spin -= 4;
    size -= 6;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = size;
}

/* Four white twinkles in a ring spread out from the middle. */
static void fx_white_twinkle_circle4_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 4; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 32);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread stops quickly */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Eight blue sparks in a ring spread out from the middle, turning as they go, and shrink. */
static void fx_blue_spark_circle8_spread_1(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down a little each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 6) / 7;
    spin -= 4;
    size -= 6;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = size;
}

/* Six white twinkles in a ring spread out from the middle. */
static void fx_white_twinkle_circle6_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 6; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 0);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread stops quickly */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* One blue ray shrinks, quickly at first and then more slowly. */
static void fx_blue_rays_shrink(PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* each frame the size drops by a little less */
    size -= shrink;
    shrink = shrink * 31 / 32;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = size;
    *data = shrink;
}

/* One large blue flash shrinks fast at first, then it soon stops shrinking. */
static void fx_blue_flash_shrink_large(PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* each frame the size drops by much less, so it soon stops */
    size -= shrink;
    shrink = shrink * 15 / 16;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = size;
    *data = shrink;
}

/* Eight blue sparks in a ring spread out from the middle, turning as they go, and shrink. */
static void fx_blue_spark_circle8_spread_2(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down a little each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 6) / 7;
    spin -= 4;
    size -= 6;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = size;
}

/* Eight white twinkles in a ring spread out from the middle. */
static void fx_white_twinkle_circle8_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 0);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread stops quickly */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* ==========================================================================
 * Hits in gold, green and red
 * ========================================================================== */

/* One gold flash shrinks, quickly at first and then more slowly. */
static void fx_gold_flash_shrink(PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* each frame the size drops by a little less */
    size -= shrink;
    shrink = shrink * 31 / 32;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = size;
    *data = shrink;
}

/* Two green sparks spread apart from the middle, turning as they go, and shrink. */
static void fx_green_spark_pair_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 2; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down a little each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 6) / 7;
    spin -= 4;
    size -= 6;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = size;
}

/* Two red sparks spread apart from the middle, turning as they go, and shrink. */
static void fx_red_spark_pair_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 2; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down a little each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 6) / 7;
    spin -= 4;
    size -= 6;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = size;
}

/* Two gold twinkles spread apart from the middle. */
static void fx_gold_twinkle_pair_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 2; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 0);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread stops quickly */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Three green sparks in a ring spread out from the middle, turning as they go, and shrink. */
static void fx_green_spark_circle3_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 3; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down a little each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 6) / 7;
    spin -= 4;
    size -= 6;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = size;
}

/* Three red sparks in a ring spread out from the middle, turning as they go, and shrink. */
static void fx_red_spark_circle3_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 3; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down a little each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 6) / 7;
    spin -= 4;
    size -= 6;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = size;
}

/* Four gold twinkles in a ring spread out from the middle. */
static void fx_gold_twinkle_circle4_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 4; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 32);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread stops quickly */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Four green sparks in a ring spread out from the middle, turning as they go, and shrink. */
static void fx_green_spark_circle4_spread_1(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 4; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down a little each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 6) / 7;
    spin -= 4;
    size -= 6;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = size;
}

/* Four red sparks in a ring spread out from the middle, turning as they go, and shrink. */
static void fx_red_spark_circle4_spread_1(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 4; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down a little each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 6) / 7;
    spin -= 4;
    size -= 6;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = size;
}

/* Six gold twinkles in a ring spread out from the middle. */
static void fx_gold_twinkle_circle6_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 6; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 0);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread stops quickly */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* One gold ray shrinks, quickly at first and then more slowly. */
static void fx_gold_rays_shrink(PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* each frame the size drops by a little less */
    size -= shrink;
    shrink = shrink * 31 / 32;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = size;
    *data = shrink;
}

/* One large gold flash shrinks fast at first, then it soon stops shrinking. */
static void fx_gold_flash_shrink_large(PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* each frame the size drops by much less, so it soon stops */
    size -= shrink;
    shrink = shrink * 15 / 16;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = size;
    *data = shrink;
}

/* Four green sparks in a ring spread out from the middle, turning as they go, and shrink. */
static void fx_green_spark_circle4_spread_2(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 4; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down a little each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 6) / 7;
    spin -= 4;
    size -= 6;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = size;
}

/* Four red sparks in a ring spread out from the middle, turning as they go, and shrink. */
static void fx_red_spark_circle4_spread_2(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 4; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down a little each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 6) / 7;
    spin -= 4;
    size -= 6;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = size;
}

/* Eight gold twinkles in a ring spread out from the middle. */
static void fx_gold_twinkle_circle8_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 0);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread stops quickly */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* ==========================================================================
 * Hits in white
 * ========================================================================== */

/* One white ray shrinks, quickly at first and then more slowly. */
static void fx_white_rays_shrink(PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    s8 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* each frame the size drops by a little less */
    size -= shrink;
    shrink = shrink * 27 / 28;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = size;
    *data = shrink;
}

/* One white ring shrinks, quickly at first and then more slowly. */
static void fx_white_ring_shrink(PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    s8 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* each frame the size drops by a little less */
    size -= shrink;
    shrink = shrink * 21 / 22;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = size;
    *data = shrink;
}

/* Four white twinkles in a ring turn at a fixed size, without spreading. */
static void fx_white_twinkle_circle4_turn(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 4; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the ring turns by the same amount each frame */
    spin -= 3;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* Four gold twinkles in a ring turn at a fixed size, the other way round from the white ones. */
static void fx_gold_twinkle_circle4_turn(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 4; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the ring turns the opposite way to the white twinkles */
    spin += 3;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* ==========================================================================
 * Hits in yellow
 * ========================================================================== */

/* One yellow ray shrinks, quickly at first and then more slowly. */
static void fx_yellow_rays_shrink(PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* each frame the size drops by a little less */
    size -= shrink;
    shrink = shrink * 31 / 32;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = size;
    *data = shrink;
}

/* One yellow flash shrinks fast at first, then it soon stops shrinking. */
static void fx_yellow_flash_shrink(PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* each frame the size drops by much less, so it soon stops */
    size -= shrink;
    shrink = shrink * 15 / 16;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = size;
    *data = shrink;
}

/* Eight yellow sparks in a ring spread out from the middle, turning as they go, and shrink. */
static void fx_yellow_spark_circle8_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down a little each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 6) / 7;
    spin -= 4;
    size -= 6;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = size;
}

/* Eight yellow twinkles in a ring spread out from the middle. */
static void fx_yellow_twinkle_circle8_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 0);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread stops quickly */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* ==========================================================================
 * Smoke, drops and discs
 * ========================================================================== */

/* Four puffs of green smoke in a ring spread out and rise, and keep the same sprite size. */
static void fx_green_smoke_ring4_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 4; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);

        /* the puffs sit eight pixels higher */
        y -= 8 * ONE_PIXEL;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down only a little each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    sprite->scaleX = 280;
    sprite->scaleY = 280;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* The word of its state fades but is not used. */
static void fx_red_drops(PointModel *obj)
{
    u32 *data = obj->data;
    s32 unused = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    unused = (unused * 31) / 32;

    data = obj->data;
    *data = unused;
}

/* The word of its state fades but is not used. */
static void fx_blue_drops(PointModel *obj)
{
    u32 *data = obj->data;
    s32 unused = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    unused = (unused * 31) / 32;

    data = obj->data;
    *data = unused;
}

/* Shrinks fast at first, then by 6 a frame. */
static void fx_blue_disc_spin_shrink(PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    s32 turn = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    size = size - shrink - 6;
    shrink /= 2;
    turn -= 6;

    sprite->scaleX = size;
    sprite->scaleY = size;

    /* the disc turns, the other way when it faces left */
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;

    data = obj->data;
    *data++ = size;
    *data++ = shrink;
    *data = turn;
}

/* Grows; `shrink` starts below 0. */
static void fx_red_disc_spin_grow(PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    s32 turn = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    size = size - shrink + 6;
    shrink = (shrink * 3) / 5;
    turn += 6;

    sprite->scaleX = size;
    sprite->scaleY = size;

    /* the disc turns, the other way when it faces left */
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;

    data = obj->data;
    *data++ = size;
    *data++ = shrink;
    *data = turn;
}

/* ==========================================================================
 * Stars, sparkles and spiky flashes
 * ========================================================================== */

/* A star starts at 125 percent size and shrinks one step a frame. */
static void fx_star_twins_shrink_125(PointModel *obj)
{
    u32 *data = obj->data;
    s32 unused = *data++;
    s32 age = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* one step smaller each frame */
    age++;
    sprite->scaleX = 0x140 - age;
    sprite->scaleY = 0x140 - age;

    data = obj->data;
    *data++ = unused;
    *data = age;
}

/* The same star as fx_star_twins_shrink_125, but its sprite is flipped sideways. */
static void fx_star_twins_shrink_125_flip(PointModel *obj)
{
    u32 *data = obj->data;
    s32 unused = *data++;
    s32 age = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the same shrink as the star without the flip */
    age++;
    sprite->scaleX = 0x140 - age;
    sprite->scaleY = 0x140 - age;

    data = obj->data;
    *data++ = unused;
    *data = age;
}

/* A star starts at 140 percent size and shrinks one step a frame. */
static void fx_star_twins_shrink_140(PointModel *obj)
{
    u32 *data = obj->data;
    s32 unused = *data++;
    s32 age = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* one step smaller each frame */
    age++;
    sprite->scaleX = 0x168 - age;
    sprite->scaleY = 0x168 - age;

    data = obj->data;
    *data++ = unused;
    *data = age;
}

/* The same star as fx_star_twins_shrink_140, but its sprite is flipped sideways. */
static void fx_star_twins_shrink_140_flip(PointModel *obj)
{
    u32 *data = obj->data;
    s32 unused = *data++;
    s32 age = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the same shrink as the star without the flip */
    age++;
    sprite->scaleX = 0x168 - age;
    sprite->scaleY = 0x168 - age;

    data = obj->data;
    *data++ = unused;
    *data = age;
}

/* A star starts at 156 percent size and shrinks one step a frame. */
static void fx_star_twins_shrink_156(PointModel *obj)
{
    u32 *data = obj->data;
    s32 unused = *data++;
    s32 age = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* one step smaller each frame */
    age++;
    sprite->scaleX = 0x190 - age;
    sprite->scaleY = 0x190 - age;

    data = obj->data;
    *data++ = unused;
    *data = age;
}

/* The same star as fx_star_twins_shrink_156, but its sprite is flipped sideways. */
static void fx_star_twins_shrink_156_flip(PointModel *obj)
{
    u32 *data = obj->data;
    s32 unused = *data++;
    s32 age = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the same shrink as the star without the flip */
    age++;
    sprite->scaleX = 0x190 - age;
    sprite->scaleY = 0x190 - age;

    data = obj->data;
    *data++ = unused;
    *data = age;
}

/* Six sparkles in a ring spread out from the middle. */
static void fx_sparkle_circle6_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 6; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 0);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread stops quickly */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Eight sparkles in a ring spread out from the middle. */
static void fx_sparkle_circle8_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 0);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread stops quickly */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* A tiny spiky flash grows by the same step each frame. */
static void fx_spiky_flash_grow_tiny(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth does not slow down: the same step each frame */
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* A large spiky flash grows by the same step each frame. */
static void fx_spiky_flash_grow_large(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth does not slow down: the same step each frame */
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* Six stars in a ring spread out, and each starts at 125 percent and shrinks one step a frame. */
static void fx_star_circle6_spread_125(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 age = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 6; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down quickly */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 3) / 4;
    age++;
    sprite->scaleX = 0x140 - age;
    sprite->scaleY = 0x140 - age;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = age;
}

/* Six stars in a ring spread out, and each starts at 140 percent and shrinks one step a frame. */
static void fx_star_circle6_spread_140(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 age = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 6; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down quickly */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 3) / 4;
    age++;
    sprite->scaleX = 360 - age;
    sprite->scaleY = 360 - age;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = age;
}

/* Six stars in a ring spread out, and each starts at 156 percent and shrinks one step a frame. */
static void fx_star_circle6_spread_156(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 age = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 6; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down quickly */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 3) / 4;
    age++;
    sprite->scaleX = 400 - age;
    sprite->scaleY = 400 - age;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = age;
}

/* A small spiky flash grows by the same step each frame. */
static void fx_spiky_flash_grow_small(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth does not slow down: the same step each frame */
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* A medium spiky flash grows by the same step each frame. */
static void fx_spiky_flash_grow_medium(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth does not slow down: the same step each frame */
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* ==========================================================================
 * Shock rings, embers and explosions
 * ========================================================================== */

/* A small shock ring grows by the same step each frame. */
static void fx_shock_ring_grow_small(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth does not slow down: the same step each frame */
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* A large shock ring grows by the same step each frame. */
static void fx_shock_ring_grow_large(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth does not slow down: the same step each frame */
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* Six embers in a ring spread out from the middle. */
static void fx_ember_circle6_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 6; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 32);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread stops quickly */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Eight embers in a ring spread out from the middle. */
static void fx_ember_circle8_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 32);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread stops quickly */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Eight big embers in a ring spread out from the middle. */
static void fx_big_ember_circle8_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 32);
        MODEL_ROTATE(y, z, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread stops quickly */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* An explosion grows by the same step each frame. */
static void fx_explosion_grow(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth does not slow down: the same step each frame */
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* A small ring of fire grows by the same step each frame. */
static void fx_fire_ring_grow_small(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth does not slow down: the same step each frame */
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* A large ring of fire grows by the same step each frame. */
static void fx_fire_ring_grow_large(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth does not slow down: the same step each frame */
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* A small flare grows by the same step each frame. */
static void fx_flares_grow_small(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth does not slow down: the same step each frame */
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* A medium flare grows by the same step each frame. */
static void fx_flares_grow_medium(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth does not slow down: the same step each frame */
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* A large flare grows by the same step each frame. */
static void fx_flares_grow_large(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth does not slow down: the same step each frame */
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* A long explosion grows by the same step each frame. */
static void fx_explosion_grow_long(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth does not slow down: the same step each frame */
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* ==========================================================================
 * Lightning and storms
 * ========================================================================== */

/* Eight blue sparks in a ring spread out from the middle. */
static void fx_blue_spark_ring8_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 32);
        MODEL_ROTATE(y, z, 16);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread stops quickly */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* A storm ball spreads out flat, a third as high as it is wide. */
static void fx_storm_ball_flat_grow(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth slows down a little each frame */
    size += growth;
    growth = (growth * 6) / 7;
    sprite->scaleX = size;
    sprite->scaleY = size / 3;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* Lightning spreads out flat, a third as high as it is wide, and its growth slows down. */
static void fx_lightning_flat_grow_ease(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth slows down quickly */
    size += growth;
    growth = (growth * 2) / 3;
    sprite->scaleX = size;
    sprite->scaleY = size / 3;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* A blue disc grows, and its growth slows down each frame. */
static void fx_blue_disc_grow_ease(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth slows down each frame */
    size += growth;
    growth = (growth * 4) / 5;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* Bolts grow, and their growth slows down a little each frame. */
static void fx_bolts_grow_ease(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth slows down a little each frame */
    size += growth;
    growth = (growth * 6) / 7;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* A blue disc grows by the same step each frame. */
static void fx_blue_disc_grow(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth does not slow down: the same step each frame */
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* Bolts grow by the same step each frame. */
static void fx_bolts_grow(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth does not slow down: the same step each frame */
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* It lies flat: its height is a fraction of its width. */
static void fx_lightning_flat_grow(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth does not slow down: the same step each frame */
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size / 3;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* ==========================================================================
 * Discs, crosses and rings
 * ========================================================================== */

/* A gold disc grows flat, half as high as it is wide, by the same step each frame. */
static void fx_gold_disc_flat_grow(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth does not slow down: the same step each frame */
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size / 2;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* A gold cross grows by the same step each frame. */
static void fx_gold_cross_grow(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth does not slow down: the same step each frame */
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* A star glint grows by the same step each frame. */
static void fx_star_glint_grow(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth does not slow down: the same step each frame */
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* A gold ring grows by the same step each frame. */
static void fx_gold_ring_grow(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth does not slow down: the same step each frame */
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* A blue cross grows and turns, by the same step each frame. */
static void fx_blue_cross_spin_grow(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    s32 turn = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    size += growth;
    turn += 2;
    sprite->scaleX = size;
    sprite->scaleY = size;

    /* the cross turns by the same amount each frame, the other way when it faces left */
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;

    data = obj->data;
    *data++ = growth;
    *data++ = size;
    *data = turn;
}

/* A swirl ring grows and turns, by the same step each frame. */
static void fx_swirl_ring_spin_grow(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    s32 turn = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    size += growth;
    turn -= 4;
    sprite->scaleX = size;
    sprite->scaleY = size;

    /* the ring turns by the same amount each frame, the other way when it faces left */
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;

    data = obj->data;
    *data++ = growth;
    *data++ = size;
    *data = turn;
}

/* ==========================================================================
 * Smoke and splashes
 * ========================================================================== */

/* Eight puffs of smoke in a ring spread out fast and rise. */
static void fx_smoke_ring8_spread_fast(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);

        /* the puffs sit eight pixels higher */
        y -= 8 * ONE_PIXEL;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down only a little each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    sprite->scaleX = 260;
    sprite->scaleY = 260;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* Eight puffs of smoke in a ring spread out more slowly than the fast ones, and rise. */
static void fx_smoke_ring8_spread_slow(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);

        /* the puffs sit eight pixels higher */
        y -= 8 * ONE_PIXEL;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down only a little each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    sprite->scaleX = 260;
    sprite->scaleY = 260;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* Four small puffs of smoke in a ring spread out and rise. */
static void fx_smoke_ring4_spread_small(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 4; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 64);
        MODEL_ROTATE(y, z, 12);

        /* the puffs sit eight pixels higher */
        y -= 8 * ONE_PIXEL;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down only a little each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    sprite->scaleX = 240;
    sprite->scaleY = 240;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* A splash grows wider than it is tall, by the same step each frame. */
static void fx_splash_wide_grow(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the width is 32 more than the size and the height 32 less */
    size += growth;
    sprite->scaleX = size + 32;
    sprite->scaleY = size - 32;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* A splash grows taller than it is wide, by the same step each frame. */
static void fx_splash_tall_grow(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the height is 32 more than the size and the width 32 less */
    size += growth;
    sprite->scaleX = size - 32;
    sprite->scaleY = size + 32;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* ==========================================================================
 * Rings, rays and discs on the ground
 * ========================================================================== */

/* A flat ring grows, half as high as it is wide, by the same step each frame. */
static void fx_flat_ring_grow(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth does not slow down: the same step each frame */
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size / 2;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* A spiked ring grows flat, a third as high as it is wide, by the same step each frame. */
static void fx_spiked_ring_flat_grow_1(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    s32 spin = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size / 3;

    /* the ring keeps its turn, the other way when it faces left */
    sprite->rotation = (obj->mirrored ? -spin : spin) << 8;

    data = obj->data;
    *data++ = growth;
    *data++ = size;
    *data = spin;
}

/* A spiked ring grows flat, a third as high as it is wide, by the same step each frame. */
static void fx_spiked_ring_flat_grow_2(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    s32 turn = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size / 3;

    /* the ring keeps its turn, the other way when it faces left */
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;

    data = obj->data;
    *data++ = growth;
    *data++ = size;
    *data = turn;
}

/* A large orange ray grows by the same step each frame. */
static void fx_orange_rays_grow_large(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth does not slow down: the same step each frame */
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* A small orange ray grows by the same step each frame. */
static void fx_orange_rays_grow_small(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth does not slow down: the same step each frame */
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* A yellow disc grows by the same step each frame. */
static void fx_yellow_disc_grow(PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the growth does not slow down: the same step each frame */
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* A cyan ray shrinks by the same step each frame. */
static void fx_cyan_rays_shrink(PointModel *obj)
{
    u32 *data = obj->data;
    s32 shrink = *data++;
    s32 size = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the shrink does not slow down: the same step each frame */
    size -= shrink;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = shrink;
    *data = size;
}

/* Returns font `index` of the text printer: its glyph sets. */
u32 **get_font(u32 index)
{
    return gFonts[index];
}

/* ==========================================================================
 * The functions that start them
 * ========================================================================== */

void spawn_fx_blue_flash_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 19, fx_blue_flash_shrink, FX_SPRITE_HIT_BLUE, 2, 0, 1, mirrored, mirrored,
                      gFxBlueFlashShrinkStart, 2);
}

void spawn_fx_blue_spark_circle5_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 15, fx_blue_spark_circle5_spread, FX_SPRITE_HIT_BLUE, 1, 0, 5, mirrored,
                      mirrored, gFxBlueSparkCircle5SpreadStart, 4);
}

void spawn_fx_white_twinkle_pair_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_white_twinkle_pair_spread, FX_SPRITE_HIT_BLUE, 0, 0, 2, mirrored,
                      mirrored, gFxWhiteTwinklePairSpreadStart, 2);
}

void spawn_fx_blue_spark_circle6_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 15, fx_blue_spark_circle6_spread, FX_SPRITE_HIT_BLUE, 1, 0, 6, mirrored,
                      mirrored, gFxBlueSparkCircle6SpreadStart, 4);
}

void spawn_fx_white_twinkle_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_white_twinkle_circle4_spread, FX_SPRITE_HIT_BLUE, 0, 0, 4, mirrored,
                      mirrored, gFxWhiteTwinkleCircle4SpreadStart, 2);
}

void spawn_fx_blue_spark_circle8_spread_1(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 15, fx_blue_spark_circle8_spread_1, FX_SPRITE_HIT_BLUE, 1, 0, 8, mirrored,
                      mirrored, gFxBlueSparkCircle8Spread1Start, 4);
}

void spawn_fx_white_twinkle_circle6_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_white_twinkle_circle6_spread, FX_SPRITE_HIT_BLUE, 0, 0, 6, mirrored,
                      mirrored, gFxWhiteTwinkleCircle6SpreadStart, 2);
}

void spawn_fx_blue_rays_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 11, fx_blue_rays_shrink, FX_SPRITE_HIT_BLUE, 3, 0, 1, mirrored, mirrored,
                      gFxBlueRaysShrinkStart, 2);
}

void spawn_fx_blue_flash_shrink_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 19, fx_blue_flash_shrink_large, FX_SPRITE_HIT_BLUE, 2, 0, 1, mirrored,
                      mirrored, gFxBlueFlashShrinkLargeStart, 2);
}

void spawn_fx_blue_spark_circle8_spread_2(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 15, fx_blue_spark_circle8_spread_2, FX_SPRITE_HIT_BLUE, 1, 0, 8, mirrored,
                      mirrored, gFxBlueSparkCircle8Spread2Start, 4);
}

void spawn_fx_white_twinkle_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_white_twinkle_circle8_spread, FX_SPRITE_HIT_BLUE, 0, 0, 8, mirrored,
                      mirrored, gFxWhiteTwinkleCircle8SpreadStart, 2);
}

void spawn_fx_gold_flash_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 19, fx_gold_flash_shrink, FX_SPRITE_HIT_GOLD, 2, 0, 1, mirrored, mirrored,
                      gFxGoldFlashShrinkStart, 2);
}

void spawn_fx_green_spark_pair_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 15, fx_green_spark_pair_spread, FX_SPRITE_HIT_GOLD, 1, 0, 2, mirrored,
                      mirrored, gFxGreenSparkPairSpreadStart, 4);
}

void spawn_fx_red_spark_pair_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 15, fx_red_spark_pair_spread, FX_SPRITE_HIT_GOLD, 4, 0, 2, mirrored, mirrored,
                      gFxRedSparkPairSpreadStart, 4);
}

void spawn_fx_gold_twinkle_pair_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_gold_twinkle_pair_spread, FX_SPRITE_HIT_GOLD, 0, 0, 2, mirrored,
                      mirrored, gFxGoldTwinklePairSpreadStart, 2);
}

void spawn_fx_green_spark_circle3_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 15, fx_green_spark_circle3_spread, FX_SPRITE_HIT_GOLD, 1, 0, 3, mirrored,
                      mirrored, gFxGreenSparkCircle3SpreadStart, 4);
}

void spawn_fx_red_spark_circle3_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 15, fx_red_spark_circle3_spread, FX_SPRITE_HIT_GOLD, 4, 0, 3, mirrored,
                      mirrored, gFxRedSparkCircle3SpreadStart, 4);
}

void spawn_fx_gold_twinkle_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_gold_twinkle_circle4_spread, FX_SPRITE_HIT_GOLD, 0, 0, 4, mirrored,
                      mirrored, gFxGoldTwinkleCircle4SpreadStart, 2);
}

void spawn_fx_green_spark_circle4_spread_1(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 15, fx_green_spark_circle4_spread_1, FX_SPRITE_HIT_GOLD, 1, 0, 4, mirrored,
                      mirrored, gFxGreenSparkCircle4Spread1Start, 4);
}

void spawn_fx_red_spark_circle4_spread_1(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 15, fx_red_spark_circle4_spread_1, FX_SPRITE_HIT_GOLD, 4, 0, 4, mirrored,
                      mirrored, gFxRedSparkCircle4Spread1Start, 4);
}

void spawn_fx_gold_twinkle_circle6_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_gold_twinkle_circle6_spread, FX_SPRITE_HIT_GOLD, 0, 0, 6, mirrored,
                      mirrored, gFxGoldTwinkleCircle6SpreadStart, 2);
}

void spawn_fx_gold_rays_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 11, fx_gold_rays_shrink, FX_SPRITE_HIT_GOLD, 3, 0, 1, mirrored, mirrored,
                      gFxGoldRaysShrinkStart, 2);
}

void spawn_fx_gold_flash_shrink_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 19, fx_gold_flash_shrink_large, FX_SPRITE_HIT_GOLD, 2, 0, 1, mirrored,
                      mirrored, gFxGoldFlashShrinkLargeStart, 2);
}

void spawn_fx_green_spark_circle4_spread_2(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 15, fx_green_spark_circle4_spread_2, FX_SPRITE_HIT_GOLD, 1, 0, 4, mirrored,
                      mirrored, gFxGreenSparkCircle4Spread2Start, 4);
}

void spawn_fx_red_spark_circle4_spread_2(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 15, fx_red_spark_circle4_spread_2, FX_SPRITE_HIT_GOLD, 4, 0, 4, mirrored,
                      mirrored, gFxRedSparkCircle4Spread2Start, 4);
}

void spawn_fx_gold_twinkle_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_gold_twinkle_circle8_spread, FX_SPRITE_HIT_GOLD, 0, 0, 8, mirrored,
                      mirrored, gFxGoldTwinkleCircle8SpreadStart, 2);
}

void spawn_fx_white_rays_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 17, fx_white_rays_shrink, FX_SPRITE_HIT_WHITE, 2, 0, 1, mirrored, mirrored,
                      gFxWhiteRaysShrinkStart, 2);
}

void spawn_fx_white_ring_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 19, fx_white_ring_shrink, FX_SPRITE_HIT_WHITE, 1, 0, 1, mirrored, mirrored,
                      gFxWhiteRingShrinkStart, 2);
}

void spawn_fx_white_twinkle_circle4_turn(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_white_twinkle_circle4_turn, FX_SPRITE_HIT_WHITE, 0, 0, 4, mirrored,
                      mirrored, gFxWhiteTwinkleCircle4TurnStart, 3);
}

void spawn_fx_gold_twinkle_circle4_turn(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_gold_twinkle_circle4_turn, FX_SPRITE_HIT_GOLD, 0, 0, 4, mirrored,
                      mirrored, gFxGoldTwinkleCircle4TurnStart, 3);
}

void spawn_fx_yellow_rays_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 11, fx_yellow_rays_shrink, FX_SPRITE_HIT_YELLOW, 3, 0, 1, mirrored, mirrored,
                      gFxYellowRaysShrinkStart, 2);
}

void spawn_fx_yellow_flash_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 19, fx_yellow_flash_shrink, FX_SPRITE_HIT_YELLOW, 2, 0, 1, mirrored, mirrored,
                      gFxYellowFlashShrinkStart, 2);
}

void spawn_fx_yellow_spark_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 15, fx_yellow_spark_circle8_spread, FX_SPRITE_HIT_YELLOW, 1, 0, 8, mirrored,
                      mirrored, gFxYellowSparkCircle8SpreadStart, 4);
}

void spawn_fx_yellow_twinkle_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_yellow_twinkle_circle8_spread, FX_SPRITE_HIT_YELLOW, 0, 0, 8, mirrored,
                      mirrored, gFxYellowTwinkleCircle8SpreadStart, 2);
}

void spawn_fx_green_smoke_ring4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_green_smoke_ring4_spread, FX_SPRITE_GREEN_SMOKE, 0, 0, 4, mirrored, 0,
                      gFxGreenSmokeRing4SpreadStart, 3);
}

void spawn_fx_red_drops(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 21, fx_red_drops, FX_SPRITE_DROPS, 2, 0, 1, mirrored, mirrored,
                      gFxRedDropsStart, 1);
}

void spawn_fx_blue_drops(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 21, fx_blue_drops, FX_SPRITE_DROPS, 3, 0, 1, mirrored, mirrored,
                      gFxBlueDropsStart, 1);
}

void spawn_fx_blue_disc_spin_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 37, fx_blue_disc_spin_shrink, FX_SPRITE_DROPS, 1, 0, 1, mirrored, mirrored,
                      gFxBlueDiscSpinShrinkStart, 3);
}

void spawn_fx_red_disc_spin_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 37, fx_red_disc_spin_grow, FX_SPRITE_DROPS, 0, 0, 1, mirrored, mirrored,
                      gFxRedDiscSpinGrowStart, 3);
}

void spawn_fx_star_twins_shrink_125(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_twins_shrink_125, FX_SPRITE_STAR, 13, 0, 1, mirrored, 0,
                      gFxStarTwinsShrink125Start, 2);
}

void spawn_fx_star_twins_shrink_125_flip(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_twins_shrink_125_flip, FX_SPRITE_STAR, 13, 0, 1, mirrored, mirrored,
                      gFxStarTwinsShrink125FlipStart, 2);
}

void spawn_fx_star_twins_shrink_140(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_twins_shrink_140, FX_SPRITE_STAR, 13, 0, 1, mirrored, 0,
                      gFxStarTwinsShrink140Start, 2);
}

void spawn_fx_star_twins_shrink_140_flip(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_twins_shrink_140_flip, FX_SPRITE_STAR, 13, 0, 1, mirrored, mirrored,
                      gFxStarTwinsShrink140FlipStart, 2);
}

void spawn_fx_star_twins_shrink_156(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_twins_shrink_156, FX_SPRITE_STAR, 13, 0, 1, mirrored, 0,
                      gFxStarTwinsShrink156Start, 2);
}

void spawn_fx_star_twins_shrink_156_flip(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_twins_shrink_156_flip, FX_SPRITE_STAR, 13, 0, 1, mirrored, mirrored,
                      gFxStarTwinsShrink156FlipStart, 2);
}

void spawn_fx_sparkle_circle6_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_sparkle_circle6_spread, FX_SPRITE_SHOCK, 0, 0, 6, mirrored, mirrored,
                      gFxSparkleCircle6SpreadStart, 2);
}

void spawn_fx_sparkle_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_sparkle_circle8_spread, FX_SPRITE_SHOCK, 0, 0, 8, mirrored, mirrored,
                      gFxSparkleCircle8SpreadStart, 2);
}

void spawn_fx_spiky_flash_grow_tiny(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_spiky_flash_grow_tiny, FX_SPRITE_SHOCK, 1, 0, 1, mirrored, mirrored,
                      gFxSpikyFlashGrowTinyStart, 2);
}

void spawn_fx_spiky_flash_grow_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_spiky_flash_grow_large, FX_SPRITE_SHOCK, 1, 0, 1, mirrored, mirrored,
                      gFxSpikyFlashGrowLargeStart, 2);
}

void spawn_fx_star_circle6_spread_125(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_circle6_spread_125, FX_SPRITE_STAR, 10, 0, 6, mirrored, mirrored,
                      gFxStarCircle6Spread125Start, 3);
}

void spawn_fx_star_circle6_spread_140(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_circle6_spread_140, FX_SPRITE_STAR, 10, 0, 6, mirrored, mirrored,
                      gFxStarCircle6Spread140Start, 3);
}

void spawn_fx_star_circle6_spread_156(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_circle6_spread_156, FX_SPRITE_STAR, 10, 0, 6, mirrored, mirrored,
                      gFxStarCircle6Spread156Start, 3);
}

void spawn_fx_spiky_flash_grow_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_spiky_flash_grow_small, FX_SPRITE_SHOCK, 1, 0, 1, mirrored, mirrored,
                      gFxSpikyFlashGrowSmallStart, 2);
}

void spawn_fx_spiky_flash_grow_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_spiky_flash_grow_medium, FX_SPRITE_SHOCK, 1, 0, 1, mirrored, mirrored,
                      gFxSpikyFlashGrowMediumStart, 2);
}

void spawn_fx_shock_ring_grow_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 5, fx_shock_ring_grow_small, FX_SPRITE_SHOCK, 2, 0, 1, mirrored, mirrored,
                      gFxShockRingGrowSmallStart, 2);
}

void spawn_fx_shock_ring_grow_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 5, fx_shock_ring_grow_large, FX_SPRITE_SHOCK, 2, 0, 1, mirrored, mirrored,
                      gFxShockRingGrowLargeStart, 2);
}

void spawn_fx_ember_circle6_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 11, fx_ember_circle6_spread, FX_SPRITE_EXPLOSION, 0, 0, 6, mirrored, mirrored,
                      gFxEmberCircle6SpreadStart, 2);
}

void spawn_fx_ember_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 11, fx_ember_circle8_spread, FX_SPRITE_EXPLOSION, 0, 0, 8, mirrored, mirrored,
                      gFxEmberCircle8SpreadStart, 2);
}

void spawn_fx_big_ember_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 11, fx_big_ember_circle8_spread, FX_SPRITE_EXPLOSION, 4, 0, 8, mirrored,
                      mirrored, gFxBigEmberCircle8SpreadStart, 2);
}

void spawn_fx_explosion_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 13, fx_explosion_grow, FX_SPRITE_EXPLOSION, 2, 0, 1, mirrored, mirrored,
                      gFxExplosionGrowStart, 2);
}

void spawn_fx_fire_ring_grow_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_fire_ring_grow_small, FX_SPRITE_EXPLOSION, 1, 0, 1, mirrored, mirrored,
                      gFxFireRingGrowSmallStart, 2);
}

void spawn_fx_fire_ring_grow_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_fire_ring_grow_large, FX_SPRITE_EXPLOSION, 1, 0, 1, mirrored, mirrored,
                      gFxFireRingGrowLargeStart, 2);
}

void spawn_fx_flares_grow_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_flares_grow_small, FX_SPRITE_EXPLOSION, 3, 0, 1, mirrored, mirrored,
                      gFxFlaresGrowSmallStart, 2);
}

void spawn_fx_flares_grow_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_flares_grow_medium, FX_SPRITE_EXPLOSION, 3, 0, 1, mirrored, mirrored,
                      gFxFlaresGrowMediumStart, 2);
}

void spawn_fx_flares_grow_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_flares_grow_large, FX_SPRITE_EXPLOSION, 3, 0, 1, mirrored, mirrored,
                      gFxFlaresGrowLargeStart, 2);
}

void spawn_fx_explosion_grow_long(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 17, fx_explosion_grow_long, FX_SPRITE_EXPLOSION, 2, 0, 1, mirrored, mirrored,
                      gFxExplosionGrowLongStart, 2);
}

void spawn_fx_blue_spark_ring8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 11, fx_blue_spark_ring8_spread, FX_SPRITE_LIGHTNING, 0, 0, 8, mirrored,
                      mirrored, gFxBlueSparkRing8SpreadStart, 2);
}

void spawn_fx_storm_ball_flat_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 25, fx_storm_ball_flat_grow, FX_SPRITE_LIGHTNING, 1, 0, 1, mirrored, mirrored,
                      gFxStormBallFlatGrowStart, 2);
}

void spawn_fx_lightning_flat_grow_ease(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 25, fx_lightning_flat_grow_ease, FX_SPRITE_LIGHTNING, 4, 0, 1, mirrored,
                      mirrored, gFxLightningFlatGrowEaseStart, 2);
}

void spawn_fx_blue_disc_grow_ease(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 33, fx_blue_disc_grow_ease, FX_SPRITE_LIGHTNING, 2, 0, 1, mirrored, mirrored,
                      gFxBlueDiscGrowEaseStart, 2);
}

void spawn_fx_bolts_grow_ease(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 25, fx_bolts_grow_ease, FX_SPRITE_LIGHTNING, 3, 0, 1, mirrored, mirrored,
                      gFxBoltsGrowEaseStart, 2);
}

void spawn_fx_blue_disc_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 13, fx_blue_disc_grow, FX_SPRITE_LIGHTNING, 2, 0, 1, mirrored, mirrored,
                      gFxBlueDiscGrowStart, 2);
}

void spawn_fx_bolts_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_bolts_grow, FX_SPRITE_LIGHTNING, 3, 0, 1, mirrored, mirrored,
                      gFxBoltsGrowStart, 2);
}

void spawn_fx_lightning_flat_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_lightning_flat_grow, FX_SPRITE_LIGHTNING, 4, 0, 1, mirrored, mirrored,
                      gFxLightningFlatGrowStart, 2);
}

void spawn_fx_gold_disc_flat_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_gold_disc_flat_grow, FX_SPRITE_GOLD_FLASH, 0, 0, 1, mirrored, mirrored,
                      gFxGoldDiscFlatGrowStart, 2);
}

void spawn_fx_gold_cross_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 5, fx_gold_cross_grow, FX_SPRITE_GOLD_FLASH, 1, 0, 1, mirrored, mirrored,
                      gFxGoldCrossGrowStart, 2);
}

void spawn_fx_star_glint_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 5, fx_star_glint_grow, FX_SPRITE_GLINT, 0, 0, 1, mirrored, mirrored,
                      gFxStarGlintGrowStart, 2);
}

void spawn_fx_gold_ring_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 11, fx_gold_ring_grow, FX_SPRITE_GLINT, 2, 0, 1, mirrored, mirrored,
                      gFxGoldRingGrowStart, 2);
}

void spawn_fx_blue_cross_spin_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_blue_cross_spin_grow, FX_SPRITE_GLINT, 1, 0, 1, mirrored, mirrored,
                      gFxBlueCrossSpinGrowStart, 3);
}

void spawn_fx_swirl_ring_spin_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 13, fx_swirl_ring_spin_grow, FX_SPRITE_SWIRL, 0, 0, 1, mirrored, mirrored,
                      gFxSwirlRingSpinGrowStart, 3);
}

void spawn_fx_smoke_ring8_spread_fast(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_ring8_spread_fast, FX_SPRITE_SPLASH, 0, 0, 8, mirrored, 0,
                      gFxSmokeRing8SpreadFastStart, 3);
}

void spawn_fx_smoke_ring8_spread_slow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_ring8_spread_slow, FX_SPRITE_SPLASH, 0, 0, 8, mirrored, 0,
                      gFxSmokeRing8SpreadSlowStart, 3);
}

void spawn_fx_smoke_ring4_spread_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_ring4_spread_small, FX_SPRITE_SPLASH, 0, 0, 4, mirrored, 0,
                      gFxSmokeRing4SpreadSmallStart, 2);
}

void spawn_fx_splash_wide_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_splash_wide_grow, FX_SPRITE_SPLASH, 2, 0, 1, mirrored, mirrored,
                      gFxSplashWideGrowStart, 2);
}

void spawn_fx_splash_tall_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_splash_tall_grow, FX_SPRITE_SPLASH, 1, 0, 1, mirrored, mirrored,
                      gFxSplashTallGrowStart, 2);
}

void spawn_fx_flat_ring_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_flat_ring_grow, FX_SPRITE_SWIRL, 1, 0, 1, mirrored, mirrored,
                      gFxFlatRingGrowStart, 2);
}

void spawn_fx_spiked_ring_flat_grow_1(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_spiked_ring_flat_grow_1, FX_SPRITE_SPIKED_RING, 0, 0, 1, mirrored, 0,
                      gFxSpikedRingFlatGrow1Start, 3);
}

void spawn_fx_spiked_ring_flat_grow_2(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_spiked_ring_flat_grow_2, FX_SPRITE_SPIKED_RING, 0, 0, 1, mirrored, 0,
                      gFxSpikedRingFlatGrow2Start, 3);
}

void spawn_fx_orange_rays_grow_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 7, fx_orange_rays_grow_large, FX_SPRITE_ORANGE_RAYS, 0, 0, 1, mirrored,
                      mirrored, gFxOrangeRaysGrowLargeStart, 2);
}

void spawn_fx_orange_rays_grow_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_orange_rays_grow_small, FX_SPRITE_ORANGE_RAYS, 0, 0, 1, mirrored,
                      mirrored, gFxOrangeRaysGrowSmallStart, 2);
}

void spawn_fx_yellow_disc_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_yellow_disc_grow, FX_SPRITE_ORANGE_RAYS, 1, 0, 1, mirrored, mirrored,
                      gFxYellowDiscGrowStart, 2);
}

void spawn_fx_cyan_rays_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 17, fx_cyan_rays_shrink, FX_SPRITE_CYAN_RAYS, 0, 0, 1, mirrored, mirrored,
                      gFxCyanRaysShrinkStart, 2);
}
