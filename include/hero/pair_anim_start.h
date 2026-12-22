#ifndef GUARD_HERO_PAIR_ANIM_START_H
#define GUARD_HERO_PAIR_ANIM_START_H

#include "global.h"

struct Actor;

/* Chopper Bros. (gMarioBrosAttacks[3]), first part: Mario hammers Luigi into the ground (A), who then burrows
 * along under him; sprite_fx.c goes on with Mario's jump. */

s32 chopper_bros_start(struct Actor *self);
void chopper_bros_line_up(struct Actor *self);
void chopper_bros_wait_luigi(struct Actor *self);
void chopper_bros_raise_hammer(struct Actor *self);
void chopper_bros_hammer_luigi(struct Actor *self);
void chopper_bros_missed_start(struct Actor *self);
void chopper_bros_missed_dash(struct Actor *self);
void chopper_bros_missed_hit(struct Actor *self);
void chopper_bros_missed_recoil(struct Actor *self);
void chopper_bros_missed_return(struct Actor *self);
void chopper_bros_bury_luigi(struct Actor *self);

#endif /* GUARD_HERO_PAIR_ANIM_START_H */
