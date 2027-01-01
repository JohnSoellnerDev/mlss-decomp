#ifndef GUARD_BATTLE_BROS_DODGE_SHELL_H
#define GUARD_BATTLE_BROS_DODGE_SHELL_H

#include "global.h"

struct Actor;

void shell_float_mario_rise(Actor *self);
void shell_float_luigi_rise(Actor *self);

s32 shell_jump_start(Actor *self);
s32 shell_heavy_start(Actor *self);

u32 shell_light_start(Actor *self);

#endif /* GUARD_BATTLE_BROS_DODGE_SHELL_H */
