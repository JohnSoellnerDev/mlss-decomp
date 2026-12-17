#ifndef GUARD_HERO_PLACE_ACTIONS_H
#define GUARD_HERO_PLACE_ACTIONS_H

#include "global.h"

struct HeroBody;

/* Hero A's jump onto hero B and the place actions that finish a pair attack, including the new partner pick. */

void hero_a_place_at_b(struct HeroBody *body);
void hero_a_join_b(struct HeroBody *body);
void hero_b_step_frames_7954(struct HeroBody *body);
void hero_b_settle_on_partner(struct HeroBody *body);
void hero_a_follow_b(struct HeroBody *body);
void hero_pair_link_fx(struct HeroBody *self);
void hero_pair_settle_b(struct HeroBody *body);
void hero_pair_confirm_85ec(struct HeroBody *body);
void hero_b_place_at_target(struct HeroBody *body);
void hero_b_pair_finish(void);
void hero_a_pick_partner(struct HeroBody *body);
void hero_a_approach_91e0(struct HeroBody *body);
void hero_a_place_at_target(struct HeroBody *body);
void hero_a_pair_finish(void);
void hero_a_step_slot_anim(struct HeroBody *body);
void hero_b_step_slot_anim(struct HeroBody *body);
void hero_a_anim_by_pose(struct HeroBody *body);
void hero_b_advance_anim(struct HeroBody *body);
void hero_b_stop_anim(struct HeroBody *body);
void hero_a_stop_anim_if_active(struct HeroBody *body);
void hero_b_stop_anim_if_active(struct HeroBody *body);

#endif /* GUARD_HERO_PLACE_ACTIONS_H */
