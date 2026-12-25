#ifndef GUARD_EFFECT_POINT_MODEL_STEPS_H
#define GUARD_EFFECT_POINT_MODEL_STEPS_H

#include "effect/point_model.h"

/* The steps that several effects share: each draws the model where its state says and moves the state on by a
 * frame. The names point_... are for models of one piece. The state is the locals that are read from
 * obj->data, in this order; the start states (gFx...Start) give them their first values. Sizes, zooms and
 * offsets are 8.8 fixed point, angles 0x100 to a full turn. */

/* Draws the piece as it is. */
static inline void point_draw(struct PointModel *obj)
{
    u32 *data = obj->data;

    MODEL_DRAW_ONE(obj, obj->sprite, data);
}

/* Draws the piece at a fixed size, moved by offsetY. */
static inline void point_draw_sized(struct PointModel *obj, s32 offsetY, s32 size)
{
    u32 *data = obj->data;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE_AT(obj, sprite, data, 0, offsetY);
    MODEL_SIZE_SPRITE(sprite, size);
}

/* The piece grows by a fixed step. */
static inline void point_grow(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 growth = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE(obj, sprite, data);
    size += growth;
    MODEL_SIZE_SPRITE(sprite, size);
    data = obj->data;
    *data++ = growth;
    *data = size;
}

/* The piece grows (or shrinks) by the step its effect gives. */
static inline void point_resize(struct PointModel *obj, s32 step)
{
    u32 *data = obj->data;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE(obj, sprite, data);
    size += step;
    MODEL_SIZE_SPRITE(sprite, size);
    data = obj->data;
    *data = size;
}

/* The piece shrinks by 1/256 a frame, from startSize. */
#define POINT_SHRINK(obj, startSize)                  \
    {                                                 \
        u32 *data = obj->data;                        \
        s32 age = *data++;                            \
        struct Sprite *sprite = obj->sprite;          \
                                                      \
        MODEL_DRAW_ONE(obj, sprite, data);            \
        age++;                                        \
        MODEL_SIZE_SPRITE(sprite, (startSize) - age); \
        data = obj->data;                             \
        *data = age;                                  \
    }

/* The same for a picture of two stars; the first word of its state is not used. */
#define STAR_TWINS_SHRINK(obj, startSize)             \
    {                                                 \
        u32 *data = obj->data;                        \
        s32 unused = *data++;                         \
        s32 age = *data++;                            \
        struct Sprite *sprite = obj->sprite;          \
                                                      \
        MODEL_DRAW_ONE(obj, sprite, data);            \
        age++;                                        \
        MODEL_SIZE_SPRITE(sprite, (startSize) - age); \
        data = obj->data;                             \
        *data++ = unused;                             \
        *data = age;                                  \
    }

/* The piece shrinks, more slowly each frame: the step falls to (den - 1) / den. */
#define POINT_SHRINK_EASE(obj, den)              \
    {                                            \
        u32 *data = obj->data;                   \
        s32 size = *data++;                      \
        s32 shrink = *data++;                    \
        struct Sprite *sprite = obj->sprite;     \
                                                 \
        MODEL_DRAW_ONE(obj, sprite, data);       \
        size -= shrink;                          \
        shrink = (shrink * ((den) - 1)) / (den); \
        MODEL_SIZE_SPRITE(sprite, size);         \
        data = obj->data;                        \
        *data++ = size;                          \
        *data = shrink;                          \
    }

/* A ball of energy: it grows to 1.5 times its size, shrinks back to its size and stays so. */
static inline void point_charge(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 growth = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE(obj, sprite, data);
    size += growth;
    if (size > FIXED(1.5))
        growth--;
    if (growth < 0 && size < 256)
        size = FIXED(1);

    MODEL_SIZE_SPRITE(sprite, size);
    data = obj->data;
    *data++ = size;
    *data = growth;
}

/* A stretched piece that moves up or down at a constant speed. */
static inline void point_rise(struct PointModel *obj, s32 width, s32 height)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE_AT(obj, sprite, data, 0, offsetY);
    offsetY += speedY;
    sprite->scaleX = width;
    sprite->scaleY = height;
    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

