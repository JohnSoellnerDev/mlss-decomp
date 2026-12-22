/* Points and zoom models turned 45 degrees and tilted. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_tilt45.h"
#include "globals.h"

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
 * obj->mirrored is set) and grows (or shrinks) the sprite's scale by a constant step each frame. obj->data
 * holds the step, the current scale, then the piece's offset (x, y, z). */
void fx_shock_ring_grow_small(struct PointModel *obj)
{
    u32 *data;
    u32 scaleStep;
    u32 scale;
    struct Sprite *sprite;

    data = obj->data;
    scaleStep = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += scaleStep;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleStep;
    *data = scale;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
 * obj->mirrored is set) and grows (or shrinks) the sprite's scale by a constant step each frame. obj->data
 * holds the step, the current scale, then the piece's offset (x, y, z). */
void fx_shock_ring_grow_large(struct PointModel *obj)
{
    u32 *data;
    u32 scaleStep;
    u32 scale;
    struct Sprite *sprite;

    data = obj->data;
    scaleStep = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += scaleStep;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleStep;
    *data = scale;
}

/*
 * Effect update: six sprites whose offsets (8.8 fixed point) are scaled by a zoom that grows by a decaying
 * velocity (2/3 per frame), rotated by a fixed yaw (angle 32) and pitch (angle 64), then drawn around the
 * object (mirrored in X when obj->mirrored is set).
 */
void fx_ember_circle6_spread(struct PointModel *obj)
{
    s32 zoom;
    s32 zoomVel;
    u32 *data;

    data = obj->data;
    zoom = *data++;
    zoomVel = *data++;
    MODEL_DRAW(obj, obj->sprite, data, 6, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 32);
        MODEL_ROTATE(y, z, 64);
    });
    zoom += zoomVel;
    zoomVel = (zoomVel * 2) / 3;
    data = obj->data;
    *data++ = zoom;
    *data = zoomVel;
}

/*
 * Effect update: eight sprites whose offsets (8.8 fixed point) are scaled by a zoom that grows by a velocity
 * decaying to 2/3 each frame, rotated by a fixed yaw (angle 32, 45 degrees) and pitch (angle 64), then drawn
 * around the object (mirrored in X when obj->mirrored is set).
 */
void fx_ember_circle8_spread(struct PointModel *obj)
{
    s32 zoom;
    s32 zoomVel;
    u32 *data;

    data = obj->data;
    zoom = *data++;
    zoomVel = *data++;
    MODEL_DRAW(obj, obj->sprite, data, 8, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 32);
        MODEL_ROTATE(y, z, 64);
    });
    zoom += zoomVel;
    zoomVel = (zoomVel * 2) / 3;
    data = obj->data;
    *data++ = zoom;
    *data = zoomVel;
}

/*
 * Effect update: eight sprites whose offsets (8.8 fixed point) are scaled by a zoom that grows by a velocity
 * decaying to 2/3 each frame, rotated by a fixed yaw (angle 32, 45 degrees) and pitch (angle 64), then drawn
 * around the object (mirrored in X when obj->mirrored is set). Same code as fx_ember_circle8_spread.
 */
void fx_big_ember_circle8_spread(struct PointModel *obj)
{
    s32 zoom;
    s32 zoomVel;
    u32 *data;

    data = obj->data;
    zoom = *data++;
    zoomVel = *data++;
    MODEL_DRAW(obj, obj->sprite, data, 8, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 32);
        MODEL_ROTATE(y, z, 64);
    });
    zoom += zoomVel;
    zoomVel = (zoomVel * 2) / 3;
    data = obj->data;
    *data++ = zoom;
    *data = zoomVel;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
 * obj->mirrored is set) and grows (or shrinks) the sprite's scale by a constant step each frame. obj->data
 * holds the step, the current scale, then the piece's offset (x, y, z). */
void fx_explosion_grow(struct PointModel *obj)
{
    u32 *data;
    u32 scaleStep;
    u32 scale;
    struct Sprite *sprite;

    data = obj->data;
    scaleStep = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += scaleStep;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleStep;
    *data = scale;
}

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object (mirrored in X when
 * obj->mirrored is set) and grows its scale by a constant speed every frame. State in obj->data: the scale
 * speed, the scale, then the offset (x, y, z).
 */
