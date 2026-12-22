/* Effects 1 to 26: the stars and puffs of the heroes' attacks and jumps. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_steps.h"
#include "effect/point_model_zoom_grow_spin.h"

/* The same for an effect with a word of state that it does not use. */
static inline void point_draw_stateless(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 unused = *data++;

    MODEL_DRAW_ONE(obj, obj->sprite, data);
    data = obj->data;
    *data = unused;
}

void fx_puff_pair_tiny(struct PointModel *obj)
{
    MODEL_SPREAD_EASE(obj, 2, 0, 0x400, 4);
}

void fx_puff_pair_small(struct PointModel *obj)
{
    MODEL_SPREAD_EASE(obj, 2, 0, 0x400, 4);
}

void fx_puff_pair_medium(struct PointModel *obj)
{
    MODEL_SPREAD_EASE(obj, 2, 0, 0x400, 4);
}

void fx_puff_pair_large(struct PointModel *obj)
{
    MODEL_SPREAD_EASE(obj, 2, 0, 0x400, 5);
}

void fx_star_toss_shrink(struct PointModel *obj)
{
    STAR_TWINS_SHRINK(obj, 0x180);
}

void fx_star_toss_shrink_flip(struct PointModel *obj)
{
    STAR_TWINS_SHRINK(obj, 0x180);
}

void fx_star_circle4_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 age = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW(obj, sprite, data, 4, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 32);
        MODEL_ROTATE(y, z, 64);
    });
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 3) / 4;
    age++;
    MODEL_SIZE_SPRITE(sprite, 0x180 - age);
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = age;
}

void fx_star_pair_spread(struct PointModel *obj)
{
    MODEL_SPREAD_EASE(obj, 2, 0, 0, 4);
}

void fx_flame_wisp(struct PointModel *obj)
{
    point_draw_stateless(obj);
}

void fx_star_fork(struct PointModel *obj)
{
    point_draw_stateless(obj);
}

void fx_star_fork_flip(struct PointModel *obj)
{
    point_draw_stateless(obj);
}

void fx_ice_drops(struct PointModel *obj)
{
    point_draw_stateless(obj);
}

void fx_puff_ring5_spread(struct PointModel *obj)
{
    MODEL_SPREAD_EASE(obj, 5, 42, 0x400, 4);
}

void fx_star_hoop5_spin_100(struct PointModel *obj)
{
    MODEL_SPIN_HOOP(obj, 5, 5, 0x100);
}

void fx_star_hoop5_spin_150(struct PointModel *obj)
{
    MODEL_SPIN_HOOP(obj, 5, 5, 0x180);
}

void fx_star_hoop6_spin_200(struct PointModel *obj)
{
    MODEL_SPIN_HOOP(obj, 6, 6, 0x200);
}

void fx_star_slide_100(struct PointModel *obj)
{
    POINT_SHRINK(obj, 0x100);
}

void fx_star_slide_100_flip(struct PointModel *obj)
{
    POINT_SHRINK(obj, 0x100);
}

void fx_star_slide_150(struct PointModel *obj)
{
    POINT_SHRINK(obj, 0x180);
}

void fx_star_slide_150_flip(struct PointModel *obj)
{
    POINT_SHRINK(obj, 0x180);
}

void fx_star_slide_200(struct PointModel *obj)
{
    POINT_SHRINK(obj, 0x200);
}

void fx_star_slide_200_flip(struct PointModel *obj)
{
    POINT_SHRINK(obj, 0x200);
}

void fx_star_rise(struct PointModel *obj)
{
    point_draw(obj);
}

void fx_star_rise_shrink(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 age = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE(obj, sprite, data);
    age++;
    sprite->scaleX = 0x180 - age;
    sprite->scaleY = 0x100 - age;
    data = obj->data;
    *data = age;
}

void fx_puff_ring4_spin_125(struct PointModel *obj)
{
    MODEL_SPIN_RING(obj, 4, 48, 4, 0x140);
}

void fx_puff_ring6_spin(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;

    MODEL_DRAW(obj, obj->sprite, data, 6, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
    });
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 3) / 4;
    spin += 3;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}
