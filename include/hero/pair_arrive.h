#ifndef GUARD_HERO_PAIR_ARRIVE_H
#define GUARD_HERO_PAIR_ARRIVE_H

#include "global.h"

struct Actor;

/* Pair arrival: hero B walks in beside its partner, hero A jumps onto B's head and both heroes settle. */

u32 pair_arrive_hero_pair_start_b(struct Actor *body);
void hero_pair_place_offset(struct Actor *body);
void hero_b_begin_step_16(struct Actor *body);
void hero_b_anim_on_sprite(struct Actor *body);
void hero_b_go_to_a_target(struct Actor *body);
void hero_b_step_window_4008(struct Actor *owner);
void hero_b_step_scaled(struct Actor *body);
void hero_b_go_to_partner_height(struct Actor *body);
void hero_b_partner_height_4c48(struct Actor *body);
void hero_b_go_to_a_speed(struct Actor *body);
void hero_b_step_scaled_flags(struct Actor *body);
void hero_b_go_to_partner_height_2(struct Actor *body);
void hero_b_arrive_59a8(struct Actor *body);
void hero_b_step_done_6274(struct Actor *body);
void hero_a_go_to_b_target(struct Actor *body);
void hero_pair_anim_set(struct Actor *body);
void hero_b_go_to_partner_aux(struct Actor *body);
void hero_b_step_to_partner_6da0(struct Actor *body);
void hero_pair_settle(struct Actor *obj);

#endif /* GUARD_HERO_PAIR_ARRIVE_H */
