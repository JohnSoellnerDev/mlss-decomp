#ifndef GUARD_HERO_SPRITE_FX_H
#define GUARD_HERO_SPRITE_FX_H

#include "global.h"

struct HeroBody;

/* Sprite effects of the partner jumps and link hits, then the hand-over of the partner to hero B and its end states. */

void hero_a_sprite_place_partner(struct HeroBody *body);
void hero_a_partner_action_b054(struct HeroBody *owner);
void hero_a_active_fx_start_step(struct HeroBody *body);
void sprite_fx_hero_a_active_link_partner(struct HeroBody *body);
void hero_a_sprite_place_pose5(struct HeroBody *body);
void hero_pair_a_active_place_finish(struct HeroBody *body);
void hero_b_sprite_place_mirror(struct HeroBody *body);
void hero_b_active_place_finish(struct HeroBody *body);
void hero_a_place_jump_arc(struct HeroBody *body);
void hero_a_jump_step_bc114(struct HeroBody *body);
void hero_a_z_cross_link_fx(struct HeroBody *body);
void hero_pair_place_finish_a_sprite(void);
void hero_b_fx_anim_reset(struct HeroBody *body);
void hero_b_active_place_action(struct HeroBody *body);
void hero_a_ready_place_mode(struct HeroBody *body);
void hero_pair_b_follow_partner(struct HeroBody *body);
void hero_b_step_window_bcd28(struct HeroBody *body);
void hero_a_link_partner_fx(struct HeroBody *body);
void hero_a_sprite_place_pose6(struct HeroBody *body);
void hero_a_slot_pose_anim(struct HeroBody *body);
void hero_a_place_pose_finish(struct HeroBody *body);
void hero_b_place_last_pose(struct HeroBody *owner);
void hero_b_step_place_pose_finish(struct HeroBody *body);
void hero_a_link_partner_anim(struct HeroBody *owner);
void hero_a_place_at_partner_rate(struct HeroBody *owner);
void hero_a_press_link_080bdbb0(struct HeroBody *body);
void hero_a_active_slot_pose_anim(struct HeroBody *body);
void hero_a_place_pose_finish_2(struct HeroBody *body);
void hero_b_link_partner_fx_rate(struct HeroBody *body);
void hero_b_follow_partner_offset(struct HeroBody *body);
void hero_b_ratio_release_a(struct HeroBody *body);
void hero_a_timer_step_080be698(struct HeroBody *body);
void hero_a_place_offset_speed(struct HeroBody *body);
void hero_a_active_slot_pose_anim_2(struct HeroBody *body);
void hero_a_place_pose_finish_3(struct HeroBody *body);
void hero_a_join_partner_next(struct HeroBody *joined);
void hero_b_shift_place_pose_next(struct HeroBody *self);
void hero_a_effect_link_rate_next(struct HeroBody *body);
void hero_a_height_decay_next(struct HeroBody *body);
void hero_a_random_jitter_rate_next(struct HeroBody *body);
void hero_wait_then_hand_over(struct HeroBody *body);
void hero_a_step_wait_f5c8(struct HeroBody *body);
void hero_a_hand_over(struct HeroBody *body);
void hero_b_after_hand_over(struct HeroBody *body);
void hero_a_active_setup(struct HeroBody *body);
void hero_b_take_a_position(struct HeroBody *body);
void hero_b_visible_place(struct HeroBody *body);
void link_partner_and_hero_b(struct HeroBody *body);
void hero_b_follow_partner(struct HeroBody *body);
void hero_b_step_and_release(struct HeroBody *body);
void hero_pair_timer_step_06f0(struct HeroBody *body);
void hero_a_visible_place_finish(struct HeroBody *body);
void hero_b_active_place_and_finish(struct HeroBody *body);
void hero_b_start_anim_f(struct HeroBody *body);
void step_end_and_partner_next(struct HeroBody *body);
void hero_b_wait_visible_anim_e(struct HeroBody *body);
void hero_b_fx_and_end(struct HeroBody *body);
void hero_a_wait_visible_anim_33(struct HeroBody *body);
void hero_b_anim_c_then_clear(struct HeroBody *body);
void hero_a_wait_visible_anim_24(struct HeroBody *body);
void hero_b_active_fx(struct HeroBody *body);
void hero_a_active_anim_24(struct HeroBody *body);
void hero_a_active_anim_none(struct HeroBody *body);
void owner_take_link_state(struct HeroBody *body);
u32 hero_pair_setup(struct HeroBody *body);
void hero_pair_place_finish_ab(struct HeroBody *body);

#endif /* GUARD_HERO_SPRITE_FX_H */
