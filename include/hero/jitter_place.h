#ifndef GUARD_HERO_JITTER_PLACE_H
#define GUARD_HERO_JITTER_PLACE_H

#include "global.h"

struct Actor;

/* Hero A's jitter placement near the partner, with its jitter steps and the pair's pose setup. */

void hero_b_set_rate_if_idle(struct Actor *body);
void hero_b_active_anim_pair(struct Actor *body);
void hero_b_anim_a_and_rate(struct Actor *body);
void hero_b_pair_step_1948(struct Actor *body);
void hero_a_active_fx_anim_next(struct Actor *body);
void hero_b_slot_anim_rate_next(struct Actor *body);
void hero_a_follow_partner_target(struct Actor *body);
void visible_place_hero_a_active_link_partner(struct Actor *body);
void hero_a_visible_place_on_target(struct Actor *body);
void hero_a_wide_step_finish(struct Actor *body);
void hero_pair_place_and_finish(struct Actor *body);
void hero_b_set_step_rate_and_release(struct Actor *body);
void hero_b_active_set_a_step_rate(struct Actor *body);
void hero_a_step_c2850(struct Actor *body);
void hero_b_visible_anim_b_rate_a(struct Actor *body);
void hero_a_step_window_2fec(struct Actor *body);
void hero_a_active_link_place_finish(struct Actor *body);
void hero_a_active_fx_anim_ready(struct Actor *body);
void hero_pair_place_and_finish_alt(struct Actor *body);
void hero_pair_mode_and_ready_anims(struct Actor *body);
void hero_b_visible_anim_b_rate_a_alt(struct Actor *body);
void hero_a_walk_to_partner_3cb8(struct Actor *body);
void hero_a_active_link_place_finish_alt(struct Actor *body);
void hero_a_active_fx_anim_ready_alt(struct Actor *body);
void hero_pair_place_and_finish_alt2(struct Actor *body);
void hero_a_place_on_partner_offset(struct Actor *body);
void hero_a_step_window_c491c(struct Actor *body);
void hero_a_step_pose_c5054(struct Actor *body);
void hero_a_active_fx_anim_ready_b(struct Actor *body);
void hero_pair_place_and_finish_alt3(struct Actor *body);
void hero_a_jitter_place_near_partner(struct Actor *body);
void hero_a_jitter_step_5ca4(struct Actor *body);
void hero_pair_timer_pose_6344(struct Actor *body);
void hero_a_sprite_active_place_target(struct Actor *body);
void hero_a_active_step_fx_anim(struct Actor *body);
void jitter_place_a_hero_pair_place_both_finish(struct Actor *body);
void hero_a_jitter_link_partner(struct Actor *body);
void hero_a_phase_place_or_next(struct Actor *body);
void hero_pair_timer_step_080c7104(struct Actor *body);
void hero_pair_b_advance_place_finish(struct Actor *body);
void hero_a_jitter_fx_b_step_start(struct Actor *body);
void hero_a_place_near_partner_if_b_active(struct Actor *body);
void hero_a_jitter_step_alt_7d58(struct Actor *body);
void hero_a_pair_step_83f8(struct Actor *body);
void hero_a_sprite_active_place_target_alt(struct Actor *body);
void hero_a_active_step_fx_anim_alt(struct Actor *body);
void jitter_place_a_hero_pair_place_both_finish_alt(struct Actor *body);
void hero_a_clear_partner_flag_anim(struct Actor *body);
void hero_b_sprite_active_anim3_to_3bec(struct Actor *body);
void hero_a_step_sprite_anim5_to_3754(struct Actor *body);
void hero_b_sprite_active_anim3_to_2f20(struct Actor *body);
void hero_a_sprite_active_anim8_to_2520(struct Actor *body);
void hero_b_step_active_to_176c(struct Actor *body);
u32 hero_pair_start_store_pose(struct Actor *body);
void hero_pair_pose_setup_place_finish(struct Actor *body);

#endif /* GUARD_HERO_JITTER_PLACE_H */
