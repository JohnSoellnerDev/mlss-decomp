#ifndef GUARD_HERO_PAIR_TO_PARTNER_H
#define GUARD_HERO_PAIR_TO_PARTNER_H

#include "global.h"

struct Actor;

/* Hero B walks to its partner, hero B lands beside hero A, and hero A copies the partner position and
 * drops onto it. */

void hero_b_take_target_pose(struct Actor *body);
void hero_b_wait_ratio_then_fx(struct Actor *body);
void pair_end_place_both_a(struct Actor *body);
void hero_pair_place_b_beside_a(struct Actor *body);
void hero_b_step_reach_13a4(struct Actor *body);
void hero_a_copy_partner_pos(struct Actor *body);
void hero_a_walk_toward_partner(struct Actor *body);
void hero_a_drop_and_land_with_b(struct Actor *body);
void hero_a_fall_settle_211c(struct Actor *body);
void hero_b_bind_partner_fx(struct Actor *body);
void hero_pair_scale_and_settle(struct Actor *body);
void pair_end_place_both_b(struct Actor *body);
void hero_a_key_toggle_step(struct Actor *body);
void hero_pair_attach_2dac(struct Actor *body);
void hero_pair_arrive(struct Actor *body);
void hero_pair_finish(struct Actor *body);
void body_set_target_offset(struct Actor *body);
void body_step_reset_pose(struct Actor *body);
void hero_a_start_anim_2032(struct Actor *body);
void hero_b_steps(struct Actor *body);
void hero_b_set_take_target_state(struct Actor *body);
void hero_b_set_fall_timers(struct Actor *body);
void hero_b_enter_side(struct Actor *body);
void hero_a_stop_anim(struct Actor *body);
void hero_pair_end_when_idle(struct Actor *body);
void hero_a_anim_2032_sprite(struct Actor *body);

#endif /* GUARD_HERO_PAIR_TO_PARTNER_H */
