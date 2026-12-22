/* Effects 245 to 256: the yellow hit flash, drops, turning discs. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_steps.h"
#include "effect/point_model_turn_step.h"

/* A circle of a fixed size that turns by spinSpeed. */
#define MODEL_CIRCLE_TURN(obj, spinSpeed)       \
    {                                           \
        u32 *data = obj->data;                  \
        s32 zoom = *data++;                     \
        s32 zoomSpeed = *data++;                \
        s32 spin = *data++;                     \
                                                \
        MODEL_DRAW(obj, obj->sprite, data, 4, { \
            MODEL_SCALE(x, y, z, zoom);         \
            MODEL_ROTATE(z, x, spin);           \
            MODEL_ROTATE(y, z, 64);             \
        });                                     \
        spin += spinSpeed;                      \
        data = obj->data;                       \
        *data++ = zoom;                         \
        *data++ = zoomSpeed;                    \
        *data = spin;                           \
    }

void fx_white_twinkle_circle4_turn(struct PointModel *obj)
{
    MODEL_CIRCLE_TURN(obj, -3);
}

void fx_gold_twinkle_circle4_turn(struct PointModel *obj)
{
    MODEL_CIRCLE_TURN(obj, 3);
}

void fx_yellow_rays_shrink(struct PointModel *obj)
{
    POINT_SHRINK_EASE(obj, 32);
}

void fx_yellow_flash_shrink(struct PointModel *obj)
{
    POINT_SHRINK_EASE(obj, 16);
}

void fx_yellow_spark_circle8_spread(struct PointModel *obj)
{
    MODEL_SPARKS(obj, 8);
}

void fx_yellow_twinkle_circle8_spread(struct PointModel *obj)
{
    MODEL_SPREAD(obj, 8, 0, 64);
}

void fx_green_smoke_ring4_spread(struct PointModel *obj)
{
    MODEL_SPREAD_RING(obj, 4, 0x118);
}

/* The word of its state fades but is not used. */
void fx_red_drops(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 unused = *data++;

    MODEL_DRAW_ONE(obj, obj->sprite, data);
    unused = (unused * 31) / 32;
    data = obj->data;
    *data = unused;
}

/* The word of its state fades but is not used. */
void fx_blue_drops(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 unused = *data++;

    MODEL_DRAW_ONE(obj, obj->sprite, data);
    unused = (unused * 31) / 32;
    data = obj->data;
    *data = unused;
}

/* Shrinks fast at first, then by 6 a frame. */
void fx_blue_disc_spin_shrink(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    s32 turn = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE(obj, sprite, data);
    size = size - shrink - 6;
    shrink /= 2;
    turn -= 6;
    MODEL_SIZE_SPRITE(sprite, size);
    MODEL_TURN_SPRITE(obj, sprite, turn);
    data = obj->data;
    *data++ = size;
    *data++ = shrink;
    *data = turn;
}

/* Grows; `shrink` starts below 0. */
void fx_red_disc_spin_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 shrink = *data++;
    s32 turn = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE(obj, sprite, data);
    size = size - shrink + 6;
    shrink = (shrink * 3) / 5;
    turn += 6;
    MODEL_SIZE_SPRITE(sprite, size);
    MODEL_TURN_SPRITE(obj, sprite, turn);
    data = obj->data;
    *data++ = size;
    *data++ = shrink;
    *data = turn;
}

void fx_star_twins_shrink_125(struct PointModel *obj)
{
    STAR_TWINS_SHRINK(obj, 0x140);
}
