#ifndef GUARD_BATTLE_BROS_DODGE_H
#define GUARD_BATTLE_BROS_DODGE_H

#include "global.h"

struct Actor;

s32 hero_dodge_by_jump(struct Actor *self);
bool dodge_jump_try_float(struct Actor *self);
void dodge_jump_float(struct Actor *self);
s32 hero_dodge_by_hammer(struct Actor *self);
u32 dodge_hammer_interrupted(struct Actor *self);
void dodge_hammer_finish(struct Actor *self);

void dodge_hammer_mario_start(struct Actor *self);
void dodge_hammer_mario_raise(struct Actor *self);
void dodge_hammer_mario_lower(struct Actor *self);
void dodge_hammer_mario_hold(struct Actor *self);
void dodge_hammer_mario_swing(struct Actor *self);
void dodge_hammer_mario_swing_end(struct Actor *self);

void dodge_hammer_luigi_start(struct Actor *self);
void dodge_hammer_luigi_raise(struct Actor *self);
void dodge_hammer_luigi_lower(struct Actor *self);
void dodge_hammer_luigi_hold(struct Actor *self);
void dodge_hammer_luigi_swing(struct Actor *self);
void dodge_hammer_luigi_swing_end(struct Actor *self);

void float_jump_mario_rise(struct Actor *self);
void float_jump_mario_fall(struct Actor *self);
void float_jump_luigi_rise(struct Actor *self);
void float_jump_luigi_fall(struct Actor *self);
void float_jump_luigi_land(struct Actor *self);
void float_jump_mario_land(struct Actor *self);
void dodge_hammer_take(struct Actor *self);
void dodge_hammer_end(struct Actor *self);

s32 dodge_jump_luigi_start(struct Actor *self);
s32 dodge_jump_mario_start(struct Actor *self);
void dodge_jump_luigi_take_off(struct Actor *self);
void dodge_jump_mario_take_off(struct Actor *self);
void dodge_jump_luigi_rise(struct Actor *self);
void dodge_jump_mario_rise(struct Actor *self);
void dodge_jump_luigi_fall(struct Actor *self);
void dodge_jump_mario_fall(struct Actor *self);
void dodge_jump_luigi_land(struct Actor *self);
void dodge_jump_mario_land(struct Actor *self);

void heavy_hammer_mario_start(struct Actor *self);
void heavy_hammer_mario_raise(struct Actor *self);
void heavy_hammer_mario_lower(struct Actor *self);
void heavy_hammer_mario_hold(struct Actor *self);
void heavy_hammer_mario_swing(struct Actor *self);
void heavy_hammer_luigi_start(struct Actor *self);
void heavy_hammer_luigi_raise(struct Actor *self);
void heavy_hammer_luigi_lower(struct Actor *self);
void heavy_hammer_luigi_hold(struct Actor *self);
void heavy_hammer_luigi_swing(struct Actor *self);
void heavy_hammer_luigi_swing_end(struct Actor *self);
void heavy_hammer_mario_swing_end(struct Actor *self);
void heavy_hammer_finish(struct Actor *self);

s32 heavy_hammer_start(struct Actor *self);
s32 heavy_jump_start(struct Actor *self);
void heavy_hammer_take(struct Actor *self);
s32 heavy_jump_luigi_start(struct Actor *self);
s32 heavy_jump_mario_start(struct Actor *self);
void heavy_jump_luigi_wind_up(struct Actor *self);
void heavy_jump_mario_wind_up(struct Actor *self);
void heavy_jump_luigi_take_off(struct Actor *self);
void heavy_jump_mario_take_off(struct Actor *self);
void heavy_jump_luigi_rise(struct Actor *self);
void heavy_jump_mario_rise(struct Actor *self);
void heavy_jump_luigi_fall(struct Actor *self);
void heavy_jump_mario_fall(struct Actor *self);
void heavy_jump_luigi_land(struct Actor *self);
void heavy_jump_mario_land(struct Actor *self);

void light_hammer_mario_start(struct Actor *self);
void light_hammer_mario_raise(struct Actor *self);
void light_hammer_mario_lower(struct Actor *self);
void light_hammer_mario_hold(struct Actor *self);
void light_hammer_mario_swing(struct Actor *self);
void light_hammer_luigi_start(struct Actor *self);
void light_hammer_luigi_raise(struct Actor *self);
void light_hammer_luigi_lower(struct Actor *self);
void light_hammer_luigi_hold(struct Actor *self);
void light_hammer_luigi_swing(struct Actor *self);
void light_hammer_luigi_swing_end(struct Actor *self);
void light_hammer_mario_swing_end(struct Actor *self);
void light_hammer_finish(struct Actor *self);
s32 light_hammer_start(struct Actor *self);
s32 light_jump_start(struct Actor *self);
void light_hammer_take(struct Actor *self);
s32 light_jump_luigi_start(struct Actor *self);
s32 light_jump_mario_start(struct Actor *self);
void light_jump_luigi_wind_up(struct Actor *self);
void light_jump_mario_wind_up(struct Actor *self);
void light_jump_luigi_take_off(struct Actor *self);
void light_jump_mario_take_off(struct Actor *self);
void light_jump_luigi_rise(struct Actor *self);
void light_jump_mario_rise(struct Actor *self);
void light_jump_luigi_fall(struct Actor *self);
void light_jump_mario_fall(struct Actor *self);
void light_jump_luigi_land(struct Actor *self);
void light_jump_mario_land(struct Actor *self);

#endif /* GUARD_BATTLE_BROS_DODGE_H */
