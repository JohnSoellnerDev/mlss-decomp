/* Effects 40 to 216: hits, smoke and dust, rocks, orbs, flames, coins, leaves, bubbles and what enemies lose
 * when they are hit, and the functions that start them.
 *
 * Each effect is a PointModel: up to 10 points, each drawn with the same sprite. A step function reads the
 * state and the points from obj->data, draws the points with the MODEL_* macros and writes the state back.
 * effect/point_model.h explains the coordinates (8.8 pixels, y down), the angles (256 is a full turn) and the
 * order of the steps. A few rings and puffs (fx_orb_ring4_rise) are placed without MODEL_PLACE and never
 * mirrored.
 *
 * The words of the state:
 *   zoom, zoomSpeed       how far the points are from the middle, and how fast they spread
 *   size, growth          the size of the sprite, Q8(1.0) is its own, and how fast it grows
 *   shrink, shrinkSpeed   taken off the size of the sprite
 *   spin, spinSpeed       the angle by which the model has turned
 *   offsetX, speedX       how far the whole model has moved to the right
 *   offsetY, speedY       the same downward: what flies in an arc gets faster here each frame
 *   rebound               speedY after the next bounce off the ground, in whole pixels; each one is weaker
 *   turn, turnSpeed       the angle of the sprite itself
 *   age                   frames since the start */

#include "global.h"
#include "effect/battle_effects.h"
#include "effect/fx_enemies.h"
#include "effect/fx_heroes.h"
#include "effect/point_model.h"
#include "struct/obj_list_head.h"
#include "struct/point_model.h"
#include "struct/sprite.h"

/* ==========================================================================
 * Star rings
 * ========================================================================== */

static void fx_white_disc_grow(PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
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

    size += 64;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data = size;
}

/* Five big stars spread out from the middle and turn, while the sprite shrinks and turns. */
static void fx_big_star_ring5_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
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
        MODEL_ROTATE(z, x, 38);
        MODEL_ROTATE(y, z, 32);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the stars spread out, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 4) / 5;
    shrink += shrinkSpeed;

    shrinkSpeed++;
    sprite->rotation = (obj->mirrored ? -shrink : shrink) / 8 << 8;
    sprite->scaleX = Q8(1.0) - shrink;
    sprite->scaleY = Q8(1.0) - shrink;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = shrink;
    *data = shrinkSpeed;
}

/* Five small stars spin and spread out from the middle; the sprite shrinks and turns. */
static void fx_small_star_ring5_spin(PointModel *obj)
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
        MODEL_ROTATE(y, z, 32);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the stars spread out, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 3) / 4;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;

    sprite->rotation = (obj->mirrored ? -shrink : shrink) / 8 << 8;
    sprite->scaleX = Q8(2.0) - shrink;
    sprite->scaleY = Q8(2.0) - shrink;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

/* Six small stars spin and spread out a short way; after ten frames the sprite shrinks. */
static void fx_small_star_ring6_spin_near(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 size = *data++;
    s32 spin = *data++;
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
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 32);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the stars spread out, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 4 / 5;
    spin += 6;
    sprite->scaleX = size;
    sprite->scaleY = size;

    age++;

    /* after ten frames: the sprite gets smaller each frame */
    if (age > 10)
    {
        size -= Q8(0.125);
    }

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = size;
    *data++ = spin;
    *data = age;
}

/* Six small stars spin and spread out a middle distance; after ten frames the sprite shrinks. */
static void fx_small_star_ring6_spin_mid(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 size = *data++;
    s32 spin = *data++;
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
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 32);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the stars spread out, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 7 / 8;
    spin += 6;
    sprite->scaleX = size;
    sprite->scaleY = size;

    age++;

    /* after ten frames: the sprite gets smaller each frame */
    if (age > 10)
    {
        size -= Q8(0.125);
    }

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = size;
    *data++ = spin;
    *data = age;
}

/* Six small stars spin and spread out a long way; after ten frames the sprite shrinks. */
static void fx_small_star_ring6_spin_far(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 size = *data++;
    s32 spin = *data++;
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
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 32);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the stars spread out, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 10 / 11;
    spin += 6;
    sprite->scaleX = size;
    sprite->scaleY = size;

    age++;

    /* after ten frames: the sprite gets smaller each frame */
    if (age > 10)
    {
        size -= Q8(0.125);
    }

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = size;
    *data++ = spin;
    *data = age;
}

/* Six small stars spin and spread out furthest; after twenty frames the sprite shrinks. */
static void fx_small_star_ring6_spin_farthest(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 size = *data++;
    s32 spin = *data++;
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
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 32);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the stars spread out, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 16 / 17;
    spin += 3;
    sprite->scaleX = size;
    sprite->scaleY = size;

    age++;

    /* after twenty frames: the sprite gets smaller each frame */
    if (age > 20)
    {
        size -= Q8(0.125);
    }

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = size;
    *data++ = spin;
    *data = age;
}

/* ==========================================================================
 * Rocks and orbs
 * ========================================================================== */

