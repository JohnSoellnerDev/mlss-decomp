/* Effects 271 to 284: shock waves and explosions. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_steps.h"
#include "effect/point_model_tilt45.h"

void fx_shock_ring_grow_small(struct PointModel *obj)
{
    point_grow(obj);
}

void fx_shock_ring_grow_large(struct PointModel *obj)
{
    point_grow(obj);
}

void fx_ember_circle6_spread(struct PointModel *obj)
{
    MODEL_SPREAD(obj, 6, 32, 64);
}

void fx_ember_circle8_spread(struct PointModel *obj)
{
    MODEL_SPREAD(obj, 8, 32, 64);
}

void fx_big_ember_circle8_spread(struct PointModel *obj)
{
    MODEL_SPREAD(obj, 8, 32, 64);
}

void fx_explosion_grow(struct PointModel *obj)
{
    point_grow(obj);
}

void fx_fire_ring_grow_small(struct PointModel *obj)
{
    point_grow(obj);
}

void fx_fire_ring_grow_large(struct PointModel *obj)
{
    point_grow(obj);
}

void fx_flares_grow_small(struct PointModel *obj)
{
    point_grow(obj);
}

void fx_flares_grow_medium(struct PointModel *obj)
{
    point_grow(obj);
}

void fx_flares_grow_large(struct PointModel *obj)
{
    point_grow(obj);
}

void fx_explosion_grow_long(struct PointModel *obj)
{
    point_grow(obj);
}

void fx_blue_spark_ring8_spread(struct PointModel *obj)
{
    MODEL_SPREAD(obj, 8, 32, 16);
}

void fx_storm_ball_flat_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE(obj, sprite, data);
    size += growth;
    growth = (growth * 6) / 7;
    sprite->scaleX = size;
    sprite->scaleY = size / 3;
    data = obj->data;
    *data++ = growth;
    *data = size;
}
