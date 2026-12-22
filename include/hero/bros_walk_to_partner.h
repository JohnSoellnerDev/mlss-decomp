#ifndef GUARD_HERO_BROS_WALK_TO_PARTNER_H
#define GUARD_HERO_BROS_WALK_TO_PARTNER_H

#include "global.h"

struct Actor;

/* Hero A and B walking and jumping onto their partner's target, with the landing poses and the body fall. */

u32 pair_heroes_with_partner(struct Actor *body);
void hero_pose_and_fx(struct Actor *body);
void hero_step_and_set_pose(struct Actor *body);
void hero_advance_and_pose(struct Actor *body);
void hero_a_move_to_partner_target(struct Actor *body);
void hero_a_move_to_partner_step(struct Actor *body);
void hero_a_arm_full_step(struct Actor *body);
void hero_a_advance_and_place(struct Actor *body);
void hero_a_step_end_fx(struct Actor *body);
void hero_pair_place_finish_t3cc(struct Actor *body);
void hero_a_link_when_ready(struct Actor *body);
void hero_a_begin_step_rate6(struct Actor *body);
void hero_a_place_at_data_target(struct Actor *body);
void hero_pair_step_and_place(struct Actor *body);
void hero_a_end_anim_clear(struct Actor *body);
void body_speed_z_step(struct Actor *body);
void step_motion_then_end(struct Actor *body);
void enter_body_speed_z_step(struct Actor *body);
u32 hero_pair_setup_pose(struct Actor *body);
void hero_b_place_with_effect(struct Actor *body);
void hero_b_begin_step_rate2(struct Actor *body);
void hero_b_advance_anim4(struct Actor *body);
void hero_b_move_to_partner_target(struct Actor *body);
void hero_b_move_to_partner_step(struct Actor *body);
void hero_b_arm_full_step(struct Actor *body);
void hero_b_advance_and_place(struct Actor *body);
void hero_b_step_end_fx(struct Actor *body);
void hero_pair_place_both_finish_t399(struct Actor *obj);
void hero_b_link_when_ready(struct Actor *body);
void hero_b_begin_step_rate6(struct Actor *body);
void hero_b_place_at_data_target(struct Actor *body);
void hero_pair_meet(struct Actor *body);
void hero_b_release(struct Actor *body);
void body_fall_with_speed(struct Actor *body);
void body_step_then_end(struct Actor *body);
void enter_body_fall_with_speed(struct Actor *body);

#endif /* GUARD_HERO_BROS_WALK_TO_PARTNER_H */