/* Six purple rocks spread out and fall, speeding up; the sprite shrinks. */
static void fx_purple_rock_spray6(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
        MODEL_ROTATE(y, z, 12);
        x += offsetX;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += 0x200;

    /* the rocks fall, each frame faster */
    offsetY += speedY;
    speedY += Q8(0.375);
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

/* Ten purple rocks spread out and fall, speeding up; the sprite shrinks. */
static void fx_purple_rock_spray10(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 10; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += 0x400;

    /* the rocks fall, each frame faster */
    offsetY += speedY;
    speedY += Q8(0.375);
    shrink += shrinkSpeed;

    shrinkSpeed++;
    sprite->scaleX = Q8(1.25) - shrink;
    sprite->scaleY = Q8(1.25) - shrink;

    data = obj->data;
    *data++ = zoom;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data++ = offsetY;
    *data = speedY;
}

/* Four rocks bounce away and roll, more slowly after each bounce. */
static void fx_rock_ring4_bounce_high(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
    s32 turn = *data++;
    s32 turnSpeed = *data++;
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
        MODEL_ROTATE(z, x, 40);
        MODEL_ROTATE(y, z, 16);
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    offsetY += speedY;
    speedY += Q8(0.375);

    if (offsetY > 0)
    {
        zoomSpeed /= 2;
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

/* Four rocks in a ring fall and bounce on the ground; the sprite turns, more slowly after each bounce. */
static void fx_rock_ring4_bounce_low(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
    s32 turn = *data++;
    s32 turnSpeed = *data++;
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
        MODEL_ROTATE(z, x, 40);
        MODEL_ROTATE(y, z, 16);
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    offsetY += speedY;
    speedY += Q8(0.375);

    /* on the ground: it bounces, each time lower */
    if (offsetY > 0)
    {
        zoomSpeed /= 2;
        offsetY = 0;
        rebound += 2;
        if (rebound > 0)
            rebound = 0;
        speedY = rebound << 8;

        /* each bounce the turn slows down */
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

/* Four orbs in a ring spin and rise. */
static void fx_orb_ring4_rise(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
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
        x *= 24;
        y *= 24;
        z *= 24;

        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);

        y += offsetY;
        x = obj->x + x / 256;
        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the ring rises 4 pixels each frame */
    offsetY -= 4 * ONE_PIXEL;
    spin += 11;

    data = obj->data;
    *data++ = offsetY;
    *data = spin;
}

/* Four orbs in a ring spin in place, at the same height. */
static void fx_orb_ring4_turn(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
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
        x *= 24;
        y *= 24;
        z *= 24;

        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);

        /* the ring stays at the same height */
        y += offsetY;
        x = obj->x + x / 256;
        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    spin += 11;

    data = obj->data;
    *data++ = offsetY;
    *data = spin;
}

/* Four orbs in a ring spin and sink down to the right. */
static void fx_orb_ring4_sink_right(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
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
        x *= 24;
        y *= 24;
        z *= 24;

        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);

        x += offsetX;
        y += offsetY;
        x = obj->x + x / 256;
        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the ring turns, and moves 3 pixels right and down each frame */
    spin += 11;
    offsetX += 3 * ONE_PIXEL;
    offsetY += 3 * ONE_PIXEL;

    data = obj->data;
    *data++ = offsetX;
    *data++ = offsetY;
    *data = spin;
}

/* Four orbs in a ring spin and rise to the left. */
static void fx_orb_ring4_rise_left(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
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
        x *= 24;
        y *= 24;
        z *= 24;

        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);

        x += offsetX;
        y += offsetY;
        x = obj->x + x / 256;
        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the ring turns, and moves 3 pixels left and up each frame */
    spin += 11;
    offsetX -= 3 * ONE_PIXEL;
    offsetY -= 3 * ONE_PIXEL;

    data = obj->data;
    *data++ = offsetX;
    *data++ = offsetY;
    *data = spin;
}

/* ==========================================================================
 * Smoke, dust and specks
 * ========================================================================== */

/* Eight large smoke puffs in a hoop spread out and drift to the left at a steady speed. */
static void fx_smoke_hoop8_drift_large(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 offsetX = *data++;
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
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(z, x, 82);
        x += offsetX;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the hoop spreads, more slowly each frame */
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

/* Eight medium smoke puffs in a hoop spread out and drift to the left at a steady speed. */
static void fx_smoke_hoop8_drift_medium(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 offsetX = *data++;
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
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(z, x, 82);
        x += offsetX;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the hoop spreads, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;
    offsetX -= 128;
    sprite->scaleX = Q8(1.25);
    sprite->scaleY = Q8(1.25);

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = offsetX;
}

/* Eight smoke puffs in a hoop spread out and drift to the left; the sprite keeps its size. */
static void fx_smoke_hoop8_drift_small(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 offsetX = *data++;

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
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(z, x, 82);
        x += offsetX;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the hoop spreads, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;
    offsetX -= 128;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = offsetX;
}

static void fx_dust_hold(PointModel *obj)
{
    u32 *data = obj->data;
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

    sprite->scaleX = 352;
    sprite->scaleY = 352;
}

/* A hoop of dust; its sideways offset is counted but not used. */
static void fx_dust_hoop8_spread_fast(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 offsetX = *data++;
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
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(z, x, 82);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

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

/* Eight dust puffs in a hoop spread out and stop; the sprite keeps its size. */
static void fx_dust_hoop8_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 offsetX = *data++;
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
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(z, x, 82);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the hoop spreads, more slowly each frame */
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

/* Five specks spread out in a spray and fall, speeding up. */
static void fx_speck_spray5(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;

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
        MODEL_ROTATE(y, z, 12);
        x += offsetX;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += 0x400;

    /* the specks fall, each frame faster */
    offsetY += speedY;
    speedY += Q8(0.375);

    data = obj->data;
    *data++ = zoom;
    *data++ = offsetX;
    *data++ = offsetY;
    *data = speedY;
}

/* Five hot rocks spread out in a spray and fall, speeding up; the sprite shrinks. */
static void fx_hot_rock_spray5(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
        MODEL_ROTATE(y, z, 12);
        x = offsetX + x;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += 0x400;

    /* the rocks fall, each frame faster */
    offsetY += speedY;
    speedY += Q8(0.375);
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

/* A hoop of eight pieces spreads. */
static void fx_speck_hoop8_spread_short(PointModel *obj)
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
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(z, x, 96);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 9) / 10;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Eight specks in a hoop spread out and stop, more slowly each time. */
static void fx_speck_hoop8_spread_medium(PointModel *obj)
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
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(z, x, 96);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the hoop spreads, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 9) / 10;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Eight specks in a hoop spread out and stop, more slowly each time. */
static void fx_speck_hoop8_spread_long(PointModel *obj)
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
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(z, x, 96);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the hoop spreads, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 9) / 10;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Two smoke puffs spread apart and slow down. */
static void fx_smoke_pair_spread(PointModel *obj)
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
        MODEL_ROTATE(y, z, 12);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the puffs spread apart, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 4 / 5;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Two smoke puffs spread apart and slow down, at a smaller size. */
static void fx_smoke_pair_spread_small(PointModel *obj)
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

    for (s32 i = 0; i < 2; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the puffs spread apart, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 4 / 5;
    sprite->scaleX = Q8(0.75);
    sprite->scaleY = Q8(0.75);

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Two smoke puffs spread apart and slow down. */
static void fx_smoke_pair_spread_wide(PointModel *obj)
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
        MODEL_ROTATE(y, z, 12);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the puffs spread apart, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 4 / 5;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Two smoke puffs spread apart and slow down. */
static void fx_smoke_pair_spread_wider(PointModel *obj)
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
        MODEL_ROTATE(y, z, 12);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the puffs spread apart, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 4 / 5;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* ==========================================================================
 * Smoke high above the ground
 * ========================================================================== */

/* Eight smoke puffs in a circle, high above the ground, spread out and stop. */
static void fx_smoke_circle8_high_fast(PointModel *obj)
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

    for (s32 i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        y -= 12 * ONE_PIXEL;
        z -= 0x100;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the circle spreads, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    sprite->scaleX = Q8(2.0);
    sprite->scaleY = Q8(2.0);

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Eight dark smoke puffs in a circle, high above the ground, spread out and stop. */
static void fx_dark_smoke_circle8_high(PointModel *obj)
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

    for (s32 i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        y -= 12 * ONE_PIXEL;
        z -= 0x100;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the circle spreads, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    sprite->scaleX = Q8(2.0);
    sprite->scaleY = Q8(2.0);

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Eight smoke puffs in a circle, high above the ground, spread out and stop. */
static void fx_smoke_circle8_high(PointModel *obj)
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

    for (s32 i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        y -= 12 * ONE_PIXEL;
        z -= 0x100;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the circle spreads, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    sprite->scaleX = Q8(2.0);
    sprite->scaleY = Q8(2.0);

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Eight smoke puffs in a circle, high above the ground, spread out and stop, at a smaller size. */
static void fx_smoke_circle8_high_small(PointModel *obj)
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

    for (s32 i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        y -= 12 * ONE_PIXEL;
        z -= 0x100;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the circle spreads, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    sprite->scaleX = 400;
    sprite->scaleY = 400;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Eight smoke puffs in a circle, high above the ground, spread out and stop, at a smaller size. */
static void fx_smoke_circle8_high_slow(PointModel *obj)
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

    for (s32 i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        y -= 12 * ONE_PIXEL;
        z -= 0x100;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the circle spreads, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    sprite->scaleX = Q8(1.5);
    sprite->scaleY = Q8(1.5);

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* 12 pixels above the object, 1 pixel behind it. */
static void fx_white_disc_flash(PointModel *obj)
{
    u32 *data = obj->data;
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
        y -= 12 * ONE_PIXEL;
        z -= 0x100;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    sprite->scaleX = Q8(1.5);
    sprite->scaleY = Q8(1.5);
}

/* ==========================================================================
 * Smoke and dust that drift
 * ========================================================================== */

/* At the same place as the flash. */
static void fx_sunburst_shrink(PointModel *obj)
{
    u32 *data = obj->data;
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
        y -= 12 * ONE_PIXEL;
        z -= 0x100;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the burst shrinks a little more each frame */
    size -= Q8(0.125);
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data = size;
}

/* The piece slides backwards by half a pixel a frame. */
static void fx_smoke_trail_small(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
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
        x += offsetX;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetX -= 128;
    sprite->scaleX = 160;
    sprite->scaleY = 160;

    data = obj->data;
    *data = offsetX;
}

/* One large smoke puff drifts to the left at a steady speed. */
static void fx_smoke_trail_large(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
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
        x += offsetX;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the puff moves half a pixel to the left each frame */
    offsetX -= 128;
    sprite->scaleX = 352;
    sprite->scaleY = 352;

    data = obj->data;
    *data = offsetX;
}

/* One dust puff drifts to the left at a steady speed. */
static void fx_dust_drift_left(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
        x += offsetX;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the puff goes on at the speed it started with */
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

/* One dust puff drifts to the right at a steady speed. */
static void fx_dust_drift_right(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
        x += offsetX;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the puff goes on at the speed it started with */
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

/* One smoke puff drifts to the left at a steady speed, and the sprite stays at a fixed size. */
static void fx_smoke_drift_left(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
        x += offsetX;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the puff goes on at the speed it started with */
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

/* One smoke puff drifts to the right at a steady speed. */
static void fx_smoke_drift_right(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
        x += offsetX;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the puff goes on at the speed it started with */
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

/* One dust puff slides to the left at a steady speed. */
static void fx_dust_slide_left(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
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
        x += offsetX;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the puff goes on at the speed it started with */
    offsetX += speedX;
    sprite->scaleX = 192;
    sprite->scaleY = 192;

    data = obj->data;
    *data++ = offsetX;
    *data = speedX;
}

static void fx_smoke_hold(PointModel *obj)
{
    u32 *data = obj->data;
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

    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data = size;
}

/* ==========================================================================
 * Rocks, specks and splinters
 * ========================================================================== */

/* Five hot rocks spread out in a spray and fall, speeding up; the sprite shrinks. */
static void fx_hot_rock_spray5_high(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
        MODEL_ROTATE(y, z, 12);
        x = offsetX + x;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += 0x400;

    /* the rocks fall, each frame faster */
    offsetY += speedY;
    speedY += Q8(0.375);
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

/* Five hot rocks spread out in a spray and fall, speeding up; the sprite shrinks. */
static void fx_hot_rock_spray5_low(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
        MODEL_ROTATE(y, z, 12);
        x = offsetX + x;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += 0x400;

    /* the rocks fall, each frame faster */
    offsetY += speedY;
    speedY += Q8(0.375);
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

/* Four specks in a ring close in toward the middle, faster and faster, and rise as they spin. */
static void fx_speck_ring4_gather(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetY = *data++;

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
        MODEL_ROTATE(y, z, 12);

        y += offsetY;
        x = obj->x + x / 256;
        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the ring closes in, and each frame it closes faster */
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

/* Eight large dust puffs in a ring spread out and turn, a little above the middle. */
static void fx_dust_ring8_spread_large(PointModel *obj)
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
        y -= 8 * ONE_PIXEL;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the ring spreads, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    sprite->scaleX = Q8(2.0);
    sprite->scaleY = Q8(2.0);

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

static void fx_smoke_hold_high(PointModel *obj)
{
    u32 *data = obj->data;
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
        y -= 8 * ONE_PIXEL;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    sprite->scaleX = Q8(1.75);
    sprite->scaleY = Q8(1.75);
}

static void fx_dust_hold_high(PointModel *obj)
{
    u32 *data = obj->data;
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
        y -= 8 * ONE_PIXEL;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    sprite->scaleX = Q8(2.0);
    sprite->scaleY = Q8(2.0);
}

/* Eight specks in a circle turn and gather toward the middle, slowing down. */
static void fx_speck_circle8_gather(PointModel *obj)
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

    for (s32 i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, spin);

        x = obj->x + x / 256;
        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the circle closes in, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    spin += 3;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* Nine splinters fly apart in arcs, turn and shrink faster and faster. */
static void fx_green_splinter_spray9(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 turn = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 9; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += 0x400;
    offsetY += speedY;
    speedY += Q8(0.375);
    shrink += shrinkSpeed;

    shrinkSpeed++;
    sprite->scaleX = Q8(1.25) - shrink;
    sprite->scaleY = Q8(1.25) - shrink;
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

/* Nine purple splinters spread out and fall, speeding up; the sprite shrinks and turns. */
static void fx_purple_splinter_spray9(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 turn = *data++;
    Sprite *sprite = obj->sprite;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, sprite);

    for (s32 i = 0; i < 9; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += 0x400;

    /* the splinters fall, each frame faster */
    offsetY += speedY;
    speedY += Q8(0.375);
    shrink += shrinkSpeed;

    shrinkSpeed++;
    sprite->scaleX = Q8(1.25) - shrink;
    sprite->scaleY = Q8(1.25) - shrink;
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

/* ==========================================================================
 * Rings of dust and smoke
 * ========================================================================== */

/* Four dust puffs in a ring spread out and turn, a little above the middle. */
static void fx_dust_ring4_spread(PointModel *obj)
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
        y -= 8 * ONE_PIXEL;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the ring spreads, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    sprite->scaleX = Q8(2.0);
    sprite->scaleY = Q8(2.0);

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* Four smoke puffs in a ring spread out and turn, a little above the middle. */
static void fx_smoke_ring4_spread(PointModel *obj)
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
        y -= 8 * ONE_PIXEL;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the ring spreads, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    sprite->scaleX = Q8(2.0);
    sprite->scaleY = Q8(2.0);

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* Eight dust puffs in a ring spread out and turn. */
static void fx_dust_ring8_spread(PointModel *obj)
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

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the ring spreads, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    sprite->scaleX = Q8(1.0);
    sprite->scaleY = Q8(1.0);

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* Twelve dust puffs in a ring spread out and turn. */
static void fx_dust_ring12_spread(PointModel *obj)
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

    for (s32 i = 0; i < 12; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 16);
        MODEL_ROTATE(y, z, 12);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the ring spreads, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 9) / 10;
    sprite->scaleX = Q8(1.25);
    sprite->scaleY = Q8(1.25);

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Twelve dust puffs in a ring burst out and slow down. */
static void fx_dust_ring12_burst(PointModel *obj)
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

    for (s32 i = 0; i < 12; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 16);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the burst slows down faster than a spread does */
    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 7 / 8;
    sprite->scaleX = Q8(2.0);
    sprite->scaleY = Q8(2.0);

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Smoke that moves at a constant speed, whichever way the object faces. */
static void fx_smoke_sink_left(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedX = *data++;
    s32 speedY = *data++;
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
        x += offsetX;
        y += offsetY;

        x = obj->x + x / 256;
        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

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

/* One smoke puff drifts down and to the right at a steady speed. */
static void fx_smoke_sink_right(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedX = *data++;
    s32 speedY = *data++;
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
        x += offsetX;
        y += offsetY;

        x = obj->x + x / 256;
        y = obj->y + y / 256;
        z = obj->z + z / 256;
        map_point_to_screen(&x, &y, &z, 0);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the puff goes on at the speed it started with */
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

/* Five small stars spread out and fall, speeding up; the sprite shrinks. */
static void fx_small_star_spray5(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
        MODEL_ROTATE(y, z, 12);
        x = offsetX + x;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += 0x400;

    /* the stars fall, each frame faster */
    offsetY += speedY;
    speedY += Q8(0.375);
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

/* Four pink smoke puffs in a ring spread out and turn, a little above the middle. */
static void fx_pink_smoke_ring4_spread(PointModel *obj)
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
        y -= 8 * ONE_PIXEL;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the ring spreads, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    sprite->scaleX = Q8(2.0);
    sprite->scaleY = Q8(2.0);

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* ==========================================================================
 * Wiggler and Sandoon
 * ========================================================================== */

/* The Wiggler walks sideways: its picture moves at a steady speed. */
static void fx_wiggler_walk(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;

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
        x += offsetX;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the walk goes on at the speed it started with */
    offsetX += speedX;

    data = obj->data;
    *data++ = offsetX;
    *data = speedX;
}

/* A glint stays in place and shrinks away. */
static void fx_glint_shrink(PointModel *obj)
{
    u32 *data = obj->data;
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

    /* the glint gets smaller by the same amount each frame */
    size -= 32;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data = size;
}

/* A ball of sand stays in place and grows. */
static void fx_sand_ball_grow(PointModel *obj)
{
    u32 *data = obj->data;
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

    /* the ball grows a little each frame */
    size += 4;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data = size;
}

/* Sandoon jumps: its picture goes up and comes back down, pulled by gravity. */
static void fx_sandoon_jump(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;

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
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* gravity pulls it down: its speed grows each frame */
    offsetY += speedY;
    speedY += Q8(0.5);

    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

/* Sandoon lands, turned round: its picture falls down, pulled by gravity. */
static void fx_sandoon_land_turned(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;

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
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* gravity pulls it down: its speed grows each frame */
    offsetY += speedY;
    speedY += Q8(0.5);

    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

/* The piece turns in the air. */
static void fx_sandoon_turn_over(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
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
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    turn += 8;
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;

    data = obj->data;
    *data++ = offsetY;
    *data = turn;
}

/* Sandoon jumps, turned round: its picture goes up and comes back down, pulled by gravity. */
static void fx_sandoon_jump_turned(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;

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
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* gravity pulls it down: its speed grows each frame */
    offsetY += speedY;
    speedY += Q8(0.5);

    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

/* Sandoon lands: its picture falls down, pulled by gravity. */
static void fx_sandoon_land(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;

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
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* gravity pulls it down: its speed grows each frame */
    offsetY += speedY;
    speedY += Q8(0.5);

    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

/* Sandoon turns round on the spot: its picture turns at a steady speed. */
static void fx_sandoon_turn_back(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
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
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the turn goes on at the same speed each frame */
    turn += 8;
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;

    data = obj->data;
    *data++ = offsetY;
    *data = turn;
}

/* ==========================================================================
 * Swirls of smoke and stars
 * ========================================================================== */

/* Eight smoke puffs in a ring swirl round and spread out, a little above the middle; the sprite keeps its
 * size. */
static void fx_smoke_ring8_swirl_small(PointModel *obj)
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

    for (s32 i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y -= 8 * ONE_PIXEL;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the ring spreads, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    spin += 18;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* Eight smoke puffs in a ring swirl round and spread out, a little above the middle, at a bigger size. */
static void fx_smoke_ring8_swirl_medium(PointModel *obj)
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
        y -= 8 * ONE_PIXEL;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the ring spreads, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    spin += 18;
    sprite->scaleX = Q8(1.5);
    sprite->scaleY = Q8(1.5);

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* Eight smoke puffs in a ring swirl round and spread out, a little above the middle, at a bigger size. */
static void fx_smoke_ring8_swirl_large(PointModel *obj)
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
        y -= 8 * ONE_PIXEL;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the ring spreads, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    spin += 18;
    sprite->scaleX = Q8(2.0);
    sprite->scaleY = Q8(2.0);

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* A ring that spreads and hops up. */
static void fx_small_star_ring6_hop(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;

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
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed -= 0x14;
    spin += 1;
    offsetY += speedY;
    speedY += Q8(0.375);

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data++ = offsetY;
    *data = speedY;
}

/* Eight small stars in a circle, above the middle, turn and gather in, slowing down. */
static void fx_small_star_circle8_gather(PointModel *obj)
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

    for (s32 i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, spin);
        y -= 16 * ONE_PIXEL;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the circle closes in, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    spin += 3;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* The circle is on a spring: it spreads and closes again. */
static void fx_small_star_circle8_pulse(PointModel *obj)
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

    for (s32 i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, spin);
        y -= 16 * ONE_PIXEL;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;

    /* the spring: the further it spreads, the harder it is pulled back */
    zoomSpeed -= zoom / 128;
    spin += 4;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* The same for a ring that sinks. */
static void fx_small_star_ring8_pulse(PointModel *obj)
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

    for (s32 i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);

        /* its height is the spin: the ring sinks as it turns */
        y += spin;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed -= zoom / 128;
    spin += 4;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* Ten small stars in a circle, high above the middle, spread out and stop. */
static void fx_small_star_circle10_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 10; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        y -= 4096;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the circle spreads, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 7 / 8;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Ten small stars in a ring, a little above the middle, spread out and stop. */
static void fx_small_star_ring10_spread(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 10; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        y -= 0x800;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the ring spreads, more slowly each frame */
    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 7 / 8;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* The stars fall to the middle faster and faster. */
static void fx_small_star_circle8_implode(PointModel *obj)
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

    for (s32 i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, spin);
        y -= 16 * ONE_PIXEL;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the circle closes in; each frame the speed grows */
    zoom -= zoomSpeed;
    zoomSpeed += 0x20;
    spin += 3;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* The same for a ring that sinks. */
static void fx_small_star_ring8_implode(PointModel *obj)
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

    for (s32 i = 0; i < 8; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);

        /* its height is the spin: the ring sinks as it turns */
        y += spin;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom -= zoomSpeed;
    zoomSpeed += 0x20;
    spin += 3;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* Eight small stars in a ring spread out and hop up, then fall back down. */
static void fx_small_star_ring8_hop(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;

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
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed -= 0x14;
    spin += 1;

    /* gravity: each frame the fall gets faster */
    offsetY += speedY;
    speedY += Q8(0.375);

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data++ = offsetY;
    *data = speedY;
}

/* Two small stars turn round each other and rise in a spiral. */
static void fx_small_star_pair_spiral_up(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 spin = *data++;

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
        x *= 24;
        y *= 24;
        z *= 24;

        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the pair rises 1 pixel each frame */
    offsetY -= ONE_PIXEL;
    spin += 12;

    data = obj->data;
    *data++ = offsetY;
    *data = spin;
}

/* ==========================================================================
 * Balls of flames and stars that tumble
 * ========================================================================== */

/* Ten small flames tumble round a point above the middle, spreading as they turn. */
static void fx_small_flame_ball10_tumble(PointModel *obj)
{
    u32 *data = obj->data;
    s32 spin = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 10; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        /* the flames spread out as the spin grows */
        MODEL_SCALE(x, y, z, spin * 96 + 0x800);
        MODEL_ROTATE(z, x, spin * 2);
        MODEL_ROTATE(y, z, spin);
        MODEL_ROTATE(x, y, spin / 4);
        y -= 8 * ONE_PIXEL;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    spin += 2;

    data = obj->data;
    *data = spin;
}

/* Eight flames tumble round a point above the middle, spreading as they turn. */
static void fx_flame_ball8_tumble(PointModel *obj)
{
    u32 *data = obj->data;
    s32 spin = *data++;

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

        /* the flames spread out as the spin grows */
        MODEL_SCALE(x, y, z, spin * 96 + 0x800);
        MODEL_ROTATE(z, x, spin * 2);
        MODEL_ROTATE(y, z, spin);
        MODEL_ROTATE(x, y, spin / 4);
        y -= 8 * ONE_PIXEL;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    spin += 2;

    data = obj->data;
    *data = spin;
}

/* Eight large flames tumble round the middle, spreading as they turn. */
static void fx_flame_ball8_tumble_large(PointModel *obj)
{
    u32 *data = obj->data;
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

        /* the flames spread out as the spin grows */
        MODEL_SCALE(x, y, z, spin * 96 + 0x800);
        MODEL_ROTATE(z, x, spin * 2);
        MODEL_ROTATE(y, z, spin);
        MODEL_ROTATE(x, y, spin / 4);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    spin += 2;
    sprite->scaleX = Q8(2.0);
    sprite->scaleY = Q8(2.0);

    data = obj->data;
    *data = spin;
}

/* Eight small stars tumble round a point above the middle, and spread as they turn. */
static void fx_small_star_ball8_tumble(PointModel *obj)
{
    u32 *data = obj->data;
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

        /* the stars spread out as the spin grows */
        MODEL_SCALE(x, y, z, spin * 96 + 0x800);
        MODEL_ROTATE(z, x, spin * 2);
        MODEL_ROTATE(y, z, spin);
        MODEL_ROTATE(x, y, spin / 4);
        y -= 12 * ONE_PIXEL;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    spin += 2;
    sprite->rotation = (obj->mirrored ? -spin : spin) << 9;
    sprite->scaleX = 496;
    sprite->scaleY = 496;

    data = obj->data;
    *data = spin;
}

/* ==========================================================================
 * Flames in pairs
 * ========================================================================== */

/* Two flames orbit each other and bob up and down, like on a spring. */
static void fx_flame_pair_orbit_16(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 spin = *data++;
    s32 spinSpeed = *data++;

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
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y += spin;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the bob is a spring: the further up, the harder it is pulled back */
    spin += spinSpeed;
    spinSpeed -= spin / 128;

    data = obj->data;
    *data++ = zoom;
    *data++ = spin;
    *data = spinSpeed;
}

/* Two flames orbit each other and bob up and down, like on a spring. */
static void fx_flame_pair_orbit_32(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 spin = *data++;
    s32 spinSpeed = *data++;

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
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y += spin;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the bob is a spring: the further up, the harder it is pulled back */
    spin += spinSpeed;
    spinSpeed -= spin / 128;

    data = obj->data;
    *data++ = zoom;
    *data++ = spin;
    *data = spinSpeed;
}

/* Two flames orbit each other and bob up and down, like on a spring. */
static void fx_flame_pair_orbit_48(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 spin = *data++;
    s32 spinSpeed = *data++;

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
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y += spin;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the bob is a spring: the further up, the harder it is pulled back */
    spin += spinSpeed;
    spinSpeed -= spin / 128;

    data = obj->data;
    *data++ = zoom;
    *data++ = spin;
    *data = spinSpeed;
}

/* Two flames orbit each other and bob up and down, like on a spring. */
static void fx_flame_pair_orbit_64(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 spin = *data++;
    s32 spinSpeed = *data++;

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
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y += spin;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the bob is a spring: the further up, the harder it is pulled back */
    spin += spinSpeed;
    spinSpeed -= spin / 128;

    data = obj->data;
    *data++ = zoom;
    *data++ = spin;
    *data = spinSpeed;
}

/* Two flames orbit each other and bob up and down, like on a spring. */
static void fx_flame_pair_orbit_80(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 spin = *data++;
    s32 spinSpeed = *data++;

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
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y += spin;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the bob is a spring: the further up, the harder it is pulled back */
    spin += spinSpeed;
    spinSpeed -= spin / 128;

    data = obj->data;
    *data++ = zoom;
    *data++ = spin;
    *data = spinSpeed;
}

/* One flame flies off to the side at a steady speed and grows. */
static void fx_flame_fly_grow(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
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
        x += offsetX;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the flame moves 3 pixels each frame */
    offsetX += 3 * ONE_PIXEL;
    size += 8;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = offsetX;
    *data = size;
}

/* Jumps up again whenever it reaches the ground. */
static void fx_flame_hop_grow(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
        x += offsetX;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the flame also moves 2 pixels to the side each frame */
    offsetX += 2 * ONE_PIXEL;
    offsetY += speedY;
    speedY += Q8(0.5);
    if (offsetY > 0)
        speedY = Q8(-6.0);

    size += 4;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = offsetX;
    *data++ = offsetY;
    *data++ = speedY;
    *data = size;
}

/* ==========================================================================
 * Leaves and coins
 * ========================================================================== */

/* Three leaves in a ring spread out and spiral up, turning as they rise. */
static void fx_leaf_ring3_spiral_up(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 spin = *data++;
    s32 offsetY = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 3; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the ring widens a little each frame */
    zoom += 0x100;
    spin += 4;
    offsetY -= ONE_PIXEL;

    data = obj->data;
    *data++ = zoom;
    *data++ = spin;
    *data = offsetY;
}

/* Three leaves in a ring spread out and swirl up, with the spreading slowing down. */
static void fx_leaf_ring3_swirl_up(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetY = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 3; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    /* the ring spreads, more slowly each frame */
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

/* The piece falls and bounces on the spot, lower each time. */
static void fx_coin_drop_bounce(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;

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
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetY += speedY;
    speedY += Q8(0.25);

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

/* One coin is tossed up, falls and bounces on the ground, each time lower, until it lies still. */
static void fx_coin_toss_bounce(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;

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
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetY += speedY;
    speedY += Q8(0.25);

    /* on the ground: it bounces, each time lower */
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

/* The pieces bounce away from the object, lower each time. */
static void fx_blue_coin_bounce_away(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;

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

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    offsetY += speedY;
    speedY += Q8(0.25);

    if (offsetY > 0)
    {
        zoomSpeed /= 2;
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

/* One coin turns over and bounces on the ground; each bounce changes its size more slowly. */
static void fx_coin_bounce_away(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;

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

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    offsetY += speedY;
    speedY += Q8(0.25);

    /* on the ground: it bounces, and the size changes more slowly each time */
    if (offsetY > 0)
    {
        zoomSpeed /= 2;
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

/* Ten coins spread out while they turn over and bounce on the ground; each bounce slows the spreading. */
static void fx_coin_spray10_bounce(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 10; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    offsetY += speedY;
    speedY += Q8(0.25);

    /* on the ground: it bounces, and the spreading slows down each time */
    if (offsetY > 0)
    {
        zoomSpeed /= 2;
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

/* One coin is tossed up, falls and bounces on the ground, each time lower, until it lies still. */
static void fx_coin_toss_bounce_short(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;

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
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetY += speedY;
    speedY += Q8(0.25);

    /* on the ground: it bounces, each time lower */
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

/* ==========================================================================
 * Bats and orbs
 * ========================================================================== */

/* Three sprites in a ring spin and swirl up fast; the ring opens more and more slowly. */
static void fx_bat_ring3_swirl_up_fast(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetY = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 3; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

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

/* Three sprites in a ring spin and swirl up; the ring opens more and more slowly. */
static void fx_bat_ring3_swirl_up_1(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetY = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 3; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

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

/* Three sprites in a ring spin and swirl up; the ring opens more and more slowly. */
static void fx_bat_ring3_swirl_up_2(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetY = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 3; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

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

/* Three sprites in a ring spin and swirl up; the ring opens more and more slowly. */
static void fx_bat_ring3_swirl_up_3(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetY = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 3; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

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

/* Twelve sprites in a ring spin and swirl up; the ring opens more and more slowly. */
static void fx_bat_ring12_swirl_up(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetY = *data++;

    s32 x, y, z;
    OamNode *oam;
    u32 partCount;
    u32 oamTaken;

    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);

    for (s32 i = 0; i < 12; i++)
    {
        x = *data++;
        y = *data++;
        z = *data++;

        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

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

/* A ball of energy: it grows to 1.5 times its size, shrinks back to its size and stays so. */
static void fx_pink_orb_charge(PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 growth = *data++;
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
    if (size > Q8(1.5))
        growth--;
    if (growth < 0 && size < 256)
        size = Q8(1.0);

    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = size;
    *data = growth;
}

/* One pink orb stays in place and grows bigger, frame by frame. */
static void fx_pink_orb_burst(PointModel *obj)
{
    u32 *data = obj->data;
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

    size += 64;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data = size;
}

/* Four small stars in a circle spread out from the middle, more and more slowly. */
static void fx_small_star_circle4_spread(PointModel *obj)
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
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, 32);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* ==========================================================================
 * Bubbles and circles of smoke
 * ========================================================================== */

/* One large bubble rises at a constant speed, stretched tall. */
static void fx_bubble_rise_large(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetY += speedY;
    sprite->scaleX = 96;
    sprite->scaleY = 192;

    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

/* One medium bubble rises at a constant speed, stretched tall. */
static void fx_bubble_rise_medium(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetY += speedY;
    sprite->scaleX = 48;
    sprite->scaleY = 96;

    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

/* One small bubble rises at a constant speed, stretched tall. */
static void fx_bubble_rise_small(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetY += speedY;
    sprite->scaleX = 24;
    sprite->scaleY = 48;

    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

/* One large bubble falls, faster and faster, stretched tall. */
static void fx_bubble_drop_large(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetY += speedY;
    speedY += Q8(0.25);
    sprite->scaleX = 96;
    sprite->scaleY = 192;

    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

/* One medium bubble falls, faster and faster, stretched tall. */
static void fx_bubble_drop_medium(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetY += speedY;
    speedY += Q8(0.25);
    sprite->scaleX = 48;
    sprite->scaleY = 96;

    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

/* One small bubble falls, faster and faster, stretched tall. */
static void fx_bubble_drop_small(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetY += speedY;
    speedY += Q8(0.25);
    sprite->scaleX = 24;
    sprite->scaleY = 48;

    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

/* Eight smoke puffs in a circle spread out from the middle, more and more slowly. */
static void fx_smoke_circle8_spread(PointModel *obj)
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

    for (s32 i = 0; i < 8; i++)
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

    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 7 / 8;
    sprite->scaleX = Q8(2.0);
    sprite->scaleY = Q8(2.0);

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Four large pieces fly apart in the diagonals. */
static void fx_smoke_circle4_spread(PointModel *obj)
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
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, 32);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    sprite->scaleX = Q8(2.0);
    sprite->scaleY = Q8(2.0);

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Eight dust puffs in a circle spread out from the middle, more and more slowly. */
static void fx_dust_circle8_spread(PointModel *obj)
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

    for (s32 i = 0; i < 8; i++)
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

    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 7 / 8;
    sprite->scaleX = Q8(2.0);
    sprite->scaleY = Q8(2.0);

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Four dust puffs in a circle spread out from the middle, more and more slowly. */
static void fx_dust_circle4_spread(PointModel *obj)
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
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, 32);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    sprite->scaleX = Q8(2.0);
    sprite->scaleY = Q8(2.0);

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* ==========================================================================
 * Falling leaves and spinning stars
 * ========================================================================== */

/* The leaf rises slower and slower, then falls and turns back to the other side. */
static void fx_leaf_flutter(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;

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
        x += offsetX;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetX += speedX;

    speedY -= 24;
    if (speedY < Q8(-1.0))
    {
        speedY = Q8(1.0);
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
static void fx_leaf_swing(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedX = *data++;
    s32 speedY = *data++;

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
        x += offsetX;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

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

/* Five small stars on a ring spin and spread out; the ring is tilted to the side, and the whole ring
 * shrinks and turns faster and faster. */
static void fx_small_star_ring5_spin_side(PointModel *obj)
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
        MODEL_ROTATE(x, y, 64);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 3 / 4;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;

    sprite->rotation = (obj->mirrored ? -shrink : shrink) / 8 << 8;
    sprite->scaleX = Q8(2.0) - shrink;
    sprite->scaleY = Q8(2.0) - shrink;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

/* Five small stars on a ring spin and spread out; the ring is slanted, and the whole ring shrinks and
 * turns faster and faster. */
static void fx_small_star_ring5_spin_slanted(PointModel *obj)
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
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;

    sprite->rotation = (obj->mirrored ? -shrink : shrink) / 8 << 8;
    sprite->scaleX = Q8(2.0) - shrink;
    sprite->scaleY = Q8(2.0) - shrink;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

/* Five small stars on a ring spin and spread out; the ring stands upright, and the whole ring shrinks and
 * turns faster and faster. */
static void fx_small_star_ring5_spin_upright(PointModel *obj)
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
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(x, y, 82);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 3) / 4;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;

    sprite->rotation = (obj->mirrored ? -shrink : shrink) / 8 << 8;
    sprite->scaleX = Q8(2.0) - shrink;
    sprite->scaleY = Q8(2.0) - shrink;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

/* Five small stars on a hoop spin and spread out; the hoop is tilted, and the whole hoop shrinks and turns
 * faster and faster. */
static void fx_small_star_hoop5_spin(PointModel *obj)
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
    zoomSpeed = zoomSpeed * 3 / 4;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;

    sprite->rotation = (obj->mirrored ? -shrink : shrink) / 8 << 8;
    sprite->scaleX = Q8(2.0) - shrink;
    sprite->scaleY = Q8(2.0) - shrink;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

/* ==========================================================================
 * What the enemies lose: wand and wings
 * ========================================================================== */

/* One wand flies off sideways and turns fast, then bounces on the ground. */
static void fx_wand_bounce_away(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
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
        x += offsetX;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetX += speedX;
    offsetY += speedY;
    speedY += Q8(0.25);

    /* on the ground: it bounces, each time lower, and moves sideways more slowly */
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

/* The piece turns as it flies in an arc. */
static void fx_wing_fall_right(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
        x += offsetX;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetX += speedX;
    offsetY += speedY;
    speedY += 32;
    turn -= 6;
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;

    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data++ = speedY;
    *data = turn;
}

/* One wing falls to the left and turns over as it goes. */
static void fx_wing_fall_left(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
        x += offsetX;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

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

/* ==========================================================================
 * Bubbles and hearts
 * ========================================================================== */

/* One big bubble rises at a constant speed, stretched tall; it is twice the size of the large rising
 * bubble. */
static void fx_bubble_spout_large(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetY += speedY;
    sprite->scaleX = 192;
    sprite->scaleY = 384;

    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

/* One bubble rises at a constant speed, stretched tall; it is the size of the large rising bubble. */
static void fx_bubble_spout_medium(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetY += speedY;
    sprite->scaleX = 96;
    sprite->scaleY = 192;

    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

/* One bubble rises at a constant speed, stretched tall; it is the size of the medium rising bubble. */
static void fx_bubble_spout_small(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetY += speedY;
    sprite->scaleX = 48;
    sprite->scaleY = 96;

    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

/* One heart rises at a constant speed. */
static void fx_heart_rise(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;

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
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetY += speedY;

    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

/* ==========================================================================
 * Things and enemies that fly away
 * ========================================================================== */

/* One bag of Popple flies off sideways and turns; it bounces on the ground. */
static void fx_popple_bag_bounce_away(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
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
        x += offsetX;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetX += speedX;
    offsetY += speedY;
    speedY += Q8(0.25);

    /* on the ground: it bounces, each time lower, and moves sideways more slowly */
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

/* One hammer flies off sideways and turns fast, then bounces on the ground. */
static void fx_hammer_bounce_away(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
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
        x += offsetX;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetX += speedX;
    offsetY += speedY;
    speedY += Q8(0.25);

    /* on the ground: it bounces, each time lower, and moves sideways more slowly */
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

/* The same as the hammer: one gold hammer flies off sideways, turns fast and bounces on the ground. */
static void fx_gold_hammer_bounce_away(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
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
        x += offsetX;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetX += speedX;
    offsetY += speedY;
    speedY += Q8(0.25);

    /* on the ground: it bounces, each time lower, and moves sideways more slowly */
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

/* Popple is sucked in: it keeps moving at a constant speed, turning and shrinking. */
static void fx_popple_sucked_in(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 turn = *data++;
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
        x += offsetX;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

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

/* ==========================================================================
 * Fireballs
 * ========================================================================== */

/* Five specks spin toward the object from the side. */
static void fx_speck_ring5_converge(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetX = *data++;
    s32 speedX = *data++;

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
        MODEL_ROTATE(y, z, 16);
        MODEL_ROTATE(x, y, 64);
        x += offsetX;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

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

/* A fireball shoots up and shrinks. */
static void fx_fireball_fly_up_1(PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 offsetY = *data++;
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
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetY -= 4 * ONE_PIXEL;
    size -= Q8(0.125);
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = size;
    *data = offsetY;
}

/* The five parts of a fireball fly straight up together and shrink. */
static void fx_fireball_fly_up_2(PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 offsetY = *data++;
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
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetY -= 4 * ONE_PIXEL;
    size -= Q8(0.125);
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = size;
    *data = offsetY;
}

/* The same as the fireball: five parts of a purple fireball fly straight up together and shrink. */
static void fx_purple_fireball_fly_up(PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 offsetY = *data++;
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
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetY -= 4 * ONE_PIXEL;
    size -= Q8(0.125);
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = size;
    *data = offsetY;
}

/* ==========================================================================
 * Oho Jees and Popple
 * ========================================================================== */

/* A piece bounces away sideways, lower and at half the speed after each bounce. */
static void fx_red_oho_jee_bounce(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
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
        x += offsetX;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetX += speedX;
    offsetY += speedY;
    speedY += Q8(0.25);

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

/* One blue Oho Jee flies off sideways and bounces on the ground. */
static void fx_blue_oho_jee_bounce(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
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
        x += offsetX;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetX += speedX;
    offsetY += speedY;
    speedY += Q8(0.25);

    /* on the ground: it bounces, each time lower, and moves sideways more slowly */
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

/* Popple is knocked up: it flies in an arc, turns slowly and keeps falling. */
static void fx_popple_knocked_up(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
        x += offsetX;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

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

/* ==========================================================================
 * Flames and smoke that drift
 * ========================================================================== */

/* One flame drifts in a straight line and shrinks. */
static void fx_flame_drift_shrink(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
        x += offsetX;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetX += speedX;
    offsetY += speedY;
    size -= Q8(0.0625);
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data++ = speedY;
    *data = size;
}

/* One dark puff of smoke drifts on in a straight line, to the right. */
static void fx_dark_smoke_drift_right(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;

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
        x += offsetX;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetX += speedX;
    offsetY += speedY;

    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data = speedY;
}

/* Two smoke puffs spread apart, more and more slowly. */
static void fx_smoke_pair_spread_far(PointModel *obj)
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
        MODEL_ROTATE(y, z, 12);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 7 / 8;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Two dust puffs spread apart, more and more slowly. */
static void fx_dust_pair_spread_far(PointModel *obj)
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
        MODEL_ROTATE(y, z, 12);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 7 / 8;

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* One flame sinks in a straight line and grows bigger. */
static void fx_flame_sink_grow(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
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
        x += offsetX;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetX += speedX;
    offsetY += speedY;
    size += Q8(0.0625);
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data++ = speedY;
    *data = size;
}

/* ==========================================================================
 * Big stars and specks
 * ========================================================================== */

/* Shrinks after 10 frames. */
static void fx_small_star_drift_spin(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 turn = *data++;
    s32 size = *data++;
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
        x += offsetX;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetX += speedX;
    offsetY += speedY;
    turn += 4;
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;

    age++;
    if (age > 10)
        size -= Q8(0.0625);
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
static void fx_star_cluster_spin(PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 growth = *data++;
    s32 age = *data++;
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
    if (size > Q8(1.0))
        size = Q8(1.0);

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

/* Six big stars in a circle spin fast and keep spreading out; the circle grows bigger each frame. */
static void fx_big_star_circle6_spin_fast(PointModel *obj)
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

/* Six pieces fly apart in a circle that turns, and grow to twice their size. */
static void fx_big_star_circle6_spin_slow(PointModel *obj)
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

    zoom += zoomSpeed;
    spin -= 3;

    size += 8;
    if (size > Q8(2.0))
    {
        size = Q8(2.0);
    }

    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = size;
}

/* Five brown specks in a ring spin and come together in the middle, while the ring slides sideways. */
static void fx_brown_speck_ring5_converge(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetX = *data++;
    s32 speedX = *data++;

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
        MODEL_ROTATE(y, z, 16);
        MODEL_ROTATE(x, y, 64);
        x += offsetX;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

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

/* One fire burst stays in place, turns and grows to full size. */
static void fx_fire_burst_grow(PointModel *obj)
{
    u32 *data = obj->data;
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

    size += Q8(0.0625);
    if (size > Q8(1.0))
        size = Q8(1.0);

    turn += 16;
    sprite->scaleX = size;
    sprite->scaleY = size;
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;

    data = obj->data;
    *data++ = size;
    *data = turn;
}

/* Five white specks in a ring spread out, spin, and rise at a constant speed. */
static void fx_white_speck_ring5_spin_up(PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;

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
        MODEL_ROTATE(y, z, 12);
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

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

/* ==========================================================================
 * Parts that are knocked off
 * ========================================================================== */

/* An enemy that was hit flies off in an arc, upside down. */
static void fx_goomba_knocked_off(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 offsetX = *data++;
    s32 speedX = *data++;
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
        y += offsetY;
        x += offsetX;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetY += speedY;
    speedY += Q8(0.25);
    offsetX += speedX;
    sprite->scaleY = Q8(-1.0);

    data = obj->data;
    *data++ = offsetY;
    *data++ = speedY;
    *data++ = offsetX;
    *data = speedX;
}

/* One spiny is knocked off: it flies on, falling, and is flipped upside down. */
static void fx_spiny_knocked_off(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 offsetX = *data++;
    s32 speedX = *data++;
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
        y += offsetY;
        x += offsetX;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetY += speedY;
    speedY += Q8(0.25);
    offsetX += speedX;
    sprite->scaleY = Q8(-1.0);

    data = obj->data;
    *data++ = offsetY;
    *data++ = speedY;
    *data++ = offsetX;
    *data = speedX;
}

/* One mace flies off sideways and turns fast, then bounces on the ground. */
static void fx_mace_bounce_away(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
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
        x += offsetX;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetX += speedX;
    offsetY += speedY;
    speedY += Q8(0.25);

    /* on the ground: it bounces, each time lower, and moves sideways more slowly */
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

/* One sunburst grows, but stays flatter: its height lags behind its width. */
static void fx_sunburst_flat_grow(PointModel *obj)
{
    u32 *data = obj->data;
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

    size += Q8(0.125);
    sprite->scaleX = size;
    sprite->scaleY = size - 192;

    data = obj->data;
    *data = size;
}

/* ==========================================================================
 * Balls of light, and the crown
 * ========================================================================== */

static void fx_light_ball_half_1(PointModel *obj)
{
    u32 *data = obj->data;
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

    sprite->scaleX = 128;
    sprite->scaleY = 128;
}

static void fx_light_ball_half_2(PointModel *obj)
{
    u32 *data = obj->data;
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

    sprite->scaleX = 128;
    sprite->scaleY = 128;
}

static void fx_light_ball_1(PointModel *obj)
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

static void fx_light_ball_2(PointModel *obj)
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

static void fx_light_ball_3(PointModel *obj)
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

/* One crown falls, faster and faster, and lands on the ground. */
static void fx_crown_drop(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;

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
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetY += speedY;

    /* on the ground: it stops here, without a bounce */
    if (offsetY > 0)
        offsetY = 0;

    speedY += Q8(0.25);

    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

/* The floor is 8 pixels above the enemy's position. */
static void fx_crown_bounce_away(PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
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
        x += offsetX;
        y += offsetY;

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    offsetX += speedX;
    offsetY += speedY;
    speedY += Q8(0.125);

    /* on the floor: it bounces, each time lower */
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

/* ==========================================================================
 * Circles of smoke and stars
 * ========================================================================== */

/* Six smoke puffs in a circle spread out from the middle, more and more slowly. */
static void fx_smoke_circle6_spread(PointModel *obj)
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

    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 7 / 8;
    sprite->scaleX = Q8(2.0);
    sprite->scaleY = Q8(2.0);

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Six big stars in a circle spin and keep spreading out; the circle grows until it is twice its size. */
static void fx_big_star_circle6_spin(PointModel *obj)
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

    zoom += zoomSpeed;
    spin -= 3;

    size += 8;
    if (size > Q8(2.0))
    {
        size = Q8(2.0);
    }

    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = size;
}

/* One blue orb grows, then shrinks back to its normal size and stays there. */
static void fx_blue_orb_charge(PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 growth = *data++;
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

    /* too big: the growth is reduced until the orb shrinks */
    if (size > Q8(1.5))
        growth--;

    /* back at normal size: it stays there */
    if (growth < 0 && size < 256)
        size = Q8(1.0);

    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = size;
    *data = growth;
}

/* Ten dust puffs in a ring spread out and swirl around. */
static void fx_dust_ring10_swirl(PointModel *obj)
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

    for (s32 i = 0; i < 10; i++)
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

    zoom += zoomSpeed;
    spin += 2;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* Eight lilac smoke puffs in a circle spread out from the middle, more and more slowly. */
static void fx_lilac_smoke_circle8_spread(PointModel *obj)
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

    for (s32 i = 0; i < 8; i++)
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

    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 7 / 8;
    sprite->scaleX = Q8(2.0);
    sprite->scaleY = Q8(2.0);

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Four lilac smoke puffs in a circle spread out from the middle, more and more slowly. */
static void fx_lilac_smoke_circle4_spread(PointModel *obj)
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
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, 32);

        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    sprite->scaleX = Q8(2.0);
    sprite->scaleY = Q8(2.0);

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* Six lilac smoke puffs in a circle spread out from the middle, more and more slowly. */
static void fx_lilac_smoke_circle6_spread(PointModel *obj)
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

    zoom += zoomSpeed;
    zoomSpeed = zoomSpeed * 7 / 8;
    sprite->scaleX = Q8(2.0);
    sprite->scaleY = Q8(2.0);

    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* One flash stays in place, turns fast and shrinks. */
static void fx_cross_flash_spin_shrink(PointModel *obj)
{
    u32 *data = obj->data;
    s32 turn = *data++;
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

    turn += 16;
    sprite->rotation = (obj->mirrored ? -turn : turn) << 8;
    size -= 8;
    sprite->scaleX = size;
    sprite->scaleY = size;

    data = obj->data;
    *data++ = turn;
    *data = size;
}

/* ==========================================================================
 * The functions that start them
 * ========================================================================== */

void spawn_fx_white_disc_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0 };

    point_model_spawn(x, y, z, 5, fx_white_disc_grow, FX_SPRITE_WHITE_DISC, 0, 0, 1, mirrored, mirrored,
                      start, 1);
}

void spawn_fx_big_star_ring5_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 8, 2048, 0, 0 };

    point_model_spawn(x, y, z, 26, fx_big_star_ring5_spread, FX_SPRITE_BIG_STAR, 0, 0, 5, mirrored, mirrored,
                      start, 4);
}

void spawn_fx_small_star_ring5_spin(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 8, 2560, 0, 0, 38 };

    point_model_spawn(x, y, z, 34, fx_small_star_ring5_spin, FX_SPRITE_SMALL_STAR, 0, 0, 5, mirrored,
                      mirrored, start, 5);
}

void spawn_fx_small_star_ring6_spin_near(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 8, 2560, 512, 38, 0 };

    point_model_spawn(x, y, z, 27, fx_small_star_ring6_spin_near, FX_SPRITE_SMALL_STAR, 0, 0, 6, mirrored,
                      mirrored, start, 5);
}

void spawn_fx_small_star_ring6_spin_mid(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 8, 2560, 512, 38, 0 };

    point_model_spawn(x, y, z, 27, fx_small_star_ring6_spin_mid, FX_SPRITE_SMALL_STAR, 0, 0, 6, mirrored,
                      mirrored, start, 5);
}

void spawn_fx_small_star_ring6_spin_far(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 8, 2560, 512, 38, 0 };

    point_model_spawn(x, y, z, 27, fx_small_star_ring6_spin_far, FX_SPRITE_SMALL_STAR, 0, 0, 6, mirrored,
                      mirrored, start, 5);
}

void spawn_fx_small_star_ring6_spin_farthest(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 8, 2560, 512, 38, 0 };

    point_model_spawn(x, y, z, 37, fx_small_star_ring6_spin_farthest, FX_SPRITE_SMALL_STAR, 0, 0, 6, mirrored,
                      mirrored, start, 5);
}

void spawn_fx_purple_rock_spray6(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 256, 0, 0, 0, 1024, -768 };

    point_model_spawn(x, y, z, 16, fx_purple_rock_spray6, FX_SPRITE_ROCK_CHIP, 0, 0, 6, mirrored, mirrored,
                      start, 6);
}

void spawn_fx_purple_rock_spray10(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 2048, 0, 0, -2048, -1024 };

    point_model_spawn(x, y, z, 26, fx_purple_rock_spray10, FX_SPRITE_ROCK_CHIP, 0, 0, 10, mirrored, mirrored,
                      start, 5);
}

void spawn_fx_rock_ring4_bounce_high(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 2048, 256, -7680, -1024, -4, 0, 8 };

    point_model_spawn(x, y, z, 0, fx_rock_ring4_bounce_high, FX_SPRITE_ROCK, 4, 0, 4, mirrored, mirrored,
                      start, 7);
}

void spawn_fx_rock_ring4_bounce_low(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 2048, 128, -512, -1024, -4, 0, 8 };

    point_model_spawn(x, y, z, 0, fx_rock_ring4_bounce_low, FX_SPRITE_ROCK, 4, 0, 4, mirrored, mirrored,
                      start, 7);
}

void spawn_fx_orb_ring4_rise(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { -2048, 0 };

    point_model_spawn(x, y, z, 15, fx_orb_ring4_rise, FX_SPRITE_ORB, 0, 0, 4, 0, mirrored, start, 2);
}

void spawn_fx_orb_ring4_turn(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { -2048, 0 };

    point_model_spawn(x, y, z, 19, fx_orb_ring4_turn, FX_SPRITE_ORB, 0, 0, 4, 0, mirrored, start, 2);
}

void spawn_fx_orb_ring4_sink_right(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -2048, 0 };

    point_model_spawn(x, y, z, 15, fx_orb_ring4_sink_right, FX_SPRITE_ORB, 0, 0, 4, 0, mirrored, start, 3);
}

void spawn_fx_orb_ring4_rise_left(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -2048, 0 };

    point_model_spawn(x, y, z, 15, fx_orb_ring4_rise_left, FX_SPRITE_ORB, 0, 0, 4, 0, mirrored, start, 3);
}

void spawn_fx_smoke_hoop8_drift_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 2048, 0 };

    point_model_spawn(x, y, z, 0, fx_smoke_hoop8_drift_large, FX_SPRITE_SMOKE, 0, 0, 8, mirrored, 0, start,
                      3);
}

void spawn_fx_smoke_hoop8_drift_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 2048, 0 };

    point_model_spawn(x, y, z, 0, fx_smoke_hoop8_drift_medium, FX_SPRITE_SMOKE, 0, 0, 8, mirrored, 0, start,
                      3);
}

void spawn_fx_smoke_hoop8_drift_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 2048, 0 };

    point_model_spawn(x, y, z, 0, fx_smoke_hoop8_drift_small, FX_SPRITE_SMOKE, 0, 0, 8, mirrored, 0, start,
                      3);
}

void spawn_fx_dust_hold(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_dust_hold, FX_SPRITE_DUST, 5, 0, 1, mirrored, 0, NULL, 0);
}

void spawn_fx_dust_hoop8_spread_fast(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 768, 0 };

    point_model_spawn(x, y, z, 0, fx_dust_hoop8_spread_fast, FX_SPRITE_DUST, 4, 0, 8, mirrored, 0, start, 3);
}

void spawn_fx_dust_hoop8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 768, 0 };

    point_model_spawn(x, y, z, 0, fx_dust_hoop8_spread, FX_SPRITE_DUST, 0, 0, 8, mirrored, 0, start, 3);
}

void spawn_fx_speck_spray5(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 2048, 0, 0, -1024 };

    point_model_spawn(x, y, z, 19, fx_speck_spray5, FX_SPRITE_SPECK, 0, 0, 5, mirrored, mirrored, start, 4);
}

void spawn_fx_hot_rock_spray5(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 2048, 0, 0, 0, 0, -1024 };

    point_model_spawn(x, y, z, 19, fx_hot_rock_spray5, FX_SPRITE_ROCK_CHIP, 3, 0, 5, mirrored, mirrored,
                      start, 6);
}

void spawn_fx_speck_hoop8_spread_short(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 16, 768 };

    point_model_spawn(x, y, z, 17, fx_speck_hoop8_spread_short, FX_SPRITE_SPECK, 0, 0, 8, mirrored, mirrored,
                      start, 2);
}

void spawn_fx_speck_hoop8_spread_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 16, 768 };

    point_model_spawn(x, y, z, 19, fx_speck_hoop8_spread_medium, FX_SPRITE_SPECK, 0, 0, 8, mirrored, mirrored,
                      start, 2);
}

void spawn_fx_speck_hoop8_spread_long(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 16, 768 };

    point_model_spawn(x, y, z, 21, fx_speck_hoop8_spread_long, FX_SPRITE_SPECK, 0, 0, 8, mirrored, mirrored,
                      start, 2);
}

void spawn_fx_smoke_pair_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 768 };

    point_model_spawn(x, y, z, 0, fx_smoke_pair_spread, FX_SPRITE_SMOKE, 0, 0, 2, mirrored, 0, start, 2);
}

void spawn_fx_smoke_pair_spread_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 768 };

    point_model_spawn(x, y, z, 0, fx_smoke_pair_spread_small, FX_SPRITE_SMOKE, 0, 0, 2, mirrored, 0, start,
                      2);
}

void spawn_fx_smoke_pair_spread_wide(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 2048, 768 };

    point_model_spawn(x, y, z, 0, fx_smoke_pair_spread_wide, FX_SPRITE_SMOKE, 0, 0, 2, mirrored, mirrored,
                      start, 2);
}

void spawn_fx_smoke_pair_spread_wider(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 4096, 768 };

    point_model_spawn(x, y, z, 0, fx_smoke_pair_spread_wider, FX_SPRITE_SMOKE, 0, 0, 2, mirrored, mirrored,
                      start, 2);
}

void spawn_fx_smoke_circle8_high_fast(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 1280 };

    point_model_spawn(x, y, z, 0, fx_smoke_circle8_high_fast, FX_SPRITE_SMOKE, 1, 0, 8, mirrored, 0, start,
                      2);
}

void spawn_fx_dark_smoke_circle8_high(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 1280 };

    point_model_spawn(x, y, z, 0, fx_dark_smoke_circle8_high, FX_SPRITE_DARK_SMOKE, 1, 0, 8, mirrored, 0,
                      start, 2);
}

void spawn_fx_smoke_circle8_high(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 1024 };

    point_model_spawn(x, y, z, 0, fx_smoke_circle8_high, FX_SPRITE_SMOKE, 1, 0, 8, mirrored, 0, start, 2);
}

void spawn_fx_smoke_circle8_high_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 1024 };

    point_model_spawn(x, y, z, 0, fx_smoke_circle8_high_small, FX_SPRITE_SMOKE, 1, 0, 8, mirrored, 0, start,
                      2);
}

void spawn_fx_smoke_circle8_high_slow(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 768 };

    point_model_spawn(x, y, z, 0, fx_smoke_circle8_high_slow, FX_SPRITE_SMOKE, 1, 0, 8, mirrored, 0, start,
                      2);
}

void spawn_fx_white_disc_flash(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 3, fx_white_disc_flash, FX_SPRITE_WHITE_DISC_2, 0, 0, 1, mirrored, mirrored,
                      NULL, 0);
}

void spawn_fx_sunburst_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 416 };

    point_model_spawn(x, y, z, 12, fx_sunburst_shrink, FX_SPRITE_SUNBURST, 0, 0, 1, mirrored, mirrored, start,
                      1);
}

void spawn_fx_smoke_trail_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0 };

    point_model_spawn(x, y, z, 0, fx_smoke_trail_small, FX_SPRITE_SMOKE, 1, 0, 1, mirrored, 0, start, 1);
}

void spawn_fx_smoke_trail_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0 };

    point_model_spawn(x, y, z, 0, fx_smoke_trail_large, FX_SPRITE_SMOKE, 1, 0, 1, mirrored, 0, start, 1);
}

void spawn_fx_dust_drift_left(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -128, 0, -64 };

    point_model_spawn(x, y, z, 0, fx_dust_drift_left, FX_SPRITE_DUST, 0, 0, 1, mirrored, 0, start, 4);
}

void spawn_fx_dust_drift_right(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 128, 0, -64 };

    point_model_spawn(x, y, z, 0, fx_dust_drift_right, FX_SPRITE_DUST, 0, 0, 1, mirrored, 0, start, 4);
}

void spawn_fx_smoke_drift_left(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -128, 0, -64 };

    point_model_spawn(x, y, z, 0, fx_smoke_drift_left, FX_SPRITE_SMOKE, 0, 0, 1, mirrored, 0, start, 4);
}

void spawn_fx_smoke_drift_right(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 128, 0, -64 };

    point_model_spawn(x, y, z, 0, fx_smoke_drift_right, FX_SPRITE_SMOKE, 0, 0, 1, mirrored, 0, start, 4);
}

void spawn_fx_dust_slide_left(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -128 };

    point_model_spawn(x, y, z, 0, fx_dust_slide_left, FX_SPRITE_DUST, 0, 0, 1, mirrored, 0, start, 2);
}

void spawn_fx_smoke_hold(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 320 };

    point_model_spawn(x, y, z, 0, fx_smoke_hold, FX_SPRITE_SMOKE, 4, 0, 1, mirrored, 0, start, 1);
}

void spawn_fx_hot_rock_spray5_high(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 2048, 0, 0, 2560, -9984, -1024 };

    point_model_spawn(x, y, z, 19, fx_hot_rock_spray5_high, FX_SPRITE_ROCK_CHIP, 3, 0, 5, mirrored, mirrored,
                      start, 6);
}

void spawn_fx_hot_rock_spray5_low(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 2048, 0, 0, 2560, -5632, -1024 };

    point_model_spawn(x, y, z, 19, fx_hot_rock_spray5_low, FX_SPRITE_ROCK_CHIP, 3, 0, 5, mirrored, mirrored,
                      start, 6);
}

void spawn_fx_speck_ring4_gather(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 10240, 0, 0, 3072 };

    point_model_spawn(x, y, z, 23, fx_speck_ring4_gather, FX_SPRITE_SPECK, 0, 0, 4, 0, mirrored, start, 4);
}

void spawn_fx_dust_ring8_spread_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 1024, 0 };

    point_model_spawn(x, y, z, 0, fx_dust_ring8_spread_large, FX_SPRITE_DUST, 1, 0, 8, mirrored, 0, start, 3);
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
    static s32 start[] = { 20480, -2560, 0 };

    point_model_spawn(x, y, z, 21, fx_speck_circle8_gather, FX_SPRITE_SPECK, 0, 0, 8, 0, mirrored, start, 3);
}

void spawn_fx_green_splinter_spray9(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 2048, 0, 0, -2048, -1024, 0 };

    point_model_spawn(x, y, z, 26, fx_green_splinter_spray9, FX_SPRITE_GREEN_SPLINTER, 0, 0, 9, mirrored,
                      mirrored, start, 6);
}

