/* Effects 79 to 91: drifting smoke and dust, hot rocks, gathering specks. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_steps.h"
#include "effect/point_model_drift_fixed.h"

/* The piece moves at a constant speed, at a fixed size. */
#define POINT_DRIFT(obj, size)                                  \
    {                                                           \
        u32 *data = obj->data;                                  \
        s32 offsetX = *data++;                                  \
        s32 speedX = *data++;                                   \
        s32 offsetY = *data++;                                  \
        s32 speedY = *data++;                                   \
        struct Sprite *sprite = obj->sprite;                    \
                                                                \
        MODEL_DRAW_ONE_AT(obj, sprite, data, offsetX, offsetY); \
        offsetX += speedX;                                      \
        offsetY += speedY;                                      \
        MODEL_SIZE_SPRITE(sprite, size);                        \
        data = obj->data;                                       \
        *data++ = offsetX;                                      \
        *data++ = speedX;                                       \
        *data++ = offsetY;                                      \
        *data = speedY;                                         \
    }

void fx_dust_drift_left(struct PointModel *obj)
{
    POINT_DRIFT(obj, 0xC0);
}

void fx_dust_drift_right(struct PointModel *obj)
{
    POINT_DRIFT(obj, 0xC0);
}

void fx_smoke_drift_left(struct PointModel *obj)
{
    POINT_DRIFT(obj, 0xC0);
}

void fx_smoke_drift_right(struct PointModel *obj)
{
    POINT_DRIFT(obj, 0xC0);
}

void fx_dust_slide_left(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE_AT(obj, sprite, data, offsetX, 0);
    offsetX += speedX;
    MODEL_SIZE_SPRITE(sprite, 0xC0);
    data = obj->data;
    *data++ = offsetX;
    *data = speedX;
}

void fx_smoke_hold(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE(obj, sprite, data);
    MODEL_SIZE_SPRITE(sprite, size);
    data = obj->data;
    *data = size;
}

void fx_hot_rock_spray5_high(struct PointModel *obj)
{
    model_spray(obj);
}

void fx_hot_rock_spray5_low(struct PointModel *obj)
{
    model_spray(obj);
}

void fx_speck_ring4_gather(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    s32 offsetY = *data++;

    MODEL_DRAW_STRAIGHT(obj, obj->sprite, data, 4, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y += offsetY;
    });
    zoom -= zoomSpeed;
    zoomSpeed += 0x28;
    spin += 8;
    offsetY -= 0x200;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = spin;
    *data = offsetY;
}

void fx_dust_ring8_spread_large(struct PointModel *obj)
{
    MODEL_SPREAD_RING(obj, 8, 0x200);
}

void fx_smoke_hold_high(struct PointModel *obj)
{
    point_draw_sized(obj, -0x800, 0x1C0);
}

void fx_dust_hold_high(struct PointModel *obj)
{
    point_draw_sized(obj, -0x800, 0x200);
}

void fx_speck_circle8_gather(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;

    MODEL_DRAW_STRAIGHT(obj, obj->sprite, data, 8, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, spin);
    });
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    spin += 3;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}
