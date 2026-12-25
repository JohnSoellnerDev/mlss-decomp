#ifndef GUARD_BATTLE_ENEMIES_GLURP_H
#define GUARD_BATTLE_ENEMIES_GLURP_H

#include "global.h"

struct Actor;

void glurp_attack_approach(struct Actor *obj);
void glurp_spit_shoot(struct Actor *obj);
s32 glurp_spittle_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face);
s32 glurp_spittle_touch(struct Actor *obj, struct Actor *partner, s32 face);

void glurp_spittle_start(struct Actor *obj);
void glurp_cover_arrive(struct Actor *obj);
void glurp_spit_arrive(struct Actor *obj);
void glurp_attack_go_home(struct Actor *obj);
void glurp_strike_arrive(struct Actor *obj);
s32 glurp_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);

s32 glurp_cover(struct Actor *obj);
s32 glurp_spit(struct Actor *obj);
s32 glurp_strike(struct Actor *obj);

void glurp_spittle_fly(struct Actor *obj);
void glurp_cover_wind_up(struct Actor *obj);
void glurp_spit_wind_up(struct Actor *obj);
void glurp_attack_back_home(struct Actor *obj);
void glurp_strike_wind_up(struct Actor *obj);
void glurp_attack_start(struct Actor *obj);

void glurp_hit_wait(struct Actor *obj);
void glurp_cover_hit(struct Actor *obj);
void glurp_spit_inhale(struct Actor *obj);
void glurp_attack_end(struct Actor *obj);
void glurp_attack_recover(struct Actor *obj);
void glurp_strike_raise(struct Actor *obj);
void glurp_spit_open_mouth(struct Actor *obj);
void glurp_strike_hit(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_GLURP_H */
