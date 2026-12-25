#ifndef GUARD_EFFECT_FX_FLASHES_H
#define GUARD_EFFECT_FX_FLASHES_H

#include "global.h"

struct PointModel;

void fx_blue_flash_shrink(struct PointModel *obj);
void fx_blue_spark_circle5_spread(struct PointModel *obj);
void fx_white_twinkle_pair_spread(struct PointModel *obj);
void fx_blue_spark_circle6_spread(struct PointModel *obj);
void fx_white_twinkle_circle4_spread(struct PointModel *obj);
void fx_blue_spark_circle8_spread_1(struct PointModel *obj);
void fx_white_twinkle_circle6_spread(struct PointModel *obj);

void fx_blue_rays_shrink(struct PointModel *obj);
void fx_blue_flash_shrink_large(struct PointModel *obj);
void fx_blue_spark_circle8_spread_2(struct PointModel *obj);
void fx_white_twinkle_circle8_spread(struct PointModel *obj);

void fx_gold_flash_shrink(struct PointModel *obj);
void fx_green_spark_pair_spread(struct PointModel *obj);
void fx_red_spark_pair_spread(struct PointModel *obj);
void fx_gold_twinkle_pair_spread(struct PointModel *obj);
void fx_green_spark_circle3_spread(struct PointModel *obj);
void fx_red_spark_circle3_spread(struct PointModel *obj);
void fx_gold_twinkle_circle4_spread(struct PointModel *obj);

void fx_green_spark_circle4_spread_1(struct PointModel *obj);
void fx_red_spark_circle4_spread_1(struct PointModel *obj);
void fx_gold_twinkle_circle6_spread(struct PointModel *obj);
void fx_gold_rays_shrink(struct PointModel *obj);
void fx_gold_flash_shrink_large(struct PointModel *obj);
void fx_green_spark_circle4_spread_2(struct PointModel *obj);
void fx_red_spark_circle4_spread_2(struct PointModel *obj);
void fx_gold_twinkle_circle8_spread(struct PointModel *obj);
void fx_white_rays_shrink(struct PointModel *obj);
void fx_white_ring_shrink(struct PointModel *obj);

void fx_white_twinkle_circle4_turn(struct PointModel *obj);
void fx_gold_twinkle_circle4_turn(struct PointModel *obj);
void fx_yellow_rays_shrink(struct PointModel *obj);
void fx_yellow_flash_shrink(struct PointModel *obj);
void fx_yellow_spark_circle8_spread(struct PointModel *obj);
void fx_yellow_twinkle_circle8_spread(struct PointModel *obj);
void fx_green_smoke_ring4_spread(struct PointModel *obj);
void fx_red_drops(struct PointModel *obj);
void fx_blue_drops(struct PointModel *obj);
void fx_blue_disc_spin_shrink(struct PointModel *obj);
void fx_red_disc_spin_grow(struct PointModel *obj);
void fx_star_twins_shrink_125(struct PointModel *obj);

void fx_star_twins_shrink_125_flip(struct PointModel *obj);
void fx_star_twins_shrink_140(struct PointModel *obj);
void fx_star_twins_shrink_140_flip(struct PointModel *obj);
void fx_star_twins_shrink_156(struct PointModel *obj);
void fx_star_twins_shrink_156_flip(struct PointModel *obj);

void fx_sparkle_circle6_spread(struct PointModel *obj);
void fx_sparkle_circle8_spread(struct PointModel *obj);
void fx_spiky_flash_grow_tiny(struct PointModel *obj);
void fx_spiky_flash_grow_large(struct PointModel *obj);

void fx_star_circle6_spread_125(struct PointModel *obj);
void fx_star_circle6_spread_140(struct PointModel *obj);
void fx_star_circle6_spread_156(struct PointModel *obj);

void fx_spiky_flash_grow_small(struct PointModel *obj);
void fx_spiky_flash_grow_medium(struct PointModel *obj);

void fx_shock_ring_grow_small(struct PointModel *obj);
void fx_shock_ring_grow_large(struct PointModel *obj);

void fx_ember_circle6_spread(struct PointModel *obj);
void fx_ember_circle8_spread(struct PointModel *obj);
void fx_big_ember_circle8_spread(struct PointModel *obj);
void fx_explosion_grow(struct PointModel *obj);
void fx_fire_ring_grow_small(struct PointModel *obj);
void fx_fire_ring_grow_large(struct PointModel *obj);

void fx_flares_grow_small(struct PointModel *obj);
void fx_flares_grow_medium(struct PointModel *obj);
void fx_flares_grow_large(struct PointModel *obj);
void fx_explosion_grow_long(struct PointModel *obj);
void fx_blue_spark_ring8_spread(struct PointModel *obj);
void fx_storm_ball_flat_grow(struct PointModel *obj);

void fx_lightning_flat_grow_ease(struct PointModel *obj);
void fx_blue_disc_grow_ease(struct PointModel *obj);
void fx_bolts_grow_ease(struct PointModel *obj);

