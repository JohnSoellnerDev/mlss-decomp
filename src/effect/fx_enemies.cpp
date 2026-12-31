/* Effects 1 to 216: the stars and puffs of the heroes' attacks and jumps, hits, smoke and dust, rocks, orbs,
 * flames, coins, leaves, bubbles and what enemies lose when they are hit, and the functions that start them. */

#include "global.h"
#include "effect/battle_effects.h"
#include "effect/fx_enemies.h"
#include "effect/fx_heroes.h"
#include "effect/point_model.h"
#include "struct/obj_list_head.h"
#include "struct/point_model.h"
#include "struct/sprite.h"

extern const u32 gFxWhiteDiscGrowStart[];
extern const u32 gFxBigStarRing5SpreadStart[];
extern const u32 gFxSmallStarRing5SpinStart[];
extern const u32 gFxSmallStarRing6SpinNearStart[];
extern const u32 gFxSmallStarRing6SpinMidStart[];
extern const u32 gFxSmallStarRing6SpinFarStart[];
extern const u32 gFxSmallStarRing6SpinFarthestStart[];
extern const u32 gFxPurpleRockSpray6Start[];
extern const u32 gFxPurpleRockSpray10Start[];
extern const u32 gFxRockRing4BounceHighStart[];
extern const u32 gFxRockRing4BounceLowStart[];
extern const u32 gFxOrbRing4RiseStart[];
extern const u32 gFxOrbRing4TurnStart[];
extern const u32 gFxOrbRing4SinkRightStart[];
extern const u32 gFxOrbRing4RiseLeftStart[];
extern const u32 gFxSmokeHoop8DriftLargeStart[];
extern const u32 gFxSmokeHoop8DriftMediumStart[];
extern const u32 gFxSmokeHoop8DriftSmallStart[];
extern const u32 gFxDustHoop8SpreadFastStart[];
extern const u32 gFxDustHoop8SpreadStart[];
extern const u32 gFxSpeckSpray5Start[];
extern const u32 gFxHotRockSpray5Start[];
extern const u32 gFxSpeckHoop8SpreadShortStart[];
extern const u32 gFxSpeckHoop8SpreadMediumStart[];
extern const u32 gFxSpeckHoop8SpreadLongStart[];
extern const u32 gFxSmokePairSpreadStart[];
extern const u32 gFxSmokePairSpreadSmallStart[];
extern const u32 gFxSmokePairSpreadWideStart[];
extern const u32 gFxSmokePairSpreadWiderStart[];
extern const u32 gFxSmokeCircle8HighFastStart[];
extern const u32 gFxDarkSmokeCircle8HighStart[];
extern const u32 gFxSmokeCircle8HighStart[];
extern const u32 gFxSmokeCircle8HighSmallStart[];
extern const u32 gFxSmokeCircle8HighSlowStart[];
extern const u32 gFxSunburstShrinkStart[];
extern const u32 gFxSmokeTrailSmallStart[];
extern const u32 gFxSmokeTrailLargeStart[];
extern const u32 gFxDustDriftLeftStart[];
extern const u32 gFxDustDriftRightStart[];
extern const u32 gFxSmokeDriftLeftStart[];
extern const u32 gFxSmokeDriftRightStart[];
extern const u32 gFxDustSlideLeftStart[];
extern const u32 gFxSmokeHoldStart[];
extern const u32 gFxHotRockSpray5HighStart[];
extern const u32 gFxHotRockSpray5LowStart[];
extern const u32 gFxSpeckRing4GatherStart[];
extern const u32 gFxDustRing8SpreadLargeStart[];
extern const u32 gFxSpeckCircle8GatherStart[];
extern const u32 gFxGreenSplinterSpray9Start[];
extern const u32 gFxPurpleSplinterSpray9Start[];
extern const u32 gFxDustRing4SpreadStart[];
extern const u32 gFxSmokeRing4SpreadStart[];
extern const u32 gFxDustRing8SpreadStart[];
extern const u32 gFxDustRing12SpreadStart[];
extern const u32 gFxDustRing12BurstStart[];
extern const u32 gFxSmokeSinkLeftStart[];
extern const u32 gFxSmokeSinkRightStart[];
extern const u32 gFxSmallStarSpray5Start[];
extern const u32 gFxPinkSmokeRing4SpreadStart[];
extern const u32 gFxWigglerWalkStart[];
extern const u32 gFxGlintShrinkStart[];
extern const u32 gFxSandBallGrowStart[];
extern const u32 gFxSandoonJumpStart[];
extern const u32 gFxSandoonLandTurnedStart[];
extern const u32 gFxSandoonTurnOverStart[];
extern const u32 gFxSandoonJumpTurnedStart[];
extern const u32 gFxSandoonLandStart[];
extern const u32 gFxSandoonTurnBackStart[];
extern const u32 gFxSmokeRing8SwirlSmallStart[];
extern const u32 gFxSmokeRing8SwirlMediumStart[];
extern const u32 gFxSmokeRing8SwirlLargeStart[];
extern const u32 gFxSmallStarRing6HopStart[];
extern const u32 gFxSmallStarCircle8GatherStart[];
extern const u32 gFxSmallStarCircle8PulseStart[];
extern const u32 gFxSmallStarRing8PulseStart[];
extern const u32 gFxSmallStarCircle10SpreadStart[];
extern const u32 gFxSmallStarRing10SpreadStart[];
extern const u32 gFxSmallStarCircle8ImplodeStart[];
extern const u32 gFxSmallStarRing8ImplodeStart[];
extern const u32 gFxSmallStarRing8HopStart[];
extern const u32 gFxSmallStarPairSpiralUpStart[];
extern const u32 gFxSmallFlameBall10TumbleStart[];
extern const u32 gFxFlameBall8TumbleStart[];
extern const u32 gFxFlameBall8TumbleLargeStart[];
extern const u32 gFxSmallStarBall8TumbleStart[];
extern const u32 gFxFlamePairOrbit16Start[];
extern const u32 gFxFlamePairOrbit32Start[];
extern const u32 gFxFlamePairOrbit48Start[];
extern const u32 gFxFlamePairOrbit64Start[];
extern const u32 gFxFlamePairOrbit80Start[];
extern const u32 gFxFlameFlyGrowStart[];
extern const u32 gFxFlameHopGrowStart[];
extern const u32 gFxLeafRing3SpiralUpStart[];
extern const u32 gFxLeafRing3SwirlUpStart[];
extern const u32 gFxCoinDropBounceStart[];
extern const u32 gFxCoinTossBounceStart[];
extern const u32 gFxBlueCoinBounceAwayStart[];
extern const u32 gFxCoinBounceAwayStart[];
extern const u32 gFxCoinSpray10BounceStart[];
extern const u32 gFxCoinTossBounceShortStart[];
extern const u32 gFxBatRing3SwirlUpFastStart[];
extern const u32 gFxBatRing3SwirlUp1Start[];
extern const u32 gFxBatRing3SwirlUp2Start[];
extern const u32 gFxBatRing3SwirlUp3Start[];
extern const u32 gFxBatRing12SwirlUpStart[];
extern const u32 gFxPinkOrbChargeStart[];
extern const u32 gFxPinkOrbBurstStart[];
extern const u32 gFxSmallStarCircle4SpreadStart[];
extern const u32 gFxBubbleRiseLargeStart[];
extern const u32 gFxBubbleRiseMediumStart[];
extern const u32 gFxBubbleRiseSmallStart[];
extern const u32 gFxBubbleDropLargeStart[];
extern const u32 gFxBubbleDropMediumStart[];
extern const u32 gFxBubbleDropSmallStart[];
extern const u32 gFxSmokeCircle8SpreadStart[];
extern const u32 gFxSmokeCircle4SpreadStart[];
extern const u32 gFxDustCircle8SpreadStart[];
extern const u32 gFxDustCircle4SpreadStart[];
extern const u32 gFxLeafFlutterStart[];
extern const u32 gFxLeafSwingStart[];
extern const u32 gFxSmallStarRing5SpinSideStart[];
extern const u32 gFxSmallStarRing5SpinSlantedStart[];
extern const u32 gFxSmallStarRing5SpinUprightStart[];
extern const u32 gFxSmallStarHoop5SpinStart[];
extern const u32 gFxWandBounceAwayStart[];
extern const u32 gFxWingFallRightStart[];
extern const u32 gFxWingFallLeftStart[];
extern const u32 gFxBubbleSpoutLargeStart[];
extern const u32 gFxBubbleSpoutMediumStart[];
extern const u32 gFxBubbleSpoutSmallStart[];
extern const u32 gFxHeartRiseStart[];
extern const u32 gFxClubBounceAwayStart[];
extern const u32 gFxHammerBounceAwayStart[];
extern const u32 gFxGoldHammerBounceAwayStart[];
extern const u32 gFxBeanieSuckedInStart[];
extern const u32 gFxSpeckRing5ConvergeStart[];
extern const u32 gFxFireballFlyUp1Start[];
extern const u32 gFxFireballFlyUp2Start[];
extern const u32 gFxPurpleFireballFlyUpStart[];
extern const u32 gFxRedOhoJeeBounceStart[];
extern const u32 gFxBlueOhoJeeBounceStart[];
extern const u32 gFxBeanieKnockedUpStart[];
extern const u32 gFxFlameDriftShrinkStart[];
extern const u32 gFxDarkSmokeDriftRightStart[];
extern const u32 gFxSmokePairSpreadFarStart[];
extern const u32 gFxDustPairSpreadFarStart[];
extern const u32 gFxFlameSinkGrowStart[];
extern const u32 gFxSmallStarDriftSpinStart[];
extern const u32 gFxStarClusterSpinStart[];
extern const u32 gFxBigStarCircle6SpinFastStart[];
extern const u32 gFxBigStarCircle6SpinSlowStart[];
extern const u32 gFxBrownSpeckRing5ConvergeStart[];
extern const u32 gFxFireBurstGrowStart[];
extern const u32 gFxWhiteSpeckRing5SpinUpStart[];
extern const u32 gFxGoombaKnockedOffStart[];
extern const u32 gFxSpinyKnockedOffStart[];
extern const u32 gFxMaceBounceAwayStart[];
extern const u32 gFxSunburstFlatGrowStart[];
extern const u32 gFxCrownDropStart[];
extern const u32 gFxCrownBounceAwayStart[];
extern const u32 gFxSmokeCircle6SpreadStart[];
extern const u32 gFxBigStarCircle6SpinStart[];
extern const u32 gFxBlueOrbChargeStart[];
extern const u32 gFxDustRing10SwirlStart[];
extern const u32 gFxLilacSmokeCircle8SpreadStart[];
extern const u32 gFxLilacSmokeCircle4SpreadStart[];
extern const u32 gFxLilacSmokeCircle6SpreadStart[];
extern const u32 gFxCrossFlashSpinShrinkStart[];

static void fx_white_disc_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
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
    size += 64;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data = size;
}

static void fx_big_star_ring5_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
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
        z = (oldZ * (gCosineTable[38] / 64) - gSineTable[38] / 64 * x) / 256;
        x = (x * (gCosineTable[38] / 64) + gSineTable[38] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[32] / 64) - gSineTable[32] / 64 * z) / 256;
        z = (z * (gCosineTable[32] / 64) + gSineTable[32] / 64 * oldY) / 256;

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
    zoomSpeed = (zoomSpeed * 4) / 5;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    sprite->rotation = (obj->mirrored ? -shrink : shrink) / 8 << 8;
    sprite->scaleX = 0x100 - shrink;
    sprite->scaleY = 0x100 - shrink;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = shrink;
    *data = shrinkSpeed;
}

static void fx_small_star_ring5_spin(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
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
        y = (oldY * (gCosineTable[32] / 64) - gSineTable[32] / 64 * z) / 256;
        z = (z * (gCosineTable[32] / 64) + gSineTable[32] / 64 * oldY) / 256;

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
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;
    sprite->rotation = (obj->mirrored ? -shrink : shrink) / 8 << 8;
    sprite->scaleX = 0x200 - shrink;
    sprite->scaleY = 0x200 - shrink;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

static void fx_small_star_ring6_spin_near(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 size = *data++;
    s32 spin = *data++;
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

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[32] / 64) - gSineTable[32] / 64 * z) / 256;
        z = (z * (gCosineTable[32] / 64) + gSineTable[32] / 64 * oldY) / 256;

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
    zoomSpeed = zoomSpeed * 4 / 5;
    spin += 6;
    sprite->scaleX = size;
    sprite->scaleY = size;

    age++;
    if (age > 10)
    {
        size -= 0x20;
    }

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = size;
    *data++ = spin;
    *data = age;
}

static void fx_small_star_ring6_spin_mid(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 size = *data++;
    s32 spin = *data++;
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

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[32] / 64) - gSineTable[32] / 64 * z) / 256;
        z = (z * (gCosineTable[32] / 64) + gSineTable[32] / 64 * oldY) / 256;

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
    zoomSpeed = zoomSpeed * 7 / 8;
    spin += 6;
    sprite->scaleX = size;
    sprite->scaleY = size;

    age++;
    if (age > 10)
    {
        size -= 0x20;
    }

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = size;
    *data++ = spin;
    *data = age;
}

static void fx_small_star_ring6_spin_far(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 size = *data++;
    s32 spin = *data++;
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

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[32] / 64) - gSineTable[32] / 64 * z) / 256;
        z = (z * (gCosineTable[32] / 64) + gSineTable[32] / 64 * oldY) / 256;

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
    zoomSpeed = zoomSpeed * 10 / 11;
    spin += 6;
    sprite->scaleX = size;
    sprite->scaleY = size;

    age++;
    if (age > 10)
    {
        size -= 0x20;
    }

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = size;
    *data++ = spin;
    *data = age;
}

