#ifndef GUARD_ACTOR_ELLIPSE_GROUP_H
#define GUARD_ACTOR_ELLIPSE_GROUP_H

#include "global.h"

struct Actor;

/* The two attacks of the final battle in which something circles: two chained balls that Cackletta's soul, or
 * what is left of her, swings round by a script, and the pair of rings of the Left Arm. */

void chain_balls_create(struct Actor *body);
void chain_balls_rise(struct Actor *body);
void chain_balls_wind_up(struct Actor *body);
void chain_balls_swing(struct Actor *body);
void chain_balls_draw_in(struct Actor *body);
void chain_links_place(struct Actor *body);
void twin_orbs_create(struct Actor *body);
void twin_orbs_start(struct Actor *body);
void twin_orbs_circle(struct Actor *body);
void twin_orbs_fly_off(struct Actor *body);
void twin_orbs_follow(struct Actor *body);
s32 twin_orbs_touch(struct Actor *body, struct Actor *partner, s32 kind);
void twin_orbs_end(struct Actor *body);
void chain_balls_end(struct Actor *body);
void chain_balls_arrive(struct Actor *body);
s32 twin_orbs(struct Actor *body);
s32 chain_balls(struct Actor *body);
void twin_orbs_charge(struct Actor *body);
void chain_balls_charge(struct Actor *body);

#endif /* GUARD_ACTOR_ELLIPSE_GROUP_H */
