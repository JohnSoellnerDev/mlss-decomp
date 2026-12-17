#ifndef GUARD_HERO_BROS_WALK_TO_PARTNER_H
#define GUARD_HERO_BROS_WALK_TO_PARTNER_H

#include "global.h"

struct Body;

/* Hero A and B walking and jumping onto their partner's target, with the landing poses and the body fall. */

u32 pair_heroes_with_partner(struct Body *body);
void hero_pose_and_fx(struct Body *body);
void hero_step_and_set_pose(struct Body *body);
void hero_advance_and_pose(struct Body *body);
void hero_a_move_to_partner_target(struct Body *body);
void hero_a_move_to_partner_step(struct Body *body);
void hero_a_arm_full_step(struct Body *body);
void hero_a_advance_and_place(struct Body *body);
void hero_a_step_end_fx(struct Body *body);
void hero_pair_place_finish_t3cc(struct Body *body);
void hero_a_link_when_ready(struct Body *body);
void hero_a_begin_step_rate6(struct Body *body);
void hero_a_place_at_data_target(struct Body *body);
void hero_pair_step_and_place(struct Body *body);
void hero_a_end_anim_clear(struct Body *body);
void body_speed_z_step(struct Body *body);
void step_motion_then_end(struct Body *body);
void enter_body_speed_z_step(struct Body *body);
u32 hero_pair_setup_pose(struct Body *body);
void hero_b_place_with_effect(struct Body *body);
void hero_b_begin_step_rate2(struct Body *body);
void hero_b_advance_anim4(struct Body *body);
void hero_b_move_to_partner_target(struct Body *body);
void hero_b_move_to_partner_step(struct Body *body);
void hero_b_arm_full_step(struct Body *body);
void hero_b_advance_and_place(struct Body *body);
void hero_b_step_end_fx(struct Body *body);
void hero_pair_place_both_finish_t399(void);
void hero_b_link_when_ready(struct Body *body);
void hero_b_begin_step_rate6(struct Body *body);
void hero_b_place_at_data_target(struct Body *body);
void hero_pair_meet(struct Body *body);
void hero_b_release(struct Body *body);
void body_fall_with_speed(struct Body *body);
void body_step_then_end(struct Body *body);
void enter_body_fall_with_speed(struct Body *body);

#endif /* GUARD_HERO_BROS_WALK_TO_PARTNER_H */