static void fx_small_star_ring6_spin_farthest(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 size = *data++;
    s32 spin = *data++;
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

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[32] / 64) - gSineTable[32] / 64 * z) / 256;
        z = (z * (gCosineTable[32] / 64) + gSineTable[32] / 64 * oldY) / 256;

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
    zoomSpeed = zoomSpeed * 16 / 17;
    spin += 3;
    sprite->scaleX = size;
    sprite->scaleY = size;

    age++;
    if (age > 20)
    {
        size -= 0x20;
    }

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = size;
    *data++ = spin;
    *data = age;
}

static void fx_purple_rock_spray6(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        x += offsetX;
        y += offsetY;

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

    zoom += 0x200;
    offsetY += speedY;
    speedY += 0x60;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    sprite->scaleX = 160 - shrink;
    sprite->scaleY = 160 - shrink;

    data = obj->data;
    *data++ = zoom;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data++ = offsetX;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_purple_rock_spray10(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

    for (i = 0; i < 10; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y += offsetY;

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

    zoom += 0x400;
    offsetY += speedY;
    speedY += 0x60;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    sprite->scaleX = 0x140 - shrink;
    sprite->scaleY = 0x140 - shrink;

    data = obj->data;
    *data++ = zoom;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_rock_ring4_bounce_high(struct PointModel *obj)
{
    /* Four rocks bounce away and roll, more slowly after each bounce. */
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
    s32 turn = *data++;
    s32 turnSpeed = *data++;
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
        z = (oldZ * (gCosineTable[40] / 64) - gSineTable[40] / 64 * x) / 256;
        x = (x * (gCosineTable[40] / 64) + gSineTable[40] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[16] / 64) - gSineTable[16] / 64 * z) / 256;
        z = (z * (gCosineTable[16] / 64) + gSineTable[16] / 64 * oldY) / 256;

        y += offsetY;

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
    offsetY += speedY;
    speedY += 0x60;

    if (offsetY > 0)
    {
        zoomSpeed = zoomSpeed / 2;
        offsetY = 0;

        rebound += 2;
        if (rebound > 0)
            rebound = 0;
        speedY = rebound << 8;

        turnSpeed -= 2;
        if (turnSpeed < 0)
        {
            turnSpeed = 0;
        }
    }

    turn += turnSpeed;
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;
    sprite->scaleX = 370;
    sprite->scaleY = 370;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = offsetY;
    *data++ = speedY;
    *data++ = rebound;
    *data++ = turn;
    *data = turnSpeed;
}

static void fx_rock_ring4_bounce_low(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
    s32 turn = *data++;
    s32 turnSpeed = *data++;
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
        z = (oldZ * (gCosineTable[40] / 64) - gSineTable[40] / 64 * x) / 256;
        x = (x * (gCosineTable[40] / 64) + gSineTable[40] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[16] / 64) - gSineTable[16] / 64 * z) / 256;
        z = (z * (gCosineTable[16] / 64) + gSineTable[16] / 64 * oldY) / 256;

        y += offsetY;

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
    offsetY += speedY;
    speedY += 0x60;

    if (offsetY > 0)
    {
        zoomSpeed = zoomSpeed / 2;
        offsetY = 0;

        rebound += 2;
        if (rebound > 0)
            rebound = 0;
        speedY = rebound << 8;

        turnSpeed -= 2;
        if (turnSpeed < 0)
        {
            turnSpeed = 0;
        }
    }

    turn += turnSpeed;
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;
    sprite->scaleX = 370;
    sprite->scaleY = 370;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = offsetY;
    *data++ = speedY;
    *data++ = rebound;
    *data++ = turn;
    *data = turnSpeed;
}

static void fx_orb_ring4_rise(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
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

        x = x * 24;
        y = y * 24;
        z = z * 24;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y += offsetY;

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

    offsetY -= 4 * ONE_PIXEL;
    spin += 11;
    data = obj->data;
    *data++ = offsetY;
    *data = spin;
}

static void fx_orb_ring4_turn(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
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

        x = x * 24;
        y = y * 24;
        z = z * 24;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y += offsetY;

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

    spin += 11;
    data = obj->data;
    *data++ = offsetY;
    *data = spin;
}

static void fx_orb_ring4_sink_right(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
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

        x = x * 24;
        y = y * 24;
        z = z * 24;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        x += offsetX;
        y += offsetY;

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

    spin += 11;
    offsetX += 3 * ONE_PIXEL;
    offsetY += 3 * ONE_PIXEL;
    data = obj->data;
    *data++ = offsetX;
    *data++ = offsetY;
    *data = spin;
}

static void fx_orb_ring4_rise_left(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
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

        x = x * 24;
        y = y * 24;
        z = z * 24;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        x += offsetX;
        y += offsetY;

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

    spin += 11;
    offsetX -= 3 * ONE_PIXEL;
    offsetY -= 3 * ONE_PIXEL;
    data = obj->data;
    *data++ = offsetX;
    *data++ = offsetY;
    *data = spin;
}

static void fx_smoke_hoop8_drift_large(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 offsetX = *data++;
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

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[82] / 64) - gSineTable[82] / 64 * x) / 256;
        x = (x * (gCosineTable[82] / 64) + gSineTable[82] / 64 * oldZ) / 256;

        x += offsetX;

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
    offsetX -= 128;
    sprite->scaleX = 352;
    sprite->scaleY = 352;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = offsetX;
}

static void fx_smoke_hoop8_drift_medium(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 offsetX = *data++;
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

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[82] / 64) - gSineTable[82] / 64 * x) / 256;
        x = (x * (gCosineTable[82] / 64) + gSineTable[82] / 64 * oldZ) / 256;

        x += offsetX;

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
    offsetX -= 128;
    sprite->scaleX = 0x140;
    sprite->scaleY = 0x140;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = offsetX;
}

static void fx_smoke_hoop8_drift_small(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 offsetX = *data++;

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

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[82] / 64) - gSineTable[82] / 64 * x) / 256;
        x = (x * (gCosineTable[82] / 64) + gSineTable[82] / 64 * oldZ) / 256;

        x += offsetX;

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
    offsetX -= 128;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = offsetX;
}

static void fx_dust_hold(struct PointModel *obj)
{
    u32 *data = obj->data;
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
    sprite->scaleX = 352;
    sprite->scaleY = 352;
}

static void fx_dust_hoop8_spread_fast(struct PointModel *obj)
{
    /* A hoop of dust; its sideways offset is counted but not used. */
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 offsetX = *data++;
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

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[82] / 64) - gSineTable[82] / 64 * x) / 256;
        x = (x * (gCosineTable[82] / 64) + gSineTable[82] / 64 * oldZ) / 256;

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
    offsetX -= 128;
    sprite->scaleX = 304;
    sprite->scaleY = 304;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = offsetX;
}

static void fx_dust_hoop8_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 offsetX = *data++;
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

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[82] / 64) - gSineTable[82] / 64 * x) / 256;
        x = (x * (gCosineTable[82] / 64) + gSineTable[82] / 64 * oldZ) / 256;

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
    offsetX -= 128;
    sprite->scaleX = 304;
    sprite->scaleY = 304;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = offsetX;
}