/* The piece falls and bounces on the spot, lower each time. */
static inline void point_bounce(struct PointModel *obj)
{
    s32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;

    MODEL_DRAW_ONE_AT(obj, obj->sprite, data, 0, offsetY);
    offsetY += speedY;
    speedY += FIXED(0.25);

    if (offsetY > 0)
    {
        offsetY = 0;
        MODEL_REBOUND(speedY, rebound, 1);
    }

    data = obj->data;
    *data++ = offsetY;
    *data++ = speedY;
    *data = rebound;
}

/* The same for a piece that turns as it flies: something that was knocked out of a hand. */
static inline void point_bounce_away(struct PointModel *obj, s32 turnSpeed)
{
    s32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
    s32 turn = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE_AT(obj, sprite, data, offsetX, offsetY);
    offsetX += speedX;
    offsetY += speedY;
    speedY += FIXED(0.25);

    if (offsetY > 0)
    {
        speedX /= 2;
        offsetY = 0;
        MODEL_REBOUND(speedY, rebound, 1);
    }

    turn += turnSpeed;
    MODEL_TURN_SPRITE(obj, sprite, turn);
    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data++ = speedY;
    *data++ = rebound;
    *data = turn;
}

/* The piece turns as it flies in an arc. */
static inline void point_fly_turning(struct PointModel *obj, s32 gravity, s32 turnSpeed)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 turn = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE_AT(obj, sprite, data, offsetX, offsetY);
    offsetX += speedX;
    offsetY += speedY;
    speedY += gravity;
    turn += turnSpeed;
    MODEL_TURN_SPRITE(obj, sprite, turn);

    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data++ = speedY;
    *data = turn;
}

/* The pieces fly apart and slow down quickly, to 2/3 of the speed each frame. */
#define MODEL_SPREAD(obj, count, yaw, tilt)         \
    {                                               \
        u32 *data = obj->data;                      \
        s32 zoom = *data++;                         \
        s32 zoomSpeed = *data++;                    \
                                                    \
        MODEL_DRAW(obj, obj->sprite, data, count, { \
            MODEL_SCALE(x, y, z, zoom);             \
            MODEL_ROTATE(z, x, yaw);                \
            MODEL_ROTATE(y, z, tilt);               \
        });                                         \
        zoom += zoomSpeed;                          \
        zoomSpeed = (zoomSpeed * 2) / 3;            \
        data = obj->data;                           \
        *data++ = zoom;                             \
        *data = zoomSpeed;                          \
    }

/* The same for a model `lift` above the object, whose pieces slow down to (den - 1) / den. */
#define MODEL_SPREAD_EASE(obj, count, tilt, lift, den) \
    {                                                  \
        u32 *data = obj->data;                         \
        s32 zoom = *data++;                            \
        s32 zoomSpeed = *data++;                       \
                                                       \
        MODEL_DRAW(obj, obj->sprite, data, count, {    \
            MODEL_SCALE(x, y, z, zoom);                \
            MODEL_ROTATE(y, z, tilt);                  \
            y -= lift;                                 \
        });                                            \
        zoom += zoomSpeed;                             \
        zoomSpeed = (zoomSpeed * ((den) - 1)) / (den); \
        data = obj->data;                              \
        *data++ = zoom;                                \
        *data = zoomSpeed;                             \
    }

/* The same for pieces of a fixed size, not lifted. */
#define MODEL_SPREAD_SIZED(obj, count, tilt, den, size) \
    {                                                   \
        u32 *data = obj->data;                          \
        s32 zoom = *data++;                             \
        s32 zoomSpeed = *data++;                        \
        struct Sprite *sprite = obj->sprite;            \
                                                        \
        MODEL_DRAW(obj, sprite, data, count, {          \
            MODEL_SCALE(x, y, z, zoom);                 \
            MODEL_ROTATE(y, z, tilt);                   \
        });                                             \
        zoom += zoomSpeed;                              \
        zoomSpeed = (zoomSpeed * ((den) - 1)) / (den);  \
        MODEL_SIZE_SPRITE(sprite, size);                \
        data = obj->data;                               \
        *data++ = zoom;                                 \
        *data = zoomSpeed;                              \
    }

