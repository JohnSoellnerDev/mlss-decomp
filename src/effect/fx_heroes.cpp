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

/* ==========================================================================
 * Puffs and stars of the jumps
 * ========================================================================== */

static void fx_puff_pair_tiny(PointModel *obj)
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
        /* Reads the next point of the model. */
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 0);
        y -= 0x400;

        /* Moves a point to the object, mirrored when the object faces left, and from there to the screen. */
        MODEL_PLACE(x, y, z, obj);

        /* Draws the sprite at a point on the screen. The first one uses the rows of the sprite itself, the
         * others take the next free ones of the OAM list. */
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    /* Keeps the OAM rows that the points have taken. */
    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 3 / 4;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Two small puffs spread apart from the middle and sit a little higher than the point. */
static void fx_puff_pair_small(PointModel *obj)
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
        MODEL_ROTATE(y, z, 0);

        /* the puffs sit four pixels higher */
        y -= 0x400;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down quickly */
    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 3 / 4;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Two medium puffs spread apart from the middle and sit a little higher than the point. */
static void fx_puff_pair_medium(PointModel *obj)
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
        MODEL_ROTATE(y, z, 0);

        /* the puffs sit four pixels higher */
        y -= 0x400;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down quickly */
    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 3 / 4;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Two large puffs spread apart from the middle and sit a little higher than the point. */
static void fx_puff_pair_large(PointModel *obj)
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
        MODEL_ROTATE(y, z, 0);

        /* the puffs sit four pixels higher */
        y -= 0x400;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down each frame */
    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 4 / 5;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_star_toss_shrink(PointModel *obj)
{
    u32 *data = obj->data;
    s32 unused = *data++;
    s32 age = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    /* Before the first point: finds the part count of the sprite's picture and its rows in the OAM list. */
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

    age++;
    sprite->scaleX = 0x180 - age;
    sprite->scaleY = 0x180 - age;

    data = obj->data;
    *data++ = unused;
    *data = age;
}

/* A star, flipped sideways, starts at 150 percent and shrinks one step a frame. */
static void fx_star_toss_shrink_flip(PointModel *obj)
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
    sprite->scaleX = 0x180 - age;
    sprite->scaleY = 0x180 - age;

    data = obj->data;
    *data++ = unused;
    *data = age;
}

/* Four stars in a ring spread out from the middle, and each shrinks from 150 percent. */
static void fx_star_circle4_spread(PointModel *obj)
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

    /* the spread slows down quickly */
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

/* Two stars spread apart from the middle and slow down. */
static void fx_star_pair_spread(PointModel *obj)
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
        MODEL_ROTATE(y, z, 0);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down quickly */
    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 3 / 4;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

static void fx_flame_wisp(PointModel *obj)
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

    data = obj->data;
    *data = unused;
}

static void fx_star_fork(PointModel *obj)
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

    data = obj->data;
    *data = unused;
}

static void fx_star_fork_flip(PointModel *obj)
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

    data = obj->data;
    *data = unused;
}

/* ==========================================================================
 * Stars and puffs around a bro
 * ========================================================================== */

static void fx_ice_drops(PointModel *obj)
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

    data = obj->data;
    *data = unused;
}

/* Five puffs in a ring spread out from the middle and sit a little higher than the point. */
static void fx_puff_ring5_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 5; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 42);

        /* the puffs sit four pixels higher */
        y -= 0x400;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down quickly */
    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 3 / 4;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Five stars in a hoop spread out and spin, and the hoop shrinks from 100 percent, faster and faster. */
