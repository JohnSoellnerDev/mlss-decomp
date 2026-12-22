#ifndef GUARD_ACTOR_ELLIPSE_GROUP_H
#define GUARD_ACTOR_ELLIPSE_GROUP_H

#include "global.h"

struct Actor;

/* The two attacks of the final battle in which something circles: two chained balls that Cackletta's soul, or
 * what is left of her, swings round by a script, and the pair of rings of the Left Arm. */

void chain_balls_create(struct Actor *obj);
void chain_balls_rise(struct Actor *obj);
void chain_balls_wind_up(struct Actor *obj);
void chain_balls_swing(struct Actor *obj);
void chain_balls_draw_in(struct Actor *obj);
void chain_links_place(struct Actor *obj);
void twin_orbs_create(struct Actor *obj);
void twin_orbs_start(struct Actor *obj);
void twin_orbs_circle(struct Actor *obj);
void twin_orbs_fly_off(struct Actor *obj);
void twin_orbs_follow(struct Actor *obj);
s32 twin_orbs_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void twin_orbs_end(struct Actor *obj);
void chain_balls_end(struct Actor *obj);
void chain_balls_arrive(struct Actor *obj);
s32 twin_orbs(struct Actor *obj);
s32 chain_balls(struct Actor *obj);
void twin_orbs_charge(struct Actor *obj);
void chain_balls_charge(struct Actor *obj);

#endif /* GUARD_ACTOR_ELLIPSE_GROUP_H */
