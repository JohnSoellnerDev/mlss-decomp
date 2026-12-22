/* Effects 149 to 161: energy orbs, bubbles, clouds of smoke and dust. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_steps.h"
#include "effect/point_model_height_turn.h"

/* The same for a piece that falls. */
#define POINT_DROP(obj, width, height)                    \
    {                                                     \
        u32 *data = obj->data;                            \
        s32 offsetY = *data++;                            \
        s32 speedY = *data++;                             \
        struct Sprite *sprite = obj->sprite;              \
                                                          \
        MODEL_DRAW_ONE_AT(obj, sprite, data, 0, offsetY); \
        offsetY += speedY;                                \
        speedY += 0x40;                                   \
        sprite->scaleX = width;                           \
        sprite->scaleY = height;                          \
        data = obj->data;                                 \
        *data++ = offsetY;                                \
        *data = speedY;                                   \
    }

void fx_pink_orb_charge(struct PointModel *obj)
{
    point_charge(obj);
}

void fx_pink_orb_burst(struct PointModel *obj)
{
    point_resize(obj, 0x40);
}

void fx_small_star_circle4_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    MODEL_DRAW(obj, obj->sprite, data, 4, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, 32);
    });
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

void fx_bubble_rise_large(struct PointModel *obj)
{
    point_rise(obj, 96, 192);
}

void fx_bubble_rise_medium(struct PointModel *obj)
{
    point_rise(obj, 48, 96);
}

void fx_bubble_rise_small(struct PointModel *obj)
{
    point_rise(obj, 24, 48);
}

void fx_bubble_drop_large(struct PointModel *obj)
{
    POINT_DROP(obj, 96, 192);
}

void fx_bubble_drop_medium(struct PointModel *obj)
{
    POINT_DROP(obj, 48, 96);
}

void fx_bubble_drop_small(struct PointModel *obj)
{
    POINT_DROP(obj, 24, 48);
}

void fx_smoke_circle8_spread(struct PointModel *obj)
{
    MODEL_SPREAD_SIZED(obj, 8, 64, 8, 0x200);
}

void fx_smoke_circle4_spread(struct PointModel *obj)
{
    MODEL_SPREAD_DIAGONAL(obj);
}

void fx_dust_circle8_spread(struct PointModel *obj)
{
    MODEL_SPREAD_SIZED(obj, 8, 64, 8, 0x200);
}

void fx_dust_circle4_spread(struct PointModel *obj)
{
    MODEL_SPREAD_DIAGONAL(obj);
}
