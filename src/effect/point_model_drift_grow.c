/* Effects 186 to 196: flames and smoke that drift, stars that spin. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_steps.h"
#include "effect/point_model_drift_grow.h"

void fx_flame_drift_shrink(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE_AT(obj, sprite, data, offsetX, offsetY);
    offsetX += speedX;
    offsetY += speedY;
    size -= 0x10;
    MODEL_SIZE_SPRITE(sprite, size);
    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data++ = speedY;
    *data = size;
}

void fx_dark_smoke_drift_right(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;

    MODEL_DRAW_ONE_AT(obj, obj->sprite, data, offsetX, offsetY);
    offsetX += speedX;
    offsetY += speedY;
    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data = speedY;
}

void fx_smoke_pair_spread_far(struct PointModel *obj)
{
    MODEL_SPREAD_EASE(obj, 2, 12, 0, 8);
}

void fx_dust_pair_spread_far(struct PointModel *obj)
{
    MODEL_SPREAD_EASE(obj, 2, 12, 0, 8);
}

void fx_flame_sink_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE_AT(obj, sprite, data, offsetX, offsetY);
    offsetX += speedX;
    offsetY += speedY;
    size += 0x10;
    MODEL_SIZE_SPRITE(sprite, size);
    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data++ = speedY;
    *data = size;
}

/* Shrinks after 10 frames. */
void fx_small_star_drift_spin(struct PointModel *obj)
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

    MODEL_DRAW_ONE_AT(obj, sprite, data, offsetX, offsetY);
    offsetX += speedX;
    offsetY += speedY;
    turn += 4;
    MODEL_TURN_SPRITE(obj, sprite, turn);
    age++;
    if (age > 10)
    {
        size -= 0x10;
    }
    MODEL_SIZE_SPRITE(sprite, size);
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
void fx_star_cluster_spin(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 growth = *data++;
    s32 age = *data++;
    s32 turn = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE(obj, sprite, data);
    size += growth;
    if (size > 0x100)
    {
        size = 0x100;
    }
    turn += 3;
    MODEL_SIZE_SPRITE(sprite, size);
    MODEL_TURN_SPRITE(obj, sprite, turn);
    age++;
    if (age > 0x34)
    {
        growth = -0x10;
    }
    data = obj->data;
    *data++ = size;
    *data++ = growth;
    *data++ = age;
    *data = turn;
}

void fx_big_star_circle6_spin_fast(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW(obj, sprite, data, 6, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 64);
    });
    zoom += zoomSpeed;
    spin -= 5;
    size += 10;
    MODEL_SIZE_SPRITE(sprite, size);
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = size;
}

void fx_big_star_circle6_spin_slow(struct PointModel *obj)
{
    MODEL_SPREAD_GROWING(obj);
}

void fx_brown_speck_ring5_converge(struct PointModel *obj)
{
    MODEL_CONVERGE(obj);
}

void fx_fire_burst_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 turn = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE(obj, sprite, data);
    size += 0x10;
    if (size > 0x100)
    {
        size = 0x100;
    }
    turn += 0x10;
    MODEL_SIZE_SPRITE(sprite, size);
    MODEL_TURN_SPRITE(obj, sprite, turn);
    data = obj->data;
    *data++ = size;
    *data = turn;
}