static void fx_speck_spray5(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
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

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        x += offsetX;
        y += offsetY;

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

    zoom += 0x400;
    offsetY += speedY;
    speedY += 0x60;

    data = obj->data;
    *data++ = zoom;
    *data++ = offsetX;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_hot_rock_spray5(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        x = offsetX + x;
        y += offsetY;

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
    zoom += 0x400;
    offsetY += speedY;
    speedY += 0x60;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    sprite->scaleX = 160 - shrink;
    sprite->scaleY = 160 - shrink;
    data = obj->data;
    *data++ = zoom;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data++ = offsetX;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_speck_hoop8_spread_short(struct PointModel *obj)
{
    /* A hoop of eight pieces spreads. */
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

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[96] / 64) - gSineTable[96] / 64 * x) / 256;
        x = (x * (gCosineTable[96] / 64) + gSineTable[96] / 64 * oldZ) / 256;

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
    zoomSpeed = (zoomSpeed * 9) / 10;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_speck_hoop8_spread_medium(struct PointModel *obj)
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

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[96] / 64) - gSineTable[96] / 64 * x) / 256;
        x = (x * (gCosineTable[96] / 64) + gSineTable[96] / 64 * oldZ) / 256;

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
    zoomSpeed = (zoomSpeed * 9) / 10;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_speck_hoop8_spread_long(struct PointModel *obj)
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

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[96] / 64) - gSineTable[96] / 64 * x) / 256;
        x = (x * (gCosineTable[96] / 64) + gSineTable[96] / 64 * oldZ) / 256;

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
    zoomSpeed = (zoomSpeed * 9) / 10;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_smoke_pair_spread(struct PointModel *obj)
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

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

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
    zoomSpeed = zoomSpeed * 4 / 5;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_smoke_pair_spread_small(struct PointModel *obj)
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

    for (i = 0; i < 2; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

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
    zoomSpeed = zoomSpeed * 4 / 5;
    sprite->scaleX = 0xC0;
    sprite->scaleY = 0xC0;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_smoke_pair_spread_wide(struct PointModel *obj)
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

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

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
    zoomSpeed = zoomSpeed * 4 / 5;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_smoke_pair_spread_wider(struct PointModel *obj)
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

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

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
    zoomSpeed = zoomSpeed * 4 / 5;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_smoke_circle8_high_fast(struct PointModel *obj)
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

    for (i = 0; i < 8; i++)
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

        y -= 12 * ONE_PIXEL;
        z -= 0x100;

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
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_dark_smoke_circle8_high(struct PointModel *obj)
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

    for (i = 0; i < 8; i++)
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

        y -= 12 * ONE_PIXEL;
        z -= 0x100;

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
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_smoke_circle8_high(struct PointModel *obj)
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

    for (i = 0; i < 8; i++)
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

        y -= 12 * ONE_PIXEL;
        z -= 0x100;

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
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_smoke_circle8_high_small(struct PointModel *obj)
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

    for (i = 0; i < 8; i++)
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

        y -= 12 * ONE_PIXEL;
        z -= 0x100;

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
    sprite->scaleX = 400;
    sprite->scaleY = 400;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_smoke_circle8_high_slow(struct PointModel *obj)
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

    for (i = 0; i < 8; i++)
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

        y -= 12 * ONE_PIXEL;
        z -= 0x100;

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
    sprite->scaleX = 0x180;
    sprite->scaleY = 0x180;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* 12 pixels above the object, 1 pixel behind it. */
static void fx_white_disc_flash(struct PointModel *obj)
{
    u32 *data = obj->data;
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

        y -= 12 * ONE_PIXEL;
        z -= 0x100;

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

    sprite->scaleX = 0x180;
    sprite->scaleY = 0x180;
}

/* At the same place as the flash. */
static void fx_sunburst_shrink(struct PointModel *obj)
{
    u32 *data = obj->data;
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

        y -= 12 * ONE_PIXEL;
        z -= 0x100;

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

    size -= 0x20;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data = size;
}

static void fx_smoke_trail_small(struct PointModel *obj)
{
    /* The piece slides backwards by half a pixel a frame. */
    u32 *data = obj->data;
    s32 offsetX = *data++;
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

        x += offsetX;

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
    offsetX -= 128;
    sprite->scaleX = 160;
    sprite->scaleY = 160;
    data = obj->data;
    *data = offsetX;
}

static void fx_smoke_trail_large(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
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

        x += offsetX;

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
    offsetX -= 128;
    sprite->scaleX = 352;
    sprite->scaleY = 352;
    data = obj->data;
    *data = offsetX;
}

static void fx_dust_drift_left(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        x += offsetX;
        y += offsetY;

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

    offsetX += speedX;
    offsetY += speedY;
    sprite->scaleX = 192;
    sprite->scaleY = 192;

    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_dust_drift_right(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        x += offsetX;
        y += offsetY;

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

    offsetX += speedX;
    offsetY += speedY;
    sprite->scaleX = 192;
    sprite->scaleY = 192;

    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_smoke_drift_left(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        x += offsetX;
        y += offsetY;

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

    offsetX += speedX;
    offsetY += speedY;
    sprite->scaleX = 192;
    sprite->scaleY = 192;

    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_smoke_drift_right(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        x += offsetX;
        y += offsetY;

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

    offsetX += speedX;
    offsetY += speedY;
    sprite->scaleX = 192;
    sprite->scaleY = 192;

    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_dust_slide_left(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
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

        x += offsetX;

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

    offsetX += speedX;
    sprite->scaleX = 192;
    sprite->scaleY = 192;

    data = obj->data;
    *data++ = offsetX;
    *data = speedX;
}

static void fx_smoke_hold(struct PointModel *obj)
{
    u32 *data = obj->data;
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

    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data = size;
}

static void fx_hot_rock_spray5_high(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        x = offsetX + x;
        y += offsetY;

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
    zoom += 0x400;
    offsetY += speedY;
    speedY += 0x60;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    sprite->scaleX = 160 - shrink;
    sprite->scaleY = 160 - shrink;
    data = obj->data;
    *data++ = zoom;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data++ = offsetX;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_hot_rock_spray5_low(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        x = offsetX + x;
        y += offsetY;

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
    zoom += 0x400;
    offsetY += speedY;
    speedY += 0x60;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    sprite->scaleX = 160 - shrink;
    sprite->scaleY = 160 - shrink;
    data = obj->data;
    *data++ = zoom;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data++ = offsetX;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_speck_ring4_gather(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetY = *data++;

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
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y += offsetY;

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

    zoom -= zoomSpeed;
    zoomSpeed += 0x28;
    spin += 8;
    offsetY -= 2 * ONE_PIXEL;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = offsetY;
}

static void fx_dust_ring8_spread_large(struct PointModel *obj)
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
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

static void fx_smoke_hold_high(struct PointModel *obj)
{
    u32 *data = obj->data;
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

        y += -8 * ONE_PIXEL;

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
    sprite->scaleX = 0x1C0;
    sprite->scaleY = 0x1C0;
}

static void fx_dust_hold_high(struct PointModel *obj)
{
    u32 *data = obj->data;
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

        y += -8 * ONE_PIXEL;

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
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;
}

static void fx_speck_circle8_gather(struct PointModel *obj)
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

    for (i = 0; i < 8; i++)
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

        s32 oldX = x;
        x = (oldX * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * y) / 256;
        y = (y * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldX) / 256;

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
    spin += 3;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

static void fx_green_splinter_spray9(struct PointModel *obj)
{
    /* Nine splinters fly apart in arcs, turn and shrink faster and faster. */
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
    for (i = 0; i < 9; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y += offsetY;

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
    zoom += 0x400;
    offsetY += speedY;
    speedY += 0x60;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    sprite->scaleX = 0x140 - shrink;
    sprite->scaleY = 0x140 - shrink;
    turn += 6;
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;
    data = obj->data;
    *data++ = zoom;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data++ = offsetY;
    *data++ = speedY;
    *data = turn;
}

static void fx_purple_splinter_spray9(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
    for (i = 0; i < 9; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y += offsetY;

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
    zoom += 0x400;
    offsetY += speedY;
    speedY += 0x60;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    sprite->scaleX = 0x140 - shrink;
    sprite->scaleY = 0x140 - shrink;
    turn += 6;
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;
    data = obj->data;
    *data++ = zoom;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data++ = offsetY;
    *data++ = speedY;
    *data = turn;
}

static void fx_dust_ring4_spread(struct PointModel *obj)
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
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

static void fx_smoke_ring4_spread(struct PointModel *obj)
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
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

static void fx_dust_ring8_spread(struct PointModel *obj)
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
    sprite->scaleX = 0x100;
    sprite->scaleY = 0x100;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

static void fx_dust_ring12_spread(struct PointModel *obj)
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

    for (i = 0; i < 12; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[16] / 64) - gSineTable[16] / 64 * x) / 256;
        x = (x * (gCosineTable[16] / 64) + gSineTable[16] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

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
    zoomSpeed = (zoomSpeed * 9) / 10;
    sprite->scaleX = 0x140;
    sprite->scaleY = 0x140;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_dust_ring12_burst(struct PointModel *obj)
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

    for (i = 0; i < 12; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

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
    zoomSpeed = zoomSpeed * 7 / 8;
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_smoke_sink_left(struct PointModel *obj)
{
    /* Smoke that moves at a constant speed, whichever way the object faces. */
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedX = *data++;
    s32 speedY = *data++;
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

        x += offsetX;
        y += offsetY;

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
    offsetX += speedX;
    offsetY += speedY;
    sprite->scaleX = 236;
    sprite->scaleY = 236;
    data = obj->data;
    *data++ = offsetX;
    *data++ = offsetY;
    *data++ = speedX;
    *data = speedY;
}

static void fx_smoke_sink_right(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedX = *data++;
    s32 speedY = *data++;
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

        x += offsetX;
        y += offsetY;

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
    offsetX += speedX;
    offsetY += speedY;
    sprite->scaleX = 236;
    sprite->scaleY = 236;
    data = obj->data;
    *data++ = offsetX;
    *data++ = offsetY;
    *data++ = speedX;
    *data = speedY;
}

static void fx_small_star_spray5(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        x = offsetX + x;
        y += offsetY;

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
    zoom += 0x400;
    offsetY += speedY;
    speedY += 0x60;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    sprite->scaleX = 160 - shrink;
    sprite->scaleY = 160 - shrink;
    data = obj->data;
    *data++ = zoom;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data++ = offsetX;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_pink_smoke_ring4_spread(struct PointModel *obj)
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
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

static void fx_wiggler_walk(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;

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

        x += offsetX;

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

    offsetX += speedX;
    data = obj->data;
    *data++ = offsetX;
    *data = speedX;
}

static void fx_glint_shrink(struct PointModel *obj)
{
    u32 *data = obj->data;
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
    size += -32;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data = size;
}

static void fx_sand_ball_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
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
    size += 4;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data = size;
}

static void fx_sandoon_jump(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        y += offsetY;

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
    offsetY += speedY;
    speedY += 0x80;
    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_sandoon_land_turned(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        y += offsetY;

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
    offsetY += speedY;
    speedY += 0x80;
    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_sandoon_turn_over(struct PointModel *obj)
{
    /* The piece turns in the air. */
    u32 *data = obj->data;
    s32 offsetY = *data++;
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

        y += offsetY;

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
    turn += 8;
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;
    data = obj->data;
    *data++ = offsetY;
    *data = turn;
}

static void fx_sandoon_jump_turned(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        y += offsetY;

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
    offsetY += speedY;
    speedY += 0x80;
    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_sandoon_land(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        y += offsetY;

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
    offsetY += speedY;
    speedY += 0x80;
    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_sandoon_turn_back(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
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

        y += offsetY;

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
    turn += 8;
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;
    data = obj->data;
    *data++ = offsetY;
    *data = turn;
}

static void fx_smoke_ring8_swirl_small(struct PointModel *obj)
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
    spin += 18;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

static void fx_smoke_ring8_swirl_medium(struct PointModel *obj)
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
    spin += 18;
    sprite->scaleX = 0x180;
    sprite->scaleY = 0x180;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

static void fx_smoke_ring8_swirl_large(struct PointModel *obj)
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
    spin += 18;
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

static void fx_small_star_ring6_hop(struct PointModel *obj)
{
    /* A ring that spreads and hops up. */
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;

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
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y += offsetY;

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
    zoomSpeed -= 0x14;
    spin += 1;
    offsetY += speedY;
    speedY += 0x60;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_small_star_circle8_gather(struct PointModel *obj)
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

    for (i = 0; i < 8; i++)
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

        s32 oldX = x;
        x = (oldX * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * y) / 256;
        y = (y * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldX) / 256;

        y -= 16 * ONE_PIXEL;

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
    spin += 3;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* The circle is on a spring: it spreads and closes again. */
static void fx_small_star_circle8_pulse(struct PointModel *obj)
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

    for (i = 0; i < 8; i++)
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

        s32 oldX = x;
        x = (oldX * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * y) / 256;
        y = (y * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldX) / 256;

        y -= 16 * ONE_PIXEL;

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
    zoomSpeed -= zoom / 128;
    spin += 4;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* The same for a ring that sinks. */
static void fx_small_star_ring8_pulse(struct PointModel *obj)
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

        y += spin;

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
    zoomSpeed -= zoom / 128;
    spin += 4;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

static void fx_small_star_circle10_spread(struct PointModel *obj)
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

    for (i = 0; i < 10; i++)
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

        y -= 4096;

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
    zoomSpeed = zoomSpeed * 7 / 8;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_small_star_ring10_spread(struct PointModel *obj)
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

    for (i = 0; i < 10; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y -= 0x800;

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
    zoomSpeed = zoomSpeed * 7 / 8;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* The stars fall to the middle faster and faster. */
static void fx_small_star_circle8_implode(struct PointModel *obj)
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

    for (i = 0; i < 8; i++)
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

        s32 oldX = x;
        x = (oldX * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * y) / 256;
        y = (y * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldX) / 256;

        y -= 16 * ONE_PIXEL;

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

    zoom -= zoomSpeed;
    zoomSpeed += 0x20;
    spin += 3;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* The same for a ring that sinks. */
static void fx_small_star_ring8_implode(struct PointModel *obj)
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

        y += spin;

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

    zoom -= zoomSpeed;
    zoomSpeed += 0x20;
    spin += 3;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

static void fx_small_star_ring8_hop(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;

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
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y += offsetY;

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
    zoomSpeed -= 0x14;
    spin += 1;
    offsetY += speedY;
    speedY += 0x60;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_small_star_pair_spiral_up(struct PointModel *obj)
{
    s32 *data = obj->data;
    s32 offsetY = *data++;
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

    for (i = 0; i < 2; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * 24;
        y = y * 24;
        z = z * 24;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y += offsetY;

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

    offsetY -= ONE_PIXEL;
    spin += 12;
    data = obj->data;
    *data++ = offsetY;
    *data = spin;
}

static void fx_small_flame_ball10_tumble(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 spin = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    s32 t;
    s32 u;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 10; i++)
    {
        s32 oldX;

        x = *data++;
        y = *data++;
        z = *data++;

        t = spin * 96 + 0x800;
        u = x * t / 256;
        x = u;
        y = y * t / 256;
        z = z * t / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[(spin * 2) & 0xFF] / 64) - gSineTable[(spin * 2) & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[(spin * 2) & 0xFF] / 64) + gSineTable[(spin * 2) & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * z) / 256;
        z = (z * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldY) / 256;

        oldX = x;
        t = oldX * (gCosineTable[(spin / 4) & 0xFF] / 64);
        x = (t - gSineTable[(spin / 4) & 0xFF] / 64 * y) / 256;
        y = (y * (gCosineTable[(spin / 4) & 0xFF] / 64) + gSineTable[(spin / 4) & 0xFF] / 64 * oldX) / 256;
        y -= 8 * ONE_PIXEL;

        if (obj->mirrored)
        {
            u = obj->x;
            x = u - x / 256;
        }
        else
        {
            u = obj->x;
            x = u + x / 256;
        }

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

    spin += 2;
    data = obj->data;
    *data = spin;
}

static void fx_flame_ball8_tumble(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 spin = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    s32 t;
    s32 u;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 8; i++)
    {
        s32 oldX;

        x = *data++;
        y = *data++;
        z = *data++;

        t = spin * 96 + 0x800;
        u = x * t / 256;
        x = u;
        y = y * t / 256;
        z = z * t / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[(spin * 2) & 0xFF] / 64) - gSineTable[(spin * 2) & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[(spin * 2) & 0xFF] / 64) + gSineTable[(spin * 2) & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * z) / 256;
        z = (z * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldY) / 256;

        oldX = x;
        t = oldX * (gCosineTable[(spin / 4) & 0xFF] / 64);
        x = (t - gSineTable[(spin / 4) & 0xFF] / 64 * y) / 256;
        y = (y * (gCosineTable[(spin / 4) & 0xFF] / 64) + gSineTable[(spin / 4) & 0xFF] / 64 * oldX) / 256;
        y -= 8 * ONE_PIXEL;

        if (obj->mirrored)
        {
            u = obj->x;
            x = u - x / 256;
        }
        else
        {
            u = obj->x;
            x = u + x / 256;
        }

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

    spin += 2;
    data = obj->data;
    *data = spin;
}

static void fx_flame_ball8_tumble_large(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 spin = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    s32 t;
    s32 u;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 8; i++)
    {
        s32 oldX;

        x = *data++;
        y = *data++;
        z = *data++;

        t = spin * 96 + 0x800;
        u = x * t / 256;
        x = u;
        y = y * t / 256;
        z = z * t / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[(spin * 2) & 0xFF] / 64) - gSineTable[(spin * 2) & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[(spin * 2) & 0xFF] / 64) + gSineTable[(spin * 2) & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * z) / 256;
        z = (z * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldY) / 256;

        oldX = x;
        t = oldX * (gCosineTable[(spin / 4) & 0xFF] / 64);
        x = (t - gSineTable[(spin / 4) & 0xFF] / 64 * y) / 256;
        y = (y * (gCosineTable[(spin / 4) & 0xFF] / 64) + gSineTable[(spin / 4) & 0xFF] / 64 * oldX) / 256;

        if (obj->mirrored)
        {
            u = obj->x;
            x = u - x / 256;
        }
        else
        {
            u = obj->x;
            x = u + x / 256;
        }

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

    spin += 2;
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;

    data = obj->data;
    *data = spin;
}

static void fx_small_star_ball8_tumble(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 spin = *data++;
    struct Sprite *sprite = obj->sprite;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    s32 t;
    s32 u;

    oam = sprite->oamNodes;
    partCount = sprite_count_parts(sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 8; i++)
    {
        s32 oldX;

        x = *data++;
        y = *data++;
        z = *data++;

        t = spin * 96 + 0x800;
        u = x * t / 256;
        x = u;
        y = y * t / 256;
        z = z * t / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[(spin * 2) & 0xFF] / 64) - gSineTable[(spin * 2) & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[(spin * 2) & 0xFF] / 64) + gSineTable[(spin * 2) & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * z) / 256;
        z = (z * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldY) / 256;

        oldX = x;
        t = oldX * (gCosineTable[(spin / 4) & 0xFF] / 64);
        x = (t - gSineTable[(spin / 4) & 0xFF] / 64 * y) / 256;
        y = (y * (gCosineTable[(spin / 4) & 0xFF] / 64) + gSineTable[(spin / 4) & 0xFF] / 64 * oldX) / 256;
        y -= 12 * ONE_PIXEL;

        if (obj->mirrored)
        {
            u = obj->x;
            x = u - x / 256;
        }
        else
        {
            u = obj->x;
            x = u + x / 256;
        }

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

    spin += 2;
    sprite->rotation = (obj->mirrored ? -spin : spin) << 9;
    sprite->scaleX = 496;
    sprite->scaleY = 496;

    data = obj->data;
    *data = spin;
}

static void fx_flame_pair_orbit_16(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 spin = *data++;
    s32 spinSpeed = *data++;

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
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y += spin;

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

    spin += spinSpeed;
    spinSpeed -= spin / 128;
    data = obj->data;
    *data++ = zoom;
    *data++ = spin;
    *data = spinSpeed;
}

static void fx_flame_pair_orbit_32(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 spin = *data++;
    s32 spinSpeed = *data++;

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
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y += spin;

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

    spin += spinSpeed;
    spinSpeed -= spin / 128;
    data = obj->data;
    *data++ = zoom;
    *data++ = spin;
    *data = spinSpeed;
}

static void fx_flame_pair_orbit_48(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 spin = *data++;
    s32 spinSpeed = *data++;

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
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y += spin;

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

    spin += spinSpeed;
    spinSpeed -= spin / 128;
    data = obj->data;
    *data++ = zoom;
    *data++ = spin;
    *data = spinSpeed;
}

static void fx_flame_pair_orbit_64(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 spin = *data++;
    s32 spinSpeed = *data++;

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
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y += spin;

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

    spin += spinSpeed;
    spinSpeed -= spin / 128;
    data = obj->data;
    *data++ = zoom;
    *data++ = spin;
    *data = spinSpeed;
}

static void fx_flame_pair_orbit_80(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 spin = *data++;
    s32 spinSpeed = *data++;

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
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y += spin;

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

    spin += spinSpeed;
    spinSpeed -= spin / 128;
    data = obj->data;
    *data++ = zoom;
    *data++ = spin;
    *data = spinSpeed;
}

static void fx_flame_fly_grow(struct PointModel *obj)
{
    s32 *data = obj->data;
    s32 offsetX = *data++;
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

        x += offsetX;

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

    offsetX += 3 * ONE_PIXEL;
    size += 8;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = offsetX;
    *data = size;
}

/* Jumps up again whenever it reaches the ground. */
static void fx_flame_hop_grow(struct PointModel *obj)
{
    s32 *data = obj->data;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        x += offsetX;
        y += offsetY;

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

    offsetX += 2 * ONE_PIXEL;
    offsetY += speedY;
    speedY += 0x80;

    if (offsetY > 0)
        speedY = -0x600;

    size += 4;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = offsetX;
    *data++ = offsetY;
    *data++ = speedY;
    *data = size;
}

static void fx_leaf_ring3_spiral_up(struct PointModel *obj)
{
    s32 *data = obj->data;
    s32 zoom = *data++;
    s32 spin = *data++;
    s32 offsetY = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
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
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y += offsetY;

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

    zoom += 0x100;
    spin += 4;
    offsetY -= ONE_PIXEL;

    data = obj->data;
    *data++ = zoom;
    *data++ = spin;
    *data = offsetY;
}

static void fx_leaf_ring3_swirl_up(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetY = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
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
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y += offsetY;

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
    spin += 8;
    offsetY -= 2 * ONE_PIXEL;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = offsetY;
}

static void fx_coin_drop_bounce(struct PointModel *obj)
{
    /* The piece falls and bounces on the spot, lower each time. */
    s32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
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

        y += offsetY;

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
    offsetY += speedY;
    speedY += 0x40;
    if (offsetY > 0)
    {
        offsetY = 0;
        rebound += 1;
        if (rebound > 0)
            rebound = 0;
        speedY = rebound << 8;
    }
    data = obj->data;
    *data++ = offsetY;
    *data++ = speedY;
    *data = rebound;
}

static void fx_coin_toss_bounce(struct PointModel *obj)
{
    s32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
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

        y += offsetY;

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
    offsetY += speedY;
    speedY += 0x40;
    if (offsetY > 0)
    {
        offsetY = 0;
        rebound += 1;
        if (rebound > 0)
            rebound = 0;
        speedY = rebound << 8;
    }
    data = obj->data;
    *data++ = offsetY;
    *data++ = speedY;
    *data = rebound;
}

static void fx_blue_coin_bounce_away(struct PointModel *obj)
{
    /* The pieces bounce away from the object, lower each time. */
    s32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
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

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y += offsetY;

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
    offsetY += speedY;
    speedY += 0x40;
    if (offsetY > 0)
    {
        zoomSpeed = zoomSpeed / 2;
        offsetY = 0;
        rebound += 1;
        if (rebound > 0)
            rebound = 0;
        speedY = rebound << 8;
    }
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = offsetY;
    *data++ = speedY;
    *data = rebound;
}

static void fx_coin_bounce_away(struct PointModel *obj)
{
    s32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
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

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y += offsetY;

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
    offsetY += speedY;
    speedY += 0x40;
    if (offsetY > 0)
    {
        zoomSpeed = zoomSpeed / 2;
        offsetY = 0;
        rebound += 1;
        if (rebound > 0)
            rebound = 0;
        speedY = rebound << 8;
    }
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = offsetY;
    *data++ = speedY;
    *data = rebound;
}

static void fx_coin_spray10_bounce(struct PointModel *obj)
{
    s32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);
    for (i = 0; i < 10; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y += offsetY;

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
    offsetY += speedY;
    speedY += 0x40;
    if (offsetY > 0)
    {
        zoomSpeed = zoomSpeed / 2;
        offsetY = 0;
        rebound += 1;
        if (rebound > 0)
            rebound = 0;
        speedY = rebound << 8;
    }
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = offsetY;
    *data++ = speedY;
    *data = rebound;
}

static void fx_coin_toss_bounce_short(struct PointModel *obj)
{
    s32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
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

        y += offsetY;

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
    offsetY += speedY;
    speedY += 0x40;
    if (offsetY > 0)
    {
        offsetY = 0;
        rebound += 1;
        if (rebound > 0)
            rebound = 0;
        speedY = rebound << 8;
    }
    data = obj->data;
    *data++ = offsetY;
    *data++ = speedY;
    *data = rebound;
}

static void fx_bat_ring3_swirl_up_fast(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetY = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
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
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y += offsetY;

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
    spin += 6;
    offsetY -= 3 * ONE_PIXEL;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = offsetY;
}

static void fx_bat_ring3_swirl_up_1(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetY = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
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
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y += offsetY;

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
    spin += 3;
    offsetY -= 2 * ONE_PIXEL;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = offsetY;
}

static void fx_bat_ring3_swirl_up_2(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetY = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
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
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y += offsetY;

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
    spin += 3;
    offsetY -= 2 * ONE_PIXEL;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = offsetY;
}

static void fx_bat_ring3_swirl_up_3(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetY = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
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
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y += offsetY;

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
    spin += 3;
    offsetY -= 2 * ONE_PIXEL;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = offsetY;
}

static void fx_bat_ring12_swirl_up(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetY = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
    oamTaken = 0;
    oam_nodes_copy(oam, partCount);

    for (i = 0; i < 12; i++)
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

        y += offsetY;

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
    spin += 3;
    offsetY -= 2 * ONE_PIXEL;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = offsetY;
}

static void fx_pink_orb_charge(struct PointModel *obj)
{
    /* A ball of energy: it grows to 1.5 times its size, shrinks back to its size and stays so. */
    u32 *data = obj->data;
    s32 size = *data++;
    s32 growth = *data++;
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
    if (size > 0x180)
        growth--;
    if (growth < 0 && size < 256)
        size = 0x100;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = size;
    *data = growth;
}

static void fx_pink_orb_burst(struct PointModel *obj)
{
    u32 *data = obj->data;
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
    size += 64;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data = size;
}

static void fx_small_star_circle4_spread(struct PointModel *obj)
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

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        s32 oldX = x;
        x = (oldX * (gCosineTable[32] / 64) - gSineTable[32] / 64 * y) / 256;
        y = (y * (gCosineTable[32] / 64) + gSineTable[32] / 64 * oldX) / 256;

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
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_bubble_rise_large(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        y += offsetY;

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
    offsetY += speedY;
    sprite->scaleX = 96;
    sprite->scaleY = 192;
    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_bubble_rise_medium(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        y += offsetY;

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
    offsetY += speedY;
    sprite->scaleX = 48;
    sprite->scaleY = 96;
    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_bubble_rise_small(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        y += offsetY;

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
    offsetY += speedY;
    sprite->scaleX = 24;
    sprite->scaleY = 48;
    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_bubble_drop_large(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        y += offsetY;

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

    offsetY += speedY;
    speedY += 0x40;
    sprite->scaleX = 96;
    sprite->scaleY = 192;
    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_bubble_drop_medium(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        y += offsetY;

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

    offsetY += speedY;
    speedY += 0x40;
    sprite->scaleX = 48;
    sprite->scaleY = 96;
    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_bubble_drop_small(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        y += offsetY;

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

    offsetY += speedY;
    speedY += 0x40;
    sprite->scaleX = 24;
    sprite->scaleY = 48;
    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_smoke_circle8_spread(struct PointModel *obj)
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

    for (i = 0; i < 8; i++)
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
    zoomSpeed = zoomSpeed * 7 / 8;
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_smoke_circle4_spread(struct PointModel *obj)
{
    /* Four large pieces fly apart in the diagonals. */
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

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        s32 oldX = x;
        x = (oldX * (gCosineTable[32] / 64) - gSineTable[32] / 64 * y) / 256;
        y = (y * (gCosineTable[32] / 64) + gSineTable[32] / 64 * oldX) / 256;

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
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_dust_circle8_spread(struct PointModel *obj)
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

    for (i = 0; i < 8; i++)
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
    zoomSpeed = zoomSpeed * 7 / 8;
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_dust_circle4_spread(struct PointModel *obj)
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

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        s32 oldX = x;
        x = (oldX * (gCosineTable[32] / 64) - gSineTable[32] / 64 * y) / 256;
        y = (y * (gCosineTable[32] / 64) + gSineTable[32] / 64 * oldX) / 256;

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
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* The leaf rises slower and slower, then falls and turns back to the other side. */
static void fx_leaf_flutter(struct PointModel *obj)
{
    s32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;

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

        x += offsetX;
        y += offsetY;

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

    offsetX += speedX;

    speedY -= 24;
    if (speedY < -0x100)
    {
        speedY = 0x100;
        speedX = -speedX;
    }

    offsetY += speedY;
    offsetY += 128;
    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data = speedY;
}

/* Its speed sideways is pulled back to the middle, its speed down is highest there. */
static void fx_leaf_swing(struct PointModel *obj)
{
    s32 *data = obj->data;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedX = *data++;
    s32 speedY = *data++;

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

        x += offsetX;
        y += offsetY;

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

    speedX -= offsetX / 64;
    offsetX += speedX;
    speedY -= offsetX / ONE_PIXEL;
    offsetY += speedY;

    data = obj->data;
    *data++ = offsetX;
    *data++ = offsetY;
    *data++ = speedX;
    *data = speedY;
}

static void fx_small_star_ring5_spin_side(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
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
        y = (oldY * (gCosineTable[16] / 64) - gSineTable[16] / 64 * z) / 256;
        z = (z * (gCosineTable[16] / 64) + gSineTable[16] / 64 * oldY) / 256;

        s32 oldX = x;
        x = (oldX * (gCosineTable[64] / 64) - gSineTable[64] / 64 * y) / 256;
        y = (y * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldX) / 256;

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
    zoomSpeed = zoomSpeed * 3 / 4;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;
    sprite->rotation = (obj->mirrored ? -shrink : shrink) / 8 << 8;
    sprite->scaleX = 0x200 - shrink;
    sprite->scaleY = 0x200 - shrink;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

static void fx_small_star_ring5_spin_slanted(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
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
        y = (oldY * (gCosineTable[16] / 64) - gSineTable[16] / 64 * z) / 256;
        z = (z * (gCosineTable[16] / 64) + gSineTable[16] / 64 * oldY) / 256;

        s32 oldX = x;
        x = (oldX * (gCosineTable[32] / 64) - gSineTable[32] / 64 * y) / 256;
        y = (y * (gCosineTable[32] / 64) + gSineTable[32] / 64 * oldX) / 256;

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
    zoomSpeed = zoomSpeed * 3 / 4;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;
    sprite->rotation = (obj->mirrored ? -shrink : shrink) / 8 << 8;
    sprite->scaleX = 0x200 - shrink;
    sprite->scaleY = 0x200 - shrink;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

static void fx_small_star_ring5_spin_upright(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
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

    for (i = 0; i < 5; i++)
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

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * x) / 256;
        x = (x * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldZ) / 256;

        s32 oldX = x;
        x = (oldX * (gCosineTable[82] / 64) - gSineTable[82] / 64 * y) / 256;
        y = (y * (gCosineTable[82] / 64) + gSineTable[82] / 64 * oldX) / 256;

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
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;
    sprite->rotation = (obj->mirrored ? -shrink : shrink) / 8 << 8;
    sprite->scaleX = 0x200 - shrink;
    sprite->scaleY = 0x200 - shrink;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

static void fx_small_star_hoop5_spin(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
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

    for (i = 0; i < 5; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[48] / 64) - gSineTable[48] / 64 * z) / 256;
        z = (z * (gCosineTable[48] / 64) + gSineTable[48] / 64 * oldY) / 256;

        s32 oldZ = z;
        z = (oldZ * (gCosineTable[82] / 64) - gSineTable[82] / 64 * x) / 256;
        x = (x * (gCosineTable[82] / 64) + gSineTable[82] / 64 * oldZ) / 256;

        s32 oldX = x;
        x = (oldX * (gCosineTable[spin & 0xFF] / 64) - gSineTable[spin & 0xFF] / 64 * y) / 256;
        y = (y * (gCosineTable[spin & 0xFF] / 64) + gSineTable[spin & 0xFF] / 64 * oldX) / 256;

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
    zoomSpeed = zoomSpeed * 3 / 4;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;
    sprite->rotation = (obj->mirrored ? -shrink : shrink) / 8 << 8;
    sprite->scaleX = 0x200 - shrink;
    sprite->scaleY = 0x200 - shrink;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

static void fx_wand_bounce_away(struct PointModel *obj)
{
    s32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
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

        x += offsetX;
        y += offsetY;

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
    offsetX += speedX;
    offsetY += speedY;
    speedY += 0x40;
    if (offsetY > 0)
    {
        speedX /= 2;
        offsetY = 0;
        rebound += 1;
        if (rebound > 0)
            rebound = 0;
        speedY = rebound << 8;
    }
    turn += 16;
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;
    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data++ = speedY;
    *data++ = rebound;
    *data = turn;
}

static void fx_wing_fall_right(struct PointModel *obj)
{
    /* The piece turns as it flies in an arc. */
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        x += offsetX;
        y += offsetY;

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
    offsetX += speedX;
    offsetY += speedY;
    speedY += 32;
    turn += -6;
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;
    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data++ = speedY;
    *data = turn;
}

static void fx_wing_fall_left(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        x += offsetX;
        y += offsetY;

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
    offsetX += speedX;
    offsetY += speedY;
    speedY += 32;
    turn += 6;
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;
    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data++ = speedY;
    *data = turn;
}

static void fx_bubble_spout_large(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        y += offsetY;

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
    offsetY += speedY;
    sprite->scaleX = 192;
    sprite->scaleY = 384;
    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_bubble_spout_medium(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        y += offsetY;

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
    offsetY += speedY;
    sprite->scaleX = 96;
    sprite->scaleY = 192;
    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_bubble_spout_small(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        y += offsetY;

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
    offsetY += speedY;
    sprite->scaleX = 48;
    sprite->scaleY = 96;
    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_heart_rise(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;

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

        y += offsetY;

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

    offsetY += speedY;
    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_popple_bag_bounce_away(struct PointModel *obj)
{
    s32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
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

        x += offsetX;
        y += offsetY;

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
    offsetX += speedX;
    offsetY += speedY;
    speedY += 0x40;
    if (offsetY > 0)
    {
        speedX /= 2;
        offsetY = 0;
        rebound += 1;
        if (rebound > 0)
            rebound = 0;
        speedY = rebound << 8;
    }
    turn += 4;
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;
    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data++ = speedY;
    *data++ = rebound;
    *data = turn;
}

static void fx_hammer_bounce_away(struct PointModel *obj)
{
    s32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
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

        x += offsetX;
        y += offsetY;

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
    offsetX += speedX;
    offsetY += speedY;
    speedY += 0x40;
    if (offsetY > 0)
    {
        speedX /= 2;
        offsetY = 0;
        rebound += 1;
        if (rebound > 0)
            rebound = 0;
        speedY = rebound << 8;
    }
    turn += 16;
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;
    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data++ = speedY;
    *data++ = rebound;
    *data = turn;
}

static void fx_gold_hammer_bounce_away(struct PointModel *obj)
{
    s32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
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

        x += offsetX;
        y += offsetY;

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
    offsetX += speedX;
    offsetY += speedY;
    speedY += 0x40;
    if (offsetY > 0)
    {
        speedX /= 2;
        offsetY = 0;
        rebound += 1;
        if (rebound > 0)
            rebound = 0;
        speedY = rebound << 8;
    }
    turn += 16;
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;
    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data++ = speedY;
    *data++ = rebound;
    *data = turn;
}

static void fx_popple_sucked_in(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 turn = *data++;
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

        x += offsetX;
        y += offsetY;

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

    offsetX += speedX;
    offsetY += speedY;
    turn += 4;
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;
    size -= 12;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data++ = speedY;
    *data++ = turn;
    *data = size;
}

static void fx_speck_ring5_converge(struct PointModel *obj)
{
    /* Five specks spin towards the object from the side. */
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetX = *data++;
    s32 speedX = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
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
        y = (oldY * (gCosineTable[16] / 64) - gSineTable[16] / 64 * z) / 256;
        z = (z * (gCosineTable[16] / 64) + gSineTable[16] / 64 * oldY) / 256;

        s32 oldX = x;
        x = (oldX * (gCosineTable[64] / 64) - gSineTable[64] / 64 * y) / 256;
        y = (y * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldX) / 256;

        x += offsetX;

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

    zoom -= zoomSpeed;
    spin += 8;
    offsetX -= speedX;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data++ = offsetX;
    *data = speedX;
}

static void fx_fireball_fly_up_1(struct PointModel *obj)
{
    /* A fireball shoots up and shrinks. */
    u32 *data = obj->data;
    s32 size = *data++;
    s32 offsetY = *data++;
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

        y += offsetY;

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
    offsetY -= 4 * ONE_PIXEL;
    size -= 0x20;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = size;
    *data = offsetY;
}

static void fx_fireball_fly_up_2(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 offsetY = *data++;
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

        y += offsetY;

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
    offsetY -= 4 * ONE_PIXEL;
    size -= 0x20;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = size;
    *data = offsetY;
}

static void fx_purple_fireball_fly_up(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 offsetY = *data++;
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

        y += offsetY;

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
    offsetY -= 4 * ONE_PIXEL;
    size -= 0x20;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = size;
    *data = offsetY;
}

static void fx_red_oho_jee_bounce(struct PointModel *obj)
{
    /* A piece bounces away sideways, lower and at half the speed after each bounce. */
    s32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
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

        x += offsetX;
        y += offsetY;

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
    offsetX += speedX;
    offsetY += speedY;
    speedY += 0x40;
    if (offsetY > 0)
    {
        speedX /= 2;
        offsetY = 0;
        rebound += 1;
        if (rebound > 0)
            rebound = 0;
        speedY = rebound << 8;
    }
    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data++ = speedY;
    *data++ = rebound;
    *data = unused;
}

static void fx_blue_oho_jee_bounce(struct PointModel *obj)
{
    s32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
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

        x += offsetX;
        y += offsetY;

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
    offsetX += speedX;
    offsetY += speedY;
    speedY += 0x40;
    if (offsetY > 0)
    {
        speedX /= 2;
        offsetY = 0;
        rebound += 1;
        if (rebound > 0)
            rebound = 0;
        speedY = rebound << 8;
    }
    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data++ = speedY;
    *data++ = rebound;
    *data = unused;
}

static void fx_popple_knocked_up(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        x += offsetX;
        y += offsetY;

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
    offsetX += speedX;
    offsetY += speedY;
    speedY += 64;
    turn += 2;
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;
    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data++ = speedY;
    *data = turn;
}

static void fx_flame_drift_shrink(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        x += offsetX;
        y += offsetY;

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

    offsetX += speedX;
    offsetY += speedY;
    size -= 0x10;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data++ = speedY;
    *data = size;
}

static void fx_dark_smoke_drift_right(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;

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

        x += offsetX;
        y += offsetY;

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

    offsetX += speedX;
    offsetY += speedY;
    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_smoke_pair_spread_far(struct PointModel *obj)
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

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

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
    zoomSpeed = zoomSpeed * 7 / 8;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_dust_pair_spread_far(struct PointModel *obj)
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

        s32 oldY = y;
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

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
    zoomSpeed = zoomSpeed * 7 / 8;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_flame_sink_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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

        x += offsetX;
        y += offsetY;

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

    offsetX += speedX;
    offsetY += speedY;
    size += 0x10;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data++ = speedY;
    *data = size;
}

/* Shrinks after 10 frames. */
static void fx_small_star_drift_spin(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 turn = *data++;
    s32 size = *data++;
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

        x += offsetX;
        y += offsetY;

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

    offsetX += speedX;
    offsetY += speedY;
    turn += 4;
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;
    age++;
    if (age > 10)
        size -= 0x10;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data++ = speedY;
    *data++ = turn;
    *data++ = size;
    *data = age;
}

/* Grows to its full size and shrinks again after 52 frames. */
static void fx_star_cluster_spin(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 growth = *data++;
    s32 age = *data++;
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
    if (size > 0x100)
        size = 0x100;

    turn += 3;
    sprite->scaleX = size;
    sprite->scaleY = size;

    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;
    age++;
    if (age > 52)
        growth = -16;

    data = obj->data;
    *data++ = size;
    *data++ = growth;
    *data++ = age;
    *data = turn;
}

static void fx_big_star_circle6_spin_fast(struct PointModel *obj)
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
    spin -= 5;
    size += 10;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = size;
}

static void fx_big_star_circle6_spin_slow(struct PointModel *obj)
{
    /* Six pieces fly apart in a circle that turns, and grow to twice their size. */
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
    spin -= 3;

    size += 8;
    if (size > 0x200)
    {
        size = 0x200;
    }

    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = size;
}

static void fx_brown_speck_ring5_converge(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetX = *data++;
    s32 speedX = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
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
        y = (oldY * (gCosineTable[16] / 64) - gSineTable[16] / 64 * z) / 256;
        z = (z * (gCosineTable[16] / 64) + gSineTable[16] / 64 * oldY) / 256;

        s32 oldX = x;
        x = (oldX * (gCosineTable[64] / 64) - gSineTable[64] / 64 * y) / 256;
        y = (y * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldX) / 256;

        x += offsetX;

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

    zoom -= zoomSpeed;
    spin += 8;
    offsetX -= speedX;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data++ = offsetX;
    *data = speedX;
}

static void fx_fire_burst_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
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

    size += 0x10;
    if (size > 0x100)
        size = 0x100;

    turn += 16;
    sprite->scaleX = size;
    sprite->scaleY = size;

    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;
    data = obj->data;
    *data++ = size;
    *data = turn;
}

static void fx_white_speck_ring5_spin_up(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;

    s32 x, y, z;
    struct OamNode *oam;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    oam = obj->sprite->oamNodes;
    partCount = sprite_count_parts(obj->sprite);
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
        y = (oldY * (gCosineTable[12] / 64) - gSineTable[12] / 64 * z) / 256;
        z = (z * (gCosineTable[12] / 64) + gSineTable[12] / 64 * oldY) / 256;

        y += offsetY;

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
    spin += 8;
    offsetY -= speedY;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data++ = offsetY;
    *data = speedY;
}

static void fx_goomba_knocked_off(struct PointModel *obj)
{
    /* An enemy that was hit flies off in an arc, upside down. */
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 offsetX = *data++;
    s32 speedX = *data++;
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

        y += offsetY;
        x += offsetX;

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
    offsetY += speedY;
    speedY += 0x40;
    offsetX += speedX;
    sprite->scaleY = -0x100;
    data = obj->data;
    *data++ = offsetY;
    *data++ = speedY;
    *data++ = offsetX;
    *data = speedX;
}

static void fx_spiny_knocked_off(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 offsetX = *data++;
    s32 speedX = *data++;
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

        y += offsetY;
        x += offsetX;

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
    offsetY += speedY;
    speedY += 0x40;
    offsetX += speedX;
    sprite->scaleY = -0x100;
    data = obj->data;
    *data++ = offsetY;
    *data++ = speedY;
    *data++ = offsetX;
    *data = speedX;
}

static void fx_mace_bounce_away(struct PointModel *obj)
{
    s32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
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

        x += offsetX;
        y += offsetY;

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
    offsetX += speedX;
    offsetY += speedY;
    speedY += 0x40;
    if (offsetY > 0)
    {
        speedX /= 2;
        offsetY = 0;
        rebound += 1;
        if (rebound > 0)
            rebound = 0;
        speedY = rebound << 8;
    }
    turn += 16;
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;
    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data++ = speedY;
    *data++ = rebound;
    *data = turn;
}

static void fx_sunburst_flat_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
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

    size += 0x20;
    sprite->scaleX = size;
    sprite->scaleY = size - 192;
    data = obj->data;
    *data = size;
}

static void fx_light_ball_half_1(struct PointModel *obj)
{
    u32 *data = obj->data;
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
    sprite->scaleX = 128;
    sprite->scaleY = 128;
}

static void fx_light_ball_half_2(struct PointModel *obj)
{
    u32 *data = obj->data;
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
    sprite->scaleX = 128;
    sprite->scaleY = 128;
}

static void fx_light_ball_1(struct PointModel *obj)
{
    u32 *data = obj->data;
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
}

static void fx_light_ball_2(struct PointModel *obj)
{
    u32 *data = obj->data;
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
}

static void fx_light_ball_3(struct PointModel *obj)
{
    u32 *data = obj->data;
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
}

static void fx_crown_drop(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;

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

        y += offsetY;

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

    offsetY += speedY;
    if (offsetY > 0)
        offsetY = 0;

    speedY += 0x40;
    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

/* The floor is 8 pixels above the enemy's position. */
static void fx_crown_bounce_away(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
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

        x += offsetX;
        y += offsetY;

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

    offsetX += speedX;
    offsetY += speedY;
    speedY += 0x20;

    if (offsetY > -8 * ONE_PIXEL)
    {
        offsetY = -8 * ONE_PIXEL;

        rebound += 1;
        if (rebound > 0)
            rebound = 0;
        speedY = rebound << 8;
    }

    turn += 6;
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;
    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data++ = speedY;
    *data++ = rebound;
    *data = turn;
}

static void fx_smoke_circle6_spread(struct PointModel *obj)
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
    zoomSpeed = zoomSpeed * 7 / 8;
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_big_star_circle6_spin(struct PointModel *obj)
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
    spin -= 3;

    size += 8;
    if (size > 0x200)
    {
        size = 0x200;
    }

    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = size;
}

static void fx_blue_orb_charge(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 growth = *data++;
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
    if (size > 0x180)
        growth--;
    if (growth < 0 && size < 256)
        size = 0x100;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = size;
    *data = growth;
}

static void fx_dust_ring10_swirl(struct PointModel *obj)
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

    for (i = 0; i < 10; i++)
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
    spin += 2;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

static void fx_lilac_smoke_circle8_spread(struct PointModel *obj)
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

    for (i = 0; i < 8; i++)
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
    zoomSpeed = zoomSpeed * 7 / 8;
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_lilac_smoke_circle4_spread(struct PointModel *obj)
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

        s32 oldY = y;
        y = (oldY * (gCosineTable[64] / 64) - gSineTable[64] / 64 * z) / 256;
        z = (z * (gCosineTable[64] / 64) + gSineTable[64] / 64 * oldY) / 256;

        s32 oldX = x;
        x = (oldX * (gCosineTable[32] / 64) - gSineTable[32] / 64 * y) / 256;
        y = (y * (gCosineTable[32] / 64) + gSineTable[32] / 64 * oldX) / 256;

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
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_lilac_smoke_circle6_spread(struct PointModel *obj)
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
    zoomSpeed = zoomSpeed * 7 / 8;
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_cross_flash_spin_shrink(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 turn = *data++;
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

    turn += 16;
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;
    size -= 8;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = turn;
    *data = size;
}

void spawn_fx_white_disc_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 5, fx_white_disc_grow, FX_SPRITE_WHITE_DISC, 0, 0, 1, mirrored, mirrored,
                      gFxWhiteDiscGrowStart, 1);
}

void spawn_fx_big_star_ring5_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 26, fx_big_star_ring5_spread, FX_SPRITE_BIG_STAR, 0, 0, 5, mirrored, mirrored,
                      gFxBigStarRing5SpreadStart, 4);
}

void spawn_fx_small_star_ring5_spin(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 34, fx_small_star_ring5_spin, FX_SPRITE_SMALL_STAR, 0, 0, 5, mirrored,
                      mirrored, gFxSmallStarRing5SpinStart, 5);
}

void spawn_fx_small_star_ring6_spin_near(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 27, fx_small_star_ring6_spin_near, FX_SPRITE_SMALL_STAR, 0, 0, 6, mirrored,
                      mirrored, gFxSmallStarRing6SpinNearStart, 5);
}

void spawn_fx_small_star_ring6_spin_mid(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 27, fx_small_star_ring6_spin_mid, FX_SPRITE_SMALL_STAR, 0, 0, 6, mirrored,
                      mirrored, gFxSmallStarRing6SpinMidStart, 5);
}

void spawn_fx_small_star_ring6_spin_far(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 27, fx_small_star_ring6_spin_far, FX_SPRITE_SMALL_STAR, 0, 0, 6, mirrored,
                      mirrored, gFxSmallStarRing6SpinFarStart, 5);
}

void spawn_fx_small_star_ring6_spin_farthest(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 37, fx_small_star_ring6_spin_farthest, FX_SPRITE_SMALL_STAR, 0, 0, 6, mirrored,
                      mirrored, gFxSmallStarRing6SpinFarthestStart, 5);
}

void spawn_fx_purple_rock_spray6(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 16, fx_purple_rock_spray6, FX_SPRITE_ROCK_CHIP, 0, 0, 6, mirrored, mirrored,
                      gFxPurpleRockSpray6Start, 6);
}

void spawn_fx_purple_rock_spray10(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 26, fx_purple_rock_spray10, FX_SPRITE_ROCK_CHIP, 0, 0, 10, mirrored, mirrored,
                      gFxPurpleRockSpray10Start, 5);
}

void spawn_fx_rock_ring4_bounce_high(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_rock_ring4_bounce_high, FX_SPRITE_ROCK, 4, 0, 4, mirrored, mirrored,
                      gFxRockRing4BounceHighStart, 7);
}

void spawn_fx_rock_ring4_bounce_low(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_rock_ring4_bounce_low, FX_SPRITE_ROCK, 4, 0, 4, mirrored, mirrored,
                      gFxRockRing4BounceLowStart, 7);
}

void spawn_fx_orb_ring4_rise(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 15, fx_orb_ring4_rise, FX_SPRITE_ORB, 0, 0, 4, 0, mirrored,
                      gFxOrbRing4RiseStart, 2);
}

void spawn_fx_orb_ring4_turn(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 19, fx_orb_ring4_turn, FX_SPRITE_ORB, 0, 0, 4, 0, mirrored,
                      gFxOrbRing4TurnStart, 2);
}

void spawn_fx_orb_ring4_sink_right(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 15, fx_orb_ring4_sink_right, FX_SPRITE_ORB, 0, 0, 4, 0, mirrored,
                      gFxOrbRing4SinkRightStart, 3);
}

void spawn_fx_orb_ring4_rise_left(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 15, fx_orb_ring4_rise_left, FX_SPRITE_ORB, 0, 0, 4, 0, mirrored,
                      gFxOrbRing4RiseLeftStart, 3);
}

void spawn_fx_smoke_hoop8_drift_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_hoop8_drift_large, FX_SPRITE_SMOKE, 0, 0, 8, mirrored, 0,
                      gFxSmokeHoop8DriftLargeStart, 3);
}

void spawn_fx_smoke_hoop8_drift_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_hoop8_drift_medium, FX_SPRITE_SMOKE, 0, 0, 8, mirrored, 0,
                      gFxSmokeHoop8DriftMediumStart, 3);
}

void spawn_fx_smoke_hoop8_drift_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_hoop8_drift_small, FX_SPRITE_SMOKE, 0, 0, 8, mirrored, 0,
                      gFxSmokeHoop8DriftSmallStart, 3);
}

void spawn_fx_dust_hold(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_hold, FX_SPRITE_DUST, 5, 0, 1, mirrored, 0, NULL, 0);
}

void spawn_fx_dust_hoop8_spread_fast(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_hoop8_spread_fast, FX_SPRITE_DUST, 4, 0, 8, mirrored, 0,
                      gFxDustHoop8SpreadFastStart, 3);
}

