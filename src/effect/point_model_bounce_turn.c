/* Effects 49 to 56: bouncing rocks, a ring of orbs, hoops of smoke. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_steps.h"
#include "effect/point_model_bounce_turn.h"

/* The same with pieces of a fixed size; the hoop drifts backwards. */
#define MODEL_HOOP_DRIFT(obj, size)          \
    {                                        \
        u32 *data = obj->data;               \
        s32 zoom = *data++;                  \
        s32 zoomSpeed = *data++;             \
        s32 offsetX = *data++;               \
        struct Sprite *sprite = obj->sprite; \
                                             \
        MODEL_DRAW(obj, sprite, data, 8, {   \
            MODEL_SCALE(x, y, z, zoom);      \
            MODEL_ROTATE(y, z, 64);          \
            MODEL_ROTATE(z, x, 82);          \
            x += offsetX;                    \
        });                                  \
        zoom += zoomSpeed;                   \
        zoomSpeed = (zoomSpeed * 2) / 3;     \
        offsetX -= 0x80;                     \
        MODEL_SIZE_SPRITE(sprite, size);     \
        data = obj->data;                    \
        *data++ = zoom;                      \
        *data++ = zoomSpeed;                 \
        *data = offsetX;                     \
    }

/* Four rocks bounce away and roll, more slowly after each bounce. */
#define MODEL_ROCKS_BOUNCE(obj)                \
    {                                          \
        u32 *data = obj->data;                 \
        s32 zoom = *data++;                    \
        s32 zoomSpeed = *data++;               \
        s32 offsetY = *data++;                 \
        s32 speedY = *data++;                  \
        s32 rebound = *data++;                 \
        s32 turn = *data++;                    \
        s32 turnSpeed = *data++;               \
        struct Sprite *sprite = obj->sprite;   \
                                               \
        MODEL_DRAW(obj, sprite, data, 4, {     \
            MODEL_SCALE(x, y, z, zoom);        \
            MODEL_ROTATE(z, x, 40);            \
            MODEL_ROTATE(y, z, 16);            \
            y += offsetY;                      \
        });                                    \
        zoom += zoomSpeed;                     \
        offsetY += speedY;                     \
        speedY += 0x60;                        \
        if (offsetY > 0)                       \
        {                                      \
            zoomSpeed = zoomSpeed / 2;         \
            offsetY = 0;                       \
            MODEL_REBOUND(speedY, rebound, 2); \
            turnSpeed -= 2;                    \
            if (turnSpeed < 0)                 \
            {                                  \
                turnSpeed = 0;                 \
            }                                  \
        }                                      \
        turn += turnSpeed;                     \
        MODEL_TURN_SPRITE(obj, sprite, turn);  \
        MODEL_SIZE_SPRITE(sprite, 0x172);      \
        data = obj->data;                      \
        *data++ = zoom;                        \
        *data++ = zoomSpeed;                   \
        *data++ = offsetY;                     \
        *data++ = speedY;                      \
        *data++ = rebound;                     \
        *data++ = turn;                        \
        *data = turnSpeed;                     \
    }

/* A ring of four orbs, 24 pixels wide, moved by an offset. */
#define ORB_RING_DRAW(obj, data, offsetX, offsetY, spin) \
    MODEL_DRAW_STRAIGHT(obj, obj->sprite, data, 4, {     \
        x = x * 24;                                      \
        y = y * 24;                                      \
        z = z * 24;                                      \
        MODEL_ROTATE(z, x, spin);                        \
        MODEL_ROTATE(y, z, 12);                          \
        x += offsetX;                                    \
        y += offsetY;                                    \
    })

void fx_rock_ring4_bounce_high(struct PointModel *obj)
{
    MODEL_ROCKS_BOUNCE(obj);
}

void fx_rock_ring4_bounce_low(struct PointModel *obj)
{
    MODEL_ROCKS_BOUNCE(obj);
}

void fx_orb_ring4_rise(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 spin = *data++;

    ORB_RING_DRAW(obj, data, 0, offsetY, spin);
    offsetY -= 0x400;
    spin += 0xB;
    data = obj->data;
    *data++ = offsetY;
    *data = spin;
}

void fx_orb_ring4_turn(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 spin = *data++;

    ORB_RING_DRAW(obj, data, 0, offsetY, spin);
    spin += 0xB;
    data = obj->data;
    *data++ = offsetY;
    *data = spin;
}

void fx_orb_ring4_sink_right(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 spin = *data++;

    ORB_RING_DRAW(obj, data, offsetX, offsetY, spin);
    spin += 0xB;
    offsetX += 0x300;
    offsetY += 0x300;
    data = obj->data;
    *data++ = offsetX;
    *data++ = offsetY;
    *data = spin;
}

void fx_orb_ring4_rise_left(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 spin = *data++;

    ORB_RING_DRAW(obj, data, offsetX, offsetY, spin);
    spin += 0xB;
    offsetX -= 0x300;
    offsetY -= 0x300;
    data = obj->data;
    *data++ = offsetX;
    *data++ = offsetY;
    *data = spin;
}

void fx_smoke_hoop8_drift_large(struct PointModel *obj)
{
    MODEL_HOOP_DRIFT(obj, 0x160);
}

void fx_smoke_hoop8_drift_medium(struct PointModel *obj)
{
    MODEL_HOOP_DRIFT(obj, 0x140);
}