void spawn_fx_purple_splinter_spray9(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 2048, 0, 0, -2048, -1024, 0 };

    point_model_spawn(x, y, z, 26, fx_purple_splinter_spray9, FX_SPRITE_PURPLE_SPLINTER, 0, 0, 9, mirrored,
                      mirrored, start, 6);
}

void spawn_fx_dust_ring4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 512, 0 };

    point_model_spawn(x, y, z, 0, fx_dust_ring4_spread, FX_SPRITE_DUST, 0, 0, 4, mirrored, 0, start, 3);
}

void spawn_fx_smoke_ring4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 512, 0 };

    point_model_spawn(x, y, z, 0, fx_smoke_ring4_spread, FX_SPRITE_SMOKE, 0, 0, 4, mirrored, 0, start, 3);
}

void spawn_fx_dust_ring8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 512, 0 };

    point_model_spawn(x, y, z, 0, fx_dust_ring8_spread, FX_SPRITE_DUST, 0, 0, 8, mirrored, 0, start, 3);
}

void spawn_fx_dust_ring12_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 16, 1024 };

    point_model_spawn(x, y, z, 0, fx_dust_ring12_spread, FX_SPRITE_DUST, 1, 0, 12, mirrored, 0, start, 2);
}

void spawn_fx_dust_ring12_burst(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 2048 };

    point_model_spawn(x, y, z, 0, fx_dust_ring12_burst, FX_SPRITE_DUST, 0, 0, 12, mirrored, 0, start, 2);
}