void spawn_fx_dust_hoop8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_hoop8_spread, FX_SPRITE_DUST, 0, 0, 8, mirrored, 0,
                      gFxDustHoop8SpreadStart, 3);
}

void spawn_fx_speck_spray5(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 19, fx_speck_spray5, FX_SPRITE_SPECK, 0, 0, 5, mirrored, mirrored,
                      gFxSpeckSpray5Start, 4);
}

void spawn_fx_hot_rock_spray5(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 19, fx_hot_rock_spray5, FX_SPRITE_ROCK_CHIP, 3, 0, 5, mirrored, mirrored,
                      gFxHotRockSpray5Start, 6);
}

void spawn_fx_speck_hoop8_spread_short(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 17, fx_speck_hoop8_spread_short, FX_SPRITE_SPECK, 0, 0, 8, mirrored, mirrored,
                      gFxSpeckHoop8SpreadShortStart, 2);
}

void spawn_fx_speck_hoop8_spread_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 19, fx_speck_hoop8_spread_medium, FX_SPRITE_SPECK, 0, 0, 8, mirrored, mirrored,
                      gFxSpeckHoop8SpreadMediumStart, 2);
}

void spawn_fx_speck_hoop8_spread_long(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 21, fx_speck_hoop8_spread_long, FX_SPRITE_SPECK, 0, 0, 8, mirrored, mirrored,
                      gFxSpeckHoop8SpreadLongStart, 2);
}

