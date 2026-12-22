/* Effects 102 to 114: smoke, the Wiggler, and Sandoon's jumps. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_steps.h"
#include "effect/point_model_glide_sink.h"

/* The piece jumps or falls: its speed grows by half a pixel a frame. */
static inline void point_jump(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;

    MODEL_DRAW_ONE_AT(obj, obj->sprite, data, 0, offsetY);
    offsetY += speedY;
    speedY += 0x80;
    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

/* The piece turns in the air. */
static inline void point_turn(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 turn = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE_AT(obj, sprite, data, 0, offsetY);
    turn += 8;
    MODEL_TURN_SPRITE(obj, sprite, turn);
    data = obj->data;
    *data++ = offsetY;
    *data = turn;
}

/* The same for a ring that turns. */
#define MODEL_SWIRL(obj, size)               \
    {                                        \
        u32 *data = obj->data;               \
        s32 zoom = *data++;                  \
        s32 zoomSpeed = *data++;             \
        s32 spin = *data++;                  \
        struct Sprite *sprite = obj->sprite; \
                                             \
        MODEL_DRAW(obj, sprite, data, 8, {   \
            MODEL_SCALE(x, y, z, zoom);      \
            MODEL_ROTATE(z, x, spin);        \
            MODEL_ROTATE(y, z, 12);          \
            y -= 0x800;                      \
        });                                  \
        zoom += zoomSpeed;                   \
        zoomSpeed = (zoomSpeed * 7) / 8;     \
        spin += 0x12;                        \
        MODEL_SIZE_SPRITE(sprite, size);     \
        data = obj->data;                    \
        *data++ = zoom;                      \
        *data++ = zoomSpeed;                 \
        *data = spin;                        \
    }

void fx_pink_smoke_ring4_spread(struct PointModel *obj)
{
    MODEL_SPREAD_RING(obj, 4, 0x200);
}

void fx_wiggler_walk(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;

    MODEL_DRAW_ONE_AT(obj, obj->sprite, data, offsetX, 0);
    offsetX += speedX;
    data = obj->data;
    *data++ = offsetX;
    *data = speedX;
}

void fx_glint_shrink(struct PointModel *obj)
{
    point_resize(obj, -0x20);
}

void fx_sand_ball_grow(struct PointModel *obj)
{
    point_resize(obj, 4);
}

void fx_sandoon_jump(struct PointModel *obj)
{
    point_jump(obj);
}

void fx_sandoon_land_turned(struct PointModel *obj)
{
    point_jump(obj);
}

void fx_sandoon_turn_over(struct PointModel *obj)
{
    point_turn(obj);
}

void fx_sandoon_jump_turned(struct PointModel *obj)
{
    point_jump(obj);
}

void fx_sandoon_land(struct PointModel *obj)
{
    point_jump(obj);
}

void fx_sandoon_turn_back(struct PointModel *obj)
{
    point_turn(obj);
}

void fx_smoke_ring8_swirl_small(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;

    MODEL_DRAW(obj, obj->sprite, data, 8, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y -= 0x800;
    });
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    spin += 0x12;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

void fx_smoke_ring8_swirl_medium(struct PointModel *obj)
{
    MODEL_SWIRL(obj, 0x180);
}

void fx_smoke_ring8_swirl_large(struct PointModel *obj)
{
    MODEL_SWIRL(obj, 0x200);
}
