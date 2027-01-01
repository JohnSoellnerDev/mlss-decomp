#ifndef GUARD_BATTLE_BROS_DODGE_H
#define GUARD_BATTLE_BROS_DODGE_H

#include "global.h"

struct Actor;

s32 hero_dodge_by_jump(Actor *self);
bool dodge_jump_try_float(Actor *self);
s32 hero_dodge_by_hammer(Actor *self);

void float_jump_mario_rise(Actor *self);
void float_jump_luigi_rise(Actor *self);
void dodge_hammer_end(Actor *self);

s32 heavy_hammer_start(Actor *self);
s32 heavy_jump_start(Actor *self);

void light_hammer_luigi_lower(Actor *self);
s32 light_hammer_start(Actor *self);
s32 light_jump_start(Actor *self);

#endif /* GUARD_BATTLE_BROS_DODGE_H */