void spawn_fx_smoke_pair_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_pair_spread, FX_SPRITE_SMOKE, 0, 0, 2, mirrored, 0,
                      gFxSmokePairSpreadStart, 2);
}

void spawn_fx_smoke_pair_spread_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_pair_spread_small, FX_SPRITE_SMOKE, 0, 0, 2, mirrored, 0,
                      gFxSmokePairSpreadSmallStart, 2);
}

void spawn_fx_smoke_pair_spread_wide(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_pair_spread_wide, FX_SPRITE_SMOKE, 0, 0, 2, mirrored, mirrored,
                      gFxSmokePairSpreadWideStart, 2);
}

void spawn_fx_smoke_pair_spread_wider(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_pair_spread_wider, FX_SPRITE_SMOKE, 0, 0, 2, mirrored, mirrored,
                      gFxSmokePairSpreadWiderStart, 2);
}

void spawn_fx_smoke_circle8_high_fast(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_circle8_high_fast, FX_SPRITE_SMOKE, 1, 0, 8, mirrored, 0,
                      gFxSmokeCircle8HighFastStart, 2);
}

void spawn_fx_dark_smoke_circle8_high(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dark_smoke_circle8_high, FX_SPRITE_DARK_SMOKE, 1, 0, 8, mirrored, 0,
                      gFxDarkSmokeCircle8HighStart, 2);
}

