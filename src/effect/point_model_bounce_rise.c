/* Effects 140 to 148: coins that bounce away, swarms of bats. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_steps.h"
#include "effect/point_model_bounce_rise.h"

/* The pieces bounce away from the object, lower each time. */
static inline void model_bounce_away(struct PointModel *obj, s32 count)
{
    s32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;

    MODEL_DRAW(obj, obj->sprite, data, count, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        y += offsetY;
    });
    zoom += zoomSpeed;
    offsetY += speedY;
    speedY += 0x40;
    if (offsetY > 0)
    {
        zoomSpeed = zoomSpeed / 2;
        offsetY = 0;
        MODEL_REBOUND(speedY, rebound, 1);
    }
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = offsetY;
    *data++ = speedY;
    *data = rebound;
}

void fx_blue_coin_bounce_away(struct PointModel *obj)
{
    model_bounce_away(obj, 1);
}

void fx_coin_bounce_away(struct PointModel *obj)
{
    model_bounce_away(obj, 1);
}

void fx_coin_spray10_bounce(struct PointModel *obj)
{
    model_bounce_away(obj, 10);
}

void fx_coin_toss_bounce_short(struct PointModel *obj)
{
    point_bounce(obj);
}

void fx_bat_ring3_swirl_up_fast(struct PointModel *obj)
{
    MODEL_SWIRL_UP(obj, 3, 6, 0x300);
}

void fx_bat_ring3_swirl_up_1(struct PointModel *obj)
{
    MODEL_SWIRL_UP(obj, 3, 3, 0x200);
}

void fx_bat_ring3_swirl_up_2(struct PointModel *obj)
{
    MODEL_SWIRL_UP(obj, 3, 3, 0x200);
}

void fx_bat_ring3_swirl_up_3(struct PointModel *obj)
{
    MODEL_SWIRL_UP(obj, 3, 3, 0x200);
}

void fx_bat_ring12_swirl_up(struct PointModel *obj)
{
    MODEL_SWIRL_UP(obj, 12, 3, 0x200);
}