void spawn_fx_smoke_sink_left(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 0, -256, 512 };

    point_model_spawn(x, y, z, 0, fx_smoke_sink_left, FX_SPRITE_SMOKE, 5, 0, 1, 0, 0, start, 4);
}

void spawn_fx_smoke_sink_right(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 0, 256, 512 };

    point_model_spawn(x, y, z, 0, fx_smoke_sink_right, FX_SPRITE_SMOKE, 5, 0, 1, 0, 0, start, 4);
}

void spawn_fx_small_star_spray5(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 2048, 0, 0, 0, 0, -1024 };

    point_model_spawn(x, y, z, 19, fx_small_star_spray5, FX_SPRITE_SMALL_STAR, 0, 0, 5, mirrored, mirrored,
                      start, 6);
}

void spawn_fx_pink_smoke_ring4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 512, 0 };

    point_model_spawn(x, y, z, 0, fx_pink_smoke_ring4_spread, FX_SPRITE_PINK_SMOKE, 5, 0, 4, mirrored, 0,
                      start, 3);
}

void spawn_fx_wiggler_walk(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 256 };

    point_model_spawn(x, y, z, 121, fx_wiggler_walk, FX_SPRITE_WIGGLER, 5, 0, 1, mirrored, mirrored, start,
                      2);
}

