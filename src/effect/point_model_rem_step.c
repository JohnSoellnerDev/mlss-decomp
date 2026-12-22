/* Effects 235 to 244: more hit flashes, gold and white. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_steps.h"
#include "effect/point_model_rem_step.h"

/* The same as POINT_SHRINK_EASE. */
#define SHRINK_SLOWLY(obj, den)                                  \
    {                                                            \
        u32 *data = obj->data;                                   \
        s32 size = *data++;                                      \
        s32 shrink = *data++;                                    \
        struct Sprite *sprite = obj->sprite;                     \
        s32 x, y, z;                                             \
        struct OamNode *oam;                                     \
        u32 partCount;                                           \
        u32 oamTaken;                                            \
        s32 i;                                                   \
        s32 *pointY;                                             \
                                                                 \
        MODEL_BEGIN(oam, partCount, oamTaken, sprite);           \
        for (i = 0; i < 1; i++)                                  \
        {                                                        \
            pointY = &y;                                         \
            MODEL_READ_POINT(x, *pointY, z, data);               \
            MODEL_PLACE(x, y, z, obj);                           \
            MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z); \
        }                                                        \
        MODEL_END(oam, oamTaken);                                \
        size -= shrink;                                          \
        shrink = (shrink * ((den) - 1)) / (den);                 \
        MODEL_SIZE_SPRITE(sprite, size);                         \
        data = obj->data;                                        \
        *data++ = size;                                          \
        *data = shrink;                                          \
    }

void fx_green_spark_circle4_spread_1(struct PointModel *obj)
{
    MODEL_SPARKS(obj, 4);
}

void fx_red_spark_circle4_spread_1(struct PointModel *obj)
{
    MODEL_SPARKS(obj, 4);
}

void fx_gold_twinkle_circle6_spread(struct PointModel *obj)
{
    MODEL_SPREAD(obj, 6, 0, 64);
}

void fx_gold_rays_shrink(struct PointModel *obj)
{
    POINT_SHRINK_EASE(obj, 32);
}

void fx_gold_flash_shrink_large(struct PointModel *obj)
{
    POINT_SHRINK_EASE(obj, 16);
}

void fx_green_spark_circle4_spread_2(struct PointModel *obj)
{
    MODEL_SPARKS(obj, 4);
}

void fx_red_spark_circle4_spread_2(struct PointModel *obj)
{
    MODEL_SPARKS(obj, 4);
}

void fx_gold_twinkle_circle8_spread(struct PointModel *obj)
{
    MODEL_SPREAD(obj, 8, 0, 64);
}

void fx_white_rays_shrink(struct PointModel *obj)
{
    SHRINK_SLOWLY(obj, 28);
}

void fx_white_ring_shrink(struct PointModel *obj)
{
    SHRINK_SLOWLY(obj, 22);
}
