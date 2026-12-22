#ifndef GUARD_HERO_PAIR_SCAN_H
#define GUARD_HERO_PAIR_SCAN_H

#include "global.h"

struct Actor;

/* Pair scan of the d-pad targets, the pair's height and follow steps, and the pair pose start. */

void hero_b_step_rate_16_when_a_idle(struct Actor *body);
void hero_pair_b_active_slot_anim_next(struct Actor *body);
void hero_b_visible_set_rate_20(struct Actor *body);
void hero_b_step_c94a0(struct Actor *body);
void hero_b_active_fx_a_anim(struct Actor *body);
void hero_b_sprite_active_start_step(struct Actor *body);
void hero_a_active_place_partner_fx(struct Actor *body);
void hero_b_step_link_partner_fx(struct Actor *body);
void hero_a_sprite_active_target_or_next(struct Actor *body);
void hero_a_step_range_pose_fx(struct Actor *body);
void hero_pair_finish_place_both(struct Actor *body);
void hero_b_anim_start_step2(struct Actor *body);
void hero_b_active_fx_a_step_rate(struct Actor *body);
void hero_a_active_place_b_anim_fx(struct Actor *body);
void hero_b_step_window_a568(struct Actor *body);
void hero_pair_z_step_place_partner(struct Actor *body);
void hero_pair_follow_ae14(struct Actor *body);
void hero_a_jitter_apply_partner(struct Actor *body);
void hero_a_jitter_dx_step_anim(struct Actor *body);
void hero_b_step_window_cb508(struct Actor *body);
void hero_b_step_in_range_pose_fx(struct Actor *body);
void hero_b_sprite_active_place_finish(struct Actor *body);
void hero_a_active_place_target_anim(struct Actor *body);
void hero_a_sprite_active_place_finish(struct Actor *obj);
void hero_pair_find_partner(struct Actor *body);
u32 partner_scan_flags(struct Actor *body);
void hero_pair_prepare_anim(struct Actor *body);
void hero_pair_anim_b_rate10(struct Actor *body);
void hero_pair_b_step_cc7a0(struct Actor *body);
void hero_pair_link_b_fx_rate20(struct Actor *body);
void pair_scan_hero_pair_place_both_finish(struct Actor *self);
void hero_pair_anim7_b_rate8(struct Actor *body);
void hero_pair_link_b_fx_rate20_alt(struct Actor *body);
void pair_scan_hero_pair_place_both_finish_alt(struct Actor *body);
void hero_pair_anim_a_wait(struct Actor *body);
void hero_pair_pose_a_anim(struct Actor *body);
void hero_b_wait_idle(struct Actor *body);
u32 hero_pair_init_pose_partner(struct Actor *body);
void hero_pair_pose_b_mode(struct Actor *body);

#endif /* GUARD_HERO_PAIR_SCAN_H */
