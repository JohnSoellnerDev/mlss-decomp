/* Effects 123 to 129: tumbling balls of stars and flames. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_steps.h"
#include "effect/point_model_jump_spring.h"

/* A ball that grows while it tumbles around all three axes, `lift` above the object: MODEL_DRAW with a zoom
 * of spin * 0x60 + 0x800 and turns by spin * 2, spin and spin / 4. */
#define TUMBLE_DRAW(obj, sprite, data, count, spin, lift)                       \
    {                                                                           \
        s32 x, y, z;                                                            \
        struct OamNode *oam;                                                    \
        u32 partCount;                                                          \
        u32 oamTaken;                                                           \
        s32 i;                                                                  \
        s32 t;                                                                  \
        s32 u;                                                                  \
                                                                                \
        MODEL_BEGIN(oam, partCount, oamTaken, sprite);                          \
        for (i = 0; i < count; i++)                                             \
        {                                                                       \
            s32 oldX;                                                           \
                                                                                \
            MODEL_READ_POINT(x, y, z, data);                                    \
            t = spin * 0x60 + 0x800;                                            \
            u = x * t / 0x100;                                                  \
            x = u;                                                              \
            y = y * t / 0x100;                                                  \
            z = z * t / 0x100;                                                  \
            MODEL_ROTATE(z, x, spin * 2);                                       \
            MODEL_ROTATE(y, z, spin);                                           \
            oldX = x;                                                           \
            t = oldX * MODEL_COS(spin / 4);                                     \
            x = (t - MODEL_SIN(spin / 4) * y) / 0x100;                          \
            y = (y * MODEL_COS(spin / 4) + MODEL_SIN(spin / 4) * oldX) / 0x100; \
            y -= lift;                                                          \
            if (obj->mirrored)                                                  \
            {                                                                   \
                u = obj->x;                                                     \
                x = u - x / 0x100;                                              \
            }                                                                   \
            else                                                                \
            {                                                                   \
                u = obj->x;                                                     \
                x = u + x / 0x100;                                              \
            }                                                                   \
            y = obj->y + y / 0x100;                                             \
            z = obj->z + z / 0x100;                                             \
            model_point_to_screen(&x, &y, &z);                                  \
            MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);                \
        }                                                                       \
        MODEL_END(oam, oamTaken);                                               \
    }

void fx_small_star_ring8_hop(struct PointModel *obj)
{
    MODEL_HOP(obj, 8);
}

void fx_small_star_pair_spiral_up(struct PointModel *obj)
{
    s32 *data = obj->data;
    s32 offsetY = *data++;
    s32 spin = *data++;

    MODEL_DRAW(obj, obj->sprite, data, 2, {
        x = x * 24;
        y = y * 24;
        z = z * 24;
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y += offsetY;
    });
    offsetY -= 0x100;
    spin += 0xC;
    data = obj->data;
    *data++ = offsetY;
    *data = spin;
}

void fx_small_flame_ball10_tumble(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 spin = *data++;

    TUMBLE_DRAW(obj, obj->sprite, data, 10, spin, 0x800);
    spin += 2;
    data = obj->data;
    *data = spin;
}

void fx_flame_ball8_tumble(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 spin = *data++;

    TUMBLE_DRAW(obj, obj->sprite, data, 8, spin, 0x800);
    spin += 2;
    data = obj->data;
    *data = spin;
}

void fx_flame_ball8_tumble_large(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 spin = *data++;
    struct Sprite *sprite = obj->sprite;

    TUMBLE_DRAW(obj, sprite, data, 8, spin, 0);
    spin += 2;
    MODEL_SIZE_SPRITE(sprite, 0x200);
    data = obj->data;
    *data = spin;
}

void fx_small_star_ball8_tumble(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 spin = *data++;
    struct Sprite *sprite = obj->sprite;

    TUMBLE_DRAW(obj, sprite, data, 8, spin, 0xC00);
    spin += 2;
    sprite->rotation = (obj->mirrored ? -spin : spin) << 9;
    MODEL_SIZE_SPRITE(sprite, 0x1F0);
    data = obj->data;
    *data = spin;
}

void fx_flame_pair_orbit_16(struct PointModel *obj)
{
    MODEL_ORBIT(obj);
}
