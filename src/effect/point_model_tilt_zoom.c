/* Effects 67 to 78: clouds of smoke. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_steps.h"
#include "effect/point_model_tilt_zoom.h"

/* The piece slides backwards by half a pixel a frame. */
static inline void point_trail(struct PointModel *obj, s32 size)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE_AT(obj, sprite, data, offsetX, 0);
    offsetX -= 0x80;
    MODEL_SIZE_SPRITE(sprite, size);
    data = obj->data;
    *data = offsetX;
}

/* Eight pieces fly apart in a circle 12 pixels above the object. */
#define MODEL_SPREAD_HIGH(obj, size)         \
    {                                        \
        u32 *data = obj->data;               \
        s32 zoom = *data++;                  \
        s32 zoomSpeed = *data++;             \
        struct Sprite *sprite = obj->sprite; \
                                             \
        MODEL_DRAW(obj, sprite, data, 8, {   \
            MODEL_SCALE(x, y, z, zoom);      \
            MODEL_ROTATE(y, z, 64);          \
            y -= 0xC00;                      \
            z -= 0x100;                      \
        });                                  \
        zoom += zoomSpeed;                   \
        zoomSpeed = (zoomSpeed * 7) / 8;     \
        MODEL_SIZE_SPRITE(sprite, size);     \
        data = obj->data;                    \
        *data++ = zoom;                      \
        *data = zoomSpeed;                   \
    }

void fx_smoke_pair_spread_small(struct PointModel *obj)
{
    MODEL_SPREAD_SIZED(obj, 2, 12, 5, 0xC0);
}

void fx_smoke_pair_spread_wide(struct PointModel *obj)
{
    MODEL_SPREAD_EASE(obj, 2, 12, 0, 5);
}

void fx_smoke_pair_spread_wider(struct PointModel *obj)
{
    MODEL_SPREAD_EASE(obj, 2, 12, 0, 5);
}

void fx_smoke_circle8_high_fast(struct PointModel *obj)
{
    MODEL_SPREAD_HIGH(obj, 0x200);
}

void fx_dark_smoke_circle8_high(struct PointModel *obj)
{
    MODEL_SPREAD_HIGH(obj, 0x200);
}

void fx_smoke_circle8_high(struct PointModel *obj)
{
    MODEL_SPREAD_HIGH(obj, 0x200);
}

void fx_smoke_circle8_high_small(struct PointModel *obj)
{
    MODEL_SPREAD_HIGH(obj, 0x190);
}

void fx_smoke_circle8_high_slow(struct PointModel *obj)
{
    MODEL_SPREAD_HIGH(obj, 0x180);
}

/* 12 pixels above the object, 1 pixel behind it. */
void fx_white_disc_flash(struct PointModel *obj)
{
    u32 *data = obj->data;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW(obj, sprite, data, 1, {
        y -= 0xC00;
        z -= 0x100;
    });
    MODEL_SIZE_SPRITE(sprite, 0x180);
}

/* At the same place as the flash. */
void fx_sunburst_shrink(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW(obj, sprite, data, 1, {
        y -= 0xC00;
        z -= 0x100;
    });
    size -= 0x20;
    MODEL_SIZE_SPRITE(sprite, size);
    data = obj->data;
    *data = size;
}

void fx_smoke_trail_small(struct PointModel *obj)
{
    point_trail(obj, 0xA0);
}

void fx_smoke_trail_large(struct PointModel *obj)
{
    point_trail(obj, 0x160);
}