void spawn_fx_glint_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 288 };

    point_model_spawn(x, y, z, 9, fx_glint_shrink, FX_SPRITE_GLINT_SMALL, 0, 0, 1, mirrored, mirrored, start,
                      1);
}

void spawn_fx_sand_ball_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0 };

    point_model_spawn(x, y, z, 65, fx_sand_ball_grow, FX_SPRITE_SAND_BALL, 0, 0, 1, mirrored, mirrored, start,
                      1);
}

void spawn_fx_sandoon_jump(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -1280 };

    point_model_spawn(x, y, z, 12, fx_sandoon_jump, FX_SPRITE_SANDOON, 0, 0, 1, mirrored, mirrored, start, 2);
}

void spawn_fx_sandoon_land_turned(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { -7168, 0 };

    point_model_spawn(x, y, z, 12, fx_sandoon_land_turned, FX_SPRITE_SANDOON, 1, 0, 1, mirrored, mirrored,
                      start, 2);
}

void spawn_fx_sandoon_turn_over(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { -7424, 0 };

    point_model_spawn(x, y, z, 17, fx_sandoon_turn_over, FX_SPRITE_SANDOON, 0, 0, 1, mirrored, mirrored,
                      start, 2);
}

void spawn_fx_sandoon_jump_turned(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -1280 };

    point_model_spawn(x, y, z, 12, fx_sandoon_jump_turned, FX_SPRITE_SANDOON, 1, 0, 1, mirrored, mirrored,
                      start, 2);
}

