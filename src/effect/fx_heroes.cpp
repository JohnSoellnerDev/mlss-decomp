/* Effects 1 to 39: the stars and puffs of the heroes' attacks and jumps, and the functions that start
 * them. */

#include "global.h"
#include "effect/battle_effects.h"
#include "effect/fx_heroes.h"
#include "effect/point_model.h"
#include "struct/point_model.h"
#include "struct/sprite.h"

extern const u32 gFxPuffPairTinyStart[];
extern const u32 gFxPuffPairSmallStart[];
extern const u32 gFxPuffPairMediumStart[];
extern const u32 gFxPuffPairLargeStart[];
extern const u32 gFxStarTossShrinkStart[];
extern const u32 gFxStarTossShrinkFlipStart[];
extern const u32 gFxStarCircle4SpreadStart[];
extern const u32 gFxStarPairSpreadStart[];
extern const u32 gFxFlameWispStart[];
extern const u32 gFxStarForkStart[];
extern const u32 gFxStarForkFlipStart[];
extern const u32 gFxIceDropsStart[];
extern const u32 gFxPuffRing5SpreadStart[];
extern const u32 gFxStarHoop5Spin100Start[];
extern const u32 gFxStarHoop5Spin150Start[];
extern const u32 gFxStarHoop6Spin200Start[];
extern const u32 gFxStarSlide100Start[];
extern const u32 gFxStarSlide100FlipStart[];
extern const u32 gFxStarSlide150Start[];
extern const u32 gFxStarSlide150FlipStart[];
extern const u32 gFxStarSlide200Start[];
extern const u32 gFxStarSlide200FlipStart[];
extern const u32 gFxStarRiseShrinkStart[];
extern const u32 gFxPuffRing4Spin125Start[];
extern const u32 gFxPuffRing6SpinStart[];
extern const u32 gFxPuffShrink100Start[];
extern const u32 gFxPuffShrink125Start[];
extern const u32 gFxPuffShrink150Start[];
extern const u32 gFxPuffShrink175Start[];
extern const u32 gFxStarRing5Spin100Start[];
extern const u32 gFxStarRing5Spin175Start[];
extern const u32 gFxStarRing5Spin200Start[];
extern const u32 gFxPuffRing5Spin125Start[];
extern const u32 gFxPuffRing4Spin150Start[];
extern const u32 gFxPuffRing5Spin175Start[];
extern const u32 gFxPuffRing5TurnSmallStart[];
extern const u32 gFxPuffRing5TurnLargeStart[];
extern const u32 gFxPuffRing6TurnStart[];

static void fx_puff_pair_tiny(struct PointModel *obj)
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
        /* Reads the next point of the model. */
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[0] / 64) - gSineTable[0] / 64 * z) / 256;
        z = (z * (gCosineTable[0] / 64) + gSineTable[0] / 64 * oldY) / 256;

        y -= 0x400;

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

    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 3 / 4;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_puff_pair_small(struct PointModel *obj)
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
        y = (oldY * (gCosineTable[0] / 64) - gSineTable[0] / 64 * z) / 256;
        z = (z * (gCosineTable[0] / 64) + gSineTable[0] / 64 * oldY) / 256;

        y -= 0x400;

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
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_puff_pair_medium(struct PointModel *obj)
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
        y = (oldY * (gCosineTable[0] / 64) - gSineTable[0] / 64 * z) / 256;
        z = (z * (gCosineTable[0] / 64) + gSineTable[0] / 64 * oldY) / 256;

        y -= 0x400;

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
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_puff_pair_large(struct PointModel *obj)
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
        y = (oldY * (gCosineTable[0] / 64) - gSineTable[0] / 64 * z) / 256;
        z = (z * (gCosineTable[0] / 64) + gSineTable[0] / 64 * oldY) / 256;

        y -= 0x400;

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

static void fx_star_toss_shrink(struct PointModel *obj)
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

    /* Before the first point: finds the part count of the sprite's picture and its rows in the OAM list. */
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
    sprite->scaleX = 0x180 - age;
    sprite->scaleY = 0x180 - age;

    data = obj->data;
    *data++ = unused;
    *data = age;
}

