#ifndef GUARD_BATTLE_ENEMIES_CHUCKOLATOR_H
#define GUARD_BATTLE_ENEMIES_CHUCKOLATOR_H

#include "global.h"

struct Actor;

void chuckolator_wave_walk(struct Actor *obj);
void chuckolator_wave_release(struct Actor *obj);
void chuckolator_wave_walk_home(struct Actor *obj);

s32 chuckolator_wave_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
s32 chuckolator_wave_touch(struct Actor *obj, struct Actor *partner, s32 face);

void chuckolator_wave_roll(struct Actor *obj);
void chuckolator_wave_walk_on(struct Actor *obj);
u32 chuckolator_charge(struct Actor *obj);
u32 chuckolator_shoot(struct Actor *obj);
u32 chuckolator_wave(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_CHUCKOLATOR_H */
