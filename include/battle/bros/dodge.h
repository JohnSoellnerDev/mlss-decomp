#ifndef GUARD_BATTLE_BROS_DODGE_H
#define GUARD_BATTLE_BROS_DODGE_H

#include "global.h"

struct Actor;

s32 hero_dodge_by_jump(struct Actor *self);
bool dodge_jump_try_float(struct Actor *self);
s32 hero_dodge_by_hammer(struct Actor *self);

void float_jump_mario_rise(struct Actor *self);
void float_jump_luigi_rise(struct Actor *self);
void dodge_hammer_end(struct Actor *self);

s32 heavy_hammer_start(struct Actor *self);
s32 heavy_jump_start(struct Actor *self);

void light_hammer_luigi_lower(struct Actor *self);
s32 light_hammer_start(struct Actor *self);
s32 light_jump_start(struct Actor *self);

#endif /* GUARD_BATTLE_BROS_DODGE_H */
