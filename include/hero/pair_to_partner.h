#ifndef GUARD_HERO_PAIR_TO_PARTNER_H
#define GUARD_HERO_PAIR_TO_PARTNER_H

#include "global.h"

struct HeroBody;

/* Hero B walks to its partner, hero B lands beside hero A, and hero A copies the partner position and drops onto it. */

void hero_b_take_target_pose(struct HeroBody *body);
void hero_b_wait_ratio_then_fx(struct HeroBody *body);
void pair_end_place_both_a(struct HeroBody *body);
void hero_pair_place_b_beside_a(struct HeroBody *body);
void hero_b_step_reach_13a4(struct HeroBody *body);
void hero_a_copy_partner_pos(struct HeroBody *body);
void hero_a_walk_toward_partner(struct HeroBody *body);
void hero_a_drop_and_land_with_b(struct HeroBody *body);
void hero_a_fall_settle_211c(struct HeroBody *body);
void hero_b_bind_partner_fx(struct HeroBody *body);
void hero_pair_scale_and_settle(struct HeroBody *body);
void pair_end_place_both_b(struct HeroBody *body);
void hero_a_key_toggle_step(struct HeroBody *body);
void hero_pair_attach_2dac(struct HeroBody *body);
void hero_pair_arrive(struct HeroBody *body);
void hero_pair_finish(struct HeroBody *body);
void body_set_target_offset(struct HeroBody *body);
void body_step_reset_pose(struct HeroBody *body);
void hero_a_start_anim_2032(struct HeroBody *body);
void hero_b_steps(struct HeroBody *body);
void hero_b_set_take_target_state(struct HeroBody *body);
void hero_b_set_fall_timers(struct HeroBody *body);
void hero_b_enter_side(struct HeroBody *body);
void hero_a_stop_anim(struct HeroBody *body);
void hero_pair_end_when_idle(struct HeroBody *body);
void hero_a_anim_2032_sprite(struct HeroBody *body);

#endif /* GUARD_HERO_PAIR_TO_PARTNER_H */