void spawn_fx_sandoon_land(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { -7168, 0 };

    point_model_spawn(x, y, z, 12, fx_sandoon_land, FX_SPRITE_SANDOON, 0, 0, 1, mirrored, mirrored, start, 2);
}

void spawn_fx_sandoon_turn_back(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { -7424, 0 };

    point_model_spawn(x, y, z, 17, fx_sandoon_turn_back, FX_SPRITE_SANDOON, 1, 0, 1, mirrored, mirrored,
                      start, 2);
}

void spawn_fx_smoke_ring8_swirl_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 2048, 0 };

    point_model_spawn(x, y, z, 0, fx_smoke_ring8_swirl_small, FX_SPRITE_SMOKE, 0, 0, 8, mirrored, mirrored,
                      start, 3);
}

void spawn_fx_smoke_ring8_swirl_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 2048, 0 };

    point_model_spawn(x, y, z, 0, fx_smoke_ring8_swirl_medium, FX_SPRITE_SMOKE, 0, 0, 8, mirrored, mirrored,
                      start, 3);
}

void spawn_fx_smoke_ring8_swirl_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 2048, 0 };

    point_model_spawn(x, y, z, 0, fx_smoke_ring8_swirl_large, FX_SPRITE_SMOKE, 0, 0, 8, mirrored, mirrored,
                      start, 3);
}

