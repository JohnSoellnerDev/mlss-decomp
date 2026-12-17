#ifndef GUARD_HERO_BROS_WALK_PARTNER_H
#define GUARD_HERO_BROS_WALK_PARTNER_H

#include "global.h"

struct HeroBody;

/* Hero A walking toward its partner, then pairing with it, with the active copy and place-on-partner states. */

void hero_a_active_copy_pos_fx(struct HeroBody *body);
void hero_a_active_place_partner_anims(struct HeroBody *body);
void hero_a_walk_to_partner_then_pair(struct HeroBody *body);
void hero_pair_place_action_both(void);
void hero_b_active_place_at_a_pose(struct HeroBody *body);
void hero_b_active_start_step(struct HeroBody *body);
void hero_a_snap_to_b_target(struct HeroBody *body);
void hero_a_active_follow_b(struct HeroBody *body);
void hero_pair_follow_step(struct HeroBody *body);
void hero_a_link_to_partner_fx(struct HeroBody *body);
void hero_a_active_set_targets(struct HeroBody *body);
void hero_a_active_fx_mirror(struct HeroBody *body);
void hero_pair_place_finish_sprite(struct HeroBody *body);
void hero_a_on_partner(struct HeroBody *body);
void hero_a_active_step_12(struct HeroBody *body);
void hero_a_active_follow_b_aux(struct HeroBody *body);
void hero_a_step_threshold_c16c(struct HeroBody *body);
void hero_a_sprite_set_targets(struct HeroBody *body);
void hero_a_step_stage_fx(struct HeroBody *body);
void active_targets_hero_pair_place_finish_b(struct HeroBody *body);
void hero_b_active_hand_over(void);
void hero_b_ready_chain(struct HeroBody *body);
void hero_b_progress_end(void);
void hero_a_active_clear_anim(struct HeroBody *body);
void hero_b_pose_anim(struct HeroBody *body);
void noop_state_080acec0(struct HeroBody *body);
u32 pair_start_pose(struct HeroBody *body);
void hero_b_on_object(struct HeroBody *body);

#endif /* GUARD_HERO_BROS_WALK_PARTNER_H */