static void fx_star_hoop5_spin_100(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 spin = *data++;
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
        MODEL_ROTATE(y, z, 48);
        MODEL_ROTATE(z, x, 82);
        MODEL_ROTATE(x, y, spin);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 4 / 5;

    /* the shrink speeds up: each frame the step grows by one more */
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;

    /* the sprite turns more each frame, the other way when it faces left */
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

/* Five stars in a hoop spread out and spin, and the hoop shrinks from 150 percent, faster and faster. */
static void fx_star_hoop5_spin_150(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 spin = *data++;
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
        MODEL_ROTATE(y, z, 48);
        MODEL_ROTATE(z, x, 82);
        MODEL_ROTATE(x, y, spin);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 4 / 5;

    /* the shrink speeds up: each frame the step grows by one more */
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;

    /* the sprite turns more each frame, the other way when it faces left */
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

/* Six stars in a hoop spread out and spin, and the hoop shrinks from 200 percent, faster and faster. */
static void fx_star_hoop6_spin_200(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 spin = *data++;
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
        MODEL_ROTATE(y, z, 48);
        MODEL_ROTATE(z, x, 82);
        MODEL_ROTATE(x, y, spin);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 5 / 6;

    /* the shrink speeds up: each frame the step grows by one more */
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;

    /* the sprite turns more each frame, the other way when it faces left */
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

/* ==========================================================================
 * Stars that slide along the ground
 * ========================================================================== */

/* A star slides along the ground and shrinks from 100 percent, one step a frame. */
static void fx_star_slide_100(PointModel *obj)
{
    u32 *data = obj->data;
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
    sprite->scaleX = 0x100 - age;
    sprite->scaleY = 0x100 - age;

    data = obj->data;
    *data = age;
}

/* The same star as fx_star_slide_100, with its sprite flipped sideways. */
static void fx_star_slide_100_flip(PointModel *obj)
{
    u32 *data = obj->data;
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
    sprite->scaleX = 0x100 - age;
    sprite->scaleY = 0x100 - age;

    data = obj->data;
    *data = age;
}

/* A star slides along the ground and shrinks from 150 percent, one step a frame. */
static void fx_star_slide_150(PointModel *obj)
{
    u32 *data = obj->data;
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
    sprite->scaleX = 0x180 - age;
    sprite->scaleY = 0x180 - age;

    data = obj->data;
    *data = age;
}

/* The same star as fx_star_slide_150, with its sprite flipped sideways. */
static void fx_star_slide_150_flip(PointModel *obj)
{
    u32 *data = obj->data;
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
    sprite->scaleX = 0x180 - age;
    sprite->scaleY = 0x180 - age;

    data = obj->data;
    *data = age;
}

/* A star slides along the ground and shrinks from 200 percent, one step a frame. */
static void fx_star_slide_200(PointModel *obj)
{
    u32 *data = obj->data;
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
    sprite->scaleX = 0x200 - age;
    sprite->scaleY = 0x200 - age;

    data = obj->data;
    *data = age;
}

/* The same star as fx_star_slide_200, with its sprite flipped sideways. */
static void fx_star_slide_200_flip(PointModel *obj)
{
    u32 *data = obj->data;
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
    sprite->scaleX = 0x200 - age;
    sprite->scaleY = 0x200 - age;

    data = obj->data;
    *data = age;
}

/* ==========================================================================
 * Rising stars and turning puffs
 * ========================================================================== */

static void fx_star_rise(PointModel *obj)
{
    u32 *data = obj->data;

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
}

/* A star that is wider than it is tall starts at 150 percent wide and 100 percent tall and shrinks. */
static void fx_star_rise_shrink(PointModel *obj)
{
    u32 *data = obj->data;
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

    /* the width and the height drop by the same step each frame */
    age++;
    sprite->scaleX = 0x180 - age;
    sprite->scaleY = 0x100 - age;

    data = obj->data;
    *data = age;
}

/* Four puffs in a ring spread out and spin, and shrink from 125 percent, faster and faster. */
static void fx_puff_ring4_spin_125(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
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
        MODEL_ROTATE(y, z, 16);
        MODEL_ROTATE(x, y, 48);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 3 / 4;

    /* the shrink speeds up: each frame the step grows by one more */
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;

    /* the sprite turns more each frame, the other way when it faces left */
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

/* Six puffs in a ring spread out from the middle and keep turning. */
static void fx_puff_ring6_spin(PointModel *obj)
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

    for (s32 i = 0; i < 6; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the spread slows down quickly */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 3) / 4;
    spin += 3;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* ==========================================================================
 * Single puffs
 * ========================================================================== */

/* A puff shrinks from 100 percent size, one step a frame. */
static void fx_puff_shrink_100(PointModel *obj)
{
    u32 *data = obj->data;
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
    sprite->scaleX = 0x100 - age;
    sprite->scaleY = 0x100 - age;

    data = obj->data;
    *data = age;
}

/* A puff shrinks from 125 percent size, one step a frame. */
static void fx_puff_shrink_125(PointModel *obj)
{
    u32 *data = obj->data;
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
    *data = age;
}

/* A puff shrinks from 150 percent size, one step a frame. */
static void fx_puff_shrink_150(PointModel *obj)
{
    u32 *data = obj->data;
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
    sprite->scaleX = 0x180 - age;
    sprite->scaleY = 0x180 - age;

    data = obj->data;
    *data = age;
}

/* A puff shrinks from 175 percent size, one step a frame. */
static void fx_puff_shrink_175(PointModel *obj)
{
    u32 *data = obj->data;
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
    sprite->scaleX = 0x1C0 - age;
    sprite->scaleY = 0x1C0 - age;

    data = obj->data;
    *data = age;
}

/* ==========================================================================
 * Rings of stars and puffs
 * ========================================================================== */

/* Five stars in a ring spread out and spin, and shrink from 100 percent, faster and faster. */
static void fx_star_ring5_spin_100(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 spin = *data++;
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
        MODEL_ROTATE(y, z, 16);
        MODEL_ROTATE(x, y, 36);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 3 / 4;

    /* the shrink speeds up: each frame the step grows by one more */
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;

    /* the sprite turns more each frame, the other way when it faces left */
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

/* Five stars in a ring spread out and spin, and shrink from 175 percent, faster and faster. */
static void fx_star_ring5_spin_175(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 spin = *data++;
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
        MODEL_ROTATE(y, z, 16);
        MODEL_ROTATE(x, y, 36);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 3 / 4;

    /* the shrink speeds up: each frame the step grows by one more */
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;

    /* the sprite turns more each frame, the other way when it faces left */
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

/* Five stars in a ring spread out and spin, and shrink from 200 percent, faster and faster. */
static void fx_star_ring5_spin_200(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 spin = *data++;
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
        MODEL_ROTATE(y, z, 16);
        MODEL_ROTATE(x, y, 36);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 4 / 5;

    /* the shrink speeds up: each frame the step grows by one more */
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;

    /* the sprite turns more each frame, the other way when it faces left */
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

/* Five puffs in a ring spread out fast and spin, and shrink from 125 percent, faster and faster. */
static void fx_puff_ring5_spin_125(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 spin = *data++;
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
        MODEL_ROTATE(y, z, 16);
        MODEL_ROTATE(x, y, 32);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed /= 2;

    /* the shrink speeds up: each frame the step grows by one more */
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;

    /* the sprite turns more each frame, the other way when it faces left */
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

/* Four puffs in a ring spread out and spin, and shrink from 150 percent, faster and faster. */
static void fx_puff_ring4_spin_150(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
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
        MODEL_ROTATE(y, z, 16);
        MODEL_ROTATE(x, y, 32);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 3 / 4;

    /* the shrink speeds up: each frame the step grows by one more */
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;

    /* the sprite turns more each frame, the other way when it faces left */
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

/* Five puffs in a ring spread out and spin, and shrink from 175 percent, faster and faster. */
static void fx_puff_ring5_spin_175(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 spin = *data++;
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
        MODEL_ROTATE(y, z, 16);
        MODEL_ROTATE(x, y, 32);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 3 / 4;

    /* the shrink speeds up: each frame the step grows by one more */
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;

    /* the sprite turns more each frame, the other way when it faces left */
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

/* A ring that turns slowly as it spreads. */
static void fx_puff_ring5_turn_small(PointModel *obj)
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

    for (s32 i = 0; i < 5; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 32);
        y -= 8 * ONE_PIXEL;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 3) / 4;
    spin += 2;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* Five large puffs in a ring spread out and turn slowly, sitting eight pixels higher. */
static void fx_puff_ring5_turn_large(PointModel *obj)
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

    for (s32 i = 0; i < 5; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 32);

        /* the puffs sit eight pixels higher */
        y -= 8 * ONE_PIXEL;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 3) / 4;

    /* the ring turns by the same amount each frame */
    spin += 2;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* Six puffs in a ring spread out and turn slowly, sitting eight pixels higher. */
static void fx_puff_ring6_turn(PointModel *obj)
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

    for (s32 i = 0; i < 6; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 32);

        /* the puffs sit eight pixels higher */
        y -= 8 * ONE_PIXEL;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 3) / 4;

    /* the ring turns by the same amount each frame */
    spin += 2;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* ==========================================================================
 * The functions that start them
 * ========================================================================== */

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
