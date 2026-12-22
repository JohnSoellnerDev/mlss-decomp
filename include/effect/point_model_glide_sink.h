#ifndef GUARD_EFFECT_POINT_MODEL_GLIDE_SINK_H
#define GUARD_EFFECT_POINT_MODEL_GLIDE_SINK_H

#include "global.h"

struct PointModel;

/* Gliding, sinking and falling-accelerating points, with spinning zoom bursts. */

void fx_pink_smoke_ring4_spread(struct PointModel *obj);
void fx_wiggler_walk(struct PointModel *obj);
void fx_glint_shrink(struct PointModel *obj);
void fx_sand_ball_grow(struct PointModel *obj);
void fx_sandoon_jump(struct PointModel *obj);
void fx_sandoon_land_turned(struct PointModel *obj);
void fx_sandoon_turn_over(struct PointModel *obj);
void fx_sandoon_jump_turned(struct PointModel *obj);
void fx_sandoon_land(struct PointModel *obj);
void fx_sandoon_turn_back(struct PointModel *obj);
void fx_smoke_ring8_swirl_small(struct PointModel *obj);
void fx_smoke_ring8_swirl_medium(struct PointModel *obj);
void fx_smoke_ring8_swirl_large(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_GLIDE_SINK_H */
