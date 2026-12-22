#ifndef GUARD_HERO_BROS_WALK_TO_PARTNER_H
#define GUARD_HERO_BROS_WALK_TO_PARTNER_H

#include "global.h"

struct Actor;

/* The solo jumps of Mario and Luigi (gMarioSoloAttacks[0], gLuigiSoloAttacks[0]). The states run on the hero
 * whose turn it is; a press just before the landing makes the hit a good one. */

u32 mario_jump_start(struct Actor *body);
void mario_jump_step_forward(struct Actor *body);
void mario_jump_arrive(struct Actor *body);
void mario_jump_wind_up(struct Actor *body);
void mario_jump_leap(struct Actor *body);
void mario_jump_fly(struct Actor *body);
void mario_jump_weak_pause(struct Actor *body);
void mario_jump_weak_bounce(struct Actor *body);
void mario_jump_weak_land(struct Actor *body);
void mario_jump_weak_return(struct Actor *body);
void mario_jump_good_hit(struct Actor *body);
void mario_jump_good_pause(struct Actor *body);
void mario_jump_good_bounce(struct Actor *body);
void mario_jump_good_land(struct Actor *body);
void mario_jump_good_end(struct Actor *body);
void mario_jump_target_sink(struct Actor *body);
void mario_jump_target_return(struct Actor *body);
void mario_jump_target_hit(struct Actor *body);
u32 luigi_jump_start(struct Actor *body);
void luigi_jump_step_forward(struct Actor *body);
void luigi_jump_arrive(struct Actor *body);
void luigi_jump_wind_up(struct Actor *body);
void luigi_jump_leap(struct Actor *body);
void luigi_jump_fly(struct Actor *body);
void luigi_jump_weak_pause(struct Actor *body);
void luigi_jump_weak_bounce(struct Actor *body);
void luigi_jump_weak_land(struct Actor *body);
void luigi_jump_weak_return(struct Actor *obj);
void luigi_jump_good_hit(struct Actor *body);
void luigi_jump_good_pause(struct Actor *body);
void luigi_jump_good_bounce(struct Actor *body);
void luigi_jump_good_land(struct Actor *body);
void luigi_jump_good_end(struct Actor *body);
void luigi_jump_target_sink(struct Actor *body);
void luigi_jump_target_return(struct Actor *body);
void luigi_jump_target_hit(struct Actor *body);

#endif /* GUARD_HERO_BROS_WALK_TO_PARTNER_H */