void spawn_fx_smoke_circle8_high(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_circle8_high, FX_SPRITE_SMOKE, 1, 0, 8, mirrored, 0,
                      gFxSmokeCircle8HighStart, 2);
}

void spawn_fx_smoke_circle8_high_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_circle8_high_small, FX_SPRITE_SMOKE, 1, 0, 8, mirrored, 0,
                      gFxSmokeCircle8HighSmallStart, 2);
}

void spawn_fx_smoke_circle8_high_slow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_circle8_high_slow, FX_SPRITE_SMOKE, 1, 0, 8, mirrored, 0,
                      gFxSmokeCircle8HighSlowStart, 2);
}

void spawn_fx_white_disc_flash(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 3, fx_white_disc_flash, FX_SPRITE_WHITE_DISC_2, 0, 0, 1, mirrored, mirrored,
                      NULL, 0);
}

void spawn_fx_sunburst_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 12, fx_sunburst_shrink, FX_SPRITE_SUNBURST, 0, 0, 1, mirrored, mirrored,
                      gFxSunburstShrinkStart, 1);
}

void spawn_fx_smoke_trail_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_trail_small, FX_SPRITE_SMOKE, 1, 0, 1, mirrored, 0,
                      gFxSmokeTrailSmallStart, 1);
}

void spawn_fx_smoke_trail_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_trail_large, FX_SPRITE_SMOKE, 1, 0, 1, mirrored, 0,
                      gFxSmokeTrailLargeStart, 1);
}

void spawn_fx_dust_drift_left(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_drift_left, FX_SPRITE_DUST, 0, 0, 1, mirrored, 0,
                      gFxDustDriftLeftStart, 4);
}

void spawn_fx_dust_drift_right(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_drift_right, FX_SPRITE_DUST, 0, 0, 1, mirrored, 0,
                      gFxDustDriftRightStart, 4);
}

void spawn_fx_smoke_drift_left(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_drift_left, FX_SPRITE_SMOKE, 0, 0, 1, mirrored, 0,
                      gFxSmokeDriftLeftStart, 4);
}

void spawn_fx_smoke_drift_right(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_drift_right, FX_SPRITE_SMOKE, 0, 0, 1, mirrored, 0,
                      gFxSmokeDriftRightStart, 4);
}

void spawn_fx_dust_slide_left(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_slide_left, FX_SPRITE_DUST, 0, 0, 1, mirrored, 0,
                      gFxDustSlideLeftStart, 2);
}

void spawn_fx_smoke_hold(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_hold, FX_SPRITE_SMOKE, 4, 0, 1, mirrored, 0, gFxSmokeHoldStart, 1);
}

void spawn_fx_hot_rock_spray5_high(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 19, fx_hot_rock_spray5_high, FX_SPRITE_ROCK_CHIP, 3, 0, 5, mirrored, mirrored,
                      gFxHotRockSpray5HighStart, 6);
}

void spawn_fx_hot_rock_spray5_low(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 19, fx_hot_rock_spray5_low, FX_SPRITE_ROCK_CHIP, 3, 0, 5, mirrored, mirrored,
                      gFxHotRockSpray5LowStart, 6);
}

void spawn_fx_speck_ring4_gather(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 23, fx_speck_ring4_gather, FX_SPRITE_SPECK, 0, 0, 4, 0, mirrored,
                      gFxSpeckRing4GatherStart, 4);
}

void spawn_fx_dust_ring8_spread_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_ring8_spread_large, FX_SPRITE_DUST, 1, 0, 8, mirrored, 0,
                      gFxDustRing8SpreadLargeStart, 3);
}

void spawn_fx_smoke_hold_high(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_hold_high, FX_SPRITE_SMOKE, 5, 0, 1, mirrored, 0, NULL, 0);
}

void spawn_fx_dust_hold_high(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_hold_high, FX_SPRITE_DUST, 5, 0, 1, mirrored, 0, NULL, 0);
}

void spawn_fx_speck_circle8_gather(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 21, fx_speck_circle8_gather, FX_SPRITE_SPECK, 0, 0, 8, 0, mirrored,
                      gFxSpeckCircle8GatherStart, 3);
}

void spawn_fx_green_splinter_spray9(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 26, fx_green_splinter_spray9, FX_SPRITE_GREEN_SPLINTER, 0, 0, 9, mirrored,
                      mirrored, gFxGreenSplinterSpray9Start, 6);
}

void spawn_fx_purple_splinter_spray9(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 26, fx_purple_splinter_spray9, FX_SPRITE_PURPLE_SPLINTER, 0, 0, 9, mirrored,
                      mirrored, gFxPurpleSplinterSpray9Start, 6);
}

void spawn_fx_dust_ring4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_ring4_spread, FX_SPRITE_DUST, 0, 0, 4, mirrored, 0,
                      gFxDustRing4SpreadStart, 3);
}

