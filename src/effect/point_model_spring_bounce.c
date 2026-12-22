/* Effects 130 to 139: flames that orbit, leaves, coins. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_steps.h"
#include "effect/point_model_spring_bounce.h"

void fx_flame_pair_orbit_32(struct PointModel *obj)
{
    MODEL_ORBIT(obj);
}

void fx_flame_pair_orbit_48(struct PointModel *obj)
{
    MODEL_ORBIT(obj);
}

void fx_flame_pair_orbit_64(struct PointModel *obj)
{
    MODEL_ORBIT(obj);
}

void fx_flame_pair_orbit_80(struct PointModel *obj)
{
    MODEL_ORBIT(obj);
}

void fx_flame_fly_grow(struct PointModel *obj)
{
    s32 *data = obj->data;
    s32 offsetX = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE_AT(obj, sprite, data, offsetX, 0);
    offsetX += 0x300;
    size += 8;
    MODEL_SIZE_SPRITE(sprite, size);
    data = obj->data;
    *data++ = offsetX;
    *data = size;
}

/* Jumps up again whenever it reaches the ground. */
void fx_flame_hop_grow(struct PointModel *obj)
{
    s32 *data = obj->data;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE_AT(obj, sprite, data, offsetX, offsetY);
    offsetX += 0x200;
    offsetY += speedY;
    speedY += 0x80;
    if (offsetY > 0)
    {
        speedY = -0x600;
    }
    size += 4;
    MODEL_SIZE_SPRITE(sprite, size);
    data = obj->data;
    *data++ = offsetX;
    *data++ = offsetY;
    *data++ = speedY;
    *data = size;
}

void fx_leaf_ring3_spiral_up(struct PointModel *obj)
{
    s32 *data = obj->data;
    s32 zoom = *data++;
    s32 spin = *data++;
    s32 offsetY = *data++;

    MODEL_DRAW(obj, obj->sprite, data, 3, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y += offsetY;
    });
    zoom += 0x100;
    spin += 4;
    offsetY -= 0x100;
    data = obj->data;
    *data++ = zoom;
    *data++ = spin;
    *data = offsetY;
}

void fx_leaf_ring3_swirl_up(struct PointModel *obj)
{
    MODEL_SWIRL_UP(obj, 3, 8, 0x200);
}

void fx_coin_drop_bounce(struct PointModel *obj)
{
    point_bounce(obj);
}

void fx_coin_toss_bounce(struct PointModel *obj)
{
    point_bounce(obj);
}
