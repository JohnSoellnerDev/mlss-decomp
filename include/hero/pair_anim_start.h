#ifndef GUARD_HERO_PAIR_ANIM_START_H
#define GUARD_HERO_PAIR_ANIM_START_H

#include "global.h"

struct HeroBody;

/* Starts the pair pose and the hero A rate and move steps that lead into the pair's sprite effects. */

s32 hero_pair_start_c(struct HeroBody *body);
void hero_pair_place_mirror(struct HeroBody *body);
void hero_a_rate_wait(struct HeroBody *body);
void hero_a_rate_anim(struct HeroBody *body);
void hero_a_move_ba294(struct HeroBody *body);
void hero_pair_anim_start(struct HeroBody *body);
void hero_b_sprite_fx_partner_target(struct HeroBody *body);
void hero_b_active_link_partner(struct HeroBody *body);
void hero_b_sprite_place_height(struct HeroBody *body);
void hero_pair_place_finish_b_sprite(void);
void hero_pair_fx_anim_a_b(struct HeroBody *body);

#endif /* GUARD_HERO_PAIR_ANIM_START_H */
