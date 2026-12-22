/* Effects 115 to 122: eight and more small stars that spread, pulse or gather. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_steps.h"
#include "effect/point_model_quarter_turn.h"

void fx_small_star_ring6_hop(struct PointModel *obj)
{
    MODEL_HOP(obj, 6);
}

void fx_small_star_circle8_gather(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;

    MODEL_DRAW(obj, obj->sprite, data, 8, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, spin);
        y -= 0x1000;
    });
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    spin += 3;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* The circle is on a spring: it spreads and closes again. */
void fx_small_star_circle8_pulse(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;

    MODEL_DRAW(obj, obj->sprite, data, 8, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, spin);
        y -= 0x1000;
    });
    zoom += zoomSpeed;
    zoomSpeed -= zoom / 0x80;
    spin += 4;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* The same for a ring that sinks. */
void fx_small_star_ring8_pulse(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;

    MODEL_DRAW(obj, obj->sprite, data, 8, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y += spin;
    });
    zoom += zoomSpeed;
    zoomSpeed -= zoom / 0x80;
    spin += 4;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

void fx_small_star_circle10_spread(struct PointModel *obj)
{
    MODEL_SPREAD_EASE(obj, 10, 64, 0x1000, 8);
}

void fx_small_star_ring10_spread(struct PointModel *obj)
{
    MODEL_SPREAD_EASE(obj, 10, 12, 0x800, 8);
}

/* The stars fall to the middle faster and faster. */
void fx_small_star_circle8_implode(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;

    MODEL_DRAW(obj, obj->sprite, data, 8, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, spin);
        y -= 0x1000;
    });
    zoom -= zoomSpeed;
    zoomSpeed += 0x20;
    spin += 3;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

/* The same for a ring that sinks. */
void fx_small_star_ring8_implode(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;

    MODEL_DRAW(obj, obj->sprite, data, 8, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y += spin;
    });
    zoom -= zoomSpeed;
    zoomSpeed += 0x20;
    spin += 3;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}
