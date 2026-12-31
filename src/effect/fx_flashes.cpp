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

static void fx_blue_flash_shrink(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    /* Before the first point: finds the part count of the sprite's picture and its rows in the OAM list. */
    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        /* Reads the next point of the model. */
        x = *data++;
        y = *data++;
        z = *data++;

        /* Moves a point to the object, mirrored when the object faces left, and from there to the screen. */
        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        /* Draws the sprite at a point on the screen. The first one uses the rows of the sprite itself, the
         * others take the next free ones of the OAM list. */
        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    /* Keeps the OAM rows that the points have taken. */
    if (oamTaken)
        gActiveObjList->oamCur = oam;

    size -= shrink;
    shrink = shrink * 31 / 32;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = size;
    *data = shrink;
}

static void fx_blue_spark_circle5_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 5; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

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

static void fx_white_twinkle_pair_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 2; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[0] / 64) - gSineTable[0] / 64 * x) / 256;
        x = (x * (gCosineTable[0] / 64) + gSineTable[0] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_blue_spark_circle6_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 6; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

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

static void fx_white_twinkle_circle4_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 4; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[32] / 64) - gSineTable[32] / 64 * x) / 256;
        x = (x * (gCosineTable[32] / 64) + gSineTable[32] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_blue_spark_circle8_spread_1(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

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

static void fx_white_twinkle_circle6_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 6; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[0] / 64) - gSineTable[0] / 64 * x) / 256;
        x = (x * (gCosineTable[0] / 64) + gSineTable[0] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_blue_rays_shrink(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    size -= shrink;
    shrink = shrink * 31 / 32;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = size;
    *data = shrink;
}

static void fx_blue_flash_shrink_large(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    size -= shrink;
    shrink = shrink * 15 / 16;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = size;
    *data = shrink;
}

static void fx_blue_spark_circle8_spread_2(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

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

static void fx_white_twinkle_circle8_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[0] / 64) - gSineTable[0] / 64 * x) / 256;
        x = (x * (gCosineTable[0] / 64) + gSineTable[0] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_gold_flash_shrink(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    size -= shrink;
    shrink = shrink * 31 / 32;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = size;
    *data = shrink;
}

static void fx_green_spark_pair_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 2; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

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

static void fx_red_spark_pair_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 2; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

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

static void fx_gold_twinkle_pair_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 2; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[0] / 64) - gSineTable[0] / 64 * x) / 256;
        x = (x * (gCosineTable[0] / 64) + gSineTable[0] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_green_spark_circle3_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 3; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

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

static void fx_red_spark_circle3_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 3; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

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

static void fx_gold_twinkle_circle4_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 4; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[32] / 64) - gSineTable[32] / 64 * x) / 256;
        x = (x * (gCosineTable[32] / 64) + gSineTable[32] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_green_spark_circle4_spread_1(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 4; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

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

static void fx_red_spark_circle4_spread_1(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 4; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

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

static void fx_gold_twinkle_circle6_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 6; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[0] / 64) - gSineTable[0] / 64 * x) / 256;
        x = (x * (gCosineTable[0] / 64) + gSineTable[0] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_gold_rays_shrink(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    size -= shrink;
    shrink = shrink * 31 / 32;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = size;
    *data = shrink;
}

static void fx_gold_flash_shrink_large(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    size -= shrink;
    shrink = shrink * 15 / 16;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = size;
    *data = shrink;
}

static void fx_green_spark_circle4_spread_2(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 4; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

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

static void fx_red_spark_circle4_spread_2(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 4; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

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

static void fx_gold_twinkle_circle8_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[0] / 64) - gSineTable[0] / 64 * x) / 256;
        x = (x * (gCosineTable[0] / 64) + gSineTable[0] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_white_rays_shrink(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    struct Sprite *sprite = obj->sprite;
    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    s8 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    size -= shrink;
    shrink = shrink * 27 / 28;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = size;
    *data = shrink;
}

static void fx_white_ring_shrink(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    struct Sprite *sprite = obj->sprite;
    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    s8 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    size -= shrink;
    shrink = shrink * 21 / 22;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = size;
    *data = shrink;
}

static void fx_white_twinkle_circle4_turn(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 4; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    spin += -3;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

static void fx_gold_twinkle_circle4_turn(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 4; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    spin += 3;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

static void fx_yellow_rays_shrink(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    size -= shrink;
    shrink = shrink * 31 / 32;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = size;
    *data = shrink;
}

static void fx_yellow_flash_shrink(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    size -= shrink;
    shrink = shrink * 15 / 16;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = size;
    *data = shrink;
}

static void fx_yellow_spark_circle8_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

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

static void fx_yellow_twinkle_circle8_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[0] / 64) - gSineTable[0] / 64 * x) / 256;
        x = (x * (gCosineTable[0] / 64) + gSineTable[0] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_green_smoke_ring4_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 4; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y -= 8 * ONE_PIXEL;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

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
static void fx_red_drops(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 unused = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    unused = (unused * 31) / 32;
    data = obj->data;
    *data = unused;
}

/* The word of its state fades but is not used. */
static void fx_blue_drops(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 unused = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    unused = (unused * 31) / 32;
    data = obj->data;
    *data = unused;
}

/* Shrinks fast at first, then by 6 a frame. */
static void fx_blue_disc_spin_shrink(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    s32 turn = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    size = size - shrink - 6;
    shrink /= 2;
    turn -= 6;
    sprite->scaleX = size;
    sprite->scaleY = size;

    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;

    data = obj->data;
    *data++ = size;
    *data++ = shrink;
    *data = turn;
}

/* Grows; `shrink` starts below 0. */
static void fx_red_disc_spin_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    s32 turn = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    size = size - shrink + 6;
    shrink = (shrink * 3) / 5;
    turn += 6;
    sprite->scaleX = size;
    sprite->scaleY = size;

    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;

    data = obj->data;
    *data++ = size;
    *data++ = shrink;
    *data = turn;
}

static void fx_star_twins_shrink_125(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 unused = *data++;
    s32 age = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    age++;
    sprite->scaleX = 0x140 - age;
    sprite->scaleY = 0x140 - age;

    data = obj->data;
    *data++ = unused;
    *data = age;
}

static void fx_star_twins_shrink_125_flip(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 unused = *data++;
    s32 age = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    age++;
    sprite->scaleX = 0x140 - age;
    sprite->scaleY = 0x140 - age;

    data = obj->data;
    *data++ = unused;
    *data = age;
}

static void fx_star_twins_shrink_140(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 unused = *data++;
    s32 age = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    age++;
    sprite->scaleX = 0x168 - age;
    sprite->scaleY = 0x168 - age;

    data = obj->data;
    *data++ = unused;
    *data = age;
}

static void fx_star_twins_shrink_140_flip(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 unused = *data++;
    s32 age = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    age++;
    sprite->scaleX = 0x168 - age;
    sprite->scaleY = 0x168 - age;

    data = obj->data;
    *data++ = unused;
    *data = age;
}

static void fx_star_twins_shrink_156(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 unused = *data++;
    s32 age = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    age++;
    sprite->scaleX = 0x190 - age;
    sprite->scaleY = 0x190 - age;

    data = obj->data;
    *data++ = unused;
    *data = age;
}

static void fx_star_twins_shrink_156_flip(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 unused = *data++;
    s32 age = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    age++;
    sprite->scaleX = 0x190 - age;
    sprite->scaleY = 0x190 - age;

    data = obj->data;
    *data++ = unused;
    *data = age;
}

static void fx_sparkle_circle6_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 6; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[0] / 64) - gSineTable[0] / 64 * x) / 256;
        x = (x * (gCosineTable[0] / 64) + gSineTable[0] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_sparkle_circle8_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[0] / 64) - gSineTable[0] / 64 * x) / 256;
        x = (x * (gCosineTable[0] / 64) + gSineTable[0] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_spiky_flash_grow_tiny(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;
    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);
    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }
    if (oamTaken)
        gActiveObjList->oamCur = oam;
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_spiky_flash_grow_large(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;
    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);
    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }
    if (oamTaken)
        gActiveObjList->oamCur = oam;
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_star_circle6_spread_125(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 age = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 6; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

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

static void fx_star_circle6_spread_140(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 age = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 6; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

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

static void fx_star_circle6_spread_156(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 age = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 6; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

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

static void fx_spiky_flash_grow_small(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;
    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);
    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }
    if (oamTaken)
        gActiveObjList->oamCur = oam;
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_spiky_flash_grow_medium(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;
    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);
    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }
    if (oamTaken)
        gActiveObjList->oamCur = oam;
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_shock_ring_grow_small(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;
    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);
    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }
    if (oamTaken)
        gActiveObjList->oamCur = oam;
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_shock_ring_grow_large(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;
    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);
    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }
    if (oamTaken)
        gActiveObjList->oamCur = oam;
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_ember_circle6_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 6; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[32] / 64) - gSineTable[32] / 64 * x) / 256;
        x = (x * (gCosineTable[32] / 64) + gSineTable[32] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_ember_circle8_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[32] / 64) - gSineTable[32] / 64 * x) / 256;
        x = (x * (gCosineTable[32] / 64) + gSineTable[32] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_big_ember_circle8_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[32] / 64) - gSineTable[32] / 64 * x) / 256;
        x = (x * (gCosineTable[32] / 64) + gSineTable[32] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_explosion_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;
    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);
    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }
    if (oamTaken)
        gActiveObjList->oamCur = oam;
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_fire_ring_grow_small(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;
    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);
    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }
    if (oamTaken)
        gActiveObjList->oamCur = oam;
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_fire_ring_grow_large(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;
    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);
    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }
    if (oamTaken)
        gActiveObjList->oamCur = oam;
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_flares_grow_small(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;
    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);
    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }
    if (oamTaken)
        gActiveObjList->oamCur = oam;
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_flares_grow_medium(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;
    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);
    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }
    if (oamTaken)
        gActiveObjList->oamCur = oam;
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_flares_grow_large(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;
    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);
    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }
    if (oamTaken)
        gActiveObjList->oamCur = oam;
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_explosion_grow_long(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;
    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);
    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }
    if (oamTaken)
        gActiveObjList->oamCur = oam;
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_blue_spark_ring8_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[32] / 64) - gSineTable[32] / 64 * x) / 256;
        x = (x * (gCosineTable[32] / 64) + gSineTable[32] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[16] / 64) - gSineTable[16] / 64 * z) / 256;
        z = (z * (gCosineTable[16] / 64) + gSineTable[16] / 64 * oldY) / 256;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_storm_ball_flat_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    size += growth;
    growth = (growth * 6) / 7;
    sprite->scaleX = size;
    sprite->scaleY = size / 3;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_lightning_flat_grow_ease(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    size += growth;
    growth = (growth * 2) / 3;
    sprite->scaleX = size;
    sprite->scaleY = size / 3;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_blue_disc_grow_ease(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    size += growth;
    growth = (growth * 4) / 5;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_bolts_grow_ease(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    size += growth;
    growth = (growth * 6) / 7;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_blue_disc_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;
    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);
    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }
    if (oamTaken)
        gActiveObjList->oamCur = oam;
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_bolts_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;
    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);
    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }
    if (oamTaken)
        gActiveObjList->oamCur = oam;
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* It lies flat: its height is a fraction of its width. */
static void fx_lightning_flat_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size / 3;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_gold_disc_flat_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size / 2;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_gold_cross_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;
    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);
    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }
    if (oamTaken)
        gActiveObjList->oamCur = oam;
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_star_glint_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;
    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);
    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }
    if (oamTaken)
        gActiveObjList->oamCur = oam;
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_gold_ring_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;
    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);
    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }
    if (oamTaken)
        gActiveObjList->oamCur = oam;
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_blue_cross_spin_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    s32 turn = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    size += growth;
    turn += 2;
    sprite->scaleX = size;
    sprite->scaleY = size;

    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;
    data = obj->data;
    *data++ = growth;
    *data++ = size;
    *data = turn;
}