static void fx_star_toss_shrink_flip(struct PointModel *obj)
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
    sprite->scaleX = 0x180 - age;
    sprite->scaleY = 0x180 - age;

    data = obj->data;
    *data++ = unused;
    *data = age;
}

static void fx_star_circle4_spread(struct PointModel *obj)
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
    zoomSpeed = (zoomSpeed * 3) / 4;
    age++;
    sprite->scaleX = 0x180 - age;
    sprite->scaleY = 0x180 - age;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = age;
}

static void fx_star_pair_spread(struct PointModel *obj)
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
        y = (oldY * (gCosineTable[0] / 64) - gSineTable[0] / 64 * z) / 256;
        z = (z * (gCosineTable[0] / 64) + gSineTable[0] / 64 * oldY) / 256;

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
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_flame_wisp(struct PointModel *obj)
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
    data = obj->data;
    *data = unused;
}

static void fx_star_fork(struct PointModel *obj)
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
    data = obj->data;
    *data = unused;
}

static void fx_star_fork_flip(struct PointModel *obj)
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
    data = obj->data;
    *data = unused;
}

static void fx_ice_drops(struct PointModel *obj)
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
    data = obj->data;
    *data = unused;
}

static void fx_puff_ring5_spread(struct PointModel *obj)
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

    for (i = 0; i < 5; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        x = x * zoom / 256;
        y = y * zoom / 256;
        z = z * zoom / 256;

        s32 oldY = y;
        y = (oldY * (gCosineTable[42] / 64) - gSineTable[42] / 64 * z) / 256;
        z = (z * (gCosineTable[42] / 64) + gSineTable[42] / 64 * oldY) / 256;

        y -= 0x400;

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
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_star_hoop5_spin_100(struct PointModel *obj)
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
    zoomSpeed = zoomSpeed * 4 / 5;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;
    sprite->rotation = (obj->mirrored ? -shrink : shrink) / 8 << 8;
    sprite->scaleX = 0x100 - shrink;
    sprite->scaleY = 0x100 - shrink;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

static void fx_star_hoop5_spin_150(struct PointModel *obj)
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
    zoomSpeed = zoomSpeed * 4 / 5;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;
    sprite->rotation = (obj->mirrored ? -shrink : shrink) / 8 << 8;
    sprite->scaleX = 0x180 - shrink;
    sprite->scaleY = 0x180 - shrink;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

static void fx_star_hoop6_spin_200(struct PointModel *obj)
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

    for (i = 0; i < 6; i++)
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
    zoomSpeed = zoomSpeed * 5 / 6;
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

static void fx_star_slide_100(struct PointModel *obj)
{
    u32 *data = obj->data;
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
    sprite->scaleX = 0x100 - age;
    sprite->scaleY = 0x100 - age;

    data = obj->data;
    *data = age;
}

static void fx_star_slide_100_flip(struct PointModel *obj)
{
    u32 *data = obj->data;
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
    sprite->scaleX = 0x100 - age;
    sprite->scaleY = 0x100 - age;

    data = obj->data;
    *data = age;
}

static void fx_star_slide_150(struct PointModel *obj)
{
    u32 *data = obj->data;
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
    sprite->scaleX = 0x180 - age;
    sprite->scaleY = 0x180 - age;

    data = obj->data;
    *data = age;
}

static void fx_star_slide_150_flip(struct PointModel *obj)
{
    u32 *data = obj->data;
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
    sprite->scaleX = 0x180 - age;
    sprite->scaleY = 0x180 - age;

    data = obj->data;
    *data = age;
}

static void fx_star_slide_200(struct PointModel *obj)
{
    u32 *data = obj->data;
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
    sprite->scaleX = 0x200 - age;
    sprite->scaleY = 0x200 - age;

    data = obj->data;
    *data = age;
}

static void fx_star_slide_200_flip(struct PointModel *obj)
{
    u32 *data = obj->data;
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
    sprite->scaleX = 0x200 - age;
    sprite->scaleY = 0x200 - age;

    data = obj->data;
    *data = age;
}

static void fx_star_rise(struct PointModel *obj)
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

static void fx_star_rise_shrink(struct PointModel *obj)
{
    u32 *data = obj->data;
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
    sprite->scaleX = 0x180 - age;
    sprite->scaleY = 0x100 - age;
    data = obj->data;
    *data = age;
}

static void fx_puff_ring4_spin_125(struct PointModel *obj)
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
        y = (oldY * (gCosineTable[16] / 64) - gSineTable[16] / 64 * z) / 256;
        z = (z * (gCosineTable[16] / 64) + gSineTable[16] / 64 * oldY) / 256;

        s32 oldX = x;
        x = (oldX * (gCosineTable[48] / 64) - gSineTable[48] / 64 * y) / 256;
        y = (y * (gCosineTable[48] / 64) + gSineTable[48] / 64 * oldX) / 256;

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
    sprite->scaleX = 0x140 - shrink;
    sprite->scaleY = 0x140 - shrink;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

static void fx_puff_ring6_spin(struct PointModel *obj)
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
    spin += 3;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

static void fx_puff_shrink_100(struct PointModel *obj)
{
    u32 *data = obj->data;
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
    sprite->scaleX = 0x100 - age;
    sprite->scaleY = 0x100 - age;

    data = obj->data;
    *data = age;
}

static void fx_puff_shrink_125(struct PointModel *obj)
{
    u32 *data = obj->data;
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
    *data = age;
}

static void fx_puff_shrink_150(struct PointModel *obj)
{
    u32 *data = obj->data;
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
    sprite->scaleX = 0x180 - age;
    sprite->scaleY = 0x180 - age;

    data = obj->data;
    *data = age;
}

static void fx_puff_shrink_175(struct PointModel *obj)
{
    u32 *data = obj->data;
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
    sprite->scaleX = 0x1C0 - age;
    sprite->scaleY = 0x1C0 - age;

    data = obj->data;
    *data = age;
}

static void fx_star_ring5_spin_100(struct PointModel *obj)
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
        x = (oldX * (gCosineTable[36] / 64) - gSineTable[36] / 64 * y) / 256;
        y = (y * (gCosineTable[36] / 64) + gSineTable[36] / 64 * oldX) / 256;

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
    sprite->scaleX = 0x100 - shrink;
    sprite->scaleY = 0x100 - shrink;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

static void fx_star_ring5_spin_175(struct PointModel *obj)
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
        x = (oldX * (gCosineTable[36] / 64) - gSineTable[36] / 64 * y) / 256;
        y = (y * (gCosineTable[36] / 64) + gSineTable[36] / 64 * oldX) / 256;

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
    sprite->scaleX = 0x1C0 - shrink;
    sprite->scaleY = 0x1C0 - shrink;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

static void fx_star_ring5_spin_200(struct PointModel *obj)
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
        x = (oldX * (gCosineTable[36] / 64) - gSineTable[36] / 64 * y) / 256;
        y = (y * (gCosineTable[36] / 64) + gSineTable[36] / 64 * oldX) / 256;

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

static void fx_puff_ring5_spin_125(struct PointModel *obj)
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
    zoomSpeed = zoomSpeed * 1 / 2;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;
    sprite->rotation = (obj->mirrored ? -shrink : shrink) / 8 << 8;
    sprite->scaleX = 0x140 - shrink;
    sprite->scaleY = 0x140 - shrink;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

static void fx_puff_ring4_spin_150(struct PointModel *obj)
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
    sprite->scaleX = 0x180 - shrink;
    sprite->scaleY = 0x180 - shrink;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

static void fx_puff_ring5_spin_175(struct PointModel *obj)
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
    sprite->scaleX = 0x1C0 - shrink;
    sprite->scaleY = 0x1C0 - shrink;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

static void fx_puff_ring5_turn_small(struct PointModel *obj)
{
    /* A ring that turns slowly as it spreads. */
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
    zoomSpeed = (zoomSpeed * 3) / 4;
    spin += 2;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

static void fx_puff_ring5_turn_large(struct PointModel *obj)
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
    zoomSpeed = (zoomSpeed * 3) / 4;
    spin += 2;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

static void fx_puff_ring6_turn(struct PointModel *obj)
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
    zoomSpeed = (zoomSpeed * 3) / 4;
    spin += 2;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

void spawn_fx_puff_pair_tiny(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_pair_tiny, FX_SPRITE_PUFF, 0, 0, 2, mirrored, mirrored,
                      gFxPuffPairTinyStart, 2);
}

void spawn_fx_puff_pair_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_pair_small, FX_SPRITE_PUFF, 1, 0, 2, mirrored, mirrored,
                      gFxPuffPairSmallStart, 2);
}

