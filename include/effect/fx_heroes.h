#ifndef GUARD_EFFECT_FX_HEROES_H
#define GUARD_EFFECT_FX_HEROES_H

#include "global.h"

struct PointModel;

void fx_puff_pair_tiny(struct PointModel *obj);
void fx_puff_pair_small(struct PointModel *obj);
void fx_puff_pair_medium(struct PointModel *obj);
void fx_puff_pair_large(struct PointModel *obj);

void fx_star_toss_shrink(struct PointModel *obj);
void fx_star_toss_shrink_flip(struct PointModel *obj);
void fx_star_circle4_spread(struct PointModel *obj);
void fx_star_pair_spread(struct PointModel *obj);
void fx_flame_wisp(struct PointModel *obj);
void fx_star_fork(struct PointModel *obj);
void fx_star_fork_flip(struct PointModel *obj);

void fx_ice_drops(struct PointModel *obj);
void fx_puff_ring5_spread(struct PointModel *obj);
void fx_star_hoop5_spin_100(struct PointModel *obj);
void fx_star_hoop5_spin_150(struct PointModel *obj);
void fx_star_hoop6_spin_200(struct PointModel *obj);

void fx_star_slide_100(struct PointModel *obj);
void fx_star_slide_100_flip(struct PointModel *obj);
void fx_star_slide_150(struct PointModel *obj);
void fx_star_slide_150_flip(struct PointModel *obj);
void fx_star_slide_200(struct PointModel *obj);
void fx_star_slide_200_flip(struct PointModel *obj);
void fx_star_rise(struct PointModel *obj);
void fx_star_rise_shrink(struct PointModel *obj);

void fx_puff_ring4_spin_125(struct PointModel *obj);
void fx_puff_ring6_spin(struct PointModel *obj);

void fx_puff_shrink_100(struct PointModel *obj);
void fx_puff_shrink_125(struct PointModel *obj);
void fx_puff_shrink_150(struct PointModel *obj);
void fx_puff_shrink_175(struct PointModel *obj);

void fx_star_ring5_spin_100(struct PointModel *obj);
void fx_star_ring5_spin_175(struct PointModel *obj);
void fx_star_ring5_spin_200(struct PointModel *obj);
void fx_puff_ring5_spin_125(struct PointModel *obj);
void fx_puff_ring4_spin_150(struct PointModel *obj);
void fx_puff_ring5_spin_175(struct PointModel *obj);

void fx_puff_ring5_turn_small(struct PointModel *obj);
void fx_puff_ring5_turn_large(struct PointModel *obj);
void fx_puff_ring6_turn(struct PointModel *obj);

void spawn_fx_puff_ring6_turn(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_puff_ring5_turn_large(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_puff_ring5_turn_small(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_puff_ring5_spin_175(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_puff_ring4_spin_150(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_puff_ring5_spin_125(u32 x, u32 y, u32 z, u32 mirrored);

void spawn_fx_star_ring5_spin_200(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_ring5_spin_175(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_ring5_spin_100(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_puff_shrink_175(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_puff_shrink_150(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_puff_shrink_125(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_puff_shrink_100(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_puff_ring6_spin(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_puff_ring4_spin_125(u32 x, u32 y, u32 z, u32 mirrored);

void spawn_fx_star_rise_shrink(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_rise(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_slide_200_flip(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_slide_200(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_slide_150_flip(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_slide_150(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_slide_100_flip(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_slide_100(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_hoop6_spin_200(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_hoop5_spin_150(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_hoop5_spin_100(u32 x, u32 y, u32 z, u32 mirrored);

void spawn_fx_puff_ring5_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_ice_drops(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_fork_flip(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_fork(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_flame_wisp(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_pair_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_toss_shrink_flip(u32 x, u32 y, u32 z, u32 mirrored);

void spawn_fx_star_toss_shrink(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_puff_pair_large(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_puff_pair_medium(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_puff_pair_small(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_puff_pair_tiny(u32 x, u32 y, u32 z, u32 mirrored);

void fx_white_disc_grow(struct PointModel *obj);

#endif /* GUARD_EFFECT_FX_HEROES_H */
