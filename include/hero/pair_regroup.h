#ifndef GUARD_HERO_PAIR_REGROUP_H
#define GUARD_HERO_PAIR_REGROUP_H

#include "global.h"

struct Actor;

/* Pair regroup after a pair action, and the partner roulette where hero A picks a partner. */

void hero_a_step_16_b_idle(struct Actor *body);
void hero_a_active_anims(struct Actor *body);
void hero_b_place_from_a(struct Actor *body);
void hero_b_step_end_d354(struct Actor *body);
void hero_b_follow_tracked_object(struct Actor *body);
void hero_b_place_beside_partner(struct Actor *body);
void hero_b_join_partner(struct Actor *body);
void hero_b_fall_and_land(struct Actor *body);
void pair_finish_and_rebuild(struct Actor *body);
void pair_regroup(struct Actor *body);
void pair_action_a_start(struct Actor *body);
void pair_action_a_hold(struct Actor *body);
void pair_action_pick_partner(struct Actor *body);
void pair_action_b_follow_a(struct Actor *body);
void pair_action_approach(struct Actor *body);
void pair_action_settle(struct Actor *body);
void hero_b_motion_end_edac(struct Actor *body);
void pair_action_b_follow_partner(struct Actor *body);
void hero_b_walk_to_partner_then_pair_af2bc(struct Actor *body);
void hero_b_to_partner_slow(struct Actor *body);
void hero_b_step_threshold_fc4c(struct Actor *body);
void hero_b_to_partner_fast(struct Actor *body);
void hero_b_step_threshold_b05dc(struct Actor *body);

#endif /* GUARD_HERO_PAIR_REGROUP_H */