void fx_fire_ring_grow_small(struct PointModel *obj)
{
    u32 *data;
    u32 scaleSpeed;
    u32 scale;
    struct Sprite *sprite;

    data = obj->data;
    scaleSpeed = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += scaleSpeed;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleSpeed;
    *data = scale;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
 * obj->mirrored is set) and grows (or shrinks) the sprite's scale by a constant step each frame. obj->data
 * holds the step, the current scale, then the piece's offset (x, y, z). */
void fx_fire_ring_grow_large(struct PointModel *obj)
{
    u32 *data;
    u32 scaleStep;
    u32 scale;
    struct Sprite *sprite;

    data = obj->data;
    scaleStep = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += scaleStep;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleStep;
    *data = scale;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
 * obj->mirrored is set) and grows (or shrinks) the sprite's scale by a constant step each frame. obj->data
 * holds the step, the current scale, then the piece's offset (x, y, z). */
void fx_flares_grow_small(struct PointModel *obj)
{
    u32 *data;
    u32 scaleStep;
    u32 scale;
    struct Sprite *sprite;

    data = obj->data;
    scaleStep = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += scaleStep;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleStep;
    *data = scale;
}

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object (mirrored in X when
 * obj->mirrored is set) and grows its scale by a constant speed every frame. State in obj->data: the scale
 * speed, the scale, then the offset (x, y, z).
 */
void fx_flares_grow_medium(struct PointModel *obj)
{
    u32 *data;
    u32 scaleSpeed;
    u32 scale;
    struct Sprite *sprite;

    data = obj->data;
    scaleSpeed = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += scaleSpeed;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleSpeed;
    *data = scale;
}

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object (mirrored in X when
 * obj->mirrored is set) and changes its scale by a fixed step every frame. State in obj->data: the scale
 * step, the scale, then the offset (x, y, z).
 */
void fx_flares_grow_large(struct PointModel *obj)
{
    u32 *data;
    u32 scaleStep;
    u32 scale;
    struct Sprite *sprite;

    data = obj->data;
    scaleStep = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += scaleStep;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleStep;
    *data = scale;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
 * obj->mirrored is set) and grows (or shrinks) the sprite's scale by a constant step each frame. obj->data
 * holds the step, the current scale, then the piece's offset (x, y, z). */
void fx_explosion_grow_long(struct PointModel *obj)
{
    u32 *data;
    u32 scaleStep;
    u32 scale;
    struct Sprite *sprite;

    data = obj->data;
    scaleStep = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += scaleStep;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleStep;
    *data = scale;
}

/*
 * Draws the object's eight points: each is turned 45 degrees about the vertical axis, tilted 22.5 degrees,
 * scaled by the zoom, and mirrored in x when obj->mirrored is set. Then the zoom grows by zoomStep, which
 * shrinks to 2/3 each frame.
 */
void fx_blue_spark_ring8_spread(struct PointModel *obj)
{
    s32 zoom;
    s32 zoomStep;
    u32 *data;

    data = obj->data;
    zoom = *data++;
    zoomStep = *data++;
    MODEL_DRAW(obj, obj->sprite, data, 8, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 32);
        MODEL_ROTATE(y, z, 16);
    });
    zoom += zoomStep;
    zoomStep = (zoomStep * 2) / 3;
    data = obj->data;
    *data++ = zoom;
    *data = zoomStep;
}

/*
 * Draws the object's one point (an offset in 1/256 pixels from its position, mirrored when obj->mirrored is
 * set), then grows it: data[1] (the scale) gains data[0] (the growth rate), which shrinks to 6/7 each frame.
 * The sprite's x scale gets the new scale, its y scale a third.
 */
void fx_storm_ball_flat_grow(struct PointModel *obj)
{
    u32 *data;
    s32 growth;
    s32 scale;
    struct Sprite *sprite;

    data = obj->data;
    growth = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += growth;
    growth = growth * 6 / 7;
    sprite->scaleX = scale;
    sprite->scaleY = scale / 3;
    data = obj->data;
    *data++ = growth;
    *data = scale;
}
