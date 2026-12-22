/* Effects 57 to 66: smoke, dust and specks of enemy attacks. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_steps.h"
#include "effect/point_model_zoom_fall.h"

/* A hoop of eight pieces spreads. */
static inline void model_hoop_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;

    MODEL_DRAW(obj, obj->sprite, data, 8, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(z, x, 96);
    });
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 9) / 10;
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

/* A hoop of dust; its sideways offset is counted but not used. */
static inline void model_dust_hoop(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 offsetX = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW(obj, sprite, data, 8, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(z, x, 82);
    });
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    offsetX -= 0x80;
    MODEL_SIZE_SPRITE(sprite, 0x130);
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = offsetX;
}

void fx_smoke_hoop8_drift_small(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 offsetX = *data++;

    MODEL_DRAW(obj, obj->sprite, data, 8, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(z, x, 82);
        x += offsetX;
    });
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 2) / 3;
    offsetX -= 0x80;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = offsetX;
}

void fx_dust_hold(struct PointModel *obj)
{
    point_draw_sized(obj, 0, 0x160);
}

void fx_dust_hoop8_spread_fast(struct PointModel *obj)
{
    model_dust_hoop(obj);
}

void fx_dust_hoop8_spread(struct PointModel *obj)
{
    model_dust_hoop(obj);
}

void fx_speck_spray5(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;

    MODEL_DRAW(obj, obj->sprite, data, 5, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        x += offsetX;
        y += offsetY;
    });
    zoom += 0x400;
    offsetY += speedY;
    speedY += 0x60;
    data = obj->data;
    *data++ = zoom;
    *data++ = offsetX;
    *data++ = offsetY;
    *data = speedY;
}

void fx_hot_rock_spray5(struct PointModel *obj)
{
    model_spray(obj);
}

void fx_speck_hoop8_spread_short(struct PointModel *obj)
{
    model_hoop_spread(obj);
}

void fx_speck_hoop8_spread_medium(struct PointModel *obj)
{
    model_hoop_spread(obj);
}

void fx_speck_hoop8_spread_long(struct PointModel *obj)
{
    model_hoop_spread(obj);
}

void fx_smoke_pair_spread(struct PointModel *obj)
{
    MODEL_SPREAD_EASE(obj, 2, 12, 0, 5);
}