/* Four large pieces fly apart in the diagonals. */
#define MODEL_SPREAD_DIAGONAL(obj)           \
    {                                        \
        u32 *data = obj->data;               \
        s32 zoom = *data++;                  \
        s32 zoomSpeed = *data++;             \
        struct Sprite *sprite = obj->sprite; \
                                             \
        MODEL_DRAW(obj, sprite, data, 4, {   \
            MODEL_SCALE(x, y, z, zoom);      \
            MODEL_ROTATE(y, z, 64);          \
            MODEL_ROTATE(x, y, 32);          \
        });                                  \
        zoom += zoomSpeed;                   \
        zoomSpeed = (zoomSpeed * 7) / 8;     \
        MODEL_SIZE_SPRITE(sprite, FIXED(2)); \
        data = obj->data;                    \
        *data++ = zoom;                      \
        *data = zoomSpeed;                   \
    }

/* A ring of pieces of a fixed size spreads 8 pixels above the object. */
#define MODEL_SPREAD_RING(obj, count, size)    \
    {                                          \
        u32 *data = obj->data;                 \
        s32 zoom = *data++;                    \
        s32 zoomSpeed = *data++;               \
        s32 spin = *data++;                    \
        struct Sprite *sprite = obj->sprite;   \
                                               \
        MODEL_DRAW(obj, sprite, data, count, { \
            MODEL_SCALE(x, y, z, zoom);        \
            MODEL_ROTATE(z, x, spin);          \
            MODEL_ROTATE(y, z, 12);            \
            y -= PIXELS(8);                    \
        });                                    \
        zoom += zoomSpeed;                     \
        zoomSpeed = (zoomSpeed * 7) / 8;       \
        MODEL_SIZE_SPRITE(sprite, size);       \
        data = obj->data;                      \
        *data++ = zoom;                        \
        *data++ = zoomSpeed;                   \
        *data = spin;                          \
    }

/* Sparks of a hit: they fly apart in a turning circle and shrink. */
#define MODEL_SPARKS(obj, count)               \
    {                                          \
        u32 *data = obj->data;                 \
        s32 zoom = *data++;                    \
        s32 zoomSpeed = *data++;               \
        s32 spin = *data++;                    \
        s32 size = *data++;                    \
        struct Sprite *sprite = obj->sprite;   \
                                               \
        MODEL_DRAW(obj, sprite, data, count, { \
            MODEL_SCALE(x, y, z, zoom);        \
            MODEL_ROTATE(z, x, spin);          \
            MODEL_ROTATE(y, z, 64);            \
        });                                    \
        zoom += zoomSpeed;                     \
        zoomSpeed = (zoomSpeed * 6) / 7;       \
        spin -= 4;                             \
        size -= 6;                             \
        MODEL_SIZE_SPRITE(sprite, size);       \
        data = obj->data;                      \
        *data++ = zoom;                        \
        *data++ = zoomSpeed;                   \
        *data++ = spin;                        \
        *data = size;                          \
    }

/* Six pieces fly apart in a circle that turns, and grow to twice their size. */
#define MODEL_SPREAD_GROWING(obj)            \
    {                                        \
        u32 *data = obj->data;               \
        s32 zoom = *data++;                  \
        s32 zoomSpeed = *data++;             \
        s32 spin = *data++;                  \
        s32 size = *data++;                  \
        struct Sprite *sprite = obj->sprite; \
                                             \
        MODEL_DRAW(obj, sprite, data, 6, {   \
            MODEL_SCALE(x, y, z, zoom);      \
            MODEL_ROTATE(z, x, spin);        \
            MODEL_ROTATE(y, z, 64);          \
        });                                  \
        zoom += zoomSpeed;                   \
        spin -= 3;                           \
                                             \
        size += 8;                           \
        if (size > FIXED(2))                 \
        {                                    \
            size = FIXED(2);                 \
        }                                    \
                                             \
        MODEL_SIZE_SPRITE(sprite, size);     \
        data = obj->data;                    \
        *data++ = zoom;                      \
        *data++ = zoomSpeed;                 \
        *data++ = spin;                      \
        *data = size;                        \
    }

