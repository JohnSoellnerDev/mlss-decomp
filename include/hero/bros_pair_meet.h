#ifndef GUARD_HERO_BROS_PAIR_MEET_H
#define GUARD_HERO_BROS_PAIR_MEET_H

#include "global.h"

struct Actor;
struct Actor;

/* Hero pair meeting: the pair pose start, each hero's go-to-partner and step states, and the pair's meet
 * and release. */

u32 hero_pair_start(struct Actor *body);
void hero_a_go_to_partner(struct Actor *body);
void hero_a_begin_step(struct Actor *body);
void hero_a_begin_step_sprite(struct Actor *body);
void hero_a_begin_slow_step(struct Actor *body);
void hero_a_step_with_input(struct Actor *body);
void hero_a_link_to_partner(struct Actor *body);
void hero_a_begin_step_sprite_15(struct Actor *body);
void hero_a_prepare_step(struct Actor *body);
void hero_pair_place_finish(struct Actor *body);
void hero_a_step_once(struct Actor *body);
void hero_a_link_to_partner_b(struct Actor *body);
void hero_a_step_sprite_18(struct Actor *body);
void hero_a_sprite_step_2(struct Actor *body);
void pair_meet_hero_pair_place_finish_b(struct Actor *body);
void hero_a_show_anim_5(struct Actor *body);
void hero_a_show_anim_0(struct Actor *body);
u32 pair_meet_hero_pair_start_b(struct Actor *body);
void hero_b_go_to_partner(struct Actor *body);
void hero_b_begin_step(struct Actor *body);
void hero_b_begin_step_sprite(struct Actor *body);
void hero_b_begin_slow_step(struct Actor *body);
void hero_b_step_with_input(struct Actor *body);
void hero_b_link_to_partner(struct Actor *body);
void hero_b_begin_step_sprite_15(struct Actor *body);
void hero_b_prepare_step(struct Actor *body);
void hero_pair_place_a_then_b(struct Actor *body);
void hero_b_step_once(struct Actor *body);
void hero_b_link_to_partner_b(struct Actor *body);
void hero_b_sprite_step_20(struct Actor *body);
void hero_b_sprite_step_2(struct Actor *body);
void hero_pair_place_b_then_a(struct Actor *body);
void hero_b_show_anim_5(struct Actor *body);
void hero_b_show_anim_0(struct Actor *body);

#endif /* GUARD_HERO_BROS_PAIR_MEET_H */
