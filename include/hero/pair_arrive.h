#ifndef GUARD_HERO_PAIR_ARRIVE_H
#define GUARD_HERO_PAIR_ARRIVE_H

#include "global.h"

struct HeroBody;

/* Pair arrival: hero B walks in beside its partner, hero A jumps onto B's head and both heroes settle. */

u32 pair_arrive_hero_pair_start_b(struct HeroBody *body);
void hero_pair_place_offset(struct HeroBody *body);
void hero_b_begin_step_16(struct HeroBody *body);
void hero_b_anim_on_sprite(struct HeroBody *body);
void hero_b_go_to_a_target(struct HeroBody *body);
void hero_b_step_window_4008(struct HeroBody *owner);
void hero_b_step_scaled(struct HeroBody *body);
void hero_b_go_to_partner_height(struct HeroBody *body);
void hero_b_partner_height_4c48(struct HeroBody *body);
void hero_b_go_to_a_speed(struct HeroBody *body);
void hero_b_step_scaled_flags(struct HeroBody *body);
void hero_b_go_to_partner_height_2(struct HeroBody *body);
void hero_b_arrive_59a8(struct HeroBody *body);
void hero_b_step_done_6274(struct HeroBody *body);
void hero_a_go_to_b_target(struct HeroBody *body);
void hero_pair_anim_set(struct HeroBody *body);
void hero_b_go_to_partner_aux(struct HeroBody *body);
void hero_b_step_to_partner_6da0(struct HeroBody *body);
void hero_pair_settle(void);

#endif /* GUARD_HERO_PAIR_ARRIVE_H */
