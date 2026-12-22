/* Sum-type single points and six- and eight-piece zoom models. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_sum_rem.h"
#include "globals.h"

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
// obj->mirrored is set) and shrinks the sprite from 1.25x (0x140) by 1/256 per frame. State in obj->data: a
// word that is kept as it is, the age, then the piece's x, y, z.
void fx_star_twins_shrink_125_flip(struct PointModel *obj)
{
    u32 *data;
    u32 keptWord;
    u32 age;
    struct Sprite *sprite;

    data = obj->data;
    keptWord = *data++;
    age = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    age += 1;
    sprite->scaleX = 0x140 - age;
    sprite->scaleY = 0x140 - age;
    data = obj->data;
    *data++ = keptWord;
    *data = age;
}

/* Effect update: draws one sprite at its offset (8.8 fixed point) from the object (mirrored in X when
 * obj->mirrored is set) while it shrinks by 1/256 a frame from a scale of 0x168; state is 2 words in
 * obj->data (unused here, frame count) followed by the sprite's offset (x, y, z). */
void fx_star_twins_shrink_140(struct PointModel *obj)
{
    u32 *data;
    u32 unused;
    u32 frames;
    struct Sprite *sprite;

    data = obj->data;
    unused = *data++;
    frames = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    frames += 1;
    sprite->scaleX = 0x168 - frames;
    sprite->scaleY = 0x168 - frames;
    data = obj->data;
    *data++ = unused;
    *data = frames;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
// obj->mirrored is set) and shrinks the sprite from 1.41x (0x168) by 1/256 per frame. State in obj->data: a
// word that is kept as it is, the age, then the piece's x, y, z.
void fx_star_twins_shrink_140_flip(struct PointModel *obj)
{
    u32 *data;
    u32 keptWord;
    u32 age;
    struct Sprite *sprite;

    data = obj->data;
    keptWord = *data++;
    age = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    age += 1;
    sprite->scaleX = 0x168 - age;
    sprite->scaleY = 0x168 - age;
    data = obj->data;
    *data++ = keptWord;
    *data = age;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
// obj->mirrored is set) and shrinks the sprite from 1.56x (0x190) by 1/256 per frame. State in obj->data: a
// word that is kept as it is, the age, then the piece's x, y, z.
void fx_star_twins_shrink_156(struct PointModel *obj)
{
    u32 *data;
    u32 keptWord;
    u32 age;
    struct Sprite *sprite;

    data = obj->data;
    keptWord = *data++;
    age = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    age += 1;
    sprite->scaleX = 0x190 - age;
    sprite->scaleY = 0x190 - age;
    data = obj->data;
    *data++ = keptWord;
    *data = age;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
// obj->mirrored is set) and shrinks the sprite from 1.56x (0x190) by 1/256 per frame. State in obj->data: a
// word that is kept as it is, the age, then the piece's x, y, z.
void fx_star_twins_shrink_156_flip(struct PointModel *obj)
{
    u32 *data;
    u32 keptWord;
    u32 age;
    struct Sprite *sprite;

    data = obj->data;
    keptWord = *data++;
    age = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    age += 1;
    sprite->scaleX = 0x190 - age;
    sprite->scaleY = 0x190 - age;
    data = obj->data;
    *data++ = keptWord;
    *data = age;
}

/*
 * Effect update: six sprites whose offsets (8.8 fixed point) are scaled by a zoom that grows by a decaying
 * velocity (2/3 per frame), rotated by yaw angle 0 and pitch angle 64, then drawn around the object (mirrored
 * in X when obj->mirrored is set).
 */
void fx_sparkle_circle6_spread(struct PointModel *obj)
{
    s32 zoom;
    s32 zoomVel;
    u32 *data;

    data = obj->data;
    zoom = *data++;
    zoomVel = *data++;
    MODEL_DRAW(obj, obj->sprite, data, 6, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 0);
        MODEL_ROTATE(y, z, 64);
    });
    zoom += zoomVel;
    zoomVel = (zoomVel * 2) / 3;
    data = obj->data;
    *data++ = zoom;
    *data = zoomVel;
}

/*
 * Effect update: eight sprites whose offsets (8.8 fixed point) are scaled by a zoom that grows by a decaying
 * step (2/3 per frame), rotated by a yaw of angle 0 and a pitch of angle 64 (laid flat), then drawn around
 * the object (mirrored in X when obj->mirrored is set).
 */
void fx_sparkle_circle8_spread(struct PointModel *obj)
{
    s32 zoom;
    s32 zoomStep;
    u32 *data;

    data = obj->data;
    zoom = *data++;
    zoomStep = *data++;
    MODEL_DRAW(obj, obj->sprite, data, 8, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 0);
        MODEL_ROTATE(y, z, 64);
    });
    zoom += zoomStep;
    zoomStep = (zoomStep * 2) / 3;
    data = obj->data;
    *data++ = zoom;
    *data = zoomStep;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
 * obj->mirrored is set) and grows (or shrinks) the sprite's scale by a constant step each frame. obj->data
 * holds the step, the current scale, then the piece's offset (x, y, z). */
void fx_spiky_flash_grow_tiny(struct PointModel *obj)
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
 * holds the step, the current scale, then the piece's offset (x, y, z). Same code as fx_spiky_flash_grow_tiny,
 * used by another effect. */
void fx_spiky_flash_grow_large(struct PointModel *obj)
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

void fx_star_circle6_spread_125(struct PointModel *obj)
{
    struct Sprite *sprite;
    s32 zoom;
    s32 step;
    s32 rem;
    u32 *data;

    data = obj->data;
    zoom = *data++;
    step = *data++;
    rem = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 6, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
    });
    zoom += step;
    step = (step * 3) / 4;
    rem++;
    sprite->scaleX = 0x140 - rem;
    sprite->scaleY = 0x140 - rem;
    data = obj->data;
    *data++ = zoom;
    *data++ = step;
    *data = rem;
}

void fx_star_circle6_spread_140(struct PointModel *obj)
{
    struct Sprite *sprite;
    s32 zoom;
    s32 step;
    s32 rem;
    u32 *data;

    data = obj->data;
    zoom = *data++;
    step = *data++;
    rem = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 6, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
    });
    zoom += step;
    step = (step * 3) / 4;
    rem++;
    sprite->scaleX = 0x168 - rem;
    sprite->scaleY = 0x168 - rem;
    data = obj->data;
    *data++ = zoom;
    *data++ = step;
    *data = rem;
}

void fx_star_circle6_spread_156(struct PointModel *obj)
{
    struct Sprite *sprite;
    s32 zoom;
    s32 step;
    s32 rem;
    u32 *data;

    data = obj->data;
    zoom = *data++;
    step = *data++;
    rem = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 6, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
    });
    zoom += step;
    step = (step * 3) / 4;
    rem++;
    sprite->scaleX = 0x190 - rem;
    sprite->scaleY = 0x190 - rem;
    data = obj->data;
    *data++ = zoom;
    *data++ = step;
    *data = rem;
}

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object (mirrored in X when
 * obj->mirrored is set) and grows its scale by a constant speed every frame. State in obj->data: the scale
 * speed, the scale, then the offset (x, y, z).
 */
void fx_spiky_flash_grow_small(struct PointModel *obj)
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
 * obj->mirrored is set) and grows it: the scale goes up by a fixed step every frame. State in obj->data: the
 * scale step, the scale, then the offset (x, y, z).
 */
void fx_spiky_flash_grow_medium(struct PointModel *obj)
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
