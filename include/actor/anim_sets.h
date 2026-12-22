#ifndef GUARD_ACTOR_ANIM_SETS_H
#define GUARD_ACTOR_ANIM_SETS_H

#include "global.h"

struct Actor;

/* Attacks of Bowletta (number blocks over the heroes' heads that run against a clock, a ball she spits at a
 * spot on the ground, meteors) and the Flaret's fireball. */

void bowletta_countdown_add_blocks(struct Actor *obj);
void bowletta_countdown_add_clock(struct Actor *obj);
void bowletta_countdown_blow(struct Actor *obj);
void bowletta_countdown_blowing(struct Actor *obj);
void bowletta_spit_release(struct Actor *obj);
void spit_ball_fly(struct Actor *obj);
u32 bowletta_add_meteor(struct Actor *obj, u32 lastKindArg);
s32 meteor_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
void meteor_fly_back(struct Actor *obj);
void bowletta_meteors_rain(struct Actor *obj);
void bowletta_meteors_last(struct Actor *obj);
void flaret_fireball_throw(struct Actor *obj);
void flaret_fireball_hop(struct Actor *obj);
void flaret_fireball_end(struct Actor *obj);
void bowletta_meteors_hurt(struct Actor *obj);
void bowletta_meteors_end(struct Actor *obj);
s32 meteor_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void meteor_land(struct Actor *obj);
void bowletta_spit_end(struct Actor *obj);
s32 count_block_touch(struct Actor *obj, struct Actor *other, s32 kind);
void count_clock_tick(struct Actor *obj);
void bowletta_countdown_blow_stop(struct Actor *obj);
void bowletta_countdown_blow_start(struct Actor *obj);
void bowletta_countdown_wait(struct Actor *obj);
void bowletta_countdown_laugh(struct Actor *obj);
s32 flaret_fireball(struct Actor *obj);
s32 bowletta_meteors(struct Actor *obj);
s32 bowletta_clear(struct Actor *obj);
s32 bowletta_spit(struct Actor *obj);
s32 bowletta_countdown(struct Actor *obj);
void flaret_fireball_start(struct Actor *obj);
void bowletta_meteors_call(struct Actor *obj);
void bowletta_spit_start(struct Actor *obj);
void bowletta_clear_children(struct Actor *obj);
void count_block_bounce(struct Actor *obj);
void bowletta_countdown_end(struct Actor *obj);
void bowletta_countdown_inhale(struct Actor *obj);
void bowletta_countdown_conjure(struct Actor *obj);
void bowletta_meteors_start(struct Actor *obj);

#endif /* GUARD_ACTOR_ANIM_SETS_H */
