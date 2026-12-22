/* Effects 257 to 270: stars and spiky flashes of the Bros. Attacks. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_steps.h"
#include "effect/point_model_sum_rem.h"

/* Six pieces fly apart in a circle and shrink by 1/256 a frame, from startSize. */
#define MODEL_SPREAD_SHRINKING(obj, startSize)        \
    {                                                 \
        u32 *data = obj->data;                        \
        s32 zoom = *data++;                           \
        s32 zoomSpeed = *data++;                      \
        s32 age = *data++;                            \
        struct Sprite *sprite = obj->sprite;          \
                                                      \
        MODEL_DRAW(obj, sprite, data, 6, {            \
            MODEL_SCALE(x, y, z, zoom);               \
            MODEL_ROTATE(y, z, 64);                   \
        });                                           \
        zoom += zoomSpeed;                            \
        zoomSpeed = (zoomSpeed * 3) / 4;              \
        age++;                                        \
        MODEL_SIZE_SPRITE(sprite, (startSize) - age); \
        data = obj->data;                             \
        *data++ = zoom;                               \
        *data++ = zoomSpeed;                          \
        *data = age;                                  \
    }

void fx_star_twins_shrink_125_flip(struct PointModel *obj)
{
    STAR_TWINS_SHRINK(obj, 0x140);
}

void fx_star_twins_shrink_140(struct PointModel *obj)
{
    STAR_TWINS_SHRINK(obj, 0x168);
}

void fx_star_twins_shrink_140_flip(struct PointModel *obj)
{
    STAR_TWINS_SHRINK(obj, 0x168);
}

void fx_star_twins_shrink_156(struct PointModel *obj)
{
    STAR_TWINS_SHRINK(obj, 0x190);
}

void fx_star_twins_shrink_156_flip(struct PointModel *obj)
{
    STAR_TWINS_SHRINK(obj, 0x190);
}

void fx_sparkle_circle6_spread(struct PointModel *obj)
{
    MODEL_SPREAD(obj, 6, 0, 64);
}

void fx_sparkle_circle8_spread(struct PointModel *obj)
{
    MODEL_SPREAD(obj, 8, 0, 64);
}

void fx_spiky_flash_grow_tiny(struct PointModel *obj)
{
    point_grow(obj);
}

void fx_spiky_flash_grow_large(struct PointModel *obj)
{
    point_grow(obj);
}

void fx_star_circle6_spread_125(struct PointModel *obj)
{
    MODEL_SPREAD_SHRINKING(obj, 0x140);
}

void fx_star_circle6_spread_140(struct PointModel *obj)
{
    MODEL_SPREAD_SHRINKING(obj, 0x168);
}

void fx_star_circle6_spread_156(struct PointModel *obj)
{
    MODEL_SPREAD_SHRINKING(obj, 0x190);
}

void fx_spiky_flash_grow_small(struct PointModel *obj)
{
    point_grow(obj);
}

void fx_spiky_flash_grow_medium(struct PointModel *obj)
{
    point_grow(obj);
}