void spawn_fx_puff_pair_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_pair_medium, FX_SPRITE_PUFF, 2, 0, 2, mirrored, mirrored,
                      gFxPuffPairMediumStart, 2);
}

void spawn_fx_puff_pair_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_pair_large, FX_SPRITE_PUFF, 3, 0, 2, mirrored, mirrored,
                      gFxPuffPairLargeStart, 2);
}

void spawn_fx_star_toss_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_toss_shrink, FX_SPRITE_STAR, 0, 0, 1, mirrored, 0,
                      gFxStarTossShrinkStart, 2);
}

void spawn_fx_star_toss_shrink_flip(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_toss_shrink_flip, FX_SPRITE_STAR, 0, 0, 1, mirrored, mirrored,
                      gFxStarTossShrinkFlipStart, 2);
}

void spawn_fx_star_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_circle4_spread, FX_SPRITE_STAR, 10, 0, 4, mirrored, mirrored,
                      gFxStarCircle4SpreadStart, 3);
}

void spawn_fx_star_pair_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_pair_spread, FX_SPRITE_STAR_RISE, 12, 0, 2, mirrored, mirrored,
                      gFxStarPairSpreadStart, 2);
}

void spawn_fx_flame_wisp(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_flame_wisp, FX_SPRITE_FLAME_WISP, 0, 0, 1, mirrored, mirrored,
                      gFxFlameWispStart, 1);
}

