#ifndef GUARD_EFFECT_POINT_MODEL_BOUNCE_RISE_H
#define GUARD_EFFECT_POINT_MODEL_BOUNCE_RISE_H

#include "global.h"

struct PointModel;

/* Effects 140 to 148: coins that bounce away, swarms of bats. */

void fx_blue_coin_bounce_away(struct PointModel *obj);
void fx_coin_bounce_away(struct PointModel *obj);
void fx_coin_spray10_bounce(struct PointModel *obj);
void fx_coin_toss_bounce_short(struct PointModel *obj);
void fx_bat_ring3_swirl_up_fast(struct PointModel *obj);
void fx_bat_ring3_swirl_up_1(struct PointModel *obj);
void fx_bat_ring3_swirl_up_2(struct PointModel *obj);
void fx_bat_ring3_swirl_up_3(struct PointModel *obj);
void fx_bat_ring12_swirl_up(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_BOUNCE_RISE_H */
