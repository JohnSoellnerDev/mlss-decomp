#ifndef GUARD_BATTLE_ENEMIES_PESTNUT_H
#define GUARD_BATTLE_ENEMIES_PESTNUT_H

#include "global.h"

struct Actor;

void pestnut_roll_approach(struct Actor *obj);
void pestnut_roll_run(struct Actor *obj);
void pestnut_roll_go_home(struct Actor *obj);
void pestnut_sneak_hopping(struct Actor *obj);
void pestnut_sneak_leave(struct Actor *obj);
void pestnut_sneak_run(struct Actor *obj);
void pestnut_sneak_go_home(struct Actor *obj);

s32 pestnut_sneak_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face);
void pestnut_sneak_resume(struct Actor *obj);
void pestnut_roll_end(struct Actor *obj);
void pestnut_roll_aim(struct Actor *obj);

u32 pestnut_sneak(struct Actor *obj);
u32 pestnut_roll(struct Actor *obj);
u32 pestnut_random(struct Actor *obj);
void pestnut_sneak_end(struct Actor *obj);
void pestnut_sneak_start(struct Actor *obj);
void pestnut_roll_start(struct Actor *obj);
void pestnut_sneak_hop(struct Actor *obj);
void pestnut_roll_curl_up(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_PESTNUT_H */
