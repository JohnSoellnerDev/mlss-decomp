#ifndef GUARD_HERO_PLACE_ACTIONS_H
#define GUARD_HERO_PLACE_ACTIONS_H

#include "global.h"

struct Actor;

/* Hero A's jump onto hero B and the place actions that finish a pair attack, including the new partner
 * pick. */

void hero_a_place_at_b(struct Actor *body);
void hero_a_join_b(struct Actor *body);
void hero_b_step_frames_7954(struct Actor *body);
void hero_b_settle_on_partner(struct Actor *body);
void hero_a_follow_b(struct Actor *body);
void hero_pair_link_fx(struct Actor *self);
void hero_pair_settle_b(struct Actor *body);
void hero_pair_confirm_85ec(struct Actor *body);
void hero_b_place_at_target(struct Actor *body);
void hero_b_pair_finish(struct Actor *obj);
void hero_a_pick_partner(struct Actor *body);
void hero_a_approach_91e0(struct Actor *body);
void hero_a_place_at_target(struct Actor *body);
void hero_a_pair_finish(struct Actor *obj);
void hero_a_step_slot_anim(struct Actor *body);
void hero_b_step_slot_anim(struct Actor *body);
void hero_a_anim_by_pose(struct Actor *body);
void hero_b_advance_anim(struct Actor *body);
void hero_b_stop_anim(struct Actor *body);
void hero_a_stop_anim_if_active(struct Actor *body);
void hero_b_stop_anim_if_active(struct Actor *body);

#endif /* GUARD_HERO_PLACE_ACTIONS_H */