void spawn_fx_star_fork(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_fork, FX_SPRITE_STAR_SMEAR, 2, 0, 1, mirrored, 0, gFxStarForkStart,
                      1);
}

void spawn_fx_star_fork_flip(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_fork_flip, FX_SPRITE_STAR_SMEAR, 2, 0, 1, mirrored, mirrored,
                      gFxStarForkFlipStart, 1);
}

void spawn_fx_ice_drops(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_ice_drops, FX_SPRITE_ICE, 1, 0, 1, mirrored, mirrored, gFxIceDropsStart,
                      1);
}

void spawn_fx_puff_ring5_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_ring5_spread, FX_SPRITE_PUFF, 2, 0, 5, mirrored, mirrored,
                      gFxPuffRing5SpreadStart, 2);
}

void spawn_fx_star_hoop5_spin_100(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 25, fx_star_hoop5_spin_100, FX_SPRITE_STAR, 7, 0, 5, mirrored, mirrored,
                      gFxStarHoop5Spin100Start, 5);
}

void spawn_fx_star_hoop5_spin_150(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 31, fx_star_hoop5_spin_150, FX_SPRITE_STAR, 7, 0, 5, mirrored, mirrored,
                      gFxStarHoop5Spin150Start, 5);
}

void spawn_fx_star_hoop6_spin_200(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 29, fx_star_hoop6_spin_200, FX_SPRITE_STAR, 7, 0, 6, mirrored, mirrored,
                      gFxStarHoop6Spin200Start, 5);
}

void spawn_fx_star_slide_100(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_slide_100, FX_SPRITE_STAR_SMEAR, 1, 0, 1, mirrored, 0,
                      gFxStarSlide100Start, 1);
}

void spawn_fx_star_slide_100_flip(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_slide_100_flip, FX_SPRITE_STAR_SMEAR, 1, 0, 1, mirrored, mirrored,
                      gFxStarSlide100FlipStart, 1);
}

void spawn_fx_star_slide_150(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_slide_150, FX_SPRITE_STAR_SMEAR, 1, 0, 1, mirrored, 0,
                      gFxStarSlide150Start, 1);
}

