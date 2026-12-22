/* Effects 41 to 48: stars around a hit, chips of purple rock. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_steps.h"
#include "effect/point_model_zoom_accel.h"

/* Six pieces fly apart in a spinning ring; after fullFrames they shrink. */
#define MODEL_SPIN_APART(obj, den, spinSpeed, fullFrames) \
    {                                                     \
        u32 *data = obj->data;                            \
        s32 zoom = *data++;                               \
        s32 zoomSpeed = *data++;                          \
        s32 size = *data++;                               \
        s32 spin = *data++;                               \
        s32 age = *data++;                                \
        struct Sprite *sprite = obj->sprite;              \
                                                          \
        MODEL_DRAW(obj, sprite, data, 6, {                \
            MODEL_SCALE(x, y, z, zoom);                   \
            MODEL_ROTATE(z, x, spin);                     \
            MODEL_ROTATE(y, z, 32);                       \
        });                                               \
        zoom += zoomSpeed;                                \
        zoomSpeed = (zoomSpeed * ((den) - 1)) / (den);    \
        spin += spinSpeed;                                \
        MODEL_SIZE_SPRITE(sprite, size);                  \
        age++;                                            \
        if (age > (fullFrames))                           \
        {                                                 \
            size -= 0x20;                                 \
        }                                                 \
        data = obj->data;                                 \
        *data++ = zoom;                                   \
        *data++ = zoomSpeed;                              \
        *data++ = size;                                   \
        *data++ = spin;                                   \
        *data = age;                                      \
    }

void fx_big_star_ring5_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW(obj, sprite, data, 5, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 38);
        MODEL_ROTATE(y, z, 32);
    });
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 4) / 5;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    MODEL_TURN_SPRITE_BY(obj, sprite, shrink, 8);
    MODEL_SIZE_SPRITE(sprite, 0x100 - shrink);
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = shrink;
    *data = shrinkSpeed;
}

void fx_small_star_ring5_spin(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 spin = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW(obj, sprite, data, 5, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 32);
    });
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 3) / 4;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;
    MODEL_TURN_SPRITE_BY(obj, sprite, shrink, 8);
    MODEL_SIZE_SPRITE(sprite, 0x200 - shrink);
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

void fx_small_star_ring6_spin_near(struct PointModel *obj)
{
    MODEL_SPIN_APART(obj, 5, 6, 10);
}

void fx_small_star_ring6_spin_mid(struct PointModel *obj)
{
    MODEL_SPIN_APART(obj, 8, 6, 10);
}

void fx_small_star_ring6_spin_far(struct PointModel *obj)
{
    MODEL_SPIN_APART(obj, 11, 6, 10);
}

void fx_small_star_ring6_spin_farthest(struct PointModel *obj)
{
    MODEL_SPIN_APART(obj, 17, 3, 20);
}

void fx_purple_rock_spray6(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW(obj, sprite, data, 6, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        x += offsetX;
        y += offsetY;
    });
    zoom += 0x200;
    offsetY += speedY;
    speedY += 0x60;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    MODEL_SIZE_SPRITE(sprite, 0xA0 - shrink);
    data = obj->data;
    *data++ = zoom;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data++ = offsetX;
    *data++ = offsetY;
    *data = speedY;
}

void fx_purple_rock_spray10(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW(obj, sprite, data, 10, {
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
    data = obj->data;
    *data++ = zoom;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data++ = offsetY;
    *data = speedY;
}