void spawn_fx_smoke_ring4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_ring4_spread, FX_SPRITE_SMOKE, 0, 0, 4, mirrored, 0,
                      gFxSmokeRing4SpreadStart, 3);
}

void spawn_fx_dust_ring8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_ring8_spread, FX_SPRITE_DUST, 0, 0, 8, mirrored, 0,
                      gFxDustRing8SpreadStart, 3);
}

void spawn_fx_dust_ring12_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_ring12_spread, FX_SPRITE_DUST, 1, 0, 12, mirrored, 0,
                      gFxDustRing12SpreadStart, 2);
}

void spawn_fx_dust_ring12_burst(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_ring12_burst, FX_SPRITE_DUST, 0, 0, 12, mirrored, 0,
                      gFxDustRing12BurstStart, 2);
}

void spawn_fx_smoke_sink_left(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_sink_left, FX_SPRITE_SMOKE, 5, 0, 1, 0, 0, gFxSmokeSinkLeftStart,
                      4);
}

void spawn_fx_smoke_sink_right(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_sink_right, FX_SPRITE_SMOKE, 5, 0, 1, 0, 0, gFxSmokeSinkRightStart,
                      4);
}

void spawn_fx_small_star_spray5(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 19, fx_small_star_spray5, FX_SPRITE_SMALL_STAR, 0, 0, 5, mirrored, mirrored,
                      gFxSmallStarSpray5Start, 6);
}

void spawn_fx_pink_smoke_ring4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_pink_smoke_ring4_spread, FX_SPRITE_PINK_SMOKE, 5, 0, 4, mirrored, 0,
                      gFxPinkSmokeRing4SpreadStart, 3);
}

void spawn_fx_wiggler_walk(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 121, fx_wiggler_walk, FX_SPRITE_WIGGLER, 5, 0, 1, mirrored, mirrored,
                      gFxWigglerWalkStart, 2);
}

void spawn_fx_glint_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_glint_shrink, FX_SPRITE_GLINT_SMALL, 0, 0, 1, mirrored, mirrored,
                      gFxGlintShrinkStart, 1);
}

void spawn_fx_sand_ball_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 65, fx_sand_ball_grow, FX_SPRITE_SAND_BALL, 0, 0, 1, mirrored, mirrored,
                      gFxSandBallGrowStart, 1);
}

void spawn_fx_sandoon_jump(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 12, fx_sandoon_jump, FX_SPRITE_SANDOON, 0, 0, 1, mirrored, mirrored,
                      gFxSandoonJumpStart, 2);
}

void spawn_fx_sandoon_land_turned(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 12, fx_sandoon_land_turned, FX_SPRITE_SANDOON, 1, 0, 1, mirrored, mirrored,
                      gFxSandoonLandTurnedStart, 2);
}

void spawn_fx_sandoon_turn_over(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 17, fx_sandoon_turn_over, FX_SPRITE_SANDOON, 0, 0, 1, mirrored, mirrored,
                      gFxSandoonTurnOverStart, 2);
}

void spawn_fx_sandoon_jump_turned(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 12, fx_sandoon_jump_turned, FX_SPRITE_SANDOON, 1, 0, 1, mirrored, mirrored,
                      gFxSandoonJumpTurnedStart, 2);
}

void spawn_fx_sandoon_land(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 12, fx_sandoon_land, FX_SPRITE_SANDOON, 0, 0, 1, mirrored, mirrored,
                      gFxSandoonLandStart, 2);
}

void spawn_fx_sandoon_turn_back(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 17, fx_sandoon_turn_back, FX_SPRITE_SANDOON, 1, 0, 1, mirrored, mirrored,
                      gFxSandoonTurnBackStart, 2);
}

void spawn_fx_smoke_ring8_swirl_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_ring8_swirl_small, FX_SPRITE_SMOKE, 0, 0, 8, mirrored, mirrored,
                      gFxSmokeRing8SwirlSmallStart, 3);
}

void spawn_fx_smoke_ring8_swirl_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_ring8_swirl_medium, FX_SPRITE_SMOKE, 0, 0, 8, mirrored, mirrored,
                      gFxSmokeRing8SwirlMediumStart, 3);
}

void spawn_fx_smoke_ring8_swirl_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_ring8_swirl_large, FX_SPRITE_SMOKE, 0, 0, 8, mirrored, mirrored,
                      gFxSmokeRing8SwirlLargeStart, 3);
}

void spawn_fx_small_star_ring6_hop(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 21, fx_small_star_ring6_hop, FX_SPRITE_SMALL_STAR, 0, 0, 6, mirrored, mirrored,
                      gFxSmallStarRing6HopStart, 5);
}

void spawn_fx_small_star_circle8_gather(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 31, fx_small_star_circle8_gather, FX_SPRITE_SMALL_STAR, 0, 0, 8, mirrored,
                      mirrored, gFxSmallStarCircle8GatherStart, 3);
}

void spawn_fx_small_star_circle8_pulse(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 71, fx_small_star_circle8_pulse, FX_SPRITE_SMALL_STAR, 0, 0, 8, mirrored,
                      mirrored, gFxSmallStarCircle8PulseStart, 3);
}

void spawn_fx_small_star_ring8_pulse(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 71, fx_small_star_ring8_pulse, FX_SPRITE_SMALL_STAR, 0, 0, 8, mirrored,
                      mirrored, gFxSmallStarRing8PulseStart, 3);
}

void spawn_fx_small_star_circle10_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 31, fx_small_star_circle10_spread, FX_SPRITE_SMALL_STAR, 0, 0, 10, mirrored,
                      mirrored, gFxSmallStarCircle10SpreadStart, 2);
}

void spawn_fx_small_star_ring10_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 31, fx_small_star_ring10_spread, FX_SPRITE_SMALL_STAR, 0, 0, 10, mirrored,
                      mirrored, gFxSmallStarRing10SpreadStart, 2);
}

void spawn_fx_small_star_circle8_implode(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 121, fx_small_star_circle8_implode, FX_SPRITE_SMALL_STAR, 0, 0, 8, mirrored,
                      mirrored, gFxSmallStarCircle8ImplodeStart, 3);
}

void spawn_fx_small_star_ring8_implode(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 121, fx_small_star_ring8_implode, FX_SPRITE_SMALL_STAR, 0, 0, 8, mirrored,
                      mirrored, gFxSmallStarRing8ImplodeStart, 3);
}

void spawn_fx_small_star_ring8_hop(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 41, fx_small_star_ring8_hop, FX_SPRITE_SMALL_STAR, 0, 0, 8, mirrored, mirrored,
                      gFxSmallStarRing8HopStart, 5);
}

void spawn_fx_small_star_pair_spiral_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 61, fx_small_star_pair_spiral_up, FX_SPRITE_SMALL_STAR, 0, 0, 2, mirrored,
                      mirrored, gFxSmallStarPairSpiralUpStart, 2);
}

void spawn_fx_small_flame_ball10_tumble(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 241, fx_small_flame_ball10_tumble, FX_SPRITE_SMALL_FLAME, 0, 0, 10, mirrored,
                      mirrored, gFxSmallFlameBall10TumbleStart, 1);
}

void spawn_fx_flame_ball8_tumble(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 241, fx_flame_ball8_tumble, FX_SPRITE_FLAME, 0, 0, 8, mirrored, mirrored,
                      gFxFlameBall8TumbleStart, 1);
}

void spawn_fx_flame_ball8_tumble_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 241, fx_flame_ball8_tumble_large, FX_SPRITE_FLAME, 0, 0, 8, mirrored, mirrored,
                      gFxFlameBall8TumbleLargeStart, 1);
}

void spawn_fx_small_star_ball8_tumble(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 241, fx_small_star_ball8_tumble, FX_SPRITE_SMALL_STAR, 0, 0, 8, mirrored,
                      mirrored, gFxSmallStarBall8TumbleStart, 1);
}

void spawn_fx_flame_pair_orbit_16(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 161, fx_flame_pair_orbit_16, FX_SPRITE_FLAME, 0, 0, 2, mirrored, mirrored,
                      gFxFlamePairOrbit16Start, 3);
}

void spawn_fx_flame_pair_orbit_32(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 161, fx_flame_pair_orbit_32, FX_SPRITE_FLAME, 0, 0, 2, mirrored, mirrored,
                      gFxFlamePairOrbit32Start, 3);
}

void spawn_fx_flame_pair_orbit_48(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 161, fx_flame_pair_orbit_48, FX_SPRITE_FLAME, 0, 0, 2, mirrored, mirrored,
                      gFxFlamePairOrbit48Start, 3);
}

void spawn_fx_flame_pair_orbit_64(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 161, fx_flame_pair_orbit_64, FX_SPRITE_FLAME, 0, 0, 2, mirrored, mirrored,
                      gFxFlamePairOrbit64Start, 3);
}

void spawn_fx_flame_pair_orbit_80(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 161, fx_flame_pair_orbit_80, FX_SPRITE_FLAME, 0, 0, 2, mirrored, mirrored,
                      gFxFlamePairOrbit80Start, 3);
}

void spawn_fx_flame_fly_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 37, fx_flame_fly_grow, FX_SPRITE_FLAME, 0, 0, 1, mirrored, mirrored,
                      gFxFlameFlyGrowStart, 2);
}

void spawn_fx_flame_hop_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 67, fx_flame_hop_grow, FX_SPRITE_FLAME, 0, 0, 1, mirrored, mirrored,
                      gFxFlameHopGrowStart, 4);
}

void spawn_fx_leaf_ring3_spiral_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 181, fx_leaf_ring3_spiral_up, FX_SPRITE_LEAF, 0, 0, 3, mirrored, mirrored,
                      gFxLeafRing3SpiralUpStart, 3);
}

void spawn_fx_leaf_ring3_swirl_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 71, fx_leaf_ring3_swirl_up, FX_SPRITE_LEAF, 0, 0, 3, mirrored, mirrored,
                      gFxLeafRing3SwirlUpStart, 4);
}

void spawn_fx_coin_drop_bounce(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 151, fx_coin_drop_bounce, FX_SPRITE_COIN, 0, 0, 1, mirrored, mirrored,
                      gFxCoinDropBounceStart, 3);
}

void spawn_fx_coin_toss_bounce(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 151, fx_coin_toss_bounce, FX_SPRITE_COIN, 0, 0, 1, mirrored, mirrored,
                      gFxCoinTossBounceStart, 3);
}

void spawn_fx_blue_coin_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 131, fx_blue_coin_bounce_away, FX_SPRITE_BLUE_COIN, 0, 0, 1, mirrored,
                      mirrored, gFxBlueCoinBounceAwayStart, 5);
}

void spawn_fx_coin_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 131, fx_coin_bounce_away, FX_SPRITE_COIN, 0, 0, 1, mirrored, mirrored,
                      gFxCoinBounceAwayStart, 5);
}

void spawn_fx_coin_spray10_bounce(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 151, fx_coin_spray10_bounce, FX_SPRITE_COIN, 0, 0, 10, mirrored, mirrored,
                      gFxCoinSpray10BounceStart, 5);
}

void spawn_fx_coin_toss_bounce_short(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 41, fx_coin_toss_bounce_short, FX_SPRITE_COIN, 0, 0, 1, mirrored, mirrored,
                      gFxCoinTossBounceShortStart, 3);
}

void spawn_fx_bat_ring3_swirl_up_fast(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 71, fx_bat_ring3_swirl_up_fast, FX_SPRITE_BAT, 0, 0, 3, mirrored, mirrored,
                      gFxBatRing3SwirlUpFastStart, 4);
}

void spawn_fx_bat_ring3_swirl_up_1(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 71, fx_bat_ring3_swirl_up_1, FX_SPRITE_BAT, 0, 0, 3, mirrored, mirrored,
                      gFxBatRing3SwirlUp1Start, 4);
}

void spawn_fx_bat_ring3_swirl_up_2(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 71, fx_bat_ring3_swirl_up_2, FX_SPRITE_BAT, 0, 0, 3, mirrored, mirrored,
                      gFxBatRing3SwirlUp2Start, 4);
}

void spawn_fx_bat_ring3_swirl_up_3(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 71, fx_bat_ring3_swirl_up_3, FX_SPRITE_BAT, 0, 0, 3, mirrored, mirrored,
                      gFxBatRing3SwirlUp3Start, 4);
}

void spawn_fx_bat_ring12_swirl_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 71, fx_bat_ring12_swirl_up, FX_SPRITE_BAT, 0, 0, 12, mirrored, mirrored,
                      gFxBatRing12SwirlUpStart, 4);
}

void spawn_fx_pink_orb_charge(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 141, fx_pink_orb_charge, FX_SPRITE_PINK_ORB, 1, 0, 1, mirrored, mirrored,
                      gFxPinkOrbChargeStart, 2);
}

void spawn_fx_pink_orb_burst(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 5, fx_pink_orb_burst, FX_SPRITE_PINK_ORB, 0, 0, 1, mirrored, mirrored,
                      gFxPinkOrbBurstStart, 1);
}

void spawn_fx_small_star_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 21, fx_small_star_circle4_spread, FX_SPRITE_SMALL_STAR, 0, 0, 4, mirrored,
                      mirrored, gFxSmallStarCircle4SpreadStart, 2);
}

void spawn_fx_bubble_rise_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 26, fx_bubble_rise_large, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, 0,
                      gFxBubbleRiseLargeStart, 2);
}

void spawn_fx_bubble_rise_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 26, fx_bubble_rise_medium, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, 0,
                      gFxBubbleRiseMediumStart, 2);
}

void spawn_fx_bubble_rise_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 26, fx_bubble_rise_small, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, 0,
                      gFxBubbleRiseSmallStart, 2);
}

