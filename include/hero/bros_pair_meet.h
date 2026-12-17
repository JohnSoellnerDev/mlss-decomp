#ifndef GUARD_HERO_BROS_PAIR_MEET_H
#define GUARD_HERO_BROS_PAIR_MEET_H

#include "global.h"

struct Body;
struct HeroBody;

/* Hero pair meeting: the pair pose start, each hero's go-to-partner and step states, and the pair's meet and release. */

u32 hero_pair_start(struct Body *body);
void hero_a_go_to_partner(struct Body *body);
void hero_a_begin_step(struct HeroBody *body);
void hero_a_begin_step_sprite(struct HeroBody *body);
void hero_a_begin_slow_step(struct HeroBody *body);
void hero_a_step_with_input(struct HeroBody *body);
void hero_a_link_to_partner(struct HeroBody *body);
void hero_a_begin_step_sprite_15(struct HeroBody *body);
void hero_a_prepare_step(struct HeroBody *body);
void hero_pair_place_finish(struct HeroBody *body);
void hero_a_step_once(struct HeroBody *body);
void hero_a_link_to_partner_b(struct HeroBody *body);
void hero_a_step_sprite_18(struct HeroBody *body);
void hero_a_sprite_step_2(struct HeroBody *body);
void pair_meet_hero_pair_place_finish_b(struct HeroBody *body);
void hero_a_show_anim_5(struct HeroBody *body);
void hero_a_show_anim_0(struct HeroBody *body);
u32 pair_meet_hero_pair_start_b(struct HeroBody *body);
void hero_b_go_to_partner(struct HeroBody *body);
void hero_b_begin_step(struct HeroBody *body);
void hero_b_begin_step_sprite(struct HeroBody *body);
void hero_b_begin_slow_step(struct HeroBody *body);
void hero_b_step_with_input(struct HeroBody *body);
void hero_b_link_to_partner(struct HeroBody *body);
void hero_b_begin_step_sprite_15(struct HeroBody *body);
void hero_b_prepare_step(struct HeroBody *body);
void hero_pair_place_a_then_b(struct HeroBody *body);
void hero_b_step_once(struct HeroBody *body);
void hero_b_link_to_partner_b(struct HeroBody *body);
void hero_b_sprite_step_20(struct HeroBody *body);
void hero_b_sprite_step_2(struct HeroBody *body);
void hero_pair_place_b_then_a(struct HeroBody *body);
void hero_b_show_anim_5(struct HeroBody *body);
void hero_b_show_anim_0(struct HeroBody *body);

#endif /* GUARD_HERO_BROS_PAIR_MEET_H */