void fx_blue_disc_grow(struct PointModel *obj);
void fx_bolts_grow(struct PointModel *obj);
void fx_lightning_flat_grow(struct PointModel *obj);
void fx_gold_disc_flat_grow(struct PointModel *obj);
void fx_gold_cross_grow(struct PointModel *obj);
void fx_star_glint_grow(struct PointModel *obj);
void fx_gold_ring_grow(struct PointModel *obj);
void fx_blue_cross_spin_grow(struct PointModel *obj);
void fx_swirl_ring_spin_grow(struct PointModel *obj);
void fx_smoke_ring8_spread_fast(struct PointModel *obj);
void fx_smoke_ring8_spread_slow(struct PointModel *obj);
void fx_smoke_ring4_spread_small(struct PointModel *obj);

void fx_splash_wide_grow(struct PointModel *obj);
void fx_splash_tall_grow(struct PointModel *obj);
void fx_flat_ring_grow(struct PointModel *obj);
void fx_spiked_ring_flat_grow_1(struct PointModel *obj);
void fx_spiked_ring_flat_grow_2(struct PointModel *obj);
void fx_orange_rays_grow_large(struct PointModel *obj);
void fx_orange_rays_grow_small(struct PointModel *obj);
void fx_yellow_disc_grow(struct PointModel *obj);
void fx_cyan_rays_shrink(struct PointModel *obj);

void spawn_fx_cyan_rays_shrink(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_yellow_disc_grow(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_orange_rays_grow_small(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_orange_rays_grow_large(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_spiked_ring_flat_grow_2(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_spiked_ring_flat_grow_1(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_flat_ring_grow(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_splash_tall_grow(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_splash_wide_grow(u32 x, u32 y, u32 z, u32 mirrored);

void spawn_fx_smoke_ring4_spread_small(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_smoke_ring8_spread_slow(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_smoke_ring8_spread_fast(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_swirl_ring_spin_grow(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_blue_cross_spin_grow(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_gold_ring_grow(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_glint_grow(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_gold_cross_grow(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_gold_disc_flat_grow(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_lightning_flat_grow(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_bolts_grow(u32 x, u32 y, u32 z, u32 mirrored);

void spawn_fx_blue_disc_grow(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_bolts_grow_ease(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_blue_disc_grow_ease(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_lightning_flat_grow_ease(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_storm_ball_flat_grow(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_blue_spark_ring8_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_explosion_grow_long(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_flares_grow_large(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_flares_grow_medium(u32 x, u32 y, u32 z, u32 mirrored);

void spawn_fx_flares_grow_small(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_fire_ring_grow_large(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_fire_ring_grow_small(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_explosion_grow(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_big_ember_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_ember_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_ember_circle6_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_shock_ring_grow_large(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_shock_ring_grow_small(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_spiky_flash_grow_medium(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_spiky_flash_grow_small(u32 x, u32 y, u32 z, u32 mirrored);

void spawn_fx_star_circle6_spread_156(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_circle6_spread_140(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_circle6_spread_125(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_spiky_flash_grow_large(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_spiky_flash_grow_tiny(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_sparkle_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_sparkle_circle6_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_twins_shrink_156_flip(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_twins_shrink_156(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_twins_shrink_140_flip(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_twins_shrink_140(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_twins_shrink_125_flip(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_star_twins_shrink_125(u32 x, u32 y, u32 z, u32 mirrored);

void spawn_fx_red_disc_spin_grow(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_blue_disc_spin_shrink(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_blue_drops(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_red_drops(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_green_smoke_ring4_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_yellow_twinkle_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_yellow_spark_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_yellow_flash_shrink(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_yellow_rays_shrink(u32 x, u32 y, u32 z, u32 mirrored);

void spawn_fx_gold_twinkle_circle4_turn(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_white_twinkle_circle4_turn(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_white_ring_shrink(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_white_rays_shrink(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_gold_twinkle_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_red_spark_circle4_spread_2(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_green_spark_circle4_spread_2(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_gold_flash_shrink_large(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_gold_rays_shrink(u32 x, u32 y, u32 z, u32 mirrored);

void spawn_fx_gold_twinkle_circle6_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_red_spark_circle4_spread_1(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_green_spark_circle4_spread_1(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_gold_twinkle_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_red_spark_circle3_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_green_spark_circle3_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_gold_twinkle_pair_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_red_spark_pair_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_green_spark_pair_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_gold_flash_shrink(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_white_twinkle_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_blue_spark_circle8_spread_2(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_blue_flash_shrink_large(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_blue_rays_shrink(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_white_twinkle_circle6_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_blue_spark_circle8_spread_1(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_white_twinkle_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_blue_spark_circle6_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_white_twinkle_pair_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_blue_spark_circle5_spread(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_fx_blue_flash_shrink(u32 x, u32 y, u32 z, u32 mirrored);

#endif /* GUARD_EFFECT_FX_FLASHES_H */
