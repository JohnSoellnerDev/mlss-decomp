#ifndef GUARD_BATTLE_ENEMIES_CHUCKOLATOR_H
#define GUARD_BATTLE_ENEMIES_CHUCKOLATOR_H

#include "global.h"

struct Actor;

void chuckolator_wave_walk(struct Actor *obj);
void chuckolator_wave_release(struct Actor *obj);
void chuckolator_wave_end(struct Actor *obj);
void chuckolator_wave_walk_home(struct Actor *obj);

void chuckolator_shoot_fire(struct Actor *obj);
void chuckolator_charge_approach(struct Actor *obj);
void chuckolator_charge_walk(struct Actor *obj);
void chuckolator_charge_strike(struct Actor *obj);
void chuckolator_charge_slide(struct Actor *obj);
void chuckolator_charge_go_home(struct Actor *obj);

s32 chuckolator_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
s32 chuckolator_charge_touch(struct Actor *obj, struct Actor *partner, s32 face);
void chuckolator_charge_walk_home(struct Actor *obj);
s32 chuckolator_shot_hit_by_jump(struct Actor *obj, struct Actor *other, s32 face);
s32 chuckolator_shot_touch(struct Actor *obj, struct Actor *partner, s32 face);
void chuckolator_shot_pass(struct Actor *obj);
void chuckolator_shoot_end(struct Actor *obj);
s32 chuckolator_wave_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
s32 chuckolator_wave_touch(struct Actor *obj, struct Actor *partner, s32 face);

void chuckolator_wave_roll_home(struct Actor *obj);
void chuckolator_wave_roll(struct Actor *obj);
void chuckolator_wave_wait_home(struct Actor *obj);
void chuckolator_wave_walk_on(struct Actor *obj);
u32 chuckolator_charge(struct Actor *obj);
u32 chuckolator_shoot(struct Actor *obj);
u32 chuckolator_wave(struct Actor *obj);

void chuckolator_charge_start(struct Actor *obj);
void chuckolator_shot_gone(struct Actor *obj);
void chuckolator_shoot_start(struct Actor *obj);
void chuckolator_wave_caught(struct Actor *obj);
void chuckolator_wave_start(struct Actor *obj);
void chuckolator_shoot_raise(struct Actor *obj);
void chuckolator_shoot_aim(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_CHUCKOLATOR_H */