static void fx_swirl_ring_spin_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    s32 turn = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    size += growth;
    turn -= 4;
    sprite->scaleX = size;
    sprite->scaleY = size;

    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;
    data = obj->data;
    *data++ = growth;
    *data++ = size;
    *data = turn;
}

static void fx_smoke_ring8_spread_fast(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y -= 8 * ONE_PIXEL;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    sprite->scaleX = 260;
    sprite->scaleY = 260;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

static void fx_smoke_ring8_spread_slow(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y -= 8 * ONE_PIXEL;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    sprite->scaleX = 260;
    sprite->scaleY = 260;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

static void fx_smoke_ring4_spread_small(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 4; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[64] / 64) - gSineTable[64] / 64 * x) / 256;
        x = (x * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y -= 8 * ONE_PIXEL;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    sprite->scaleX = 240;
    sprite->scaleY = 240;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_splash_wide_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    size += growth;
    sprite->scaleX = size + 32;
    sprite->scaleY = size - 32;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_splash_tall_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    size += growth;
    sprite->scaleX = size - 32;
    sprite->scaleY = size + 32;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_flat_ring_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size / 2;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_spiked_ring_flat_grow_1(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    s32 spin = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size / 3;
    sprite->rotation = (obj->mirrored ? -spin : spin) << 8;
    data = obj->data;
    *data++ = growth;
    *data++ = size;
    *data = spin;
}

static void fx_spiked_ring_flat_grow_2(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    s32 turn = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size / 3;
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;
    data = obj->data;
    *data++ = growth;
    *data++ = size;
    *data = turn;
}

static void fx_orange_rays_grow_large(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;
    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);
    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }
    if (oamTaken)
        gActiveObjList->oamCur = oam;
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_orange_rays_grow_small(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;
    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);
    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }
    if (oamTaken)
        gActiveObjList->oamCur = oam;
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_yellow_disc_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;
    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);
    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }
    if (oamTaken)
        gActiveObjList->oamCur = oam;
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = growth;
    *data = size;
}

static void fx_cyan_rays_shrink(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 shrink = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 1; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        if (obj->mirrored)
            x = obj->x - x / 256;
        else
            x = obj->x + x / 256;

        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);

        oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);
        if (!oamTaken)
        {
            oam = gActiveObjList->oamCur;
            oamTaken = 1;
        }
    }

    if (oamTaken)
        gActiveObjList->oamCur = oam;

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
