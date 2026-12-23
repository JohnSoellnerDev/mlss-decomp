#ifndef GUARD_BATTLE_ENEMIES_CHEEP_CHEEP_H
#define GUARD_BATTLE_ENEMIES_CHEEP_CHEEP_H

#include "global.h"

struct Actor;

void cheep_spawn_trail(struct Actor *obj);
void cheep_leap_dive(struct Actor *obj);
void cheep_leap_swim(struct Actor *obj);
void cheep_leap_jump(struct Actor *obj);
void cheep_leap_top(struct Actor *obj);
void cheep_leap_arrive(struct Actor *obj);
s32 puffer_cheep_leap(struct Actor *obj);
s32 cheep_cheep_leap(struct Actor *obj);
void cheep_leap_fall_back(struct Actor *obj);
void cheep_leap_wind_up(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_CHEEP_CHEEP_H */
