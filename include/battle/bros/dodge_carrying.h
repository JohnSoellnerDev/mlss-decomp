#ifndef GUARD_BATTLE_BROS_DODGE_CARRYING_H
#define GUARD_BATTLE_BROS_DODGE_CARRYING_H

#include "global.h"

struct Actor;

u32 carry_jump_mario_start(struct Actor *self);
u32 carry_jump_luigi_start(struct Actor *self);
void carry_hammer_mario_start(struct Actor *self);
void carry_hammer_mario_raise(struct Actor *self);
void carry_hammer_mario_lower(struct Actor *self);
void carry_hammer_mario_hold(struct Actor *self);
void carry_hammer_mario_swing(struct Actor *self);
void carry_hammer_luigi_start(struct Actor *self);

void carry_hammer_luigi_raise(struct Actor *self);
void carry_hammer_luigi_lower(struct Actor *self);
void carry_hammer_luigi_hold(struct Actor *self);
void carry_hammer_luigi_swing(struct Actor *self);
void carry_hammer_luigi_swing_end(struct Actor *self);
void carry_hammer_luigi_swing_start(struct Actor *self);
void carry_hammer_mario_swing_end(struct Actor *self);
void carry_hammer_mario_swing_start(struct Actor *self);
void carry_hammer_finish(struct Actor *self);
u32 carry_hammer_start(struct Actor *self);

void carry_jump_luigi_take_off(struct Actor *self);
void carry_jump_luigi_wind_up(struct Actor *self);
void carry_jump_mario_take_off(struct Actor *self);
void carry_jump_mario_wind_up(struct Actor *self);
u32 carry_jump_start(struct Actor *self);
void carry_hammer_take(struct Actor *self);
void carry_jump_luigi_rise(struct Actor *self);
void carry_jump_mario_rise(struct Actor *self);
void carry_jump_luigi_fall(struct Actor *self);
void carry_jump_mario_fall(struct Actor *self);
void carry_jump_luigi_land(struct Actor *self);
void carry_jump_mario_land(struct Actor *self);

s32 carry_heavy_jump_mario_start(struct Actor *self);
s32 carry_heavy_jump_luigi_start(struct Actor *self);
void carry_heavy_hammer_mario_start(struct Actor *self);
void carry_heavy_hammer_mario_raise(struct Actor *self);
void carry_heavy_hammer_mario_lower(struct Actor *self);
void carry_heavy_hammer_mario_hold(struct Actor *self);
void carry_heavy_hammer_mario_swing(struct Actor *self);
void carry_heavy_hammer_luigi_start(struct Actor *self);
void carry_heavy_hammer_luigi_raise(struct Actor *self);
void carry_heavy_hammer_luigi_lower(struct Actor *self);
void carry_heavy_hammer_luigi_hold(struct Actor *self);
void carry_heavy_hammer_luigi_swing(struct Actor *self);
void carry_heavy_hammer_luigi_swing_end(struct Actor *self);
void carry_heavy_hammer_luigi_swing_start(struct Actor *self);
void carry_heavy_hammer_mario_swing_end(struct Actor *self);
void carry_heavy_hammer_mario_swing_start(struct Actor *self);
void carry_heavy_hammer_finish(struct Actor *self);
s32 carry_heavy_hammer_start(struct Actor *self);

void carry_heavy_jump_luigi_take_off(struct Actor *self);
void carry_heavy_jump_luigi_wind_up(struct Actor *self);
void carry_heavy_jump_mario_take_off(struct Actor *self);
void carry_heavy_jump_mario_wind_up(struct Actor *self);
s32 carry_heavy_jump_start(struct Actor *self);
void carry_heavy_hammer_take(struct Actor *self);
void carry_heavy_jump_luigi_rise(struct Actor *self);
void carry_heavy_jump_mario_rise(struct Actor *self);
void carry_heavy_jump_luigi_fall(struct Actor *self);
void carry_heavy_jump_mario_fall(struct Actor *self);
void carry_heavy_jump_luigi_land(struct Actor *self);
void carry_heavy_jump_mario_land(struct Actor *self);

void carry_light_hammer_mario_start(struct Actor *self);
void carry_light_hammer_mario_raise(struct Actor *self);
void carry_light_hammer_mario_lower(struct Actor *self);
void carry_light_hammer_mario_hold(struct Actor *self);
void carry_light_hammer_mario_swing(struct Actor *self);
void carry_light_hammer_luigi_start(struct Actor *self);
void carry_light_hammer_luigi_raise(struct Actor *self);
void carry_light_hammer_luigi_lower(struct Actor *self);
void carry_light_hammer_luigi_hold(struct Actor *self);
void carry_light_hammer_luigi_swing(struct Actor *self);
void carry_light_hammer_luigi_swing_end(struct Actor *self);
void carry_light_hammer_luigi_swing_start(struct Actor *self);
void carry_light_hammer_mario_swing_end(struct Actor *self);
void carry_light_hammer_mario_swing_start(struct Actor *self);
void carry_light_hammer_finish(struct Actor *self);
u32 carry_light_hammer_start(struct Actor *self);

u32 carry_light_jump_start(struct Actor *self);
void carry_light_hammer_take(struct Actor *self);
u32 carry_light_jump_luigi_start(struct Actor *self);
u32 carry_light_jump_mario_start(struct Actor *self);
void carry_light_jump_luigi_take_off(struct Actor *self);
void carry_light_jump_luigi_wind_up(struct Actor *self);
void carry_light_jump_mario_take_off(struct Actor *self);
void carry_light_jump_mario_wind_up(struct Actor *self);
void carry_light_jump_luigi_rise(struct Actor *self);
void carry_light_jump_mario_rise(struct Actor *self);
void carry_light_jump_luigi_fall(struct Actor *self);
void carry_light_jump_mario_fall(struct Actor *self);
void carry_light_jump_luigi_land(struct Actor *self);
void carry_light_jump_mario_land(struct Actor *self);

#endif /* GUARD_BATTLE_BROS_DODGE_CARRYING_H */
