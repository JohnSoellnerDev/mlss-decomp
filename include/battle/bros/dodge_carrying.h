#ifndef GUARD_BATTLE_BROS_DODGE_CARRYING_H
#define GUARD_BATTLE_BROS_DODGE_CARRYING_H

#include "global.h"

struct Actor;

u32 carry_hammer_start(struct Actor *self);

u32 carry_jump_start(struct Actor *self);

s32 carry_heavy_hammer_start(struct Actor *self);

s32 carry_heavy_jump_start(struct Actor *self);

u32 carry_light_hammer_start(struct Actor *self);

u32 carry_light_jump_start(struct Actor *self);

#endif /* GUARD_BATTLE_BROS_DODGE_CARRYING_H */
