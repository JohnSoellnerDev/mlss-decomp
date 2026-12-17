#ifndef GUARD_HERO_PAIR_CHILD_H
#define GUARD_HERO_PAIR_CHILD_H

#include "global.h"

struct Body;
struct HeroBody;

/* Hero A's child object: spawn, hop onto hero B, and the child's placement and finish steps. */

void hero_a_step16_when_b_idle(struct HeroBody *body);
void hero_a_spawn_child(struct HeroBody *body);
void hero_a_child_anim_then_done(struct HeroBody *body);
void hero_a_press_pose_cdbd4(struct HeroBody *body);
void hero_a_child_place_on_b(struct HeroBody *body);
void hero_a_child_fade_b_step30(struct HeroBody *body);
void hero_b_follow_tracked(struct HeroBody *body);
void hero_b_child_follow_partner(struct HeroBody *body);
void hero_b_active_link_partner_anchor(struct HeroBody *body);
void hero_pair_place_both_finish_sprite(struct HeroBody *body);
void hero_a_spawn_linked_child(struct HeroBody *body);
void hero_a_child_window_eb9c(struct HeroBody *body);
void hero_b_follow_tracked_place(struct HeroBody *body);
void hero_b_match_partner(struct HeroBody *body);
void hero_b_partner_link_fx(struct HeroBody *body);
void hero_pair_place_both_finish_sprite_alt(struct HeroBody *body);
void hero_b_anim_and_step_rate8(struct HeroBody *body);
void hero_pair_place_partner_height(struct HeroBody *body);
void hero_a_release_body_cf9f4(struct HeroBody *body);
void hero_body_blend_to_a(struct HeroBody *body);
void hero_start_step_eighth(struct HeroBody *body);
void hero_a_place_targets_anim5(struct HeroBody *body);
void hero_pair_clear_anim_mirror(struct HeroBody *body);
void hero_a_spawn_child_counted(struct HeroBody *body);
void hero_a_step_press_pose_d0878(struct HeroBody *body);
void hero_a_child_finish_place(struct HeroBody *body);
void hero_a_child_wait_active(struct HeroBody *body);
void hero_pair_place_both_finish_a_idle(struct HeroBody *body);
void hero_child_place_on_partner(struct HeroBody *body);
void hero_a_child_link_partner_fx(struct HeroBody *body);
void hero_b_anim_and_step_rate8_alt(struct HeroBody *body);
void body_place_at_partner_target(struct HeroBody *body);
void body_step_window_d16c0(struct HeroBody *body);
void hero_a_place_at_b_target(struct Body *body);
void hero_a_place_at_child_target(struct Body *body);
void hero_a_step_window_20e8(struct Body *body);
void hero_a_place_own_target_anim11(struct Body *body);
void hero_a_step_scaled_fx(struct Body *body);
void hero_pair_place_both_rebuild(void);
void body_place_at_midpoint(struct Body *body);
void body_place_at_midpoint_arc(struct Body *body);
void body_link_partner_fx_slot55(struct Body *body);
void hero_a_child_next_state_anim(struct Body *body);
void hero_a_place_own_target_anim10(struct Body *body);
void hero_a_step_scaled_fx_pose(struct Body *body);
void hero_pair_place_both_rebuild_alt(void);
void body_fx_then_place_on_partner(struct Body *body);
void body_link_partner_fx_slot9d(struct Body *body);
void body_finish_object(struct Body *body);
void hero_a_child_remove(void);
void body_advance_end_if_active(struct Body *body);
void body_anim_next_then_end(struct Body *body);
void body_step_if_near_hero_a(struct Body *body);
void hero_b_finish_child_anim9(struct HeroBody *body);
void hero_b_finish_child_anim9_alt(struct HeroBody *body);
void hero_a_anim_reset_mirror(struct HeroBody *body);

#endif /* GUARD_HERO_PAIR_CHILD_H */
