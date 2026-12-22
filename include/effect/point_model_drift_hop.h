#ifndef GUARD_EFFECT_POINT_MODEL_DRIFT_HOP_H
#define GUARD_EFFECT_POINT_MODEL_DRIFT_HOP_H

#include "global.h"

struct PointModel;

/* Effects 172 to 185: bubbles, weapons and caps that are knocked away, fireballs. */

void fx_bubble_spout_medium(struct PointModel *obj);
void fx_bubble_spout_small(struct PointModel *obj);
void fx_heart_rise(struct PointModel *obj);
void fx_club_bounce_away(struct PointModel *obj);
void fx_hammer_bounce_away(struct PointModel *obj);
void fx_gold_hammer_bounce_away(struct PointModel *obj);
void fx_beanie_sucked_in(struct PointModel *obj);
void fx_speck_ring5_converge(struct PointModel *obj);
void fx_fireball_fly_up_1(struct PointModel *obj);
void fx_fireball_fly_up_2(struct PointModel *obj);
void fx_purple_fireball_fly_up(struct PointModel *obj);
void fx_red_oho_jee_bounce(struct PointModel *obj);
void fx_blue_oho_jee_bounce(struct PointModel *obj);
void fx_beanie_knocked_up(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_DRIFT_HOP_H */
