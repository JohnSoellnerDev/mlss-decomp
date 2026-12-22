#ifndef GUARD_HERO_PAIR_ANIM_START_H
#define GUARD_HERO_PAIR_ANIM_START_H

#include "global.h"

struct Actor;

/* Starts the pair pose and the hero A rate and move steps that lead into the pair's sprite effects. */

s32 chopper_bros_start(struct Actor *self);
void hero_pair_place_mirror(struct Actor *self);
void hero_a_rate_wait(struct Actor *self);
void hero_a_rate_anim(struct Actor *self);
void hero_a_move_ba294(struct Actor *self);
void hero_pair_anim_start(struct Actor *self);
void hero_b_sprite_fx_partner_target(struct Actor *self);
void hero_b_active_link_partner(struct Actor *self);
void hero_b_sprite_place_height(struct Actor *self);
void hero_pair_place_finish_b_sprite(struct Actor *self);
void hero_pair_fx_anim_a_b(struct Actor *self);

#endif /* GUARD_HERO_PAIR_ANIM_START_H */
