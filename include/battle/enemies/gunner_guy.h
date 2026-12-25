#ifndef GUARD_BATTLE_ENEMIES_GUNNER_GUY_H
#define GUARD_BATTLE_ENEMIES_GUNNER_GUY_H

#include "global.h"

struct Actor;

void gunner_guy_call_helper(struct Actor *obj);
void gunner_guy_wait_helper(struct Actor *obj);
void gunner_guy_mount(struct Actor *obj);
void gunner_guy_fire(struct Actor *obj);

void cannon_ball_fly(struct Actor *obj);
void cannon_bullet_fly(struct Actor *obj);
void gunner_helper_arrive(struct Actor *obj);
void gunner_guy_go_home(struct Actor *obj);

void gunner_guy_aim(struct Actor *obj);
void gunner_guy_arrive(struct Actor *obj);
u32 gunner_guy_fire_ball(struct Actor *obj);
u32 gunner_guy_fire_bullet(struct Actor *obj);

void gunner_guy_end(struct Actor *obj);
void gunner_guy_load(struct Actor *obj);
void gunner_helper_leave(struct Actor *obj);
void gunner_guy_load_wait(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_GUNNER_GUY_H */
