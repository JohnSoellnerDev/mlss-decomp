/* Effects 92 to 101: splinters, and rings of dust and smoke on the ground. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_steps.h"
#include "effect/point_model_accel_tilt.h"

/* Smoke that moves at a constant speed, whichever way the object faces. */
static inline void point_sink(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedX = *data++;
    s32 speedY = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_STRAIGHT(obj, sprite, data, 1, {
        x += offsetX;
        y += offsetY;
    });
    offsetX += speedX;
    offsetY += speedY;
    MODEL_SIZE_SPRITE(sprite, 0xEC);
    data = obj->data;
    *data++ = offsetX;
    *data++ = offsetY;
    *data++ = speedX;
    *data = speedY;
}

/* The same for nine splinters that turn. */
static inline void model_splinters(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 turn = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW(obj, sprite, data, 9, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        y += offsetY;
    });
    zoom += 0x400;
    offsetY += speedY;
    speedY += 0x60;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    MODEL_SIZE_SPRITE(sprite, 0x140 - shrink);
    turn += 6;
    MODEL_TURN_SPRITE(obj, sprite, turn);
    data = obj->data;
    *data++ = zoom;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data++ = offsetY;
    *data++ = speedY;
    *data = turn;
}

void fx_green_splinter_spray9(struct PointModel *obj)
{
    model_splinters(obj);
}

void fx_purple_splinter_spray9(struct PointModel *obj)
{
    model_splinters(obj);
}

void fx_dust_ring4_spread(struct PointModel *obj)
{
    MODEL_SPREAD_RING(obj, 4, 0x200);
}

void fx_smoke_ring4_spread(struct PointModel *obj)
{
    MODEL_SPREAD_RING(obj, 4, 0x200);
}

void fx_dust_ring8_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW(obj, sprite, data, 8, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
    });
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    MODEL_SIZE_SPRITE(sprite, 0x100);
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

void fx_dust_ring12_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW(obj, sprite, data, 12, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 16);
        MODEL_ROTATE(y, z, 12);
    });
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 9) / 10;
    MODEL_SIZE_SPRITE(sprite, 0x140);
    data = obj->data;
    *data++ = zoom;
    *data = zoomSpeed;
}

void fx_dust_ring12_burst(struct PointModel *obj)
{
    MODEL_SPREAD_SIZED(obj, 12, 16, 8, 0x200);
}

void fx_smoke_sink_left(struct PointModel *obj)
{
    point_sink(obj);
}

void fx_smoke_sink_right(struct PointModel *obj)
{
    point_sink(obj);
}

void fx_small_star_spray5(struct PointModel *obj)
{
    model_spray(obj);
}