void spawn_fx_small_star_ring6_hop(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 1024, 512, 0, 0, -1024 };

    point_model_spawn(x, y, z, 21, fx_small_star_ring6_hop, FX_SPRITE_SMALL_STAR, 0, 0, 6, mirrored, mirrored,
                      start, 5);
}

void spawn_fx_small_star_circle8_gather(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 20480, -2048, 0 };

    point_model_spawn(x, y, z, 31, fx_small_star_circle8_gather, FX_SPRITE_SMALL_STAR, 0, 0, 8, mirrored,
                      mirrored, start, 3);
}

void spawn_fx_small_star_circle8_pulse(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -1024, 0 };

    point_model_spawn(x, y, z, 71, fx_small_star_circle8_pulse, FX_SPRITE_SMALL_STAR, 0, 0, 8, mirrored,
                      mirrored, start, 3);
}

void spawn_fx_small_star_ring8_pulse(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -1024, 0 };

    point_model_spawn(x, y, z, 71, fx_small_star_ring8_pulse, FX_SPRITE_SMALL_STAR, 0, 0, 8, mirrored,
                      mirrored, start, 3);
}

void spawn_fx_small_star_circle10_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 2048 };

    point_model_spawn(x, y, z, 31, fx_small_star_circle10_spread, FX_SPRITE_SMALL_STAR, 0, 0, 10, mirrored,
                      mirrored, start, 2);
}

void spawn_fx_small_star_ring10_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 2048 };

    point_model_spawn(x, y, z, 31, fx_small_star_ring10_spread, FX_SPRITE_SMALL_STAR, 0, 0, 10, mirrored,
                      mirrored, start, 2);
}

void spawn_fx_small_star_circle8_implode(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 20480, 0, 0 };

    point_model_spawn(x, y, z, 121, fx_small_star_circle8_implode, FX_SPRITE_SMALL_STAR, 0, 0, 8, mirrored,
                      mirrored, start, 3);
}

void spawn_fx_small_star_ring8_implode(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 20480, 0, 0 };

    point_model_spawn(x, y, z, 121, fx_small_star_ring8_implode, FX_SPRITE_SMALL_STAR, 0, 0, 8, mirrored,
                      mirrored, start, 3);
}

void spawn_fx_small_star_ring8_hop(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 1024, 512, 0, 0, -1024 };

    point_model_spawn(x, y, z, 41, fx_small_star_ring8_hop, FX_SPRITE_SMALL_STAR, 0, 0, 8, mirrored, mirrored,
                      start, 5);
}

void spawn_fx_small_star_pair_spiral_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 0 };

    point_model_spawn(x, y, z, 61, fx_small_star_pair_spiral_up, FX_SPRITE_SMALL_STAR, 0, 0, 2, mirrored,
                      mirrored, start, 2);
}

void spawn_fx_small_flame_ball10_tumble(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0 };

    point_model_spawn(x, y, z, 241, fx_small_flame_ball10_tumble, FX_SPRITE_SMALL_FLAME, 0, 0, 10, mirrored,
                      mirrored, start, 1);
}

void spawn_fx_flame_ball8_tumble(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0 };

    point_model_spawn(x, y, z, 241, fx_flame_ball8_tumble, FX_SPRITE_FLAME, 0, 0, 8, mirrored, mirrored,
                      start, 1);
}

void spawn_fx_flame_ball8_tumble_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0 };

    point_model_spawn(x, y, z, 241, fx_flame_ball8_tumble_large, FX_SPRITE_FLAME, 0, 0, 8, mirrored, mirrored,
                      start, 1);
}

void spawn_fx_small_star_ball8_tumble(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0 };

    point_model_spawn(x, y, z, 241, fx_small_star_ball8_tumble, FX_SPRITE_SMALL_STAR, 0, 0, 8, mirrored,
                      mirrored, start, 1);
}

void spawn_fx_flame_pair_orbit_16(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 4096, 0, 4 };

    point_model_spawn(x, y, z, 161, fx_flame_pair_orbit_16, FX_SPRITE_FLAME, 0, 0, 2, mirrored, mirrored,
                      start, 3);
}

void spawn_fx_flame_pair_orbit_32(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 8192, 0, 4 };

    point_model_spawn(x, y, z, 161, fx_flame_pair_orbit_32, FX_SPRITE_FLAME, 0, 0, 2, mirrored, mirrored,
                      start, 3);
}

void spawn_fx_flame_pair_orbit_48(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 12288, 0, 4 };

    point_model_spawn(x, y, z, 161, fx_flame_pair_orbit_48, FX_SPRITE_FLAME, 0, 0, 2, mirrored, mirrored,
                      start, 3);
}

void spawn_fx_flame_pair_orbit_64(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 16384, 0, 4 };

    point_model_spawn(x, y, z, 161, fx_flame_pair_orbit_64, FX_SPRITE_FLAME, 0, 0, 2, mirrored, mirrored,
                      start, 3);
}

void spawn_fx_flame_pair_orbit_80(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 20480, 0, 4 };

    point_model_spawn(x, y, z, 161, fx_flame_pair_orbit_80, FX_SPRITE_FLAME, 0, 0, 2, mirrored, mirrored,
                      start, 3);
}

void spawn_fx_flame_fly_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 8, 128 };

    point_model_spawn(x, y, z, 37, fx_flame_fly_grow, FX_SPRITE_FLAME, 0, 0, 1, mirrored, mirrored, start, 2);
}

void spawn_fx_flame_hop_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 2048, -2048, 0, 128 };

    point_model_spawn(x, y, z, 67, fx_flame_hop_grow, FX_SPRITE_FLAME, 0, 0, 1, mirrored, mirrored, start, 4);
}

void spawn_fx_leaf_ring3_spiral_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 0, 0 };

    point_model_spawn(x, y, z, 181, fx_leaf_ring3_spiral_up, FX_SPRITE_LEAF, 0, 0, 3, mirrored, mirrored,
                      start, 3);
}

void spawn_fx_leaf_ring3_swirl_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 1792, 0, 0 };

    point_model_spawn(x, y, z, 71, fx_leaf_ring3_swirl_up, FX_SPRITE_LEAF, 0, 0, 3, mirrored, mirrored, start,
                      4);
}

void spawn_fx_coin_drop_bounce(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { -36864, 0, -5 };

    point_model_spawn(x, y, z, 151, fx_coin_drop_bounce, FX_SPRITE_COIN, 0, 0, 1, mirrored, mirrored, start,
                      3);
}

void spawn_fx_coin_toss_bounce(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -1280, -4 };

    point_model_spawn(x, y, z, 151, fx_coin_toss_bounce, FX_SPRITE_COIN, 0, 0, 1, mirrored, mirrored, start,
                      3);
}

void spawn_fx_blue_coin_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 256, 0, -1536, -5 };

    point_model_spawn(x, y, z, 131, fx_blue_coin_bounce_away, FX_SPRITE_BLUE_COIN, 0, 0, 1, mirrored,
                      mirrored, start, 5);
}

void spawn_fx_coin_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 256, 0, -1280, -4 };

    point_model_spawn(x, y, z, 131, fx_coin_bounce_away, FX_SPRITE_COIN, 0, 0, 1, mirrored, mirrored, start,
                      5);
}

void spawn_fx_coin_spray10_bounce(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 256, 0, -1280, -4 };

    point_model_spawn(x, y, z, 151, fx_coin_spray10_bounce, FX_SPRITE_COIN, 0, 0, 10, mirrored, mirrored,
                      start, 5);
}

void spawn_fx_coin_toss_bounce_short(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -1280, -4 };

    point_model_spawn(x, y, z, 41, fx_coin_toss_bounce_short, FX_SPRITE_COIN, 0, 0, 1, mirrored, mirrored,
                      start, 3);
}

void spawn_fx_bat_ring3_swirl_up_fast(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 1792, 0, 0 };

    point_model_spawn(x, y, z, 71, fx_bat_ring3_swirl_up_fast, FX_SPRITE_BAT, 0, 0, 3, mirrored, mirrored,
                      start, 4);
}

void spawn_fx_bat_ring3_swirl_up_1(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 1792, 64, 0 };

    point_model_spawn(x, y, z, 71, fx_bat_ring3_swirl_up_1, FX_SPRITE_BAT, 0, 0, 3, mirrored, mirrored, start,
                      4);
}

void spawn_fx_bat_ring3_swirl_up_2(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 1792, 128, 0 };

    point_model_spawn(x, y, z, 71, fx_bat_ring3_swirl_up_2, FX_SPRITE_BAT, 0, 0, 3, mirrored, mirrored, start,
                      4);
}

void spawn_fx_bat_ring3_swirl_up_3(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 1792, 192, 0 };

    point_model_spawn(x, y, z, 71, fx_bat_ring3_swirl_up_3, FX_SPRITE_BAT, 0, 0, 3, mirrored, mirrored, start,
                      4);
}

void spawn_fx_bat_ring12_swirl_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 1792, 192, 0 };

    point_model_spawn(x, y, z, 71, fx_bat_ring12_swirl_up, FX_SPRITE_BAT, 0, 0, 12, mirrored, mirrored, start,
                      4);
}

void spawn_fx_pink_orb_charge(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 4 };

    point_model_spawn(x, y, z, 141, fx_pink_orb_charge, FX_SPRITE_PINK_ORB, 1, 0, 1, mirrored, mirrored,
                      start, 2);
}

void spawn_fx_pink_orb_burst(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 256 };

    point_model_spawn(x, y, z, 5, fx_pink_orb_burst, FX_SPRITE_PINK_ORB, 0, 0, 1, mirrored, mirrored, start,
                      1);
}

void spawn_fx_small_star_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 1024 };

    point_model_spawn(x, y, z, 21, fx_small_star_circle4_spread, FX_SPRITE_SMALL_STAR, 0, 0, 4, mirrored,
                      mirrored, start, 2);
}

void spawn_fx_bubble_rise_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -2048 };

    point_model_spawn(x, y, z, 26, fx_bubble_rise_large, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, 0, start, 2);
}

void spawn_fx_bubble_rise_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -1536 };

    point_model_spawn(x, y, z, 26, fx_bubble_rise_medium, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, 0, start, 2);
}

void spawn_fx_bubble_rise_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -1024 };

    point_model_spawn(x, y, z, 26, fx_bubble_rise_small, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, 0, start, 2);
}

void spawn_fx_bubble_drop_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { -35840, 0 };

    point_model_spawn(x, y, z, 32, fx_bubble_drop_large, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, mirrored, start,
                      2);
}

void spawn_fx_bubble_drop_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { -35840, -256 };

    point_model_spawn(x, y, z, 36, fx_bubble_drop_medium, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, mirrored,
                      start, 2);
}

void spawn_fx_bubble_drop_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { -35840, -512 };

    point_model_spawn(x, y, z, 41, fx_bubble_drop_small, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, mirrored, start,
                      2);
}

void spawn_fx_smoke_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 1024 };

    point_model_spawn(x, y, z, 0, fx_smoke_circle8_spread, FX_SPRITE_SMOKE, 1, 0, 8, mirrored, 0, start, 2);
}

void spawn_fx_smoke_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 512 };

    point_model_spawn(x, y, z, 0, fx_smoke_circle4_spread, FX_SPRITE_SMOKE, 1, 0, 4, mirrored, 0, start, 2);
}

void spawn_fx_dust_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 1024 };

    point_model_spawn(x, y, z, 0, fx_dust_circle8_spread, FX_SPRITE_DUST, 1, 0, 8, mirrored, 0, start, 2);
}

void spawn_fx_dust_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 512 };

    point_model_spawn(x, y, z, 0, fx_dust_circle4_spread, FX_SPRITE_DUST, 1, 0, 4, mirrored, 0, start, 2);
}

void spawn_fx_leaf_flutter(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -256, -12288, 256 };

    point_model_spawn(x, y, z, 81, fx_leaf_flutter, FX_SPRITE_LEAF, 1, 0, 1, mirrored, mirrored, start, 4);
}

void spawn_fx_leaf_swing(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -12288, -512, 8 };

    point_model_spawn(x, y, z, 81, fx_leaf_swing, FX_SPRITE_LEAF, 0, 0, 1, mirrored, mirrored, start, 4);
}

void spawn_fx_small_star_ring5_spin_side(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 8, 2560, 0, 0, 38 };

    point_model_spawn(x, y, z, 34, fx_small_star_ring5_spin_side, FX_SPRITE_SMALL_STAR, 0, 0, 5, mirrored,
                      mirrored, start, 5);
}

