/* Effects 217 to 234: the flash, the sparks and the twinkles of a hit in blue, gold, green and red. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_steps.h"
#include "effect/point_model_turn_rem6.h"

void fx_blue_flash_shrink(struct PointModel *obj)
{
    POINT_SHRINK_EASE(obj, 32);
}

void fx_blue_spark_circle5_spread(struct PointModel *obj)
{
    MODEL_SPARKS(obj, 5);
}

void fx_white_twinkle_pair_spread(struct PointModel *obj)
{
    MODEL_SPREAD(obj, 2, 0, 64);
}

void fx_blue_spark_circle6_spread(struct PointModel *obj)
{
    MODEL_SPARKS(obj, 6);
}

void fx_white_twinkle_circle4_spread(struct PointModel *obj)
{
    MODEL_SPREAD(obj, 4, 32, 64);
}

void fx_blue_spark_circle8_spread_1(struct PointModel *obj)
{
    MODEL_SPARKS(obj, 8);
}

void fx_white_twinkle_circle6_spread(struct PointModel *obj)
{
    MODEL_SPREAD(obj, 6, 0, 64);
}

void fx_blue_rays_shrink(struct PointModel *obj)
{
    POINT_SHRINK_EASE(obj, 32);
}

void fx_blue_flash_shrink_large(struct PointModel *obj)
{
    POINT_SHRINK_EASE(obj, 16);
}

void fx_blue_spark_circle8_spread_2(struct PointModel *obj)
{
    MODEL_SPARKS(obj, 8);
}

void fx_white_twinkle_circle8_spread(struct PointModel *obj)
{
    MODEL_SPREAD(obj, 8, 0, 64);
}

void fx_gold_flash_shrink(struct PointModel *obj)
{
    POINT_SHRINK_EASE(obj, 32);
}

void fx_green_spark_pair_spread(struct PointModel *obj)
{
    MODEL_SPARKS(obj, 2);
}

void fx_red_spark_pair_spread(struct PointModel *obj)
{
    MODEL_SPARKS(obj, 2);
}

void fx_gold_twinkle_pair_spread(struct PointModel *obj)
{
    MODEL_SPREAD(obj, 2, 0, 64);
}

void fx_green_spark_circle3_spread(struct PointModel *obj)
{
    MODEL_SPARKS(obj, 3);
}

void fx_red_spark_circle3_spread(struct PointModel *obj)
{
    MODEL_SPARKS(obj, 3);
}

void fx_gold_twinkle_circle4_spread(struct PointModel *obj)
{
    MODEL_SPREAD(obj, 4, 32, 64);
}