void spawn_fx_star_slide_150_flip(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_slide_150_flip, FX_SPRITE_STAR_SMEAR, 1, 0, 1, mirrored, mirrored,
                      gFxStarSlide150FlipStart, 1);
}

void spawn_fx_star_slide_200(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_slide_200, FX_SPRITE_STAR_LARGE, 1, 0, 1, mirrored, 0,
                      gFxStarSlide200Start, 1);
}

void spawn_fx_star_slide_200_flip(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_slide_200_flip, FX_SPRITE_STAR_SMEAR, 1, 0, 1, mirrored, mirrored,
                      gFxStarSlide200FlipStart, 1);
}

void spawn_fx_star_rise(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_rise, FX_SPRITE_STAR_RISE, 9, 0, 1, mirrored, mirrored, NULL, 0);
}

void spawn_fx_star_rise_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_rise_shrink, FX_SPRITE_STAR, 9, 0, 1, mirrored, mirrored,
                      gFxStarRiseShrinkStart, 1);
}

void spawn_fx_puff_ring4_spin_125(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_ring4_spin_125, FX_SPRITE_PUFF, 2, 0, 4, mirrored, mirrored,
                      gFxPuffRing4Spin125Start, 5);
}

void spawn_fx_puff_ring6_spin(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_ring6_spin, FX_SPRITE_PUFF, 5, 0, 6, mirrored, mirrored,
                      gFxPuffRing6SpinStart, 3);
}

void spawn_fx_puff_shrink_100(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_shrink_100, FX_SPRITE_PUFF, 0, 0, 1, mirrored, mirrored,
                      gFxPuffShrink100Start, 1);
}

void spawn_fx_puff_shrink_125(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_shrink_125, FX_SPRITE_PUFF, 0, 0, 1, mirrored, mirrored,
                      gFxPuffShrink125Start, 1);
}

void spawn_fx_puff_shrink_150(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_shrink_150, FX_SPRITE_PUFF, 0, 0, 1, mirrored, mirrored,
                      gFxPuffShrink150Start, 1);
}

void spawn_fx_puff_shrink_175(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_shrink_175, FX_SPRITE_PUFF, 0, 0, 1, mirrored, mirrored,
                      gFxPuffShrink175Start, 1);
}

void spawn_fx_star_ring5_spin_100(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_ring5_spin_100, FX_SPRITE_STAR, 2, 0, 5, mirrored, mirrored,
                      gFxStarRing5Spin100Start, 5);
}

void spawn_fx_star_ring5_spin_175(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_ring5_spin_175, FX_SPRITE_STAR, 7, 0, 5, mirrored, mirrored,
                      gFxStarRing5Spin175Start, 5);
}

void spawn_fx_star_ring5_spin_200(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_ring5_spin_200, FX_SPRITE_STAR, 7, 0, 5, mirrored, mirrored,
                      gFxStarRing5Spin200Start, 5);
}

void spawn_fx_puff_ring5_spin_125(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_ring5_spin_125, FX_SPRITE_PUFF, 1, 0, 5, mirrored, mirrored,
                      gFxPuffRing5Spin125Start, 5);
}

void spawn_fx_puff_ring4_spin_150(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_ring4_spin_150, FX_SPRITE_PUFF, 1, 0, 4, mirrored, mirrored,
                      gFxPuffRing4Spin150Start, 5);
}

void spawn_fx_puff_ring5_spin_175(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_ring5_spin_175, FX_SPRITE_PUFF, 1, 0, 5, mirrored, mirrored,
                      gFxPuffRing5Spin175Start, 5);
}

void spawn_fx_puff_ring5_turn_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_ring5_turn_small, FX_SPRITE_PUFF, 1, 0, 5, mirrored, mirrored,
                      gFxPuffRing5TurnSmallStart, 3);
}

void spawn_fx_puff_ring5_turn_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_ring5_turn_large, FX_SPRITE_PUFF, 2, 0, 5, mirrored, mirrored,
                      gFxPuffRing5TurnLargeStart, 3);
}

void spawn_fx_puff_ring6_turn(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_ring6_turn, FX_SPRITE_PUFF, 3, 0, 6, mirrored, mirrored,
                      gFxPuffRing6TurnStart, 3);
}