void spawn_fx_small_star_ring5_spin_slanted(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 8, 2560, 0, 0, 38 };

    point_model_spawn(x, y, z, 34, fx_small_star_ring5_spin_slanted, FX_SPRITE_SMALL_STAR, 0, 0, 5, mirrored,
                      mirrored, start, 5);
}

void spawn_fx_small_star_ring5_spin_upright(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 8, 2560, 0, 0, 38 };

    point_model_spawn(x, y, z, 34, fx_small_star_ring5_spin_upright, FX_SPRITE_SMALL_STAR, 0, 0, 5, mirrored,
                      mirrored, start, 5);
}

void spawn_fx_small_star_hoop5_spin(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 8, 2560, 0, 0, 38 };

    point_model_spawn(x, y, z, 34, fx_small_star_hoop5_spin, FX_SPRITE_SMALL_STAR, 0, 0, 5, mirrored,
                      mirrored, start, 5);
}

void spawn_fx_wand_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -1024, 0, -1280, -4, 0 };

    point_model_spawn(x, y, z, 101, fx_wand_bounce_away, FX_SPRITE_WAND, 0, 0, 1, mirrored, mirrored, start,
                      6);
}

void spawn_fx_wing_fall_right(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 256, 0, -512, 0 };

    point_model_spawn(x, y, z, 51, fx_wing_fall_right, FX_SPRITE_WING, 0, 0, 1, mirrored, mirrored, start, 5);
}

void spawn_fx_wing_fall_left(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -256, 0, -512, 0 };

    point_model_spawn(x, y, z, 51, fx_wing_fall_left, FX_SPRITE_WING, 0, 0, 1, mirrored, mirrored, start, 5);
}

void spawn_fx_bubble_spout_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -2048 };

    point_model_spawn(x, y, z, 26, fx_bubble_spout_large, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, 0, start, 2);
}

void spawn_fx_bubble_spout_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -1536 };

    point_model_spawn(x, y, z, 26, fx_bubble_spout_medium, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, 0, start, 2);
}

void spawn_fx_bubble_spout_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -1024 };

    point_model_spawn(x, y, z, 26, fx_bubble_spout_small, FX_SPRITE_BUBBLE, 0, 0, 1, mirrored, 0, start, 2);
}

void spawn_fx_heart_rise(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -256 };

    point_model_spawn(x, y, z, 31, fx_heart_rise, FX_SPRITE_HEART, 0, 0, 1, mirrored, 0, start, 2);
}

void spawn_fx_popple_bag_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -1024, 0, -1280, -4, 0 };

    point_model_spawn(x, y, z, 101, fx_popple_bag_bounce_away, FX_SPRITE_POPPLE_BAG, 0, 0, 1, mirrored,
                      mirrored, start, 6);
}

void spawn_fx_hammer_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -1024, 0, -1280, -4, 0 };

    point_model_spawn(x, y, z, 101, fx_hammer_bounce_away, FX_SPRITE_HAMMER, 0, 0, 1, mirrored, mirrored,
                      start, 6);
}

void spawn_fx_gold_hammer_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -1024, 0, -1280, -4, 0 };

    point_model_spawn(x, y, z, 101, fx_gold_hammer_bounce_away, FX_SPRITE_GOLD_HAMMER, 0, 0, 1, mirrored,
                      mirrored, start, 6);
}

void spawn_fx_popple_sucked_in(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 10240, -512, 512, -128, 0, 256 };

    point_model_spawn(x, y, z, 21, fx_popple_sucked_in, FX_SPRITE_POPPLE_FLAT, 46, 0, 1, mirrored, mirrored,
                      start, 6);
}

void spawn_fx_speck_ring5_converge(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 10240, 512, 0, 20480, 1024 };

    point_model_spawn(x, y, z, 21, fx_speck_ring5_converge, FX_SPRITE_SPECK, 0, 0, 5, mirrored, mirrored,
                      start, 5);
}

void spawn_fx_fireball_fly_up_1(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 288, 0 };

    point_model_spawn(x, y, z, 9, fx_fireball_fly_up_1, FX_SPRITE_FIREBALL_1, 1, 0, 5, mirrored, mirrored,
                      start, 2);
}

void spawn_fx_fireball_fly_up_2(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 288, 0 };

    point_model_spawn(x, y, z, 9, fx_fireball_fly_up_2, FX_SPRITE_FIREBALL_2, 1, 0, 5, mirrored, mirrored,
                      start, 2);
}

void spawn_fx_purple_fireball_fly_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 288, 0 };

    point_model_spawn(x, y, z, 9, fx_purple_fireball_fly_up, FX_SPRITE_PURPLE_FIREBALL, 1, 0, 5, mirrored,
                      mirrored, start, 2);
}

void spawn_fx_red_oho_jee_bounce(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 0, 0, -2560, -4, 0 };

    point_model_spawn(x, y, z, 61, fx_red_oho_jee_bounce, FX_SPRITE_RED_OHO_JEE, 8, 0, 1, mirrored, mirrored,
                      start, 6);
}

void spawn_fx_blue_oho_jee_bounce(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 0, 0, -2560, -4, 0 };

    point_model_spawn(x, y, z, 61, fx_blue_oho_jee_bounce, FX_SPRITE_BLUE_OHO_JEE, 8, 0, 1, mirrored,
                      mirrored, start, 6);
}

void spawn_fx_popple_knocked_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 0, 0, -2560, 0 };

    point_model_spawn(x, y, z, 41, fx_popple_knocked_up, FX_SPRITE_POPPLE, 1, 0, 1, mirrored, mirrored, start,
                      5);
}

void spawn_fx_flame_drift_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -128, 0, -64, 272 };

    point_model_spawn(x, y, z, 17, fx_flame_drift_shrink, FX_SPRITE_FLAME, 1, 0, 1, mirrored, 0, start, 5);
}

void spawn_fx_dark_smoke_drift_right(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 128, 0, -64 };

    point_model_spawn(x, y, z, 0, fx_dark_smoke_drift_right, FX_SPRITE_DARK_SMOKE, 0, 0, 1, mirrored, 0,
                      start, 4);
}

void spawn_fx_smoke_pair_spread_far(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 2048, 768 };

    point_model_spawn(x, y, z, 0, fx_smoke_pair_spread_far, FX_SPRITE_SMOKE, 0, 0, 2, mirrored, 0, start, 2);
}

void spawn_fx_dust_pair_spread_far(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 2048, 768 };

    point_model_spawn(x, y, z, 0, fx_dust_pair_spread_far, FX_SPRITE_DUST, 0, 0, 2, mirrored, 0, start, 2);
}

void spawn_fx_flame_sink_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 768, 0, 512, 128 };

    point_model_spawn(x, y, z, 20, fx_flame_sink_grow, FX_SPRITE_FLAME, 1, 0, 1, mirrored, 0, start, 5);
}

void spawn_fx_small_star_drift_spin(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -128, 0, -64, 0, 256, 0 };

    point_model_spawn(x, y, z, 26, fx_small_star_drift_spin, FX_SPRITE_SMALL_STAR, 0, 0, 1, mirrored, 0,
                      start, 7);
}

void spawn_fx_star_cluster_spin(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 8, 0, 0 };

    point_model_spawn(x, y, z, 69, fx_star_cluster_spin, FX_SPRITE_STAR_CLUSTER, 0, 0, 1, mirrored, mirrored,
                      start, 4);
}

void spawn_fx_big_star_circle6_spin_fast(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 256, 2560, 0, 384 };

    point_model_spawn(x, y, z, 25, fx_big_star_circle6_spin_fast, FX_SPRITE_BIG_STAR_2, 0, 0, 6, mirrored,
                      mirrored, start, 4);
}

void spawn_fx_big_star_circle6_spin_slow(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 256, 1792, 0, 384 };

    point_model_spawn(x, y, z, 34, fx_big_star_circle6_spin_slow, FX_SPRITE_BIG_STAR_2, 0, 0, 6, mirrored,
                      mirrored, start, 4);
}

void spawn_fx_brown_speck_ring5_converge(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 20480, 640, 0, 40960, 1280 };

    point_model_spawn(x, y, z, 33, fx_brown_speck_ring5_converge, FX_SPRITE_BROWN_SPECK, 0, 0, 5, mirrored,
                      mirrored, start, 5);
}

void spawn_fx_fire_burst_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 0 };

    point_model_spawn(x, y, z, 21, fx_fire_burst_grow, FX_SPRITE_FIRE_BURST, 0, 0, 1, mirrored, mirrored,
                      start, 2);
}

void spawn_fx_white_speck_ring5_spin_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 2048, 640, 0, 0, 1280 };

    point_model_spawn(x, y, z, 33, fx_white_speck_ring5_spin_up, FX_SPRITE_WHITE_SPECK, 0, 0, 5, mirrored,
                      mirrored, start, 5);
}

void spawn_fx_goomba_knocked_off(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { -7168, -1280, 0, -256 };

    point_model_spawn(x, y, z, 121, fx_goomba_knocked_off, FX_SPRITE_GOOMBA, 1, 0, 1, mirrored, mirrored,
                      start, 4);
}

void spawn_fx_spiny_knocked_off(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { -7168, -1280, 0, -256 };

    point_model_spawn(x, y, z, 121, fx_spiny_knocked_off, FX_SPRITE_SPINY, 1, 0, 1, mirrored, mirrored, start,
                      4);
}

void spawn_fx_mace_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -1024, 0, -1280, -4, -16 };

    point_model_spawn(x, y, z, 101, fx_mace_bounce_away, FX_SPRITE_MACE, 0, 0, 1, mirrored, mirrored, start,
                      6);
}

void spawn_fx_sunburst_flat_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 256 };

    point_model_spawn(x, y, z, 9, fx_sunburst_flat_grow, FX_SPRITE_SUNBURST, 1, 0, 1, mirrored, mirrored,
                      start, 1);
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
    static s32 start[] = { -34816, 0 };

    point_model_spawn(x, y, z, 34, fx_crown_drop, FX_SPRITE_CROWN, 0, 0, 1, mirrored, mirrored, start, 2);
}

void spawn_fx_crown_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, -256, -17408, -512, -4, -16 };

    point_model_spawn(x, y, z, 151, fx_crown_bounce_away, FX_SPRITE_CROWN, 0, 0, 1, mirrored, mirrored, start,
                      6);
}

void spawn_fx_smoke_circle6_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 1024 };

    point_model_spawn(x, y, z, 0, fx_smoke_circle6_spread, FX_SPRITE_SMOKE, 1, 0, 6, mirrored, 0, start, 2);
}

void spawn_fx_big_star_circle6_spin(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 256, 2304, 0, 384 };

    point_model_spawn(x, y, z, 34, fx_big_star_circle6_spin, FX_SPRITE_RED_STAR, 0, 0, 6, mirrored, mirrored,
                      start, 4);
}

void spawn_fx_blue_orb_charge(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 4 };

    point_model_spawn(x, y, z, 141, fx_blue_orb_charge, FX_SPRITE_BLUE_ORB, 1, 0, 1, mirrored, mirrored,
                      start, 2);
}

void spawn_fx_dust_ring10_swirl(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 16, 2048, 0 };

    point_model_spawn(x, y, z, 0, fx_dust_ring10_swirl, FX_SPRITE_DUST, 5, 0, 10, mirrored, 0, start, 3);
}

void spawn_fx_lilac_smoke_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 1024 };

    point_model_spawn(x, y, z, 0, fx_lilac_smoke_circle8_spread, FX_SPRITE_LILAC_SMOKE, 1, 0, 8, mirrored, 0,
                      start, 2);
}

void spawn_fx_lilac_smoke_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 512 };

    point_model_spawn(x, y, z, 0, fx_lilac_smoke_circle4_spread, FX_SPRITE_LILAC_SMOKE, 1, 0, 4, mirrored, 0,
                      start, 2);
}

void spawn_fx_lilac_smoke_circle6_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 1024 };

    point_model_spawn(x, y, z, 0, fx_lilac_smoke_circle6_spread, FX_SPRITE_LILAC_SMOKE, 1, 0, 6, mirrored, 0,
                      start, 2);
}

void spawn_fx_cross_flash_spin_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    static s32 start[] = { 0, 520 };

    point_model_spawn(x, y, z, 32, fx_cross_flash_spin_shrink, FX_SPRITE_CROSS_FLASH, 0, 0, 1, mirrored,
                      mirrored, start, 2);
}