void spawn_fx_bubble_drop_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 32, fx_bubble_drop_large, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, mirrored,
                      gFxBubbleDropLargeStart, 2);
}

void spawn_fx_bubble_drop_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 36, fx_bubble_drop_medium, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, mirrored,
                      gFxBubbleDropMediumStart, 2);
}

void spawn_fx_bubble_drop_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 41, fx_bubble_drop_small, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, mirrored,
                      gFxBubbleDropSmallStart, 2);
}

void spawn_fx_smoke_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_circle8_spread, FX_SPRITE_SMOKE, 1, 0, 8, mirrored, 0,
                      gFxSmokeCircle8SpreadStart, 2);
}

void spawn_fx_smoke_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_circle4_spread, FX_SPRITE_SMOKE, 1, 0, 4, mirrored, 0,
                      gFxSmokeCircle4SpreadStart, 2);
}

void spawn_fx_dust_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_circle8_spread, FX_SPRITE_DUST, 1, 0, 8, mirrored, 0,
                      gFxDustCircle8SpreadStart, 2);
}

void spawn_fx_dust_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_circle4_spread, FX_SPRITE_DUST, 1, 0, 4, mirrored, 0,
                      gFxDustCircle4SpreadStart, 2);
}

void spawn_fx_leaf_flutter(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 81, fx_leaf_flutter, FX_SPRITE_LEAF, 1, 0, 1, mirrored, mirrored,
                      gFxLeafFlutterStart, 4);
}

void spawn_fx_leaf_swing(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 81, fx_leaf_swing, FX_SPRITE_LEAF, 0, 0, 1, mirrored, mirrored,
                      gFxLeafSwingStart, 4);
}

void spawn_fx_small_star_ring5_spin_side(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 34, fx_small_star_ring5_spin_side, FX_SPRITE_SMALL_STAR, 0, 0, 5, mirrored,
                      mirrored, gFxSmallStarRing5SpinSideStart, 5);
}

void spawn_fx_small_star_ring5_spin_slanted(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 34, fx_small_star_ring5_spin_slanted, FX_SPRITE_SMALL_STAR, 0, 0, 5, mirrored,
                      mirrored, gFxSmallStarRing5SpinSlantedStart, 5);
}

void spawn_fx_small_star_ring5_spin_upright(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 34, fx_small_star_ring5_spin_upright, FX_SPRITE_SMALL_STAR, 0, 0, 5, mirrored,
                      mirrored, gFxSmallStarRing5SpinUprightStart, 5);
}

void spawn_fx_small_star_hoop5_spin(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 34, fx_small_star_hoop5_spin, FX_SPRITE_SMALL_STAR, 0, 0, 5, mirrored,
                      mirrored, gFxSmallStarHoop5SpinStart, 5);
}

void spawn_fx_wand_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 101, fx_wand_bounce_away, FX_SPRITE_WAND, 0, 0, 1, mirrored, mirrored,
                      gFxWandBounceAwayStart, 6);
}

void spawn_fx_wing_fall_right(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 51, fx_wing_fall_right, FX_SPRITE_WING, 0, 0, 1, mirrored, mirrored,
                      gFxWingFallRightStart, 5);
}

void spawn_fx_wing_fall_left(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 51, fx_wing_fall_left, FX_SPRITE_WING, 0, 0, 1, mirrored, mirrored,
                      gFxWingFallLeftStart, 5);
}

void spawn_fx_bubble_spout_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 26, fx_bubble_spout_large, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, 0,
                      gFxBubbleSpoutLargeStart, 2);
}

void spawn_fx_bubble_spout_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 26, fx_bubble_spout_medium, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, 0,
                      gFxBubbleSpoutMediumStart, 2);
}

void spawn_fx_bubble_spout_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 26, fx_bubble_spout_small, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, 0,
                      gFxBubbleSpoutSmallStart, 2);
}

void spawn_fx_heart_rise(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 31, fx_heart_rise, FX_SPRITE_HEART, 0, 0, 1, mirrored, 0, gFxHeartRiseStart,
                      2);
}

void spawn_fx_popple_bag_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 101, fx_popple_bag_bounce_away, FX_SPRITE_POPPLE_BAG, 0, 0, 1, mirrored,
                      mirrored, gFxClubBounceAwayStart, 6);
}

void spawn_fx_hammer_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 101, fx_hammer_bounce_away, FX_SPRITE_HAMMER, 0, 0, 1, mirrored, mirrored,
                      gFxHammerBounceAwayStart, 6);
}

void spawn_fx_gold_hammer_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 101, fx_gold_hammer_bounce_away, FX_SPRITE_GOLD_HAMMER, 0, 0, 1, mirrored,
                      mirrored, gFxGoldHammerBounceAwayStart, 6);
}

void spawn_fx_popple_sucked_in(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 21, fx_popple_sucked_in, FX_SPRITE_POPPLE_FLAT, 46, 0, 1, mirrored, mirrored,
                      gFxBeanieSuckedInStart, 6);
}

void spawn_fx_speck_ring5_converge(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 21, fx_speck_ring5_converge, FX_SPRITE_SPECK, 0, 0, 5, mirrored, mirrored,
                      gFxSpeckRing5ConvergeStart, 5);
}

void spawn_fx_fireball_fly_up_1(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_fireball_fly_up_1, FX_SPRITE_FIREBALL_1, 1, 0, 5, mirrored, mirrored,
                      gFxFireballFlyUp1Start, 2);
}

void spawn_fx_fireball_fly_up_2(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_fireball_fly_up_2, FX_SPRITE_FIREBALL_2, 1, 0, 5, mirrored, mirrored,
                      gFxFireballFlyUp2Start, 2);
}

void spawn_fx_purple_fireball_fly_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_purple_fireball_fly_up, FX_SPRITE_PURPLE_FIREBALL, 1, 0, 5, mirrored,
                      mirrored, gFxPurpleFireballFlyUpStart, 2);
}

void spawn_fx_red_oho_jee_bounce(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 61, fx_red_oho_jee_bounce, FX_SPRITE_RED_OHO_JEE, 8, 0, 1, mirrored, mirrored,
                      gFxRedOhoJeeBounceStart, 6);
}

void spawn_fx_blue_oho_jee_bounce(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 61, fx_blue_oho_jee_bounce, FX_SPRITE_BLUE_OHO_JEE, 8, 0, 1, mirrored,
                      mirrored, gFxBlueOhoJeeBounceStart, 6);
}

void spawn_fx_popple_knocked_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 41, fx_popple_knocked_up, FX_SPRITE_POPPLE, 1, 0, 1, mirrored, mirrored,
                      gFxBeanieKnockedUpStart, 5);
}

void spawn_fx_flame_drift_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 17, fx_flame_drift_shrink, FX_SPRITE_FLAME, 1, 0, 1, mirrored, 0,
                      gFxFlameDriftShrinkStart, 5);
}

void spawn_fx_dark_smoke_drift_right(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dark_smoke_drift_right, FX_SPRITE_DARK_SMOKE, 0, 0, 1, mirrored, 0,
                      gFxDarkSmokeDriftRightStart, 4);
}

void spawn_fx_smoke_pair_spread_far(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_pair_spread_far, FX_SPRITE_SMOKE, 0, 0, 2, mirrored, 0,
                      gFxSmokePairSpreadFarStart, 2);
}

void spawn_fx_dust_pair_spread_far(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_pair_spread_far, FX_SPRITE_DUST, 0, 0, 2, mirrored, 0,
                      gFxDustPairSpreadFarStart, 2);
}

void spawn_fx_flame_sink_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 20, fx_flame_sink_grow, FX_SPRITE_FLAME, 1, 0, 1, mirrored, 0,
                      gFxFlameSinkGrowStart, 5);
}

void spawn_fx_small_star_drift_spin(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 26, fx_small_star_drift_spin, FX_SPRITE_SMALL_STAR, 0, 0, 1, mirrored, 0,
                      gFxSmallStarDriftSpinStart, 7);
}

void spawn_fx_star_cluster_spin(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 69, fx_star_cluster_spin, FX_SPRITE_STAR_CLUSTER, 0, 0, 1, mirrored, mirrored,
                      gFxStarClusterSpinStart, 4);
}

void spawn_fx_big_star_circle6_spin_fast(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 25, fx_big_star_circle6_spin_fast, FX_SPRITE_BIG_STAR_2, 0, 0, 6, mirrored,
                      mirrored, gFxBigStarCircle6SpinFastStart, 4);
}

void spawn_fx_big_star_circle6_spin_slow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 34, fx_big_star_circle6_spin_slow, FX_SPRITE_BIG_STAR_2, 0, 0, 6, mirrored,
                      mirrored, gFxBigStarCircle6SpinSlowStart, 4);
}

void spawn_fx_brown_speck_ring5_converge(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 33, fx_brown_speck_ring5_converge, FX_SPRITE_BROWN_SPECK, 0, 0, 5, mirrored,
                      mirrored, gFxBrownSpeckRing5ConvergeStart, 5);
}

void spawn_fx_fire_burst_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 21, fx_fire_burst_grow, FX_SPRITE_FIRE_BURST, 0, 0, 1, mirrored, mirrored,
                      gFxFireBurstGrowStart, 2);
}

void spawn_fx_white_speck_ring5_spin_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 33, fx_white_speck_ring5_spin_up, FX_SPRITE_WHITE_SPECK, 0, 0, 5, mirrored,
                      mirrored, gFxWhiteSpeckRing5SpinUpStart, 5);
}

void spawn_fx_goomba_knocked_off(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 121, fx_goomba_knocked_off, FX_SPRITE_GOOMBA, 1, 0, 1, mirrored, mirrored,
                      gFxGoombaKnockedOffStart, 4);
}

void spawn_fx_spiny_knocked_off(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 121, fx_spiny_knocked_off, FX_SPRITE_SPINY, 1, 0, 1, mirrored, mirrored,
                      gFxSpinyKnockedOffStart, 4);
}

void spawn_fx_mace_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 101, fx_mace_bounce_away, FX_SPRITE_MACE, 0, 0, 1, mirrored, mirrored,
                      gFxMaceBounceAwayStart, 6);
}

void spawn_fx_sunburst_flat_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 9, fx_sunburst_flat_grow, FX_SPRITE_SUNBURST, 1, 0, 1, mirrored, mirrored,
                      gFxSunburstFlatGrowStart, 1);
}

void spawn_fx_light_ball_half_1(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_light_ball_half_1, FX_SPRITE_LIGHT_BALL_1, 0, 0, 1, mirrored, mirrored,
                      NULL, 0);
}

void spawn_fx_light_ball_half_2(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_light_ball_half_2, FX_SPRITE_LIGHT_BALL_2, 0, 0, 1, mirrored, mirrored,
                      NULL, 0);
}

void spawn_fx_light_ball_1(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_light_ball_1, FX_SPRITE_LIGHT_BALL_1, 0, 0, 1, mirrored, mirrored, NULL,
                      0);
}

void spawn_fx_light_ball_2(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_light_ball_2, FX_SPRITE_LIGHT_BALL_2, 0, 0, 1, mirrored, mirrored, NULL,
                      0);
}

void spawn_fx_light_ball_3(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_light_ball_3, FX_SPRITE_LIGHT_BALL_3, 0, 0, 1, mirrored, mirrored, NULL,
                      0);
}

void spawn_fx_crown_drop(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 34, fx_crown_drop, FX_SPRITE_CROWN, 0, 0, 1, mirrored, mirrored,
                      gFxCrownDropStart, 2);
}

void spawn_fx_crown_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 151, fx_crown_bounce_away, FX_SPRITE_CROWN, 0, 0, 1, mirrored, mirrored,
                      gFxCrownBounceAwayStart, 6);
}

void spawn_fx_smoke_circle6_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_smoke_circle6_spread, FX_SPRITE_SMOKE, 1, 0, 6, mirrored, 0,
                      gFxSmokeCircle6SpreadStart, 2);
}

void spawn_fx_big_star_circle6_spin(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 34, fx_big_star_circle6_spin, FX_SPRITE_RED_STAR, 0, 0, 6, mirrored, mirrored,
                      gFxBigStarCircle6SpinStart, 4);
}

void spawn_fx_blue_orb_charge(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 141, fx_blue_orb_charge, FX_SPRITE_BLUE_ORB, 1, 0, 1, mirrored, mirrored,
                      gFxBlueOrbChargeStart, 2);
}

void spawn_fx_dust_ring10_swirl(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_ring10_swirl, FX_SPRITE_DUST, 5, 0, 10, mirrored, 0,
                      gFxDustRing10SwirlStart, 3);
}

void spawn_fx_lilac_smoke_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_lilac_smoke_circle8_spread, FX_SPRITE_LILAC_SMOKE, 1, 0, 8, mirrored, 0,
                      gFxLilacSmokeCircle8SpreadStart, 2);
}

void spawn_fx_lilac_smoke_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_lilac_smoke_circle4_spread, FX_SPRITE_LILAC_SMOKE, 1, 0, 4, mirrored, 0,
                      gFxLilacSmokeCircle4SpreadStart, 2);
}

void spawn_fx_lilac_smoke_circle6_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_lilac_smoke_circle6_spread, FX_SPRITE_LILAC_SMOKE, 1, 0, 6, mirrored, 0,
                      gFxLilacSmokeCircle6SpreadStart, 2);
}

void spawn_fx_cross_flash_spin_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 32, fx_cross_flash_spin_shrink, FX_SPRITE_CROSS_FLASH, 0, 0, 1, mirrored,
                      mirrored, gFxCrossFlashSpinShrinkStart, 2);
}
