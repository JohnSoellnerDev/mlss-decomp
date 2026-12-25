#ifndef GUARD_BATTLE_ENEMIES_GOOMDIVER_H
#define GUARD_BATTLE_ENEMIES_GOOMDIVER_H

#include "global.h"

struct Actor;

void goomdiver_hop_start(struct Actor *obj);
void goomdiver_hop_fly(struct Actor *obj);
void goomdiver_swim_set_off(struct Actor *obj);
void goomdiver_swim_strike(struct Actor *obj);
void goomdiver_swim_pass(struct Actor *obj);
void goomdiver_swim_follow_path(struct Actor *obj);
void goomdiver_hop_land(struct Actor *obj);

s32 goomdiver_swim_path_2(struct Actor *obj);
s32 goomdiver_swim_path_1(struct Actor *obj);
s32 goomdiver_swim(struct Actor *obj);
s32 goomdiver_hop(struct Actor *obj);
void goomdiver_swim_go_home(struct Actor *obj);
void goomdiver_swim_aim(struct Actor *obj);
void goomdiver_swim_start(struct Actor *obj);

s32 goomdiver_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
void goomdiver_swim_end(struct Actor *obj);
void goomdiver_swim_splash(struct Actor *obj);
void goomdiver_hit_wait(struct Actor *obj);
void goomdiver_swim_ready(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_GOOMDIVER_H */