/* A slanted ring that spins as it spreads. Its pieces turn and shrink faster and faster, from startSize. */
#define MODEL_SPIN_RING(obj, count, slant, den, startSize) \
    {                                                      \
        u32 *data = obj->data;                             \
        s32 zoom = *data++;                                \
        s32 zoomSpeed = *data++;                           \
        s32 shrink = *data++;                              \
        s32 shrinkSpeed = *data++;                         \
        s32 spin = *data++;                                \
        struct Sprite *sprite = obj->sprite;               \
                                                           \
        MODEL_DRAW(obj, sprite, data, count, {             \
            MODEL_SCALE(x, y, z, zoom);                    \
            MODEL_ROTATE(z, x, spin);                      \
            MODEL_ROTATE(y, z, 16);                        \
            MODEL_ROTATE(x, y, slant);                     \
        });                                                \
        zoom += zoomSpeed;                                 \
        zoomSpeed = (zoomSpeed * ((den) - 1)) / (den);     \
        shrink += shrinkSpeed;                             \
        shrinkSpeed++;                                     \
        spin += 6;                                         \
        MODEL_TURN_SPRITE_BY(obj, sprite, shrink, 8);      \
        MODEL_SIZE_SPRITE(sprite, (startSize) - shrink);   \
        data = obj->data;                                  \
        *data++ = zoom;                                    \
        *data++ = zoomSpeed;                               \
        *data++ = shrink;                                  \
        *data++ = shrinkSpeed;                             \
        *data = spin;                                      \
    }

/* The same for a hoop. */
#define MODEL_SPIN_HOOP(obj, count, den, startSize)      \
    {                                                    \
        u32 *data = obj->data;                           \
        s32 zoom = *data++;                              \
        s32 zoomSpeed = *data++;                         \
        s32 shrink = *data++;                            \
        s32 shrinkSpeed = *data++;                       \
        s32 spin = *data++;                              \
        struct Sprite *sprite = obj->sprite;             \
                                                         \
        MODEL_DRAW(obj, sprite, data, count, {           \
            MODEL_SCALE(x, y, z, zoom);                  \
            MODEL_ROTATE(y, z, 48);                      \
            MODEL_ROTATE(z, x, 82);                      \
            MODEL_ROTATE(x, y, spin);                    \
        });                                              \
        zoom += zoomSpeed;                               \
        zoomSpeed = (zoomSpeed * ((den) - 1)) / (den);   \
        shrink += shrinkSpeed;                           \
        shrinkSpeed++;                                   \
        spin += 6;                                       \
        MODEL_TURN_SPRITE_BY(obj, sprite, shrink, 8);    \
        MODEL_SIZE_SPRITE(sprite, (startSize) - shrink); \
        data = obj->data;                                \
        *data++ = zoom;                                  \
        *data++ = zoomSpeed;                             \
        *data++ = shrink;                                \
        *data++ = shrinkSpeed;                           \
        *data = spin;                                    \
    }

/* A ring that spreads and spins as it rises. */
#define MODEL_SWIRL_UP(obj, count, spinSpeed, riseSpeed) \
    {                                                    \
        u32 *data = obj->data;                           \
        s32 zoom = *data++;                              \
        s32 zoomSpeed = *data++;                         \
        s32 spin = *data++;                              \
        s32 offsetY = *data++;                           \
                                                         \
        MODEL_DRAW(obj, obj->sprite, data, count, {      \
            MODEL_SCALE(x, y, z, zoom);                  \
            MODEL_ROTATE(z, x, spin);                    \
            MODEL_ROTATE(y, z, 12);                      \
            y += offsetY;                                \
        });                                              \
        zoom += zoomSpeed;                               \
        zoomSpeed = (zoomSpeed * 7) / 8;                 \
        spin += spinSpeed;                               \
        offsetY -= riseSpeed;                            \
        data = obj->data;                                \
        *data++ = zoom;                                  \
        *data++ = zoomSpeed;                             \
        *data++ = spin;                                  \
        *data = offsetY;                                 \
    }

