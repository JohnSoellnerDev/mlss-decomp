#ifndef GUARD_HERO_PAIR_CHILD_H
#define GUARD_HERO_PAIR_CHILD_H

#include "global.h"

struct Actor;
struct Actor;

/* Hero A's child object: spawn, hop onto hero B, and the child's placement and finish steps. */

void hero_a_step16_when_b_idle(struct Actor *self);
void hero_a_spawn_child(struct Actor *self);
void hero_a_child_anim_then_done(struct Actor *self);
void hero_a_press_pose_cdbd4(struct Actor *self);
void hero_a_child_place_on_b(struct Actor *self);
void hero_a_child_fade_b_step30(struct Actor *self);
void hero_b_follow_tracked(struct Actor *self);
void hero_b_child_follow_partner(struct Actor *self);
void hero_b_active_link_partner_anchor(struct Actor *self);
void hero_pair_place_both_finish_sprite(struct Actor *self);
void hero_a_spawn_linked_child(struct Actor *self);
void hero_a_child_window_eb9c(struct Actor *self);
void hero_b_follow_tracked_place(struct Actor *self);
void hero_b_match_partner(struct Actor *self);
void hero_b_partner_link_fx(struct Actor *self);
void hero_pair_place_both_finish_sprite_alt(struct Actor *self);
void hero_b_anim_and_step_rate8(struct Actor *self);
void hero_pair_place_partner_height(struct Actor *self);
void hero_a_release_body_cf9f4(struct Actor *self);
void hero_body_blend_to_a(struct Actor *self);
void hero_start_step_eighth(struct Actor *self);
void hero_a_place_targets_anim5(struct Actor *self);
void hero_pair_clear_anim_mirror(struct Actor *self);
void hero_a_spawn_child_counted(struct Actor *self);
void hero_a_step_press_pose_d0878(struct Actor *self);
void hero_a_child_finish_place(struct Actor *self);
void hero_a_child_wait_active(struct Actor *self);
void hero_pair_place_both_finish_a_idle(struct Actor *self);
void hero_child_place_on_partner(struct Actor *self);
void hero_a_child_link_partner_fx(struct Actor *self);
void hero_b_anim_and_step_rate8_alt(struct Actor *self);
void body_place_at_partner_target(struct Actor *self);
void body_step_window_d16c0(struct Actor *self);
void hero_a_place_at_b_target(struct Actor *self);
void hero_a_place_at_child_target(struct Actor *self);
void hero_a_step_window_20e8(struct Actor *self);
void hero_a_place_own_target_anim11(struct Actor *self);
void hero_a_step_scaled_fx(struct Actor *self);
void hero_pair_place_both_rebuild(void);
void body_place_at_midpoint(struct Actor *self);
void body_place_at_midpoint_arc(struct Actor *self);
void body_link_partner_fx_slot55(struct Actor *self);
void hero_a_child_next_state_anim(struct Actor *self);
void hero_a_place_own_target_anim10(struct Actor *self);
void hero_a_step_scaled_fx_pose(struct Actor *self);
void hero_pair_place_both_rebuild_alt(void);
void body_fx_then_place_on_partner(struct Actor *self);
void body_link_partner_fx_slot9d(struct Actor *self);
void body_finish_object(struct Actor *self);
void hero_a_child_remove(struct Actor *self);
void body_advance_end_if_active(struct Actor *self);
void body_anim_next_then_end(struct Actor *self);
void body_step_if_near_hero_a(struct Actor *self);
void hero_b_finish_child_anim9(struct Actor *self);
void hero_b_finish_child_anim9_alt(struct Actor *self);
void hero_a_anim_reset_mirror(struct Actor *self);

#endif /* GUARD_HERO_PAIR_CHILD_H */
