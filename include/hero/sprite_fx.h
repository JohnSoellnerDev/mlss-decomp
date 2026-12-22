#ifndef GUARD_HERO_SPRITE_FX_H
#define GUARD_HERO_SPRITE_FX_H

#include "global.h"

struct Actor;

/* Sprite effects of the partner jumps and link hits, then the hand-over of the partner to hero B and its
 * end states. */

void hero_a_sprite_place_partner(struct Actor *body);
void hero_a_partner_action_b054(struct Actor *owner);
void hero_a_active_fx_start_step(struct Actor *body);
void sprite_fx_hero_a_active_link_partner(struct Actor *body);
void hero_a_sprite_place_pose5(struct Actor *body);
void hero_pair_a_active_place_finish(struct Actor *body);
void hero_b_sprite_place_mirror(struct Actor *body);
void hero_b_active_place_finish(struct Actor *body);
void hero_a_place_jump_arc(struct Actor *body);
void hero_a_jump_step_bc114(struct Actor *body);
void hero_a_z_cross_link_fx(struct Actor *body);
void hero_pair_place_finish_a_sprite(struct Actor *obj);
void hero_b_fx_anim_reset(struct Actor *body);
void hero_b_active_place_action(struct Actor *body);
void hero_a_ready_place_mode(struct Actor *body);
void hero_pair_b_follow_partner(struct Actor *body);
void hero_b_step_window_bcd28(struct Actor *body);
void hero_a_link_partner_fx(struct Actor *body);
void hero_a_sprite_place_pose6(struct Actor *body);
void hero_a_slot_pose_anim(struct Actor *body);
void hero_a_place_pose_finish(struct Actor *body);
void hero_b_place_last_pose(struct Actor *owner);
void hero_b_step_place_pose_finish(struct Actor *body);
void hero_a_link_partner_anim(struct Actor *owner);
void hero_a_place_at_partner_rate(struct Actor *owner);
void hero_a_press_link_080bdbb0(struct Actor *body);
void hero_a_active_slot_pose_anim(struct Actor *body);
void hero_a_place_pose_finish_2(struct Actor *body);
void hero_b_link_partner_fx_rate(struct Actor *body);
void hero_b_follow_partner_offset(struct Actor *body);
void hero_b_ratio_release_a(struct Actor *body);
void hero_a_timer_step_080be698(struct Actor *body);
void hero_a_place_offset_speed(struct Actor *body);
void hero_a_active_slot_pose_anim_2(struct Actor *body);
void hero_a_place_pose_finish_3(struct Actor *body);
void hero_a_join_partner_next(struct Actor *joined);
void hero_b_shift_place_pose_next(struct Actor *self);
void hero_a_effect_link_rate_next(struct Actor *body);
void hero_a_height_decay_next(struct Actor *body);
void hero_a_random_jitter_rate_next(struct Actor *body);
void hero_wait_then_hand_over(struct Actor *body);
void hero_a_step_wait_f5c8(struct Actor *body);
void hero_a_hand_over(struct Actor *body);
void hero_b_after_hand_over(struct Actor *body);
void hero_a_active_setup(struct Actor *body);
void hero_b_take_a_position(struct Actor *body);
void hero_b_visible_place(struct Actor *body);
void link_partner_and_hero_b(struct Actor *body);
void hero_b_follow_partner(struct Actor *body);
void hero_b_step_and_release(struct Actor *body);
void hero_pair_timer_step_06f0(struct Actor *body);
void hero_a_visible_place_finish(struct Actor *body);
void hero_b_active_place_and_finish(struct Actor *body);
void hero_b_start_anim_f(struct Actor *body);
void step_end_and_partner_next(struct Actor *body);
void hero_b_wait_visible_anim_e(struct Actor *body);
void hero_b_fx_and_end(struct Actor *body);
void hero_a_wait_visible_anim_33(struct Actor *body);
void hero_b_anim_c_then_clear(struct Actor *body);
void hero_a_wait_visible_anim_24(struct Actor *body);
void hero_b_active_fx(struct Actor *body);
void hero_a_active_anim_24(struct Actor *body);
void hero_a_active_anim_none(struct Actor *body);
void owner_take_link_state(struct Actor *body);
u32 hero_pair_setup(struct Actor *body);
void hero_pair_place_finish_ab(struct Actor *body);

#endif /* GUARD_HERO_SPRITE_FX_H */
