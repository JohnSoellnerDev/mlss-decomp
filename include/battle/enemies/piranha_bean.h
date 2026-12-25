#ifndef GUARD_BATTLE_ENEMIES_PIRANHA_BEAN_H
#define GUARD_BATTLE_ENEMIES_PIRANHA_BEAN_H

#include "global.h"

struct Actor;

u32 unused_dash(struct Actor *obj);
void unused_dash_approach(struct Actor *obj);
void unused_dash_arrive(struct Actor *obj);
void unused_dash_run(struct Actor *obj);
void unused_dash_go_home(struct Actor *obj);
void unused_dash_end(struct Actor *obj);

void piranha_bean_spit_release(struct Actor *obj);
void piranha_bean_boomerang_release(struct Actor *obj);
void bean_ball_fly(struct Actor *shot);
void bean_boomerang_fly(struct Actor *shot);
void bean_boomerang_bounce(struct Actor *shot);
void bean_boomerang_return(struct Actor *shot);
void bean_ball_bounce(struct Actor *obj);

void piranha_bean_boomerang_catch(struct Actor *obj);
void piranha_bean_boomerang_wait(struct Actor *obj);
void piranha_bean_spit_end(struct Actor *obj);
u32 piranha_bean_boomerang(struct Actor *obj);
u32 piranha_bean_spit(struct Actor *obj);
void piranha_bean_boomerang_start(struct Actor *obj);
void piranha_bean_spit_start(struct Actor *obj);

void piranha_bean_boomerang_gape(struct Actor *obj);
void piranha_bean_spit_aim(struct Actor *obj);
void piranha_bean_boomerang_gaping(struct Actor *obj);
void piranha_bean_spit_aiming(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_PIRANHA_BEAN_H */
