#ifndef GUARD_HERO_PAIR_ARRIVE_H
#define GUARD_HERO_PAIR_ARRIVE_H

#include "global.h"

struct Actor;

/* Pair arrival: hero B walks in beside its partner, hero A jumps onto B's head and both heroes settle. */

u32 bounce_bros_start(struct Actor *self);
void hero_pair_place_offset(struct Actor *self);
void hero_b_begin_step_16(struct Actor *self);
void hero_b_anim_on_sprite(struct Actor *self);
void hero_b_go_to_a_target(struct Actor *self);
void hero_b_step_window_4008(struct Actor *owner);
void hero_b_step_scaled(struct Actor *self);
void hero_b_go_to_partner_height(struct Actor *self);
void hero_b_partner_height_4c48(struct Actor *self);
void hero_b_go_to_a_speed(struct Actor *self);
void hero_b_step_scaled_flags(struct Actor *self);
void hero_b_go_to_partner_height_2(struct Actor *self);
void hero_b_arrive_59a8(struct Actor *self);
void hero_b_step_done_6274(struct Actor *self);
void hero_a_go_to_b_target(struct Actor *self);
void hero_pair_anim_set(struct Actor *self);
void hero_b_go_to_partner_aux(struct Actor *self);
void hero_b_step_to_partner_6da0(struct Actor *self);
void hero_pair_settle(struct Actor *self);

#endif /* GUARD_HERO_PAIR_ARRIVE_H */