/* A ring that spreads and hops up. */
#define MODEL_HOP(obj, count)                       \
    {                                               \
        u32 *data = obj->data;                      \
        s32 zoom = *data++;                         \
        s32 zoomSpeed = *data++;                    \
        s32 spin = *data++;                         \
        s32 offsetY = *data++;                      \
        s32 speedY = *data++;                       \
                                                    \
        MODEL_DRAW(obj, obj->sprite, data, count, { \
            MODEL_SCALE(x, y, z, zoom);             \
            MODEL_ROTATE(z, x, spin);               \
            MODEL_ROTATE(y, z, 12);                 \
            y += offsetY;                           \
        });                                         \
        zoom += zoomSpeed;                          \
        zoomSpeed -= FIXED(0.08);                   \
        spin += 1;                                  \
        offsetY += speedY;                          \
        speedY += FIXED(0.375);                     \
        data = obj->data;                           \
        *data++ = zoom;                             \
        *data++ = zoomSpeed;                        \
        *data++ = spin;                             \
        *data++ = offsetY;                          \
        *data = speedY;                             \
    }

/* Two pieces orbit the object, back and forth: the angle is on a spring that pulls it to 0. */
#define MODEL_ORBIT(obj)                        \
    {                                           \
        u32 *data = obj->data;                  \
        s32 zoom = *data++;                     \
        s32 spin = *data++;                     \
        s32 spinSpeed = *data++;                \
                                                \
        MODEL_DRAW(obj, obj->sprite, data, 2, { \
            MODEL_SCALE(x, y, z, zoom);         \
            MODEL_ROTATE(z, x, spin);           \
            MODEL_ROTATE(y, z, 12);             \
            y += spin;                          \
        });                                     \
        spin += spinSpeed;                      \
        spinSpeed -= spin / 128;                \
        data = obj->data;                       \
        *data++ = zoom;                         \
        *data++ = spin;                         \
        *data = spinSpeed;                      \
    }

/* Five pieces of something that breaks fly apart in arcs and shrink faster and faster. */
static inline void model_spray(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW(obj, sprite, data, 5, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        x = offsetX + x;
        y += offsetY;
    });

    zoom += FIXED(4);
    offsetY += speedY;
    speedY += FIXED(0.375);
    shrink += shrinkSpeed;
    shrinkSpeed++;
    MODEL_SIZE_SPRITE(sprite, 160 - shrink);

    data = obj->data;
    *data++ = zoom;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data++ = offsetX;
    *data++ = offsetY;
    *data = speedY;
}

/* Five specks spin towards the object from the side. */
#define MODEL_CONVERGE(obj)                     \
    {                                           \
        u32 *data = obj->data;                  \
        s32 zoom = *data++;                     \
        s32 zoomSpeed = *data++;                \
        s32 spin = *data++;                     \
        s32 offsetX = *data++;                  \
        s32 speedX = *data++;                   \
                                                \
        MODEL_DRAW(obj, obj->sprite, data, 5, { \
            MODEL_SCALE(x, y, z, zoom);         \
            MODEL_ROTATE(z, x, spin);           \
            MODEL_ROTATE(y, z, 16);             \
            MODEL_ROTATE(x, y, 64);             \
            x += offsetX;                       \
        });                                     \
        zoom -= zoomSpeed;                      \
        spin += 8;                              \
        offsetX -= speedX;                      \
        data = obj->data;                       \
        *data++ = zoom;                         \
        *data++ = zoomSpeed;                    \
        *data++ = spin;                         \
        *data++ = offsetX;                      \
        *data = speedX;                         \
    }

#endif /* GUARD_EFFECT_POINT_MODEL_STEPS_H */
