#ifndef GUARD_HERO_BROS_WALK_PARTNER_H
#define GUARD_HERO_BROS_WALK_PARTNER_H

#include "global.h"

struct Actor;

/* Hero A walking toward its partner, then pairing with it, with the active copy and place-on-partner
 * states. */

void hero_a_active_copy_pos_fx(struct Actor *body);
void hero_a_active_place_partner_anims(struct Actor *body);
void hero_a_walk_to_partner_then_pair(struct Actor *body);
void hero_pair_place_action_both(struct Actor *obj);
void hero_b_active_place_at_a_pose(struct Actor *body);
void hero_b_active_start_step(struct Actor *body);
void hero_a_snap_to_b_target(struct Actor *body);
void hero_a_active_follow_b(struct Actor *body);
void hero_pair_follow_step(struct Actor *body);
void hero_a_link_to_partner_fx(struct Actor *body);
void hero_a_active_set_targets(struct Actor *body);
void hero_a_active_fx_mirror(struct Actor *body);
void hero_pair_place_finish_sprite(struct Actor *body);
void hero_a_on_partner(struct Actor *body);
void hero_a_active_step_12(struct Actor *body);
void hero_a_active_follow_b_aux(struct Actor *body);
void hero_a_step_threshold_c16c(struct Actor *body);
void hero_a_sprite_set_targets(struct Actor *body);
void hero_a_step_stage_fx(struct Actor *body);
void active_targets_hero_pair_place_finish_b(struct Actor *body);
void hero_b_active_hand_over(struct Actor *obj);
void hero_b_ready_chain(struct Actor *body);
void hero_b_progress_end(struct Actor *obj);
void hero_a_active_clear_anim(struct Actor *body);
void hero_b_pose_anim(struct Actor *body);
void noop_state_080acec0(struct Actor *body);
u32 pair_start_pose(struct Actor *body);
void hero_b_on_object(struct Actor *body);

#endif /* GUARD_HERO_BROS_WALK_PARTNER_H */
